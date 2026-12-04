// DROIDLIVE53. Included inside kja_aid02_game by unit 185.
namespace droidlive53 {
using namespace kja_droidlive;
#include "droidai53_wire_v001.h"
#include "droidai53_peer_v001.inl"

struct Motion {
    ai53::Brain ai;
    uint32_t generation=0, host=0, area=0;
    int nextThink=0, legEnd=0, nextBurst=0, nextBolt=0, aimAt=0, reactionEnd=0, hitAt=0;
    int lastHp=-1, target=-1, lastThink=-1;
    unsigned remaining=0, cosmetic=0, side=0, targetSeat=0;
    uint32_t id=0, epoch=0;
    bool hkReaction=false, burstLogged=false;
    int pulses[Ability]{};
    Act travel=Strafe;
    bool traveling=false;
    int commitUntil=0, closeAt=0, escapeUntil=0, closeRetry=0;
    float lastLegX=0.f, lastLegY=0.f;
    Act rangeLeg=Strafe;
    bool tactical=false;
    bool anim53=false, animPlanMove=false, hasBackpedal=false, hasFlinch=true; // DROIDANIM53
    int animHoldUntil=0, animHoldMs=1200, legLogAt=0, recoveryUntil=0;
    float animMinLeg=2.50f;
    Act animAction=Strafe;
    ai53::Decision animDecision=ai53::Decision::Hold;
    unsigned animScore=0;
    bool close53=false, closeAttempt=false, breakStarted=false; // DROIDCLOSE53
    int enterPulse=0, breakPulse=0;
};
Motion motion[KJA_NPC_SLOTS]{};
struct Budget {
    uint32_t id=0, generation=0;
    int nextRoll=0, nextClose=0; // DROIDCLOSE53: this budget survives native device handback.
};
Budget budgets[128]{};
uint32_t budgetHost=0, budgetArea=0;
int budgetClock=-1;

Budget* budget(const Slot& s, int now) {
    if (budgetHost!=k2.host_epoch || budgetArea!=k2.area_id || now<budgetClock) {
        for (auto& row : budgets) row={};
        budgetHost=k2.host_epoch;
        budgetArea=k2.area_id;
    }
    budgetClock=now;
    Budget* free=nullptr;
    for (auto& row : budgets) {
        if (row.id==s.id && row.generation==s.generation) return &row;
        if (!free && row.nextRoll<=now && row.nextClose<=now) free=&row; // DROIDCLOSE53
    }
    if (free) *free={s.id,s.generation,0};
    return free;
}

#include "droidai53_squad_v001.inl"

bool validTarget(gentity_t* e, gentity_t* t) {
    return t && t->inuse && t->client && t->health>0 &&
        KJA_CompOpponents(e,t) && KJA_StealthAllows(e,t);
}

gentity_t* attacker(gentity_t* e, const Slot& s) {
    const uint32_t wanted=s.grant.hp_drop_source;
    if (wanted==k2.player_id && validTarget(e,&g_entities[0])) return &g_entities[0];
    for (const auto& slot : slots)
        if (slot.id==wanted && slot.state==KJA_NPC_JA_ACTIVE && validTarget(e,slot.ent)) return slot.ent;
    return nullptr;
}

bool cosmeticBolt(gentity_t* e,float yaw,Motion& m) {
    vec3_t muzzle, end, direction, angles={0,yaw+miss_yaw(m.cosmetic+1)*180.f/float(M_PI),0};
    CalcEntitySpot(e,SPOT_WEAPON,muzzle);
    AngleVectors(angles,direction,nullptr,nullptr);
    direction[2]=.02f;
    VectorMA(muzzle,4.5f*kja_eai04_game::unitsPerMetre(),direction,end);
    trace_t path{};
    gi.trace(&path,muzzle,nullptr,nullptr,end,e->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
    if (path.startsolid || path.allsolid || path.fraction<1.f) return false;
    ++m.cosmetic;
    return true;
}

unsigned seatFor(gentity_t* target) {
    if (target==&g_entities[0]) return 1;
    const int n=slotIndex(target);
    return n>=0?unsigned(n)+2u:0u;
}

bool walk(gentity_t* e, usercmd_t* cmd, int i, const Profile& tune, Motion& m, Glue& z,
          const kja_aid02::Params& p, const kja_aid02::In& in, float distance, float units, float dt) {
    if (distance<.05f) return false;
    const float ux=in.tx/distance, uy=in.ty/distance;
    if (level.time>=m.nextThink || z.blocked) {
        m.nextThink=level.time+int(tune.tactics);
        if (z.blocked || level.time>=m.legEnd || !z.haveGoal) {
            const float nearRange=std::max(p.standoff_min_m+.30f,tune.range-tune.band);
            const float farRange=tune.range+tune.band;
            m.travel=!in.visible || distance>farRange ? Advance : distance<nearRange ? Retreat : Strafe;
            const float sign=(m.side++&1) ? -1.f : 1.f;
            const float radial=m.travel==Advance?1.f:m.travel==Retreat?-1.f:0.f;
            const float lateral=m.travel==Strafe?1.f:.45f;
            const float reach=std::max(.85f,p.move_mps*.9f);
            const vec3_t directions[]={
                {ux*radial-uy*sign*lateral,uy*radial+ux*sign*lateral,0},
                {ux*radial+uy*sign*lateral,uy*radial-ux*sign*lateral,0},
                {-uy*sign,ux*sign,0}, {uy*sign,-ux*sign,0}
            };
            z.haveGoal=false;
            bool lateralFallback=false;
            for (int k=0;k<4;++k) {
                vec3_t end, landed;
                VectorMA(e->currentOrigin,reach*units,directions[k],end);
                if (!kja_eai04_game::walkable(e,end,landed) ||
                    std::fabs(landed[2]-e->currentOrigin[2])>STEPSIZE+2.f) continue;
                bool shared=false;
                for (int n=0;n<int(KJA_NPC_SLOTS);++n) {
                    if (n!=i && liveGlue(n) && glue[n].haveGoal &&
                        DistanceSquared(landed,glue[n].goal)<units*units) { shared=true; break; }
                }
                if (shared) continue;
                VectorCopy(landed,z.goal);
                z.haveGoal=true;
                lateralFallback=k>=2;
                break;
            }
            if (lateralFallback) m.travel=Strafe;
            m.traveling=false;
            m.legEnd=level.time+int(tune.strafe);
            z.blocked=false;
        }
    }
    if (!z.haveGoal) return false;
    float mx=(z.goal[0]-e->currentOrigin[0])/units, my=(z.goal[1]-e->currentOrigin[1])/units;
    const float length=std::hypot(mx,my);
    if (length<.16f) {
        z.haveGoal=false;
        return false;
    }
    mx/=length;
    my/=length;
    const float step=p.move_mps*std::max(.05f,dt*.001f);
    const float floor=std::max(.9f,p.standoff_min_m);
    if (kja_dm01_game::clampMove(e,i,mx,my,step,floor,"DROIDLIVE53") && std::hypot(mx,my)<.01f) {
        z.blocked=true;
        return false;
    }
    vec3_t ahead, landed;
    VectorCopy(e->currentOrigin,ahead);
    ahead[0]+=mx*32.f; ahead[1]+=my*32.f;
    if (!kja_eai04_game::walkable(e,ahead,landed)) {
        z.blocked=true;
        return false;
    }
    const bool hover=family(slots[i].grant.k2_defense)==Hover;
    const float face=hover?kja_aid02::bearing_deg(in.tx,in.ty):kja_aid02::bearing_deg(mx,my);
    z.yaw=kja_aid02::turn_step(z.yaw,face,tune.turn*(hover?1.f:2.f),int(dt));
    vec3_t forward,right,angles={0,z.yaw,0},direction={mx,my,0};
    AngleVectors(angles,forward,right,nullptr);
    const float forwardDot=DotProduct(direction,forward);
    if (!hover && forwardDot<.93f) return true;
    e->client->ps.speed=int(KJA_StealthSpeed(e,p.move_mps*units*KJA_NpcSpeedScale(e)));
    cmd->forwardmove=static_cast<signed char>(hover?forwardDot*127.f:127.f);
    if (hover) cmd->rightmove=static_cast<signed char>(DotProduct(direction,right)*127.f);
    if (!m.traveling || level.time>=m.pulses[m.travel]+450) {
        m.pulses[m.travel]=level.time+220;
        if (!in.visible && m.travel==Advance && (k2.flags&kja_droid53::host_bit(kja_droid53::Hunt)))
            z.droid53_pulse[kja_droid53::Hunt]=level.time+350;
    }
    m.traveling=true;
    return true;
}


// DROIDTAC53. Movement and visual cadence only. Real trigger interval still uses the original budget below.
struct Tactics {
    Profile fire;
    float speed, legMin, legMax, close;
    bool movingFire;
};

Tactics tactics(unsigned liveFamily,unsigned chassis,uint32_t defense) {
    Tactics p{};
    switch (liveFamily) {
    case Mining:    p={{"mining",8,2,150,2,150,950,180,0,0},2.5f,1.5f,2.5f,2.5f,false}; break;
    case MiningTwo: p={{"mining_mk2",10,2.5f,155,3,150,1100,230,0,0},2.7f,1.8f,3,2.5f,false}; break;
    case Protocol:  p={{"protocol",8,2,145,2,210,1100,190,0,0},2.3f,1.2f,2,2.2f,false}; break;
    case Assassin:  p={{"assault",8,2,175,3,150,1050,180,0,0},3,1.5f,2.5f,2.5f,false}; break;
    case Utility:   p={{"utility",8,2,145,2,210,1100,190,0,0},2.3f,1.2f,2,2.2f,false}; break;
    case Sentry:    p={{"sentry",10,3,165,3,155,950,170,0,0},2.7f,1.4f,2.4f,2.4f,false}; break;
    case Hover:     p={{"probe",9,2.5f,195,2,140,800,120,0,0},3.2f,1.5f,3,2.3f,true}; break;
    case Tank:      p={{"heavy",14,4,115,1,230,1600,400,0,0},2,1.8f,3,2.7f,false}; break;
    }
    if (chassis==kja_enemy02::Spyder)
        p={{"spyder",7,2,185,3,145,850,140,0,0},3.1f,1.2f,2.2f,2.3f,false};
    if (chassis==kja_enemy02::War)
        p={{"war",11,3,150,4,155,1100,210,0,0},2.6f,1.8f,3,2.6f,false};
    const unsigned speed=(defense>>16)&31u, turn=(defense>>21)&31u;
    if (speed) p.speed=float(90+10*speed)*.01f;
    if (turn) p.fire.turn=float(75+5*turn);
    return p;
}

bool tacticalWalk(gentity_t* e,usercmd_t* cmd,int i,const Tactics& tune,Motion& m,Glue& z,
                  const kja_aid02::In& in,float distance,float units,int dt,Act action,
                  bool approach,float floor,bool closeBreak=false) { // DROIDCLOSE53
    const int now=level.time;
    if (distance<.05f) return false;
    const bool committed=m.anim53 || closeBreak;
    if(z.haveGoal && (z.blocked || now>=m.legEnd)){
        z.haveGoal=false;
        if(committed && !approach && !closeBreak){m.animPlanMove=false;return false;}
    }
    if (!z.haveGoal && now>=m.nextThink) {
        m.nextThink=now+280;
        z.blocked=false;
        const float ux=in.tx/distance, uy=in.ty/distance;
        const float side=(m.side&1)?-1.f:1.f;
        const float radial=action==Advance?1.f:action==Retreat?-1.f:0.f;
        const float maxLeg=m.anim53?std::max(tune.legMax,m.animMinLeg+.15f):tune.legMax;
        const float shortMin=m.anim53?m.animMinLeg:tune.legMin;
        const float reach=closeBreak?std::clamp(tune.fire.range-tune.fire.band-distance+.12f,shortMin,5.f):
            approach?std::clamp(distance-floor,m.close53?.12f:.30f,maxLeg):maxLeg;
        const float shortLeg=approach?reach:closeBreak?std::min(reach,std::max(shortMin,reach*.75f)):shortMin;
        const float along[]={radial,radial,radial,radial*.35f,radial*.35f,radial};
        const float lateral[]={side*.70f,-side*.70f,0.f,side,-side,side*.50f};
        float best=-1e9f;
        float dx=0,dy=0,length=0;
        for (unsigned n=0;n<6;++n) {
            const float mx=ux*along[n]-uy*lateral[n], my=uy*along[n]+ux*lateral[n];
            const float norm=std::hypot(mx,my);
            if (norm<.1f) continue;
            vec3_t end,landed,direction={mx/norm,my/norm,0};
            VectorMA(e->currentOrigin,(n<3?reach:shortLeg)*units,direction,end);
            if (!kja_eai04_game::walkable(e,end,landed) ||
                std::fabs(landed[2]-e->currentOrigin[2])>STEPSIZE+2.f) continue;
            bool shared=false;
            for (int j=0;j<int(KJA_NPC_SLOTS);++j) {
                if (j!=i && liveGlue(j) && glue[j].haveGoal &&
                    DistanceSquared(landed,glue[j].goal)<units*units) { shared=true; break; }
            }
            if (shared) continue;
            const float x=(landed[0]-e->currentOrigin[0])/units, y=(landed[1]-e->currentOrigin[1])/units;
            const float next=std::hypot(in.tx-x,in.ty-y);
            const float progress=radial*(distance-next);
            if (next<floor || (approach && progress<(m.close53?.06f:.12f)) ||
                (closeBreak && progress<.45f) || (action==Retreat && progress<-.05f)) continue;
            const float metres=std::hypot(x,y);
            const float minimum=m.close53 && approach?.10f:m.anim53 && !approach?m.animMinLeg:.23f;
            if (metres+.001f<minimum) continue;
            if(m.anim53 && !approach && !closeBreak && action==Advance && in.visible &&
                (distance-next<.15f || next<tune.fire.range-tune.fire.band)) continue;
            const float spacing=m.ai.enabled?ai53::spacing(i,landed,units):3.f;
            if (m.ai.enabled && spacing<.9f) continue;
            int traces=0;
            const bool clear=(!m.ai.enabled || in.visible) && kja_blos_game::check(e,e->enemy,landed,traces).visible;
            const float repeat=x*m.lastLegX+y*m.lastLegY;
            if (action==Strafe && m.travel==Strafe && repeat<-.90f*metres) continue;
            const float turn=std::fabs(kja_aid02::wrap180(kja_aid02::bearing_deg(x,y)-z.yaw));
            const float lateralAngle=std::fabs(ux*y-uy*x)/metres;
            const auto style=ai53::style(family(slots[i].grant.k2_defense),kja_enemy02::droid_family(slots[i].grant));
            const float tacticalScore=m.ai.enabled?ai53::positionScore(e,e->enemy,landed,units,next,distance,
                tune.fire.range-tune.fire.band,tune.fire.range+tune.fire.band,style,m.ai.role,action,
                now<m.ai.retreatUntil,in.visible,clear,lateralAngle,spacing):
                (clear?(in.visible?1.5f:3.f):0.f)+.6f*lateralAngle;
            const float score=tacticalScore+2.f*progress+1.35f*std::min(0.f,repeat/metres)-.004f*turn;
            if (score<=best) continue;
            best=score;
            dx=x; dy=y; length=metres;
            VectorCopy(landed,z.goal);
        }
        if (length>0.f) {
            z.haveGoal=true;
            m.travel=action;
            m.traveling=false;
            m.lastLegX=dx/length; m.lastLegY=dy/length;
            const float angle=std::fabs(kja_aid02::wrap180(kja_aid02::bearing_deg(dx,dy)-z.yaw));
            m.legEnd=now+std::clamp(int(length/tune.speed*1000.f+angle/tune.fire.turn*1000.f)+
                (committed?1050:300),650,committed?6500:3000);
            m.commitUntil=now+(m.anim53?m.animHoldMs:450);
            if(m.anim53 && !approach && now>=m.legLogAt){
                gi.Printf("DROIDANIM53 leg id=%08x kind=%s length_cm=%d min_cm=%d hold_ms=%d\n",slots[i].id,
                    closeBreak?"close_break":acts[action],int(length*100.f+.5f),int(m.animMinLeg*100.f+.5f),m.animHoldMs);
                m.legLogAt=now+450;
            }
            if (m.ai.enabled) m.ai.legScore=unsigned(std::clamp(int(std::lround(best+6.f)),0,15));
        } else if (m.ai.enabled && m.ai.decision!=ai53::Decision::Damaged) {
            m.ai.decision=ai53::Decision::Blocked;
            m.ai.score=0;
            if(m.anim53 && !approach && !closeBreak){
                m.animDecision=ai53::Decision::Hold;
                m.animPlanMove=false;
            }
        }
    }
    if (!z.haveGoal) return false;
    if (m.ai.enabled) m.ai.score=m.ai.legScore;
    float dx=(z.goal[0]-e->currentOrigin[0])/units,dy=(z.goal[1]-e->currentOrigin[1])/units;
    const float length=std::hypot(dx,dy);
    if (length<(m.close53 && approach?.07f:.16f)) {
        z.haveGoal=false;
        if(m.anim53 && !approach && !closeBreak)m.animPlanMove=false;
        m.nextThink=closeBreak?now:std::max(m.nextThink,m.commitUntil);
        return false;
    }
    dx/=length; dy/=length;
    const float step=std::min(length,tune.speed*std::max(.05f,dt*.001f));
    if (kja_dm01_game::clampMove(e,i,dx,dy,step,floor,"DROIDTAC53") && std::hypot(dx,dy)<.01f) {
        z.blocked=true;
        return false;
    }
    vec3_t direction={dx,dy,0},ahead,landed;
    VectorMA(e->currentOrigin,std::min(length*units,32.f),direction,ahead);
    if (!kja_eai04_game::walkable(e,ahead,landed)) {
        z.blocked=true;
        return false;
    }
    const bool hover=tune.movingFire && !m.anim53 && !closeBreak && !(m.close53 && approach);
    const float travelYaw=kja_aid02::bearing_deg(dx,dy);
    const float aimYaw=kja_aid02::bearing_deg(in.tx,in.ty);
    const bool reverse=m.anim53 && m.hasBackpedal && action==Retreat && !closeBreak &&
        in.visible && std::fabs(kja_aid02::wrap180(aimYaw-travelYaw))>=169.f;
    const float face=hover?aimYaw:travelYaw+(reverse?180.f:0.f);
    z.yaw=kja_aid02::turn_step(z.yaw,face,(closeBreak||m.close53&&approach)?
                            std::max(300.f,tune.fire.turn):tune.fire.turn,dt);
    vec3_t forward,right,angles={0,z.yaw,0};
    AngleVectors(angles,forward,right,nullptr);
    const float along=std::clamp(DotProduct(direction,forward),-1.f,1.f);
    const float required=m.anim53 || closeBreak?.995f:.93f;
    if (!hover && (reverse?-along:along)<required) return true;
    const float speed=m.anim53 && length<.6f?std::min(tune.speed,std::max(.65f,length*4.f)):tune.speed;
    e->client->ps.speed=int(KJA_StealthSpeed(e,speed*units*KJA_NpcSpeedScale(e)));
    cmd->forwardmove=static_cast<signed char>(hover?along*127.f:reverse?-127:127);
    if (hover) cmd->rightmove=static_cast<signed char>(std::clamp(DotProduct(direction,right),-1.f,1.f)*127.f);
    if (!m.traveling) {
        m.pulses[m.travel]=now+220;
        if (!in.visible && m.travel==Advance && (k2.flags&kja_droid53::host_bit(kja_droid53::Hunt)))
            z.droid53_pulse[kja_droid53::Hunt]=now+350;
    }
    m.traveling=true;
    return true;
}

#include "droidai53_turn_v001.inl"

bool command(gentity_t* e,usercmd_t* cmd,int i,Glue& z,const kja_aid02::Params& baseline,
             unsigned familyId,unsigned weaponGap,unsigned rangedBrain) {
    auto& s=slots[i];
    auto& m=motion[i];
    auto& ps=e->client->ps;
    const bool enhanced=ai53::enabled(s);
    const bool tactical=enhanced || ((s.grant.k2_defense&0x0c000000u)==0x08000000u && familyId!=Hk);
    const auto policy=tactical?tactics(familyId,kja_enemy02::droid_family(s.grant),s.grant.k2_defense):Tactics{};
    const auto& tune=tactical?policy.fire:profiles[familyId];
    const int now=level.time;
    auto* target=e->enemy;
    const bool sameLease=m.id==s.id && m.epoch==s.epoch &&
        (!enhanced || (m.generation==s.generation && m.host==k2.host_epoch && m.area==k2.area_id));
    const bool stale=m.lastThink<0 || now<m.lastThink || now-m.lastThink>250;
    if (!sameLease || !z.valid || stale) {
        const unsigned serial=sameLease?m.cosmetic:0;
        m={};
        m.id=s.id;
        m.epoch=s.epoch;
        m.generation=s.generation;
        m.host=k2.host_epoch;
        m.area=k2.area_id;
        m.cosmetic=serial;
        m.lastHp=s.grant.hp;
        m.side=s.id&1u;
        m.nextBurst=now+int(tune.aim)+int((s.id&3u)*40);
        z.haveGoal=false;
        z.blocked=false;
    }
    const int dt=z.haveYaw?std::clamp(now-z.lastThink,0,100):0;
    if (!z.haveYaw) z.yaw=ps.viewangles[YAW];
    z.haveYaw=z.valid=true;
    z.lastThink=m.lastThink=now;
    m.tactical=tactical;
    const auto anim=s.grant.k2_defense&0xffffu;
    m.anim53=enhanced && (anim&0x8000u) && ((anim>>7)&63u)>=20 && (anim&127u)>=40;
    m.hasBackpedal=(anim&0x4000u)!=0;
    m.hasFlinch=(anim&0x2000u)!=0;
    if(m.anim53){
        m.animHoldMs=int((anim>>7)&63u)*50;
        m.animMinLeg=float(anim&127u)*.05f;
    }
    m.close53=enhanced && (k2.flags&0x8000u);
    if (enhanced!=m.ai.enabled) {
        m.ai={};
        m.ai.enabled=enhanced;
        z.haveGoal=false;
    }
    const int loss=m.lastHp-s.grant.hp;
    m.lastHp=s.grant.hp;
    if(m.anim53 && loss>0){z.haveGoal=false;m.animHoldUntil=0;m.animPlanMove=false;m.nextThink=now;}
    if (loss>0 && (k2.flags&React) && now>=m.hitAt &&
        (!m.anim53 || (!s.held && !s.frozen && !PM_InKnockDown(&ps)))) {
        if (auto* src=attacker(e,s)) {
            if (src!=target) G_SetEnemy(e,src);
            target=src;
        }
        const bool heavy=loss>=std::max(4,s.grant.max_hp/8);
        const int hold=heavy?260:115;
        m.reactionEnd=now+hold;
        m.hitAt=now+(m.anim53?450:heavy?480:220); // DROIDANIM53: one bounded reaction per window.
        m.pulses[heavy?Stagger:Flinch]=now+200;
        if (heavy && (k2.flags&kja_droid53::host_bit(kja_droid53::Stagger)))
            z.droid53_pulse[kja_droid53::Stagger]=now+350;
        const int anim=heavy?BOTH_PAIN2:BOTH_PAIN1;
        NPC_SetAnim(e,SETANIM_TORSO,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
        if (ps.torsoAnim==anim) ps.torsoAnimTimer=std::min(ps.torsoAnimTimer,hold);
        if(m.anim53 && !m.hasFlinch && ps.groundEntityNum!=ENTITYNUM_NONE && !ps.pm_time && target){
            vec3_t away={e->currentOrigin[0]-target->currentOrigin[0],
                         e->currentOrigin[1]-target->currentOrigin[1],0.f};
            const float upm=kja_eai04_game::unitsPerMetre();
            if(VectorNormalize(away)>.01f){
                vec3_t end,landed;
                VectorMA(e->currentOrigin,.18f*upm,away,end);
                if(kja_eai04_game::walkable(e,end,landed) && std::fabs(landed[2]-e->currentOrigin[2])<=STEPSIZE+2.f){
                    ps.velocity[0]=away[0]*upm*1.2f;
                    ps.velocity[1]=away[1]*upm*1.2f;
                    ps.pm_time=std::max(ps.pm_time,110);
                    ps.pm_flags|=PMF_TIME_KNOCKBACK;
                }
            }
        }
    }
    const int newTarget=validTarget(e,target)?target->s.number:-1;
    if (newTarget!=m.target) {
        m.target=newTarget;
        if (enhanced) {
            ai53::yieldAttack(i,m.ai,now);
            m.ai={};
            m.ai.enabled=true;
        }
        if (tactical) {
            m.closeAt=m.escapeUntil=m.closeRetry=m.nextThink=0;
            m.closeAttempt=m.breakStarted=m.animPlanMove=false; // DROIDCLOSE53 / DROIDANIM53
            m.enterPulse=m.breakPulse=m.animHoldUntil=0;
            m.lastLegX=m.lastLegY=0.f;
            m.rangeLeg=Strafe;
        }
        m.remaining=0;
        m.aimAt=0;
        z.haveGoal=false;
    }
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    VectorClear(ps.moveDir);
    ps.speed=0;
    e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;
    z.settling=false;
    m.targetSeat=0;
    if (newTarget<0) {
        if (!enhanced) KJA_DroidGear53Aim(e,false,false);
        return true;
    }

    const float units=kja_eai04_game::unitsPerMetre();
    kja_aid02::In in{};
    in.tx=(target->currentOrigin[0]-e->currentOrigin[0])/units;
    in.ty=(target->currentOrigin[1]-e->currentOrigin[1])/units;
    float distance=std::hypot(in.tx,in.ty);
    float face=kja_aid02::bearing_deg(in.tx,in.ty);
    int traces=0;
    const auto los=kja_blos_game::check(e,target,e->currentOrigin,traces);
    in.visible=los.visible;
    if (in.visible) m.targetSeat=seatFor(target);
    const bool told=(k2.flags&Tell(unsigned(i)))!=0;
    if (z.fs.ticket && now-z.fs.since>=200) z.fs.ticket=false;

    const bool liveFire=(k2.flags&Fire)!=0;
    const bool firing=ps.weapon>WP_NONE;
    const bool suspended=told || now<m.reactionEnd || s.held || s.frozen || PM_InKnockDown(&ps);
    const bool move=(k2.flags&Move)!=0;
    bool damaged=false, travelAllowed=true;
    if (enhanced) {
        const auto style=ai53::style(familyId,kja_enemy02::droid_family(s.grant));
        damaged=ai53::prepare(e,target,i,m,z,policy,style,in,distance,face,units,loss,suspended,move,firing,liveFire,told);
    }
    bool retreat=false, closeBusy=false, approach=false, escape=false; // DROIDCLOSE53
    const bool movingFire=policy.movingFire && !m.anim53;
    float bashReach=0.f;
    Act action=Strafe;
    if (tactical) {
        const bool interrupted=suspended || !in.visible || damaged;
        const bool close=in.visible && distance<=policy.close;
        const bool facing=in.visible && std::fabs(kja_aid02::wrap180(face-z.yaw))<=22.f;
        if (m.escapeUntil && (distance>=tune.range-tune.band || now>=m.escapeUntil)) {
            if (m.travel==Retreat) z.haveGoal=false;
            if(m.close53){m.rangeLeg=Strafe;m.animHoldUntil=0;} // DROIDCLOSE53
            m.escapeUntil=0;
            m.closeRetry=now+1100;
        }
        const bool closer=m.ai.role==ai53::Role::Closer;
        if(m.close53){
            const bool hardInterrupt=!in.visible || damaged || now<m.reactionEnd || s.held || s.frozen || PM_InKnockDown(&ps);
            if(!hardInterrupt && !told && now>=m.recoveryUntil && close && closer && !m.closeAttempt && !m.escapeUntil &&
               !m.ai.strongEnd && m.targetSeat && m.ai.closeCandidate){
                if(auto* clock=budget(s,now);clock && now>=clock->nextClose){
                    clock->nextClose=now+8000;
                    m.closeAttempt=true;
                    m.ai.protectedBeat=true;
                    m.breakStarted=false;
                    m.closeAt=now;
                    m.enterPulse=now+500;
                    m.animHoldUntil=0;
                    m.animPlanMove=false;
                    z.haveGoal=false;
                    m.nextThink=now;
                    auto& lease=ai53::squads[m.ai.offeredTarget];
                    if(lease.owner==i)lease.until=std::max(lease.until,now+1750);
                }
            }
            const bool mayStart=m.closeAttempt && closer && close && now<m.closeAt+950;
            // Read the existing NPCMODES offer even after a ray's release/regrant.
            closeBusy=KJA_DroidTac53Close(e,distance,facing,hardInterrupt||told,mayStart,
                                         tune.range-tune.band,retreat,bashReach);
            approach=move && mayStart && !closeBusy && !hardInterrupt && !told &&
                bashReach>0.f && distance>bashReach && now<m.closeAt+725;
            const bool expired=m.closeAttempt && !closeBusy && (!close || !closer || now>=m.closeAt+1500);
            if(m.closeAttempt && hardInterrupt){
                m.closeAttempt=false;
                m.ai.protectedBeat=false;
                ai53::yieldAttack(i,m.ai,now);
            }
            if(!m.escapeUntil && (retreat || expired) && !hardInterrupt){
                m.closeAttempt=false;
                m.enterPulse=0;
                m.ai.protectedBeat=false;
                if(closer)ai53::yieldAttack(i,m.ai,now);
                m.escapeUntil=now+5000;
                z.haveGoal=false;
                m.nextThink=now;
            }
        }else{
            const bool mayStart=close && now>=m.escapeUntil && now>=m.closeRetry &&
                (!enhanced || (closer && !damaged));
            const bool lostToken=enhanced && !ai53::hasAttack(m.ai);
            closeBusy=KJA_DroidTac53Close(e,distance,facing,interrupted||lostToken,mayStart,
                                         tune.range-tune.band,retreat,bashReach);
            if (enhanced) {
                if (lostToken && m.ai.closeWasBusy && close && !suspended) retreat=true;
                m.ai.closeWasBusy=closeBusy;
            }
            if (!close || interrupted) m.closeAt=0;
            else if (!m.closeAt) m.closeAt=now;
            approach=move && mayStart && bashReach>0.f && now-m.closeAt<950 && !interrupted;
            if (!m.escapeUntil && (retreat || (move && mayStart && !closeBusy && !approach)))
                m.escapeUntil=now+4200;
        }
        escape=move && m.escapeUntil>now;
        if (closeBusy || suspended) {
            z.haveGoal=false;
            m.traveling=false;
        }
        if (escape) approach=false;
        const float nearBand=tune.range-tune.band, farBand=tune.range+tune.band;
        if (distance>farBand+.35f) m.rangeLeg=Advance;
        else if (distance<nearBand-.35f) m.rangeLeg=Retreat;
        else if ((m.rangeLeg==Advance && distance<farBand-.35f) ||
                 (m.rangeLeg==Retreat && distance>nearBand+.35f)) m.rangeLeg=Strafe;
        action=escape?Retreat:approach||!in.visible?Advance:m.rangeLeg;
        if (!m.anim53 && z.haveGoal && now>=m.commitUntil && m.travel!=action && (escape||approach||!in.visible)) { // DROIDANIM53
            z.haveGoal=false;
            m.nextThink=now;
        }
        if (escape && z.haveGoal && m.travel!=Retreat) {
            z.haveGoal=false;
            m.nextThink=now;
        }
    }
    if (enhanced) {
        if(m.close53 && (m.closeAttempt || closeBusy || escape)){
            m.ai.decision=ai53::Decision::Close;
            m.ai.score=14;
            travelAllowed=!suspended && (approach || (escape && in.visible));
        }else if(m.anim53 && !escape && !approach && !closeBusy)
            travelAllowed=ai53::committedMove(m,z,policy,in.visible,damaged,suspended || now<m.recoveryUntil,distance,action);
        else travelAllowed=ai53::chooseMove(m.ai,m,policy,in.visible,damaged,closeBusy,approach,escape,suspended,distance,action);
        if (!travelAllowed || (z.haveGoal && m.travel!=action && (damaged || !in.visible))) {
            z.haveGoal=false;
            m.traveling=false;
        }
    }
    const bool interrupt=told || now<m.reactionEnd || !in.visible ||
        (tactical && (closeBusy || m.closeAttempt || approach || escape ||
                       s.held || s.frozen || PM_InKnockDown(&ps))) || // DROIDCLOSE53
        (enhanced && (damaged || !ai53::hasAttack(m.ai) || m.ai.strongEnd));
    const bool inRange=distance<=tune.range+2.f*tune.band;
    if (interrupt || !inRange || !firing) {
        m.remaining=0;
        m.aimAt=0;
    }
    const auto featFire=!enhanced&&liveFire?KJA_DroidGear53Plan(e):DroidGearFire53{};
    const bool featAim=featFire.telling || featFire.rapid_at;
    const bool wantAim=!interrupt && inRange && firing &&
                (featAim || m.remaining || now+int(tune.aim)>=m.nextBurst);
    bool moved=false;
    const bool commit=tactical && z.haveGoal && !z.blocked && (m.anim53 || now<m.commitUntil);
    const bool preferMove=tactical && !featAim &&
        (commit || action!=Strafe || (movingFire && !m.remaining) || (m.anim53 && m.animPlanMove));
    if (travelAllowed && (!wantAim || preferMove) && !told && now>=m.reactionEnd && move) {
        if (!tactical) moved=walk(e,cmd,i,tune,m,z,baseline,in,distance,units,float(dt));
        else if (!closeBusy && !s.held && !s.frozen && !PM_InKnockDown(&ps) &&
                 (!approach || distance>bashReach)) {
            const float contactFloor=kja_eai05::ext_floor_m(kja_eai05::ext_unpack(s.grant.profile_id));
            const float floor=approach?std::max(.9f,std::min(contactFloor,bashReach-.08f)):
                std::min(distance,std::max(.9f,baseline.standoff_min_m));
            moved=tacticalWalk(e,cmd,i,policy,m,z,in,distance,units,dt,action,approach,floor,m.close53 && escape);
            if(m.close53 && escape && !m.breakStarted && (cmd->forwardmove || cmd->rightmove)){
                m.breakStarted=true;
                m.breakPulse=now+500;
            }
        }
    }
    const bool aiming=wantAim && (!tactical || !moved || movingFire);
    if (tactical && moved && !movingFire) { m.aimAt=0; m.remaining=0; }
    if (!moved) {
        m.traveling=false;
        z.yaw=kja_aid02::turn_step(z.yaw,face,m.closeAttempt?std::max(300.f,tune.turn):tune.turn,dt);
    }
    float cmdYaw=z.yaw;
    if (enhanced && m.ai.strongEnd) {
        auto& b=m.ai;
        z.settling=true;
        const int limit=KJA_RangedAI02GlobalLimit();
        const bool seat=fireHolders(target->s.number,i)<2 && KJA_BrainCommittedOn(target->s.number)<4 &&
            (!limit || KJA_RangedAI02GlobalUsed(i)<limit);
        if (b.pressed && !seat) {
            if(m.anim53)b.pressed=false; // DROIDANIM53: wait for the original shot, with the tell intact.
            else {
                ai53::clearAttack(b,now);
                m.nextBurst=now+480;
                ai53::yieldAttack(i,b,now);
            }
        } else if (b.pressed) {
            b.mode=b.strongMode;
            ai53::shotAim(e,cmd,los,cmdYaw);
            if(m.anim53 && !b.strongMode && weaponReady(e))cmd->buttons|=BUTTON_ATTACK;
        } else if (b.strongMode || (s.grant.k2_defense&kja_droidai53::CueReady)) {
            const auto pct=(k2.flags>>24)&255u;
            auto* rate=pct?budget(s,now):nullptr;
            float heatGap=1.f;
            if (rate && now>=rate->nextRoll && seat && weaponReady(e) &&
                std::fabs(kja_aid02::wrap180(face-z.yaw))<=12.f &&
                KJA_HeatNpcGate(e,rangedBrain==kja_eai05::RB_HEAVY,&heatGap)) {
                const unsigned gap=unsigned(float(weaponGap)*std::max(1.f,heatGap)+.5f);
                b.rollGap=int(roll_interval(baseline.base.cooldown_ms,baseline.base.burst,gap,pct));
                b.pressed=true;
                b.mode=b.strongMode;
                ai53::shotAim(e,cmd,los,cmdYaw);
                cmd->buttons|=BUTTON_ATTACK;
                if (!b.strongMode) KJA_HeatNpcShot(e);
            }
        }
    }
    bool featAligned=false, featReady=false;
    if (aiming) {
        if (!tactical || !movingFire || !moved) z.haveGoal=false; // DROIDANIM53
        const bool aligned=std::fabs(kja_aid02::wrap180(face-z.yaw))<=12.f;
        z.settling=aligned && !m.remaining;
        featAligned=!enhanced && liveFire && aligned;
        if (!aligned) m.aimAt=0;
        else if (!m.aimAt) m.aimAt=now+int(tune.aim);
        const bool rapid=featFire.rapid_at && now>=featFire.rapid_at;
        const bool ordinary=!featAim && now>=m.nextBurst && now>=m.nextBolt;
        if (aligned && now>=m.aimAt && (ordinary || rapid || featFire.telling)) {
            const auto pct=(k2.flags>>24)&255u;
            auto* rate=pct?budget(s,now):nullptr;
            const bool couldRoll=rate && (now>=rate->nextRoll || rapid || featFire.telling);
            const int limit=KJA_RangedAI02GlobalLimit();
            const bool seat=fireHolders(target->s.number,i)<2 && KJA_BrainCommittedOn(target->s.number)<4 &&
                (!limit || KJA_RangedAI02GlobalUsed(i)<limit);
            float heatGap=1.f;
            const bool real=couldRoll && seat && weaponReady(e) &&
                KJA_HeatNpcGate(e,rangedBrain==kja_eai05::RB_HEAVY,&heatGap);
            if (enhanced && liveFire && real && !moved && !m.remaining && distance>policy.close+.5f &&
                now>=m.ai.strongAt && m.ai.offeredTarget>0 &&
                (m.anim53 ? std::hypot(ps.velocity[0],ps.velocity[1])<.20f*units :
                    ai53::squads[m.ai.offeredTarget].until>=now+1450) &&
                !(s.grant.k2_defense&kja_droidai53::CueReady)) {
                auto& b=m.ai;
                b.strongMode=m.anim53 && !b.plantedDone?kja_blaster::Normal:
                    ai53::strongMode(s,distance,KJA_DroidGear53SniperMinCm(e)); // DROIDANIM53
                b.strongAt=now+ai53::style(familyId,kja_enemy02::droid_family(s.grant)).strongEvery+
                    ai53::jitter(s.id,unsigned(now),651);
                auto& lease=ai53::squads[b.offeredTarget];
                if(m.anim53 && lease.owner==i){
                    b.protectedBeat=true;
                    b.strongEnd=now+2750;
                    lease.until=std::max(lease.until,b.strongEnd+100);
                }else b.strongEnd=std::min(now+2050,lease.until);
                b.decision=b.strongMode?ai53::Decision::NativeCue:ai53::Decision::Cue;
                b.score=14;
                z.haveGoal=false;
                cmd->angles[YAW]=ANGLE2SHORT(cmdYaw)-ps.delta_angles[YAW];
                return true;
            }
            featReady=real;
            if (real) {
                vec3_t muzzle,aim,dir,angles;
                CalcEntitySpot(e,SPOT_WEAPON,muzzle);
                VectorSet(aim,los.aim[0],los.aim[1],los.aim[2]);
                VectorSubtract(aim,muzzle,dir);
                vectoangles(dir,angles);
                cmdYaw=angles[YAW];
                cmd->angles[PITCH]=ANGLE2SHORT(angles[PITCH])-ps.delta_angles[PITCH];
                if (!featFire.telling) {
                    cmd->buttons|=BUTTON_ATTACK;
                    if (enhanced) m.ai.mode=kja_blaster::Rapid;
                    KJA_HeatNpcShot(e);
                    const unsigned effectiveGap=unsigned(float(weaponGap)*std::max(1.f,heatGap)+.5f);
                    const int next=now+int(roll_interval(baseline.base.cooldown_ms,baseline.base.burst,effectiveGap,pct));
                    rate->nextRoll=std::max(rate->nextRoll,next);
                }
                z.fs.ticket=true;
                z.fs.target=target->s.number;
                z.fs.since=now;
            }
            if (ordinary || (rapid && real)) {
                if (!m.remaining) {
                    m.remaining=rapid?1u:liveFire?tune.burst:1u;
                    m.burstLogged=false;
                }
                const bool fired=real||(!rapid&&liveFire&&cosmeticBolt(e,z.yaw,m));
                // DROIDANIM53: the existing burst pulse reports each burst
                // without replacing the held ordinary decision for one frame.
                if (enhanced && fired && !m.anim53) {
                    m.ai.decision=ai53::Decision::Burst;
                    m.ai.score=11;
                }
                if (fired&&!m.burstLogged) {
                    m.pulses[Burst]=now+220;
                    m.burstLogged=true;
                    if (k2.flags&kja_droid53::host_bit(kja_droid53::Burst))
                        z.droid53_pulse[kja_droid53::Burst]=now+350;
                }
                m.nextBolt=now+int(tune.gap);
                if (!--m.remaining) {
                    m.nextBurst=now+int(liveFire?tune.refire:std::max(weaponGap,350u));
                    if (!liveFire && rate) m.nextBurst=std::max(m.nextBurst,rate->nextRoll);
                    m.aimAt=0;
                    if (enhanced) ai53::yieldAttack(i,m.ai,now);
                }
            }
        }
    }
    if (!enhanced) KJA_DroidGear53Aim(e,featAligned,featReady);
    cmd->angles[YAW]=ANGLE2SHORT(cmdYaw)-ps.delta_angles[YAW];
    return true;
}

bool hkEnabled(const Slot& s) {
    return (k2.flags&On) && family(s.grant.k2_defense)==Hk;
}

void hkObserve(gentity_t* e,const usercmd_t* cmd,int i,Glue& z) {
    const auto& s=slots[i];
    if (!hkEnabled(s)) return;
    auto& m=motion[i];
    const int now=level.time;
    if (m.id!=s.id || m.epoch!=s.epoch || now<m.lastThink || now-m.lastThink>250) {
        const unsigned serial=m.id==s.id&&m.epoch==s.epoch?m.cosmetic:0;
        m={};
        m.id=s.id;
        m.epoch=s.epoch;
        m.cosmetic=serial;
        m.lastHp=s.grant.hp;
    }
    m.lastThink=now;
    const int loss=m.lastHp-s.grant.hp;
    m.lastHp=s.grant.hp;
    if ((k2.flags&React)&&loss>0&&!s.held&&!s.frozen) {
        if (auto* source=attacker(e,s)) {
            if (source!=e->enemy) {
                G_SetEnemy(e,source);
                m.remaining=0;
                m.targetSeat=0;
                if(now<z.hkHitUntil&&!m.hkReaction)
                    m.pulses[loss>=std::max(4,s.grant.max_hp/8)?Stagger:Flinch]=now+220;
                m.hkReaction=now<z.hkHitUntil;
                return; // The existing HK turn and LOS step sees this attacker on the next think.
            }
        }
    }
    const bool hostile=validTarget(e,e->enemy);
    m.targetSeat=hostile&&z.los.visible?seatFor(e->enemy):0;
    const bool reaction=now<z.hkHitUntil;
    if ((k2.flags&React) && reaction && !m.hkReaction && loss>0)
        m.pulses[loss>=std::max(4,s.grant.max_hp/8)?Stagger:Flinch]=now+220;
    m.hkReaction=reaction;
    const bool moving=cmd->forwardmove||cmd->rightmove;
    if ((k2.flags&Move) && moving) {
        const auto travel=z.hkMotion.travel==hk148::Travel::back?Retreat:
            z.hkMotion.travel==hk148::Travel::close?Advance:Strafe;
        if (!m.traveling||m.travel!=travel) m.pulses[travel]=now+220;
        m.travel=travel;
    }
    m.traveling=moving;
    const bool busy=s.calo.kitAttack!=kja_calo::None || reaction || s.held || s.frozen ||
        PM_InKnockDown(&e->client->ps) || !hostile || !z.los.visible;
    if (!(k2.flags&Fire) || busy) m.remaining=0;
    else if (m.remaining && now>=m.nextBolt) {
        cosmeticBolt(e,z.yaw,m);
        --m.remaining;
        m.nextBolt=now+int(profiles[Hk].gap);
    }
}

void hkShot(int i) {
    const auto& s=slots[i];
    if (!hkEnabled(s) || !(k2.flags&Fire)) return;
    auto& m=motion[i];
    if (m.id!=s.id || m.epoch!=s.epoch || level.time<m.nextBurst) return;
    const auto& p=profiles[Hk];
    m.pulses[Burst]=level.time+220;
    m.remaining=p.burst-1u;
    m.nextBolt=level.time+int(p.gap);
    m.nextBurst=level.time+int(p.refire);
}

uint32_t snapshot(int i) {
    const auto& s=slots[i];
    const auto& m=motion[i];
    if (!(k2.flags&On) || !liveGlue(i) || !family(s.grant.k2_defense) ||
        m.id!=s.id || m.epoch!=s.epoch || m.lastThink!=glue[i].lastThink) return 0;
    unsigned pulses=0;
    for (unsigned n=0;n<Ability;++n)
        if (level.time<m.pulses[n]) pulses|=1u<<n;
    // DROIDCLOSE53: preserve the low seat nibble and tactical flag.
    static_assert(KJA_NPC_SLOTS+1<=15,"DROIDCLOSE53 target seat packing");
    const unsigned close=m.close53?(64u|(level.time<m.enterPulse?16u:0u)|(level.time<m.breakPulse?32u:0u)):0u;
    return status(m.cosmetic,pulses|(m.targetSeat?Visible:0u),m.targetSeat|close|(m.tactical?128u:0u));
}
}
