// The native adapter is mines_native_MINES01_v001.h; selection/dispatch reuse INT03/INT04 (Kind::mine, Cls::mine).
//
// K2 decides everything (native evidence, disassembly + read-only disassembly re/seams_v001*.txt).
//  - Disarm / Recover: the native trigger action menu (CSWCTrigger::BuildTrapActionMenu 0x87E8A0: g0 "Disable Mine" TLK
//    370 -> OnDisableMineAction 0x87F2D0, only when the trap is hostile (+0x114) and Demolitions is usable; g1 "Recover
//    Mine" TLK 1531 -> OnRecoverMineAction 0x87F330) run through INT04's exact dispatch. The server queues action
//    0x19/0x1A (UseSkillAction 0x57B280 -> QueueMineActions 0x5680D0); AIActionDisarmMine 0x5B43C0 /
//    AIActionRecoverMine 0x5B3380 walk up, play a 4.5 s animation with a 4500 ms GUI timing bar, roll Demolitions (take
//    20 out of combat, d20 in combat) and on a disarm failure by more than 10 fire the trap at the disarmer. None of
//    that is reimplemented here.
//  - Shooting: a qualified blaster bolt hit asks K2 to run the trap exactly as AIActionDisarmMine's severe-failure tail
//    does (0x5B501B..0x5B50E4): CScriptEvent type 0xC, SetObjectID(0, shooter), AddEventDeltaTime(0, 0, shooter, mine,
//    10, ev). CSWSTrigger::EventHandler 0x61F170 then calls FireOrDisarmTrap 0x622930 (CanCreatureTriggerTrap, key
//    check, OnTrapTriggered
//    + trap script, one-shot removal). The trap script decides damage, area and targets.
//  - Detection: a trap is visible to the player exactly when CSWSTrigger::AIUpdate 0x61E360 and the replication gate
//    CSWSMessage::IsObjectRelevantToViewer 0x63DD30 say so: TrapDetected (+0x308) || same faction || reputation >= 90 ||
//    the player is in the trap's detected-by list (+0x2E8/+0x2EC). Undetected mines are never replicated, never focus
//    candidates (IsFocusCandidate 0x57BB90) and never qualify for a bolt hit.
#pragma once
#include "interact_lease_core_INT04_v001.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kja_mines01 {
constexpr uint32_t none = 0x7f000000u;
constexpr uint32_t npc_marker = 0xe2020000u; // VFX01 reserved2 of NPC trooper shots (kja_vfx_VFX01_v002.cpp npcSeed)

struct Config {
    bool enabled = false; // [kja] mines01
    bool interact = true; // [kja] mines01_interact: Disarm / Recover through the INT03/INT04 selector, prompt and lease
    bool bolts = true;    // [kja] mines01_bolts: a qualified blaster bolt hit asks K2 to fire the trap (needs vfx01=1)
    bool shoot_party =
        false;           // [kja] mines01_shoot_party: also party-set mines (event int0=1 waives K2's faction check)
    bool los = true;     // [kja] mines01_bolt_los: K2 HasLineOfSight(player, mine) must also hold for a bolt hit
    float reach_m = 4.f; // [kja] mines01_reach_dm: INT03 reach for mines (K2's own action walks up to the mine)
    float radius_m =
        .40f;             // [kja] mines01_hit_radius_cm: the published mine volume, a vertical cylinder around the mine
    float up_m = .45f;    // [kja] mines01_hit_up_cm: above the mine position
    float down_m = .25f;  // [kja] mines01_hit_down_cm: below it (JA floor vs K2 walkmesh tolerance)
    float range_m = 60.f; // [kja] mines01_bolt_range_m: mines farther from the player are never considered
    uint32_t stall_ms =
        7000; // [kja] mines01_stall_ms: hold stall for a mine action (K2's timing bar holds the queue 4.5 s)
    uint32_t timeout_ms =
        16000;                 // [kja] mines01_timeout_ms: hold timeout for a mine action (approach + 4.5 s + recovery)
    uint32_t rate_per_s = 4;   // [kja] mines01_rate: detonation requests per second (token bucket, burst = rate)
    uint32_t pending_ms = 750; // a qualified hit waits at most this long for an unpaused, VM-idle game-thread frame
};

