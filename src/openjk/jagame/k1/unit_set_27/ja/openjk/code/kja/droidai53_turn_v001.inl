// Per-think inputs and timed action selection for the DROIDTAC53 body adapter.
namespace ai53 {
bool prepare(gentity_t* e, gentity_t* target, int i, Motion& m, Glue& z,
             const Tactics& policy, const Style& style, kja_aid02::In& in,
             float& distance, float& face, float units, int loss, bool suspended,
             bool move, bool firing, bool liveFire, bool deviceTell) {
    auto& b=m.ai;
    const auto& s=slots[i];
    const int now=level.time;
    uint32_t targetId=0, targetGeneration=0;
    const unsigned seat=KJA_CompIdentity(target,targetId,targetGeneration)?seatFor(target):0;
    if (!b.readyAt || b.targetId!=targetId || b.targetGeneration!=targetGeneration) {
        const int lastWon=b.lastWon;
        b={};
        b.enabled=true;
        b.targetId=targetId;
        b.targetGeneration=targetGeneration;
        b.lastWon=lastWon;
        b.readyAt=now+240+jitter(s.id,targetId,230);
        b.strongAt=now+1450+jitter(s.id,targetId,551);
        m.nextThink=now;
        m.remaining=0;
        m.aimAt=0;
        z.haveGoal=false;
    }
    b.mode=-2;
    b.score=0;
    const bool hadLos=b.hadLos;
    b.hadLos=in.visible;
    if (in.visible) {
        if (!hadLos) {
            z.haveGoal=false;
            m.nextThink=now;
            m.animHoldUntil=0; // DROIDANIM53: acquisition starts a new decision.
        }
        b.seen=true;
        b.lastSeenAt=now;
        b.searchAt=0;
        VectorCopy(target->currentOrigin,b.lastSeen);
    }
    const auto hpPct=s.grant.max_hp>0?int64_t(s.grant.hp)*100/s.grant.max_hp:100;
    if (hpPct>=46) b.lowLatched=false;
    if (move && in.visible && hpPct<=35 && loss>0 && !b.lowLatched && now>=b.recoverUntil) {
        b.lowLatched=true;
        b.retreatUntil=now+2400;
        b.recoverUntil=now+5800;
        z.haveGoal=false;
        m.nextThink=now;
    }
    const bool damaged=now<b.retreatUntil;
    b.offerAt=now;
    b.offeredTarget=int(seat);
    b.canFlank=move && in.visible && !suspended && !damaged;
    const bool close=distance<=policy.close;
    const bool inBand=distance<=policy.fire.range+2.f*policy.fire.band;
    const bool deviceOwnsBeat=deviceTell && hasAttack(b) && now>=m.reactionEnd &&
        !s.held && !s.frozen && !PM_InKnockDown(&e->client->ps);
    b.eligible=(!suspended || deviceOwnsBeat) && !damaged && in.visible && firing && inBand && now>=b.readyAt &&
        (deviceOwnsBeat || close || b.strongEnd || m.remaining || now+int(policy.fire.aim)+180>=m.nextBurst);
    // DROIDCLOSE53: admit a close reaction even when its weapon is cycling.
    auto* closeBudget=m.close53 && close && !b.strongEnd?budget(s,now):nullptr;
    b.protectedBeat=(m.anim53 && b.strongEnd) || (m.close53 && m.closeAttempt);
    b.closeCandidate=m.close53 && !m.escapeUntil && !damaged && in.visible && !suspended &&
        (m.closeAttempt || (closeBudget && now>=closeBudget->nextClose));
    if(b.closeCandidate || (m.anim53 && b.strongEnd && !suspended && in.visible && !damaged))
        b.eligible=true;
    if(m.close53 && m.closeAttempt && in.visible && !damaged &&
        now>=m.reactionEnd && !s.held && !s.frozen && !PM_InKnockDown(&e->client->ps))b.eligible=true;
    b.rank=(m.close53?b.closeCandidate:close)?100u+style.close:style.guard;
    b.flankRank=1u+style.flank*10u+unsigned(jitter(s.id,targetId,7));
    b.role=coordinate(i,seat,now,targetId,targetGeneration);
    if (!in.visible) {
        if (hadLos) {
            z.haveGoal=false;
            m.nextThink=now;
            m.animHoldUntil=0; // DROIDANIM53: react to LOS loss once.
        }
        in.tx=(b.lastSeen[0]-e->currentOrigin[0])/units;
        in.ty=(b.lastSeen[1]-e->currentOrigin[1])/units;
        distance=std::hypot(in.tx,in.ty);
        face=b.seen && distance>.1f?kja_aid02::bearing_deg(in.tx,in.ty):z.yaw;
    }
    const bool disarmed=suspended || damaged || !liveFire || !in.visible || !hasAttack(b) ||
        !firing || loss>0 || (!m.anim53 && (!inBand || close ||
            std::fabs(kja_aid02::wrap180(face-z.yaw))>30.f)); // DROIDANIM53: redecisions and ordinary facing drift cannot cancel a tell.
    if (b.strongEnd && (disarmed || now>=b.strongEnd)) {
        clearAttack(b,now);
        m.remaining=0;
        m.aimAt=0;
        m.nextBurst=now+480;
        yieldAttack(i,b,now);
    }
    return damaged;
}

bool chooseMove(Brain& b, const Motion& m, const Tactics& policy, bool inView,
                bool damaged, bool closeBusy, bool approaching, bool escaping,
                bool suspended, float distance, Act& action) {
    const int now=level.time;
    if (suspended) { b.decision=Hold; return false; }
    if (closeBusy || approaching) { b.decision=Close; b.score=14; return approaching; }
    if (damaged || escaping) {
        b.decision=damaged?Damaged:Decision::Retreat;
        b.score=damaged?15:12;
        action=kja_droidlive::Retreat;
        return !damaged || inView;
    }
    if (!inView) {
        if (!b.seen || now-b.lastSeenAt>=2950) {
            b.decision=Hold;
            return false;
        }
        const bool arrived=distance<=1.05f;
        if (arrived && !b.searchAt) b.searchAt=now;
        action=arrived?kja_droidlive::Strafe:kja_droidlive::Advance;
        b.decision=arrived?Search:Investigate;
        b.score=arrived?5:9;
        return !b.searchAt || now<b.searchAt+700;
    }
    if (b.strongEnd) {
        b.decision=b.strongMode?NativeCue:Cue;
        b.score=14;
        return false;
    }
    if (b.role==Flanker && distance>=policy.close) {
        b.decision=Flank;
        b.score=10;
        // Far flankers still close toward the band via the checked diagonal generators.
        action=m.rangeLeg==kja_droidlive::Advance?kja_droidlive::Advance:kja_droidlive::Strafe;
        return true;
    }
    if (m.rangeLeg!=kja_droidlive::Strafe && !m.remaining) {
        action=m.rangeLeg;
        b.decision=action==kja_droidlive::Advance?Decision::Advance:Decision::Retreat;
        b.score=8;
        return true;
    }
    b.decision=hasAttack(b)?Aim:Hold;
    b.score=hasAttack(b)?11:2;
    return false;
}

int strongMode(const Slot& s, float distance, unsigned sniperMinCm) {
    const unsigned mask=kja_enemy02::mode_mask(s.grant);
    if (distance*100.f>=float(sniperMinCm) && (mask&(1u<<kja_blaster::Sniper))) return kja_blaster::Sniper;
    if (mask&(1u<<kja_blaster::Power)) return kja_blaster::Power;
    return kja_blaster::Normal;
}

// DROIDANIM53: select once, while the DROIDTAC53 adapter executes a destination.
bool committedMove(Motion& m, Glue& z, const Tactics& policy, bool visible, bool damaged,
                   bool suspended, float distance, Act& action) {
    auto& b=m.ai;
    const int now=level.time;
    if(suspended || b.strongEnd){
        z.haveGoal=false;
        m.animPlanMove=false;
        return chooseMove(b,m,policy,visible,damaged,false,false,false,suspended,distance,action);
    }
    if(!z.haveGoal && now>=m.animHoldUntil){
        m.animHoldUntil=now+m.animHoldMs;
        m.animPlanMove=chooseMove(b,m,policy,visible,damaged,false,false,false,false,distance,action);
        m.animAction=action;
        m.animDecision=b.decision;
        m.animScore=b.score;
    }else{
        action=m.animAction;
        b.decision=m.animDecision;
        b.score=m.animScore;
    }
    return m.animPlanMove;
}

void shotAim(gentity_t* e, usercmd_t* cmd, const kja_blos::Verdict& los, float& yaw) {
    auto& ps=e->client->ps;
    vec3_t muzzle,aim,delta,angles;
    CalcEntitySpot(e,SPOT_WEAPON,muzzle);
    VectorSet(aim,los.aim[0],los.aim[1],los.aim[2]);
    VectorSubtract(aim,muzzle,delta);
    vectoangles(delta,angles);
    yaw=angles[YAW];
    cmd->angles[PITCH]=ANGLE2SHORT(angles[PITCH])-ps.delta_angles[PITCH];
}
}
