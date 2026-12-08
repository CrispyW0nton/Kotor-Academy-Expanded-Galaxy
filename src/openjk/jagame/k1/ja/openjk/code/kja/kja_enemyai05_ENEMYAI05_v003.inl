// 45/90/135 deg to a sticky side, then the other side, then `blocked` + a new hook; logs `ENEMYAI05 detour|stuck`, status
// `detours= stuck=`), shared attack pool with the gunners (kja_bpool: commit cap = min(kit cap, 4 - fire holders, >= 1)) and
// Successor of kja_enemyai05_ENEMYAI05_v002.inl, included
// ONCE by kja_npc_ENEMY01_v002_STEALTH01_v005.cpp in its place, after kja_enemyai_AIDROID02_v002.inl.
// * brain LOS = kja_blos_game: muzzle/eye height -> the
// target's real hull (upper 85 %, centre 50 %), <= 2 traces inside the same <= 2 per think budget.
// trooperHidden. Log: ENEMYAI05 los id=.. Vis=0|1 by=.. (each change, every 10 s while hidden).
// * TURRET grants own the fire decision (kja_bfire::turret_think: 700 ms laser lock, 3-shot bursts with a 300 ms gap.
// The stock attack bit is ignored; a press aims yaw+pitch at the visible point.
// JA glue for the JKA droid/creature brains. Included ONCE by
// kja_npc_ENEMY01_v002_STEALTH01_v005.cpp after kja_enemyai_AIDROID02_v001.inl, so it uses that translation unit's slots.
// usable, playerHeld, dbg, live, slotIndex, trooperHidden and kja_eai04_game::unitsPerMetre.
// The decisions are the pure kja_eai05::step/coord_* (protocol/kja_brain_ENEMYAI05_v002.h, offline-tested); this file
// measures (target vector, LOS, view cone, K2 holds), runs ONE coordinator PER TARGET at 4 Hz (player and every party member
// usercmd (turn-capped facing, walk/run speed, no buttons) and emits ONE attack event per committed strike through
// KJA_CombatBrainStrike (K2 rolls it; TEMPO01 caps it). NPC.cpp NPC_RunBehavior routes a brain grant here instead of the
// stock behaviour set, so no JKA creature/droid damage code (AI_AssassinDroid, Howler, G_Throw) ever runs on it.
// 90 deg/s turn cap), KJA_T3AimHull (Q4 aim policy, cvar kja_eai05_t3aim), the perf line, the trace budget (<= 2 per think.
// LOS refreshed at 4 Hz, a 2-trace step probe that is skipped on LOS thinks) and the release/death hook (pack morale).
// cvars: kja_eai05 1 (0 = brain NPCs hold position: no strikes, no movement, still JA-owned), kja_eai05_log 1.
// kja_eai05_stagger_ms 600, kja_eai05_view_deg 70, kja_eai05_perf 1, kja_eai05_t3aim 1 (0 off, 1 ENEMYAI05 shooters only.
// 2 every shooter).
// breakoff, turret, status (every 5 s), perf (every 5 s).






