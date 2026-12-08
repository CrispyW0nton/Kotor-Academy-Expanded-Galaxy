#pragma once
// Dynamic JKA ranged tactics for JA-owned HOSTILE ranged grants (mining droids first). Shared pure header: the
// grant-flag pack (K2 bridge) / unpack (JA game) and the per-think tactic step that the JA glue
// (kja_enemyai_ENEMYAI04_v001.inl) drives. No engine, no Windows, no globals.
//
// Transport (no ABI change; kja_npc_ENEMY01_v002.h stays frozen): kja_npc_grant.flags of a hostile ranged grant.
//   bit 6 Tactics ENEMYAI04 owns locomotion + fire cadence (JKA stormtrooper AI still aims, picks targets, fires)
//   bit 7 React hit reactions (side-step + fire interrupt on a K2 HP drop)
//   bits 8-11 band range tolerance in 0.5 m units (0 = auto: max(2 m, 0.3 x range))
//   bits 16-21 range preferred distance to the target in 0.5 m units (1..63)
//   bits 22-25 burst shots per burst (0 = no burst limit)
//   bits 26-29 cooldown pause after a burst in 250 ms units
//   bits 30-31 spacing 0 off, 1 = 1.5 m, 2 = 2.5 m, 3 = 3.5 m to other JA-owned hostiles (and no line-ups)
// Allies (flag 32) use flags>>16 for their follow radius, so Tactics is never set on, nor decoded from, an ally grant.
// An old JA ignores bits 6..15/16..31 of a hostile grant; an old bridge never sets them. K2 keeps the d20, damage,
// death and loot: nothing here touches CB01 verdicts.
#include <cstdint>
#include <cmath>

