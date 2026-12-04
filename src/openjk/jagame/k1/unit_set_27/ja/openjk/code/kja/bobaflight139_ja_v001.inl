#include "boba_flight_v001.inl"

void bobaStopMotor(Slot& s) {
    auto& b=s.calo;
    if (!b.bobaMotor) return;
    b.bobaMotor=false;
    b.avFlight.cancel();
    gi.Printf("JETSTATE241 exhaust host=%u actor=%08x gen=%u epoch=%u cue=%u serial=%u state=unlinked\n",
              k2.host_epoch,s.id,s.generation,s.epoch,b.cue,b.avFlight.serial);
    if (!begun(s)) return;
    auto* e=s.ent;
    Boba_FlyStop(e,true);
    e->client->ps.gravity=b.bobaGravity;
    e->client->moveType=b.bobaMoveType;
    if (b.bobaCustomGravity) e->svFlags|=SVF_CUSTOM_GRAVITY;
    if (!(e->client->ps.pm_flags&PMF_TIME_KNOCKBACK) && e->forcePushTime<=level.time)
        VectorClear(e->client->ps.velocity);
    VectorClear(e->client->ps.moveDir);
}

bool bobaFlightCommand(Slot& s,gentity_t* e,usercmd_t* cmd,const kja_calo::Host& host) {
    using namespace bobaflight139;
    auto& b=s.calo;
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    b.fireArmed=false;
    if (!b.started) {
        const int elapsed=level.time-b.tellAt;
        const bool planted=jetFloor(e->client->ps.groundEntityNum) &&
            DistanceSquared(e->currentOrigin,b.start)<(b.compbh50Flight?.0625f:.0225f)*metres*metres;
        if (elapsed>tellMaxMs || !bobaFightTarget(s,e) || !planted) caloFinish(s,620);
        else if (ignition(elapsed,b.cue,host.cueAck,planted)) { b.started=true;b.moveAt=level.time; }
    }
    return true;
}

void bobaArm(Slot& s,gentity_t* e,usercmd_t* cmd) {
    auto& b=s.calo;
    if (KJA_JetstateAttackLocked(e) || b.combat162.disengage || !bobaWantsFire(s,e) || !b.bobaMotor || b.bobaDescending || level.time-b.moveAt<225 || !bobaFightTarget(s,e) ||
        b.pull.stamp || b.pulseLeft || b.kitAttack!=kja_calo::None || level.time<b.fireAt ||
        e->s.weapon==WP_NONE || e->s.weapon==WP_SABER || e->s.weapon==WP_MELEE) return;
    const int index=slotIndex(e);
    if (s.grant.right.weapon_class==KJA_W_PISTOL) {
        hunterArm(unsigned(index),s,e,cmd);
        return;
    }
    if (s.grant.right.weapon_class==KJA_W_RIFLE) {
        hunterSample(unsigned(index),s,kja::now());
        vec3_t muzzle,aim,bore;
        if (hunterRifleRay(unsigned(index),s,e,muzzle,aim,bore) &&
            hunterFace(e,cmd,muzzle) && hunterRifleClear(e,muzzle,aim,bore)) {
            b.fireArmed=true;
            cmd->buttons|=BUTTON_ATTACK;
        }
        return;
    }
    vec3_t direction;
    AngleVectors(e->client->ps.viewangles,direction,nullptr,nullptr);
    if (caloAim(e,direction)) {
        b.fireArmed=true;
        cmd->buttons|=BUTTON_ATTACK;
    }
}
