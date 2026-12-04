// Included once after the SP tactical trace, path and heat adapters.
#include "kja_ranged_policy_RANGEDAI01_v001.h"
#include "kja_ranged_policy_RANGEDAI02_v001.h"
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
#include "enemy_ai_fix_policy_v001.h"
#endif

namespace kja_ranged01_ja {
using namespace kja_ranged01;

cvar_t* enabled = nullptr;
struct Actor {
    State state;
    Tuning tune;
    uint32_t id = 0, gen = 0, epoch = 0, targetId = 0, targetGen = 0;
    int targetNum = ENTITYNUM_NONE;
    int lastThink = 0, readyAt = 0, hurtAt = -1, pinAt = -1;
    int hp = 0, healRetryAt = 0;
    float anchorYaw = 0.f;
    vec3_t goal{};
    kja_ranged02::Close close;
    int admittedAt = 0, movingNow = -1, nativeSeenAt = 0;
    unsigned tellSerial = 0;
    bool burstGlint = false;
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
    kja_enemy_ai_fix01::Tactic tactic = kja_enemy_ai_fix01::Tactic::None;
    int nextTactic = 0, nextCover = 0, legWindow = 0, lastPhysicalShot = -1;
    unsigned shotsSinceLeg = 0;
    int tacticSide = 1;
    bool hasCoverExit = false;
    vec3_t coverExit{};
#endif
};
Actor actors[KJA_NPC_SLOTS];
struct HealUse { uint32_t id = 0, generation = 0; int requests = 0; };
HealUse healUses[64];
uint32_t healHost = 0, healArea = 0;

HealUse* healUse(const Slot& s) {
    if (healHost != k2.host_epoch || healArea != k2.area_id) {
        healHost = k2.host_epoch;
        healArea = k2.area_id;
        for (auto& entry : healUses) entry = HealUse{};
    }
    HealUse* free = nullptr;
    for (auto& entry : healUses) {
        if (entry.id == s.id && entry.generation == s.generation) return &entry;
        if (!entry.id && !free) free = &entry;
    }
    return free;
}

int value(const char* name, const char* fallback, int low, int high) {
    return clampi(gi.cvar(name, fallback, 0)->integer, low, high);
}
int difficulty() { return g_spskill ? g_spskill->integer : 1; }

Tuning settings() {
    Tuning t;
    t.aim = value("kja_rangedai01_aim_ms", "450", 350, 1200);
    t.burst = value("kja_rangedai01_burst_ms", "2400", 800, 3500);
    t.pause = value("kja_rangedai01_pause_ms", "1100", 750, 3000);
    t.pause += difficulty() <= 0 ? 350 : difficulty() >= 2 ? -200 : 0;
    t.blocked = value("kja_rangedai01_blocked_ms", "850", 500, 1800);
    t.leg = value("kja_rangedai01_leg_ms", "1300", 700, 2000);
    t.dwell = value("kja_rangedai01_dwell_ms", "1000", 750, 2000);
    t.relocations = value("kja_rangedai01_relocations", "2", 0, 3);
    t.shots = value("kja_rangedai01_shots", "2", 1, 3);
    t.gap = value("kja_rangedai01_gap_ms", "150", 100, 500);
    t.pin = value("kja_rangedai01_pin_ms", "2700", 1500, 4500);
    t.spacing = value("kja_rangedai01_spacing_m", "2", 1, 4);
    t.move = value("kja_rangedai01_move_m", "3", 2, 5);
    t.heal = value("kja_rangedai01_heal_pct", "30", 0, 45);
    t.tell = value("kja_rangedai01_tell_ms", "850", 700, 1800);
    return t;
}

bool eligible(const kja_npc_grant& g) {
    if (kja_companion::ally(g) || !kja_enemy02::valid(g) || !kja_blaster::ranged(g.right.weapon_class)
        || (g.flags & (KJA_NPC_G_BOSS | KJA_NPC_G_TRANSFORM_ONLY)) || kja_eai05::stationary(g)
        || kja_eai05::tagged(g) || kja_d13::tagged(g.reserved[2]) || kja_e07::machine(g)) return false;
    const char* type = g.npc_type;
    return Q_stricmp(type, "desann_malak01") && Q_stricmp(type, "bandon_tact01")
        && (Q_stricmp(type, "calo_hunter01") && Q_stricmp(type, "br02_bendak")) && Q_stricmp(type, "huyang");
}

void stop(gentity_t* e, usercmd_t* cmd) {
    cmd->buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_USE_FORCE | BUTTON_FORCEGRIP
        | BUTTON_FORCE_LIGHTNING | BUTTON_FORCE_DRAIN);
    cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
    e->client->ps.speed = 0;
    VectorClear(e->client->ps.moveDir);
    e->NPC->scriptFlags &= ~SCF_NAV_CAN_JUMP;
}

