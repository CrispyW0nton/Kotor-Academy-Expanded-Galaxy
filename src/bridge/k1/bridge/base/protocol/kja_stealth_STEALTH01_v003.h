#pragma once
// Cached native decisions. No existing mapping or flag is changed.
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cmath>
namespace kja_stealth {
constexpr uint32_t Magic = 0x3154534bu, Version = 3, Capability = 0x53543033u;
constexpr uint32_t MaxPairs = 455, MaxNativeEntries = 1024, Invalid = 0x7f000000u;
constexpr const char* MappingName = "Local\\EGTEST01_v002.KotorJABridge.stealth.v3";
enum Sample : uint32_t { Unknown = 0, Cached = 1, MissingEntry = 2 };
enum Reason : uint32_t { Known = 0, NoKnowledge, MissingPair, Stale, Context, Malformed, Disabled };
// Only bits 0/1 are detection. Bits 2/3 cache a sanctuary save, NOT memory. Bit 4 is native invisibility-to-observer
// state, NOT a global cloak boolean.
constexpr uint32_t Seen = 1, Heard = 2, SanctuaryMask = 12, Invisible = 16;
#pragma pack(push, 8)
struct Pair {
    uint32_t observer, observer_generation, owner_epoch, target, target_generation;
    uint32_t sample, native_bits, native_refresh_day, native_refresh_ms;
    uint32_t native_roll_day, native_roll_ms, reserved;
};
struct Motion {
    uint32_t id, generation, owner_epoch, area, valid, mode, run_exception;
    float walk_mps; // Native GetWalkRate/1000. No guessed percentage.
};
struct Snapshot {
    volatile uint32_t seq;
    uint32_t session;
    uint64_t qpc; // Observation QPC; NOT the time of a fresh native detection roll.
    uint32_t frame, host_epoch, area, player, enabled, count, overflow, reserved;
    Pair pairs[MaxPairs];
    Motion motion[8]; // controlled actor then seven ownership slots
};
struct Flight {
    uint32_t id, generation, owner_epoch, count;
};
struct Ack {
    volatile uint32_t seq;
    uint32_t session;
    uint64_t qpc;
    uint32_t capability, host_session, host_epoch, area, player, observed_frame;
    uint32_t contact_session, contact_head;
    Flight flights[7];
};
struct Shared {
    uint32_t magic, version, bytes, capability;
    Snapshot k2;
    Ack ja;
};
#pragma pack(pop)
static_assert(sizeof(Pair) == 48 && offsetof(Snapshot, pairs) == 48, "STEALTH01 pair ABI");
static_assert(sizeof(Snapshot) == 22144 && sizeof(Ack) == 160 && sizeof(Shared) == 22320, "STEALTH01 transport ABI");
inline bool header(uint32_t magic, uint32_t version, uint32_t bytes, uint32_t cap) {
    return magic == Magic && version == Version && bytes == sizeof(Shared) && cap == Capability;
}
inline bool fresh(uint64_t stamp, uint64_t now, uint64_t freq) {
    return stamp && freq && now >= stamp && (now - stamp) <= freq / 4;
}
inline bool coherent(uint32_t before, uint32_t after) {
    return before && !(before & 1u) && before == after;
}
inline bool detected(uint32_t sample, uint32_t bits) {
    return sample == Cached && (bits & (Seen | Heard)) != 0;
}
inline Reason lookup(const Snapshot& s, uint64_t now, uint64_t freq, uint32_t session, uint32_t host, uint32_t area,
                     uint32_t player, uint32_t observer, uint32_t gen, uint32_t owner, uint32_t target,
                     uint32_t target_gen) {
    if (!s.enabled) return Disabled;
    if (!fresh(s.qpc, now, freq)) return Stale;
    if (!session || s.session != session || !host || s.host_epoch != host || s.area != area || s.player != player)
        return Context;
    if (s.count > MaxPairs || s.overflow) return Malformed;
    const Pair* found = nullptr;
    for (uint32_t i = 0; i < s.count; ++i) {
        const auto& p = s.pairs[i];
        if (p.observer != observer || p.target != target) continue;
        if (found) return Malformed;
        found = &p;
    }
    if (!found) return MissingPair;
    const auto& p = *found;
    if (p.observer_generation != gen || p.owner_epoch != owner || p.target_generation != target_gen) return Context;
    if (p.sample > MissingEntry || p.native_bits > 255 || p.reserved) return Malformed;
    return detected(p.sample, p.native_bits) ? Known : NoKnowledge;
}
inline bool append(Snapshot& s, const Pair& p) {
    if (s.count >= MaxPairs) {
        s.overflow = 1;
        return false;
    }
    s.pairs[s.count++] = p;
    return true;
}
inline bool peer(const Ack& a, const Snapshot& s, uint64_t now, uint64_t freq) {
    return a.session && a.capability == Capability && a.host_session == s.session && s.session &&
           a.host_epoch == s.host_epoch && a.area == s.area && a.player == s.player && fresh(a.qpc, now, freq);
}
// Loss does not invalidate damage already in flight. This module never filters contacts. Native CB01
// ResolveAttack/ResolveDamage remains the only d20/sneak/absorption path.
}

namespace kja_stealth {
// Half-range sequence comparisons: only a current negotiated peer/context is accepted.
inline bool reached(uint32_t current, uint32_t fence) {
    return int32_t(current - fence) >= 0;
}
inline bool drained(const Ack& a, unsigned slot, uint32_t id, uint32_t gen, uint32_t owner, uint32_t loss_frame,
                    uint32_t contact_session, uint32_t acknowledged) {
    if (slot >= 7 || !reached(a.observed_frame, loss_frame)) return false;
    const auto& f = a.flights[slot];
    return f.id == id && f.generation == gen && f.owner_epoch == owner && !f.count && a.contact_session &&
           a.contact_session == contact_session && reached(acknowledged, a.contact_head);
}
}

namespace kja_stealth {
inline float capped_speed(const Motion& m, float requested, float units) {
    if (!m.valid || m.mode > 1 || m.run_exception > 1 || !std::isfinite(m.walk_mps) || m.walk_mps < 0 ||
        !std::isfinite(requested) || !std::isfinite(units) || units <= 0)
        return 0;
    if (!m.mode || m.run_exception) return requested;
    const double cap = double(m.walk_mps) * double(units);
    return double(requested) > cap ? float(cap) : requested;
}
}