namespace kja_eai04 {
constexpr uint32_t Tactics = 0x40u, React = 0x80u,
                   AllyBit = 32u;    // AllyBit == kja_companion::Ally (asserted in the tests)
constexpr uint32_t KnownLow = 0x3fu; // ENEMY01 grant flags 1..16 + Ally 32
struct Params {
    float range_m = 8.f, band_m = 0.f;
    unsigned burst = 3, cooldown_ms = 1500;
    float spacing_m = 2.5f;
    bool react = true;
};
inline unsigned clampu(int v, int lo, int hi) {
    return unsigned(v < lo ? lo : v > hi ? hi : v);
}
inline int roundi(float v) {
    return int(std::floor(v + .5f));
}
inline unsigned spacing_code(float m) {
    return m <= 0.f ? 0u : m < 2.f ? 1u : m < 3.f ? 2u : 3u;
}
inline float spacing_m(unsigned code) {
    return code == 0 ? 0.f : code == 1 ? 1.5f : code == 2 ? 2.5f : 3.5f;
}
inline uint32_t pack(const Params& p) {
    const unsigned range = clampu(roundi(p.range_m * 2.f), 1, 63), band = clampu(roundi(p.band_m * 2.f), 0, 15);
    const unsigned burst = clampu(int(p.burst), 0, 15), cool = clampu(roundi(float(p.cooldown_ms) / 250.f), 0, 15);
    return Tactics | (p.react ? React : 0u) | (band << 8) | (range << 16) | (burst << 22) | (cool << 26) |
           (spacing_code(p.spacing_m) << 30);
}
inline bool active(uint32_t flags) {
    return (flags & Tactics) && !(flags & AllyBit);
}
inline Params unpack(uint32_t flags) {
    Params p;
    if (!active(flags)) return p;
    p.react = (flags & React) != 0;
    p.band_m = float((flags >> 8) & 15u) * .5f;
    p.range_m = float((flags >> 16) & 63u) * .5f;
    if (p.range_m < .5f) p.range_m = .5f;
    p.burst = (flags >> 22) & 15u;
    p.cooldown_ms = ((flags >> 26) & 15u) * 250u;
    p.spacing_m = spacing_m(flags >> 30);
    return p;
}
inline float band(const Params& p) {
    return p.band_m > 0.f ? p.band_m : (p.range_m * .3f > 2.f ? p.range_m * .3f : 2.f);
}

// tactic step -------------------------------------------------------------------------------------------------
// Times are JA level.time ms; positions are K2/JA metres in the world XY plane, relative to the NPC itself.
enum Phase : int { P_HOLD = 0, P_ADVANCE, P_RETREAT, P_STRAFE, P_REPOSITION, P_REACT, P_SPACING, P_COUNT };
inline const char* phase_name(int p) {
    static const char* n[] = {"hold", "advance", "retreat", "strafe", "reposition", "react", "spacing"};
    return p >= 0 && p < P_COUNT ? n[p] : "?";
}
constexpr int ReactMs = 350, ReactFireMs = 450, HiddenMs = 500, SearchRetryMs = 1000, GoalMs = 2500,
              VisibleClearMs = 300;
constexpr float GoalReachedM = .4f, LaneM = 1.f, RetreatSpeed = .6f, StrafeSpeed = .5f, SpacingSpeed = .8f,
                SeparationWeight = 3.f;
struct Neighbor {
    float x = 0, y = 0;
};
struct In {
    int now = 0;
    float tx = 0, ty = 0;     // target (e->enemy) relative to the NPC
    bool visible = true;      // clear line of fire to the target
    int hp = 0;               // K2 HP mirror (grant.hp): a drop is a hit
    int shots = 0;            // shots fired since the previous step (JA weaponTime rises)
    unsigned strafe_ms = 600; // ENEMY02 strafe window (grant reserved[3]); 0 = no strafing
    Neighbor nb[8];
    int nnb = 0; // other JA-owned hostiles relative to the NPC
    bool goal = false;
    float gx = 0, gy = 0;     // reposition goal relative to the NPC (glue-owned absolute point)
    float r1 = .5f, r2 = .5f; // uniform [0,1) draws (JA Q_flrand; fixed in tests)
};
struct State {
    uint32_t id = 0, epoch = 0;
    bool init = false;
    int range_mode = 0; // +1 closing in, -1 backing off, 0 in band (hysteresis to the band centre)
    int strafe_sign = 1, strafe_until = 0, next_strafe = 0;
    int shots = 0, cooldown_until = 0;
    int last_hp = 0, react_until = 0, react_sign = 1;
    int hidden_since = -1, visible_since = 0;
    bool goal = false;
    int goal_until = 0, search_at = 0;
    int phase = P_HOLD, phase_since = 0;
    uint32_t bursts = 0, shots_total = 0, reacts = 0, repositions = 0, searches = 0, strafes = 0, advances = 0,
             retreats = 0, spacing = 0, blocked = 0;
};
struct Out {
    float mx = 0, my = 0, speed = 1.f; // desired world move direction (unit or zero) and speed fraction
    bool block_fire = false, search = false, burst_end = false, reacted = false, phase_changed = false;
    int phase = P_HOLD, prior = P_HOLD;
};
// The glue found (or did not find) a visible point after Out.search.
inline void set_goal(State& s, int now) {
    s.goal = true;
    s.goal_until = now + GoalMs;
    ++s.repositions;
}
// The glue could not step in any candidate direction: flip the strafe side and re-plan sooner.
inline void blocked(State& s, int now) {
    ++s.blocked;
    s.strafe_sign = -s.strafe_sign;
    if (s.next_strafe > now + 250) s.next_strafe = now + 250;
}

inline Out step(const Params& p, const In& in, State& s) {
    Out o;
    const int now = in.now;
    const float d = std::sqrt(in.tx * in.tx + in.ty * in.ty);
    const float ux = d > 1e-3f ? in.tx / d : 1.f, uy = d > 1e-3f ? in.ty / d : 0.f, px = -uy,
                py = ux; // dir to target, its left perpendicular
    if (!s.init) {
        s.init = true;
        s.last_hp = in.hp;
        s.strafe_sign = in.r1 < .5f ? -1 : 1;
        s.next_strafe = now;
        s.phase_since = now;
        s.visible_since = now;
    }
    // Hit reaction (Cooper, Game Anim p.190: small hits must not root the actor): a short side-step that interrupts the
    // burst, never a stun lock. K2 already applied the damage; only the HP mirror is read.
    if (p.react && in.hp < s.last_hp) {
        s.react_until = now + ReactMs;
        s.react_sign = in.r2 < .5f ? -1 : 1;
        s.shots = 0;
        if (s.cooldown_until < now + ReactFireMs) s.cooldown_until = now + ReactFireMs;
        ++s.reacts;
        o.reacted = true;
    }
    s.last_hp = in.hp;
    // Burst fire with cooldowns (the JKA AI keeps aiming; only the trigger is held).
    if (in.shots > 0) {
        s.shots += in.shots;
        s.shots_total += unsigned(in.shots);
        if (p.burst && s.shots >= int(p.burst)) {
            s.shots = 0;
            s.cooldown_until = now + int(float(p.cooldown_ms) * (.8f + .4f * in.r1));
            ++s.bursts;
            o.burst_end = true;
        }
    }
    o.block_fire = now < s.cooldown_until || now < s.react_until;
    // Line of sight: hidden for HiddenMs -> ask the glue for a visible point (at most once per SearchRetryMs).
    if (in.visible) {
        if (s.hidden_since >= 0) {
            s.hidden_since = -1;
            s.visible_since = now;
        }
    } else if (s.hidden_since < 0)
        s.hidden_since = now;
    if (s.goal) {
        const float g = in.goal ? std::sqrt(in.gx * in.gx + in.gy * in.gy) : 0.f;
        if (!in.goal || g < GoalReachedM || now >= s.goal_until ||
            (in.visible && now - s.visible_since >= VisibleClearMs))
            s.goal = false;
    }
    if (!s.goal && s.hidden_since >= 0 && now - s.hidden_since >= HiddenMs && now >= s.search_at) {
        o.search = true;
        s.search_at = now + SearchRetryMs;
        ++s.searches;
    }
    float ax = 0, ay = 0;
    int phase = P_HOLD;
    if (now < s.react_until) {
        ax = px * float(s.react_sign) - ux * .35f;
        ay = py * float(s.react_sign) - uy * .35f;
        phase = P_REACT;
    } else if (s.goal && in.goal) {
        const float g = std::sqrt(in.gx * in.gx + in.gy * in.gy);
        ax = in.gx / g;
        ay = in.gy / g;
        phase = P_REPOSITION;
    } else {
        // Group spacing first: the nearest JA-owned hostile inside 2 x spacing picks the strafe side (away from it),
        // and one inside spacing suppresses strafing and halves range keeping so separation wins (no bunching on the
        // range ring).
        float nlat = 0.f, nbest = 1e9f;
        bool inside = false;
        for (int k = 0; k < in.nnb && k < 8; ++k) {
            const Neighbor& n = in.nb[k];
            const float nd = std::sqrt(n.x * n.x + n.y * n.y);
            if (nd < p.spacing_m) inside = true;
            if (nd < 2.f * p.spacing_m && nd < nbest) {
                nbest = nd;
                nlat = n.x * px + n.y * py;
            }
        }
        // Range keeping with hysteresis (Game AI Uncovered p.146: stay in a behaviour until a clear exit criterion).
        const float b = band(p);
        if (d > p.range_m + b)
            s.range_mode = 1;
        else if (d < p.range_m - b)
            s.range_mode = -1;
        else if ((s.range_mode > 0 && d <= p.range_m) || (s.range_mode < 0 && d >= p.range_m))
            s.range_mode = 0;
        // Strafe windows alternate with short planted windows so the movement reads as deliberate, not jitter.
        if (in.strafe_ms && now >= s.next_strafe) {
            if (p.spacing_m > 0.f && nbest < 1e8f)
                s.strafe_sign = nlat >= 0.f ? -1 : 1;
            else if (in.r1 < .55f)
                s.strafe_sign = -s.strafe_sign;
            const int run = int(float(in.strafe_ms) * (.7f + .6f * in.r2)),
                      plant = int(float(in.strafe_ms) * (.5f + .5f * in.r1));
            s.strafe_until = now + run;
            s.next_strafe = s.strafe_until + plant;
            ++s.strafes;
        }
        const bool strafing = in.strafe_ms && now < s.strafe_until && !(inside && p.spacing_m > 0.f);
        const float keep = inside && p.spacing_m > 0.f ? .5f : 1.f;
        ax = ux * float(s.range_mode) * keep + (strafing ? px * float(s.strafe_sign) * .9f : 0.f);
        ay = uy * float(s.range_mode) * keep + (strafing ? py * float(s.strafe_sign) * .9f : 0.f);
        phase = s.range_mode > 0 ? P_ADVANCE : s.range_mode < 0 ? P_RETREAT : strafing ? P_STRAFE : P_HOLD;
        o.speed = s.range_mode < 0   ? RetreatSpeed
                  : s.range_mode > 0 ? 1.f
                                     : StrafeSpeed; // strafe steps, never a sprint
    }
    // Group spacing and no line-ups (Game AI Uncovered p.55: spread enemies instead of all homing on the player).
    if (phase != P_REACT && p.spacing_m > 0.f) {
        bool spaced = false;
        for (int k = 0; k < in.nnb && k < 8; ++k) {
            const Neighbor& n = in.nb[k];
            const float nd = std::sqrt(n.x * n.x + n.y * n.y);
            if (nd > 1e-3f && nd < p.spacing_m) {
                const float w = (p.spacing_m - nd) / p.spacing_m * SeparationWeight;
                ax -= n.x / nd * w;
                ay -= n.y / nd * w;
                spaced = true;
            }
            const float along = n.x * ux + n.y * uy,
                        lat = n.x * px + n.y * py; // a neighbour between me and the target blocks my feature
            if (along > .5f && along < d - .5f && std::fabs(lat) < LaneM) {
                const float side = lat >= 0.f ? -1.f : 1.f;
                ax += px * side * 1.2f;
                ay += py * side * 1.2f;
                spaced = true;
            }
        }
        if (spaced && (phase == P_HOLD || phase == P_STRAFE)) {
            phase = P_SPACING;
            o.speed = SpacingSpeed;
        }
    }
    const float m = std::sqrt(ax * ax + ay * ay);
    if (m < .2f) {
        ax = ay = 0;
        if (phase == P_SPACING) phase = P_HOLD;
    } else {
        ax /= m;
        ay /= m;
    }
    o.mx = ax;
    o.my = ay;
    o.phase = phase;
    o.prior = s.phase;
    if (phase != s.phase) {
        o.phase_changed = true;
        s.phase = phase;
        s.phase_since = now;
        if (phase == P_ADVANCE)
            ++s.advances;
        else if (phase == P_RETREAT)
            ++s.retreats;
        else if (phase == P_SPACING)
            ++s.spacing;
    }
    return o;
}
}