bool targetable(gentity_t* e, gentity_t* t) {
    return t && t != e && t->inuse && t->client && t->health > 0 &&
        KJA_CompOpponents(e, t) && KJA_StealthAllows(e, t);
}

float spacing(gentity_t* e, const vec3_t at) {
    float closest = 100.f;
    for (const auto& other : slots) {
        if (other.ent == e || other.state != KJA_NPC_JA_ACTIVE || !live(other)
            || other.grant.hp <= 0 || KJA_CompOpponents(e, other.ent)) continue;
        const float d = Distance(at, other.ent->currentOrigin) / kja_eai04_game::unitsPerMetre();
        if (d < closest) closest = d;
    }
    return closest;
}

int holders(int i, const Actor& actor, bool moves) {
    int count = 0;
    for (int j = 0; j < int(KJA_NPC_SLOTS); ++j) {
        const auto& a = actors[j];
        const auto& s = slots[j];
        if (i == j || !live(s) || s.state != KJA_NPC_JA_ACTIVE || s.held || s.frozen
            || s.id != a.id || s.epoch != a.epoch || s.generation != a.gen || s.grant.hp <= 0
            || a.targetId != actor.targetId || a.targetGen != actor.targetGen || a.targetNum != actor.targetNum
            || level.time < a.lastThink || level.time - a.lastThink > 250) continue;
        if (moves ? a.state.moving() : a.state.ownsFire()) ++count;
    }
    return count;
}

bool findGoal(gentity_t* e, Actor& actor, Reason reason, float startGap) {
    const float m = kja_eai04_game::unitsPerMetre();
    vec3_t radial;
    VectorSubtract(e->enemy->currentOrigin, e->currentOrigin, radial);
    radial[2] = 0.f;
    if (VectorNormalize(radial) < 1.5f * m) return false;
    const float fromRange = Distance(e->currentOrigin, e->enemy->currentOrigin) / m;
    const float offsets[] = {0.55f, -0.55f, 1.05f, -1.05f, 1.51f, -1.51f, 0.f};
    bool found = false;
    float best = -1000.f;
    for (float off : offsets) {
        if (reason != Reason::NoLane && (off > -1.f && off < 1.f)) continue;
        const float c = cosf(off), s = sinf(off);
        const vec3_t dir = {radial[0] * c - radial[1] * s, radial[0] * s + radial[1] * c, 0.f};
        vec3_t want, landed;
        VectorMA(e->currentOrigin, float(actor.tune.move) * m, dir, want);
        if (!kja_fai01_game::path(e, want, landed)) continue;
        const float toRange = Distance(e->enemy->currentOrigin, landed) / m;
        const float gap = spacing(e, landed);
        if (toRange < 1.4f || !candidate(fromRange, toRange, startGap, gap, reason)) continue;
        int traces = 0;
        if (!kja_blos_game::check(e, e->enemy, landed, traces).visible) continue;
        const float score = (gap < 4.f ? gap : 4.f) + .25f * (fromRange - toRange);
        if (score > best) {
            best = score;
            found = true;
            VectorCopy(landed, actor.goal);
        }
    }
    return found;
}

