#pragma once
// K2-style companion follow controller, pure and offline-testable. No engine, no Windows, no globals, no allocation:
// the JA glue keeps one State per owned ally slot, fills In on every follow think and applies Out through
// STEER::Activate / Seek / AvoidCollisions / DeActivate, ps.moveDir/ps.speed, the ucmd and NPCInfo->stats. The K2
// bridge uses the party-bits and status-word helpers at the bottom (enemy_runtime_ENEMY01_v002.h, LOCO01). Offline
// tests: k2/v004/tests_FOLLOW02_v001.cpp.
//
// Units: metres, metres per second, milliseconds, radians. Same axes as the NPC v2 ABI (K2 metres = JA units / 36, yaw
// radians = JA yaw degrees * pi/180, 0 = +X, counter-clockwise, z up). Only x/y steer; z is carried for targets.
// Member-local formation offsets are K2's: +Y forward, +X right (CSWParty 007e6960), rotated by the leader's yaw.
#include <cstdint>
#include <cstring>
#include <cmath>

namespace kja_follow {

// FROZEN INTERFACE ================================
constexpr unsigned TRAIL_POINTS = 128; // ring of leader positions, one every Config::sample_m (64 m of path)

enum Branch : uint8_t {  // follow log "branch=" and npc status reserved[2] bits 8-15
    BRANCH_STOP = 0,     // standing still (stop band reached, or an accepted idle spot)
    BRANCH_TRAIL = 1,    // walking the leader's recorded path to range -/+ spacing
    BRANCH_IDLE = 2,     // leader idle: moving to the K2 preset formation slot
    BRANCH_SIDESTEP = 3, // inside personal space, or the straight line to the slot crosses the leader
    BRANCH_NAV = 4,      // glue only: STEER failed, NAV::GoTo fallback (NPC_behavior.cpp:812-823)
    BRANCH_AIR = 5,      // leader airborne while the ally stands: do not start (stock :828)
    BRANCH_SOLO = 6,     // K2 solo/stay (k2.reserved[1]): hold position
    BRANCH_COUNT
};
enum Source : uint8_t { SOURCE_NONE = 0, SOURCE_K2 = 1, SOURCE_FALLBACK = 2 }; // where the party index came from
enum ResetReason : uint8_t { // why the trail was cleared on this step (Out::reset)
    RESET_NONE = 0,
    RESET_INIT = 1,     // first step of a fresh State
    RESET_REVERSAL = 2, // leader heading turned more than Config::reverse_deg against the trail (mirrors the slots)
    RESET_TELEPORT = 3, // leader moved more than Config::teleport_m since the previous step
    RESET_AREA = 4,     // In::area_id changed
    RESET_LEADER = 5,   // In::leader_id changed (K2 player_id, PARTY01 Tab)
    RESET_K2_OWNED = 6, // a K2-owned period ended (VERT, Classic, dialogue; JA forces groundEntityNum NONE meanwhile)
    RESET_SOLO = 7,     // solo/stay toggled
    RESET_COUNT
};
enum LocoClass : uint8_t {
    LOCO_IDLE = 0,
    LOCO_WALK = 1,
    LOCO_RUN = 2,
    LOCO_BACK = 3,
    LOCO_AIR = 4,
    LOCO_OTHER = 5
}; // status reserved[2] bits 0-7

struct Config {                 // JA cvars kja_comp_* (defaults = FOLLOW_PLAN stage 2 "Cvars")
    float spacing_m = 1.0f;     // kja_comp_trail_spacing_m: member 1 at range-spacing, member 2 at range+spacing
    float idle_min_m = 2.0f;    // kja_comp_idle_min_m: idle preset slot never closer than this
    float start_m = 1.0f;       // kja_comp_start_m: a standing ally starts beyond this from its slot
    float stop_m = 0.35f;       // kja_comp_stop_m: a moving ally stops inside this (leader idle only)
    float personal_m = 1.0f;    // kja_comp_personal_m: sidestep inside this; paths never cross it
    float walk_mps = 1.7f;      // kja_comp_walk_mps: run -> walk below (base speed)
    float run_mps = 2.0f;       // kja_comp_run_mps: walk -> run above (base speed); walk output capped here
    uint32_t retarget_ms = 250; // kja_comp_retarget_ms: steering target refresh period
    // Not exposed as cvars (FOLLOW_PLAN values).
    float sample_m = 0.5f;         // trail sample spacing
    float side_m = 0.5f;           // trail slot lateral offset (member 1 right, member 2 left; mirror swaps)
    float reverse_deg = 120.f;     // heading reversal threshold
    float teleport_m = 5.f;        // leader jump that resets the trail
    float leash_m = 0.5f;          // a standing ally starts beyond want_m + leash_m from the leader
    float retarget_move_m = 0.5f;  // retarget at once when the slot moved further than this
    float leader_idle_mps = 0.20f; // leader counts as stopped below this...
    float leader_move_mps = 0.35f; // And as moving again above this
    float run_min_mps = 2.8f;      // run output never below this (2.1-2.8 m/s is JKA foot-slide, plan 2.4)
    float behind_m = 0.3f;         // idle preset slot local y <= -behind_m (behind the shoulder line)
    float shoulder_tol_m = 0.25f;  // an idle spot is accepted while its local y <= this
    float max_mps = 12.f;          // sanity cap on the speed rule
};

struct In {
    Config cfg;
    uint32_t now_ms = 0; // level.time
    // Leader = the JA player entity (g_entities[0]).
    float leader_pos[3]{};        // feet or origin, metres (use the same reference point for the ally)
    float leader_vel[3]{};        // ps.velocity / metres
    float leader_yaw = 0.f;       // facing (viewangles/legs yaw), radians
    bool leader_ground = true;    // groundEntityNum != NONE
    bool leader_k2_owned = false; // K2 owns the player this frame (VERT/Classic/dialogue, ground forced NONE)
    uint32_t leader_id = 0;       // npc.k2.player_id
    uint32_t area_id = 0;         // npc.k2.area_id
    bool solo = false;            // npc.k2.reserved[1] != 0
    float range_m = 3.0f;         // npc.k2.reserved[2] * 0.01 (K2 PartyCloseFollow); <=0.5 or >40 -> 3.0
    uint32_t k2_bits = 0;         // this slot's nibble: slot_bits(npc.k2.reserved[3], slot) (0 on old bridges)
    uint32_t taken_mask = 0;      // bit (1<<index) for indices the OTHER allies' States hold (fallback uniqueness)
    // Ally = this owned NPC.
    float ally_pos[3]{};
    float ally_yaw = 0.f;      // current facing (ps.viewangles[YAW]), radians
    float walk_rate_mps = 0.f; // NPCInfo->stats.walkSpeed / metres at grant (template); 0 -> 1.70 (K2 NORM)
    float run_rate_mps = 0.f;  // template runSpeed / metres saved at configureOwned; 0 -> 5.40 (K2 NORM)
};

struct Cmd {                     // ucmd/playerState output; rightmove is always 0, forwardmove never negative
    int8_t forwardmove = 0;      // 127 while moving, else 0
    int8_t rightmove = 0;        // always 0 (no strafe, no backpedal)
    float move_dir[2]{1.f, 0.f}; // facing unit vector (cos yaw, sin yaw): set ps.moveDir to this
    float speed_scale = 0.f;     // cos(yaw error) while moving and above 0.1, else 0 (turning in place)
    float speed_mps = 0.f;       // Out::speed_mps * speed_scale (0 whenever forwardmove is 0): set ps.speed to
                                 // this * metres
};

struct Out {
    Branch branch = BRANCH_STOP;
    Source src = SOURCE_NONE;
    ResetReason reset = RESET_NONE; // non-zero when this step cleared the trail
    uint8_t index = 0;              // party member 1/2 (0 = unknown)
    bool mirror = false;            // formation mirrored (K2 seed, toggled by each reversal)
    bool moving = false;            // false = stand (forwardmove 0, Stop)
    bool leader_moving = false;
    bool run = false;            // gait: false -> set BUTTON_WALKING
    bool look_at_leader = false; // idle: NPC_SetLookTarget(leader), head only
    float slot[3]{};             // this step's raw slot
    float target[3]{};           // steering target: the slot, a carrot 1 m ahead of it along the path while the
                                 // leader walks, or a sidestep waypoint; refreshed per the retarget rule.
                                 // Glue: Seek slowing radius 1 m only while !leader_moving (the speed rule
                                 // already matches a moving leader's pace at the slot).
    float dist_slot_m = 0.f;     // ally -> slot (xy)
    float dist_leader_m = 0.f;   // ally -> leader (xy) (log dist_m)
    float want_m = 0.f;          // trail path distance or idle preset distance (log want_m)
    float speed_mps = 0.f;       // desired ground speed (before the facing scale)
    float run_cap_mps = 0.f;     // run_rate: NPCInfo->stats.runSpeed = run_cap_mps * metres (catch-up)
    float desired_yaw = 0.f;     // moving: heading to target; idle: leader facing; solo: own facing
    float yaw_err = 0.f;         // wrapped desired_yaw - ally_yaw
    Cmd cmd;
    uint16_t trail_points = 0;
    float trail_m = 0.f; // recorded path length behind the leader
};

struct State { // one per owned ally slot; value-initialise ({}) to start fresh
    bool init = false, mirror_seeded = false, mirror = false, moving = false, run = false, leader_moving = false,
         have_target = false;
    bool solo = false, k2_owned = false;
    uint8_t index = 0;
    Source src = SOURCE_NONE;
    Branch branch = BRANCH_STOP;
    uint32_t area = 0, leader = 0, retarget_at = 0;
    float last_leader[3]{};
    float target[3]{};
    float pts[TRAIL_POINTS][3]{};
    uint16_t head = 0, count = 0;
    uint32_t resets = 0;
    ResetReason last_reset = RESET_NONE;
};

// One follow think. Pure: same State + In -> same Out and State.
inline Out step(State& s, const In& in);
// Recompute the command after the glue turned the body (NPC_UpdateAngles) with the new facing.
inline Cmd command(float facing_yaw, float desired_yaw, float speed_mps, bool moving);
// Combat handoff (FOLLOW_PLAN :1003-1005): the stats to apply. Follow==nullptr -> the saved template, unchanged.
struct Stats {
    float run_speed = 200.f, walk_speed = 50.f;
    float yaw_speed = 70.f;
}; // JA units/s, NPCInfo->stats.yawSpeed
inline Stats apply_stats(const Stats& tmpl, const Out* follow, float units_per_metre);
inline const char* branch_name(unsigned b);
inline const char* reset_name(unsigned r);
inline const char* source_name(unsigned s);

// npc.k2.reserved[3]: per-slot party nibbles (K2 writes, JA reads) ----
// nibble for grant slot i = (reserved[3] >> 4*i) & 15: bits 0-1 party member index (1/2; 0 = not a follower or old
// bridge -> JA nearest-slot fallback), bit 2 CSWParty mirrored (+0x1c4), bit 3 spare (0). Slots 0..6 use bits 0-27.
constexpr uint32_t PARTY_INDEX_MASK = 3u, PARTY_MIRROR = 4u;
inline uint32_t party_bits(int index, bool mirror) {
    return (index >= 1 && index <= 2 ? uint32_t(index) : 0u) | (mirror ? PARTY_MIRROR : 0u);
}
inline uint32_t slot_bits(uint32_t word, unsigned slot) {
    return slot < 7u ? (word >> (4u * slot)) & 15u : 0u;
}
inline uint32_t with_slot_bits(uint32_t word, unsigned slot, uint32_t bits) {
    if (slot >= 7u) return word;
    const uint32_t sh = 4u * slot;
    return (word & ~(15u << sh)) | ((bits & 15u) << sh);
}
// npc.ja.status[i].reserved (JA writes, K2/LOCO01 reads); zero on old JA builds ----
// reserved[0]/[1] = horizontal velocity x/y in m/s as bit-cast floats; reserved[2] = status_word(...).
inline uint32_t float_bits(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
inline float bits_float(uint32_t u) {
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}
// loco class | branch<<8 | nearest-enemy distance in decimetres<<16 (0xFFFF = none or >= 6553.5 m)
inline uint32_t status_word(unsigned loco, unsigned branch, float enemy_m) {
    uint32_t dm = 0xffffu;
    if (enemy_m >= 0.f && enemy_m < 6553.4f) dm = uint32_t(enemy_m * 10.f + .5f);
    return (loco & 255u) | ((branch & 255u) << 8) | (dm << 16);
}
inline unsigned status_loco(uint32_t w) {
    return w & 255u;
}
inline unsigned status_branch(uint32_t w) {
    return (w >> 8) & 255u;
}
inline float status_enemy_m(uint32_t w) {
    const uint32_t dm = w >> 16;
    return dm == 0xffffu ? -1.f : float(dm) * .1f;
}
// END FROZEN INTERFACE =============================================

// implementation ----
namespace detail {
constexpr double TWO_PI = 6.283185307179586;
inline float maxf(float a, float b) {
    return a > b ? a : b;
}
inline float minf(float a, float b) {
    return a < b ? a : b;
}
inline float len2(float x, float y) {
    return std::sqrt(x * x + y * y);
}
inline float dist2d(const float a[3], const float b[3]) {
    return len2(a[0] - b[0], a[1] - b[1]);
}
inline float dist3d(const float a[3], const float b[3]) {
    const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return std::sqrt(x * x + y * y + z * z);
}
inline float wrap(float a) {
    return std::isfinite(a) ? float(std::remainder(double(a), TWO_PI)) : 0.f;
}
inline void copy3(float d[3], const float s[3]) {
    d[0] = s[0];
    d[1] = s[1];
    d[2] = s[2];
}
inline const float* trail_at(const State& s, unsigned k) {
    return s.pts[(s.head + TRAIL_POINTS - k) % TRAIL_POINTS];
} // k=0 newest
inline void trail_clear(State& s) {
    s.head = 0;
    s.count = 0;
}
inline void trail_push(State& s, const float p[3]) {
    if (s.count)
        s.head = uint16_t((s.head + 1u) % TRAIL_POINTS);
    else
        s.head = 0;
    copy3(s.pts[s.head], p);
    if (s.count < TRAIL_POINTS) ++s.count;
}
inline float trail_length(const State& s, const float from[3]) {
    float acc = 0.f;
    const float* prev = from;
    for (unsigned k = 0; k < s.count; ++k) {
        const float* q = trail_at(s, k);
        acc += dist2d(prev, q);
        prev = q;
    }
    return acc;
}
// Point P at path distance d behind `from` along the trail (newest -> oldest); T = unit tangent pointing forward
// (toward the leader). Past the oldest point the path continues straight along the last segment, or along back (unit,
// pointing away from the leader) when there is no segment at all.
inline void sample(const State& s, const float from[3], float d, const float back[2], float P[3], float T[2]) {
    const float* prev = from;
    float acc = 0.f;
    float dir[2] = {back[0], back[1]};
    for (unsigned k = 0; k < s.count; ++k) {
        const float* q = trail_at(s, k);
        const float ux = q[0] - prev[0], uy = q[1] - prev[1], seg = len2(ux, uy);
        if (seg < 1e-4f) continue;
        if (acc + seg >= d) {
            const float t = (d - acc) / seg;
            P[0] = prev[0] + ux * t;
            P[1] = prev[1] + uy * t;
            P[2] = prev[2] + (q[2] - prev[2]) * t;
            T[0] = -ux / seg;
            T[1] = -uy / seg;
            return;
        }
        acc += seg;
        dir[0] = ux / seg;
        dir[1] = uy / seg;
        prev = q;
    }
    const float r = maxf(0.f, d - acc);
    P[0] = prev[0] + dir[0] * r;
    P[1] = prev[1] + dir[1] * r;
    P[2] = prev[2];
    T[0] = -dir[0];
    T[1] = -dir[1];
}
} // namespace detail

// K2 UpdatePartyFormationMovement 005c6340 (decompiled_0004.c:7580-7660, FOLLOW_PLAN 2.5 corrected), before the
// distance scale: far (>=4 m from the slot, or >=10 m from the leader) -> larger of run rate and leader speed; leader
// stopped -> run beyond 2 m, 0.6 x run within; otherwise max(leader speed, 0.9 x walk).
inline float base_speed(float d_slot, float d_leader, bool leader_moving, float v_leader, float walk_rate,
                        float run_rate) {
    using detail::maxf;
    if (d_slot >= 4.f || d_leader >= 10.f) return maxf(run_rate, v_leader);
    if (!leader_moving) return d_slot > 2.f ? run_rate : .6f * run_rate;
    return maxf(v_leader, .9f * walk_rate);
}
inline float distance_scale(float d_slot) {
    return d_slot > 15.f ? 1.5f : d_slot > 1.f ? 1.2f : .9f;
}
// Gait hysteresis on the BASE speed (the 1.5/1.2/0.9 distance scale never flips the gait): walk -> run above run_mps,
// run -> walk below walk_mps.
inline bool gait(bool run, float base, const Config& c) {
    return run ? !(base < c.walk_mps) : base > c.run_mps;
}
// Output speed for the gait: walk never above run_mps (clean JKA walk tops out near 2.08 m/s); run never below
// run_min_mps (2.1-2.8 m/s foot-slides), except while matching a moving leader at the slot (match=true).
inline float gait_speed(bool run, float v, const Config& c, bool match) {
    using detail::maxf;
    using detail::minf;
    v = minf(maxf(v, 0.f), c.max_mps);
    return run ? (match ? v : maxf(v, c.run_min_mps)) : minf(v, c.run_mps);
}

inline Cmd command(float facing_yaw, float desired_yaw, float speed_mps, bool moving) {
    Cmd c;
    c.move_dir[0] = std::cos(facing_yaw);
    c.move_dir[1] = std::sin(facing_yaw);
    if (moving && speed_mps > 0.f) {
        const float k = std::cos(detail::wrap(desired_yaw - facing_yaw));
        c.speed_scale = k > .1f ? k : 0.f;
        c.speed_mps = speed_mps * c.speed_scale;
        c.forwardmove = c.speed_scale > 0.f ? int8_t(127) : int8_t(0); // turn in place first; never run on the spot
    }
    return c;
}

inline Stats apply_stats(const Stats& tmpl, const Out* follow, float units_per_metre) {
    if (!follow) return tmpl; // combat handoff: the template, exactly (yaw never boosted)
    Stats s = tmpl;
    const float cap = follow->run_cap_mps * units_per_metre;
    if (std::isfinite(cap) && cap > s.run_speed) s.run_speed = cap;
    return s;
}

inline const char* branch_name(unsigned b) {
    static const char* n[] = {"stop", "trail", "idle", "sidestep", "nav", "air", "solo"};
    return b < BRANCH_COUNT ? n[b] : "?";
}
inline const char* reset_name(unsigned r) {
    static const char* n[] = {"none", "init", "reversal", "teleport", "area", "leader", "k2_owned", "solo"};
    return r < RESET_COUNT ? n[r] : "?";
}
inline const char* source_name(unsigned s) {
    static const char* n[] = {"none", "k2", "fallback"};
    return s < 3 ? n[s] : "?";
}

inline Out step(State& s, const In& in) {
    using namespace detail;
    const Config& c = in.cfg;
    Out o;
    const float* L = in.leader_pos;
    const float* A = in.ally_pos;
    const float range = (in.range_m > .5f && in.range_m <= 40.f) ? in.range_m : 3.0f;
    const float walk_rate = in.walk_rate_mps > .1f ? in.walk_rate_mps : 1.70f,
                run_rate = in.run_rate_mps > .1f ? in.run_rate_mps : 5.40f;
    const float vL = len2(in.leader_vel[0], in.leader_vel[1]);

    // 1. Trail resets (FOLLOW_PLAN stage 2 item 1).
    ResetReason rr = RESET_NONE;
    if (!s.init)
        rr = RESET_INIT;
    else if (in.area_id != s.area)
        rr = RESET_AREA;
    else if (in.leader_id != s.leader)
        rr = RESET_LEADER;
    else if (in.solo != s.solo)
        rr = RESET_SOLO;
    else if (s.k2_owned && !in.leader_k2_owned)
        rr = RESET_K2_OWNED;
    else if (dist3d(L, s.last_leader) > c.teleport_m)
        rr = RESET_TELEPORT;
    if (rr != RESET_NONE) {
        trail_clear(s);
        s.have_target = false;
        ++s.resets;
        s.last_reset = rr;
        if (rr == RESET_INIT || rr == RESET_AREA || rr == RESET_LEADER) {
            s.mirror_seeded = false;
            s.index = 0;
            s.src = SOURCE_NONE;
            s.moving = false;
            s.run = false;
            s.leader_moving = false;
        }
    }
    s.init = true;
    s.area = in.area_id;
    s.leader = in.leader_id;
    s.solo = in.solo;
    s.k2_owned = in.leader_k2_owned;
    copy3(s.last_leader, L);

    // 2. Party index and mirror. K2 (npc.k2.reserved[3]) wins whenever it publishes; the mirror is seeded from K2
    // once per party epoch and then toggled locally by each reversal (seeding again would undo a K2-side toggle).
    if (!s.mirror_seeded) {
        s.mirror = (in.k2_bits & PARTY_MIRROR) != 0;
        s.mirror_seeded = true;
    }
    {
        const uint32_t k = in.k2_bits & PARTY_INDEX_MASK;
        if (k == 1u || k == 2u) {
            s.index = uint8_t(k);
            s.src = SOURCE_K2;
        }
    }

    // 3. Leader motion (hysteresis 0.20/0.35 m/s).
    if (s.leader_moving) {
        if (vL < c.leader_idle_mps) s.leader_moving = false;
    } else if (vL > c.leader_move_mps)
        s.leader_moving = true;
    const float fwd[2] = {std::cos(in.leader_yaw), std::sin(in.leader_yaw)};
    float head[2] = {fwd[0], fwd[1]};
    if (vL > 1e-3f) {
        head[0] = in.leader_vel[0] / vL;
        head[1] = in.leader_vel[1] / vL;
    }
    const float back[2] = {s.leader_moving ? -head[0] : -fwd[0], s.leader_moving ? -head[1] : -fwd[1]};

    // 4. Record the trail (not while K2 owns the player, not in solo). Reversal = the new sample heads more than
    // reverse_deg against the trail's own forward direction over the last `range` metres (K2 007e7900): clear the trail
    // and mirror the slots.
    if (!in.leader_k2_owned && !in.solo) {
        if (!s.count)
            trail_push(s, L);
        else {
            const float* nw = trail_at(s, 0);
            const float stepm = dist2d(L, nw);
            if (stepm >= c.sample_m) {
                const float lt = trail_length(s, nw);
                if (lt >= 2.f * c.sample_m) {
                    float B[3], T[2];
                    sample(s, nw, minf(range, lt), back, B, T);
                    const float fx = nw[0] - B[0], fy = nw[1] - B[1], fl = len2(fx, fy);
                    const float hx = (L[0] - nw[0]) / stepm, hy = (L[1] - nw[1]) / stepm;
                    if (fl > 1e-3f && (hx * fx + hy * fy) / fl < std::cos(c.reverse_deg * float(TWO_PI / 360.0))) {
                        trail_clear(s);
                        s.mirror = !s.mirror;
                        s.have_target = false;
                        ++s.resets;
                        s.last_reset = rr = RESET_REVERSAL;
                    }
                }
                trail_push(s, L);
            }
        }
    }
    const float trail_m = trail_length(s, L);

    // 5. Slots. Trail: path distance range -/+ spacing, side_m to the right (member 1) or left (member 2); mirror
    //    swaps.
    // Idle: K2 preset 0 offset F1=(1.5,-0.7) / F2=(-1.5,0.8) (CSWParty ctor, +Y forward, +X right), mirror negates X,
    // kept behind the shoulder line (y <= -behind_m) and at least idle_min_m away, rotated by the leader's facing.
    const float right_of_fwd[2] = {fwd[1], -fwd[0]};
    auto trail_slot = [&](int idx, float out[3], float T[2]) -> float {
        const float want = idx == 2 ? range + c.spacing_m : maxf(range - c.spacing_m, c.personal_m + c.stop_m);
        float P[3];
        sample(s, L, want, back, P, T);
        const float sgn = (idx == 2 ? -1.f : 1.f) * (s.mirror ? -1.f : 1.f);
        out[0] = P[0] + T[1] * sgn * c.side_m;
        out[1] = P[1] - T[0] * sgn * c.side_m;
        out[2] = P[2];
        return want;
    };
    auto idle_slot = [&](int idx, float out[3]) -> float {
        float vx = idx == 2 ? -1.5f : 1.5f, vy = idx == 2 ? .8f : -.7f;
        if (s.mirror) vx = -vx;
        vy = minf(vy, -c.behind_m);
        const float l = len2(vx, vy), want = maxf(l, c.idle_min_m);
        vx *= want / l;
        vy *= want / l;
        out[0] = L[0] + right_of_fwd[0] * vx + fwd[0] * vy;
        out[1] = L[1] + right_of_fwd[1] * vx + fwd[1] * vy;
        out[2] = L[2];
        return want;
    };
    // Fallback (old bridge or a non-member): take the nearer free trail slot once and keep it until a party reset.
    if (s.index == 0) {
        float s1[3], s2[3], T[2];
        trail_slot(1, s1, T);
        trail_slot(2, s2, T);
        const bool t1 = (in.taken_mask & 2u) != 0, t2 = (in.taken_mask & 4u) != 0;
        s.index = uint8_t(t1 && !t2 ? 2 : t2 && !t1 ? 1 : dist2d(A, s1) <= dist2d(A, s2) ? 1 : 2);
        s.src = SOURCE_FALLBACK;
    }
    const int idx = s.index;
    const float dL = dist2d(A, L);
    float slot[3], T[2] = {-back[0], -back[1]}, want = 0.f, hi = 0.f;
    Branch br;
    auto acceptable = [&](const float p[3], float want_d) -> bool { // an idle spot that needs no adjustment step
        const float qx = p[0] - L[0], qy = p[1] - L[1], d = len2(qx, qy);
        return d >= c.personal_m + c.stop_m && d <= want_d + c.leash_m && qx * fwd[0] + qy * fwd[1] <= c.shoulder_tol_m;
    };
    if (in.solo) {
        br = BRANCH_SOLO;
        copy3(slot, A);
    } else if (!in.leader_ground && !s.moving) {
        br = BRANCH_AIR;
        copy3(slot, A);
    } else if (s.leader_moving) {
        want = trail_slot(idx, slot, T);
        br = BRANCH_TRAIL;
    } else {
        float ts[3], tt[2], is[3];
        const float tw = trail_slot(idx, ts, tt), iw = idle_slot(idx, is);
        hi = maxf(tw, iw);
        if (!s.moving && acceptable(A, hi)) {
            copy3(slot, A);
            want = dL;
            br = BRANCH_STOP;
        } else if (trail_m >= tw && acceptable(ts, hi)) {
            copy3(slot, ts);
            T[0] = tt[0];
            T[1] = tt[1];
            want = tw;
            br = BRANCH_TRAIL;
        } else {
            copy3(slot, is);
            want = iw;
            br = BRANCH_IDLE;
        }
    }

    // 6. Personal space: inside personal_m, or when the straight line to the slot passes within personal_m of the
    // leader. Leader moving: aim beside him on the ally's own side, across his direction of travel. Leader idle: walk
    // round BEHIND him on the personal_m+0.5 circle, the waypoint rolling 45 deg ahead of the ally's own bearing toward
    // the slot's (via his back, starting on the ally's side), until the straight line to the slot clears. Never flee a
    // projected point.
    float tgt[3];
    copy3(tgt, slot);
    const Branch goal = br;
    bool roll = false;
    if (br == BRANCH_TRAIL || br == BRANCH_IDLE) {
        const float* ref = s.leader_moving ? head : fwd;
        const float ax = A[0] - L[0], ay = A[1] - L[1];
        float cross = ref[0] * ay - ref[1] * ax; // 0: ally on the leader's left
        if (std::fabs(cross) < .05f) cross = ref[0] * (slot[1] - L[1]) - ref[1] * (slot[0] - L[0]);
        const float side = cross >= 0.f ? 1.f : -1.f;
        bool sidestep = dL < c.personal_m;
        if (!sidestep) {
            const float sx = slot[0] - A[0], sy = slot[1] - A[1], ss = sx * sx + sy * sy;
            if (ss > 1e-6f) {
                const float t = (-ax * sx - ay * sy) / ss;
                if (t > 0.f && t < 1.f) {
                    const float px = A[0] + sx * t - L[0], py = A[1] + sy * t - L[1];
                    sidestep = len2(px, py) < c.personal_m;
                }
            }
        }
        if (sidestep) {
            const float r = c.personal_m + .5f;
            if (s.leader_moving) {
                tgt[0] = L[0] - ref[1] * side * r;
                tgt[1] = L[1] + ref[0] * side * r;
            } else {
                // Bearing from directly behind him (0), + toward his left, +/-pi in front. The ally's bearing takes the
                // sign of `side` (a centre-line ally counts as on the slot's side); the walk goes from it toward the
                // slot's bearing without passing +/-pi, i.e. always round his back.
                const float ux = slot[0] - L[0], uy = slot[1] - L[1];
                const float bA = side * std::atan2(std::fabs(ref[0] * ay - ref[1] * ax), -(ref[0] * ax + ref[1] * ay));
                const float bS = std::atan2(ref[0] * uy - ref[1] * ux, -(ref[0] * ux + ref[1] * uy));
                constexpr float LEAD_RAD = .785398163f; // waypoint lead, 45 deg
                const float bW = bA + maxf(-LEAD_RAD, minf(LEAD_RAD, bS - bA)), cb = std::cos(bW), sb = std::sin(bW);
                tgt[0] = L[0] + r * (-ref[0] * cb - ref[1] * sb);
                tgt[1] = L[1] + r * (-ref[1] * cb + ref[0] * sb);
                roll = true;
            }
            tgt[2] = L[2];
            br = BRANCH_SIDESTEP;
        }
    }
    // Idle sidestep that cannot progress (the waypoint is reached and the line is still blocked; degenerate geometry
    // only): stand if the spot is acceptable, otherwise go straight on to the slot. Never park at a waypoint.
    if (roll && dist2d(A, tgt) < c.stop_m) {
        roll = false;
        if (acceptable(A, hi)) {
            copy3(slot, A);
            want = dL;
            br = BRANCH_STOP;
        } else {
            copy3(tgt, slot);
            br = goal;
        }
    }

    // 7. Start/stop hysteresis: start beyond start_m from the slot (or beyond want+leash from the leader, or to
    // sidestep); stop inside stop_m, only while the leader is idle. Nothing flips inside stop_m..start_m.
    const float dS = dist2d(A, slot);
    if (br == BRANCH_SOLO || br == BRANCH_AIR || br == BRANCH_STOP)
        s.moving = false;
    else if (!s.moving) {
        if (br == BRANCH_SIDESTEP || dS > c.start_m || dL > want + c.leash_m) s.moving = true;
    } else if (!s.leader_moving && br != BRANCH_SIDESTEP && dS < c.stop_m)
        s.moving = false;
    if (!s.moving && br != BRANCH_SOLO && br != BRANCH_AIR) br = BRANCH_STOP;

    // Along-path lag behind the trail slot (> 0 behind, < 0 ahead). While the leader walks, steer at a carrot 1 m ahead
    // along the path from the slot (pure pursuit: no heading noise at the slot itself). Overtake guard: an ally already
    // ahead of its slot aims 1 m ahead of itself instead, so it never turns back; the speed lets the slot pass.
    const float lag = (slot[0] - A[0]) * T[0] + (slot[1] - A[1]) * T[1];
    const bool follow_zone = s.moving && s.leader_moving && br == BRANCH_TRAIL, ahead = follow_zone && lag < 0.f;
    if (follow_zone) {
        const float* from = ahead ? A : slot;
        tgt[0] = from[0] + T[0];
        tgt[1] = from[1] + T[1];
        tgt[2] = slot[2];
    }

    // 8. Steering target: refresh at most every retarget_ms, at once on a branch change or a slot jump > 0.5 m.
    // While the leader walks the slot glides continuously, so the target follows every think (no stale point behind);
    // so does the rolling idle-sidestep waypoint, which is defined relative to the ally's own bearing.
    if (s.moving) {
        const bool due = !s.have_target || br != s.branch || uint32_t(in.now_ms - s.retarget_at) >= c.retarget_ms ||
                         dist2d(tgt, s.target) > c.retarget_move_m || follow_zone || roll;
        if (due) {
            copy3(s.target, tgt);
            s.retarget_at = in.now_ms;
            s.have_target = true;
        }
    } else
        s.have_target = false;
    s.branch = br;

    // 9. Speed (K2 rule) and gait.
    float speed = 0.f;
    if (s.moving) {
        const float base = base_speed(dS, dL, s.leader_moving, vL, walk_rate, run_rate);
        if (follow_zone && (dS <= c.start_m || ahead)) {
            // At the slot: pace match (deviation from K2's x0.9-within-1 m tier, which settles 1 m behind the slot):
            // leader speed + 1.5/s x lag, kept within 0.6..1.2 x leader speed. Far ahead of the slot (after a Tab or a
            // sidestep): 0.6 x leader speed until it passes. No run floor in either (a brief slide is accepted).
            const bool at_slot = dS <= c.start_m;
            const float v = at_slot ? maxf(.6f * vL, minf(vL + 1.5f * lag, 1.2f * vL)) : .6f * vL;
            s.run = gait(s.run, at_slot ? base : v, c);
            speed = gait_speed(s.run, v, c, true);
        } else {
            s.run = gait(s.run, base, c);
            speed = gait_speed(s.run, base * distance_scale(dS), c, false);
        }
    } else
        s.run = false;

    // 10. Facing: moving -> heading to the target; standing -> the leader's facing, head looks at him.
    float desired = in.ally_yaw;
    if (s.moving) {
        const float tx = s.target[0] - A[0], ty = s.target[1] - A[1];
        if (tx * tx + ty * ty > 1e-6f) desired = std::atan2(ty, tx);
    } else if (br == BRANCH_STOP) {
        desired = in.leader_yaw;
        o.look_at_leader = true;
    }

    o.branch = br;
    o.src = s.src;
    o.reset = rr;
    o.index = s.index;
    o.mirror = s.mirror;
    o.moving = s.moving;
    o.leader_moving = s.leader_moving;
    o.run = s.moving && s.run;
    copy3(o.slot, slot);
    if (s.moving)
        copy3(o.target, s.target);
    else
        copy3(o.target, slot);
    o.dist_slot_m = dS;
    o.dist_leader_m = dL;
    o.want_m = want;
    o.speed_mps = speed;
    o.run_cap_mps = maxf(run_rate, speed);
    o.desired_yaw = wrap(desired);
    o.yaw_err = wrap(desired - in.ally_yaw);
    o.cmd = command(in.ally_yaw, desired, speed, s.moving);
    o.trail_points = s.count;
    o.trail_m = trail_m;
    return o;
}

} // namespace kja_follow
