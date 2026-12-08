// Included after NPCMODES01's private types. One tell per owned actor.
unsigned KJA_RangedAI02Presentation(gentity_t*, unsigned&, unsigned&, unsigned&);
void KJA_RangedAI02RecoveryKitSpent(gentity_t*);
int KJA_Ranged53ModePress(gentity_t*); // Unit 185
bool KJA_Ranged53GrenadeIntent(gentity_t*);
extern qboolean PM_HasAnimation(gentity_t*, int);
extern qboolean PM_PainAnim(int);

namespace kja_nmja {
struct KitTell {
    unsigned id = 0, epoch = 0, token = 0, seenSpent = 0;
    int hp = 0, started = 0, heardAt = 0;
    bool playing = false;
};
KitTell kitTells[KJA_NPC_SLOTS];
int modeDropAt53[KJA_NPC_SLOTS]{};

void stopKit(gentity_t* e, KitTell& tell) {
    if (tell.playing && e->client->ps.torsoAnim == BOTH_FORCEHEAL_QUICK)
        e->client->ps.torsoAnimTimer = 0;
    tell.playing = false;
    tell.heardAt = 0;
}

bool kitCmd(gentity_t* e, usercmd_t* cmd, int i, bool mayAct) {
    using namespace kja_ranged02;
    auto& r = output.actors[i];
    const auto& h = input.actors[i];
    auto& tell = kitTells[i];
    if (tell.id != h.id || tell.epoch != h.epoch) {
        modeDropAt53[i]=0;
        tell = {};
        tell.id = h.id;
        tell.epoch = h.epoch;
    }
    r.aim_kit = r.kit_ms = r.kit_serial = r.kit_stage = r.pose = 0;
    if (h.kit_spent && tell.seenSpent != h.kit_spent) {
        tell.seenSpent = h.kit_spent;
        if (h.kit_kind == Heal || h.kit_kind == Repair) KJA_RangedAI02RecoveryKitSpent(e);
    }
    if (!mayAct || (h.token && (slots[i].token != h.token ||
        slots[i].phase == G_TELL || slots[i].phase == G_READY ||
        slots[i].phase == G_THROWN))) {
        stopKit(e, tell);
        return false;
    }
    r.pose = KJA_RangedAI02Presentation(e, r.kit_serial, r.aim_kit, r.kit_ms);
    if (r.pose || !h.kit_offer || !(r.aim_kit & h.kit_kind) || h.kit_spent ||
        e->client->ps.groundEntityNum == ENTITYNUM_NONE || PM_PainAnim(e->client->ps.torsoAnim)) {
        stopKit(e, tell);
        return false;
    }
    if (enemyKitEnabled() && !takeEnemyKitSeat(e, i, h.kit_offer, kja_enemykit01::menu_item, enemyKitDifficulty())) {
        stopKit(e, tell);
        return false;
    }
    if (tell.token != h.kit_offer) {
        stopKit(e, tell);
        tell.token = h.kit_offer;
        if (!PM_HasAnimation(e, BOTH_FORCEHEAL_QUICK)) return false;
        NPC_SetAnim(e, SETANIM_TORSO, BOTH_FORCEHEAL_QUICK,
            SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD | SETANIM_FLAG_RESTART);
        tell.playing = e->client->ps.torsoAnim == BOTH_FORCEHEAL_QUICK;
        tell.started = level.time;
        tell.hp = e->health;
    }
    if (!tell.playing || tell.hp > e->health ||
        e->client->ps.torsoAnim != BOTH_FORCEHEAL_QUICK || level.time - tell.started > 3500) {
        stopKit(e, tell);
        return false;
    }
    r.pose = h.kit_kind;
    r.kit_serial = tell.token;
    if (!tell.heardAt && h.pose_ack == tell.token && h.pose_kind == r.pose)
        tell.heardAt = level.time > 0 ? level.time : 1;
    r.kit_stage = tell.heardAt && level.time - tell.heardAt >= int(r.kit_ms) ? kja_ranged02::KitReady : kja_ranged02::KitTell;
    cmd->buttons &= ~(BUTTON_ATTACK | BUTTON_ALT_ATTACK | BUTTON_USE_FORCE | BUTTON_FORCEGRIP |
        BUTTON_FORCE_LIGHTNING | BUTTON_FORCE_DRAIN);
    cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
    e->client->ps.speed = 0;
    VectorClear(e->client->ps.moveDir);
    return true;
}
}

void KJA_RangedAI02ModesCmd(gentity_t* e, usercmd_t* cmd) {
    using namespace kja_nmja;
    const int i = index(e);
    if (!cmd || i < 0) return;
    auto& r = output.actors[i];
    const bool mayAct = !input.frozen && !KJA_NpcHeld(e) && !KJA_NpcFrozen(e) &&
        !PM_InKnockDown(&e->client->ps) && e->enemy && r.target != KJA_ITEM_NONE &&
        KJA_CompOpponents(e, e->enemy);
    const bool kitActive=kitCmd(e, cmd, i, mayAct);
    if (!kitActive && kitTells[i].token) dropEnemyKitSeat(i,kitTells[i].token,kja_enemykit01::menu_item);
    if (mayAct && !kitActive && (enemyKitEnabled() || KJA_Ranged53GrenadeIntent(e)) && !KJA_CaloOwned(e))
        r.aim_kit |= enemyKitGrenadeIntent(e); // Existing clear-arc and native inventory gates still decide
    if (KJA_Ranged53ModePress(e)==0) {
        auto& mode=slots[i].mode;
        auto& at=modeDropAt53[i];
        if ((mode.armed || mode.pending || (cmd->buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK))) && level.time>=at) {
            at=level.time+1000;
            gi.Printf("RANGED53 action=mode_held id=%08x epoch=%u target=%08x\n",r.id,r.epoch,r.target);
        }
        mode.pending=mode.armed=false;
        mode.ack_at=0;
        cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        if(r.cue==C_SNIPER || r.cue==C_POWER)r.cue=C_NONE;
    }
    if (kitActive) {
        auto& mode = slots[i].mode;
        mode.pending = mode.armed = false;
        r.cue = C_NONE;
    }
    publish_modes();
}

bool KJA_RangedAI02NativeReady(gentity_t* e, unsigned kind, unsigned serial) {
    using namespace kja_nmja;
    const int i = index(e);
    return i >= 0 && serial && input.actors[i].pose_kind == kind &&
        input.actors[i].pose_ack == serial;
}

bool KJA_RangedAI02KitBusy(gentity_t* e) {
    using namespace kja_nmja;
    const int i = index(e);
    return i >= 0 && kitTells[i].id == input.actors[i].id &&
        kitTells[i].epoch == input.actors[i].epoch &&
        kitTells[i].playing && input.actors[i].kit_offer == kitTells[i].token &&
        !input.actors[i].kit_spent;
}