bool move(gentity_t* e, usercmd_t* cmd, const vec3_t goal, float yaw) {
    vec3_t dir, ahead, landed, forward, right, ang = {0.f, yaw, 0.f};
    VectorSubtract(goal, e->currentOrigin, dir);
    dir[2] = 0.f;
    const float distance = VectorNormalize(dir);
    if (distance < 18.f || e->client->ps.groundEntityNum == ENTITYNUM_NONE) return false;
    VectorMA(e->currentOrigin, distance < 32.f ? distance : 32.f, dir, ahead);
    if (!kja_eai04_game::walkable(e, ahead, landed)) return false;
    AngleVectors(ang, forward, right, nullptr);
    const float run = e->NPC->stats.runSpeed > 0 ? e->NPC->stats.runSpeed : 150.f;
    e->client->ps.speed = int(KJA_StealthSpeed(e, run * KJA_NpcSpeedScale(e)));
    cmd->forwardmove = static_cast<signed char>(DotProduct(dir, forward) * 126.f);
    cmd->rightmove = static_cast<signed char>(DotProduct(dir, right) * 126.f);
    return true;
}

bool healAvailable(const Slot& s, const Actor& a) {
    const auto* use = healUse(s);
    return use && a.tune.heal && level.time >= a.healRetryAt && s.grant.max_hp > 0 && s.grant.hp * 100 <= s.grant.max_hp * a.tune.heal
        && use->requests < healLimit(difficulty()) && (k2.flags & KJA_NPC_K_FORCE)
        && (s.grant.flags & KJA_NPC_G_FORCE) && (s.grant.force_mask & (1u << FP_HEAL))
        && s.force.may_request(FP_HEAL, level.time) && !s.force.leased(FP_HEAL, level.time);
}

void logPhase(const Slot& s, const Actor& a, kja_ranged01::Phase before) {
    if (before != a.state.phase)
        gi.Printf("RANGEDAI01 id=%08x epoch=%u target=%08x intent=%s legs=%d shots=%d\n",
            s.id, s.epoch, a.targetId, name(a.state.phase), a.state.legs, a.state.shotCount);
}

} // namespace kja_ranged01_ja
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
#include "enemy_ai_fix_peer_v001.inl"
#endif
#include "kja_ranged_RANGEDAI02_v001.inl"
namespace kja_ranged01_ja {
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
using kja_enemy_ai_fix01::Tactic;

bool supportingFire(int self, const Actor& a, int now) {
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
        if (i == self || !recentSeat(i)) continue;
        const auto& ally = actors[i];
        if (ally.targetNum == a.targetNum && ally.targetId == a.targetId && ally.targetGen == a.targetGen &&
            ally.lastPhysicalShot >= 0 && now >= ally.lastPhysicalShot &&
            now - ally.lastPhysicalShot <= kja_enemy_ai_fix01::ally_fire_ms) return true;
    }
    return false;
}

// NPC thinks run serially on the SP game thread. One extra search per game frame.
bool takeSearch(int now) {
    static int frameTime = -1;
    if (frameTime == now) return false;
    frameTime = now;
    return true;
}

void cancelTactic(Actor& a) {
    a.tactic = Tactic::None;
    a.hasCoverExit = false;
}

