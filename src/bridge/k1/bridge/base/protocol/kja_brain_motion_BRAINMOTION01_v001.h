#pragma once
// Separate optional v2 channel (CANNOKCUE01). NPC v2 and its occupied fields stay frozen. Fixed-width values only; each
// block has one writer and a seqlock. Coordinates are not transported.
#include <cstdint>
#include <cstddef>
#include <cmath>
namespace kja_bmotion {
constexpr uint32_t Magic = 0x314d424bu, Version = 2, Slots = 7;
constexpr const char* Name = "Local\\EGTEST01_v002.KotorJABridge.brainmotion.v2";
enum : uint32_t { Required = 1, Playing = 2, Fault = 4, Paused = 8, Completed = 16 };
enum Gate : int { Wait = 0, Window = 1, Passed = 2, Refused = 3 };
#pragma pack(push, 8)
struct Key {
    uint32_t id = 0, generation = 0, epoch = 0, sequence = 0, restart = 0;
};
struct Native { // K2 writes, milliseconds in the native clip's own time domain.
    Key key;
    uint32_t flags = 0, cursor_ms = 0, hit_ms = 0, end_ms = 0, length_ms = 0;
    uint32_t rate_milli = 0, reserved = 0;
    uint64_t observed_qpc = 0; // actual native read, not the later transport publication time
    uint32_t cue_serial = 0, cue_result = 0;
    uint64_t cue_qpc = 0; // accepted native sound scheduling, not audible onset
};
struct Phase { // JA writes actual state parameters, never an inferred K2 wall-clock timer.
    Key key;
    uint32_t atk = 0, kind = 0, tell_ms = 0, active_ms = 0, cue_serial = 0;
};
template <class Slot> struct Block {
    uint32_t seq = 0, host_epoch = 0, session = 0, frame = 0;
    uint64_t qpc = 0;
    Slot slot[Slots]{};
};
using Host = Block<Native>;
using Peer = Block<Phase>;
struct Shared {
    uint32_t magic = 0, version = 0, total_size = 0, slots = 0;
    uint32_t reserved[12]{};
    Host host;
    Peer peer;
};
#pragma pack(pop)
static_assert(sizeof(Key) == 20 && sizeof(Native) == 72 && sizeof(Phase) == 40, "motion slot ABI");
static_assert(sizeof(Host) == 528 && sizeof(Peer) == 304 && sizeof(Shared) == 896, "motion block ABI");
static_assert(offsetof(Shared, host) == 64 && offsetof(Shared, peer) == 592, "motion block offsets");
inline bool header_ok(const Shared& s) {
    return s.magic == Magic && s.version == Version && s.total_size == sizeof(Shared) && s.slots == Slots;
}
inline bool actor(const Key& a, const Key& b) {
    return a.id && a.generation && a.epoch && a.id == b.id && a.generation == b.generation && a.epoch == b.epoch;
}
inline bool attack(const Key& a, const Key& b) {
    return actor(a, b) && a.sequence && a.sequence == b.sequence && a.restart == b.restart;
}
inline bool fresh(uint64_t qpc, uint64_t now, uint64_t freq) {
    return freq && qpc && qpc <= now && double(now - qpc) / double(freq) <= .250;
}
inline Gate gate(const Native& n, const Key& key, bool current) {
    if (!current || !actor(n.key, key) || (n.flags & Fault)) return Refused;
    if ((n.flags & Paused) || !attack(n.key, key)) return Wait;
    if (!(n.flags & Required) || !n.hit_ms || n.end_ms <= n.hit_ms || n.end_ms > n.length_ms) return Refused;
    if (n.flags & Completed) return Passed;
    if (!(n.flags & Playing)) return Wait;
    if (n.cursor_ms < n.hit_ms) return Wait;
    return n.cursor_ms < n.end_ms ? Window : Passed;
}
// Never promote an old cursor into a current hit: only expire its measured window. Paused observations remain Wait and
// cannot create a contact.
inline bool observation_current(const Native& n, uint64_t now, uint64_t freq) {
    if (n.flags & Paused) return true;
    if (!(n.flags & Playing)) return true;
    if (!fresh(n.observed_qpc, now, freq) || n.rate_milli < 250 || n.rate_milli > 4000) return false;
    if (n.cursor_ms >= n.hit_ms && n.cursor_ms < n.end_ms) {
        const double advanced = double(now - n.observed_qpc) * double(n.rate_milli) / double(freq);
        if (advanced >= double(n.end_ms - n.cursor_ms)) return false;
    }
    return true;
}
enum CueResult : uint32_t { CuePending = 0, CueAccepted = 1, CueFailed = 2, CueCancelled = 3 };
struct CueLease {
    Key key{};
    uint32_t serial = 0, result = CuePending, attempts = 0;
    uint64_t qpc = 0;
    bool clip_ready = false;
    void reset() { *this = CueLease{}; }
    void cancel() {
        if (serial) {
            result = CueCancelled;
            qpc = 0;
        }
    }
    bool begin(const Key& actor_key, uint32_t next) {
        if (!next || !actor(actor_key, actor_key)) return false;
        if (serial && actor(key, actor_key) && next != serial && uint32_t(next - serial) >= 0x80000000u)
            return false; // stale serial, including delayed old snapshot
        if (!actor(key, actor_key) || serial != next) {
            reset();
            key = actor_key;
            serial = next;
        }
        return result == CuePending && attempts < 3;
    }
    void clip_result(bool ok) {
        ++attempts;
        clip_ready = ok;
        if (!ok && attempts >= 3) result = CueFailed;
    }
    void sound_result(bool ok, uint64_t accepted) {
        // Exactly one audio attempt per serial; false/exception must never replay a possibly scheduled sound.
        result = ok && accepted ? CueAccepted : CueFailed;
        qpc = result == CueAccepted ? accepted : 0;
    }
};
inline bool cue_ready(const Native& n, const Key& actor_key, uint32_t serial, bool current, uint64_t now,
                      uint64_t freq) {
    return current && actor(n.key, actor_key) && (n.flags & Required) && !(n.flags & (Paused | Fault)) && serial &&
           n.cue_serial == serial && n.cue_result == CueAccepted && n.cue_qpc && n.cue_qpc <= now && freq &&
           double(now - n.cue_qpc) / double(freq) >= .600 && double(now - n.cue_qpc) / double(freq) <= 2.500;
}
struct Evidence {
    Native samples[4]{};
    uint32_t next = 0;
    void clear() { *this = Evidence{}; }
    void remember(const Native& n) {
        if (gate(n, n.key, true) == Window) {
            samples[next++ % 4] = n;
        }
    }
    bool permits(const Key& key, uint64_t event_qpc, uint64_t freq) const {
        for (const auto& n : samples)
            if (attack(n.key, key) && gate(n, key, true) == Window && observation_current(n, event_qpc, freq))
                return true;
        return false;
    }
};
struct Timing {
    bool ok = false;
    uint32_t duration_ms = 0, hit_ms = 0, end_ms = 0, length_ms = 0;
};
// Time scaling changes playback only. A real cursor acknowledgement still gates every contact.
inline Timing timing(float length_s, float hit_s, uint32_t tell_ms, uint32_t active_ms) {
    Timing t;
    if (!std::isfinite(length_s) || !std::isfinite(hit_s) || hit_s <= 0.f || length_s <= hit_s || length_s > 60.f ||
        tell_ms < 100 || tell_ms > 10000 || active_ms < 10 || active_ms > 2550)
        return t;
    const double rate = double(hit_s) * 1000. / tell_ms;
    if (rate < .25 || rate > 4.) return t; // extreme automatic retiming requires authored animation, not a guess.
    const double end = double(hit_s) * 1000. + double(active_ms) * rate;
    if (end > double(length_s) * 1000.) return t;
    t.duration_ms = uint32_t(double(length_s) * 1000. / rate + .5);
    t.hit_ms = uint32_t(double(hit_s) * 1000. + .5);
    t.end_ms = uint32_t(end + .5);
    t.length_ms = uint32_t(double(length_s) * 1000. + .5);
    t.ok = t.hit_ms && t.end_ms > t.hit_ms && t.end_ms <= t.length_ms;
    return t;
}
// Bounded attempts: a native failure is never reported as a successful play. A phase restart is a new key.
struct Lease {
    Key key{};
    uint32_t attempts = 0;
    bool started = false;
    void reset() { *this = Lease{}; }
    bool begin(const Key& next) {
        if (!attack(key, next)) {
            reset();
            key = next;
        }
        return !started && attempts < 3;
    }
    void result(bool success) {
        ++attempts;
        started = success;
    }
};
}
