#pragma once
// "deliberate" droid tactics for JA-owned HOSTILE ranged grants. Shared pure header: the grant-flag pack (K2 bridge) /
// unpack (JA game), the per-think stance/leg controller, the turn-rate limiter and the leg-goal scoring that the JA
// glue (kja_enemyai_AIDROID02_v001.inl) drives. No engine, no Windows, no globals.
//
// Droids covered 94-117 m in 40-48 s (2.0-2.4 m/s, vs the K2 appearance.2da walk rate 1.5 m/s for
// Droid_Mining_Mark_One), strafed every ~1.1 s with a 55 % side flip, and a blocked step flipped the side again
// (blocked=99 in 35 s). The K2 body takes the JKA legs yaw, which swings +-22..45 deg with the strafe direction. This
// header adds style=deliberate.
//   * STANCE: planted, faces the target through a turn-rate cap, fires bursts only when aligned (fire cone) after a
//     short aim settle, then holds the trigger for the cooldown. The stance is committed for stance_ms (+-20 %) before
//     any voluntary reposition; urgent exits (target hidden, target inside the close ring) still need UrgentMinMs and a
//     finished burst.
//   * LEG: one short purposeful reposition to a scored point. Turn first, then walk forward at the native walk rate;
//     the leg ends at the goal, on a blocked step, or on its timeout (never a side flip). Fire is held while moving.
//   * FLINCH: a K2 HP drop interrupts the burst and pauses translation briefly; never a stun lock, never a side-step.
// Knowledge: Game AI Uncovered (Roberts ed.) p.146/pr.129 stay in a state until complete or a clear exit criterion
// (quick switching makes characters twitch); p.147/ pr.130 bursts run to completion, move a few seconds / stand a few
// seconds; p.54/pr.37 brief LOS breaks must not reset the attack; p.55/pr.38 spread enemies over unoccupied points,
// ranged ones further out; p.196/pr.179 score candidate points by LOS and distance, re-run on conditions; p.160/pr.143
// select a behaviour then run it, re-evaluating rarely. Game Anim (Cooper, 2nd ed.) p.104/pr.81 "avoid turning 180
// degrees" as a path priority and visible decision changes; p.172 foot sliding = speed/animation mismatch. Level Up!
// (Rogers) p.422 shooters keep distance; p.443 telegraph before firing.
//
// Transport (no ABI change; kja_npc_ENEMY01_v002.h stays frozen). Rides on an ENEMYAI04 Tactics grant (kja_eai04 bits).
//   flags bit 12 Deliberate
//   flags bits 13-15 turn-rate code: 45, 60, 75, 90, 105, 120, 150, 180 deg/s
//   reserved[1]>>16 ENEMY02 interval 250..10000 ms -> stance_ms
//   reserved[3]>>16 ENEMY02 cover radius 50..800 cm -> move speed in cm/s
//   reserved[3]&65535 strafe_ms is forced to 0 by the bridge, so an old JA peer at least never strafes.
// K2 keeps the d20, damage, death and loot: nothing here touches CB01 verdicts.
#include "kja_enemyai_ENEMYAI04_v001.h"
#include <cstdint>
#include <cmath>

