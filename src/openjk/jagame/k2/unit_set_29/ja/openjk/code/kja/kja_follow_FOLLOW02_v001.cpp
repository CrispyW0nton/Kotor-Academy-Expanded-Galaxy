// GPL-2.0-only. PT6 FOLLOW02 (Claude 2026-10-05): JA steering glue for the K2-style companion follow controller.
//
// Director (playtest 5): "the companions follow a little too close and they run around the player in a glitch way,
// instead of running normally". Plan: research/playtest5_v001/FOLLOW_PLAN_v001.md stage 2. The pure controller
// (trail, slots, hysteresis, K2 speed rule, gait, facing command) is protocol/kja_follow_FOLLOW02_v001.h; this file keeps
// one kja_follow::State per owned ally slot, fills the JA half of kja_follow::In, and applies the Out through stock
// STEER (Activate / Seek / AvoidCollisions / DeActivate), ps.moveDir / ps.speed, the ucmd and NPCInfo->stats.
// Called from KJA_CompFollow (kja_npc_ENEMY01_v002.cpp) when kja_comp_follow_mode is 1, inside NPC_RunBehavior, so the
// NPC / NPCInfo / client / ucmd globals belong to `e`.
#include "../game/b_local.h"
#include "../game/g_nav.h"
#include "../game/g_navigator.h"
#include "../game/wp_saber.h"
#include "kja_follow_FOLLOW02_v001.h"
#include "kja_compfollow_COMPFOLLOW01_v001.h"
#include "kja_compfollow_wire_COMPFOLLOW01_v001.h"

// Stock follow preamble pieces (NPC_behavior.cpp:552ff, :592ff, :752-769); kept exactly as NPC_BSFollowLeader uses them.
extern bool NPC_BSFollowLeader_UpdateLeader(void);
extern bool NPC_BSFollowLeader_InFullBodyAttack(void);
extern void NPC_BSFollowLeader_UpdateEnemy(void);
extern bool NPC_BSFollowLeader_CanAttack(void);
extern bool NPC_BSFollowLeader_AttackEnemy(void);
extern void NPC_SetLookTarget(gentity_t* self, int entNum, int clearTime);

