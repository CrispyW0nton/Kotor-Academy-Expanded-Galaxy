// Included in AIDROID02 after its traced spatial, fire-pool and pose helpers.
namespace hk147game {
using hk147::Move;
using Clip = kja_hkai01::Clip;

bool grounded(const gentity_t* e) {
    return e->client->ps.groundEntityNum != ENTITYNUM_NONE;
}

bool lane(gentity_t* e, const vec3_t to, vec3_t landed) {
    if (!kja_eai04_game::walkable(e,to,landed)) return false;
    if (std::fabs(landed[2]-e->currentOrigin[2])<=STEPSIZE+2.f) return true;
    kja_eai04_game::lastWhy="step_height";
    return false;
}

// The HK-50 cycle per seat (hkcycle57_policy_v001.h); choose_goal reads it for the leg lengths.
#include "hkcycle57_policy_v001.h"
hkcycle57::Cycle hkCycle57[KJA_NPC_SLOTS];
bool hkCycle57On() { return hkValue("kja_hkcycle57","1",0,1)!=0; }
bool hkCycle57Is(int i,hkcycle57::State state) { return hkCycle57On() && hkCycle57[i].state==state; }
float hkCycle57Band(int i) { return hkCycle57Is(i,hkcycle57::State::disengage) ? hkcycle57::burstBand : hktactic181::firingRange; }
float hkCycle57Stop(int i) { return hkCycle57Is(i,hkcycle57::State::close) ? hkcycle57::strikeStop : 2.60f; }
void hkCycle57Event(const Slot& s,const Glue& z,const hkcycle57::Cycle& cy,const char* what,float range,const char* detail) {
    gi.Printf("HKCYCLE57 %s sim=%d id=%08x gen=%u target=%08x tgen=%u state=%s range_m=%.2f tries=%d %s\n",
        what,level.time,s.id,s.generation,z.hkTargetId,z.hkTargetGen,hkcycle57::name(cy.state),range,cy.tries,detail);
}

bool choose_goal(gentity_t* e, int i, hk148::Travel travel, float units, vec3_t goal) {
    auto* target=e->enemy;
    vec3_t radial;
    VectorSubtract(target->currentOrigin,e->currentOrigin,radial);
    radial[2]=0;
    const float distance=VectorNormalize(radial)/units;
    if (distance < .1f) return false;
    const float side=((slots[i].id+glue[i].hkMotion.leg_count) & 1u) ? -1.f : 1.f;
    const float radialSign=travel==hk148::Travel::back ? -1.f : 1.f;
    const vec3_t directions[] = {
        {radialSign*radial[0],radialSign*radial[1],0},
        {-radial[1]*side,radial[0]*side,0},
        {radial[1]*side,-radial[0]*side,0},
        {-.7071f*(radial[0]+side*radial[1]),-.7071f*(radial[1]-side*radial[0]),0},
        {-.7071f*(radial[0]-side*radial[1]),-.7071f*(radial[1]+side*radial[0]),0},
    };
    const bool backing=travel==hk148::Travel::back;
    for (int j=travel==hk148::Travel::flank ? 1 : 0; j<(backing?5:3); ++j) {
        if (backing && (j==1 || j==2)) continue;
        float length=1.5f;
        if (j==0) length=travel==hk148::Travel::back ? std::min(2.4f,hkCycle57Band(i)+.20f-distance) : std::min(1.5f,distance-hkCycle57Stop(i));
        if (length<.25f) continue;
        vec3_t at, landed;
        bool supported=true;
        for (int step=1; step<=3; ++step) {
            VectorMA(e->currentOrigin,length*units*float(step)/3.f,directions[j],at);
            if (!lane(e,at,landed)) { supported=false; break; }
        }
        if (!supported || (backing && Distance(landed,target->currentOrigin)/units<distance+.25f)) continue;
        int traces=0;
        if (!kja_blos_game::check(e,target,landed,traces).visible) continue;
        bool occupied=false;
        for (int k=0; k<int(KJA_NPC_SLOTS); ++k) {
            if (k==i || !liveGlue(k) || !glue[k].haveGoal) continue;
            if (DistanceSquared(glue[k].goal,landed)<units*units) { occupied=true; break; }
        }
        if (occupied) continue;
        VectorCopy(landed,goal);
        return true;
    }
    return false;
}

#include "hkrealtime148_peer_v001.inl"
#include "hktactic181_peer_v001.inl"

bool command(gentity_t* e,usercmd_t* cmd,int i,Glue& z) {
    auto& s=slots[i];
    auto& ps=e->client->ps;
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;
    ps.speed=0;
    z.valid=true;
    const int now=level.time;
    
    const int dt=z.haveYaw ? std::clamp(now-z.lastThink,0,100) : 0;
    const float yaw=z.haveYaw ? z.yaw : ps.viewangles[YAW];
    z.lastThink=now; z.haveYaw=true; z.yaw=yaw;
    auto* target=e->enemy;
    const bool liveTarget=target && target->inuse && target->client && target->health>0 &&
        KJA_CompOpponents(e,target) && KJA_StealthAllows(e,target);
    uint32_t targetId=0,targetGen=0;
    const bool identified=liveTarget && KJA_CompIdentity(target,targetId,targetGen);
    const int targetNum=liveTarget ? target->s.number : -1;
    if (targetNum!=z.hkTarget || targetId!=z.hkTargetId || targetGen!=z.hkTargetGen) {
        if (z.hkTargetId && (s.calo.kitAttack!=kja_calo::None || z.hkTactics.retreating))
            tacticEvent(s,z,"target_switch_cancel",0.f,
                z.hkTactics.retreating?z.hkRetreatCue:s.calo.kitTell);
        z.hkTarget=targetNum; z.hkTargetId=targetId; z.hkTargetGen=targetGen;
        z.hkLane={}; z.hkMotion={}; z.haveGoal=false; z.hkClearSince=-1;
        z.hkFists.clear(); z.hkTactics.targetChanged(); z.hkResumePending=false; z.hkSweepPart=3;
        hkCycle57[i]={}; // A new target starts in RANGED
        z.hkFlameArmed=-1; z.hkFlameRecovery=0;
        z.fs.ticket=false;
        s.calo.kitAttack=kja_calo::None;
    }
    const int hpLoss=z.lastHp-s.grant.hp;
    const bool hurt=s.grant.hp<z.lastHp;
    z.lastHp=s.grant.hp;
    const float units=kja_eai04_game::unitsPerMetre();
    float range=0.f, error=180.f;
    const bool able=!s.held && !s.frozen && !KJA_NpcHeld(e) &&
        !PM_InKnockDown(&ps) && ps.pm_type==PM_NORMAL;
    const bool standing=able && grounded(e);
    const bool airStrike=able && !standing && hkFistsScope(s,e) && hkFistsAir(e);
    const auto activeStrike=hkfists181::decode(s.calo.kitAttack);
    const auto strikeAim=activeStrike!=HkMove::none ? activeStrike : z.hkFists.pending;
    const bool aimingStrike=strikeAim!=HkMove::none;
    z.los={};
    if (liveTarget) {
        int traces=0;
        z.los=kja_blos_game::check(e,target,e->currentOrigin,traces);
        vec3_t delta;
        VectorSubtract(target->currentOrigin,e->currentOrigin,delta);
        range=VectorLength(delta)/units;
        const float face=kja_aid02::bearing_deg(delta[0],delta[1])-
            (aimingStrike ? hkfists181::command(strikeAim).targetBearing : 0.f);
        const bool live53=(k2.flags&kja_droidlive::On)&&kja_droidlive::family(s.grant.k2_defense)==kja_droidlive::Hk;
        const float turn=live53?kja_droidlive::profiles[kja_droidlive::Hk].turn:150.f;
        z.yaw=kja_aid02::turn_step(yaw,face,turn,dt);
        error=std::fabs(kja_aid02::wrap180(face-z.yaw));
        cmd->angles[YAW]=ANGLE2SHORT(z.yaw)-ps.delta_angles[YAW];
        z.hkLane.observe(now,target->currentOrigin[0]/units,target->currentOrigin[1]/units,z.los.visible);
        if (identified) z.hkTactics.motion.observe(now,
            {e->currentOrigin[0]/units,e->currentOrigin[1]/units},
            {target->currentOrigin[0]/units,target->currentOrigin[1]/units});
    }
    if (hurt || !standing || !z.los.visible || error>7.f || aimingStrike) z.hkClearSince=-1;
    else if (z.hkClearSince<0) z.hkClearSince=now;
    const bool settled=z.hkClearSince>=0 && now-z.hkClearSince>=hkreal148::aim_ms;
    const unsigned ready=identified && standing ? hkai147Ready(i,s) : 0;
    const bool hasRocket=(ready & hk147::rocket_ready)!=0;
    kja_calo::Host modelStatus{};
    const bool candidate = hkai148Read(i,s,modelStatus) && (modelStatus.ready&hkfists181::candidate);
    const bool telling=s.calo.kitAttack==kja_calo::Rocket;
    const bool rifleResume=z.hkResumePending && (kja_cb::kind(s.grant.right.weapon_class)==KJA_CB_BLASTER ||
        kja_cb::kind(s.grant.left.weapon_class)==KJA_CB_BLASTER);
    const bool bashEnabled=hkValue("kja_hk50ai02_close","1",0,1) && hkValue("kja_hk50ai02_bash","1",0,1);
    const int skill=g_spskill?g_spskill->integer:1;
    const int seats=skill<=0?hkValue("kja_hk50ai02_soft_seats","1",1,2):
        skill>=2?hkValue("kja_hk50ai02_hard_seats","2",1,2):hkValue("kja_hk50ai02_normal_seats","2",1,2);
    const bool deviceBusy=s.calo.kitAttack!=kja_calo::None || s.calo.kitWristPoseUntil>now || z.hkFlameRecovery>now;
    const bool bash=!candidate && KJA_Hk50BashAdapter && KJA_Hk50BashAdapter(e,range,
        huntertactics160::bashWindow(bashEnabled,standing&&identified,z.los.visible,deviceBusy,hurt),
        z.los.visible&&error<=7.f,!bashEnabled||!standing||hurt||deviceBusy,seats);
    if (bash) {
        z.haveGoal=false;
        z.hkMotion.travel=hk148::Travel::stay;
        z.fs.ticket=false;
        z.st.mode=kja_aid02::M_STANCE;
        z.hkPose=Clip::none;
        z.hkAnnounced=false;
        return true;
    }
    Move move=hk147::choose({standing&&identified,z.los.visible,error<=7.f,settled,false,hasRocket,range});
    const bool rocket=(s.calo.kitAttack==kja_calo::None || telling) &&
        (telling || (move==Move::rocket && (!rifleResume || hkCycle57Is(i,hkcycle57::State::burst)))) && hkai01RocketThink(s,e,
        z.los.visible && hk147::rocket_range(range) && error<=7.f && standing,hurt);
    const bool launched=s.calo.kitWristPoseUntil>now;
    const bool wristPose=hkai147WristPose(i,s) || launched;
    if (!rocket && move==Move::rocket) move=Move::gun;
    if (hurt && standing) {
        const bool liveReaction=(k2.flags&kja_droidlive::React)&&kja_droidlive::family(s.grant.k2_defense)==kja_droidlive::Hk;
        z.hkHitUntil=now+(liveReaction&&hpLoss>=std::max(4,s.grant.max_hp/8)?260:180);
    }
    const bool reacting=standing&&now<z.hkHitUntil;
    bool muzzleClear=false;
    if (identified && z.los.visible && error<=7.f) {
        vec3_t muzzle;
        CalcEntitySpot(e,SPOT_WEAPON,muzzle);
        trace_t shot{};
        gi.trace(&shot,muzzle,nullptr,nullptr,z.los.aim,e->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
        muzzleClear=!shot.startsolid && !shot.allsolid && (shot.fraction==1.f || shot.entityNum==targetNum);
    }
    kja_calo::Host host{};
    const bool fresh=identified && hkai148Read(i,s,host) && (host.ready&hkreal148::paired);
    const bool confirmed=fresh && (host.ready&hktactic181::targetStunned) &&
        kja_bhkitbeta::mountedFresh(host.qpc,kja::now(),kja::frequency()) &&
        hktactic181::sameTarget(targetId,targetGen,host.kitCueAck,host.cueAck);
    const uint32_t stunCue=confirmed && (host.ready&hktactic181::ownStun)?host.pullCue:0;
    const bool safe=fresh&&standing&&!reacting&&!rocket&&!launched&&z.los.visible&&error<=7.f;
    const bool strikeSafe=fresh&&(standing||airStrike)&&!hurt&&!reacting&&!rocket&&!launched&&
        z.los.visible&&(aimingStrike||error<=7.f);
    const bool wasRetreating=z.hkTactics.retreating;
    // The same cue can sustain its active leg. A stale or repeated cue cannot start a new one.
    const bool ownStun=hkreal148::newer(stunCue,z.hkRetreatCue) ||
        (stunCue && wasRetreating && stunCue==z.hkRetreatCue);
    const bool wasHeld=z.hkTactics.held;
    const bool idle=!rifleResume && s.calo.kitAttack==kja_calo::None && now>=z.hkFlameRecovery;
    const bool flameOk57=idle&&safe&&!aimingStrike&&(ready&hk147::flame_ready)&&hk147::flame_range(range);
    auto choice=z.hkTactics.decide({now,range,fresh&&(standing||airStrike),
        muzzleClear,settled,confirmed,
        flameOk57,
        idle&&strikeSafe&&(host.ready&hktactic181::strikeReady),
        idle&&safe&&!aimingStrike&&(ready&huntertactics160::stunReady),strikeSafe,ownStun});
    if (confirmed && !wasHeld) tacticEvent(s,z,"target_stunned",range,stunCue);
    // Step the cycle; in CLOSE flame a still target too; DISENGAGE holds the retreat out to the burst band.
    const bool cycle57=hkCycle57On() && identified;
    auto& cy=hkCycle57[i];
    if (cycle57) {
        const auto from=cy.state;
        const int was=cy.since;
        const bool newStun=stunCue && hkreal148::newer(stunCue,cy.cue);
        if (newStun) cy.cue=stunCue;
        hkcycle57::Why why{};
        if (cy.step(now,range,z.los.visible,standing,newStun,s.calo.kitAttack==kja_calo::Stun,why)) {
            char detail[96];
            Com_sprintf(detail,sizeof(detail),"from=%s reason=%s cue=%u ms=%d",hkcycle57::name(from),hkcycle57::name(why),stunCue,now-was);
            hkCycle57Event(s,z,cy,"state",range,detail);
        }
        if (cy.state==hkcycle57::State::close && choice==hktactic181::Move::gun && muzzleClear && !confirmed && settled &&
            flameOk57 && range>=hktactic181::flameEnterMin && range<=hktactic181::flameEnterMax && now>=z.hkTactics.flameAt)
            choice=hktactic181::Move::flame;
        if (cy.state==hkcycle57::State::disengage) {
            choice=hktactic181::Move::retreat;
            z.hkTactics.retreating=true;
        }
    }
    if (choice==hktactic181::Move::retreat && !wasRetreating) {
        z.hkResumePending=true;
        z.hkRetreatCue=stunCue;
        z.hkRetreatStart=range;
        z.haveGoal=false; z.hkLane={};
        tacticEvent(s,z,"retreat_start",range,z.hkRetreatCue);
    }
    const bool strike=punchThink(s,e,z,host,strikeSafe&&choice!=hktactic181::Move::retreat,
        choice==hktactic181::Move::strike,range,units);
    const bool stun=!strike && stunThink(s,i,z,safe&&muzzleClear&&!confirmed&&hktactic181::stunRange(range)&&
        (s.calo.kitAttack==kja_calo::Stun || choice==hktactic181::Move::stun));
    const bool flame=!strike&&!stun && flameThink(s,e,i,z,safe&&muzzleClear&&!confirmed&&hktactic181::flameReach(range)&&
        (choice==hktactic181::Move::flame||s.calo.kitAttack==kja_calo::Flame));
    // The utility's wrist blaster - tell, host pays 333, three right-hand pulses (hkrealtime148_peer).
    const bool bolt57=!strike&&!stun&&!flame && boltThink(s,i,z,safe&&muzzleClear&&!confirmed&&!s.calo.kitRocketUntil&&
        range>=hk147::bolt_min_m&&range<=hk147::bolt_max_m&&
        choice!=hktactic181::Move::retreat&&choice!=hktactic181::Move::strike&&
        !hkCycle57Is(i,hkcycle57::State::close)); // No wrist bolt in CLOSE
    hkBoltPulses(i,s,e);
    if (flame) move=Move::flame;
    if (bolt57) move=Move::hold;
    if (!standing || reacting || strike || stun) move=Move::hold;
    if (rocket || launched) move=Move::rocket;
    if (liveTarget && standing && z.los.visible) flameSweep(s,e,z,range);
    if (cycle57) { // CLOSE moves in on foot (no rifle); the burst logs its first rocket / bolt.
        const int mv=strike?1:stun?2:flame?3:0;
        if (cy.state==hkcycle57::State::close && mv && mv!=cy.lastMove)
            hkCycle57Event(s,z,cy,"close",range,mv==1?"move=strike":mv==2?"move=stun":"move=flame");
        if (mv) cy.lastMove=mv;
        if (cy.state==hkcycle57::State::burst) {
            if ((rocket||launched) && !cy.rocketFired) { cy.rocketFired=true; hkCycle57Event(s,z,cy,"burst",range,"fire=rocket"); }
            if (s.calo.kitAttack==kja_calo::Bolt && !cy.boltFired) { cy.boltFired=true; hkCycle57Event(s,z,cy,"burst",range,"fire=bolt"); }
        }
        if (cy.state==hkcycle57::State::close && move==Move::gun)
            move=z.los.visible && range>hktactic181::strikeReach+.15f ? Move::approach : Move::hold;
    }

    if (hurt) z.hkMotion.hit(now);
    bool exposed=false;
    if (liveTarget && z.los.visible) {
        vec3_t aim,toward;
        AngleVectors(target->client->ps.viewangles,aim,nullptr,nullptr);
        VectorSubtract(e->currentOrigin,target->currentOrigin,toward);
        if (VectorNormalize(toward)>0.f) exposed=DotProduct(aim,toward)>=.75f;
    }
    const bool retreat=choice==hktactic181::Move::retreat && !strike && !stun && !flame &&
        !rocket && !launched && !reacting;
    const bool live53=(k2.flags&kja_droidlive::On)&&kja_droidlive::family(s.grant.k2_defense)==kja_droidlive::Hk;
    if(live53&&(k2.flags&kja_droidlive::Move)&&s.calo.kitAttack==kja_calo::None&&
       z.hkGun.next>now+200&&z.los.visible)exposed=true;
    auto travelMode=hk148::travel(z.hkMotion,now,standing&&identified&&!reacting,
        move==Move::gun,move==Move::approach,move==Move::sidestep,exposed,z.haveGoal,range);
    if (retreat) {travelMode=hk148::Travel::back; move=Move::hold;}
    else if (travelMode==hk148::Travel::back) travelMode=hk148::Travel::stay;
    if (travelMode!=z.hkMotion.travel) z.haveGoal=false;
    z.hkMotion.travel=travelMode;
    const bool wantsLeg=travelMode!=hk148::Travel::stay;
    const char* reason="ready";
    float travel=0.f;
    if (z.haveGoal && !wantsLeg) z.haveGoal=false;
    if (wantsLeg && !z.haveGoal && z.hkLane.offer(now)) {
        z.haveGoal=choose_goal(e,i,travelMode,units,z.goal);
        if (z.haveGoal) {
            VectorCopy(e->currentOrigin,z.hkLegOrigin);
            z.hkLane.start(now,Distance(e->currentOrigin,z.goal)/units);
            reason="leg_start";
        } else {
            z.hkLane.failed(now);
            reason="no_supported_lane";
            if (retreat) {
                z.hkTactics.blocked();
                tacticEvent(s,z,"retreat_blocked",range,z.hkRetreatCue);
                hkcycle57::Why why57{};
                if (cycle57 && cy.blocked(now,why57)) hkCycle57Event(s,z,cy,"state",range,"from=DISENGAGE reason=blocked why=no_lane");
            }
        }
    }
    Clip clip=liveTarget ? Clip::aim : Clip::none;
    if (z.haveGoal) {
        vec3_t direction,ahead,landed;
        VectorSubtract(z.goal,e->currentOrigin,direction);
        direction[2]=0;
        const float remaining=VectorNormalize(direction)/units;
        travel=Distance(e->currentOrigin,z.hkLegOrigin)/units;
        VectorMA(e->currentOrigin,std::min(.32f,remaining)*units,direction,ahead);
        const bool stalled=remaining>=.15f && z.hkLane.stalled(now,remaining);
        if (remaining<.15f || stalled || !lane(e,ahead,landed)) {
            reason=remaining<.15f ? "arrived" : stalled ? "no_progress" : kja_eai04_game::lastWhy;
            if (remaining>=.15f) {
                z.hkLane.failed(now);
                if (retreat) {
                    z.hkTactics.blocked();
                    tacticEvent(s,z,"retreat_stalled",range,z.hkRetreatCue);
                    hkcycle57::Why why57{};
                    if (cycle57 && cy.blocked(now,why57)) hkCycle57Event(s,z,cy,"state",range,"from=DISENGAGE reason=blocked why=stalled");
                }
            }
            else {
                z.hkMotion.arrived(now,s.id);
                z.hkLane.attempts=0;
                z.hkLane.retry_at=now+hk147::check_ms;
            }
            z.haveGoal=false;
        } else {
            vec3_t angles={0,z.yaw,0},forward,right;
            AngleVectors(angles,forward,right,nullptr);
            VectorClear(ps.moveDir);
            const float metresPerSecond=travelMode==hk148::Travel::back ? 3.0f : 2.8f;
            ps.speed=int(KJA_StealthSpeed(e,metresPerSecond*units*KJA_NpcSpeedScale(e)));
            cmd->forwardmove=(signed char)(127.f*std::clamp(DotProduct(direction,forward),-1.f,1.f));
            cmd->rightmove=(signed char)(127.f*std::clamp(DotProduct(direction,right),-1.f,1.f));
            clip=travelMode==hk148::Travel::flank ? (cmd->rightmove<0 ? Clip::strafe_left : Clip::strafe_right) : Clip::none;
        }
    }
    if (wantsLeg && !z.haveGoal && !retreat) move=(z.los.visible && range<=hk147::rifle_max_m) ? Move::gun : Move::hold;
    if (cycle57 && cy.state==hkcycle57::State::close && move==Move::gun) move=Move::hold; // No rifle in CLOSE
    if (wristPose) clip=Clip::launcher;
    else if (reacting) clip=Clip::hit;
    else if (s.calo.kitAttack==kja_calo::Flame && z.hkFlameArmed>=0) clip=Clip::flamethrower;
    z.fs.ticket=false;
    if (liveTarget && z.los.visible) {
        vec3_t muzzle,direction,angles;
        CalcEntitySpot(e,SPOT_WEAPON,muzzle);
        VectorSubtract(z.los.aim,muzzle,direction);
        vectoangles(direction,angles);
        cmd->angles[PITCH]=ANGLE2SHORT(angles[PITCH])-ps.delta_angles[PITCH];
    }
    if (!retreat && move==Move::gun && settled && standing && identified && !reacting && z.los.visible &&
        (!live53||((k2.flags>>24)&255u)!=0)&&
        z.hkGun.ready(now) && weaponReady(e)) {
        float gap=1.f;
        const int limit=KJA_RangedAI02GlobalLimit();
        vec3_t muzzle,aim;
        CalcEntitySpot(e,SPOT_WEAPON,muzzle);
        VectorCopy(z.los.aim,aim);
        trace_t shot{};
        gi.trace(&shot,muzzle,nullptr,nullptr,aim,e->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
        if (fireHolders(targetNum,i)<2 && (!limit || KJA_RangedAI02GlobalUsed(i)<limit) &&
            !shot.startsolid && !shot.allsolid && (shot.fraction==1.f || shot.entityNum==targetNum) &&
            KJA_HeatNpcGate(e,false,&gap)) {
            vec3_t direction,angles;
            VectorSubtract(aim,muzzle,direction);
            vectoangles(direction,angles);
            cmd->angles[YAW]=ANGLE2SHORT(angles[YAW])-ps.delta_angles[YAW];
            cmd->buttons|=BUTTON_ATTACK;
            z.hkGun.arm(now,gap);
            z.fs.ticket=true;
            z.fs.target=targetNum;
            z.fs.since=now;
            z.hkResumeRange=range;
            if (cycle57 && cy.state==hkcycle57::State::burst && !cy.gunFired) { cy.gunFired=true; hkCycle57Event(s,z,cy,"burst",range,"fire=gun"); }
        }
    }
    z.st.mode=z.haveGoal ? kja_aid02::M_LEG : kja_aid02::M_STANCE;
    z.hkPose=standing ? clip : Clip::none;
    if (!z.hkAnnounced || z.hkDecision!=move || strcmp(reason,"ready")) {
        char blocker[24]; kja_blos_game::byName(z.los,blocker);
        gi.Printf("HKREALTIME148 decision tactics=HKTACTICS147 movement=HKMOBILE148 sim=%d host=%u id=%08x gen=%u ep=%u target=%08x target_gen=%u move=%s travel=%s reason=%s range=%.2f los=%d blocker=%s grounded=%d attempts=%d moved_m=%.2f ready=%x\n",
            now,k2.host_epoch,s.id,s.generation,s.epoch,targetId,targetGen,hk147::name(move),hk148::name(travelMode),reason,
            range,int(z.los.visible),blocker,int(standing),z.hkLane.attempts,travel,ready);
        z.hkAnnounced=true; z.hkDecision=move;
    }
    return true;
}
}
