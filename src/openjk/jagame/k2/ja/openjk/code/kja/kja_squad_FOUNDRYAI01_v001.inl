// JA glue for kja_squad_FOUNDRYAI01_v001.h. Included ONCE by
// kja_npc_ENEMY01_v002_STEALTH01_v005.cpp after the AIDROID02 include, so it uses that translation unit's slots, metres, dbg.
// live, trooperHidden and kja_eai04_game::walkable. Runs from KJA_NpcTrooperCmd for a HOSTILE ENEMY02 grant that
// AIDROID02/ENEMYAI04 did not take (no Tactics flag) and that is not an ENEMYAI05 turret (grant flag 0x00400000), i.e. the
// cvars: kja_squadai 1, kja_squadai_log 1, kja_squadai_skill -1 (= g_spskill; 0..3 forces a tier).
// Logs ("FOUNDRYAI01 " prefix): active (once per grant), plan (<= 1 per 750 ms per slot), power, blocked (1st/10th/100th).
// status (every 5 s per slot).

#include "kja_squad_FOUNDRYAI01_v001.h"
int KJA_RangedAI02OtherMovers(int,int);
bool KJA_Ranged53ActiveClaims(gentity_t*, const vec3_t);
namespace kja_fai01_game {
struct Glue {
    kja_fai01::State st;vec3_t goal{},peek{};bool haveGoal=false,havePeek=false,announced=false,blocked=false;
    vec3_t last{};bool haveLast=false;float moved=0.f;int statusAt=0,planLogAt=0,lastThink=-1;
};
Glue glue[KJA_NPC_SLOTS];
cvar_t *enabled=nullptr,*logging=nullptr,*forceSkill=nullptr;
constexpr uint32_t TurretFlag=0x00400000u; // kja_eai05::Stationary (protocol/kja_brain_ENEMYAI05_v002.h:69)
float upm(){return metres>1.f?metres:KJA_DEFAULT_UNITS_PER_METRE;}
int skill(){const int f=forceSkill?forceSkill->integer:-1;return f>=0?f:(g_spskill?g_spskill->integer:1);}
bool controlled(int i){
    if(i<0||i>=int(KJA_NPC_SLOTS))return false;const Slot& s=slots[i];
    return s.state==KJA_NPC_JA_ACTIVE&&live(s)&&kja_enemy02::valid(s.grant)&&!kja_companion::ally(s.grant)
        &&!kja_eai04::active(s.grant.flags)&&!(s.grant.flags&TurretFlag);
}
void eyeOf(gentity_t* e,vec3_t out){VectorCopy(e->currentOrigin,out);out[2]+=e->client?float(e->client->ps.viewheight):32.f;}
bool clear(const vec3_t a,const vec3_t b,int skip,int target){trace_t t;gi.trace(&t,a,nullptr,nullptr,b,skip,MASK_SOLID,G2_NOCOLLIDE,0);
    return !t.startsolid&&!t.allsolid&&(t.fraction>=1.f||t.entityNum==target);}
// Hull path from the NPC to 'to' lifted by one stair step, with floor samples every 1.5 m (no walking off a pier).
bool path(gentity_t* e,const vec3_t to,vec3_t landed){
    vec3_t a,b;VectorCopy(e->currentOrigin,a);VectorCopy(to,b);a[2]+=STEPSIZE;b[2]=e->currentOrigin[2]+STEPSIZE;
    trace_t t;gi.trace(&t,a,e->mins,e->maxs,b,e->s.number,e->clipmask,G2_NOCOLLIDE,0);
    if(t.startsolid||t.allsolid||t.fraction<1.f)return false;
    const float L=Distance(a,b),stepLen=1.5f*upm();const int n=L>stepLen?int(L/stepLen):0;
    for(int k=1;k<=n+1&&k<=8;++k){const float f=k>n?1.f:float(k)*stepLen/L;vec3_t p,dn;
        for(int c=0;c<3;++c)p[c]=a[c]+(b[c]-a[c])*f;VectorCopy(p,dn);dn[2]-=2*STEPSIZE+40;
        gi.trace(&t,p,e->mins,e->maxs,dn,e->s.number,e->clipmask,G2_NOCOLLIDE,0);
        if(t.startsolid||t.allsolid||t.fraction>=1.f||t.plane.normal[2]<.7f)return false;
        if(k>n||k==8){VectorCopy(t.endpos,landed);landed[2]+=1;}}
    return true;
}
struct Pt { kja_fai01::Cand c;vec3_t at{},peek{};bool havePeek=false; };
void measure(gentity_t* e,Pt& p,const vec3_t want){
    const float m=upm();gentity_t* t=e->enemy;vec3_t landed;
    p.c.ok=path(e,want,landed);if(!p.c.ok)return;VectorCopy(landed,p.at);
    p.c.x=(landed[0]-e->currentOrigin[0])/m;p.c.y=(landed[1]-e->currentOrigin[1])/m;
    vec3_t te,chest,eye;eyeOf(t,te);VectorCopy(landed,chest);chest[2]+=36.f;VectorCopy(landed,eye);eye[2]+=float(e->client->ps.viewheight);
    p.c.hidden=!clear(te,chest,t->s.number,e->s.number);
    p.c.visible=clear(eye,te,e->s.number,t->s.number);
    if(p.c.hidden){vec3_t dir;VectorSubtract(t->currentOrigin,landed,dir);dir[2]=0;VectorNormalize(dir);
        const float side[4]={1.2f,-1.2f,2.f,-2.f};
        for(float sd:side){vec3_t q;VectorCopy(landed,q);q[0]+=-dir[1]*sd*m;q[1]+=dir[0]*sd*m;
            trace_t w;vec3_t a2,b2;VectorCopy(landed,a2);VectorCopy(q,b2);a2[2]+=STEPSIZE;b2[2]+=STEPSIZE;
            gi.trace(&w,a2,e->mins,e->maxs,b2,e->s.number,e->clipmask,G2_NOCOLLIDE,0);if(w.startsolid||w.allsolid||w.fraction<1.f)continue;
            vec3_t qe;VectorCopy(q,qe);qe[2]+=float(e->client->ps.viewheight);
            if(clear(qe,te,e->s.number,t->s.number)){VectorCopy(q,p.peek);p.havePeek=true;p.c.peek=true;break;}}}
}
// Search the tactical points for one kind; true = goal set.
bool plan(gentity_t* e,int i,int kind,const kja_fai01::Ctx& ctx,const kja_fai01::Band& band){
    Glue& z=glue[i];const float m=upm();gentity_t* t=e->enemy;
    Pt best;float bestS=-1e8f;int tested=0;
    auto consider=[&](const vec3_t want){Pt p;measure(e,p,want);++tested;
        if(p.c.ok&&KJA_Ranged53ActiveClaims(e,p.at))return; // Do not walk onto an incoming allied feature reservation
        const float s=kja_fai01::score(kind,p.c,ctx);if(s>bestS){bestS=s;best=p;}};
    const bool aroundTarget=kind==kja_fai01::K_FLANK||kind==kja_fai01::K_ADVANCE||kind==kja_fai01::K_RETREAT||kind==kja_fai01::K_FALLBACK;
    if(aroundTarget){const float R=(kind==kja_fai01::K_FALLBACK?band.range_m+4.f:band.range_m)*m;
        for(int j=0;j<16;++j){const float a=j*float(M_PI)/8.f;vec3_t w={t->currentOrigin[0]+cosf(a)*R,t->currentOrigin[1]+sinf(a)*R,e->currentOrigin[2]};
            if(Distance(w,e->currentOrigin)>16.f*m)continue;consider(w);}}
    if(!aroundTarget||kind==kja_fai01::K_ADVANCE||kind==kja_fai01::K_RETREAT){const float radii[3]={2.5f,4.5f,6.5f};
        for(float r:radii)for(int j=0;j<12;++j){const float a=j*float(M_PI)/6.f;
            vec3_t w={e->currentOrigin[0]+cosf(a)*r*m,e->currentOrigin[1]+sinf(a)*r*m,e->currentOrigin[2]};consider(w);}}
    const bool found=bestS>-1e7f&&best.c.ok;
    if(found){VectorCopy(best.at,z.goal);z.haveGoal=true;z.havePeek=best.havePeek;if(best.havePeek)VectorCopy(best.peek,z.peek);}
    else{z.haveGoal=false;z.havePeek=false;}
    kja_fai01::planned(z.st,level.time,kind,found,found?Distance(e->currentOrigin,best.at)/m:0.f);
    if(logging&&logging->integer&&level.time>=z.planLogAt){z.planLogAt=level.time+750;
        gi.Printf("FOUNDRYAI01 plan slot=%d id=%08x kind=%s found=%d goal_m=%.1f hidden=%d peek=%d visible=%d score=%.1f tested=%d\n",i,slots[i].id,
            kja_fai01::kind_name(kind),int(found),found?Distance(e->currentOrigin,best.at)/m:0.f,int(found&&best.c.hidden),int(found&&best.c.peek),
            int(found&&best.c.visible),found?bestS:0.f,tested);}
    return found;
}
bool steer(gentity_t* e,usercmd_t* cmd,float mx,float my,float speed){
    vec3_t forward,right,ang={0,e->client->ps.viewangles[YAW],0};AngleVectors(ang,forward,right,nullptr);
    const float base=atan2f(my,mx);const float offs[5]={0.f,.61f,-.61f,1.22f,-1.22f};
    for(float o:offs){const float a=base+o;const vec3_t dir={cosf(a),sinf(a),0};vec3_t next,landed;VectorCopy(e->currentOrigin,next);
        next[0]+=dir[0]*32.f;next[1]+=dir[1]*32.f;if(!kja_eai04_game::walkable(e,next,landed))continue;
        VectorClear(e->client->ps.moveDir);
        const float run=float(e->NPC->stats.runSpeed>0?e->NPC->stats.runSpeed:150),walk=float(e->NPC->stats.walkSpeed>0?e->NPC->stats.walkSpeed:run*.45f);
        const float want=(speed>=.99f?run:walk>run*speed?run*speed:walk)*KJA_NpcSpeedScale(e);
        e->client->ps.speed=int(KJA_StealthSpeed(e,want));
        cmd->forwardmove=(signed char)(DotProduct(dir,forward)*127.f);cmd->rightmove=(signed char)(DotProduct(dir,right)*127.f);return true;}
    return false;
}
}
int KJA_RangedAI02FoundryMovers(int target,int self){
    using namespace kja_fai01_game;
    if(!enabled||!enabled->integer)return 0;
    int count=0;
    for(int i=0;i<int(KJA_NPC_SLOTS);++i){
        if(i==self||!controlled(i)||!slots[i].ent->enemy||
            slots[i].ent->enemy->s.number!=target||slots[i].held||slots[i].frozen)continue;
        const auto& o=glue[i];
        if(o.st.id==slots[i].id&&o.st.epoch==slots[i].epoch&&
            o.lastThink>=0&&level.time>=o.lastThink&&level.time-o.lastThink<=250&&
            kja_fai01::moving(o.st.phase)&&o.st.goal)++count;
    }
    return count;
}
namespace kja_fai01_game {
bool command(gentity_t* e,usercmd_t* cmd,int i){
    if(!enabled){enabled=gi.cvar("kja_squadai","1",0);logging=gi.cvar("kja_squadai_log","1",0);forceSkill=gi.cvar("kja_squadai_skill","-1",0);}
    if(!enabled->integer||!cmd||!controlled(i)||!e->enemy||!e->enemy->client)return false;
    Slot& s=slots[i];Glue& z=glue[i];const float m=upm();gentity_t* t=e->enemy;
    if(z.st.id!=s.id||z.st.epoch!=s.epoch){z=Glue{};z.st.id=s.id;z.st.epoch=s.epoch;}
    z.lastThink=level.time;
    const int role=kja_fai01::role_for(kja_enemy02::profile(s.grant).simulation);
    const kja_fai01::Tier tier=kja_fai01::tier(skill());const kja_fai01::Band band=kja_fai01::band_for(role);
    const bool logOn=logging&&logging->integer;
    if(!z.announced){z.announced=true;z.statusAt=level.time+5000;
        if(logOn)gi.Printf("FOUNDRYAI01 active slot=%d id=%08x role=%s range=%.0f band=%.1f tier=%d movers=%d power_cd_ms=%d\n",i,s.id,
            kja_fai01::role_name(role),band.range_m,band.band_m,kja_fai01::clampi(skill(),0,3),tier.movers,tier.power_cd_ms);}
    kja_fai01::In in;in.now=level.time;in.tx=(t->currentOrigin[0]-e->currentOrigin[0])/m;in.ty=(t->currentOrigin[1]-e->currentOrigin[1])/m;
    in.visible=!trooperHidden(e,e->currentOrigin);in.hp=s.grant.hp;in.max_hp=s.grant.max_hp;
    in.target_saber=t->client->ps.weapon==WP_SABER&&t->client->ps.SaberActive();
    kja_fai01::Ctx ctx;ctx.tx=in.tx;ctx.ty=in.ty;ctx.band=band;int squad=1;
    for(int j=0;j<int(KJA_NPC_SLOTS);++j){if(j==i||!controlled(j)||slots[j].ent->enemy!=t)continue;++squad;
        const Glue& o=glue[j];if(kja_fai01::moving(o.st.phase)&&o.st.goal)++in.movers;if(o.st.power_until>level.time)++in.power_busy;
        if(ctx.nmates<8){ctx.mates[ctx.nmates].x=(slots[j].ent->currentOrigin[0]-e->currentOrigin[0])/m;
            ctx.mates[ctx.nmates].y=(slots[j].ent->currentOrigin[1]-e->currentOrigin[1])/m;++ctx.nmates;}}
    in.movers+=KJA_RangedAI02OtherMovers(t->s.number,i);
    in.squad=squad;
    if(z.haveGoal&&z.st.goal){in.goal=true;in.gx=(z.goal[0]-e->currentOrigin[0])/m;in.gy=(z.goal[1]-e->currentOrigin[1])/m;}
    if(z.havePeek){in.peek=true;in.px=(z.peek[0]-e->currentOrigin[0])/m;in.py=(z.peek[1]-e->currentOrigin[1])/m;}
    in.blocked=z.blocked;z.blocked=false;
    in.r1=Q_flrand(0.f,1.f);in.r2=Q_flrand(0.f,1.f);in.r3=Q_flrand(0.f,1.f);
    if(z.haveLast){const float step=Distance(e->currentOrigin,z.last)/m;if(step<2.f)z.moved+=step;}VectorCopy(e->currentOrigin,z.last);z.haveLast=true;
    kja_fai01::Out o=kja_fai01::step(tier,band,in,z.st);
    if(o.goal_done&&!z.st.in_cover)z.havePeek=false;
    if(o.plan!=kja_fai01::K_NONE){const bool found=plan(e,i,o.plan,ctx,band);
        if(found){const float gx=(z.goal[0]-e->currentOrigin[0])/m,gy=(z.goal[1]-e->currentOrigin[1])/m,gl=sqrtf(gx*gx+gy*gy);
            if(gl>1e-3f){o.mx=gx/gl;o.my=gy/gl;o.speed=1.f;}}}
    if(o.power&&o.changed&&logOn)gi.Printf("FOUNDRYAI01 power slot=%d id=%08x dist=%.1f cd_ms=%d\n",i,s.id,sqrtf(in.tx*in.tx+in.ty*in.ty),tier.power_cd_ms);
    // Locomotion is owned here (the stock trooper hold intent is replaced, never added to); speed is set explicitly because
    // ClientAlterSpeed never runs for NPCs under USENEWNAVSYSTEM.
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;e->client->ps.speed=0;e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;
    if(o.speed>0.f&&(o.mx!=0.f||o.my!=0.f)&&!steer(e,cmd,o.mx,o.my,o.speed)){z.blocked=true;
        const uint32_t b=z.st.blocked+1;if(logOn&&(b==1||b==10||b==100))gi.Printf("FOUNDRYAI01 blocked slot=%d id=%08x count=%u why=%s phase=%s\n",i,s.id,b,
            kja_eai04_game::lastWhy,kja_fai01::phase_name(o.phase));}
    if(o.duck)cmd->upmove=-127;
    if(o.hold_fire)cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    if(logOn&&level.time>=z.statusAt){z.statusAt=level.time+5000;const auto& q=z.st;
        gi.Printf("FOUNDRYAI01 status slot=%d id=%08x role=%s phase=%s dist=%.1f los=%d squad=%d movers=%d moved_m=%.1f plans=%u cover=%u flank=%u "
            "advance=%u retreat=%u evade=%u repos=%u fallback=%u power=%u fails=%u blocked=%u speed=%d\n",i,s.id,kja_fai01::role_name(role),
            kja_fai01::phase_name(q.phase),sqrtf(in.tx*in.tx+in.ty*in.ty),int(in.visible),squad,in.movers,z.moved,q.plans,q.covers,q.flanks,
            q.advances,q.retreats,q.evades,q.repositions,q.fallbacks,q.powers,q.fails,q.blocked,e->client->ps.speed);z.moved=0.f;}
    return true;
}
}
// NPCMODES01 asks this before its Power gate (kja_npcmodes_impl_NPCMODES01_v001.inl): an open FOUNDRYAI01 Power window counts as
// the planted / stationary condition, so a squad member charges a telegraphed Power shot on the squad's schedule.
bool KJA_SquadPowerRequest(gentity_t* e){
    const int i=slotIndex(e);if(i<0||!kja_fai01_game::controlled(i)||!kja_fai01_game::enabled||!kja_fai01_game::enabled->integer)return false;
    return kja_fai01_game::glue[i].st.power_until>level.time;
}
