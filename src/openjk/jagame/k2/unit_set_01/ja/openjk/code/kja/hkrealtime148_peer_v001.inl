// Included after the HK movement helpers. Each cue belongs to the active NPC lease.
bool stunThink(Slot& s,int index,Glue& z,bool offered) {
    auto& b=s.calo;
    kja_calo::Host host{};
    const int now=level.time;
    const bool ready=hkai148Read(index,s,host) && (host.ready & hkreal148::paired);
    if (b.kitAttack==kja_calo::Stun) {
        if (ready && host.pullCue==b.kitTell) {
            z.hkFlameRecovery=now+90;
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
        now<z.hkFlameRecovery || b.kitAttack!=kja_calo::None) return false;
    b.kitTargetId=z.hkTargetId;
    b.kitTargetGen=z.hkTargetGen;
    if (!++b.kitTell) ++b.kitTell;
    b.kitTellAt=now;
    b.kitAttack=kja_calo::Stun;
    z.hkFlameArmed=-1;
    z.hkTactics.started(hktactic181::Move::stun,now);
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
            glue.hkSweepYaw=glue.yaw;
            glue.hkSweepPart=0;
            glue.hkSweepAt=now;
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
    glue.hkTactics.started(hktactic181::Move::flame,now);
    return true;
}
