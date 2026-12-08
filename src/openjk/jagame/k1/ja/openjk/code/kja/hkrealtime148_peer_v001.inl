// Included after the HK movement helpers. Each cue belongs to the active NPC lease.
bool stunThink(Slot& s,int index,Glue& z,bool offered) {
    auto& b=s.calo;
    kja_calo::Host host{};
    const int now=level.time;
    const bool ready=hkai148Read(index,s,host) && (host.ready & hkreal148::paired);
    if (b.kitAttack==kja_calo::Stun) {
        if (ready && host.pullCue==b.kitTell) {
            z.hkFlameRecovery=now+hkreal148::flame_recover_ms;
            b.kitAttack=kja_calo::None;
            return true;
        }
        if (!offered || !ready || now-b.kitTellAt>=1100) {
            b.kitAttack=kja_calo::None;
            return false;
        }
        if (host.pullAck==b.kitTell && z.hkFlameArmed<0) z.hkFlameArmed=now;
        return true;
    }
    if (!offered || !ready || !(host.ready & huntertactics160::stunReady) ||
        now<z.hkFlameRetry || now<z.hkFlameRecovery || b.kitAttack!=kja_calo::None) return false;
    b.kitTargetId=z.hkTargetId;
    b.kitTargetGen=z.hkTargetGen;
    if (!++b.kitTell) ++b.kitTell;
    b.kitTellAt=now;
    b.kitAttack=kja_calo::Stun;
    z.hkFlameArmed=-1;
    z.hkFlameRetry=now+hk147::flame_retry_ms;
    gi.Printf("HUNTERTACTICS160 stun_choice host=%u id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u\n",
        k2.host_epoch,s.id,s.generation,s.epoch,b.kitTell,b.kitTargetId,b.kitTargetGen);
    return true;
}

bool flameThink(Slot& s, gentity_t* e, int index, Glue& glue, bool offered) {
    auto& b = s.calo;
    kja_calo::Host host{};
    const int now = level.time;
    const bool ready = hkai148Read(index, s, host) && (host.ready & hkreal148::paired);
    if (b.kitAttack == kja_calo::Flame) {
        if (ready && host.pullCue == b.kitTell) {
            vec3_t from, aim, direction;
            CalcEntitySpot(e, SPOT_WEAPON, from);
            if (e->enemy) {
                CalcEntitySpot(e->enemy, SPOT_CHEST, aim);
                VectorSubtract(aim, from, direction);
                if (VectorNormalize(direction) > 0.f)
                    G_PlayEffect("kja/forcevfx05/retail_flame_jet", from, direction);
            }
            glue.hkFlameRecovery = now + hkreal148::flame_recover_ms;
            b.kitAttack = kja_calo::None;
            return true;
        }
        if (!offered || !ready || now - b.kitTellAt >= 1100) {
            b.kitAttack = kja_calo::None;
            return false;
        }
        if (host.pullAck == b.kitTell && glue.hkFlameArmed < 0) glue.hkFlameArmed = now;
        return true;
    }
    if (now < glue.hkFlameRecovery) return true;
    if (!offered || !ready || !(host.ready & hk147::flame_ready) || now < glue.hkFlameRetry ||
        b.kitAttack != kja_calo::None) return false;
    b.kitTargetId = glue.hkTargetId;
    b.kitTargetGen = glue.hkTargetGen;
    if (!++b.kitTell) ++b.kitTell;
    b.kitTellAt = now;
    b.kitAttack = kja_calo::Flame;
    glue.hkFlameArmed = -1;
    glue.hkFlameRetry = now + hk147::flame_retry_ms;
    return true;
}

// The HK utility's wrist blaster (333). A tell like stunThink; when the host has paid the use
// (pullCue == the tell) three pulses leave the right hand 88 ms apart (hkBoltPulses); each contact posts a kitHit Bolt window.
bool boltThink(Slot& s,int index,Glue& z,bool offered) {
    auto& b=s.calo;
    kja_calo::Host host{};
    const int now=level.time;
    const bool ready=hkai148Read(index,s,host) && (host.ready & hkreal148::paired);
    if (b.kitAttack==kja_calo::Bolt) {
        if (ready && host.pullCue==b.kitTell) {
            b.pulseCue=b.kitTell;
            b.pulseLeft=3;
            b.pulseAt=now;
            b.betaTarget=b.kitTargetId;
            b.betaTargetGen=b.kitTargetGen;
            b.kitAttack=kja_calo::None;
            gi.Printf("HKBOLT57 jka_paid id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u\n",
                s.id,s.generation,s.epoch,b.pulseCue,b.betaTarget,b.betaTargetGen);
            return true;
        }
        if (!offered || !ready || now-b.kitTellAt>=1100) {
            b.kitAttack=kja_calo::None;
            return false;
        }
        return true;
    }
    if (!offered || !ready || !(host.ready & hk147::bolt_ready) || b.kitAttack!=kja_calo::None || b.pulseLeft) return false;
    b.kitTargetId=z.hkTargetId;
    b.kitTargetGen=z.hkTargetGen;
    if (!++b.kitTell) ++b.kitTell;
    b.kitTellAt=now;
    b.kitAttack=kja_calo::Bolt;
    gi.Printf("HKBOLT57 jka_tell id=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u\n",
        s.id,s.generation,s.epoch,b.kitTell,b.kitTargetId,b.kitTargetGen);
    return true;
}

void hkBoltPulses(int index,Slot& s,gentity_t* e) {
    auto& b=s.calo;
    if (!b.pulseLeft) return;
    if (!e || !e->client || !e->enemy || s.grant.hp<=0) { b.pulseLeft=0; return; }
    const int now=level.time;
    if (now<b.pulseAt) return;
    if (now-b.pulseAt>400) { b.pulseLeft=0; return; } // a long stall drops the rest of the burst
    uint32_t id=0,gen=0;
    if (!KJA_CompIdentity(e->enemy,id,gen) || id!=b.betaTarget || gen!=b.betaTargetGen ||
        !KJA_CompOpponents(e,e->enemy)) { b.pulseLeft=0; return; }
    vec3_t muzzle{},point{};
    CalcEntitySpot(e->enemy,SPOT_CHEST,point);
    if (!bhgear::socketOrigin(e,e->handRBolt,muzzle)) { b.pulseLeft=0; return; }
    trace_t trace{};
    gi.trace(&trace,muzzle,nullptr,nullptr,point,e->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    if (trace.startsolid || trace.allsolid) { b.pulseLeft=0; return; }
    const unsigned pulse=unsigned(4-b.pulseLeft);
    const bool onTarget=trace.entityNum==e->enemy->s.number && KJA_StealthAllows(e,e->enemy);
    if (onTarget) {
        auto& hit=b.kitHit;
        if (++hit.stamp==0) ++hit.stamp;
        hit.attack=kja_calo::Bolt;
        hit.count=1;
        hit.targets[0]={b.betaTarget,b.betaTargetGen};
        hit.targets[1]={b.pulseCue,pulse};
    }
    bhgear::emitCue(e,bhgear::Cue::bolt,bhgear::xyz(muzzle),bhgear::xyz(trace.endpos),false,true);
    gi.Printf("HKBOLT57 jka_fire actor=%08x gen=%u epoch=%u cue=%u pulse=%u contact=%d stamp=%u index=%d\n",
        s.id,s.generation,s.epoch,b.pulseCue,pulse,int(onTarget),onTarget?b.kitHit.stamp:0u,index);
    --b.pulseLeft;
    b.pulseAt+=88;
}