namespace kja_aid02 {
constexpr uint32_t Deliberate = 0x1000u;
constexpr float TurnTable[8] = {45.f, 60.f, 75.f, 90.f, 105.f, 120.f, 150.f, 180.f};
inline unsigned turn_code(float dps) {
    unsigned best = 0;
    float bd = 1e9f;
    for (unsigned k = 0; k < 8; ++k) {
        const float d = std::fabs(TurnTable[k] - dps);
        if (d < bd) {
            bd = d;
            best = k;
        }
    }
    return best;
}
inline uint32_t pack(float turn_dps) {
    return Deliberate | (turn_code(turn_dps) << 13);
}
inline bool active(uint32_t flags) {
    return kja_eai04::active(flags) && (flags & Deliberate) != 0;
}
inline float turn_dps(uint32_t flags) {
    return TurnTable[(flags >> 13) & 7u];
}
struct Params {
    kja_eai04::Params base{};
    float turn_dps = 90.f;
    unsigned stance_ms = 3500;
    float move_mps = 1.5f;
    // JA-side knobs for ENEMYAI05 ranged grants only.
    float point_blank_m = 2.5f;  // inside this the droid stands its ground (ENEMYAI05 gunners: 0 = back off from 3 m)
    float burst_cone_deg = 12.f; // facing error that keeps an OPEN burst firing (ENEMYAI05 HEAVY sweep: 45)
    int settle_ms = 350;         // aim settle after the facing enters the cone (ENEMYAI05 HEAVY spin-up 800)
    float standoff_min_m = 0.f;
};
// interval_ms = kja_enemy02::interval(grant), radius_cm = reserved[3]>>16 (kja_enemy02::cover_metres x 100).
inline Params unpack(uint32_t flags, unsigned interval_ms, unsigned radius_cm) {
    Params p;
    p.base = kja_eai04::unpack(flags);
    if (!active(flags)) return p;
    p.turn_dps = turn_dps(flags);
    p.stance_ms = interval_ms < 250 ? 250 : interval_ms > 10000 ? 10000 : interval_ms;
    const unsigned cm = radius_cm < 50 ? 50 : radius_cm > 800 ? 800 : radius_cm;
    p.move_mps = float(cm) * .01f;
    return p;
}

// tuning constants (book-grounded defaults; see the header comment) ------------------------------------------------
constexpr int SettleMs = 350;       // aim settle after the facing enters the cone (telegraph, Level Up p.443)
constexpr float FireConeDeg = 12.f; // fire only when the facing error is inside this cone
constexpr float DeadbandDeg = 4.f;  // no turning inside this error: no micro-oscillation at point blank
constexpr float TurnBeforeMoveDeg =
    30.f;                           // a leg translates only when the facing is within this of the travel direction
constexpr int UrgentMinMs = 1200;   // shortest stance before an urgent exit (hidden / too close)
constexpr int HiddenGraceMs = 800;  // brief LOS breaks do not move the droid (GAU p.54)
constexpr int CloseHoldMs = 600;    // target inside the close ring this long -> back off
constexpr int FarHoldMs = 1000;     // target beyond range+2 band (out of effective range) this long -> close in
constexpr int CrowdHoldMs = 1000;   // neighbour inside spacing / in my feature this long -> side-step
constexpr int SearchRetryMs = 2000; // a failed goal search waits this long
constexpr float GoalReachedM = .35f, BackoffLegM = 3.f, AdvanceLegM = 4.f, SideLegM = 3.f, LaneM = 1.f;
constexpr int LegSlackMs = 1500; // leg timeout = turn time + walk time + slack
constexpr int FlinchMs = 300, FlinchFireMs = 500, FlinchGapMs = 1500;
constexpr float CloseExitM = .75f; // hysteresis on the close ring
constexpr float PointBlankM =
    2.5f; // inside this the droid stands its ground (a 1.5 m/s walker cannot outrun a melee player)
constexpr float PI = 3.14159265358979f;

inline float wrap180(float a) {
    while (a > 180.f) a -= 360.f;
    while (a < -180.f) a += 360.f;
    return a;
}
inline float bearing_deg(float x, float y) {
    return std::atan2(y, x) * 180.f / PI;
}
// One think of the turn-rate limiter (also used by the glue): returns the new facing in degrees.
inline float turn_step(float cur, float want, float dps, int dt_ms) {
    const float err = wrap180(want - cur);
    if (std::fabs(err) <= DeadbandDeg) return cur;
    const int dt = dt_ms < 0 ? 0 : dt_ms > 200 ? 200 : dt_ms;
    const float maxd = dps * float(dt) * .001f;
    const float d = err > maxd ? maxd : err < -maxd ? -maxd : err;
    return wrap180(cur + d);
}
inline float close_m(const kja_eai04::Params& b) {
    const float c = b.range_m - kja_eai04::band(b);
    return c < 2.f ? 2.f : c;
}

enum Mode : int { M_STANCE = 0, M_LEG, M_FLINCH, M_COUNT };
enum Why : int { W_NONE = 0, W_CLOSE, W_FAR, W_LOS, W_CROWD, W_LANE, W_COUNT };
inline const char* mode_name(int m) {
    static const char* n[] = {"stance", "leg", "flinch"};
    return m >= 0 && m < M_COUNT ? n[m] : "?";
}
inline const char* why_name(int w) {
    static const char* n[] = {"none", "close", "far", "los", "crowd", "lane"};
    return w >= 0 && w < W_COUNT ? n[w] : "?";
}

struct Neighbor {
    float x = 0, y = 0;
};
struct In {
    int now = 0;
    float tx = 0, ty = 0;      // target relative to the droid, metres
    bool visible = true;       // clear line of fire to the target
    int hp = 0;                // K2 HP mirror (a drop is a hit)
    bool fire_request = false; // the JKA AI pressed attack this think (ShootThink)
    float yaw = 0;             // current facing, degrees (JA world yaw)
    Neighbor nb[8];
    int nnb = 0; // other JA-owned hostiles relative to the droid
    bool goal = false;
    float gx = 0, gy = 0; // leg goal relative to the droid (glue-owned absolute point)
    bool blocked = false; // the glue could not take the last leg step (wall / no floor / solid)
    float r1 = .5f;       // uniform [0,1) draw (JA Q_flrand; fixed in tests)
};
struct State {
    uint32_t id = 0, epoch = 0;
    bool init = false;
    int mode = M_STANCE, mode_since = 0, stance_hold = 0;
    int why = W_NONE, leg_until = 0, leg_end_at = -100000, backoff_ok_at = 0;
    float backoff_end_d = 1e9f; // distance after the last back-off
    int close_since = -1, far_since = -1, hidden_since = -1, crowd_since = -1, lane_since = -1, search_at = 0;
    int shots = 0, cooldown_until = 0, settle_until = 0;
    bool aligned = false, turning = false;
    int last_hp = 0, flinch_until = 0, flinch_ok_at = 0;
    float last_bearing = 0;
    bool have_bearing = false;
    uint32_t legs = 0, legs_found = 0, searches_failed = 0, bursts = 0, shots_total = 0, shots_blocked = 0,
             flinches = 0, blocked = 0;
    uint64_t stance_ms_total = 0;
    uint32_t stances = 0;
};
struct Out {
    int mode = M_STANCE, prior = M_STANCE;
    bool mode_changed = false;
    float face = 0; // desired facing, degrees (the glue applies turn_step)
    bool move = false;
    float mx = 0, my = 0; // unit world direction when moving
    float speed_mps = 0;
    bool block_fire = false, shot = false, burst_end = false, flinched = false;
    int want_goal = W_NONE; // the glue must search and call set_goal/no_goal in this think
    bool leg_started = false, leg_ended = false;
    int leg_end_why = W_NONE;
};

inline void enter(State& s, Out& o, int mode, int now) {
    if (s.mode == M_STANCE && mode != M_STANCE) {
        s.stance_ms_total += uint64_t(now - s.mode_since);
        ++s.stances;
    }
    o.prior = s.mode;
    s.mode = mode;
    s.mode_since = now;
    o.mode_changed = true;
}
inline void begin_stance(const Params& p, State& s, Out& o, int now, float r) {
    enter(s, o, M_STANCE, now);
    s.stance_hold = int(float(p.stance_ms) * (.8f + .4f * r));
    s.settle_until = now + p.settle_ms;
    s.aligned = false;
    s.turning = true;
}
// The glue found a goal for Out.want_goal (absolute point kept by the glue; leg_m = straight distance, turn_deg = turn
// first).
inline void set_goal(const Params& p, State& s, int now, int why, float leg_m, float turn_deg) {
    Out o;
    enter(s, o, M_LEG, now);
    s.why = why;
    ++s.legs;
    ++s.legs_found;
    const int turn_ms = int(std::fabs(turn_deg) / (p.turn_dps > 1.f ? p.turn_dps : 1.f) * 1000.f);
    s.leg_until = now + turn_ms + int(leg_m / (p.move_mps > .1f ? p.move_mps : .1f) * 1000.f) + LegSlackMs;
    s.shots = 0;
}
// No usable point: stay planted, retry later (one failed-search count, no log spam).
inline void no_goal(State& s, int now, int why) {
    ++s.searches_failed;
    s.search_at = now + SearchRetryMs;
    if (why == W_CLOSE) s.backoff_ok_at = now + SearchRetryMs;
    if (why == W_FAR) s.far_since = now;
    if (why == W_CROWD) s.crowd_since = now;
    if (why == W_LANE) s.lane_since = now;
}

// fire_cone_deg = facing error that allows the FIRST shot of a burst. The JA lethality "snap" lever widens it only
// while ExactAim points every bolt at the hull anyway (kja_lethality_aim_DAMAGE01_v001.inl).
inline Out step(const Params& p, const In& in, State& s, float fire_cone_deg = FireConeDeg) {
    Out o;
    const int now = in.now;
    const auto& b = p.base;
    const float d = std::sqrt(in.tx * in.tx + in.ty * in.ty);
    const float ux = d > 1e-3f ? in.tx / d : 1.f, uy = d > 1e-3f ? in.ty / d : 0.f, px = -uy, py = ux;
    if (!s.init) {
        s.init = true;
        s.last_hp = in.hp;
        s.mode = M_STANCE;
        s.mode_since = now;
        s.stance_hold = int(float(p.stance_ms) * (.8f + .4f * in.r1));
        s.settle_until = now + p.settle_ms;
    }
    o.prior = s.mode;
    // Bearing memory: while hidden the droid keeps facing where it last saw the target (no searching spins).
    if (in.visible || !s.have_bearing) {
        s.last_bearing = bearing_deg(in.tx, in.ty);
        s.have_bearing = true;
    }
    // Flinch (react bit): interrupts the burst and pauses translation; rate-limited so hits never stun-lock the droid.
    if (b.react && in.hp < s.last_hp && now >= s.flinch_ok_at) {
        s.flinch_until = now + FlinchMs;
        s.flinch_ok_at = now + FlinchGapMs;
        s.shots = 0;
        if (s.cooldown_until < now + FlinchFireMs) s.cooldown_until = now + FlinchFireMs;
        ++s.flinches;
        o.flinched = true;
        if (s.mode == M_LEG) s.leg_until += FlinchMs;
    }
    s.last_hp = in.hp;
    const bool flinching = now < s.flinch_until;
    // Exit-criterion timers with hysteresis (they run in every mode; legs read them only for LOS regained). Range
    // keeping only at the edges. Far = beyond range + 2 band, cleared again inside range + band.
    const float cm = close_m(b), farM = b.range_m + 2.f * kja_eai04::band(b);
    if (d < cm) {
        if (s.close_since < 0) s.close_since = now;
    } else if (d > cm + CloseExitM)
        s.close_since = -1;
    if (d > farM) {
        if (s.far_since < 0) s.far_since = now;
    } else if (d < farM - kja_eai04::band(b))
        s.far_since = -1;
    if (!in.visible) {
        if (s.hidden_since < 0) s.hidden_since = now;
    } else
        s.hidden_since = -1;
    bool crowd = false, lane = false;
    for (int k = 0; k < in.nnb && k < 8; ++k) {
        const Neighbor& n = in.nb[k];
        const float nd = std::sqrt(n.x * n.x + n.y * n.y);
        if (b.spacing_m > 0.f && nd < b.spacing_m) crowd = true;
        const float along = n.x * ux + n.y * uy, lat = n.x * px + n.y * py;
        if (along > .5f && along < d - .5f && std::fabs(lat) < LaneM) lane = true;
    }
    if (crowd) {
        if (s.crowd_since < 0) s.crowd_since = now;
    } else
        s.crowd_since = -1;
    if (lane) {
        if (s.lane_since < 0) s.lane_since = now;
    } else
        s.lane_since = -1;

    if (s.mode == M_LEG) {
        const float g = in.goal ? std::sqrt(in.gx * in.gx + in.gy * in.gy) : 0.f;
        const bool los_back = s.why == W_LOS && in.visible;
        if (!in.goal || g < GoalReachedM || now >= s.leg_until || in.blocked || los_back) {
            if (in.blocked) ++s.blocked;
            o.leg_ended = true;
            o.leg_end_why = s.why;
            s.leg_end_at = now;
            if (s.why == W_CLOSE) {
                s.backoff_ok_at = now + p.stance_ms;
                s.backoff_end_d = d;
            }
            begin_stance(p, s, o, now, in.r1);
        } else {
            o.mode = M_LEG;
            const float travel = bearing_deg(in.gx, in.gy);
            o.face = travel;
            if (!flinching && std::fabs(wrap180(travel - in.yaw)) <= TurnBeforeMoveDeg) {
                o.move = true;
                o.mx = in.gx / g;
                o.my = in.gy / g;
                o.speed_mps = p.move_mps;
            }
            if (in.fire_request) {
                o.block_fire = true;
                ++s.shots_blocked;
            }
            o.mode = s.mode;
            return o;
        }
    }
    // STANCE (flinch is a stance sub-state: no translation either way).
    o.mode = flinching ? M_FLINCH : M_STANCE;
    // Facing hysteresis: start turning only when the error leaves the fire cone, stop inside the deadband (no
    // creeping).
    const float err = std::fabs(wrap180(s.last_bearing - in.yaw));
    if (!s.turning && err > FireConeDeg)
        s.turning = true;
    else if (s.turning && err <= DeadbandDeg)
        s.turning = false;
    o.face = s.turning ? s.last_bearing : in.yaw;
    const bool aligned =
        err <= (s.shots > 0 ? (fire_cone_deg > FireConeDeg && fire_cone_deg > p.burst_cone_deg ? fire_cone_deg
                                                                                               : p.burst_cone_deg)
                            : fire_cone_deg); // An open HEAVY burst keeps firing while it sweeps
    if (aligned && !s.aligned) s.settle_until = now + p.settle_ms > s.settle_until ? now + p.settle_ms : s.settle_until;
    s.aligned = aligned;
    const bool allow = in.visible && aligned && !flinching && now >= s.cooldown_until && now >= s.settle_until;
    if (in.fire_request) {
        if (allow) {
            o.shot = true;
            ++s.shots;
            ++s.shots_total;
            if (b.burst && s.shots >= int(b.burst)) {
                s.shots = 0;
                s.cooldown_until = now + int(float(b.cooldown_ms) * (.85f + .3f * in.r1));
                ++s.bursts;
                o.burst_end = true;
            }
        } else
            ++s.shots_blocked;
    }
    o.block_fire = !o.shot && !allow; // the trigger is held for any attack bit the JKA AI sets outside the burst window
    // Exit criteria. Urgent: hidden or too close (stance age >= UrgentMinMs); voluntary: committed stance elapsed. A
    // leg never starts mid-burst (shots>0) unless the target is hidden (the burst cannot continue anyway).
    const int age = now - s.mode_since;
    const bool burst_open = s.shots > 0;
    if (!flinching && now >= s.search_at && age >= UrgentMinMs) {
        int want = W_NONE;
        if (s.hidden_since >= 0 && now - s.hidden_since >= HiddenGraceMs)
            want = W_LOS;
        else if (!burst_open && s.close_since >= 0 && now - s.close_since >= CloseHoldMs && now >= s.backoff_ok_at &&
                 d >= p.point_blank_m && d < s.backoff_end_d - CloseExitM)
            want = W_CLOSE; // only if the target pressed in again
        else if (!burst_open && age >= s.stance_hold) {
            if (s.far_since >= 0 && now - s.far_since >= FarHoldMs)
                want = W_FAR;
            else if (s.lane_since >= 0 && now - s.lane_since >= CrowdHoldMs)
                want = W_LANE;
            else if (s.crowd_since >= 0 && now - s.crowd_since >= CrowdHoldMs)
                want = W_CROWD;
        }
        o.want_goal = want;
    }
    return o;
}

// leg goal scoring (GAU p.196: score candidate points by LOS and distance) ------------------------------------------
struct Cand {
    float x = 0, y = 0;
    bool walkable = false, visible = false;
}; // relative to the droid
// Larger is better; <= -1e8 = rejected. The glue generates the ring (12 bearings x 2-3 radii), traces walkable/visible.
inline float score(const Params& p, int why, const Cand& c, const In& in, const Neighbor* claimed, int nclaimed) {
    if (!c.walkable) return -1e9f;
    const auto& b = p.base;
    const float leg = std::sqrt(c.x * c.x + c.y * c.y);
    if (leg < .5f) return -1e9f;
    const float rx = in.tx - c.x, ry = in.ty - c.y, dt = std::sqrt(rx * rx + ry * ry); // candidate -> target
    const float d0 = std::sqrt(in.tx * in.tx + in.ty * in.ty);
    const float turn = std::fabs(wrap180(bearing_deg(c.x, c.y) - in.yaw));
    if (why != W_CLOSE && p.standoff_min_m > 0.f && dt < p.standoff_min_m)
        return -1e9f; // Ranged droids hold their standoff
    float s = 0.f;
    if (why == W_LOS) {
        if (!c.visible) return -1e9f;
        s -= leg * 1.5f;
    } else {
        if (!c.visible) s -= 6.f; // prefer points that keep the shot
        if (why == W_CLOSE) {
            if (dt < d0 + 1.f || leg > BackoffLegM + .5f) return -1e9f;
            const float out = close_m(b) + CloseExitM; // leave the ring for good
            s -= std::fabs(dt - (out + .75f)) * .8f;
            if (dt < out + GoalReachedM) s -= 3.f;
        } else if (why == W_FAR) {
            if (dt > d0 - .75f) return -1e9f;
            s -= std::fabs(dt - b.range_m) * 1.2f;
        } else {
            if (leg > SideLegM + .25f) return -1e9f;
            s -= std::fabs(dt - d0) * 1.f;
        }
    }
    s -= turn / 90.f * 1.5f;                    // avoid turning around (Game Anim p.104)
    for (int k = 0; k < in.nnb && k < 8; ++k) { // spread out (GAU p.55): neighbours and their claimed goals
        const float nx = in.nb[k].x - c.x, ny = in.nb[k].y - c.y, nd = std::sqrt(nx * nx + ny * ny);
        if (b.spacing_m > 0.f && nd < b.spacing_m + GoalReachedM)
            return -1e9f; // + the arrival tolerance: one side-step is enough
        const float along =
            (in.nb[k].x - c.x) * rx / (dt > 1e-3f ? dt : 1.f) + (in.nb[k].y - c.y) * ry / (dt > 1e-3f ? dt : 1.f);
        const float lat = std::fabs((in.nb[k].x - c.x) * (-ry) + (in.nb[k].y - c.y) * rx) / (dt > 1e-3f ? dt : 1.f);
        if (along > .5f && along < dt - .5f && lat < LaneM + (why == W_LANE ? GoalReachedM : 0.f)) {
            if (why == W_LANE) return -1e9f;
            s -= 4.f;
        }
    }
    for (int k = 0; k < nclaimed; ++k) {
        const float nx = claimed[k].x - c.x, ny = claimed[k].y - c.y;
        if (b.spacing_m > 0.f && std::sqrt(nx * nx + ny * ny) < b.spacing_m + GoalReachedM) return -1e9f;
    }
    return s;
}
}