// weapons and events ----
// KJA_W_PISTOL..KJA_W_HEAVY (kja_equipment_v001.h: 6 pistol, 7 rifle, 8 repeater, 9 sniper, 10 heavy). Grenades (11),
// sabers and melee are out of scope.
inline bool blaster(uint32_t weapon_class) {
    return weapon_class >= 6 && weapon_class <= 10;
}
enum class Ev : uint8_t { fire = 1, move, impact, deflect, swing, end }; // kja_vfx_kind
struct Event {
    uint32_t kind = 0, projectile = 0, owner = none, weapon_class = 0, flags = 0, epoch = 0, reserved2 = 0;
    float pos[3]{}, end[3]{};
    bool hitscan() const { return (flags & 2u) != 0; }
};
enum class Reject : uint8_t { ok, owner, npc, weapon, kind, untracked, spent, invalid, full };
inline const char* reject_name(Reject r) {
    static const char* n[] = {"ok", "owner", "npc", "weapon", "kind", "untracked", "spent", "invalid", "full"};
    return unsigned(r) < 9 ? n[unsigned(r)] : "?";
}
inline bool finite3(const float* v) {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

// One straight piece of a bolt's flight in K2 metres: from the previous JA position to the next one (or the hitscan
// end). JA's own world collision ended the flight at the last point, so every segment is already line-of-sight in JA's
// world.
struct Segment {
    uint32_t projectile = 0, epoch = 0;
    float a[3]{}, b[3]{};
    bool last = false;
};

// Player bolts in flight (FIRE seen this epoch). A bolt that detonated a mine is spent: one detonation per bolt.
struct Tracks {
    struct T {
        uint32_t id = 0, epoch = 0, stamp = 0;
        float p[3]{};
        bool live = false, spent = false;
    };
    static constexpr int capacity = 48;
    T t[capacity];
    uint32_t epoch = 0, clock = 0;
    unsigned evicted = 0;
    void reset(uint32_t e) {
        for (auto& x : t) x = T{};
        epoch = e;
    }
    T* find(uint32_t id) {
        for (auto& x : t)
            if (x.live && x.id == id) return &x;
        return nullptr;
    }
    T* slot() {
        T* best = &t[0];
        for (auto& x : t) {
            if (!x.live) return &x;
            if (x.stamp < best->stamp) best = &x;
        }
        ++evicted;
        return best;
    }
    void spend(uint32_t id) {
        if (T* x = find(id)) x->spent = true;
    }
    // Feeds one VFX event. Returns true and fills `out` when the event closes a flight segment.
    bool feed(const Event& e, uint32_t player, Segment& out, Reject& why) {
        why = Reject::ok;
        if (e.epoch != epoch) reset(e.epoch);
        if (e.owner != player) {
            why = Reject::owner;
            return false;
        }
        if (e.reserved2 == npc_marker) {
            why = Reject::npc;
            return false;
        }
        if (!blaster(e.weapon_class)) {
            why = Reject::weapon;
            return false;
        }
        if (!finite3(e.pos)) {
            why = Reject::invalid;
            return false;
        }
        const Ev k = Ev(e.kind);
        if (k == Ev::fire) {
            if (e.hitscan()) { // the disruptor-style beam: one segment muzzle -> trace end
                if (!finite3(e.end)) {
                    why = Reject::invalid;
                    return false;
                }
                out = Segment{};
                out.projectile = e.projectile;
                out.epoch = e.epoch;
                out.last = true;
                for (int i = 0; i < 3; ++i) {
                    out.a[i] = e.pos[i];
                    out.b[i] = e.end[i];
                }
                return true;
            }
            T* x = find(e.projectile);
            if (!x) x = slot();
            *x = T{};
            x->id = e.projectile;
            x->epoch = e.epoch;
            x->live = true;
            x->stamp = ++clock;
            for (int i = 0; i < 3; ++i) x->p[i] = e.pos[i];
            return false;
        }
        if (k != Ev::move && k != Ev::impact && k != Ev::deflect && k != Ev::end) {
            why = Reject::kind;
            return false;
        }
        T* x = find(e.projectile);
        if (!x) {
            why = Reject::untracked;
            return false;
        } // never invent a start point for a bolt whose FIRE was not seen
        const bool closing = k == Ev::impact || k == Ev::end;
        if (x->spent) {
            if (closing) *x = T{};
            why = Reject::spent;
            return false;
        }
        out = Segment{};
        out.projectile = e.projectile;
        out.epoch = e.epoch;
        out.last = closing;
        for (int i = 0; i < 3; ++i) {
            out.a[i] = x->p[i];
            out.b[i] = e.pos[i];
            x->p[i] = e.pos[i];
        }
        x->stamp = ++clock;
        if (closing) *x = T{};
        return true;
    }
};

// the mine volume ----
// Segment a->b against the vertical cylinder |xy - c.xy| <= r, c.z - down <= z <= c.z + up (3D Math Primer: parametric
// p(t) = p0 + t d, and the overlap of per-axis entry/exit intervals). Returns the entry parameter in [0,1].
inline bool segment_hits(const float* a, const float* b, const float* c, float r, float up, float down, float& t_out) {
    if (!finite3(a) || !finite3(b) || !finite3(c) || !(r > 0) || !(up >= 0) || !(down >= 0)) return false;
    const float dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2];
    if (dx * dx + dy * dy + dz * dz > 200.f * 200.f) return false; // a corrupt jump, never a bolt step
    const float ox = a[0] - c[0], oy = a[1] - c[1];
    float lo = 0.f, hi = 1.f;
    const float A = dx * dx + dy * dy, C = ox * ox + oy * oy - r * r;
    if (A < 1e-10f) {
        if (C > 0) return false;
    } else {
        const float B = 2.f * (ox * dx + oy * dy), disc = B * B - 4.f * A * C;
        if (disc < 0) return false;
        const float s = std::sqrt(disc), t0 = (-B - s) / (2.f * A), t1 = (-B + s) / (2.f * A);
        lo = std::max(lo, t0);
        hi = std::min(hi, t1);
    }
    const float zlo = c[2] - down, zhi = c[2] + up;
    if (std::fabs(dz) < 1e-8f) {
        if (a[2] < zlo || a[2] > zhi) return false;
    } else {
        float z0 = (zlo - a[2]) / dz, z1 = (zhi - a[2]) / dz;
        if (z0 > z1) std::swap(z0, z1);
        lo = std::max(lo, z0);
        hi = std::min(hi, z1);
    }
    if (lo > hi) return false;
    t_out = lo;
    return true;
}

