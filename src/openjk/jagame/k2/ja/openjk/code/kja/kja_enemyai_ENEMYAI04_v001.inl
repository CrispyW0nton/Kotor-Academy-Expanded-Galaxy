// JA glue for dynamic ranged tactics. Included ONCE by
// kja_npc_ENEMY01_v002_STEALTH01_v005.cpp right before KJA_NpcTrooperCmd (after trooperStep/trooperHidden), so it uses that
// translation unit's slots, metres, dbg, live and trooperHidden. The decisions are the pure kja_eai04::step
// (protocol/kja_enemyai_ENEMYAI04_v001.h, offline-tested); this file only measures (traces, HP mirror, weaponTime) and
// turns the result into the usercmd. Runs only for a HOSTILE ranged grant carrying kja_eai04::Tactics (set by the K2
// bridge from [kja] enemy_tactics);
// The JKA stormtrooper behaviour still selects the enemy, faces, aims and presses fire; ENEMYAI04 replaces its movement
// and holds the trigger between bursts. K2 keeps the d20, damage, death and loot.
// Logs (gi.Printf, "ENEMYAI04 " prefix; cvar kja_enemyai04_log 1 = default, 0 = silent; kja_npc_debug adds phase lines).
// ENEMYAI04 active slot=.. Id=.. Range=.. Band=.. Burst=.. cooldown_ms=.. Spacing=.. React=.. strafe_ms=.. (once per grant)
// ENEMYAI04 status slot=.. Id=.. Phase=.. Dist=.. Los=.. moved_m=.. Strafes=.. Advances=.. Retreats=.. Repositions=..
// spacing=.. Bursts=.. Shots=.. Reacts=.. Blocked=.. min_gap=.. (closest hostile, last 5 s; every 5 s)
// ENEMYAI04 react slot=.. Id=.. Hp=a->b ENEMYAI04 reposition slot=.. Id=.. Found=.. goal_m=..
// ENEMYAI04 blocked slot=.. Id=.. Count=.. Why=start_solid|wall|no_floor... (1st, 10th, 100th, every 1000th)
// kja_npc_debug 1 only: ENEMYAI04 phase slot=.. A->b (<= 1/s per slot), ENEMYAI04 debug slot=.. Cmd/speed/anim (every 5 s)
#include "kja_enemyai_ENEMYAI04_v001.h"
// These adapters are defined later in this same unit.
bool KJA_Ranged53Cmd(gentity_t*, usercmd_t*, int);
bool KJA_Ranged53GoalReserved(gentity_t*, const vec3_t);
namespace kja_eai04_game {
struct Glue {
    kja_eai04::State st;int prevWeaponTime=0;vec3_t goal{};vec3_t lastOrigin{};bool haveOrigin=false,announced=false;
    float moved=0.f,minGap=1e9f;int statusAt=0,phaseLogAt=0,reactLogAt=0,lastHp=0;
};
Glue glue[KJA_NPC_SLOTS];
cvar_t *enabled=nullptr,*logging=nullptr;
float unitsPerMetre(){return metres>1.f?metres:KJA_DEFAULT_UNITS_PER_METRE;}
// trooperStep plus one stair step: the horizontal hull trace may rise by STEPSIZE, then must land on walkable floor.
const char* lastWhy="none";int lastHit=-1;
bool walkable(gentity_t* e,const vec3_t desired,vec3_t landed){
    trace_t t;vec3_t from,to;VectorCopy(e->currentOrigin,from);VectorCopy(desired,to);
    gi.trace(&t,from,e->mins,e->maxs,to,e->s.number,e->clipmask,G2_NOCOLLIDE,0);
    if(t.startsolid||t.allsolid){lastWhy="start_solid";lastHit=t.entityNum;return false;}
    if(t.fraction<1.f){from[2]+=STEPSIZE;to[2]+=STEPSIZE;const int hit=t.entityNum;
        gi.trace(&t,from,e->mins,e->maxs,to,e->s.number,e->clipmask,G2_NOCOLLIDE,0);
        if(t.startsolid||t.allsolid||t.fraction<1.f){lastWhy="wall";lastHit=hit;return false;}}
    vec3_t down;VectorCopy(to,down);down[2]-=2*STEPSIZE+8;
    gi.trace(&t,to,e->mins,e->maxs,down,e->s.number,e->clipmask,G2_NOCOLLIDE,0);
    if(t.startsolid||t.allsolid||t.fraction>=1.f||t.plane.normal[2]<.7f){lastWhy="no_floor";lastHit=t.entityNum;return false;}
    VectorCopy(t.endpos,landed);landed[2]+=1;return true;
}
// Nearest walkable point within 2.5 m / 4 m (8 bearings each) that sees the target; false = none.
bool searchVisible(gentity_t* e,vec3_t best){
    const float m=unitsPerMetre();float bestD=1e30f;bool found=false;
    const float radii[2]={2.5f*m,4.f*m};
    for(float radius:radii)for(int j=0;j<8;++j){
        const float angle=j*float(M_PI)/4;vec3_t at,landed;VectorCopy(e->currentOrigin,at);
        at[0]+=cosf(angle)*radius;at[1]+=sinf(angle)*radius;
        if(!walkable(e,at,landed)||trooperHidden(e,landed))continue;
        const float d=DistanceSquared(e->currentOrigin,landed);if(d<bestD){bestD=d;VectorCopy(landed,best);found=true;}
    }
    return found;
}
// Returns true when ENEMYAI04 owns this think (the caller then skips the ENEMY02 strafe/cover/jump code).
bool command(gentity_t* e,usercmd_t* cmd,int i){
    if(i<0||i>=int(KJA_NPC_SLOTS)||!cmd||!e||!e->client||!e->enemy||!e->enemy->client)return false;
    Slot& s=slots[i];
    if(KJA_Ranged53Cmd(e,cmd,i))return true; // (before tactics flag or cvar checks)
    if(!kja_eai04::active(s.grant.flags)||kja_companion::ally(s.grant)||!kja_enemy02::valid(s.grant))return false;
    if(!enabled){enabled=gi.cvar("kja_enemyai04","1",0);logging=gi.cvar("kja_enemyai04_log","1",0);}
    if(!enabled||!enabled->integer)return false;
    Glue& z=glue[i];
    if(z.st.id!=s.id||z.st.epoch!=s.epoch){z=Glue{};z.st.id=s.id;z.st.epoch=s.epoch;} // a new grant (epoch) starts clean
    const kja_eai04::Params p=kja_eai04::unpack(s.grant.flags);const float m=unitsPerMetre();
    const bool logOn=logging&&logging->integer,debug=dbg&&dbg->integer;
    if(!z.announced){z.announced=true;z.statusAt=level.time+5000;z.lastHp=s.grant.hp;
        if(logOn)gi.Printf("ENEMYAI04 active slot=%d id=%08x range=%.1f band=%.1f burst=%u cooldown_ms=%u spacing=%.1f react=%d strafe_ms=%u tactics_ms=%u\n",
            i,s.id,p.range_m,kja_eai04::band(p),p.burst,p.cooldown_ms,p.spacing_m,int(p.react),kja_enemy02::strafe_ms(s.grant),kja_enemy02::interval(s.grant));}
    gentity_t* t=e->enemy;
    kja_eai04::In in;in.now=level.time;
    in.tx=(t->currentOrigin[0]-e->currentOrigin[0])/m;in.ty=(t->currentOrigin[1]-e->currentOrigin[1])/m;
    in.visible=!trooperHidden(e,e->currentOrigin);in.hp=s.grant.hp;
    const int wt=e->client->ps.weaponTime;in.shots=wt>z.prevWeaponTime+20?1:0;z.prevWeaponTime=wt;
    in.strafe_ms=kja_enemy02::strafe_ms(s.grant);
    for(int j=0;j<int(KJA_NPC_SLOTS)&&in.nnb<8;++j){
        const Slot& o=slots[j];
        if(j==i||o.state!=KJA_NPC_JA_ACTIVE||!live(o)||o.ent==e||kja_companion::ally(o.grant))continue;
        kja_eai04::Neighbor& n=in.nb[in.nnb++];n.x=(o.ent->currentOrigin[0]-e->currentOrigin[0])/m;n.y=(o.ent->currentOrigin[1]-e->currentOrigin[1])/m;
        const float gap=sqrtf(n.x*n.x+n.y*n.y);if(gap<z.minGap)z.minGap=gap;
    }
    if(z.st.goal){in.goal=true;in.gx=(z.goal[0]-e->currentOrigin[0])/m;in.gy=(z.goal[1]-e->currentOrigin[1])/m;}
    in.r1=Q_flrand(0.f,1.f);in.r2=Q_flrand(0.f,1.f);
    if(z.haveOrigin){const float dx=e->currentOrigin[0]-z.lastOrigin[0],dy=e->currentOrigin[1]-z.lastOrigin[1];
        const float step=sqrtf(dx*dx+dy*dy)/m;if(step<2.f)z.moved+=step;}
    VectorCopy(e->currentOrigin,z.lastOrigin);z.haveOrigin=true;
    const kja_eai04::Out o=kja_eai04::step(p,in,z.st);
    if(o.reacted&&logOn&&level.time>=z.reactLogAt){z.reactLogAt=level.time+500;
        gi.Printf("ENEMYAI04 react slot=%d id=%08x hp=%d->%d\n",i,s.id,z.lastHp,s.grant.hp);}
    z.lastHp=s.grant.hp;
    if(o.search){vec3_t best;const bool found=searchVisible(e,best);
        if(found){VectorCopy(best,z.goal);kja_eai04::set_goal(z.st,level.time);}
        if(logOn)gi.Printf("ENEMYAI04 reposition slot=%d id=%08x found=%d goal_m=%.1f\n",i,s.id,int(found),
            found?Distance(e->currentOrigin,best)/m:0.f);}
    // Locomotion: ENEMYAI04 owns it while active (the stormtrooper chase/hold intent is replaced, never added to).
    // USENEWNAVSYSTEM (g_navigator.h:42): ClientAlterSpeed never runs for NPCs, ps.speed comes only from STEER, which is 0
    // whenever the stormtrooper AI holds position. A usercmd alone therefore never moves a holding NPC (ENEMY02's strafe
    // had the same gap): ENEMYAI04 sets the run speed itself, scaled by K2's movement factor and the STEALTH01 cap.
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;e->client->ps.speed=0;
    if(o.mx!=0.f||o.my!=0.f){
        vec3_t forward,right,ang={0,e->client->ps.viewangles[YAW],0};AngleVectors(ang,forward,right,nullptr);
        const float tx=in.tx,ty=in.ty,d=sqrtf(tx*tx+ty*ty);
        const float px=d>1e-3f?-ty/d:0.f,py=d>1e-3f?tx/d:1.f,side=float(z.st.strafe_sign);
        const float cand[3][2]={{o.mx,o.my},{px*side,py*side},{-px*side,-py*side}};
        int chosen=-1;
        for(int c=0;c<3&&chosen<0;++c){vec3_t next,landed;VectorCopy(e->currentOrigin,next);
            next[0]+=cand[c][0]*32.f;next[1]+=cand[c][1]*32.f;if(walkable(e,next,landed))chosen=c;}
        if(chosen<0){kja_eai04::blocked(z.st,level.time);
            const uint32_t b=z.st.blocked;
            if(logOn&&(b==1||b==10||b==100||b%1000==0))gi.Printf("ENEMYAI04 blocked slot=%d id=%08x count=%u why=%s hit=%d origin=(%.2f,%.2f,%.2f) clipmask=0x%x\n",
                i,s.id,b,lastWhy,lastHit,e->currentOrigin[0]/m,e->currentOrigin[1]/m,e->currentOrigin[2]/m,unsigned(e->clipmask));}
        else{if(chosen==2)kja_eai04::blocked(z.st,level.time);else if(chosen==1)++z.st.blocked; // keep the side that worked
            const vec3_t dir={cand[chosen][0],cand[chosen][1],0};VectorClear(e->client->ps.moveDir);
            const float run=float(e->NPC->stats.runSpeed>0?e->NPC->stats.runSpeed:150)*KJA_NpcSpeedScale(e);
            e->client->ps.speed=int(KJA_StealthSpeed(e,run));
            cmd->forwardmove=(signed char)(DotProduct(dir,forward)*127.f*o.speed);
            cmd->rightmove=(signed char)(DotProduct(dir,right)*127.f*o.speed);}
    }
    if(o.block_fire)cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    if(debug&&o.phase_changed&&level.time>=z.phaseLogAt){z.phaseLogAt=level.time+1000;
        gi.Printf("ENEMYAI04 phase slot=%d id=%08x %s->%s dist=%.1f los=%d cooldown=%d\n",i,s.id,kja_eai04::phase_name(o.prior),
            kja_eai04::phase_name(o.phase),sqrtf(in.tx*in.tx+in.ty*in.ty),int(in.visible),int(o.block_fire));}
    if(logOn&&level.time>=z.statusAt){z.statusAt=level.time+5000;const auto& q=z.st;
        gi.Printf("ENEMYAI04 status slot=%d id=%08x phase=%s dist=%.1f los=%d moved_m=%.1f strafes=%u advances=%u retreats=%u "
            "repositions=%u searches=%u spacing=%u bursts=%u shots=%u reacts=%u blocked=%u min_gap=%.1f\n",i,s.id,kja_eai04::phase_name(q.phase),
            sqrtf(in.tx*in.tx+in.ty*in.ty),int(in.visible),z.moved,q.strafes,q.advances,q.retreats,q.repositions,q.searches,q.spacing,
            q.bursts,q.shots_total,q.reacts,q.blocked,z.minGap<1e8f?z.minGap:-1.f);z.minGap=1e9f;
        if(debug){const playerState_t& ps=e->client->ps;
            gi.Printf("ENEMYAI04 debug slot=%d cmd=%d,%d buttons=0x%x speed=%d pm_type=%d ground=%d legsT=%d torsoT=%d legs=%d vel=(%.0f,%.0f) run=%.0f walk=%.0f weapon=%d wtime=%d enemy=%d\n",
                i,int(cmd->forwardmove),int(cmd->rightmove),unsigned(cmd->buttons),ps.speed,ps.pm_type,ps.groundEntityNum,ps.legsAnimTimer,
                ps.torsoAnimTimer,ps.legsAnim,ps.velocity[0],ps.velocity[1],float(e->NPC->stats.runSpeed),float(e->NPC->stats.walkSpeed),ps.weapon,
                ps.weaponTime,e->enemy?e->enemy->s.number:-1);}}
    return true;
}
}
