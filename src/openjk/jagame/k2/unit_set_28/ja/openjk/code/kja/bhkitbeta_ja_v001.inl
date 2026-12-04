// Called from the existing NPC Modes owner and Calo sideband publisher.
bool betaSameTarget(const Slot& s, gentity_t* target) {
    uint32_t id = 0, gen = 0;
    return target && target->inuse && target->client && target->health > 0 &&
        KJA_CompIdentity(target, id, gen) && id == s.calo.betaTarget && gen == s.calo.betaTargetGen;
}

#include "bhfxpull03_ja_v001.inl"

void betaWrist(Slot& s, gentity_t* e, uint32_t mask, kja_calo::Move attack) {
    using namespace kja_bhkitbeta;
    auto& b = s.calo;
    const bool grapple = attack == kja_calo::Grapnel;
    const bool mounted=(mask&wristair163::readyBit)!=0;
    const bool left = mounted || (grapple && (mask & leftHook)) || (!grapple && (mask & kja_calo::fittedLeftWrist));
    const int socket = left ? e->handLBolt : e->handRBolt;
    vec3_t muzzle{}, aim{};
    CalcEntitySpot(e->enemy, SPOT_CHEST, aim);
    if (mounted ? !mountedWrist::origin(s,b.kitTell,attack,b.betaTarget,b.betaTargetGen,aim,muzzle)
                : !bhgear::socketOrigin(e,socket,muzzle)) return;
    trace_t path{};
    gi.trace(&path, muzzle, nullptr, nullptr, aim, e->s.number, MASK_SHOT, G2_NOCOLLIDE, 0);
    if (path.startsolid || path.allsolid || (path.surfaceFlags & SURF_NOIMPACT)) return;
    const bool contact = path.entityNum == e->enemy->s.number;
    const bool blocked=contact && !grapple && KJA_BhfxBlockWrist(e,e->enemy,path.endpos);
    const bool candidate = contact && !blocked && b.kitHit.stamp == b.kitImpactAck &&
        (!grapple || (!b.pull.stamp && bhfxPullEligible(s,e,e->enemy,true)));
    if (candidate) {
        auto& hit = b.kitHit;
        if (++hit.stamp == 0) ++hit.stamp;
        hit.attack = attack;
        hit.count = 1;
        hit.targets[0] = {b.betaTarget,b.betaTargetGen};
        hit.targets[1] = {b.kitTell,grapple?0u:1u}; // cue and pulse ordinal
        if (grapple) {
            b.pull = {hit.stamp,b.kitTell,b.betaTarget,b.betaTargetGen,level.time,false};
            b.pullLeft = mounted || (mask & leftHook) != 0;
            b.pullDrawAt = 0;
            b.pullTravel = 0.f;
        }
    }
    bhgear::emitCue(e, grapple ? bhgear::Cue::cable : bhgear::Cue::bolt,
                    bhgear::xyz(muzzle), bhgear::xyz(path.endpos), left, true, mounted);
    if (!grapple) {
        b.pulseCue=b.kitTell; b.pulseLeft=2; b.pulseAt=level.time+88;
        gi.Printf("BHFXPULL03 pulse mode=jka actor=%08x gen=%u epoch=%u cue=%u pulse=1 contact=%d\n",
            s.id,s.generation,s.epoch,b.kitTell,int(candidate));
    }
    gi.Printf("BHKITBETA01 wrist id=%08x gen=%u epoch=%u cue=%u attack=%u socket=%d origin=%.2f,%.2f,%.2f hit=%d packet=%d blocked=%d stamp=%u\n",
        s.id, s.generation, s.epoch, b.kitTell, unsigned(attack), socket,
        muzzle[0], muzzle[1], muzzle[2], int(contact), int(candidate), int(blocked), candidate?b.kitHit.stamp:0u);
}