// detection and eligibility ----
// The native facts of one area trigger (filled by the adapter; built by hand in the tests).
struct Facts {
    uint32_t id = none;
    float pos[3]{NAN, NAN, NAN};
    float dist = INFINITY; // dist = to the player's feet
    bool trap = false, transition = false, same_area = false;
    bool detected_flag = false, same_faction = false, listed = false, party = false;
    int reputation = 0;
    bool rep_known = false;
};
// CSWSTrigger::AIUpdate 0x61E360 (the trap's visible animation for the player) and IsObjectRelevantToViewer 0x63DD30.
inline bool detected(const Facts& f) {
    return f.trap && !f.transition &&
           (f.detected_flag || f.same_faction || f.listed || (f.rep_known && f.reputation >= 90));
}
enum class Skip : uint8_t { ok, not_trap, area, range, undetected, party, done, los, no_client };
inline const char* skip_name(Skip s) {
    static const char* n[] = {"ok", "not_trap", "area", "range", "undetected", "party", "done", "los", "no_client"};
    return unsigned(s) < 9 ? n[unsigned(s)] : "?";
}
// Ledger: one detonation request per mine per session (VFX epoch + area). A new session starts on an area change, a
// load, a Live/JA ownership change or a player change (VFX01 bumps its epoch for each); a mine K2 destroyed is gone by
// then.
struct Ledger {
    static constexpr int capacity = 128;
    uint32_t epoch = 0, area = none, ids[capacity]{};
    int n = 0;
    unsigned refused_full = 0;
    bool session(uint32_t e, uint32_t a) {
        if (e == epoch && a == area) return false;
        epoch = e;
        area = a;
        n = 0;
        return true;
    }
    bool has(uint32_t id) const {
        for (int i = 0; i < n; ++i)
            if (ids[i] == id) return true;
        return false;
    }
    bool add(uint32_t id) {
        if (has(id)) return false;
        if (n >= capacity) {
            ++refused_full;
            return false;
        }
        ids[n++] = id;
        return true;
    }
};
inline Skip eligible(const Facts& f, const Ledger& L, const Config& cfg) {
    if (!f.trap || f.transition) return Skip::not_trap;
    if (!f.same_area) return Skip::area;
    if (!(f.dist <= cfg.range_m)) return Skip::range;
    if (!detected(f)) return Skip::undetected;
    if (f.party && !cfg.shoot_party) return Skip::party;
    if (L.has(f.id)) return Skip::done;
    return Skip::ok;
}
struct Hit {
    int index = -1;
    float t = 2.f;
    Skip why = Skip::ok;
};
// The first eligible mine along the segment. los(i) is the native line-of-sight test, run lazily for hit candidates
// only, in order along the bolt (a mine behind a K2 obstacle the JA world lacks is skipped; the next one may still
// qualify).
template <class Los>
Hit first_hit(const Segment& s, const Facts* m, int n, const Ledger& L, const Config& cfg, Los los,
              unsigned* skips = nullptr) {
    Hit out;
    if (!m || n <= 0) return out;
    struct C {
        float t;
        int i;
    };
    C c[64];
    int k = 0;
    for (int i = 0; i < n && i < 64; ++i) {
        float t;
        if (!segment_hits(s.a, s.b, m[i].pos, cfg.radius_m, cfg.up_m, cfg.down_m, t)) continue;
        const Skip why = eligible(m[i], L, cfg);
        if (why != Skip::ok) {
            if (skips) ++skips[unsigned(why)];
            continue;
        }
        c[k++] = {t, i};
    }
    std::sort(c, c + k, [&](const C& x, const C& y) { return x.t != y.t ? x.t < y.t : m[x.i].id < m[y.i].id; });
    for (int j = 0; j < k; ++j) {
        if (cfg.los && !los(c[j].i)) {
            if (skips) ++skips[unsigned(Skip::los)];
            continue;
        }
        out.index = c[j].i;
        out.t = c[j].t;
        return out;
    }
    return out;
}

