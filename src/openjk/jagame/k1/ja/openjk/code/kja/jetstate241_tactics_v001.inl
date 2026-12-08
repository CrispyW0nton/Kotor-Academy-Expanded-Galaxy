//  SPDX-License-Identifier: GPL-2.0-only
//  Included once outside the Calo anonymous namespace, after the Boba controller.
namespace {
bool bobaGroundRetreat(gentity_t* e,usercmd_t* cmd) {
    vec3_t away,next;
    VectorSubtract(e->currentOrigin,e->enemy->currentOrigin,away);
    away[2]=0.f;
    if (!VectorNormalize(away)) return false;
    VectorMA(e->currentOrigin,.65f*metres,away,next);
    float floor=0.f;
    if (!caloSweep(e,e->currentOrigin,next,0.f) || !bobaFloor(e,next,floor) ||
        std::fabs(floor-next[2])>.15f*metres) return false;
    vec3_t yaw{0.f,e->client->ps.viewangles[YAW],0.f},forward,right;
    AngleVectors(yaw,forward,right,nullptr);
    cmd->forwardmove=static_cast<signed char>(96.f*std::clamp(DotProduct(away,forward),-1.f,1.f));
    cmd->rightmove=static_cast<signed char>(96.f*std::clamp(DotProduct(away,right),-1.f,1.f));
    cmd->upmove=0;
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    return true;
}

bool jetThermalCommit(const Slot& s,gentity_t* e) {
    const auto& b=s.calo;
    const auto& owner=jetAttackHooks[static_cast<unsigned>(jetstate241::AttackOwner::grenade)];
    return owner.retire && bobaWristWindow(s,e) && !b.combat162.disengage &&
        b.kitAttack==kja_calo::None && !b.pulseLeft && !b.pull.stamp && !b.kitRocketUntil &&
        !b.kitCatchToken && b.kitHit.stamp==b.kitImpactAck &&
        DistanceSquared(e->currentOrigin,e->enemy->currentOrigin)>=25.f*metres*metres;
}

bool jetOfferStun(Slot& s,gentity_t* e,usercmd_t* cmd) {
    using namespace jetstate241;
    const auto& b=s.calo;
    auto& f=s.jetFlight;
    const auto suppress=[&] {
        cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
        s.calo.fireArmed=false;
    };
    if (level.time<f.stunOfferUntil) {
        suppress();
        return true;
    }
    const auto& owner=jetAttackHooks[static_cast<unsigned>(AttackOwner::wrist)];
    const auto& c=b.combat162;
    unsigned id=0,gen=0;
    vec3_t point;
    // A close stun offer is a tactic of its own. Retreat is a movement choice.
    if (!owner.offer || !owner.retire || c.disengage || !c.visible ||
        b.kitAttack!=kja_calo::None || b.pulseLeft || b.pull.stamp || b.kitRocketUntil ||
        b.kitCatchToken || level.time<b.recoverAt || b.kitHit.stamp!=b.kitImpactAck ||
        !hunterTarget(e,id,gen,point) || !boba162::fresh(c,id,gen,level.time) ||
        !std::isfinite(metres) || metres<=0.f ||
        !huntertactics160::stunRange(Distance(e->currentOrigin,e->enemy->currentOrigin)/metres) ||
        !bobaWeaponLine(e,e->currentOrigin)) return false;
    if (b.bobaMotor ? !bobaWristWindow(s,e) : !bobaPlanted(e,e->currentOrigin)) return false;
    // Let the peer's selected flame use the shared outlet inside its actual attack band.
    if (c.tactic==boba162::Tactic::flame &&
        kja_bhkitbeta::inRange(kja_bhkitbeta::rules[0],Distance(e->currentOrigin,e->enemy->currentOrigin)/metres)) return false;
    if (!owner.offer(e,e->enemy,Offer::stun)) return false;
    f.stunOfferUntil=level.time+1100;
    suppress();
    gi.Printf("JETSTATE241 stun_offer actor=%08x gen=%u epoch=%u target=%08x tgen=%u retreat=%d\n",
              s.id,s.generation,s.epoch,id,gen,int(c.retreat));
    return true;
}

void jetDecorateStatus(int i,Slot& s,kja_calo::Status& event) {
    using namespace jetstate241;
    auto* actor=s.ent;
    if (!actor || !actor->client || kja_e07::machine(s.grant)) return;
    if (KJA_JetstateAttackLocked(actor)) {
        event.busy|=attackLock;
        return;
    }
    kja_calo::Host host{};
    if (beam294peer::slots294[i].offer.token) event.busy|=1u;
    if (!jetEligible(s) || !live(s) || caloDisabled(s,actor) || !caloRead(i,s,host) ||
        !bobaflight139::permitted(host.ready,caloCarrier(s))) return;
    const auto& b=s.calo;
    unsigned id=0,gen=0;
    vec3_t target;
    if (!hunterTarget(actor,id,gen,target) || !boba162::fresh(b.combat162,id,gen,level.time)) return;
    if (b.combat162.draw==Draw::blade) event.busy|=equipMelee;
    if (b.combat162.draw==Draw::guns) event.busy|=equipRanged;
    if (jetThermalCommit(s,actor)) event.busy|=thermalWindow;
}
}

bool KJA_JetstateWristWindow(const gentity_t* actor) {
    const int i=slotIndex(actor);
    return i>=0 && live(slots[i]) && bobaWristWindow(slots[i],slots[i].ent);
}

bool KJA_JetstateResolvedStun(gentity_t* source,gentity_t* target,std::uint32_t cue,
                              jetstate241::Resolution result) {
    const int i=slotIndex(source);
    if (i<0 || !target || !target->inuse || !target->client || source->enemy!=target ||
        KJA_JetstateAttackLocked(source)) return false;
    auto& s=slots[i];
    auto& flight=s.jetFlight;
    unsigned id=0,gen=0;
    vec3_t point;
    const auto& pending=beam294peer::slots294[i];
    if (!pending.delivering || !pending.offer.token || pending.offer.id.cue!=cue ||
        level.time>=flight.stunOfferUntil || !jetEligible(s) || !live(s) ||
        !hunterTarget(source,id,gen,point) || !boba162::fresh(s.calo.combat162,id,gen,level.time) ||
        !pending.offer.id.same(beam294peer::identity(s,id,gen,s.calo.kitTell))) return false;
    flight.stunOfferUntil=0;
    if (!flight.stun.accept(id,gen,cue,level.time,result)) return false;
    s.calo.combat162.station.valid=false;
    s.calo.combat162.disengage=true;
    s.calo.combat162.retreat=true;
    s.calo.fireArmed=false;
    gi.Printf("JETSTATE241 disengage host=%u actor=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u until=%d\n",
              k2.host_epoch,s.id,s.generation,s.epoch,cue,id,gen,flight.stun.until);
    return true;
}
