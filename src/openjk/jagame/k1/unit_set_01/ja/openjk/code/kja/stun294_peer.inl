namespace beam294peer {
using namespace stun294;
struct Pending {
    Message offer{};
    vec3_t aim{}; // JA world point fixed when the peer accepts the host's reservation.
    int acceptedAt=0;
    bool delivering=false;
    bool contactSent=false;
};
Pending slots294[kja_calo::Slots];
Channel bus;

Identity identity(const Slot& s,unsigned target,unsigned gen,unsigned cue) {
    return {k2.host_epoch,ja.producer_session,k2.area_id,s.id,s.generation,s.epoch,
            s.grant.loadout_revision,target,gen,cue,s.calo.bobaMotor?s.calo.cue:0u};
}

void publish(unsigned i,Message m,Stage stage) {
    m.stage=stage;
    m.qpc=kja::now();
    kja_calo::write(bus.data->peer[i],m);
}

bool reserve(gentity_t* e,gentity_t* victim,jetstate241::Offer type) {
    const int i=slotIndex(e);
    if (i<0 || type!=jetstate241::Offer::stun || !victim || victim!=e->enemy ||
        slots294[i].offer.token || !bus.open(false)) return false;
    auto& s=slots[i];
    unsigned id=0,gen=0;
    vec3_t aim{};
    if (!hunterTarget(e,id,gen,aim)) return false;
    Message request{},quote{};
    request.id=identity(s,id,gen,next(s.calo.kitTell));
    if (!kja_calo::read(bus.data->host[i],quote) || quote.stage!=Stage::reserved ||
        !quote.token || !quote.item || !quote.id.same(request.id) ||
        !kja_bhkitbeta::mountedFresh(quote.qpc,kja::now(),kja::frequency())) {
        publish(i,request,Stage::request);
        return false;
    }
    auto& pending=slots294[i];
    pending.offer=quote;
    pending.acceptedAt=level.time;
    VectorCopy(aim,pending.aim);
    s.calo.kitTell=quote.id.cue; // Same wrist serial allocator as every other mounted NPC tell.
    publish(i,quote,Stage::accepted);
    return true;
}

void cancel(unsigned i,Slot& s) {
    auto& p=slots294[i];
    if (p.offer.token && bus.data) publish(i,p.offer,Stage::cancel);
    p={};
    s.jetFlight.stunOfferUntil=0;
}

bool current(unsigned i,Slot& s,gentity_t* e,unsigned& id,unsigned& gen) {
    const auto& pending=slots294[i];
    const auto& b=s.calo;
    vec3_t aim;
    kja_calo::Host permit{};
    return e && e->client && !kja_hkai01::tagged(s.grant.reserved[2]) &&
        usable && level.time>=pending.acceptedAt && level.time<s.jetFlight.stunOfferUntil &&
        s.state==KJA_NPC_JA_ACTIVE && live(s) && jetEligible(s) && !caloDisabled(s,e) &&
        !KJA_JetstateAttackLocked(e) && !KJA_RangedAI01GrenadePreparing(e) && !KJA_RangedAI02KitBusy(e) &&
        !b.combat162.bladeEscape && b.kitAttack==kja_calo::None && !b.pull.stamp && !b.pulseLeft &&
        !b.kitRocketUntil && !b.kitCatchToken && b.kitHit.stamp==b.kitImpactAck &&
        caloRead(i,s,permit) && (permit.ready&wristair163::readyBit) &&
        bobaflight139::permitted(permit.ready,caloCarrier(s)) &&
        hunterTarget(e,id,gen,aim) && boba162::fresh(b.combat162,id,gen,level.time) &&
        pending.offer.id.same(identity(s,id,gen,b.kitTell));
}

void tick(unsigned i,Slot& s) {
    auto& p=slots294[i];
    if (!p.offer.token) return;
    auto* e=s.ent;
    unsigned id=0,gen=0;
    if (!current(i,s,e,id,gen)) { cancel(i,s); return; }
    Message reply{};
    if (!kja_calo::read(bus.data->host[i],reply) || !reply.matches(p.offer) ||
        !kja_bhkitbeta::mountedFresh(reply.qpc,kja::now(),kja::frequency())) { cancel(i,s); return; }
    if (reply.stage==Stage::done) {
        jetstate241::Resolution outcome=jetstate241::Resolution::blocked;
        if (confirmed(reply)) outcome=jetstate241::Resolution::applied;
        else if (reply.verdict==Verdict::saved) outcome=jetstate241::Resolution::saved;
        else if (reply.verdict==Verdict::immune) outcome=jetstate241::Resolution::immune;
        else if (reply.verdict==Verdict::noEffect) outcome=jetstate241::Resolution::noEffect;
        p.delivering=true;
        KJA_JetstateResolvedStun(e,e->enemy,reply.id.cue,outcome);
        p={};
        s.jetFlight.stunOfferUntil=0;
        return;
    }
    // A miss is final even if the target returns to the line on the next tick.
    if (p.offer.stage==Stage::miss) { publish(i,p.offer,Stage::miss); return; }
    if (!std::isfinite(metres) || metres<=0.f || !e->enemy || !bobaWeaponLine(e,e->currentOrigin) ||
        !huntertactics160::stunRange(Distance(e->currentOrigin,e->enemy->currentOrigin)/metres) ||
        (s.calo.bobaMotor ? !bobaWristWindow(s,e) : !bobaPlanted(e,e->currentOrigin))) {
        cancel(i,s); return;
    }
    if (reply.stage!=Stage::armed || reply.tellAge<tellMs || level.time-p.acceptedAt<int(tellMs)) {
        publish(i,p.offer,Stage::accepted); return;
    }
    wristair163::Sample shot{};
    const wristair163::Key key{k2.host_epoch,s.id,s.generation,s.epoch,k2.area_id,p.offer.id.cue};
    if (!mountedWrist::bus.open(false) || !mountedWrist::bus.read(i,shot) ||
        !wristair163::qualified(shot,key,id,gen,wristair163::Bolt,kja::now(),kja::frequency()) ||
        shot.item!=p.offer.item || !reply.marker || shot.elapsed<reply.marker) {
        publish(i,p.offer,Stage::accepted); return;
    }
    vec3_t muzzle{},point{},direction{},end{};
    VectorScale(shot.origin,metres,muzzle);
    VectorScale(p.aim,1.f/metres,point);
    VectorSubtract(p.aim,muzzle,direction);
    if (!wristair163::pointsAt(shot,point) || VectorNormalize(direction)<1.f) {
        p.offer.stage=Stage::miss; publish(i,p.offer,Stage::miss); return;
    }
    VectorMA(p.aim,.35f*metres,direction,end);
    trace_t hit{};
    gi.trace(&hit,muzzle,nullptr,nullptr,end,e->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    const bool contact=!hit.startsolid && !hit.allsolid && !(hit.surfaceFlags&SURF_NOIMPACT) &&
        std::isfinite(hit.fraction) && hit.fraction>=0.f && hit.fraction<1.f &&
        hit.entityNum==e->enemy->s.number;
    if (!p.contactSent || !contact)
        gi.Printf("STUN294 trace actor=%08x cue=%u token=%u target=%08x frame=%u contact=%d\n",
            s.id,p.offer.id.cue,p.offer.token,id,shot.frame,int(contact));
    p.offer.sample=shot.stamp;
    p.offer.frame=shot.frame;
    p.offer.stage=contact?Stage::hit:Stage::miss;
    p.contactSent|=contact;
    publish(i,p.offer,p.offer.stage);
}
}