void bhfxWristPulses(int index, Slot& s) {
    auto& b=s.calo;
    if (!b.pulseLeft) return;
    auto* source=s.ent;
    kja_calo::Host host{};
    if (!jetJka || !source || !source->client || !live(s) || caloDisabled(s,source) ||
        b.pulseCue!=b.kitTell || !betaSameTarget(s,source->enemy) || s.grant.hp<b.hpAtTell ||
        !caloRead(index,s,host) || b.pulseCue!=host.kitCueAck ||
        !((bobaflight139::packed(host.ready)?kja_bhkitbeta::capabilities(host.ready):
           kja_bhkitbeta::namedGear(host.ready))&kja_bhkitbeta::bolt)) { b.pulseLeft=0; return; }
    if (level.time<b.pulseAt || b.kitHit.stamp!=host.kitImpactAck) return;
    if (level.time-b.pulseAt>100) { b.pulseLeft=0; return; }
    vec3_t muzzle{},point{};
    const bool left = (host.ready & kja_calo::fittedLeftWrist) != 0;
    const int socket = left ? source->handLBolt : source->handRBolt;
    CalcEntitySpot(source->enemy,SPOT_CHEST,point);
    if (host.ready&wristair163::readyBit) {
        if (!mountedWrist::origin(s,b.pulseCue,kja_calo::Bolt,b.betaTarget,b.betaTargetGen,point,muzzle)) return;
    } else if (!bhgear::socketOrigin(source,socket,muzzle)) { b.pulseLeft=0; return; }
    trace_t trace{};
    gi.trace(&trace,muzzle,nullptr,nullptr,point,source->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    if (trace.startsolid || trace.allsolid || (trace.surfaceFlags&SURF_NOIMPACT)) { b.pulseLeft=0; return; }
    const unsigned pulse=unsigned(4-b.pulseLeft);
    const bool onTarget=trace.entityNum==source->enemy->s.number && KJA_StealthAllows(source,source->enemy);
    const bool blocked=onTarget && KJA_BhfxBlockWrist(source,source->enemy,trace.endpos);
    if (onTarget && !blocked) {
        auto& hit=b.kitHit;
        if (++hit.stamp==0) ++hit.stamp;
        hit.attack=kja_calo::Bolt;
        hit.count=1;
        hit.targets[0]={b.betaTarget,b.betaTargetGen};
        hit.targets[1]={b.pulseCue,pulse};
    }
    bhgear::emitCue(source,bhgear::Cue::bolt,bhgear::xyz(muzzle),bhgear::xyz(trace.endpos),left,true,(host.ready&wristair163::readyBit)!=0);
    gi.Printf("BHFXPULL03 pulse mode=jka actor=%08x gen=%u epoch=%u cue=%u pulse=%u contact=%d blocked=%d stamp=%u origin=%.2f,%.2f,%.2f\n",
        s.id,s.generation,s.epoch,b.pulseCue,pulse,int(onTarget&&!blocked),int(blocked),
        onTarget&&!blocked?b.kitHit.stamp:0u,muzzle[0],muzzle[1],muzzle[2]);
    --b.pulseLeft;
    b.pulseAt+=88;
}

void betaCancel(CaloBrain& b) {
    b.kitAttack = kja_calo::None;
    // A released physical rocket and its terminal can outlast the shooter tell.
    if (b.kitHit.attack!=wrist_rocket_push::redirected || b.kitHit.stamp==b.kitImpactAck) {
        b.kitHit.count=0;
        b.kitImpactAck=b.kitHit.stamp;
    }
    b.betaTarget = b.betaTargetGen = 0;
}

// A mounted cue is paid only after the real posed sleeve has a clear
// line to the same opponent. Recheck this before emitting its projectile.
bool betaMountedCorridor(Slot& s,gentity_t* e,const kja_bhkitbeta::MoveRule& rule,wristair163::Sample* measured=nullptr,vec3_t out=nullptr) {
    auto& b=s.calo;
    uint32_t id=0,gen=0;
    vec3_t point{},muzzle{};
    if (!std::isfinite(metres) || metres<=0.f ||
        !hunterTarget(e,id,gen,point) || id!=b.betaTarget || gen!=b.betaTargetGen ||
        !kja_bhkitbeta::inRange(rule,Distance(e->currentOrigin,e->enemy->currentOrigin)/metres))
        return false;
    CalcEntitySpot(e->enemy,SPOT_CHEST,point);
    if (!mountedWrist::origin(s,b.kitTell,rule.attack,id,gen,point,muzzle,true,rule.tellMs,measured)) return false;
    trace_t path{};
    gi.trace(&path,muzzle,nullptr,nullptr,point,e->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    if (out) VectorCopy(muzzle,out);
    return kja_bhkitbeta::clearCorridor(path.startsolid || path.allsolid,
        (path.surfaceFlags&SURF_NOIMPACT)!=0,path.fraction,path.entityNum,e->enemy->s.number);
}

// OpenJK SP Boba_TacticsSelect chooses close flame, distance rockets, or a
// blaster. Wrist fire and KJA's grapnel remain with the paid kit release path.
bool betaKit(Slot& s,gentity_t* e,usercmd_t* cmd,const kja_calo::Host& host,uint32_t gear,bool flight) {
    using namespace kja_bhkitbeta;
    auto& b=s.calo;
    if (KJA_JetstateAttackLocked(e)) return false;
    if ((host.ready&mountedRocketReserve) && wristRocketCompletePending(s,e,host)) {
        cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
        b.fireArmed=false;
        return true;
    }
    uint32_t id=0,gen=0;
    vec3_t point,aim;
    if (!hunterTarget(e,id,gen,point)) { b.kitAttack=kja_calo::None;return false; }
    VectorSubtract(point,e->currentOrigin,aim);
    if (!std::isfinite(metres) || metres<=0.f || VectorNormalize(aim)<1.f) return false;
    const float range=Distance(e->currentOrigin,e->enemy->currentOrigin)/metres;
    if (b.kitAttack!=kja_calo::None) {
        const auto* rule=find(b.kitAttack,bendakType(s.grant.npc_type));
        const int elapsed=level.time-b.kitTellAt;
        if ((bobaflight139::permitted(host.ready,caloCarrier(s)) &&
            (!boba162::fresh(b.combat162,id,gen,level.time) || !b.combat162.visible ||
             (b.kitAttack==kja_calo::Rocket && !hunter_space::clearOfSplash(
                Distance(e->currentOrigin,e->enemy->currentOrigin),metres,
                std::max({std::fabs(e->mins[0]),std::fabs(e->mins[1]),std::fabs(e->maxs[0]),std::fabs(e->maxs[1])}),kja_calo::RocketRadius)))) ||
            !rule || !(gear&rule->ability) || !betaSameTarget(s,e->enemy) ||
            elapsed>int(tellExpiryMs) || s.grant.hp<b.hpAtTell || !inRange(*rule,range) || !caloAim(e,aim)) {
            gi.Printf("HUNTERFIX349 wrist_end actor=%08x gen=%u epoch=%u cue=%u attack=%u age_ms=%d last_wait=%s hp_drop=%d range_m=%.2f in_range=%d gear=%d same_target=%d visible=%d\n",
                s.id,s.generation,s.epoch,b.kitTell,unsigned(b.kitAttack),elapsed,b.wristWait349,
                int(s.grant.hp<b.hpAtTell),range,int(rule && inRange(*rule,range)),
                int(rule && (gear&rule->ability)),int(betaSameTarget(s,e->enemy)),int(b.combat162.visible));
            b.kitAttack=kja_calo::None;
            return false;
        }
        cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
        b.fireArmed=false;
        if (elapsed<int(rule->tellMs)) return true;
        if (rule->ability==rocket && (gear&wristair163::readyBit) && (host.ready&mountedRocketReserve)) {
            wristair163::Sample measured{};
            vec3_t muzzle{},launchDir{};
            b.wristWait349="previous_impact_ack";
            if (b.kitHit.stamp!=host.kitImpactAck) return true;
            b.wristWait349="mounted_sample_or_corridor";
            if (!betaMountedCorridor(s,e,*rule,&measured,muzzle)) return true;
            b.wristWait349="missile_reservation";
            CalcEntitySpot(e->enemy,SPOT_CHEST,b.kitAim);
            VectorSubtract(b.kitAim,muzzle,launchDir);
            if (VectorNormalize(launchDir)<1.f || !wristRocketLaunch(s,e,muzzle,launchDir,true)) return true;
            auto& hit=b.kitHit;
            if (++hit.stamp==0) ++hit.stamp;
            hit.attack=mountedRocketPrepared;
            hit.count=mountedRocketPreparedFields;
            hit.targets[0]={id,gen};
            hit.targets[1]={b.kitTell,measured.item};
            hit.targets[2]={measured.frame,uint32_t(measured.stamp)};
            const auto reserved=wristFlights[wristRocketOrdinal(s)].serial;
            hit.targets[3]={uint32_t(measured.stamp>>32),reserved};
            gi.Printf("WRISTNATIVE237 prepared id=%08x gen=%u epoch=%u cue=%u sample=%u reserve=%u\n",
                s.id,s.generation,s.epoch,b.kitTell,measured.frame,reserved);
            return true;
        }
        if (host.kitCueAck!=b.kitTell) { b.wristWait349="host_cue_ack"; return true; }
        if (gear&wristair163::readyBit) {
            if (!betaMountedCorridor(s,e,*rule)) return true;
            gi.Printf("BHCOMBAT174 corridor_release host=%u id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u qpc=%llu\n",
                k2.host_epoch,s.id,s.generation,s.epoch,b.kitTell,b.betaTarget,b.betaTargetGen,
                static_cast<unsigned long long>(kja::now()));
        }
        if (rule->ability==bolt || rule->ability==hook) {
            const auto attack=b.kitAttack;
            b.kitAttack=kja_calo::None;
            betaWrist(s,e,gear,attack);
            return true;
        }
        return calokit01Release(s,e,host);
    }
    if (!(gear&abilities) || b.pull.stamp || b.pulseLeft || b.kitRocketUntil || b.kitCatchToken ||
        b.kitHit.stamp!=b.kitImpactAck || level.time<b.betaOfferAt || level.time<b.recoverAt ||
        (!flight && !jetFloor(e->client->ps.groundEntityNum)) || e->waterlevel || !caloAim(e,aim))
        return false;
    const bool boba=bobaflight139::permitted(host.ready,caloCarrier(s));
    const auto& c=b.combat162;
    // Keep a due missile scan available until the current blaster delay expires.
    if (boba && bendakType(s.grant.npc_type) && c.tactic==boba162::Tactic::missile &&
        (!boba162::fresh(c,id,gen,level.time) || !c.visible || !c.fire)) return false;
    b.betaOfferAt=level.time+(flight && b.bobaTactical ? 300 : scanMs);
    ++b.betaOffer;
    if (boba && (!boba162::fresh(c,id,gen,level.time) || !c.visible || !c.fire)) return false;
    const unsigned order[]={0u,1u,2u,3u};
    float floorM=0.f;
    const float depth=b.bobaTactical?5.f:1.5f;
    const bool airborneWindow=flight && (b.bobaMotor ?
        KJA_JetstateWristWindow(e) : caloFallLane(e,e->currentOrigin,depth,&floorM) &&
        huntertactics160::wristWindow(level.time-b.moveAt,b.bobaCruise,
                                    (e->currentOrigin[2]+e->mins[2])/metres-floorM));
    for (unsigned j:order) {
        const auto& rule=actionRule(rules[j],bendakType(s.grant.npc_type));
        if (boba && ((j==0 && c.tactic!=boba162::Tactic::flame) ||
            (j==1 && c.tactic!=boba162::Tactic::missile) ||
            (j>=2 && c.tactic!=boba162::Tactic::rifle))) continue;
        if (!(gear&rule.ability) || level.time<b.betaRearm[j] || !inRange(rule,range) ||
            (flight && !airborneWindow) ||
            (rule.ability!=flame && !(flight && b.bobaTactical) &&
             roll(s.id,s.generation,b.betaOffer,rule.ability)>=rule.chance))
            continue;
        if (!calokit01TryTell(s,e,static_cast<kja_calo::Move>(rule.attack))) return false;
        b.betaTarget=id;b.betaTargetGen=gen;b.hpAtTell=s.grant.hp;
        b.wristWait349="tell";
        b.betaRearm[j]=level.time+rule.rearmMs;
        b.fireArmed=false;
        cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
        gi.Printf("BOBAFLIGHT139 kit id=%08x gen=%u epoch=%u cue=%u attack=%u target=%08x flight=%d\n",
            s.id,s.generation,s.epoch,b.kitTell,rule.attack,id,int(flight));
        return true;
    }
    return false;
}

void betaPublish(int index, Slot& s, kja_calo::Status& event) {
    auto& b = s.calo;
    kja_calo::Host host{};
    if (!s.ent || !live(s) || caloDisabled(s, s.ent) || !caloRead(index, s, host) ||
        !kja_bhkitbeta::capabilities(host.ready)) {
        if (b.betaTarget) betaCancel(b);
        return;
    }
    if (host.kitImpactAck == b.kitHit.stamp) b.kitImpactAck = host.kitImpactAck;
    calokit01Projectile(s, s.ent);
    if (b.action==kja_calo::Hover && bobaflight139::permitted(host.ready,caloCarrier(s)))
        event.pad=bobaflight139::flightWord(b.cue,b.thrust && level.time-b.motionAt<=150);
    event.kitTarget=b.kitTargetId; event.kitTargetGen=b.kitTargetGen;
    event.cue = b.kitTell;
    event.action = b.betaTarget;
    event.caloJetThrust = b.betaTargetGen;
    event.kitTell = b.kitAttack == kja_calo::None ? 0u : b.kitTell;
    event.kitAttack = b.kitAttack;
    event.kitHit = b.kitHit;
    event.busy = b.action!=kja_calo::None || b.kitAttack!=kja_calo::None || b.kitRocketUntil || b.pull.stamp;
    const auto* rule=kja_bhkitbeta::find(event.kitAttack,bendakType(s.grant.npc_type));
    if (rule && (host.ready&wristair163::readyBit) &&
        level.time-b.kitTellAt>=int(rule->tellMs) && betaMountedCorridor(s,s.ent,*rule))
        event.busy|=kja_bhkitbeta::mountedCorridor;
}