namespace {
constexpr int kSlots = 7;            // = KJA_NPC_SLOTS (grant slot i)

struct Ally {
    uint32_t id = 0, epoch = 0;      // grant keys; a change starts the State fresh
    int lastThink = -100000;         // taken_mask only counts allies that thought within 2 s
    int logAt = 0;                   // next periodic log line
    unsigned loggedBranch = 0xffu;   // log on every branch change
    unsigned pendingReset = 0;       // a reset waits for the line budget
    kja_follow::State st{};
    kja_compfollow::State close{};
    int jumpAfter = 0;
    uint32_t yieldsSeen = 0; bool wasYielding = false; int yieldNoneLogAt = 0;   // COMPYIELD53 log state
};
Ally allies[kSlots];
int logWindow = -100000, logLines = 0;   // at most 4 follow lines per second, all slots together

cvar_t *spacing = nullptr, *idleMin = nullptr, *startM = nullptr, *stopM = nullptr, *personal = nullptr,
    *walkMps = nullptr, *runMps = nullptr, *retargetMs = nullptr, *followLog = nullptr;
void configure() {
    if (spacing) return;
    // Defaults = kja_follow::Config = FOLLOW_PLAN stage 2 "Cvars"; ja/dist/kja.cfg sets the same values explicitly.
    spacing = gi.cvar("kja_comp_trail_spacing_m", "1.0", CVAR_ARCHIVE);
    idleMin = gi.cvar("kja_comp_idle_min_m", "2.0", CVAR_ARCHIVE);
    startM = gi.cvar("kja_comp_start_m", "1.0", CVAR_ARCHIVE);
    stopM = gi.cvar("kja_comp_stop_m", "0.35", CVAR_ARCHIVE);
    personal = gi.cvar("kja_comp_personal_m", "1.0", CVAR_ARCHIVE);
    walkMps = gi.cvar("kja_comp_walk_mps", "1.7", CVAR_ARCHIVE);
    runMps = gi.cvar("kja_comp_run_mps", "2.0", CVAR_ARCHIVE);
    retargetMs = gi.cvar("kja_comp_retarget_ms", "250", CVAR_ARCHIVE);
    followLog = gi.cvar("kja_comp_follow_log", "1", 0);
}
float cvarIn(const cvar_t* c, float fallback, float lo, float hi) {
    const float v = c ? c->value : fallback;
    return std::isfinite(v) ? (v < lo ? lo : v > hi ? hi : v) : fallback;
}
void readConfig(kja_follow::Config& c) {
    c.spacing_m = cvarIn(spacing, 1.0f, 0.f, 10.f);
    c.idle_min_m = cvarIn(idleMin, 2.0f, 0.5f, 15.f);
    c.start_m = cvarIn(startM, 1.0f, 0.1f, 10.f);
    c.stop_m = cvarIn(stopM, 0.35f, 0.05f, c.start_m);          // stop band never wider than the start band
    c.personal_m = cvarIn(personal, 1.0f, 0.3f, 5.f);
    c.walk_mps = cvarIn(walkMps, 1.7f, 0.5f, 10.f);
    c.run_mps = cvarIn(runMps, 2.0f, c.walk_mps, 12.f);          // run threshold above the walk threshold (hysteresis)
    c.retarget_ms = uint32_t(cvarIn(retargetMs, 250.f, 0.f, 5000.f));
}
// The stock trace test of NPCJUMP's grounded(): K2-owned periods force the player's groundEntityNum NONE.
bool traceGround(gentity_t* ent) {
    vec3_t down = {ent->currentOrigin[0], ent->currentOrigin[1], ent->currentOrigin[2] - 6};
    trace_t t; gi.trace(&t, ent->currentOrigin, ent->mins, ent->maxs, down, ent->s.number, MASK_PLAYERSOLID, G2_NOCOLLIDE, 0);
    return !t.startsolid && !t.allsolid && t.fraction < 1.f && t.plane.normal[2] >= 0.7f;
}
// Only real party followers use the new controller. The stock follow-mode switch still works.
cvar_t *closeOn = nullptr, *closeStart = nullptr, *closeStop = nullptr, *closeCatch = nullptr,
    *closeGain = nullptr, *closeMax = nullptr, *closeStall = nullptr, *closeYield = nullptr;

bool closeMode() {
    if (!closeOn) {
        closeOn = gi.cvar("kja_compfollow01", "1", CVAR_ARCHIVE);
        closeStart = gi.cvar("kja_compfollow_start_m", "3.5", CVAR_ARCHIVE);
        closeStop = gi.cvar("kja_compfollow_stop_m", "2", CVAR_ARCHIVE);
        closeCatch = gi.cvar("kja_compfollow_catch_m", "6", CVAR_ARCHIVE);
        closeGain = gi.cvar("kja_compfollow_gain_mps", "1.8", CVAR_ARCHIVE);
        closeMax = gi.cvar("kja_compfollow_max_mps", "12", CVAR_ARCHIVE);
        closeStall = gi.cvar("kja_compfollow_stall_ms", "2200", CVAR_ARCHIVE);
        closeYield = gi.cvar("kja_compyield53", "1", CVAR_ARCHIVE);   // COMPYIELD53: 0 = the old stand-anywhere rule
    }
    return closeOn->integer != 0;
}
kja_compfollow::Config closeConfig() {
    kja_compfollow::Config c;
    c.start_m = cvarIn(closeStart, c.start_m, 3.f, 7.f);
    c.close_stop_m = cvarIn(closeStop, c.close_stop_m, 1.5f, c.start_m - .7f);
    c.catch_m = cvarIn(closeCatch, c.catch_m, c.start_m + .5f, 14.f);
    c.catch_gain_mps = cvarIn(closeGain, c.catch_gain_mps, .5f, 4.f);
    c.max_mps = cvarIn(closeMax, c.max_mps, 6.f, 16.f);
    c.yield = !closeYield || closeYield->integer != 0;
    return c;
}
bool doorNear(gentity_t* e, const vec3_t p, float margin = 8.f) {
    vec3_t lo = {p[0] + e->mins[0] - margin, p[1] + e->mins[1] - margin, p[2] + e->mins[2] + 2};
    vec3_t hi = {p[0] + e->maxs[0] + margin, p[1] + e->maxs[1] + margin, p[2] + e->maxs[2]};
    gentity_t* touches[24];
    const int n = gi.EntitiesInBox(lo, hi, touches, 24);
    if (n >= 24) return true; // a saturated broadphase cannot qualify the location
    for (int i = 0; i < n; ++i) {
        const gentity_t* other = touches[i];
        if (other && other->inuse && other->targetname && !strncmp(other->targetname, "kja_d", 5)
            && other->targetname[5] >= '0' && other->targetname[5] <= '9') return true;
    }
    return false;
}
bool walkGoal(gentity_t* e, const kja_follow::In& in, const float goal[3], float metres, vec3_t out) {
    using namespace kja_compfollow;
    const float d = dist2d(in.ally_pos, goal);
    if (d < .28f || d > 14.f || !clear_player(in.ally_pos, goal, in.leader_pos)) return false;
    const vec3_t mins = {e->mins[0], e->mins[1], e->mins[2] + STEPSIZE};
    vec3_t from = {e->currentOrigin[0], e->currentOrigin[1], e->currentOrigin[2] + 2.f};
    vec3_t to = {goal[0] * metres, goal[1] * metres, goal[2] * metres + 2.f};
    trace_t sweep;
    gi.trace(&sweep, from, mins, e->maxs, to, e->s.number,
        MASK_NPCSOLID | CONTENTS_BOTCLIP, G2_NOCOLLIDE, 0);
    if (sweep.startsolid || sweep.allsolid || sweep.fraction < 1.f) return false;

    const int n = int(std::ceil(d / .45f));
    for (int i = 1; i <= n; ++i) {
        const float f = float(i) / float(n);
        vec3_t top, bot;
        for (int k = 0; k < 3; ++k) top[k] = from[k] + (to[k] - from[k]) * f;
        top[2] += e->mins[2] + STEPSIZE;
        VectorCopy(top, bot);
        bot[2] -= 2.f * STEPSIZE + 3.f;
        trace_t floor;
        gi.trace(&floor, top, nullptr, nullptr, bot, e->s.number, MASK_SOLID, G2_NOCOLLIDE, 0);
        if (floor.startsolid || floor.allsolid || floor.fraction >= 1.f || floor.plane.normal[2] < .7f) return false;
        if (i == n) to[2] = floor.endpos[2] - e->mins[2];
    }
    VectorCopy(to, out);
    return true;
}
bool closeRoute(gentity_t* e, const kja_compfollow::State& s, const kja_follow::In& in,
    const kja_follow::Out& o, float metres, bool atDoor, vec3_t out, bool& crumb) {
    if (walkGoal(e, in, o.target, metres, out) && !doorNear(e, out)) return true;
    int tried = 0;
    const float currentRange = kja_compfollow::dist2d(in.ally_pos, s.anchor);
    for (unsigned age = 0; age < s.count && tried < 6; ++age) {
        const float* p = kja_compfollow::point(s, age);
        const float from = kja_compfollow::dist2d(p, in.ally_pos);
        const float gap = kja_compfollow::dist2d(p, s.anchor);
        if (from < .5f || from > 5.f || gap < 1.55f ||
            std::fabs(p[2] - in.ally_pos[2]) > 1.5f) continue;
        if (gap > currentRange + .6f && age + 1 < s.count && !atDoor) {
            // A corner can initially lead sideways. Bound backwards steps by actual trail age below.
            const float* next = kja_compfollow::point(s, age + 1);
            if (kja_compfollow::dist2d(in.ally_pos, next) >= from) continue;
        }
        ++tried;
        if (walkGoal(e, in, p, metres, out) && (!atDoor || !doorNear(e, out))) {
            crumb = true;
            return true;
        }
    }
    // A newly granted ally may be beyond its short trail. Check only the first 10 m of the direct route.
    const float gap = kja_compfollow::dist2d(o.target, in.ally_pos);
    if (gap > 14.f) {
        const float t = 10.f / gap;
        const float probe[3] = {in.ally_pos[0] + t * (o.target[0] - in.ally_pos[0]),
            in.ally_pos[1] + t * (o.target[1] - in.ally_pos[1]), in.ally_pos[2]};
        if (walkGoal(e, in, probe, metres, out) && !doorNear(e, out)) return true;
    }
    if (atDoor) {
        // Clear the opening via one short step. The player keeps priority on either side.
        for (int i = 0; i < 4; ++i) {
            const float yaw = std::atan2(s.heading[1], s.heading[0]) + float(M_PI) * .5f * i;
            const float exit[3] = {in.ally_pos[0] + 1.2f * std::cos(yaw),
                in.ally_pos[1] + 1.2f * std::sin(yaw), in.ally_pos[2]};
            if (walkGoal(e, in, exit, metres, out) && !doorNear(e, out)) return true;
        }
    }
    return false;
}
// COMPYIELD53: the spot a yielding ally walks to. Keep the picked one while it stays walkable; otherwise try, in the lane
// frame at the time of the pick: own side 1.5 m (0.3 m further ahead, so the step never closes on him), other side, diagonal
// ahead on each side, straight ahead to 3.6 m (a doorway: go on through). walkGoal keeps every route off his 1.1 m cylinder.
bool yieldRoute(gentity_t* e, kja_compfollow::State& s, const kja_follow::In& in, const kja_follow::Out& o, float metres,
    vec3_t out) {
    if (s.yield_goal_set && walkGoal(e, in, s.yield_goal, metres, out) && !doorNear(e, out)) return true;
    s.yield_goal_set = false;
    float h[2], f, l;
    kja_compfollow::lane(s, in, o.leader_moving, h, f, l);
    const float side = l >= 0.f ? 1.f : -1.f;
    const float cand[5][2] = {{f + .3f, side * 1.5f}, {f + .3f, -side * 1.5f}, {f + 1.5f, side * 1.4f},
        {f + 1.5f, -side * 1.4f}, {3.6f, l}};
    for (int i = 0; i < 5; ++i) {
        const float g[3] = {in.leader_pos[0] + h[0] * cand[i][0] + h[1] * cand[i][1],
            in.leader_pos[1] + h[1] * cand[i][0] - h[0] * cand[i][1], in.ally_pos[2]};
        if (walkGoal(e, in, g, metres, out) && !doorNear(e, out)) {
            kja_compfollow::copy3(s.yield_goal, g); s.yield_goal_set = true; s.yield_pick = uint8_t(i + 1);
            return true;
        }
    }
    return false;
}
bool closeJump(gentity_t* e, Ally& a, const kja_follow::In& in, const kja_follow::Out& o, float metres) {
    const int rank = e->client->ps.forcePowerLevel[FP_LEVITATION];
    if (rank < 1 || rank > 3 || !in.leader_ground || e->client->ps.groundEntityNum == ENTITYNUM_NONE ||
        level.time < a.jumpAfter || level.time < e->NPC->jumpNextCheckTime ||
        !gi.cvar("kja_npc_jump", "1", CVAR_ARCHIVE)->integer) return false;
    const float dz = o.slot[2] - in.ally_pos[2];
    const float d = kja_compfollow::dist2d(o.slot, in.ally_pos);
    if (d < 1.1f || d > 6.f || dz < -3.5f ||
        dz * metres > forceJumpHeightMax[rank] - 12.f ||
        !kja_compfollow::clear_player(in.ally_pos, o.slot, in.leader_pos)) return false;
    a.jumpAfter = level.time + 1200;
    vec3_t top = {o.slot[0] * metres, o.slot[1] * metres, o.slot[2] * metres + STEPSIZE};
    vec3_t bot = {top[0], top[1], o.slot[2] * metres - 2.f * STEPSIZE};
    trace_t floor;
    gi.trace(&floor, top, e->mins, e->maxs, bot, e->s.number,
        MASK_NPCSOLID | CONTENTS_BOTCLIP, G2_NOCOLLIDE, 0);
    if (floor.startsolid || floor.allsolid || floor.fraction >= 1.f || floor.plane.normal[2] < .7f ||
        floor.entityNum != ENTITYNUM_WORLD || doorNear(e, floor.endpos)) return false;
    floor.endpos[2] += 1.f;
    // Short jumps may clear a pit. Refuse a wall or closed door at landing height.
    vec3_t eye = {e->currentOrigin[0], e->currentOrigin[1], std::max(e->currentOrigin[2], floor.endpos[2]) + STEPSIZE};
    vec3_t aim = {top[0], top[1], eye[2]};
    trace_t wall;
    gi.trace(&wall, eye, nullptr, nullptr, aim, e->s.number, MASK_SOLID, G2_NOCOLLIDE, 0);
    if (wall.startsolid || wall.allsolid || wall.fraction < 1.f) return false;
    const int flags = e->NPC->scriptFlags;
    e->NPC->scriptFlags |= SCF_NAV_CAN_JUMP;
    const bool jumped = NPC_TryJump(floor.endpos, 6.f * metres, -3.5f * metres) != qfalse;
    e->NPC->scriptFlags = flags;
    if (jumped && e->NPC->jumpBackupTime > level.time) {
        // A wall immediately ahead can arm stock backwards movement. Follow uses the next route check instead.
        e->NPC->jumpBackupTime = 0;
        return false;
    }
    if (jumped) gi.Printf("COMPFOLLOW01 jump id=%08x gap_m=%.2f dz_m=%.2f\n", a.id, d, dz);
    return jumped;
}
float hspeed(const vec3_t v) { return sqrtf(v[0] * v[0] + v[1] * v[1]); }
// Glue fallback when STEER::SafeToGoTo refuses the target (KJA maps have no nav nodes, so SafeToGoTo fails beyond
// 400 u or around a corner and NAV::GoTo can never path): walk the leader's own recorded trail instead. Take the newest
// sample (nearest the leader along the path) that is within 100 u of the ally, within a step of its height and in clear
// box line; the leader walked there, so it is ground. At most 4 traces.
bool breadcrumb(gentity_t* e, const kja_follow::State& st, float metres, vec3_t out) {
    int traces = 0;
    for (unsigned k = 0; k < st.count && traces < 4; ++k) {
        const float* p = kja_follow::detail::trail_at(st, k);
        vec3_t at = {p[0] * metres, p[1] * metres, p[2] * metres};
        if (DistanceHorizontal(e->currentOrigin, at) > 100.f || fabsf(at[2] - e->currentOrigin[2]) > STEPSIZE + 30.f) continue;
        ++traces;
        vec3_t from = {e->currentOrigin[0], e->currentOrigin[1], e->currentOrigin[2] + STEPSIZE};
        vec3_t to = {at[0], at[1], at[2] + STEPSIZE};
        trace_t t; gi.trace(&t, from, e->mins, e->maxs, to, e->s.number, e->clipmask, G2_NOCOLLIDE, 0);
        if (t.startsolid || t.allsolid || t.fraction < 1.f) continue;
        VectorCopy(at, out); return true;
    }
    return false;
}
void logLine(int slot, Ally& a, gentity_t* e, gentity_t* L, const kja_follow::Out& o, unsigned branch, float metres,
    float scale, bool navStuck) {
    if (!followLog || !followLog->integer) return;
    const bool change = branch != a.loggedBranch || o.reset != kja_follow::RESET_NONE || a.pendingReset;
    if (o.reset != kja_follow::RESET_NONE) a.pendingReset = o.reset;
    if (!change && level.time < a.logAt) return;
    if (level.time - logWindow >= 1000 || level.time < logWindow) { logWindow = level.time; logLines = 0; }
    if (logLines >= 4) return;                          // budget spent: a pending change logs on a later think
    ++logLines; a.logAt = level.time + 2000; a.loggedBranch = branch;
    const playerState_t& ps = e->client->ps;
    gi.Printf("COMP01 follow02 slot=%d id=%08x idx=%u src=%s dist_m=%.2f want_m=%.2f slot_m=%.2f branch=%s%s ally_mps=%.2f "
        "lead_mps=%.2f yaw_err=%.0f scale=%.2f legs=%d walk=%d run=%d mirror=%d trail=%u/%.1fm reset=%s\n",
        slot, a.id, unsigned(o.index), kja_follow::source_name(o.src), o.dist_leader_m, o.want_m, o.dist_slot_m,
        branch == kja_follow::BRANCH_COUNT ? "attack" : kja_follow::branch_name(branch), navStuck ? "(stuck)" : "",
        hspeed(ps.velocity) / metres, L && L->client ? hspeed(L->client->ps.velocity) / metres : 0.f,
        o.yaw_err * 180.f / float(M_PI), scale, ps.legsAnim, (ucmd.buttons & BUTTON_WALKING) ? 1 : 0, NPCInfo->stats.runSpeed,
        o.mirror ? 1 : 0, unsigned(o.trail_points), o.trail_m, kja_follow::reset_name(a.pendingReset));
    a.pendingReset = kja_follow::RESET_NONE;
}
}  // namespace

