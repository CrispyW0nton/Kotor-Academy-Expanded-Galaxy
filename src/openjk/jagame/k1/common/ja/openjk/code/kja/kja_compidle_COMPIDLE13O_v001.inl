// GPL-2.0-only. COMPIDLE13O v001 (Claude 2026-11-15, build 13o): engine glue of the calm-companion layer.
// Included by kja_follow_FOLLOW02_v001.cpp (unit 183) after its anonymous namespace; called once per FOLLOW02 think, right
// after kja_follow::step, inside NPC_RunBehavior (NPC / NPCInfo / ucmd belong to `e`). The pure rules are
// kja_compidle_COMPIDLE13O_v001.h. Switch: kja_compidle13o (default 1; 0 = FOLLOW02 exactly as in 13n).
// Log (on change, at most one line per slot per kja_compidle13o_log_ms):
//   COMPIDLE13O ja slot=<i> id=<k2 id> idle=<from>-><to> why=<reason> dist_m=.. lead_mps=.. spot=(x,y) ...
#include "kja_compidle_COMPIDLE13O_v001.h"

namespace kja_compidle_game {
constexpr int kSlots = 7;   // = KJA_NPC_SLOTS
cvar_t *cvOn = nullptr, *cvNear = nullptr, *cvEnter = nullptr, *cvFar = nullptr, *cvPersonal = nullptr, *cvLos = nullptr,
    *cvLosMs = nullptr, *cvLosM = nullptr, *cvPath = nullptr, *cvPathM = nullptr, *cvTurnDeg = nullptr, *cvTurnMs = nullptr,
    *cvLog = nullptr, *cvLogMs = nullptr;
int loggedOn = -1;
struct Slot {
    uint32_t id = 0, epoch = 0;
    int lastThink = -100000;
    kja_compidle::State st{};
    int logAt = 0; unsigned suppressed = 0; bool pending = false; unsigned pendingWhy = 0;
    unsigned loggedMode = kja_compidle::MODE_FOLLOW;
};
Slot slots[kSlots];
struct Ctx { gentity_t* e; float metres; };

void configure() {
    if (cvOn) return;
    cvOn = gi.cvar("kja_compidle13o", "1", CVAR_ARCHIVE);
    cvNear = gi.cvar("kja_compidle13o_near_m", "1.4", CVAR_ARCHIVE);
    cvEnter = gi.cvar("kja_compidle13o_enter_m", "4.0", CVAR_ARCHIVE);
    cvFar = gi.cvar("kja_compidle13o_far_m", "6.0", CVAR_ARCHIVE);
    cvPersonal = gi.cvar("kja_compidle13o_personal_m", "1.0", CVAR_ARCHIVE);
    cvLos = gi.cvar("kja_compidle13o_los", "1", CVAR_ARCHIVE);
    cvLosMs = gi.cvar("kja_compidle13o_los_ms", "600", CVAR_ARCHIVE);
    cvLosM = gi.cvar("kja_compidle13o_los_m", "0.6", CVAR_ARCHIVE);
    cvPath = gi.cvar("kja_compidle13o_path", "1", CVAR_ARCHIVE);
    cvPathM = gi.cvar("kja_compidle13o_path_m", "1.0", CVAR_ARCHIVE);
    cvTurnDeg = gi.cvar("kja_compidle13o_turn_deg", "70", CVAR_ARCHIVE);
    cvTurnMs = gi.cvar("kja_compidle13o_turn_ms", "1500", CVAR_ARCHIVE);
    cvLog = gi.cvar("kja_compidle13o_log", "1", 0);
    cvLogMs = gi.cvar("kja_compidle13o_log_ms", "500", 0);
}
float cv(const cvar_t* c, float def, float lo, float hi) {
    const float v = c ? c->value : def;
    return std::isfinite(v) ? (v < lo ? lo : v > hi ? hi : v) : def;
}
void readCfg(kja_compidle::Config& k) {
    k.near_m = cv(cvNear, 1.4f, 0.5f, 10.f);
    k.enter_m = cv(cvEnter, 4.0f, k.near_m, 20.f);                 // enter never inside near
    k.far_m = cv(cvFar, 6.0f, k.enter_m + 0.5f, 40.f);             // leave band always outside the enter band (hysteresis)
    k.personal_m = cv(cvPersonal, 1.0f, 0.3f, k.near_m);
    k.los = !cvLos || cvLos->integer != 0;
    k.los_ms = uint32_t(cv(cvLosMs, 600.f, 0.f, 10000.f));
    k.los_m = cv(cvLosM, 0.6f, 0.2f, 3.f);
    k.path = !cvPath || cvPath->integer != 0;
    k.path_m = cv(cvPathM, 1.0f, 0.3f, 3.f);
    k.turn_deg = cv(cvTurnDeg, 70.f, 10.f, 180.f);
    k.turn_ms = uint32_t(cv(cvTurnMs, 1500.f, 0.f, 20000.f));
}
// Hull from the ally to the spot at step height, then ground below the spot (the trooperStep rule of unit 185).
bool clearSpot(void* p, const float*, const float* to) {
    const Ctx& c = *static_cast<const Ctx*>(p);
    gentity_t* e = c.e;
    vec3_t from = {e->currentOrigin[0], e->currentOrigin[1], e->currentOrigin[2] + STEPSIZE};
    vec3_t up = {to[0] * c.metres, to[1] * c.metres, e->currentOrigin[2] + STEPSIZE};
    trace_t t; gi.trace(&t, from, e->mins, e->maxs, up, e->s.number, e->clipmask, G2_NOCOLLIDE, 0);
    if (t.startsolid || t.allsolid || t.fraction < 1.f) return false;
    vec3_t down = {up[0], up[1], e->currentOrigin[2] - (STEPSIZE + 24)};
    gi.trace(&t, up, e->mins, e->maxs, down, e->s.number, e->clipmask, G2_NOCOLLIDE, 0);
    return !t.startsolid && !t.allsolid && t.fraction < 1.f && t.plane.normal[2] >= 0.7f;
}
bool rangedWeapon(int w) {
    return (w >= WP_BLASTER_PISTOL && w <= WP_CONCUSSION && w != WP_THERMAL && w != WP_TRIP_MINE && w != WP_DET_PACK) ||
        w == WP_BRYAR_PISTOL;
}
void logChange(int slot, Slot& S, const kja_compidle::Out& out, bool event) {
    if (!cvLog || !cvLog->integer) return;
    if (event) { S.pending = true; S.pendingWhy = out.why; }
    if (!S.pending) return;
    if (level.time < S.logAt && level.time >= S.logAt - 60000) { if (event) ++S.suppressed; return; }
    S.logAt = level.time + int(cv(cvLogMs, 500.f, 0.f, 10000.f));
    gi.Printf("COMPIDLE13O ja slot=%d id=%08x idle=%s->%s why=%s dist_m=%.2f lead_mps=%.2f spot=(%.2f,%.2f) holds=%u shifts=%u "
        "turns=%u no_spot=%u suppressed=%u\n", slot, S.id, kja_compidle::mode_name(S.loggedMode), kja_compidle::mode_name(out.mode),
        kja_compidle::why_name(S.pendingWhy), out.dist_leader_m, out.lead_mps, S.st.spot[0], S.st.spot[1], S.st.holds, S.st.shifts,
        S.st.turns, S.st.no_spot, S.suppressed);
    S.loggedMode = out.mode; S.pending = false; S.suppressed = 0;
}

// One calm-layer decision for owned ally `e` (grant slot `slot`) on this FOLLOW02 think. `fin` = the In FOLLOW02 just
// stepped with; `o` = its Out, rewritten in place for HOLD (stand, face the heading), SHIFT (walk to the chosen spot) and the
// walking-pace cap. `aiming` = the stock preamble found an enemy this ranged ally can shoot (combat: no calm layer).
// (Inside this namespace so kSlots / configure never meet the glue's anonymous-namespace names.)
bool apply(gentity_t* e, gentity_t* L, int slot, uint32_t id, uint32_t epoch, float metres,
    const kja_follow::In& fin, kja_follow::Out& o, bool aiming) {
    if (!e || !L || !L->client || slot < 0 || slot >= kSlots || !(metres > 0.f)) return false;
    configure();
    const int on = cvOn->integer ? 1 : 0;
    if (on != loggedOn) {
        loggedOn = on;
        gi.Printf("COMPIDLE13O ja config enabled=%d near_m=%.1f enter_m=%.1f far_m=%.1f personal_m=%.1f los=%d los_ms=%d path=%d "
            "turn_deg=%.0f turn_ms=%d (calm layer after FOLLOW02 step)\n", on, cvNear->value, cvEnter->value, cvFar->value,
            cvPersonal->value, cvLos->integer, cvLosMs->integer, cvPath->integer, cvTurnDeg->value, cvTurnMs->integer);
    }
    Slot& S = slots[slot];
    // A new grant, or a gap in FOLLOW02 thinks (combat, release, map reload): start fresh, never resume an old spot.
    if (S.id != id || S.epoch != epoch || level.time - S.lastThink > 500 || level.time < S.lastThink) {
        S = Slot{}; S.id = id; S.epoch = epoch;   // starts in follow; combat hand-offs log as "COMP01 follow02 restore"
    }
    S.lastThink = level.time;

    Ctx ctx{e, metres};
    kja_compidle::In ci{};
    readCfg(ci.cfg);
    ci.now_ms = uint32_t(level.time);
    ci.enabled = on != 0;
    ci.combat = aiming || e->enemy != nullptr;
    ci.solo = fin.solo;
    ci.reset = o.reset == kja_follow::RESET_INIT || o.reset == kja_follow::RESET_AREA || o.reset == kja_follow::RESET_LEADER ||
        o.reset == kja_follow::RESET_TELEPORT || o.reset == kja_follow::RESET_SOLO;
    ci.leader_ground = fin.leader_ground;
    ci.leader_ranged = rangedWeapon(L->client->ps.weapon) || L->client->ps.weaponstate == WEAPON_FIRING;
    for (int k = 0; k < 3; ++k) { ci.leader_pos[k] = fin.leader_pos[k]; ci.ally_pos[k] = fin.ally_pos[k]; }
    ci.leader_vel[0] = fin.leader_vel[0]; ci.leader_vel[1] = fin.leader_vel[1];
    ci.leader_yaw = fin.leader_yaw;
    ci.view_yaw = DEG2RAD(L->client->ps.viewangles[YAW]);
    ci.ally_yaw = fin.ally_yaw;
    ci.walk_mps = fin.walk_rate_mps > 0.1f ? fin.walk_rate_mps : 1.5f;
    ci.walk_cap_mps = fin.cfg.run_mps;
    ci.clear = clearSpot; ci.ctx = &ctx;
    const kja_compidle::Out out = kja_compidle::step(S.st, ci);
    logChange(slot, S, out, out.changed || out.why == kja_compidle::WHY_NO_SPOT);

    switch (out.act) {
    case kja_compidle::ACT_HOLD:
        o.moving = false; o.run = false; o.speed_mps = 0.f; o.branch = kja_follow::BRANCH_STOP;
        o.desired_yaw = out.desired_yaw; o.look_at_leader = true;
        for (int k = 0; k < 3; ++k) o.target[k] = fin.ally_pos[k];
        return true;
    case kja_compidle::ACT_SHIFT:
        o.moving = true; o.run = false; o.speed_mps = out.speed_mps; o.branch = kja_follow::BRANCH_IDLE;
        o.desired_yaw = out.desired_yaw; o.look_at_leader = false;
        for (int k = 0; k < 3; ++k) o.target[k] = out.target[k];
        return true;
    case kja_compidle::ACT_FOLLOW_WALK:
        if (o.moving && (o.run || o.speed_mps > out.speed_mps)) {
            o.run = false; if (o.speed_mps > out.speed_mps) o.speed_mps = out.speed_mps;
            return true;
        }
        return false;
    default: return false;
    }
}
}  // namespace kja_compidle_game

bool KJA_CompIdle13oApply(gentity_t* e, gentity_t* L, int slot, uint32_t id, uint32_t epoch, float metres,
    const kja_follow::In& fin, kja_follow::Out& o, bool aiming) {
    return kja_compidle_game::apply(e, L, slot, id, epoch, metres, fin, o, aiming);
}