// rate limit and pending requests ----
struct Rate {
    double tokens = -1;
    uint64_t last = 0;
    bool take(uint64_t now, uint32_t per_s) {
        if (!per_s) return false;
        const double cap = double(per_s);
        if (tokens < 0) {
            tokens = cap;
            last = now;
        }
        if (now > last) {
            tokens = std::min(cap, tokens + double(now - last) * cap / 1000.0);
            last = now;
        }
        if (tokens < 1.0) return false;
        tokens -= 1.0;
        return true;
    }
};
struct Request {
    uint32_t mine = none, projectile = 0;
    uint64_t since = 0;
    bool party = false;
    float t = 0;
};
struct Pending {
    static constexpr int capacity = 8;
    Request r[capacity];
    int n = 0;
    unsigned dropped = 0, expired = 0;
    void clear() { n = 0; }
    bool push(const Request& q) {
        if (n >= capacity) {
            ++dropped;
            return false;
        }
        r[n++] = q;
        return true;
    }
    void pop_front() {
        for (int i = 1; i < n; ++i) r[i - 1] = r[i];
        if (n) --n;
    }
    // Drop requests older than ms (counted as expired); keeps order.
    void expire(uint64_t now, uint32_t ms) {
        int k = 0;
        for (int i = 0; i < n; ++i) {
            if (now >= r[i].since && now - r[i].since > ms) {
                ++expired;
                continue;
            }
            r[k++] = r[i];
        }
        n = k;
    }
};
// Segment queue between the VFX observer (inside VFX01's tick) and the MINES01 frame (native reads under its own SEH).
struct Queue {
    static constexpr int capacity = 64;
    Segment s[capacity];
    int n = 0;
    unsigned dropped = 0;
    bool push(const Segment& x) {
        if (n >= capacity) {
            ++dropped;
            return false;
        }
        s[n++] = x;
        return true;
    }
    void clear() { n = 0; }
};

// the interaction hold for a mine action ----
// INT04 ends a hold after stall_ms without progress (feet, queue head, combat roll). K2's disarm/recover holds its
// queue on the PlayAnimation action for the whole 4.5 s timing bar (feet still, head unchanged). Mine holds use their
// own stall/timeout; everything else in the hold is INT04's.
inline kja_int04::HoldConfig hold_for_mine(const kja_int04::HoldConfig& base, const Config& cfg) {
    kja_int04::HoldConfig h = base;
    if (h.stall_ms) h.stall_ms = std::max(h.stall_ms, cfg.stall_ms);
    h.timeout_ms = std::max(h.timeout_ms, cfg.timeout_ms);
    return h;
}
}