#endif
bool command(gentity_t* e, usercmd_t* cmd) {
    if (!enabled) enabled = gi.cvar("kja_rangedai01", "1", CVAR_ARCHIVE);
    const int i = slotIndex(e);
    if (!enabled->integer || !usable || i < 0 || !e->client || !e->NPC || !cmd || !eligible(slots[i].grant))
        return false;
    Slot& s = slots[i];
    Actor& a = actors[i];
    const int now = level.time;
    if (a.id != s.id || a.gen != s.generation || a.epoch != s.epoch || now < a.lastThink) {
        a = Actor{};
        a.id = s.id;
        a.gen = s.generation;
        a.epoch = s.epoch;
        a.hp = s.grant.hp;
        a.admittedAt = now;
        a.anchorYaw = e->client->ps.viewangles[YAW];
        a.tune = settings();
        if (s.grant.max_hp >= 250) { // K1TACTICS355: named fighters move and fire more
            a.tune.shots = 3;
            a.tune.pause = a.tune.pause * 6 / 10;
            a.tune.relocations = 3;
        }
        a.state.nextPlan = now + a.tune.dwell;
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
        a.legWindow = now + kja_enemy_ai_fix01::leg_window_ms;
        a.nextTactic = now + a.tune.dwell + int(s.id % 5u) * 130;
        a.tacticSide = (s.id & 1u) ? -1 : 1;
#endif
        gi.Printf("RANGEDAI01 active id=%08x epoch=%u stage=trial close=point_blank\n", s.id, s.epoch);
    }
    a.lastThink = now;
    a.movingNow = -1;
    stop(e, cmd);
    auto& st = a.state;
    const kja_ranged01::Phase prior = st.phase;
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
    const bool newTactics = enemy_ai_fix01::tacticsOn();
    if (!newTactics && a.tactic != Tactic::None) {
        cancelTactic(a);
        st.stopMoving(now, a.tune);
    }
#endif
    if (s.frozen || s.held || KJA_NpcFrozen(e) || KJA_NpcHeld(e) || PM_InKnockDown(&e->client->ps)) {
        if (a.close.strikeEnds) dropTell(e, BOTH_MELEE1);
        a.close = {};
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
        cancelTactic(a);
#endif
        if (st.phase == kja_ranged01::Phase::UseItem && closeOn()) dropTell(e, BOTH_FORCEHEAL_QUICK);
        st.interrupt(now, a.tune);
        logPhase(s, a, prior);
        return true;
    }

    // Keep a live opponent instead of retargeting every frame. No blind push onto a stealth veto.
    if (!targetable(e, e->enemy)) {
        if (e->enemy) G_ClearEnemy(e);
        if (auto* enemy = KJA_CompEnemyFor(e); targetable(e, enemy)) G_SetEnemy(e, enemy);
    }
    gentity_t* t = e->enemy;
    uint32_t targetId = 0, targetGen = 0;
    if (!targetable(e, t) || !KJA_CompIdentity(t, targetId, targetGen)) {
        st.enter(kja_ranged01::Phase::Hold, now);
        st.blockedAt = -1;
        a.targetNum = ENTITYNUM_NONE;
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
        cancelTactic(a);
#endif
        if (a.close.strikeEnds) dropTell(e, BOTH_MELEE1);
        a.close = {};
        logPhase(s, a, prior);
        return true;
    }
    if (a.targetId != targetId || a.targetGen != targetGen || a.targetNum != t->s.number) {
        a.targetId = targetId;
        a.targetGen = targetGen;
        a.targetNum = t->s.number;
        a.pinAt = -1;
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
        a.shotsSinceLeg = 0;
        a.lastPhysicalShot = -1;
        cancelTactic(a);
#endif
        if (a.close.strikeEnds) dropTell(e, BOTH_MELEE1);
        a.close = {};
        st.interrupt(now, a.tune);
    }

    const bool damaged = s.grant.hp < a.hp;
    if (damaged) {
        if (a.hurtAt < 0 || now - a.hurtAt > a.tune.pin) a.pinAt = now;
        a.hurtAt = now;
    }
    a.hp = s.grant.hp;
    int traces = 0;
    const auto lane = kja_blos_game::check(e, t, e->currentOrigin, traces);
    st.sight(lane.visible, now);
    vec3_t aim, angles;
    VectorSubtract(t->currentOrigin, e->currentOrigin, aim);
    vectoangles(aim, angles);
    const float yaw = angles[YAW];
    const float current = e->client->ps.viewangles[YAW];
    const float steered = kja_aid02::turn_step(current, yaw, 180.f, FRAMETIME);
    cmd->angles[YAW] = ANGLE2SHORT(steered) - e->client->ps.delta_angles[YAW];
    const bool facing = fabsf(kja_aid02::wrap180(yaw - current)) <= 12.f;
    const float dist = Distance(e->currentOrigin, t->currentOrigin) / kja_eai04_game::unitsPerMetre();
    const float close = s.grant.right.weapon_class == KJA_W_PISTOL ?
        .01f * value("kja_rangedai01_pistol_close_cm", "320", 200, 500) :
        .01f * value("kja_rangedai01_long_close_cm", "420", 250, 550);

    if (KJA_RangedAI01GrenadePreparing(e)) {
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
        cancelTactic(a);
#endif
        if (st.phase != kja_ranged01::Phase::Recover) st.interrupt(now, a.tune);
        logPhase(s, a, prior);
        return true;
    }

#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
    if (KJA_RangedAI02KitBusy(e)) {
        if (a.tactic != Tactic::None) st.stopMoving(now, a.tune);
        cancelTactic(a);
        return true;
    }
    if (closeCommand(e, cmd, s, a, i, dist, close, lane.visible, steered, facing, damaged)) {
        cancelTactic(a);
        return true;
    }
#else
    if (KJA_RangedAI02KitBusy(e)) return true;
    if (closeCommand(e, cmd, s, a, i, dist, close, lane.visible, steered, facing, damaged)) return true;
#endif

    if (st.phase == kja_ranged01::Phase::UseItem) {
        if (closeOn() && !a.nativeSeenAt &&
            KJA_RangedAI02NativeReady(e, kja_ranged02::ForceTell, a.tellSerial)) a.nativeSeenAt = now;
        const bool timedOut = closeOn() && !a.nativeSeenAt && now >= st.until + 600;
        const bool lostPose = closeOn() && (PM_PainAnim(e->client->ps.torsoAnim) ||
            e->client->ps.torsoAnim != BOTH_FORCEHEAL_QUICK);
        if (timedOut || lostPose || damaged || !healAvailable(s, a) || e->client->ps.groundEntityNum == ENTITYNUM_NONE) {
            if (closeOn()) dropTell(e, BOTH_FORCEHEAL_QUICK);
            a.healRetryAt = now + a.tune.pin;
            gi.Printf("RANGEDAI01 heal_cancel id=%08x reason=interrupted_or_invalid\n", s.id);
            st.interrupt(now, a.tune);
        } else if (now >= st.until && (!closeOn() ||
            (a.nativeSeenAt && now - a.nativeSeenAt >= a.tune.tell))) {
            if (request(s, i, FP_HEAL)) {
                auto* use = healUse(s);
                use->id = s.id;
                use->generation = s.generation;
                ++use->requests;
                gi.Printf("RANGEDAI01 heal_request id=%08x count=%d authority=KOTOR\n", s.id, use->requests);
            }
            st.interrupt(now, a.tune);
        }
    } else if (st.moving()) {
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
        const float scale = kja_eai04_game::unitsPerMetre();
        const float planned = Distance(a.goal, t->currentOrigin) / scale;
        const float remaining = Distance(a.goal, e->currentOrigin) / scale;
        const bool tacticMove = a.tactic != Tactic::None;
        const bool atGoal = tacticMove && now < st.until && dist > close &&
            e->client->ps.groundEntityNum != ENTITYNUM_NONE &&
            kja_enemy_ai_fix01::arrived(remaining, !lane.visible, a.tactic) &&
            (a.tactic != Tactic::Cover || enemy_ai_fix01::sheltered(e, t, e->currentOrigin));
        if (atGoal) {
            enemy_ai_fix01::countArrival(s, i, a.tactic);
#else
        const float planned = Distance(a.goal, t->currentOrigin) / kja_eai04_game::unitsPerMetre();
        if (now >= st.until || dist <= close || planned > dist + .35f || !move(e, cmd, a.goal, steered))
#endif
            st.stopMoving(now, a.tune);
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
            if (a.tactic == Tactic::Cover) st.until = now + kja_enemy_ai_fix01::cover_hold_ms;
            a.tactic = Tactic::None;
        } else if (now >= st.until || dist <= close || (!tacticMove && planned > dist + .35f) ||
                   !move(e, cmd, a.goal, steered)) {
            if (tacticMove) cancelTactic(a);
            st.stopMoving(now, a.tune);
        }
#endif
    } else if (st.ownsFire()) {
        if(st.phase==kja_ranged01::Phase::Aim && !a.burstGlint && facing && lane.visible &&
           e->client->ps.groundEntityNum!=ENTITYNUM_NONE && st.until>now && st.until-now<=92) {
            vec3_t muzzle;
            CalcEntitySpot(e,SPOT_WEAPON,muzzle);
            a.burstGlint=KJA_VfxPrefire(e,muzzle);
        }
        if (!lane.visible || e->client->ps.groundEntityNum == ENTITYNUM_NONE) st.interrupt(now, a.tune);
        else if (st.phase == kja_ranged01::Phase::Aim && now >= st.until) {
            if (facing) st.enter(kja_ranged01::Phase::Burst, now, a.tune.burst);
            else if (now - st.until >= 500) st.interrupt(now, a.tune);
        } else if (st.phase == kja_ranged01::Phase::Burst && now >= st.until) st.interrupt(now, a.tune);
    } else if (st.phase != kja_ranged01::Phase::Recover || now >= st.until) {
        st.enter(kja_ranged01::Phase::Hold, now);
        if (!damaged && healAvailable(s, a) && e->client->ps.groundEntityNum != ENTITYNUM_NONE) {
            NPC_SetAnim(e, SETANIM_TORSO, BOTH_FORCEHEAL_QUICK, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
            if (!++a.tellSerial) ++a.tellSerial;
            a.nativeSeenAt = 0;
            st.enter(kja_ranged01::Phase::UseItem, now, a.tune.tell);
        } else {
            const float gap = spacing(e, e->currentOrigin);
            const bool flanked = st.shotCount > 0 && fabsf(kja_aid02::wrap180(yaw - a.anchorYaw)) >= 105.f;
            const bool pinned = a.pinAt >= 0 && now - a.pinAt >= a.tune.pin && now - a.hurtAt < 550;
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
            if (newTactics && now >= a.legWindow) {
                st.legs = 0;
                a.legWindow = now + kja_enemy_ai_fix01::leg_window_ms;
            }
            const bool moverRoom = closeOn() ?
                KJA_RangedAI02MoveSeats(a.targetNum, i, false) == 0 : holders(i, a, true) == 0;
            const Tactic tactic = newTactics && moverRoom && dist > close + .5f &&
                now >= st.nextPlan && st.legs < a.tune.relocations &&
                e->client->ps.groundEntityNum != ENTITYNUM_NONE ?
                kja_enemy_ai_fix01::choose(lane.visible, a.hurtAt >= 0 && now - a.hurtAt < 1000,
                    a.shotsSinceLeg, supportingFire(i, a, now), now, a.nextTactic,
                    st.legs + 1 < a.tune.relocations ? a.nextCover : now + 1) :
                Tactic::None;
            if (tactic != Tactic::None && takeSearch(now)) {
                a.nextTactic = now + (s.grant.max_hp >= 250 ? 2200 : kja_enemy_ai_fix01::tactic_interval_ms);
                if (tactic == Tactic::Cover) a.nextCover = now + kja_enemy_ai_fix01::cover_interval_ms;
                if (enemy_ai_fix01::plan(e, t, a, tactic, dist, close, kja_eai04_game::unitsPerMetre())) {
                    a.tactic = tactic;
                    a.shotsSinceLeg = 0;
                    a.hasCoverExit = tactic == Tactic::Cover;
                    if (a.hasCoverExit) VectorCopy(e->currentOrigin, a.coverExit);
                    st.plan(Reason::Crowded, true, now, a.tune);
                }
            }
#endif
            const Reason reason = dist <= close ? Reason::Hold :
                st.moveReason(lane.visible, gap < float(a.tune.spacing), flanked, pinned, now, a.tune);
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
            if (!st.moving() && newTactics && moverRoom && a.hasCoverExit && lane.visible)
                a.hasCoverExit = false;
            if (!st.moving() && reason != Reason::Hold && moverRoom) {
                bool found = false;
                if (newTactics && reason == Reason::NoLane && a.hasCoverExit) {
                    int exitTraces = 0;
                    const float scale = kja_eai04_game::unitsPerMetre();
                    vec3_t exit;
                    if (kja_fai01_game::path(e, a.coverExit, exit) &&
                        Distance(exit, t->currentOrigin) / scale > close + .35f &&
                        kja_ranged01_ja::spacing(e, exit) >= 1.15f &&
                        kja_blos_game::check(e, t, exit, exitTraces).visible) {
                        VectorCopy(exit, a.goal);
                        found = true;
                    }
                    a.hasCoverExit = false;
                }
                if (!found) found = findGoal(e, a, reason, gap);
#else
            if (reason != Reason::Hold && (closeOn() ?
                KJA_RangedAI02MoveSeats(a.targetNum, i, false) == 0 : holders(i, a, true) == 0)) {
                const bool found = findGoal(e, a, reason, gap);
#endif
                st.plan(reason, found, now, a.tune);
                if (found) {
                    a.pinAt = -1;
                    a.anchorYaw = yaw;
                    if (KJA_EnemyKitEnabled()) gi.Printf("ENEMYKIT01 decision=reposition id=%08x target=%08x item=%08x reason=%u\n",
                        s.id,a.targetId,s.grant.right.object_id,unsigned(reason));
                }
            }
            const int ranged = (closeOn() ? 0 : holders(i, a, false)) +
                kja_aid02_game::fireHolders(t->s.number, i);
            const bool globalRoom = !closeOn() ||
                KJA_RangedAI02GlobalUsed(i) < KJA_RangedAI02GlobalLimit();
            if (globalRoom && !st.moving() && lane.visible && facing && e->client->ps.groundEntityNum != ENTITYNUM_NONE
                && ranged < fireLimit(difficulty()) && ranged + KJA_BrainCommittedOn(t->s.number) <
                    (KJA_EnemyKitEnabled() ? kja_enemykit01::target_limit(difficulty()) : 4)) {
                st.aim(now, a.tune);
                a.burstGlint = false;
                if (KJA_EnemyKitEnabled()) {
                    if (!++a.tellSerial) ++a.tellSerial;
                    gi.Printf("ENEMYKIT01 decision=aim id=%08x target=%08x item=%08x token=%u reason=%s\n",
                        s.id,a.targetId,s.grant.right.object_id,a.tellSerial,
                        KJA_RangedAI02MoveSeats(a.targetNum,i,false)>0?"ally_advancing":"clear_lane");
                }
                a.anchorYaw = yaw;
            }
        }
    }

    if (st.phase == kja_ranged01::Phase::Burst && facing && lane.visible && now >= a.readyAt && kja_aid02_game::weaponReady(e)
        && KJA_HeatNpcGate(e, false, nullptr)) {
        vec3_t muzzle, dir;
        CalcEntitySpot(e, SPOT_WEAPON, muzzle);
        const vec3_t pt = {lane.aim[0], lane.aim[1], lane.aim[2]};
        trace_t shotTrace;
        gi.trace(&shotTrace, muzzle, vec3_origin, vec3_origin, pt, e->s.number,
            MASK_SOLID | CONTENTS_BODY | CONTENTS_SHOTCLIP, G2_NOCOLLIDE, 0);
        if (!shotTrace.startsolid && !shotTrace.allsolid
            && (shotTrace.fraction >= 1.f || shotTrace.entityNum == t->s.number)) {
            VectorSubtract(pt, muzzle, dir);
            vectoangles(dir, angles);
            cmd->angles[YAW] = ANGLE2SHORT(angles[YAW]) - e->client->ps.delta_angles[YAW];
            cmd->angles[PITCH] = ANGLE2SHORT(angles[PITCH]) - e->client->ps.delta_angles[PITCH];
            cmd->buttons |= BUTTON_ATTACK;
        }
    }
    logPhase(s, a, prior);
    return true;
}
}

bool KJA_RangedAI01Cmd(gentity_t* e, usercmd_t* cmd) { return kja_ranged01_ja::command(e, cmd); }

void KJA_RangedAI01Shot(gentity_t* e) {
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
    enemy_ai_fix01::countShot(e);
#endif
    using namespace kja_ranged01_ja;
    if (!enabled || !enabled->integer) return;
    const int i = slotIndex(e);
    if (i < 0) return;
    const auto& s = slots[i];
    auto& a = actors[i];
    if (a.id != s.id || a.gen != s.generation || a.epoch != s.epoch ||
        level.time - a.lastThink > 250 || level.time < a.readyAt) return;
    const auto before = a.state.phase;
    if (!a.state.shot(level.time, a.tune)) return;
#if 1 // K1TACTICS355: KOTOR I shooters move like KOTOR II's
    a.lastPhysicalShot = level.time;
    ++a.shotsSinceLeg;
#endif
    a.readyAt = level.time + a.tune.gap; // at most one counted shot per physical fire context
    KJA_HeatNpcShot(e);
    logPhase(s, a, before);
}