#include "kja_brain_ENEMYAI05_v002.h"
#include "kja_enemy_routes_ENEMYAI09_v001.h"
#include "kja_brain_motion_win_BRAINMOTION01_v001.h"
#include "kja_brainnav_ENEMYAI05_v004.h" // Obstacle detour + shared attack pool (kja_bnav / kja_bpool)
bool KJA_DroidActive(gentity_t* ent); // (kja_playdroid_PLAYDROID01_BODY01F_v001.h): the player has the T3-M4 body
namespace kja_eai05_game {
kja_bmotion::Mapping motion_map;
kja_bmotion::Host motion_host{};bool motion_fresh=false;
struct Glue {
    kja_eai05::State st;uint32_t id=0,epoch=0;bool valid=false,announced=false,blocked=false,haveYaw=false,holder=false;
    float yaw=0.f;int lastThink=0,statusAt=0;uint64_t lastQpc=0;int coord=-1;uint32_t targetKey=0;int pref=kja_eai05::HP_NONE;
    bool losHidden=false;int losAt=-100000;uint32_t losKey=0; // LOS cache (4 Hz)
    bool losSeen=false,losLoggedHidden=false;int losLogAt=0;
    bool probeOk=true;int probeAt=-100000;float probeX=0,probeY=0;vec3_t probeLanded{}; // step-probe cache
    bool motion_required=false; // sticky for the actor epoch: a lost sidecar never falls back to untimed damage
    uint32_t beastTarget=0;int beastLog[5]={-10000,-10000,-10000,-10000,-10000};
    int floorAt09=-100000;float floorZ09=0;bool floorOk09=false;
    kja_bnav::State nav;
};
Glue glue[KJA_NPC_SLOTS];
kja_eai05::CoordSet coords;
cvar_t *enabled=nullptr,*logging=nullptr,*staggerMs=nullptr,*viewDeg=nullptr,*perfOn=nullptr,*t3aim=nullptr;
kja_eai05::Perf perf;int perfAt=0,perfFrame=-1;float frameUs=0.f;kja_eai05::Perf framePerf;int tracesThink=0,tracesMax=0;uint32_t overBudget=0;
void cvars(){if(!enabled){enabled=gi.cvar("kja_eai05","1",0);logging=gi.cvar("kja_eai05_log","1",0);
    staggerMs=gi.cvar("kja_eai05_stagger_ms","600",CVAR_ARCHIVE);viewDeg=gi.cvar("kja_eai05_view_deg","70",CVAR_ARCHIVE);
    perfOn=gi.cvar("kja_eai05_perf","1",0);t3aim=gi.cvar("kja_eai05_t3aim","1",CVAR_ARCHIVE);}}
bool on(){cvars();return enabled&&enabled->integer;}
bool owned(int i){
    if(i<0||i>=int(KJA_NPC_SLOTS))return false;const Slot& s=slots[i];
    return s.state==KJA_NPC_JA_ACTIVE&&kja_eai05::valid(s.grant)&&!kja_companion::ally(s.grant)&&!KJA_Cr02Body(i); // CRINT01 exclusive thinker
}
bool fresh(int i){const Glue& z=glue[i];const Slot& s=slots[i];return z.valid&&z.id==s.id&&z.epoch==s.epoch&&level.time-z.lastThink<=500;}
bool body_yaw(int i,float& yaw_rad){if(!owned(i)||!fresh(i)||!glue[i].haveYaw)return false;yaw_rad=glue[i].yaw*float(M_PI)/180.f;return true;}
int32_t word(int i){return owned(i)&&fresh(i)?kja_eai05::status_word(glue[i].st):0;}
// K2 release of slot i (follow path, before the body is freed): leave every coordinator; a death drives the pack morale.
void released(int i,uint32_t reason){
    if(i<0||i>=int(KJA_NPC_SLOTS))return;
    const bool died=reason==KJA_NPC_R_DEATH||slots[i].grant.hp<=0;
    for(int k=0;k<kja_eai05::MaxTargets;++k)if(coords.c[k].e[i].active){
        const bool pack=coords.c[k].e[i].pack;coord_leave(coords.c[k],i,died);
        if(died&&pack&&logging&&logging->integer)gi.Printf("ENEMYAI05 morale target=%u event=%s id=%08x deaths=%u peak=%d\n",coords.c[k].key,
            coords.c[k].leader_dead?"leader_dead":kja_eai05::coord_half_down(coords.c[k])?"half_down":"packmate_dead",slots[i].id,
            coords.c[k].pack_deaths,coords.c[k].pack_peak);}
    glue[i]=Glue{};
}
// Drop coordinator entries whose slot is no longer an owned brain (refusals, JA-side frees) and tick each live
// coordinator at 4 Hz (design 4.4). Runs from the first brain think of a level frame.
int sweptAt=-1;
void sweep(){
    if(sweptAt==level.time)return;sweptAt=level.time;
    for(int k=0;k<kja_eai05::MaxTargets;++k){auto& c=coords.c[k];if(!c.key)continue;
        for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(c.e[i].active&&(!owned(i)||c.e[i].id!=slots[i].id||c.e[i].epoch!=slots[i].epoch))kja_eai05::coord_leave(c,i,false);}
}
void tickCoord(kja_eai05::Coord& c,unsigned kit,const gentity_t* target){
    if(level.time-c.last_tick<kja_eai05::CoordTickMs)return;
    if(target&&target->client){c.view_yaw=target->client->ps.viewangles[YAW];c.have_view=true;}
    const auto k=kja_eai05::kit_knobs(kit);kja_eai05::coord_tick(c,level.time,k.melee_tickets);
    kja_eai05::coord_note_pack(c);kja_eai05::coord_roles(c);
}
// <= 2 traces per think (design 13): a raised hull sweep + a floor trace (STEPSIZE steps, no unraised first sweep).
bool probe(gentity_t* e,const vec3_t desired,vec3_t landed,bool physicalBody=false){
    // A movement lookahead should see terrain. The real Pmove sweep keeps BODY.
    const int mask=physicalBody?e->clipmask&~CONTENTS_BODY:e->clipmask;
    trace_t t;vec3_t from,to;VectorCopy(e->currentOrigin,from);VectorCopy(desired,to);from[2]+=STEPSIZE;to[2]+=STEPSIZE;
    gi.trace(&t,from,e->mins,e->maxs,to,e->s.number,mask,G2_NOCOLLIDE,0);++tracesThink;
    if(t.startsolid||t.allsolid||t.fraction<1.f)return false;
    vec3_t down;VectorCopy(to,down);down[2]-=2*STEPSIZE+8;
    gi.trace(&t,to,e->mins,e->maxs,down,e->s.number,mask,G2_NOCOLLIDE,0);++tracesThink;
    if(t.startsolid||t.allsolid||t.fraction>=1.f||t.plane.normal[2]<.7f)return false;
    VectorCopy(t.endpos,landed);landed[2]+=1;return true;
}
bool targetOk(gentity_t* e,gentity_t* t){
    if(!t||!t->inuse||!t->client||t->health<=0||t==e)return false;
    uint32_t id=0,gen=0;if(!KJA_CompIdentity(t,id,gen))return false; // player or a party member JA owns
    return KJA_CompOpponents(e,t)&&KJA_StealthAllows(e,t);
}
struct FlyerHome09{uint32_t id=0,generation=0,area=0,host=0;float x=0,y=0;};
FlyerHome09 flyerHome09[64]{};unsigned flyerNext09=0;uint32_t flyerArea09=0,flyerHost09=0;
FlyerHome09& flyerHome(int i){
    if(flyerArea09!=k2.area_id||flyerHost09!=k2.host_epoch){for(auto& h:flyerHome09)h={};flyerArea09=k2.area_id;flyerHost09=k2.host_epoch;flyerNext09=0;}
    const auto& s=slots[i];for(auto& h:flyerHome09)if(h.id==s.id&&h.generation==s.generation&&h.area==k2.area_id&&h.host==k2.host_epoch)return h;
    if(flyerNext09>=64){static FlyerHome09 denied;denied={};return denied;}
    auto& h=flyerHome09[flyerNext09++];h={s.id,s.generation,k2.area_id,k2.host_epoch,s.ent->currentOrigin[0],s.ent->currentOrigin[1]};return h;
}
void flyerHold09(gentity_t* e,usercmd_t* cmd){cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;e->client->ps.speed=0;VectorClear(e->client->ps.moveDir);e->client->ps.velocity[0]=e->client->ps.velocity[1]=0;}
bool flyerSegment09(gentity_t* e,const gentity_t* t){
    if(!t||tracesThink>=2)return false;vec3_t from,to;VectorCopy(e->currentOrigin,from);VectorCopy(t->currentOrigin,to);
    from[2]+=(e->mins[2]+e->maxs[2])*.5f;to[2]+=(t->mins[2]+t->maxs[2])*.5f;trace_t tr;
    gi.trace(&tr,from,vec3_origin,vec3_origin,to,e->s.number,e->clipmask,G2_NOCOLLIDE,0);++tracesThink;
    return !tr.startsolid&&!tr.allsolid&&(tr.fraction>=1.f||tr.entityNum==t->s.number);
}
bool flyerReady09(gentity_t* e,usercmd_t* cmd,int i){
    auto& z=glue[i];auto& h=flyerHome(i);const float m=kja_eai04_game::unitsPerMetre();
    if(h.id!=slots[i].id||!kja_e09::leash_allows(e->currentOrigin[0],e->currentOrigin[1],h.x,h.y,12.f*m)){flyerHold09(e,cmd);return false;}
    if(level.time-z.floorAt09>=250){vec3_t landed={};tracesThink=0;z.floorOk09=probe(e,e->currentOrigin,landed);z.floorAt09=level.time;z.floorZ09=landed[2];flyerHold09(e,cmd);return false;}
    if(!z.floorOk09||e->currentOrigin[2]+.01f*m<z.floorZ09){flyerHold09(e,cmd);return false;}
    return true;
}
// One log line per visibility change / 10 s hidden.
bool losHiddenNow(gentity_t* e,int i,float dist_m){
    Glue& z=glue[i];
    if(kja_e09::flyer(slots[i].grant))return !flyerSegment09(e,e->enemy);
    if(!kja_blos_game::on()){++tracesThink;return trooperHidden(e,e->currentOrigin);}
    const kja_blos::Verdict v=kja_blos_game::check(e,e->enemy,e->currentOrigin,tracesThink);
    if(logging&&logging->integer&&(!z.losSeen||z.losLoggedHidden==v.visible||(!v.visible&&level.time>=z.losLogAt))){
        char by[24];kja_blos_game::byName(v,by);
        gi.Printf("ENEMYAI05 los id=%08x vis=%d by=%s start_blocked=%d frac=%.2f sample=%s src_dz=%.0f dst_z=%.0f..%.0f dist=%.1f\n",slots[i].id,int(v.visible),by,
            int(v.start_blocked),v.block_frac,kja_blos::sample_name(v.sample),v.src_dz,e->enemy->mins[2],e->enemy->maxs[2],dist_m);
        z.losSeen=true;z.losLoggedHidden=!v.visible;z.losLogAt=level.time+10000;}
    return !v.visible;
}
// Nearest JA-owned hostile ranged grant (a gunner the guard wall covers): bearing target -> gunner, deg.
bool gunnerBearing(gentity_t* e,const gentity_t* t,float& deg){
    float best=1e30f;bool found=false;
    for(int j=0;j<int(KJA_NPC_SLOTS);++j){const Slot& o=slots[j];
        if(o.state!=KJA_NPC_JA_ACTIVE||!live(o)||o.ent==e||kja_companion::ally(o.grant)||!kja_enemy02::valid(o.grant))continue;
        const float d=DistanceSquared(o.ent->currentOrigin,e->currentOrigin);if(d<best){best=d;found=true;
            deg=kja_eai05::bearing_deg(o.ent->currentOrigin[0]-t->currentOrigin[0],o.ent->currentOrigin[1]-t->currentOrigin[1]);}}
    return found;
}
// ENEMYAI09 native-round proxy: JA moves/faces, K2 alone attacks. No strike or fire event.
void nativeRoundCommand(gentity_t* e,usercmd_t* cmd,int i){
    Slot& s=slots[i];Glue& z=glue[i];
    if(z.id!=s.id||z.epoch!=s.epoch){coords.leave_all(i,false);z=Glue{};z.id=s.id;z.epoch=s.epoch;kja_eai05::reset(z.st,s.id,s.epoch,level.time,0.f);}
    const auto p=kja_eai05::unpack(s.grant);const int dt=z.haveYaw?std::min(100,std::max(0,level.time-z.lastThink)):0;
    z.lastThink=level.time;z.valid=true;z.haveYaw=true;z.yaw=e->client->ps.viewangles[YAW];
    cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;e->client->ps.speed=0;VectorClear(e->client->ps.moveDir);e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;
    if(s.held||s.frozen||PM_InKnockDown(&e->client->ps)||(s.grant.effects&(KJA_NPC_E_KNOCKDOWN|kja_stun::hold_bits))||!targetOk(e,e->enemy))return;
    const float m=kja_eai04_game::unitsPerMetre();if(!(m>0.f))return;
    const float dx=(e->enemy->currentOrigin[0]-e->currentOrigin[0])/m,dy=(e->enemy->currentOrigin[1]-e->currentOrigin[1])/m,d=std::sqrt(dx*dx+dy*dy);
    const float face=kja_eai05::bearing_deg(dx,dy);z.yaw=kja_eai05::turn_step(z.yaw,face,p.turn_dps,dt);
    cmd->angles[YAW]=ANGLE2SHORT(z.yaw)-e->client->ps.delta_angles[YAW];
    const float floor=kja_eai05::ext_floor_m(kja_eai05::ext_unpack(s.grant.profile_id));
    if(d<=std::max(floor,p.reach_m)||d<.001f||std::fabs(kja_eai05::wrap180(face-z.yaw))>30.f)return;
    float px=dx/d,py=dy/d;const float step=p.walk_mps*float(dt)*.001f;
    if(kja_dm01_game::clampMove(e,i,px,py,step,floor,"ENEMYAI09")&&px*px+py*py<1e-6f)return;
    vec3_t ahead,landed;VectorCopy(e->currentOrigin,ahead);ahead[0]+=px*32.f;ahead[1]+=py*32.f;tracesThink=0;
    if(!probe(e,ahead,landed))return; // existing raised hull + walkable floor trace; no new nav
    vec3_t fwd,right,ang={0,z.yaw,0},dir={px,py,0};AngleVectors(ang,fwd,right,nullptr);
    float speed=p.walk_mps*m;if(s.grant.effects&KJA_NPC_E_SLOWED)speed*=.5f;if(s.grant.effects&KJA_NPC_E_HASTED)speed*=1.5f;
    e->client->ps.speed=int(KJA_StealthSpeed(e,speed));cmd->forwardmove=(signed char)(DotProduct(dir,fwd)*127.f);cmd->rightmove=(signed char)(DotProduct(dir,right)*127.f);
}
struct Present01CommandoEdge { present01::Attack move{}; int start = 0, lead = 0; };
Present01CommandoEdge present01CommandoEdges[KJA_NPC_SLOTS];
#include "present01_commando_v001.inl"
void command(gentity_t* e,usercmd_t* cmd,int i){
    if(kja_e09::native_round(slots[i].grant)){
        PRESENT01_Clear(MAX_GENTITIES + i, present01::Clear::Cancel);
        nativeRoundCommand(e,cmd,i);return;}
    const uint64_t q0=kja_npc::now();tracesThink=0;
    Slot& s=slots[i];Glue& z=glue[i];
    const bool logOn=logging&&logging->integer;
    sweep();
    if(z.id!=s.id||z.epoch!=s.epoch){ // a new grant starts clean (deterministic rebuild from live K2 facts; no step state kept)
        coords.leave_all(i,false);
        z=Glue{};z.id=s.id;z.epoch=s.epoch;kja_eai05::reset(z.st,s.id,s.epoch,level.time,Q_flrand(0.f,1.f));
        // resume by priority from live K2 facts: a re-granted boss starts in its current HP phase (no replayed window)
        if(s.grant.max_hp>0)z.st.boss_phase=kja_eai05::boss_phase(float(s.grant.hp)/float(s.grant.max_hp));}
    const bool flyer09=kja_e09::flyer(s.grant);
    if(flyer09&&!flyerReady09(e,cmd,i))return;
    const kja_eai05::Params p=kja_eai05::unpack(s.grant);
    const kja_eai05::BrainDef bd=kja_eai05::brain_def(p);
    const kja_eai05::Ext x5=kja_eai05::ext_unpack(s.grant.profile_id);const bool physicalBody=hull50Active(s);
    const float floorM=physicalBody?0.f:kja_eai05::ext_floor_m(x5);
    const float m=kja_eai04_game::unitsPerMetre();
    const uint64_t qpc=kja_npc::now(),freq=kja_npc::frequency();
    const int wall=z.lastQpc&&freq?int((qpc-z.lastQpc)*1000/freq):0;z.lastQpc=qpc;
    const float cur=e->client->ps.viewangles[YAW];
    const int dt=z.haveYaw?level.time-z.lastThink:0;z.lastThink=level.time;z.haveYaw=true;
    if(!z.announced){z.announced=true;z.statusAt=level.time+5000;
        if(logOn)gi.Printf("ENEMYAI05 active slot=%d id=%08x ep=%u brain=%s overlays=0x%02x kit=K%u shield=%s tell=%u lock=%u active=%u recover=%u/%u gap=%u reach=%.2f arc=%.0f walk=%.2f run=%.2f turn=%.0f machine=%d guard=%d\n",
            i,s.id,s.epoch,kja_eai05::brain_name(p.brain),p.overlays,p.kit,kja_eai05::shield_name(p.shield),p.tell_ms,p.lock_pct,p.active_ms,
            p.recover_hit_ms,p.recover_whiff_ms,p.strike_gap_ms,p.reach_m,p.arc_deg,p.walk_mps,p.run_mps,p.turn_dps,int(p.machine),int(p.guard));
        if(logOn&&x5.cap)gi.Printf("DROIDMELEE01 ja active slot=%d id=%08x brain=%s melee_ok=%d floor=%.2f standoff_min=%.2f\n",i,s.id,
            kja_eai05::brain_name(p.brain),int(!x5.noanim),floorM,kja_eai05::ext_standoff_m(x5));}
    gentity_t* t=e->enemy;
    const bool target=targetOk(e,t);
    const uint32_t key=target?uint32_t(t->s.number+1):0u;
    // One coordinator per target: join the target's coordinator, leave every other one.
    if(key!=z.targetKey){if(z.motion_required){z.st.cue_at=-1;z.st.cue_on=false;}if(z.coord>=0)coords.leave_all(i,false);z.coord=-1;z.targetKey=key;z.losAt=-100000;}
    const bool beastWire=kja_eai05::beast_wire(s.grant.k2_defense)&&!p.machine&&!flyer09;
    if(beastWire&&(s.grant.k2_defense&kja_eai05::BeastMask)&&key!=z.beastTarget){
        z.beastTarget=key;z.st.backstep_left=0.f;z.st.retreat_left=0.f;
        z.st.beast_dash=false;z.st.gap_left=0.f;z.st.gap_wall=false;
        z.st.regroup_until=0;z.st.scatter_until=0;z.st.cue_at=-1;z.st.cue_on=false;
        if(kja_eai05::committed(z.st.atk)){
            z.st.atk=kja_eai05::A_RECOVER;z.st.atk_since=level.time;
            z.st.recover_ms=int(p.recover_whiff_ms);z.st.emitted=true;z.st.kind=kja_eai05::K_AIM;
            if(logOn&&level.time>=z.beastLog[1]){z.beastLog[1]=level.time+450;
                gi.Printf("BEAST53 combat id=%08x seq=%u why=target_changed target=%u\n",s.id,z.st.seq,key);}
        }
    }
    bool joined=false;
    if(target&&z.coord<0){z.coord=coords.get(key);coords.leave_others(i,z.coord);joined=true;}
    kja_eai05::Coord* c=z.coord>=0?&coords.c[z.coord]:nullptr;
    if(c&&joined){ // a brain joining mid-fight inherits the group's history: no replayed morale event, no second howl
        z.st.deaths_seen=c->pack_deaths;if(c->howl_until>=0&&level.time-c->howl_until<10000)z.st.howl_done=true;}
    if(c){kja_eai05::coord_join(*c,i,s.id,s.epoch);auto& ce=c->e[i];ce.pack=p.brain==kja_eai05::B_PACK;
        ce.leader=(p.overlays&kja_eai05::O_LEADER)!=0;ce.boss=(p.overlays&kja_eai05::O_BOSS)!=0;ce.pincer=bd.pincer;ce.pref=z.pref;
        tickCoord(*c,p.kit,t);}
    kja_eai05::In in;in.now=level.time;in.wall_gap_ms=wall;in.yaw=cur;in.has_target=target&&c;
    in.hp=s.grant.hp;in.max_hp=s.grant.max_hp;
    if(beastWire){
        in.beast=s.grant.k2_defense&kja_eai05::BeastMask;
        in.beast_gap_m=float((s.grant.k2_defense&kja_eai05::BeastGapMask)>>21)*.25f;
    }
    in.held=s.held||s.frozen||PM_InKnockDown(&e->client->ps)||(s.grant.effects&(KJA_NPC_E_KNOCKDOWN|KJA_NPC_E_HELPLESS|KJA_NPC_E_FEARED));
    in.stagger_ms=staggerMs?staggerMs->integer:600;
    if(x5.cap){in.floor_m=floorM;in.standoff_min_m=kja_eai05::ext_standoff_m(x5);in.melee_ok=!x5.noanim;} // DROIDMELEE01 G0/G1/G5
    bool losThink=false;
    if(in.has_target){
        in.tx=(t->currentOrigin[0]-e->currentOrigin[0])/m;in.ty=(t->currentOrigin[1]-e->currentOrigin[1])/m;
        in.target_hull_m=t->maxs[0]>1.f?t->maxs[0]/m:.4f;
        // LOS: computed before step only for a new target; otherwise refreshed after the move (4 Hz) when the trace
        // budget allows, so step reads a <= 250 ms old LOS (750 ms worst case while turning constantly).
        if(z.losKey!=key){z.losHidden=losHiddenNow(e,i,std::sqrt(in.tx*in.tx+in.ty*in.ty));z.losAt=level.time;z.losKey=key;losThink=true;}
        in.visible=flyer09?(losThink?!z.losHidden:flyerSegment09(e,t)):!z.losHidden;
        const bool player=t->s.number==0;
        in.target_down=(player&&playerHeld)||PM_InKnockDown(&t->client->ps);
        const float toMe=kja_eai05::bearing_deg(-in.tx,-in.ty);
        in.view_rel_deg=kja_eai05::wrap180(toMe-t->client->ps.viewangles[YAW]);
        in.in_view=!player||std::fabs(in.view_rel_deg)<=float(viewDeg?viewDeg->integer:70); // the off-screen rule is about the player camera
        in.target_poisoned=player&&p.poisoned;
        auto& ce=c->e[i];
        if(p.guard){float gd=0.f;if(gunnerBearing(e,t,gd)){ce.pref=kja_eai05::HP_GUARD;ce.pref_deg=gd;}}
        const int h=kja_eai05::coord_hook(*c,i,toMe,level.time);
        if(h>=0){const float a=kja_eai05::hook_angle(h)*float(M_PI)/180.f;in.have_hook=true;in.hdx=std::cos(a);in.hdy=std::sin(a);}
        in.ticket=ce.holder;in.role=ce.role;in.pinner_telling=kja_eai05::coord_pinner_telling(*c);
        in.committed_others=kja_eai05::coord_committed_others(*c,i);
        // Shared attack pool with the gunners on this target (kja_bpool: 4 per target, melee never below 1)
        in.commit_cap=kja_bpool::melee_cap(kja_eai05::kit_knobs(p.kit).committed_cap,kja_aid02_game::fireHolders(t->s.number,-1));
        if(KJA_EnemyKitEnabled()&&!ce.committed&&!kja_e07::machine(s.grant)) {
            const int room=std::max(0,kja_enemykit01::target_limit(g_spskill ? g_spskill->integer : 1)-
                kja_aid02_game::fireHolders(t->s.number,i));
            in.commit_cap=std::min(in.commit_cap,unsigned(room));
        }
        const int global=KJA_RangedAI02GlobalLimit();
        if(global&&!ce.committed){
            const int remaining=std::max(0,global-KJA_RangedAI02GlobalUsed(i));
            in.commit_cap=std::min(in.commit_cap,unsigned(in.committed_others+remaining));
        }
        in.offscreen_ok=kja_eai05::coord_offscreen_ok(*c,level.time);
        in.nother=kja_eai05::coord_others(*c,i,in.other_contact,kja_eai05::MaxOthers);
        in.pack_deaths=c->pack_deaths;in.leader_dead=c->leader_dead;in.half_down=kja_eai05::coord_half_down(*c);
        in.howl_heard=c->howl_until>=0&&level.time<c->howl_until;
    }
    in.blocked=z.blocked;z.blocked=false;in.r1=Q_flrand(0.f,1.f);
    const kja_bmotion::Native& motion=motion_host.slot[i];
    const kja_bmotion::Key motion_key{s.id,s.generation,s.epoch,z.st.seq,z.st.restarts};
    if(motion_fresh&&kja_bmotion::actor(motion.key,motion_key)&&(motion.flags&kja_bmotion::Required))z.motion_required=true;
    in.native_required=z.motion_required;
    // Only the Cannok path supplies the explicit audio scheduling receipt. Other creatures keep
    // the existing cue clip/hold before an offscreen commit, not the Cannok-only sound gate.
    in.beast_legacy_cue=beastWire;
    if(in.beast_legacy_cue&&motion_fresh&&kja_bmotion::actor(motion.key,motion_key)&&motion.reserved==1u)in.beast_legacy_cue=false;
    if(in.native_required){
        const bool observed=kja_bmotion::observation_current(motion,qpc,freq);
        in.native_gate=kja_bmotion::gate(motion,motion_key,motion_fresh&&observed);
        in.native_cue_ready=kja_bmotion::cue_ready(motion,motion_key,z.st.cues,motion_fresh,qpc,freq);
    }
    const int prevAtk=z.st.atk;
    kja_eai05::Out o=kja_eai05::step(p,in,z.st);
    present01Commando(i, s, e, in, o, z.st);
    z.pref=o.hook_pref;
    auto beastReport=[&](unsigned channel,const char* act,const char* why){
        if(!logOn||level.time<z.beastLog[channel])return;
        z.beastLog[channel]=level.time+450;
        gi.Printf("BEAST53 %s id=%08x ep=%u seq=%u kind=%s role=%s phase=%s why=%s dist=%.2f target=%u\n",
            act,s.id,s.epoch,z.st.seq,kja_eai05::kind_name(z.st.kind),kja_eai05::role_name(in.role),
            kja_eai05::atk_name(z.st.atk),why,std::sqrt(in.tx*in.tx+in.ty*in.ty),key);
    };
    if(in.beast){
        if(o.howl||o.scatter||o.regroup)beastReport(0,"pack",o.howl?"howl":o.scatter?"scatter":"regroup");
        if(o.atk_changed>=0||o.emit||o.whiff||o.feint)
            beastReport(1,"combat",o.emit?"contact_candidate":o.whiff?"whiff":o.feint?"feint":"transition");
    }
    // Coordinator bookkeeping (it writes data; each brain decides: Game AI Uncovered p.209-210).
    if(c){auto& ce=c->e[i];
        ce.want=o.want_ticket&&!o.release_ticket;ce.in_view=in.in_view;ce.first=o.first;ce.committed=o.weight;
        ce.weight=((p.overlays&kja_eai05::O_LEADER)?1:0)+((p.overlays&kja_eai05::O_BOSS)?1:0);
        if(o.release_ticket&&ce.holder){ce.holder=false;ce.hold_since=-1;}
        if(o.planned_contact>=0)kja_eai05::coord_plan(*c,i,o.planned_contact);
        if(o.offscreen_commit){c->last_offscreen=level.time;++c->offscreen_commits;}
        if(o.howl)c->howl_until=level.time+kja_eai05::HowlConvergeMs;
        if(o.boss_window_ms>0)c->boss_window_until=level.time+o.boss_window_ms;
        if(o.rehook&&in.has_target)kja_eai05::coord_hook(*c,i,kja_eai05::bearing_deg(-in.tx,-in.ty),level.time,1500,true);
        if(ce.holder!=z.holder){z.holder=ce.holder;
            if(logOn)gi.Printf("ENEMYAI05 ticket %s target=%u pool=melee id=%08x holders=%d first=%d\n",ce.holder?"grant":"release",c->key,s.id,kja_eai05::coord_holders(*c),int(o.first));}}
    // One attack event per committed strike, at the contact frame (the bridge rolls it once; TEMPO01 may defend it).
    if(o.emit&&(!flyer09||in.visible)){const bool sent=in.has_target&&KJA_CombatBrainStrike(e,z.st.seq,t);if(c)kja_eai05::coord_contact(*c,i,level.time);
        if(logOn)gi.Printf("ENEMYAI05 strike id=%08x ep=%u seq=%u kind=%s target=%u dist=%.2f ang=%.0f -> %s\n",s.id,s.epoch,z.st.seq,kja_eai05::kind_name(z.st.kind),
            key,std::sqrt(in.tx*in.tx+in.ty*in.ty),std::fabs(kja_eai05::wrap180(kja_eai05::bearing_deg(in.tx,in.ty)-z.st.lock_face)),sent?"event":"not_sent");}
    if(logOn){
        const float d=std::sqrt(in.tx*in.tx+in.ty*in.ty);
        if(o.whiff)gi.Printf("ENEMYAI05 whiff id=%08x seq=%u kind=%s dist=%.2f ang=%.0f\n",s.id,z.st.seq,kja_eai05::kind_name(z.st.kind),
            d,std::fabs(kja_eai05::wrap180(kja_eai05::bearing_deg(in.tx,in.ty)-z.st.lock_face)));
        if(o.feint)gi.Printf("ENEMYAI05 feint id=%08x seq=%u dist=%.2f (no roll)\n",s.id,z.st.seq,d);
        if(o.atk_changed>=0&&(o.atk_changed==kja_eai05::A_TELL||o.atk_changed==kja_eai05::A_ACTIVE||o.atk_changed==kja_eai05::A_STAGGER))
            gi.Printf("ENEMYAI05 phase id=%08x ep=%u seq=%u atk=%s phase=%s ms=%d dist=%.2f ang=%.0f view=%s from=%s offscreen=%d target=%u\n",s.id,s.epoch,z.st.seq,
                kja_eai05::kind_name(z.st.kind),kja_eai05::atk_name(o.atk_changed),o.atk_changed==kja_eai05::A_TELL?z.st.tell_ms:
                o.atk_changed==kja_eai05::A_ACTIVE?z.st.active_ms:0,d,std::fabs(kja_eai05::wrap180(kja_eai05::bearing_deg(in.tx,in.ty)-in.yaw)),
                in.in_view?"in":"out",kja_eai05::atk_name(prevAtk),int(o.offscreen_commit),key);
        if(o.cue&&!(p.overlays&kja_eai05::O_MINE))gi.Printf("ENEMYAI05 cue id=%08x kind=%s dist=%.2f view_rel=%.0f (cue requested; native-clock Cannok waits for accepted sound + %d ms)\n",s.id,
            p.machine?"warning":"growl",d,in.view_rel_deg,kja_eai05::OffscreenCueMs);
        if(o.howl)gi.Printf("ENEMYAI05 howl id=%08x target=%u (pack converges %d ms)\n",s.id,key,kja_eai05::HowlConvergeMs);
        if(o.boss_window_ms>0)gi.Printf("ENEMYAI05 boss id=%08x phase=%d hp=%d/%d vuln_ms=%d\n",s.id,z.st.boss_phase,s.grant.hp,s.grant.max_hp,o.boss_window_ms);
        if(o.breakoff)gi.Printf("ENEMYAI05 breakoff id=%08x dist=%.2f (faced)\n",s.id,d);
        if(o.regroup||o.scatter)gi.Printf("ENEMYAI05 morale id=%08x event=%s\n",s.id,o.scatter?"scatter":"regroup");
        if(o.shield_changed>=0){static const char* sp[]={"none","press","overload","vent"};
            gi.Printf("ENEMYAI05 shield id=%08x state=%s -> %s\n",s.id,kja_eai05::shield_name(p.shield),sp[o.shield_changed&3]);}
    }
    // Facing: turn-rate cap (the K2 body takes this yaw, KJA_BrainBodyYaw). Movement: forward/right from the brain's world
    // direction at its K2 walk/run rate (feet do not slide), scaled by K2 slow/haste and the STEALTH01 cap. No buttons.
    // Obstacle detour for forward locomotion (protocol/kja_brainnav_ENEMYAI05_v004.h). ONE direction is
    // probed per think: the wanted line, or the current 45/90/135 deg detour; a detour also turns the body (no sideways
    // moonwalk).
    if(flyer09&&o.move){const auto& h=flyerHome(i);const float step09=o.speed*m*float(dt>0?dt:50)*.001f;
        if(!kja_e09::leash_allows(e->currentOrigin[0]+o.mx*step09,e->currentOrigin[1]+o.my*step09,h.x,h.y,12.f*m))o.move=false;}
    const bool circle53=(in.beast&kja_eai05::BeastFace)&&in.has_target&&
        (z.st.loco==kja_eai05::L_CIRCLE||(z.st.loco==kja_eai05::L_HOOK&&
          in.visible&&in.tx*in.tx+in.ty*in.ty<25.f));
    const bool dash53=((in.beast&kja_eai05::BeastLunge)&&z.st.kind==kja_eai05::K_GAP||
        (in.beast&kja_eai05::BeastBrute)&&z.st.kind==kja_eai05::K_CHARGE)&&kja_eai05::committed(z.st.atk)&&o.move;
    if(circle53){o.face=kja_eai05::bearing_deg(in.tx,in.ty);o.speed=std::min(o.speed,p.walk_mps);}
    float px=o.mx,py=o.my;bool detouring=false;const bool navMove=o.move&&o.speed>0.f&&!o.backward&&!dash53;
    if(navMove){detouring=kja_bnav::choose(z.nav,level.time,o.mx,o.my,px,py);if(detouring&&!circle53)o.face=kja_eai05::bearing_deg(px,py);}
    if(flyer09&&o.move){const auto& h=flyerHome(i);float scale09=1.f;if(s.grant.effects&KJA_NPC_E_SLOWED)scale09*=.5f;if(s.grant.effects&KJA_NPC_E_HASTED)scale09*=1.5f;
        const float step09=o.speed*m*float(dt>0?dt:50)*.001f*scale09;
        if(h.id!=s.id||!kja_e09::leash_allows(e->currentOrigin[0]+px*step09,e->currentOrigin[1]+py*step09,h.x,h.y,12.f*m))o.move=false;}
    if(x5.cap&&o.move&&o.speed>0.f&&kja_dm01_game::clampMove(e,i,px,py,o.speed*float(dt>0?dt:50)*.001f,floorM,"ENEMYAI05")
        &&px*px+py*py<1e-6f)o.move=false; // No inward step into the player / party contact floor
    const float next=kja_eai05::turn_step(cur,o.face,p.turn_dps,dt);
    z.yaw=next;cmd->angles[YAW]=ANGLE2SHORT(next)-e->client->ps.delta_angles[YAW];
    cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;e->client->ps.speed=0;
    if(circle53&&std::fabs(kja_eai05::wrap180(o.face-next))>kja_eai05::TurnFirstDeg){
        o.move=false;beastReport(2,"circle","turn_first");
    }
    if(o.move&&o.speed>0.f){
        vec3_t forward,right,ang={0,next,0},ahead,landed;AngleVectors(ang,forward,right,nullptr);
        bool ok=true,hold=false,freshProbe=false;
        // Trace budget (<= 2 per think): reuse a probe <= 150 ms old in a similar direction; probe (2 traces) only when no
        // trace ran yet this think and the LOS is not overdue; otherwise reuse a probe <= 300 ms old within 60 deg or skip one think.
        const float dot=px*z.probeX+py*z.probeY;
        const bool similar=level.time-z.probeAt<=150&&dot>=.866f;
        const bool losOverdue=in.has_target&&level.time-z.losAt>=750;
        if(detouring&&p.machine&&std::fabs(kja_eai05::wrap180(o.face-next))>kja_eai05::TurnFirstDeg)hold=true; // machines turn first
        else if(similar)ok=z.probeOk;
        else if(tracesThink==0&&!losOverdue){VectorCopy(e->currentOrigin,ahead);ahead[0]+=px*32.f;ahead[1]+=py*32.f;ok=probe(e,ahead,landed,physicalBody);
            z.probeOk=ok;z.probeAt=level.time;z.probeX=px;z.probeY=py;freshProbe=true;}
        else if(level.time-z.probeAt<=300&&dot>=.5f)ok=z.probeOk;
        else hold=true;
        if(freshProbe&&navMove){
            const kja_bnav::Result nr=kja_bnav::report(z.nav,level.time,ok,z.st.circle_sign);
            if(nr.started&&logOn)gi.Printf("ENEMYAI05 detour id=%08x side=%d deg=%.0f detours=%u\n",s.id,z.nav.side,
                kja_bnav::StepDeg[z.nav.step>0?z.nav.step-1:0],z.nav.detours);
            if(nr.blocked){z.blocked=true;
                if(nr.rehook&&c&&in.has_target)kja_eai05::coord_hook(*c,i,kja_eai05::bearing_deg(-in.tx,-in.ty),level.time,1500,true);
                if(logOn)gi.Printf("ENEMYAI05 stuck id=%08x stuck=%u rehook=%d (every detour blocked)\n",s.id,z.nav.stuck,int(nr.rehook&&c!=nullptr));}
            hold=!ok; // a failed fresh probe: the next think probes the next detour direction (no wall push)
        }
        if(circle53||dash53||(in.beast&&o.backward)){
            const bool retreat53=!circle53&&!dash53;
            beastReport(dash53?3u:retreat53?4u:2u,dash53?"dash":retreat53?"backstep":"circle",
                hold?(ok?"probe_wait":"blocked"):ok?(detouring?"detour_faced":"moving"):"blocked");
        }
        if(hold){}
        else if(!ok){if(!navMove)z.blocked=true;} // Forward moves wait for the detour verdict
        else{const vec3_t dir={px,py,0};VectorClear(e->client->ps.moveDir);
            float scale=1.f;if(s.grant.effects&KJA_NPC_E_SLOWED)scale*=.5f;if(s.grant.effects&KJA_NPC_E_HASTED)scale*=1.5f;
            e->client->ps.speed=int(KJA_StealthSpeed(e,o.speed*m*scale));
            cmd->forwardmove=(signed char)(DotProduct(dir,forward)*127.f);
            cmd->rightmove=(signed char)(DotProduct(dir,right)*127.f);}
    }
    if(in.has_target&&!losThink&&level.time-z.losAt>=kja_eai05::CoordTickMs&&tracesThink==0){ // LOS refresh for the next think
        z.losHidden=losHiddenNow(e,i,std::sqrt(in.tx*in.tx+in.ty*in.ty));z.losAt=level.time;}
    z.valid=true;
    if(logOn&&level.time>=z.statusAt){z.statusAt=level.time+5000;const auto& q=z.st;
        gi.Printf("ENEMYAI05 status slot=%d id=%08x brain=%s state=%s/%s kit=K%u shield=%s attempts=%u contacts=%u whiffs=%u tells=%u feints=%u staggers=%u denied=%u cap_denied=%u restarts=%u overloads=%u cues=%u offscreen=%u breakoffs=%u howls=%u boss_windows=%u regroups=%u scatters=%u venom=%u regen=%u charges=%u ticket=%d role=%s target=%u dist=%.1f hp=%d/%d detours=%u stuck=%u\n",
            i,s.id,kja_eai05::brain_name(p.brain),kja_eai05::loco_name(q.loco),kja_eai05::atk_name(q.atk),p.kit,kja_eai05::shield_name(p.shield),
            q.attempts,q.contacts,q.whiffs,q.tells,q.feints,q.staggers,q.denied,q.cap_denied,q.restarts,q.overloads,q.cues,q.offscreen_commits,q.breakoffs,
            q.howls,q.boss_windows,q.regroups,q.scatters,q.venom_waits,q.regen_rests,q.charges,c?int(c->e[i].holder):0,
            kja_eai05::role_name(in.role),key,in.has_target?std::sqrt(in.tx*in.tx+in.ty*in.ty):-1.f,s.grant.hp,s.grant.max_hp,z.nav.detours,z.nav.stuck);}
    // Perf (design 13): qpc bracket of this think (coordinator tick included); per-frame sum for the 7-slot p95.
    if(tracesThink>tracesMax)tracesMax=tracesThink;
    if(perfOn&&perfOn->integer){
        const float u=freq?float(double(kja_npc::now()-q0)*1e6/double(freq)):0.f;perf.add(u);
        if(perfFrame!=level.time){if(perfFrame>=0)framePerf.add(frameUs);perfFrame=level.time;frameUs=0.f;}frameUs+=u;
        if(level.time>=perfAt){perfAt=level.time+5000;int n=0;for(int k=0;k<int(KJA_NPC_SLOTS);++k)n+=owned(k);
            float md=0,p95=0,mx=0,fmd=0,fp95=0,fmx=0;perf.summary(md,p95,mx);framePerf.summary(fmd,fp95,fmx);
            const bool over=md>50.f||fp95>400.f||tracesMax>2;if(over)++overBudget;
            if(logOn)gi.Printf("ENEMYAI05 perf owned=%d samples=%u median_us=%.1f p95_us=%.1f max_us=%.1f frame_median_us=%.1f frame_p95_us=%.1f frame_max_us=%.1f traces_max=%d coord_hz=4 los_hz=4 budget=%s\n",
                n,perf.samples,md,p95,mx,fmd,fp95,fmx,tracesMax,over?"over":"ok");
            perf.clear();framePerf.clear();tracesMax=0;}
    }
}
// turret controller (stationary ENEMY02 grants; design 7.1 HEAVY turret mode, Level Up! P.443 laser sight) ----------
// The turret owns its trigger (kja_bfire::turret_think); the stock JKA attack bit is ignored for an ENEMYAI05 turret.
struct Turret { uint32_t id=0,epoch=0;kja_bfire::Turret c;float yaw=0.f;bool haveYaw=false;int lastThink=0;int statusAt=0;
    kja_blos::Verdict los;int losAt=-100000; };
Turret turret[KJA_NPC_SLOTS];
using kja_bfire::TurretLockMs;using kja_bfire::TurretBurst;using kja_bfire::TurretCoolMs;using kja_bfire::TurretTurnDps;
void turretCmd(gentity_t* e,usercmd_t* cmd,int i){
    Slot& s=slots[i];Turret& z=turret[i];
    if(z.id!=s.id||z.epoch!=s.epoch){z=Turret{};z.id=s.id;z.epoch=s.epoch;z.statusAt=level.time+5000;}
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;e->client->ps.speed=0;VectorClear(e->client->ps.moveDir);
    const bool marked=kja_eai05::ranged_brain(s.grant)==kja_eai05::RB_TURRET;
    if(!marked||!e->enemy||!e->enemy->client)return;
    gentity_t* t=e->enemy;
    const float want=kja_eai05::bearing_deg(t->currentOrigin[0]-e->currentOrigin[0],t->currentOrigin[1]-e->currentOrigin[1]);
    const float cur=z.haveYaw?z.yaw:e->client->ps.viewangles[YAW];const int dt=z.haveYaw?level.time-z.lastThink:0;z.lastThink=level.time;z.haveYaw=true;
    const float next=kja_eai05::turn_step(cur,want,TurretTurnDps,dt);z.yaw=next;float cmdYaw=next;
    if(level.time-z.losAt>=kja_eai05::CoordTickMs){int tr=0; // LOS at 4 Hz
        if(kja_blos_game::on())z.los=kja_blos_game::check(e,t,e->currentOrigin,tr);else{z.los=kja_blos::Verdict{};z.los.visible=!trooperHidden(e,e->currentOrigin);}
        z.losAt=level.time;}
    const int w=e->client->ps.weapon;
    const kja_bfire::TurretOut r=kja_bfire::turret_think(z.c,level.time,kja_eai05::wrap180(want-next),z.los.visible,kja_aid02_game::weaponReady(e),
        kja_bfire::gap_ms(kja_bfire::RB_TURRET,w>WP_NONE&&w<WP_NUM_WEAPONS?weaponData[w].fireTime:0));
    cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    if(r.press){
        vec3_t muzzle,aim,dir,ang;CalcEntitySpot(e,SPOT_WEAPON,muzzle);
        if(z.los.visible&&z.los.sample!=kja_blos::S_NONE){aim[0]=z.los.aim[0];aim[1]=z.los.aim[1];aim[2]=z.los.aim[2];}
        else{float pt[3];kja_blos::sample(kja_blos_game::hull(t),kja_blos::S_UPPER,pt);aim[0]=pt[0];aim[1]=pt[1];aim[2]=pt[2];}
        VectorSubtract(aim,muzzle,dir);vectoangles(dir,ang);cmdYaw=ang[YAW];
        cmd->angles[PITCH]=ANGLE2SHORT(ang[PITCH])-e->client->ps.delta_angles[PITCH];cmd->buttons|=BUTTON_ATTACK;
        if(r.first&&logging&&logging->integer)gi.Printf("ENEMYAI05 turret fire slot=%d id=%08x ep=%u first_ms=%d aim=%s\n",i,s.id,s.epoch,r.first_ms,kja_blos::sample_name(z.los.sample));}
    cmd->angles[YAW]=ANGLE2SHORT(cmdYaw)-e->client->ps.delta_angles[YAW];
    if(logging&&logging->integer&&level.time>=z.statusAt){z.statusAt=level.time+5000;
        gi.Printf("ENEMYAI05 turret slot=%d id=%08x bursts=%u held=%u locked=%d lock_ms=%d burst=%d cool_ms=%d fire=brain presses=%u first_ms=%d los=%d hidden=%u\n",i,s.id,
            z.c.bursts,z.c.held,int(z.c.locked),TurretLockMs,TurretBurst,TurretCoolMs,z.c.presses,z.c.first_shot>=0?z.c.first_shot-z.c.entered:-1,int(z.los.visible),z.c.hidden);}
}
bool turretAiming(int i){const Turret& z=turret[i];return z.id==slots[i].id&&z.epoch==slots[i].epoch&&level.time<z.c.lock_until&&level.time-z.lastThink<=500;}
}
// kja_eai05 0 makes it hold (no strikes, no
// movement), it never falls through to KJA_NpcBrawler or the stock JKA behaviour sets.
bool KJA_NpcBrain(const gentity_t* e){const int i=slotIndex(e);return i>=0&&kja_eai05_game::owned(i);}
void KJA_NpcBrainCmd(gentity_t* e,usercmd_t* cmd){
    const int i=slotIndex(e);if(!cmd||!e||!e->client||!e->NPC||i<0||!kja_eai05_game::owned(i))return;
    if(!kja_eai05_game::on()||!usable){cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;e->client->ps.speed=0;
        VectorClear(e->client->ps.moveDir);e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;return;}
    kja_eai05_game::command(e,cmd,i);
}
void KJA_NpcTurretCmd(gentity_t* e,usercmd_t* cmd){const int i=slotIndex(e);if(i>=0&&cmd&&e&&e->client)kja_eai05_game::turretCmd(e,cmd,i);}
void KJA_BrainReleased(int slot,uint32_t reason){kja_eai05_game::released(slot,reason);}
// statusFor (anonymous namespace, earlier in this file) reports the brain word and yaw to K2; ENEMYAI05 ranged grants report
// their aim-settle / spin-up word and turrets their laser-lock word, so the K2 body holds the aim clip.
int32_t KJA_BrainStatusWord(int slot){
    if(const int32_t w=kja_eai05_game::word(slot))return w;
    if(const int32_t a=kja_aid02_game::aim_word(slot))return a;
    if(slot>=0&&slot<int(KJA_NPC_SLOTS)&&kja_eai05_game::turretAiming(slot))
        return kja_eai05::word_of(kja_eai05::A_TELL,kja_eai05::L_HOLD,kja_eai05::K_AIM,false,0);
    return 0;
}
bool KJA_BrainBodyYaw(int slot,float& yaw_rad){return kja_eai05_game::body_yaw(slot,yaw_rad);}