#include "kja_compidle_COMPIDLE13O_v001.inl"   // COMPIDLE13O v001 (Nov 15): calm companions near the player (KJA_CompIdle13oApply)
unsigned KJA_Comp13nStuck(int slot, uint32_t id, bool stuck, float dist_m);   // COMPANION13N v001: kja_comp13n_COMPANION13N_v001.inl
bool KJA_CompFollow01Enabled() { return closeMode(); }
bool KJA_CompFollow01TrailClear(gentity_t* player, float metres) {
    return player && player->client && !doorNear(player, player->currentOrigin, .65f * metres);
}
void KJA_Follow02Forget(int slot) {
    if (slot >= 0 && slot < kSlots) allies[slot] = Ally{};
}

// One follow think for owned ally `e` in grant slot `slot`. `in` arrives with its K2 half filled by KJA_CompFollow
// (leader_id, area_id, solo, range_m, k2_bits, leader_k2_owned, walk/run rates); `tmpl` = template stats saved at
// configureOwned, nullptr = leave NPCInfo->stats alone. Returns the kja_follow::Branch for the npc status word
// (BRANCH_COUNT = the stock preamble handed a saber ally to BS_HUNT_AND_KILL this think).
int KJA_Follow02Think(gentity_t* e, int slot, uint32_t id, uint32_t epoch, float metres, kja_follow::In& in,
    const kja_follow::Stats* tmpl) {
    if (!e || e != NPC || !e->client || !e->NPC || slot < 0 || slot >= kSlots || !(metres > 0.f)) return kja_follow::BRANCH_STOP;
    gentity_t* L = &g_entities[0];
    if (!L->client) return kja_follow::BRANCH_STOP;
    configure();
    Ally& a = allies[slot];
    if (a.id != id || a.epoch != epoch) { a = Ally{}; a.id = id; a.epoch = epoch; }
    a.lastThink = level.time;
    playerState_t& ps = e->client->ps;

    // JA half of In (metres, m/s, radians; origin for both bodies, as the header asks for one reference point).
    readConfig(in.cfg);
    in.now_ms = uint32_t(level.time);
    for (int k = 0; k < 3; ++k) {
        in.leader_pos[k] = L->currentOrigin[k] / metres; in.leader_vel[k] = L->client->ps.velocity[k] / metres;
        in.ally_pos[k] = e->currentOrigin[k] / metres;
    }
    in.leader_yaw = DEG2RAD(L->client->ps.legsYaw);    // body yaw, as published to K2 (kja_game.cpp:430)
    in.leader_ground = L->client->ps.groundEntityNum != ENTITYNUM_NONE || (in.leader_k2_owned && traceGround(L));
    in.ally_yaw = DEG2RAD(ps.viewangles[YAW]);
    const unsigned partyIndex = in.k2_bits & kja_follow::PARTY_INDEX_MASK;
    const bool close = (partyIndex == 1 || partyIndex == 2) && closeMode();
    if (close && in.now_ms < a.close.last_ms) a.jumpAfter = 0;
    const bool atDoor = close && doorNear(e, e->currentOrigin);
    if (close) in.leader_pos[2] += (L->mins[2] - e->mins[2]) / metres;
    in.taken_mask = 0;
    for (int j = 0; j < kSlots; ++j)
        // PT6 FOLLOW02 (Claude 2026-10-05): lastThink <= level.time: a State left from before a map reload
        // (level.time restarted) is stale, not taken.
        if (j != slot && allies[j].id && allies[j].lastThink <= level.time && level.time - allies[j].lastThink <= 2000 &&
            allies[j].st.index)
            in.taken_mask |= 1u << allies[j].st.index;
    auto setStats = [&](const kja_follow::Out& o) {   // catch-up: runSpeed = max(template, run_cap); walk and yaw stay template
        if (!tmpl) return;
        const kja_follow::Stats st = kja_follow::apply_stats(*tmpl, &o, metres);
        NPCInfo->stats.runSpeed = int(st.run_speed + .5f); NPCInfo->stats.walkSpeed = int(st.walk_speed + .5f);
        NPCInfo->stats.yawSpeed = st.yaw_speed;
    };

    // Solo/stay: the State still sees the toggle (RESET_SOLO); the body keeps the pre-FOLLOW02 stay behaviour
    // (angles only; KJA_CompCmd zeroes the command).
    if (in.solo) {
        const kja_follow::Out o = close ? kja_compfollow::step(a.close, in, partyIndex, atDoor, closeConfig())
            : kja_follow::step(a.st, in);
        setStats(o);
        NPC_UpdateAngles(qtrue, qtrue);
        logLine(slot, a, e, L, o, kja_follow::BRANCH_SOLO, metres, 0.f, false);
        return kja_follow::BRANCH_SOLO;
    }

    // Stock preamble (NPC_BSFollowLeader :776-806): jumping, leader with its enterTime guard, full-body attack, enemy.
    if (NPC_Jumping()) return kja_follow::BRANCH_AIR;
    if (!NPC_BSFollowLeader_UpdateLeader()) return kja_follow::BRANCH_STOP;
    if (NPC_BSFollowLeader_InFullBodyAttack()) return a.st.branch;
    if (!close) NPC_BSFollowLeader_UpdateEnemy();
    bool aiming = false;
    if (!close && NPC_BSFollowLeader_CanAttack()) {
        if (NPC_BSFollowLeader_AttackEnemy()) return kja_follow::BRANCH_COUNT;   // saber: stock hands over to BS_HUNT_AND_KILL
        aiming = true;                                              // ranged: steer, keep the firing angles
    }
    gentity_t* leader = NPC->client->leader;

    kja_follow::Out o = close ? kja_compfollow::step(a.close, in, partyIndex, atDoor, closeConfig())
        : kja_follow::step(a.st, in);
    if (!close) KJA_CompIdle13oApply(e, L, slot, id, epoch, metres, in, o, aiming);
    setStats(o);                                                    // before Activate: it reads stats.runSpeed
    unsigned branch = o.branch;
    bool stuck = false;
    vec3_t tgt = {o.target[0] * metres, o.target[1] * metres, o.target[2] * metres};
    bool usingCrumb = false;
    bool routed = false;
    // COMPYIELD53: a yielding ally walks to its checked spot; when none is walkable it stands this think (not stuck) and the
    // episode ends with a cooldown.
    const bool yielding = close && o.moving && a.close.yielding && o.branch == kja_follow::BRANCH_SIDESTEP;
    if (yielding) {
        routed = yieldRoute(e, a.close, in, o, metres, tgt);
        if (!routed) {
            a.close.yielding = false; a.close.yield_goal_set = false; a.close.yield_end = 5;
            a.close.yield_cool_ms = in.now_ms + 1500u;
            o.moving = false; o.run = false; o.speed_mps = 0.f; o.branch = kja_follow::BRANCH_STOP;
            branch = kja_follow::BRANCH_STOP;
            if (followLog && followLog->integer && level.time >= a.yieldNoneLogAt) {
                a.yieldNoneLogAt = level.time + 10000;
                gi.Printf("COMPYIELD53 none id=%08x idx=%u ahead_m=%.2f side_m=%.2f lead_mps=%.2f door=%d\n", id,
                    partyIndex, a.close.yield_f, a.close.yield_l, hspeed(L->client->ps.velocity) / metres, atDoor ? 1 : 0);
            }
        }
    } else if (close && o.moving) {
        routed = closeRoute(e, a.close, in, o, metres, atDoor, tgt, usingCrumb);
        if (!routed && closeJump(e, a, in, o, metres)) {
            kja_compfollow::no_progress(a.close, in, false, 0);
            return kja_follow::BRANCH_AIR;
        }
    }
    if (close && followLog && followLog->integer) {
        const kja_compfollow::State& y = a.close;
        if (y.yielding && y.yield_goal_set && y.yields != a.yieldsSeen) {
            a.yieldsSeen = y.yields;
            gi.Printf("COMPYIELD53 start id=%08x idx=%u ahead_m=%.2f side_m=%.2f lead_mps=%.2f pick=%u goal=(%.2f %.2f) "
                "door=%d\n", id, partyIndex, y.yield_f, y.yield_l, hspeed(L->client->ps.velocity) / metres,
                unsigned(y.yield_pick), y.yield_goal[0], y.yield_goal[1], atDoor ? 1 : 0);
        }
        if (a.wasYielding && !y.yielding) {
            static const char* const why[] = {"?", "lane", "reached", "timeout", "floor", "none"};
            gi.Printf("COMPYIELD53 end id=%08x why=%s after_ms=%u dist_m=%.2f\n", id, why[y.yield_end < 6 ? y.yield_end : 0],
                unsigned(in.now_ms - y.yield_ms), o.dist_leader_m);
        }
        a.wasYielding = y.yielding;
    }
    STEER::Activate(NPC);
    if (close && o.moving) {
        NAV::ClearPath(NPC);
        if (routed) {
            if (usingCrumb) branch = kja_follow::BRANCH_NAV;
            STEER::Seek(NPC, tgt, 0.f, 1.f, o.speed_mps * metres);
            if (STEER::AvoidCollisions(NPC, nullptr) != 0.f) STEER::Blocked(NPC, tgt);
        } else {
            STEER::Stop(NPC);
            branch = kja_follow::BRANCH_NAV;
            stuck = true;
        }
    } else if (o.moving && o.speed_mps > 0.f) {
        const float want = o.speed_mps * metres;
        vec3_t crumb;
        if (STEER::SafeToGoTo(NPC, tgt, NAV::GetNearestNode(tgt))) {
            NAV::ClearPath(NPC);
            STEER::Seek(NPC, tgt, metres, 1.0f, want);              // FOLLOW_PLAN: Seek(slot, slowing 1 m, desired speed)
            if (STEER::AvoidCollisions(NPC, leader) != 0.0f) STEER::Blocked(NPC, tgt);
        } else if (breadcrumb(NPC, a.st, metres, crumb)) {         // glue fallback 1: the leader's own trail
            NAV::ClearPath(NPC); branch = kja_follow::BRANCH_NAV;
            STEER::Seek(NPC, crumb, 0.0f, 1.0f, want);
            if (STEER::AvoidCollisions(NPC, leader) != 0.0f) STEER::Blocked(NPC, crumb);
        } else if (NAV::GoTo(NPC, tgt)) branch = kja_follow::BRANCH_NAV;        // stock fallback (:817-823)
        else { STEER::Stop(NPC); branch = kja_follow::BRANCH_NAV; stuck = true; }
    } else STEER::Stop(NPC);
    STEER::DeActivate(NPC, &ucmd);

    // Facing (FOLLOW_PLAN stage 2 item 5): moving -> face the steered velocity (STEER's own desiredYaw, which includes
    // collision avoidance), turn at the template yawSpeed, then move along the FACING only, scaled by cos(yaw error),
    // forwardmove >= 0 and rightmove 0: no backpedal (PMF_BACKWARDS_RUN, 0.75x) and no twisted-leg strafe.
    // Standing -> stop dead, face the leader's facing, head looks at him. A ranged ally aiming at an enemy keeps
    // STEER's stock command and its firing angles for this think.
    float scale = 0.f;
    if (!aiming) {
        if (o.moving && !stuck) {
            float steer = float(ps.speed);
            if (ucmd.forwardmove < 0) steer /= 0.75f;              // undo DeActivate's backwards slow-down
            float travel = o.desired_yaw;
            if (steer > 0.f && (ps.moveDir[0] != 0.f || ps.moveDir[1] != 0.f)) travel = atan2f(ps.moveDir[1], ps.moveDir[0]);
            NPCInfo->desiredYaw = AngleNormalize360(RAD2DEG(travel)); NPCInfo->desiredPitch = 0;
            NPC_UpdateAngles(qtrue, qtrue);
            const float facing = DEG2RAD(float(SHORT2ANGLE(ucmd.angles[YAW] + client->ps.delta_angles[YAW])));
            const float mps = steer / metres < o.speed_mps ? steer / metres : o.speed_mps;   // keep Seek's slowing
            const float advance = std::min(.85f, mps * .15f);
            const float next[3] = {in.ally_pos[0] + advance * std::cos(facing),
                in.ally_pos[1] + advance * std::sin(facing), in.ally_pos[2]};
            const bool clear = !close || kja_compfollow::clear_player(in.ally_pos, next, in.leader_pos);
            const kja_follow::Cmd c = kja_follow::command(facing, travel, mps, clear);
            scale = c.speed_scale;
            VectorSet(ps.moveDir, c.move_dir[0], c.move_dir[1], 0);
            ps.speed = int(c.speed_mps * metres);
            // PT6 FOLLOW02 (Claude 2026-10-05): turn in place first. command() returns forwardmove 0 past ~84 deg of
            // error but a residual speed; PM_WalkMove moves NPCs by moveDir*ps.speed regardless of forwardmove, so
            // that residual would slide the ally with idle legs.
            if (c.forwardmove == 0) { ps.speed = 0; VectorClear(ps.moveDir); }
            ucmd.forwardmove = ps.speed > 0 ? c.forwardmove : 0; ucmd.rightmove = 0; ucmd.upmove = 0;
            if (o.run) ucmd.buttons &= ~BUTTON_WALKING; else ucmd.buttons |= BUTTON_WALKING;   // gait hysteresis
        } else {
            VectorClear(ps.moveDir); ps.speed = 0;
            ucmd.forwardmove = ucmd.rightmove = ucmd.upmove = 0; ucmd.buttons &= ~BUTTON_WALKING;
            NPCInfo->desiredYaw = AngleNormalize360(RAD2DEG(o.desired_yaw)); NPCInfo->desiredPitch = 0;
            NPC_UpdateAngles(qtrue, qtrue);
            if (o.look_at_leader && leader) NPC_SetLookTarget(NPC, leader->s.number, level.time + 1000);
        }
    }
    if (close) {
        const bool watch = o.moving && in.leader_ground && ps.groundEntityNum != ENTITYNUM_NONE;
        const auto delay = uint32_t(cvarIn(closeStall, 2200.f, 1000.f, 10000.f));
        const bool stalled = kja_compfollow::no_progress(a.close, in, watch, delay);
        logLine(slot, a, e, L, o, branch, metres, scale, stuck || stalled);
        return int(branch) | (stalled ? int(kja_compfollow_wire::Stalled) : 0);
    }
    logLine(slot, a, e, L, o, branch, metres, scale, stuck);
    // COMPANION13N v001 (Claude 2026-11-14): stuck for kja_comp13n_stuck_ms -> bit 0x40 of the status branch byte (bridge rejoin).
    return int(branch) | int(KJA_Comp13nStuck(slot, id, stuck && o.moving, o.dist_leader_m));
}
#include "kja_comp13n_COMPANION13N_v001.inl"   // COMPANION13N v001: long straight-line steering + stuck flag (allies only)
