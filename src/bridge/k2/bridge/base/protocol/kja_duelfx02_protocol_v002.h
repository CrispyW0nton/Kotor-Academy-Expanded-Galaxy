#pragma once
// DUEL13M transport v5. Value-only ABI, single game-thread writer per block. Byte-identical copies: bridge
// base/protocol/ and JA ja/openjk/code/kja/protocol/. Every v4 function keeps its v4 semantics; Cfg.admit==0 restores
// the 13l (v4) admission exactly.
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <atomic>
#include <cmath>
#include "kja_duelfx_policy_DUELFX01_v002.h"
namespace kja_duelfx02 {
constexpr uint32_t Magic = 0x32584644, Version = 5, LegacyVersion = 4, Safe = 1, Ready = 2, Melee = 4, ExchangeSafe = 8,
                   MotionLocked = 16;
constexpr unsigned Actors = 8;
using Key = kja_duelfx::Actor;
struct Actor {
    Key key{};
    uint32_t shape = 0, flags = 0, swing = 0;
    float origin[3]{}, yaw = 0, speed = 0;
};
struct Request {
    uint32_t event = 0, variant = 1, source_frame = 0, producer_session = 0, host = 0, area = 0, config_revision = 0,
             chance_pct = 0;
    uint64_t qpc = 0, config_session = 0;
    Actor side[2]{};
    float point[3]{}, normal[3]{};
};
// The producer's lock receipt. ONE authoritative feet source per actor at the lock tick: the JA origins. Target =
// slot-in destination (== origin when no slot). Both processes blend origin->target and yaw0->yaw1 over in_ms from the
// same QPC stamp (qpc), so JA blade traces and K2 bodies agree.
struct Lock {
    uint32_t event = 0, flags = 0;
    uint64_t qpc = 0;
    float origin[2][3]{}, target[2][3]{};
    float yaw0[2]{}, yaw1[2]{}, feet_dz[2]{};
    uint32_t in_ms = 100, forced = 0;
};
// Producer counters, monotonic per producer session (K2 prints window deltas).
constexpr unsigned Sources = 4, Reasons = 48, Releases = 16;
struct Counters {
    uint32_t contacts[Sources]{};
    uint32_t refused[Reasons]{};
    uint32_t rolls = 0, accepts = 0, locks = 0, forced = 0;
    uint32_t released[Releases]{};
};
#pragma pack(push, 8)
struct alignas(64) Cfg {
    volatile uint32_t seq = 0;
    uint32_t revision = 1;
    uint64_t qpc = 0, session = 0;
    uint32_t host = 0, area = 0, on = 1, melee = 1, chance = 40, pair_cd = 3000, roll_cd = 600, duration = 1000,
             in_ms = 100, out_ms = 120, trace = 1, fp_arms = 0;
    uint32_t ack_event = 0, ack_state = 0, ack_session = 0, count = 0;
    Actor actors[Actors]{};
    uint32_t pair_lock = 1, cursor_phase = 1;
    uint64_t lock_until_qpc = 0;
    uint32_t contact_start = 1;
    // DUEL13M v5: admission parameters owned by K2's kja_bridge.ini, read by the JA producer.
    uint32_t admit = 1, max_turn_deg = 100, speed_cap = 275, pain_window_ms = 250, slot = 1, slot_max_units = 16,
             first_per_opponent = 1, npc_pairs = 0, summary_s = 10, receiver_state = 0, reserved13m = 0;
};
struct alignas(64) Status {
    volatile uint32_t seq = 0;
    uint32_t frame = 0;
    uint64_t qpc = 0;
    uint32_t session = 0, host = 0, area = 0, count = 0;
    Request request{};
    Actor actors[Actors]{};
    uint32_t lock_event = 0;
    uint32_t admit = 0; // Producer admission revision
    Lock lock{};
    Counters counters{};
};
struct alignas(64) Shared {
    uint32_t magic = 0, version = Version, bytes = 0, reserved[13]{};
    Cfg cfg{};
    Status status{};
};
#pragma pack(pop)
static_assert(sizeof(Key) == 16 && sizeof(Actor) == 48 && sizeof(Request) == 168, "DUEL13M value ABI");
static_assert(sizeof(Lock) == 96 && sizeof(Counters) == 288, "DUEL13M lock/counter ABI");
static_assert(offsetof(Cfg, contact_start) == 488 && offsetof(Cfg, admit) == 492 && offsetof(Cfg, reserved13m) == 532,
              "DUEL13M cfg tail ABI");
static_assert(offsetof(Status, lock_event) == 584 && offsetof(Status, lock) == 592 && offsetof(Status, counters) == 688,
              "DUEL13M status ABI");
static_assert(offsetof(Shared, cfg) == 64 && offsetof(Shared, status) == 64 + sizeof(Cfg), "DUEL13M block ABI");
static_assert(sizeof(Cfg) == 576 && sizeof(Status) == 1024 && sizeof(Shared) == 1664, "DUEL13M x86/x64 ABI");
template <class T> bool read(const T& src, T& dst) {
    for (unsigned i = 0; i < 4; ++i) {
        const auto a = src.seq;
        if (a & 1) continue;
        std::atomic_thread_fence(std::memory_order_acquire);
        std::memcpy(&dst, &src, sizeof(T));
        std::atomic_thread_fence(std::memory_order_acquire);
        if (a == src.seq && !(a & 1)) return true;
    }
    return false;
}
template <class T> void write(T& dst, const T& src) {
    uint32_t n = dst.seq;
    if (n & 1) ++n;
    dst.seq = n + 1;
    std::atomic_thread_fence(std::memory_order_seq_cst);
    std::memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&src) + 4, sizeof(T) - 4);
    std::atomic_thread_fence(std::memory_order_release);
    dst.seq = n + 2;
}
inline bool fresh(uint64_t stamp, uint64_t now, uint64_t freq, unsigned ms = 100) {
    return freq && stamp && now >= stamp && now - stamp <= freq * ms / 1000;
}
inline const Actor* find(const Actor* a, unsigned n, const Key& k) {
    for (unsigned i = 0; i < n && i < Actors; ++i)
        if (a[i].key == k) return a + i;
    return nullptr;
}
// Offline-derived test-build estimates, JA units at unit scale. See CONTACT_FIT_v001.json. (unchanged from v4)
inline bool band(unsigned a, unsigned b, float& lo, float& hi) {
    static const float l[3][3] = {{34, 35, 52}, {41, 39, 53}, {38, 38, 56}};
    static const float h[3][3] = {{56, 56, 72}, {62, 61, 72}, {60, 60, 72}};
    if (a == 10 && b == 10) {
        lo = 30;
        hi = 43;
        return true;
    } // Fists and forearms meet at 0.95 - 1.1 m (36 units a metre)
    if (a < 2 || a > 4 || b < 2 || b > 4) return false;
    lo = l[a - 2][b - 2];
    hi = h[a - 2][b - 2];
    return true;
}
inline bool fit(unsigned a, unsigned b, float squared) {
    float lo = 0, hi = 0;
    if (!band(a, b, lo, hi) || !std::isfinite(squared)) return false;
    return squared >= lo * lo && squared <= hi * hi;
}
// v4 admission geometry (13l), kept for Cfg.admit==0 and for the unlocked receiver path.
inline bool geometry(const Actor& a, const Actor& b) {
    float d = 0;
    for (int i = 0; i < 3; ++i) {
        const float x = a.origin[i] - b.origin[i];
        d += x * x;
    }
    if (!fit(a.shape, b.shape, d) || std::abs(a.origin[2] - b.origin[2]) > 18 || a.speed > 36 || b.speed > 36)
        return false;
    const float dx = b.origin[0] - a.origin[0], dy = b.origin[1] - a.origin[1], len = std::sqrt(dx * dx + dy * dy);
    return len > 1 && std::isfinite(a.yaw) && std::isfinite(b.yaw) &&
           (std::cos(a.yaw) * dx + std::sin(a.yaw) * dy) / len > .64f &&
           (-std::cos(b.yaw) * dx - std::sin(b.yaw) * dy) / len > .64f;
}
// Executed by the JA producer, re-checked by the K2 receiver on the lock) ----
constexpr float Pi = 3.14159265358979f;
inline float wrap_pi(float a) {
    if (!std::isfinite(a)) return a;
    a = std::fmod(a + Pi, 2 * Pi);
    if (a < 0) a += 2 * Pi;
    return a - Pi;
}
inline double smooth01(double t) {
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return t * t * (3.0 - 2.0 * t);
}
// Bounded turn curve: yaw0 -> yaw1 by the shortest arc, smoothstep over the blend-in. T = elapsed/in_ms.
inline float turn_yaw(float yaw0, float yaw1, double t) {
    return wrap_pi(yaw0 + wrap_pi(yaw1 - yaw0) * float(smooth01(t)));
}
// Re-based curve for a late observer that first sees the lock at t0 (the K2 receiver): continuous at t0, equal to the
// shared curve's endpoint at t>=1.
inline double rebased(double t, double t0) {
    const double s0 = smooth01(t0), s = smooth01(t);
    return s0 >= .999999 ? 1.0 : std::fmin(1.0, std::fmax(0.0, (s - s0) / (1.0 - s0)));
}
struct Plan {
    const char* why = nullptr;
    float dist = 0, after = 0, lo = 0, hi = 0, dz = 0, turn[2]{}, move = 0;
    float target[2][3]{};
    float yaw1[2]{};
};
// oa/ob: JA origins (units); body_a/body_b: the body yaw K2 displays (radians). The slot moves EACH side by at most
// slot_max units along the horizontal pair line toward the band midpoint; the caller validates the paths.
inline Plan plan(unsigned shape_a, unsigned shape_b, const float* oa, const float* ob, float body_a, float body_b,
                 unsigned max_turn_deg, bool slot, float slot_max) {
    Plan p{};
    float d2 = 0;
    for (int i = 0; i < 3; ++i) {
        const float x = oa[i] - ob[i];
        d2 += x * x;
    }
    p.dist = std::sqrt(d2);
    p.dz = oa[2] - ob[2];
    for (int i = 0; i < 3; ++i) {
        p.target[0][i] = oa[i];
        p.target[1][i] = ob[i];
    }
    if (!band(shape_a, shape_b, p.lo, p.hi) || !std::isfinite(d2)) {
        p.why = "identity_or_weapon_shape";
        return p;
    }
    if (std::abs(p.dz) > 18) {
        p.why = "height";
        return p;
    }
    const float dx = ob[0] - oa[0], dy = ob[1] - oa[1], h = std::sqrt(dx * dx + dy * dy);
    if (!(h > 1) || !std::isfinite(body_a) || !std::isfinite(body_b)) {
        p.why = "distance_low";
        p.after = p.dist;
        return p;
    }
    const float line = std::atan2(dy, dx);
    p.turn[0] = std::abs(wrap_pi(line - body_a)) * 180.f / Pi;
    p.turn[1] = std::abs(wrap_pi(line + Pi - body_b)) * 180.f / Pi;
    if (p.turn[0] > float(max_turn_deg)) {
        p.why = "turn_a";
        p.after = p.dist;
        return p;
    }
    if (p.turn[1] > float(max_turn_deg)) {
        p.why = "turn_b";
        p.after = p.dist;
        return p;
    }
    float s = 0;
    if (slot && slot_max > 0) {
        const float mid = .5f * (p.lo + p.hi);
        // horizontal correction so that hypot(h-2s,dz)==mid (dz is unchanged by a horizontal slot)
        const float want = mid * mid > p.dz * p.dz ? std::sqrt(mid * mid - p.dz * p.dz) : 0.f;
        s = .5f * (h - want);
        if (s > slot_max) s = slot_max;
        if (s < -slot_max) s = -slot_max;
        if (std::abs(s) < .25f) s = 0;
    }
    p.move = s;
    const float ux = dx / h, uy = dy / h;
    p.target[0][0] = oa[0] + ux * s;
    p.target[0][1] = oa[1] + uy * s;
    p.target[1][0] = ob[0] - ux * s;
    p.target[1][1] = ob[1] - uy * s;
    const float nh = h - 2 * s;
    p.after = std::sqrt(nh * nh + p.dz * p.dz);
    p.yaw1[0] = line;
    p.yaw1[1] = wrap_pi(line + Pi);
    if (p.after < p.lo)
        p.why = "distance_low";
    else if (p.after > p.hi)
        p.why = "distance_high";
    return p;
}
// K2 re-check of a lock receipt: the published targets must still fit the rows (distance band and height).
inline const char* lock_geometry(const Actor& a, const Actor& b, const Lock& l) {
    float d = 0;
    for (int i = 0; i < 3; ++i) {
        const float x = l.target[0][i] - l.target[1][i];
        d += x * x;
    }
    if (std::abs(l.target[0][2] - l.target[1][2]) > 18) return "lock_height";
    if (!fit(a.shape, b.shape, d)) return "lock_distance";
    for (int i = 0; i < 2; ++i)
        if (!std::isfinite(l.yaw1[i]) || !std::isfinite(l.yaw0[i])) return "lock_yaw";
    return nullptr;
}
// A native transition may have fractional weight on its first animated ticks. Keep presentation at zero until BOTH
// cursors progress; fractional valid native weights are not a fault.
inline int native_probe(float initial, float previous, float cursor, float weight) {
    if (!std::isfinite(cursor) || cursor < 0 || cursor + .001f < previous || !std::isfinite(weight) || weight < 0 ||
        weight > 1.01f)
        return -1;
    return cursor > initial + .0001f && weight > .001f ? 1 : 0;
}
inline bool block_native_hit(bool guarding, bool readable, uint32_t attacker, uint32_t a, uint32_t b) {
    return guarding && (!readable || (attacker & 0x7fffffffu) == a || (attacker & 0x7fffffffu) == b);
}
inline kja_duelfx::Config policy(const Cfg& c) {
    kja_duelfx::Config p;
    p.enabled = c.on != 0;
    p.melee = c.melee != 0;
    p.first_person_arms = false;
    p.trace = c.trace != 0;
    p.chance_pct = c.chance;
    p.pair_cooldown_ms = c.pair_cd;
    p.roll_cooldown_ms = c.roll_cd;
    p.duration_ms = c.duration;
    p.blend_in_ms = c.in_ms;
    p.blend_out_ms = c.out_ms;
    return p;
}
// A confirmed first saber/melee hit from the paired opponent may supply the ordinary pain pose underneath this bounded
// presentation. A second hit, foreign hit, death, stale key or hard animation blocker still interrupts.
struct PairPain {
    bool first[2]{}, interrupted = false;
    void reset() {
        first[0] = first[1] = false;
        interrupted = false;
    }
    bool hit(unsigned side, bool from_pair) {
        if (side > 1) return false;
        if (!from_pair || first[side]) {
            interrupted = true;
            return false;
        }
        first[side] = true;
        return true;
    }
    bool allow(unsigned side, bool pending, bool same_key, uint64_t began, uint64_t now, unsigned duration,
               bool hard_safe, bool pain_ready) const {
        return side < 2 && pending && same_key && !interrupted && now >= began &&
               now - began < uint64_t(duration) + 250 && hard_safe && (pain_ready || first[side]);
    }
};
inline bool contact_ready(const Cfg& c, const Actor& a, const Actor& b) {
    if (c.contact_start) return true; // current native body/assets/ownership rechecked at receiver preflight
    const auto* ra = find(c.actors, c.count, a.key);
    const auto* rb = find(c.actors, c.count, b.key);
    return ra && rb && (ra->flags & Ready) && (rb->flags & Ready) && ra->shape == a.shape && rb->shape == b.shape;
}
inline bool continuation(const Cfg& c, const Actor& a) {
    return (a.flags & (c.contact_start ? ExchangeSafe : Safe)) != 0;
}
inline bool locked_pair(const Status& s, const Request& q, const Actor& a, const Actor& b) {
    return s.lock_event == q.event && q.event && s.request.event == q.event && a.key == q.side[0].key &&
           b.key == q.side[1].key && (a.flags & MotionLocked) && (b.flags & MotionLocked);
}
// Same receiver predicates, named for offline execution and precise diagnostics. With Cfg.admit the locked pair is
// checked on the lock receipt (the v4 still/facing test is what the lock itself establishes); an unlocked request keeps
// the v4 test.
inline const char* request_reason(const Cfg& c, const Status& s, const Request& q, uint64_t now, uint64_t freq) {
    if (!c.on) return "scope_or_view";
    if (q.host != c.host || q.area != c.area) return "host_or_area";
    if (q.producer_session != s.session) return "producer_session";
    if (q.config_session != c.session || q.config_revision != c.revision || q.chance_pct != c.chance)
        return "config_identity";
    if (!fresh(q.qpc, now, freq)) return "request_stale";
    if (q.variant < 1 || q.variant > 5) return "variant"; // The five K2 stock exchange rows (13m: rows 1 and 3 only)
    const auto* a = find(s.actors, s.count, q.side[0].key);
    const auto* b = find(s.actors, s.count, q.side[1].key);
    if (!a || !b) return "actor_key_or_equipment";
    if (!continuation(c, *a) || !continuation(c, *b)) return "actor_pain_lock_hold_or_death";
    if (c.admit && c.pair_lock && s.admit >= 2) {
        if (!locked_pair(s, q, *a, *b) || s.lock.event != q.event) return "lock_receipt";
        if (const char* why = lock_geometry(*a, *b, s.lock)) return why;
    } else if (!geometry(*a, *b))
        return "contact_fit_facing_or_motion";
    if (!c.melee && ((a->flags | b->flags) & Melee)) return "melee_off";
    return nullptr;
}
// DUEL13M reason tables (ids shared by both processes; names are the log words) ----
inline const char* const* reason_names() {
    static const char* const n[Reasons] = {"none",
                                           "entity",
                                           "player_pair_required",
                                           "scope_view_or_off",
                                           "exchange_pending",
                                           "stale_config",
                                           "legacy_attack_required",
                                           "identity_or_weapon_shape",
                                           "dead",
                                           "body_scope",
                                           "weapon",
                                           "saber_in_flight",
                                           "airborne",
                                           "pain_debounce",
                                           "real_saber_lock",
                                           "lock_break_or_superbreak",
                                           "knockdown",
                                           "pain_animation",
                                           "stabback",
                                           "held",
                                           "yielding_or_nonblocking",
                                           "not_hostile",
                                           "facing",
                                           "contact_fit_facing_or_motion",
                                           "dash_or_sprint",
                                           "force_speed",
                                           "speed_high",
                                           "roll",
                                           "cartwheel",
                                           "kick",
                                           "flip_or_special_jump",
                                           "knockback",
                                           "distance_low",
                                           "distance_high",
                                           "height",
                                           "turn_a",
                                           "turn_b",
                                           "slot_blocked",
                                           "melee_off",
                                           "not_lockable",
                                           "legacy_native_ready",
                                           "duplicate",
                                           "cooldown",
                                           "busy",
                                           "capacity",
                                           "chance_reject",
                                           "ledger_other",
                                           "npc_pair_off"};
    return n;
}
inline unsigned reason_id(const char* why) {
    if (!why) return 0;
    const auto* n = reason_names();
    for (unsigned i = 1; i < Reasons; ++i)
        if (!std::strcmp(n[i], why)) return i;
    return 46;
}
inline const char* const* release_names() {
    static const char* const n[Releases] = {"other",
                                            "config_scope_or_stale",
                                            "bridge_session",
                                            "receiver_end_or_refusal",
                                            "request_timeout",
                                            "lock_scope_or_hit",
                                            "receiver_end_or_deadline",
                                            "lock_identity_safety_or_displacement",
                                            "lock_acquire",
                                            "owner_different_action",
                                            "owner_force_action",
                                            "foreign_or_second_hit",
                                            "producer_release",
                                            "slot_blocked",
                                            "",
                                            ""};
    return n;
}
inline unsigned release_id(const char* why) {
    if (!why) return 0;
    const auto* n = release_names();
    for (unsigned i = 1; i < 14; ++i)
        if (!std::strcmp(n[i], why)) return i;
    return 0;
}
inline const char* source_name(unsigned s) {
    static const char* const n[5] = {"none", "S1_inhand", "S2_trace", "S3_damage", "S4_parry"};
    return s < 5 ? n[s] : "none";
}
// Receiver state machine. It never rolls. A commit is a receipt for BOTH pose writes.
enum class Stage { idle, starting, playing };
struct Controller {
    Stage stage = Stage::idle;
    uint64_t began = 0;
    uint32_t seen = 0, render_frame = 0, rendered = 0;
    bool committed = false;
    void reset() {
        stage = Stage::idle;
        began = 0;
        render_frame = rendered = 0;
        committed = false;
    }
    bool begin(uint32_t seq, uint64_t now, bool preflight) {
        if (stage != Stage::idle || !seq || seq == seen) return false;
        seen = seq;
        if (!preflight) return false;
        stage = Stage::starting;
        began = now;
        rendered = 0;
        committed = false;
        return true;
    }
    bool progress(bool a, bool b, uint64_t now) {
        if (stage == Stage::idle || now < began) return false;
        if (stage == Stage::starting && a && b) stage = Stage::playing;
        return stage == Stage::playing;
    }
    bool expired(uint64_t now, unsigned duration) const {
        return stage != Stage::idle && (now < began || now - began >= duration);
    }
    bool timed_out(uint64_t now) const { return stage == Stage::starting && (now < began || now - began > 250); }
    float weight(const Cfg& cfg, uint64_t now) const {
        return stage == Stage::playing && now >= began ? float(kja_duelfx::blend(policy(cfg), now - began)) : 0.f;
    }
    bool applied(unsigned side, uint32_t frame, unsigned required = 3) {
        if (stage != Stage::playing || side > 1) return false;
        if (render_frame != frame) {
            render_frame = frame;
            rendered = 0;
        }
        rendered |= 1u << side;
        if (!committed && (rendered & required) == required) {
            committed = true;
            return true;
        }
        return false;
    }
};
inline kja_duelfx::Timeline timeline(unsigned variant, unsigned shape, bool attack) {
    kja_duelfx::Timeline t;
    // Rows 2/4/5 run both bodies on one uniform clock: BioWare authored each attack and its parry on the same 1.466670 s
    // clock (contacts c2p2 .967 / c2p4 .333 .600 .867 / c2p5 .300 s), as K2 itself plays them. Rows 1 and 3 keep their
    // inspected markers.
    if (shape == 10 || variant == 2 || variant == 4 || variant == 5) {
        for (unsigned i = 1; i < 4; ++i) t.source[i] = t.target[i] * t.source[4];
        return t;
    }
    if (variant == 3) t.source[3] = 1.2;
    if (variant == 1 && shape == 4 && attack) t.source[2] = .733333;
    return t;
}
inline float rate(const kja_duelfx::Timeline& t, double phase, unsigned ms) {
    for (unsigned i = 1; i < 5; ++i)
        if (phase < t.target[i])
            return float((t.source[i] - t.source[i - 1]) / (t.target[i] - t.target[i - 1]) * 1000.0 / ms);
    return 1.f;
}
} // namespace