int KJA_BrainCommittedOn(int targetNum){
    const uint32_t key=uint32_t(targetNum+1);
    int n=0;
    for(int k=0;k<kja_eai05::MaxTargets;++k){
        const auto& c=kja_eai05_game::coords.c[k];
        if(!c.key||(targetNum>=0&&c.key!=key))continue;
        for(int j=0;j<int(KJA_NPC_SLOTS);++j)
            if(c.e[j].active&&kja_eai05_game::owned(j)&&c.e[j].id==slots[j].id&&
                c.e[j].epoch==slots[j].epoch&&!slots[j].held&&!slots[j].frozen)n+=c.e[j].committed;
    }
    return n;
}
// Q4 aim policy (NPC_utils.cpp CalcEntitySpot): with the T3-M4 body (PLAYDROID01) aim at origin + viewheight instead of the
// humanoid tag_head eyePoint above the 1.04 m hull. kja_eai05_t3aim 0 = off, 1 = only when the shooter is an
// ENEMYAI05 ranged grant (default; HK/humanoid shooters unchanged), 2 = every shooter.
bool KJA_T3AimHull(const gentity_t* target){
    if(!target||!KJA_DroidActive(const_cast<gentity_t*>(target)))return false;
    kja_eai05_game::cvars();const int mode=kja_eai05_game::t3aim?kja_eai05_game::t3aim->integer:1;
    if(mode<=0)return false;if(mode>=2)return true;
    const int i=NPC?slotIndex(NPC):-1;
    return i>=0&&slots[i].state==KJA_NPC_JA_ACTIVE&&kja_eai05::ranged_brain(slots[i].grant)!=kja_eai05::RB_NONE;
}

// Separate optional clock, read/published at the same boundaries as the existing NPC snapshots.
void KJA_BrainMotionRead(){
    using namespace kja_eai05_game;motion_fresh=false;
    if(!motion_map.open())return;kja_bmotion::Host h{};
    if(kja_bmotion::read(motion_map.data->host,h)&&usable&&h.host_epoch==k2.host_epoch&&h.session==ja.producer_session&&
       kja_bmotion::fresh(h.qpc,kja_npc::now(),kja_npc::frequency())){motion_host=h;motion_fresh=true;}
}
void KJA_BrainMotionPublish(uint32_t frame,uint64_t qpc){
    using namespace kja_eai05_game;if(!motion_map.data)return;
    kja_bmotion::Peer p{};p.host_epoch=k2.host_epoch;p.session=ja.producer_session;p.frame=frame;p.qpc=qpc;
    for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(usable&&owned(i)&&fresh(i)){
        const auto& z=glue[i];const auto& s=slots[i];auto& ph=p.slot[i];
        ph.key={s.id,s.generation,s.epoch,z.st.seq,z.st.restarts};
        ph.atk=uint32_t(z.st.atk);ph.kind=uint32_t(z.st.kind);
        ph.cue_serial=z.st.cue_on&&z.st.cue_at>=0?z.st.cues:0;
        ph.tell_ms=uint32_t(z.st.tell_ms>0?z.st.tell_ms:0);ph.active_ms=uint32_t(z.st.active_ms>0?z.st.active_ms:0);
    }
    kja_bmotion::write(motion_map.data->peer,p);
}
void KJA_BrainMotionClose(){
    kja_eai05_game::motion_map.close();kja_eai05_game::motion_host={};kja_eai05_game::motion_fresh=false;
}
