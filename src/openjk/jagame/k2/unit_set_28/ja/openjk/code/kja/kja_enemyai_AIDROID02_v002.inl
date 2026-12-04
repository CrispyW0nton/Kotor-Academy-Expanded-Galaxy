// AIDROID02 v002 (Claude 2026-10-08, ENEMYAI05 v003 behaviour-lens repair): successor of kja_enemyai_AIDROID02_v001.inl
// (included ONCE by kja_npc_ENEMY01_v002_STEALTH01_v005.cpp in its place, right after kja_enemyai_ENEMYAI04_v001.inl, so it
// uses that translation unit's slots[], dbg, live(), trooperHidden() and kja_eai04_game::walkable()/unitsPerMetre()).
// Grants WITHOUT the ENEMYAI05 extension word (HK-50/51, humanoid deliberate profiles) run exactly the v001 code path:
// stock JKA attack bit filtered by kja_aid02::step(), trooperHidden() LOS, viewangles yaw.
// ENEMYAI05 ranged grants (GUNNER/HEAVY/HOVER; v003 also those without a deliberate tactics entry, e.g. trooper_blaster war
// droids, with the AIDROID02 defaults) are now owned end to end:
//   * LOS = kja_blos (protocol/kja_brainlos_ENEMYAI05_v003.h): muzzle height -> the target's real hull (upper 85 %, centre
//     50 %), mask SOLID|SHOTCLIP|BODY, a hit on the target counts, an embedded start never sees; also used by the leg search.
//     cvar kja_eai05_los 0 = the v013 trooperHidden() for these grants too.
//   * FIRE = kja_bfire::think (protocol/kja_brainfire_ENEMYAI05_v003.h): the brain decides every shot (settle/spin-up,
//     burst windows with a per-shot gap, cooldown, 3 fire tickets per target, HOVER dart windows); the stock bit is
//     ignored. On a press think the hidden JA body's view yaw+pitch point exactly at the visible LOS point (the K2 body keeps
//     the turn-capped yaw, KJA_Aid02BodyYaw), so the JA projectile enters the target hull K2 then rolls (BLASTER01 contact).
// Logs (gi.Printf, "AIDROID02 " prefix; cvar kja_aidroid02_log 1 = default, 0 = silent; kja_npc_debug adds a debug line):
//   v001 lines unchanged (active, leg, status, flinch, blocked); status gains for ENEMYAI05 grants
//     "... e5=<rb> settles=.. tickets_denied=.. darts=.. fire=brain presses=.. first_ms=.. los=v3 src_dz=.. wpn_wait=.."
//   AIDROID02 fire slot=.. id=.. ep=.. first_ms=.. dist=.. aim=upper|centre e5=..        (first shot of each grant)
//   AIDROID02 los slot=.. id=.. vis=0|1 by=world|ent<n>|none start_blocked=.. frac=.. sample=.. src_dz=.. dst_z=.. dist=..
//                                                         (every visibility change, and every 10 s while hidden)
#include "kja_enemyai_AIDROID02_v001.h"
#include "droidlive53_wire_v001.h" // DROIDLIVE53
#include "kja_brainfire_ENEMYAI05_v003.h"
#include "kja_brainlos_ENEMYAI05_v003.h"
#include "droidai13s_think_DROIDAI13S_v001.h"
#include "kja_droid_policy_DROIDAI02_v002.h"
#include "protocol/hktactics147_policy_v001.h"
#include "hkmobile148_policy_v001.h"
#include "hkrealtime148_policy_v001.h"
#include "hktactic181_policy_v001.h"
extern float G_GroundDistance(gentity_t*);
extern saberMoveName_t G_PickAutoMultiKick(gentity_t*,qboolean,qboolean);
extern qboolean G_ControlledByPlayer(gentity_t*);
extern qboolean PM_FlippingAnim(int);
extern qboolean PM_LockedAnim(int);
#include "bhkitbeta_policy_v001.h"
bool KJA_CombatRangedBash(gentity_t*,unsigned,gentity_t*,const vec3_t);
bool KJA_RangedAI02KitBusy(gentity_t*);
bool KJA_HeatNpcGate(gentity_t* ent,bool reckless,float* gapScale); // HEAT01 v001 (kja_heat_HEAT01_v001.inl, combat TU)
void KJA_HeatNpcShot(gentity_t* ent);
// ENEMYAI05 v004 (v017 lane): committed melee weight of the ENEMYAI05 brains on target entity `targetNum` (shared attack pool,
// kja_bpool); defined in kja_enemyai05_ENEMYAI05_v003.inl, which this translation unit includes after this file.
int KJA_BrainCommittedOn(int targetNum);
#include "hk50ai02_bash_adapter_v002.h"
int KJA_RangedAI02FireSeats(int,int);
int KJA_EnemyKitSeats(int,int);
int KJA_RangedAI02GlobalLimit();
int KJA_RangedAI02GlobalUsed(int);
bool KJA_RangedAI02MoveGoal(int,vec3_t);
bool KJA_RegularDroidClose(gentity_t*,float,bool,bool,bool&,bool&);
bool KJA_DroidTac53Close(gentity_t*,float,bool,bool,bool,float,bool&,float&); // DROIDTAC53
// ---- ENEMYAI05 v003 LOS glue (also used by kja_enemyai05_ENEMYAI05_v003.inl) ----------------------------------------------
namespace kja_blos_game {
cvar_t* mode=nullptr;
bool on(){if(!mode)mode=gi.cvar("kja_eai05_los","1",CVAR_ARCHIVE);return mode&&mode->integer!=0;}
kja_blos::Hull hull(const gentity_t* g){kja_blos::Hull h;for(int k=0;k<3;++k){h.o[k]=g->currentOrigin[k];h.mn[k]=g->mins[k];h.mx[k]=g->maxs[k];}return h;}
// Muzzle height above the origin when JA computed the muzzle in the last two frames, else the view height.
float srcDz(gentity_t* e){
    float want=e->client?float(e->client->ps.viewheight):0.f;
    if(e->client&&e->client->renderInfo.mPCalcTime>=level.time-2*FRAMETIME)want=e->client->renderInfo.muzzlePoint[2]-e->currentOrigin[2];
    return kja_blos::source_dz(hull(e),want);
}
// e looks from origin `at` (where it stands or would stand) at target t. Adds the traces used (<= 2) to `traces`.
kja_blos::Verdict check(gentity_t* e,const gentity_t* t,const vec3_t at,int& traces){
    kja_blos::Verdict v;if(!e||!t||!t->inuse)return v;
    const int self=e->s.number;
    auto tr=[self](const float a[3],const float b[3]){
        trace_t r;vec3_t s0={a[0],a[1],a[2]},s1={b[0],b[1],b[2]};
        gi.trace(&r,s0,vec3_origin,vec3_origin,s1,self,MASK_SOLID|CONTENTS_SHOTCLIP|CONTENTS_BODY,G2_NOCOLLIDE,0);
        kja_blos::Hit h;h.fraction=r.fraction;h.startsolid=r.startsolid!=0;h.allsolid=r.allsolid!=0;
        h.entity=r.fraction>=1.f&&!r.startsolid?-1:r.entityNum==ENTITYNUM_WORLD||r.entityNum==ENTITYNUM_NONE?-2:r.entityNum;return h;};
    const float a[3]={at[0],at[1],at[2]};
    v=kja_blos::check(a,srcDz(e),hull(t),t->s.number,tr);traces+=v.traces;return v;
}
// true = hidden. v003 rule when kja_eai05_los is on, else the v013 trooperHidden() (e->enemy).
bool hidden(gentity_t* e,const vec3_t at,int& traces){
    if(!on()||!e->enemy){++traces;return trooperHidden(e,at);}
    return !check(e,e->enemy,at,traces).visible;
}
void byName(const kja_blos::Verdict& v,char (&out)[24]){
    if(v.visible||v.blocker==-1)Com_sprintf(out,sizeof(out),"none");
    else if(v.blocker==-2)Com_sprintf(out,sizeof(out),"world");
    else Com_sprintf(out,sizeof(out),"ent%d",v.blocker);
}
}
namespace { bool hkai148Read(int,const Slot&,kja_calo::Host&); }
#include "droidgear53_peer_api_v001.h" // DROIDGEAR53
namespace kja_aid02_game {
int hkValue(const char* name,const char* fallback,int low,int high){
    return std::clamp(gi.cvar(name,fallback,0)->integer,low,high);
}
struct Glue {
    hk147::Lane hkLane;
    hk148::Motion hkMotion;
    hktactic181::Tactics hkTactics;
    hkfists181::Repertoire hkFists;
    kja_unarmed13r::Motion hkFistsCadence;
    bool hkStrikeTried=false, hkResumePending=false;
    int hkSweepPart=3,hkSweepAt=0;
    float hkSweepYaw=0.f;
    uint32_t hkRetreatCue=0;
    float hkRetreatStart=0.f,hkResumeRange=0.f;
    hkreal148::Gun hkGun;
    hk147::Move hkDecision=hk147::Move::hold;
    bool droidLock50=false;
    int hkTarget=-1,hkClearSince=-1,hkFlameArmed=-1,hkFlameRetry=0,hkFlameRecovery=0;
    uint32_t hkTargetId=0,hkTargetGen=0;
    vec3_t hkLegOrigin{};
    bool hkAnnounced=false;
    int hkHitUntil=0;
    bool hkHeavyHit=false;
    kja_hkai01::Clip hkPose=kja_hkai01::Clip::none;
    kja_hk50ai02::Close hkClose=kja_hk50ai02::Close::Normal;
    kja_aid02::State st;uint32_t id=0,epoch=0;bool valid=false,announced=false,haveGoal=false,blocked=false,haveYaw=false;
    kja_d13_think::Memory d13; // DROIDAI13S identity/target and reason log state
    kja_droid02::State machine02;
    int droid53_pulse[kja_droid53::Count]{};
    int droid53_stagger_until=0,droid53_rearm=0;
    kja_hk50ai::Retreat retreat;
    kja_hk50ai::Role hkRole=kja_hk50ai::Role::Solo;
    kja_bfire::State fs;bool settling=false;                     // ENEMYAI05 v003: brain-owned fire (tickets, darts, settles)
    kja_blos::Verdict los;bool losSeen=false,losVis=false;int losLogAt=0;   // ENEMYAI05 v003 LOS (last verdict + log state)
    vec3_t goal{};float yaw=0.f;int lastThink=0;vec3_t lastOrigin{};bool haveOrigin=false;
    float moved=0.f,yawTravel=0.f,maxTurn=0.f,minGap=1e9f;int statusAt=0,lastHp=0,flinchLogAt=0;uint32_t failedLogged=0;
};
Glue glue[KJA_NPC_SLOTS];
cvar_t *enabled=nullptr,*logging=nullptr;
bool on(){if(!enabled){enabled=gi.cvar("kja_aidroid02","1",0);logging=gi.cvar("kja_aidroid02_log","1",0);}return enabled&&enabled->integer;}
// v003: an ENEMYAI05 ranged grant is owned even without the Deliberate bit (it then runs the AIDROID02 defaults); stationary
// grants (turrets) stay with the turret controller.
bool e5Grant(const kja_npc_grant& g){return kja_eai05::ranged_brain(g)!=kja_eai05::RB_NONE&&!kja_eai05::stationary(g);}
const kja_droid02::Profile* profile02(const kja_npc_grant& g){
    if(!kja_d13::droid02(g.reserved[2])||kja_companion::ally(g)||!droid13Profile(g))return nullptr;
    static cvar_t* enabled02=gi.cvar("kja_droidai02","0",CVAR_ARCHIVE);
    return enabled02&&enabled02->integer==1?kja_droid02::find(kja_d13::code(g.reserved[2])):nullptr;
}
void interrupt02(int i){
    Glue& z=glue[i];
    const Slot& s=slots[i];
    if(!z.valid||z.id!=s.id||z.epoch!=s.epoch||!profile02(s.grant))return;
    z.machine02.phase=kja_droid02::disabled;
    z.settling=false;
    z.haveGoal=false;
    z.st.mode=kja_aid02::M_STANCE;
    kja_d13_think::end_burst(z.st,z.fs);
}
kja_droid02::SquadTurn squad02(int self,const gentity_t* target,float units,unsigned turn_ms){
    unsigned count=1,rank=0;
    const Slot& actor=slots[self];
    for(int j=0;j<int(KJA_NPC_SLOTS);++j){
        const Slot& peer=slots[j];
        if(j==self||peer.held||peer.frozen||peer.grant.hp<=0||!peer.ent||!live(peer)||
           peer.state!=KJA_NPC_JA_ACTIVE||peer.ent->enemy!=target||!profile02(peer.grant))continue;
        if(Distance(peer.ent->currentOrigin,target->currentOrigin)>16.f*units)continue;
        ++count;
        if(peer.id<actor.id)++rank;
    }
    return kja_droid02::squad(count,rank,unsigned(level.time)/turn_ms);
}
bool owned(int i){
    if(i<0||i>=int(KJA_NPC_SLOTS))return false;const Slot& s=slots[i];
    return (kja_aid02::active(s.grant.flags)||e5Grant(s.grant))&&!kja_companion::ally(s.grant)&&kja_enemy02::valid(s.grant);
}
bool liveGlue(int j){const Glue& z=glue[j];const Slot& s=slots[j];
    return z.valid&&z.id==s.id&&z.epoch==s.epoch&&s.state==KJA_NPC_JA_ACTIVE&&level.time-z.lastThink<=500;}
// Fire tickets held on `target` by OTHER live ENEMYAI05 brains (a released or re-granted slot never keeps one: v003).
kja_d13::HkStage hkStage(const Slot& s){return kja_d13::hk_stage(s.grant.reserved[2]);}
// Group only active neighbors already engaging the same opponent.
struct SquadAssignment {
    kja_hk50ai::Role role=kja_hk50ai::Role::Solo;
    bool can_move=true;
    int side=0;
};
SquadAssignment squadRole(int self,gentity_t* e,const kja_hk50ai::Settings& cfg,float upm,float radius=16.f){
    const Slot& s=slots[self];
    if(!e->enemy||s.grant.hp<=0)return {};
    int members[KJA_NPC_SLOTS]={self};
    unsigned count=1;
    for(int j=0;j<int(KJA_NPC_SLOTS);++j){
        const Slot& peer=slots[j];
        if(j==self||peer.held||peer.frozen||peer.grant.hp<=0||!peer.ent||!live(peer)||
           !liveGlue(j)||hkStage(peer)!=hkStage(s)||!droid13Profile(peer.grant)||
           peer.ent->enemy!=e->enemy)continue;
        if(kja_hkai01::tagged(peer.grant.reserved[2])!=kja_hkai01::tagged(s.grant.reserved[2]))continue;
        if(Distance(peer.ent->currentOrigin,e->enemy->currentOrigin)>radius*upm)continue;
        members[count++]=j;
    }
    if(count<2)return {};
    std::sort(members,members+count,[](int a,int b){return slots[a].id<slots[b].id;});
    const unsigned rank=unsigned(std::find(members,members+count,self)-members);
    const unsigned turn=unsigned(level.time)/unsigned(cfg.role_ms);
    const auto role=kja_hk50ai::role(count,rank,turn);
    const auto& lead=glue[members[kja_hk50ai02::lead(count,turn)]];
    const bool firing=lead.fs.ticket||(lead.st.shots_total>0&&level.time-lead.fs.last_shot<=750);
    return {role,kja_hk50ai::voluntary(role)&&firing&&lead.los.visible&&lead.st.mode==kja_aid02::M_STANCE,
        kja_hkai01::flank_side(count,rank,turn)};
}
int fireHolders(int target,int self){
    int n=KJA_RangedAI02FireSeats(target,self)+KJA_EnemyKitSeats(target,self);for(int j=0;j<int(KJA_NPC_SLOTS);++j)
        if(j!=self&&liveGlue(j)&&glue[j].fs.ticket&&(target<0||glue[j].fs.target==target)&&level.time-glue[j].fs.since<=kja_bfire::FireTicketMaxMs)++n;
    return n;
}
// The yaw the K2 body should show for slot i (radians); false = keep the JKA legs yaw (not a deliberate droid / not thinking).
bool body_yaw(int i,float& yaw_rad){
    if(!owned(i))return false;const Glue& z=glue[i];const Slot& s=slots[i];
    if(!kja_hkai01::tagged(s.grant.reserved[2])&&!on())return false;
    if(!z.valid||!z.haveYaw||z.id!=s.id||z.epoch!=s.epoch||level.time-z.lastThink>500)return false;
    yaw_rad=z.yaw*float(M_PI)/180.f;return true;
}
// Leg goal search: a ring of 12 bearings x 2-3 radii around the droid, traced walkable (hull sweep + floor) and visible,
// scored by kja_aid02::score (claimed goals of the other deliberate droids are occupied points). v003: ENEMYAI05 grants test
// visibility with the v003 LOS from each candidate point (v001 trooperHidden otherwise).
bool search(gentity_t* e,int self,const kja_aid02::Params& p,int why,const kja_aid02::In& in,vec3_t best,float& legM,float& turnDeg,bool e5,bool hk,bool retreat,int side,bool hunt53){
    const float m=kja_eai04_game::unitsPerMetre();
    static const float closeR[]={2.f,3.f},farR[]={2.f,3.f,4.f},losR[]={1.5f,2.5f,4.f},sideR[]={1.5f,2.25f,3.f};
    const float* radii=why==kja_aid02::W_CLOSE?closeR:why==kja_aid02::W_FAR?farR:why==kja_aid02::W_LOS?losR:sideR;
    const int nr=why==kja_aid02::W_CLOSE?2:3;
    kja_aid02::Neighbor claimed[KJA_NPC_SLOTS];int nc=0;
    for(int j=0;j<int(KJA_NPC_SLOTS);++j){
        if(j==self)continue;
        vec3_t rangedGoal;
        if(KJA_RangedAI02MoveGoal(j,rangedGoal)){
            claimed[nc].x=(rangedGoal[0]-e->currentOrigin[0])/m;
            claimed[nc].y=(rangedGoal[1]-e->currentOrigin[1])/m;++nc;continue;
        }
        if(!glue[j].haveGoal||!glue[j].valid||glue[j].st.mode!=kja_aid02::M_LEG||(droid13Profile(slots[self].grant)&&!liveGlue(j)))continue;
        claimed[nc].x=(glue[j].goal[0]-e->currentOrigin[0])/m;claimed[nc].y=(glue[j].goal[1]-e->currentOrigin[1])/m;++nc;}
    float bestS=-1e8f;bool found=false;
    for(int r=0;r<nr;++r)for(int k=0;k<12;++k){
        const float a=float(k)*float(M_PI)/6.f;vec3_t at,landed;VectorCopy(e->currentOrigin,at);
        at[0]+=cosf(a)*radii[r]*m;at[1]+=sinf(a)*radii[r]*m;
        kja_aid02::Cand c;c.walkable=kja_eai04_game::walkable(e,at,landed);
        bool solidCover=false;
        if(c.walkable){
            c.x=(landed[0]-e->currentOrigin[0])/m;c.y=(landed[1]-e->currentOrigin[1])/m;
            int tr=0;
            if(hk&&e5){
                const auto atGoal=kja_blos_game::check(e,e->enemy,landed,tr);
                c.visible=atGoal.visible;
                solidCover=!atGoal.visible&&!atGoal.start_blocked&&atGoal.blocker==-2;
                if((why==kja_aid02::W_LANE||why==kja_aid02::W_CROWD)&&!c.visible)continue;
            }else c.visible=e5?!kja_blos_game::hidden(e,landed,tr):!trooperHidden(e,landed);
        }
        if(profile02(slots[self].grant)&&c.walkable&&!hunt53){
            const float targetLength=std::hypot(in.tx,in.ty);
            const float legLength=std::hypot(c.x,c.y);
            const float radial=c.x*in.tx+c.y*in.ty;
            if(targetLength>.01f&&legLength>.01f&&fabsf(radial)<.83f*targetLength*legLength)continue;
        }
        float sc=droid13Profile(slots[self].grant)?kja_d13_think::score(p,why,c,in,claimed,nc):kja_aid02::score(p,why,c,in,claimed,nc);
        if(hk&&sc>-1e8f)sc+=kja_hk50ai::goal_bonus(why,retreat,solidCover,c,in);
        if(sc>-1e8f&&side&&(why==kja_aid02::W_LANE||why==kja_aid02::W_CROWD)){
            const float d=std::hypot(in.tx,in.ty);
            if(d>0.01f)sc+=float(side)*(in.tx*c.y-in.ty*c.x)/d*2.5f;
        }
        if(sc>bestS){bestS=sc;VectorCopy(landed,best);found=true;legM=sqrtf(c.x*c.x+c.y*c.y);
            turnDeg=fabsf(kja_aid02::wrap180(kja_aid02::bearing_deg(c.x,c.y)-in.yaw));}
    }
    return found;
}
// The JA weapon can fire this think (NPCs never raise weaponTime; fireDelay holds delayed weapons; no raise/drop).
bool weaponReady(const gentity_t* e){
    const playerState_t& ps=e->client->ps;
    return ps.weapon>WP_NONE&&ps.weaponTime<=0&&e->client->fireDelay<=0&&ps.weaponstate!=WEAPON_RAISING&&ps.weaponstate!=WEAPON_DROPPING;
}
#include "hktactics147_ja_v001.inl"
#include "droidlive53_peer_v001.inl"
bool command147(gentity_t* e,usercmd_t* cmd,int i){
    auto& s=slots[i];
    if(!kja_hkai01::tagged(s.grant.reserved[2]) || !e5Grant(s.grant) ||
       kja_companion::ally(s.grant) || !kja_enemy02::valid(s.grant))return false;
    auto& z=glue[i];
    if(z.id!=s.id || z.epoch!=s.epoch) {
        z=Glue{};z.id=s.id;z.epoch=s.epoch;z.lastHp=s.grant.hp;
    }
    const bool handled=hk147game::command(e,cmd,i,z);
    if(handled)droidlive53::hkObserve(e,cmd,i,z);
    return handled;
}
// Returns true when AIDROID02 owns this think (the caller then skips ENEMYAI04 v001 and the ENEMY02 strafe/cover/jump code).
bool command(gentity_t* e,usercmd_t* cmd,int i){
    if(!cmd||!e||!e->client||!e->NPC||!e->enemy||!e->enemy->client||!owned(i)||!on())return false;
    Slot& s=slots[i];Glue& z=glue[i];
    if(z.id!=s.id||z.epoch!=s.epoch){z=Glue{};z.id=s.id;z.epoch=s.epoch;z.st.id=s.id;z.st.epoch=s.epoch;} // a new grant starts clean
    const unsigned rb=kja_eai05::ranged_brain(s.grant);const bool e5=rb!=kja_eai05::RB_NONE;
    // v003: an ENEMYAI05 ranged grant without a deliberate tactics entry runs the AIDROID02 defaults (8 m, 3 x, 1.5 s, 90 deg/s).
    kja_aid02::Params p=kja_aid02::active(s.grant.flags)?kja_aid02::unpack(s.grant.flags,kja_enemy02::interval(s.grant),s.grant.reserved[3]>>16):kja_aid02::Params{};
    const auto* d13=droid13Profile(s.grant);const unsigned tier13=kja_d13::tier_word(s.grant.reserved[2]);
    if(d13)kja_d13_think::params(p,*d13,tier13);
    else if(e5)kja_bfire::apply_knobs(p,rb,s.grant.hp,s.grant.max_hp);
    if(kja_e07::machine(s.grant))p.base.react=false; // light HP loss never starts the machine's flinch state
    // DROIDMELEE01 v001 G4/G1: the capability bits of the ENEMYAI05 extension word (absent = v004 behaviour).
    const kja_eai05::Ext x5=kja_eai05::ext_unpack(s.grant.profile_id);const float floorM=kja_eai05::ext_floor_m(x5);
    if(x5.cap)p.standoff_min_m=kja_eai05::ext_standoff_m(x5);
    const auto* machine=e5?profile02(s.grant):nullptr;
    kja_droid02::Timing timing02{};
    if(machine){
        timing02=kja_droid02::timing(*machine,tier13);
        p.base.range_m=machine->range_m;p.base.band_m=machine->band_m;
        p.base.burst=timing02.burst;p.base.cooldown_ms=timing02.cooldown_ms;
        p.turn_dps=machine->turn_dps;p.move_mps=machine->walk_mps;
        p.settle_ms=0;
        if(p.standoff_min_m<machine->standoff_m)p.standoff_min_m=machine->standoff_m;
    }
    struct DroidTune50 {float range,band;unsigned burst,cooldown;int settle,cover_hp;bool dart;};
    // Existing turn cap, LOS legs, walkability, and fire tickets still own motion.
    constexpr DroidTune50 tuning50[]={
        {}, {7.f,2.f,3,850,280,0,true}, {11.f,3.f,4,1200,370,30,false},
        {7.f,2.f,2,1350,430,0,false}, {8.f,2.5f,2,1100,390,0,false},
        {12.f,3.f,1,1600,580,25,false}, {10.f,3.f,3,1000,320,0,false},
        {9.f,2.5f,2,850,270,0,true}, {15.f,4.f,1,2300,900,35,false},
    };
    const unsigned family50=kja_enemy02::droid_family(s.grant);
    const auto& tune50=tuning50[family50<sizeof(tuning50)/sizeof(*tuning50)?family50:0];
    if(tune50.burst){
        p.base.range_m=tune50.range;p.base.band_m=tune50.band;
        p.base.burst=tune50.burst;p.base.cooldown_ms=tune50.cooldown;
        p.settle_ms=tune50.settle;
        if(machine){timing02.burst=tune50.burst;timing02.cooldown_ms=tune50.cooldown;}
    }
    const bool cover50=d13&&tune50.cover_hp>0;
    const bool ordinary53=e5&&kja_e07::machine(s.grant)&&
        !(s.grant.flags&KJA_NPC_G_BOSS)&&!kja_eai05::stationary(s.grant)&&
        !kja_hkai01::tagged(s.grant.reserved[2])&&!(d13&&d13->code==4);
    const bool burst53=ordinary53&&(k2.flags&kja_droid53::host_bit(kja_droid53::Burst));
    const bool hunt53=ordinary53&&(k2.flags&kja_droid53::host_bit(kja_droid53::Hunt));
    const bool stagger53=ordinary53&&(k2.flags&kja_droid53::host_bit(kja_droid53::Stagger));
    if(burst53){
        p.base.burst=family50==kja_enemy02::Heavy?1u:std::clamp(p.base.burst,2u,3u);
        if(machine){
            timing02.burst=p.base.burst;
            timing02.tell_ms=std::max(timing02.tell_ms,450u);
        }
    }
    const float m=kja_eai04_game::unitsPerMetre();
    // DROIDLIVE53: use the effective peer cadence after DROIDAI02, DROIDFX50 and DROIDBEH53.
    const auto liveFamily=kja_droidlive::family(s.grant.k2_defense);
    if ((k2.flags&kja_droidlive::On)&&e5&&liveFamily&&kja_e07::machine(s.grant)&&
        !kja_hkai01::tagged(s.grant.reserved[2])) {
        const auto weapon=e->client->ps.weapon;
        auto gap=kja_bfire::gap_ms(rb,weapon>WP_NONE&&weapon<WP_NUM_WEAPONS?weaponData[weapon].fireTime:0);
        if(d13)gap=std::max(gap,kja_d13::skill(tier13).gap_ms);
        return droidlive53::command(e,cmd,i,z,p,liveFamily,unsigned(gap),rb);
    }
    const bool logOn=logging&&logging->integer,debug=dbg&&dbg->integer;
    // v003 (ENEMYAI05 grants): the facing state is the brain's own yaw (a press think points the hidden JA body exactly at the
    // aim point; the next think turns on from the brain yaw, never from that snap). v001 grants: the JA view yaw.
    const float cur=e5&&z.haveYaw?z.yaw:e->client->ps.viewangles[YAW];
    const int dt=z.haveYaw?level.time-z.lastThink:0;z.lastThink=level.time;z.haveYaw=true;
    if(!z.announced){z.announced=true;z.statusAt=level.time+5000;z.lastHp=s.grant.hp;
        if(logOn)gi.Printf("AIDROID02 active slot=%d id=%08x turn_dps=%.0f stance_ms=%u move_mps=%.2f range=%.1f band=%.1f close=%.1f burst=%u cooldown_ms=%u spacing=%.1f react=%d%s\n",
            i,s.id,p.turn_dps,p.stance_ms,p.move_mps,p.base.range_m,kja_eai04::band(p.base),kja_aid02::close_m(p.base),p.base.burst,
            p.base.cooldown_ms,p.base.spacing_m,int(p.base.react),e5?(kja_aid02::active(s.grant.flags)?" fire=brain":" fire=brain tactics=default"):"");}
    const auto stage=d13&&e5&&kja_blos_game::on()?hkStage(s):kja_d13::HkStage::none;
    const bool hk=stage!=kja_d13::HkStage::none;
    auto hkCfg=kja_hk50ai::settings(stage);
    if(cover50)hkCfg.hp_retreat=tune50.cover_hp;
    const bool hkai01=hk&&kja_hkai01::tagged(s.grant.reserved[2]);
    const bool hk02=hk&&(hkai01||hkValue("kja_hk50ai02","0",0,1));
    const bool hkTrace=hk02&&hkValue("kja_hk50ai02_trace","0",0,1);
    const bool hkSquad=hk02&&hkValue("kja_hk50ai02_squad","1",0,1);
    const float squadM=hkSquad?float(hkValue("kja_hk50ai02_squad_m","28",16,30)):16.f;
    if(hkai01){
        p.stance_ms=1250;
        p.base.cooldown_ms=750;
    }
    if(hkSquad){
        const int idle=hkValue("kja_hk50ai02_idle_ms","1800",1200,2000);
        p.stance_ms=std::min(p.stance_ms,unsigned(idle));
        p.base.cooldown_ms=std::min(p.base.cooldown_ms,unsigned(std::max(500,idle-int(p.settle_ms))));
    }
    gentity_t* exile=&g_entities[0];
    if(hk&&e->enemy!=exile&&e->enemy->inuse&&e->enemy->health>0&&
       exile->inuse&&exile->client&&exile->health>0&&
       KJA_CompOpponents(e,exile)&&KJA_StealthAllows(e,exile)&&
       Distance(e->currentOrigin,exile->currentOrigin)<=squadM*m){
        int traces=0;
        if(kja_blos_game::check(e,exile,e->currentOrigin,traces).visible)G_SetEnemy(e,exile);
    }
    gentity_t* t=e->enemy;
    if(d13&&kja_d13_think::identity(z.d13,s.id,s.epoch,t->s.number)){
        z.st=kja_aid02::State{};z.fs=kja_bfire::State{};z.haveGoal=false;z.retreat.disengage();
        z.machine02=kja_droid02::State{};
    }
    if(hk){
        const bool saber=t->client->ps.weapon==WP_SABER&&t->client->ps.SaberActive();
        p.base.range_m=hkCfg.range+(saber?hkCfg.saber_bonus:0.f);
        p.base.band_m=hkCfg.band;p.base.spacing_m=hkCfg.spacing;
        p.standoff_min_m=p.base.range_m-p.base.band_m-1.f;
    }
    kja_aid02::In in;in.now=level.time;
    in.tx=(t->currentOrigin[0]-e->currentOrigin[0])/m;in.ty=(t->currentOrigin[1]-e->currentOrigin[1])/m;
    const float dist=sqrtf(in.tx*in.tx+in.ty*in.ty);
    const bool losV3=e5&&kja_blos_game::on();
    if(losV3){int tr=0;z.los=kja_blos_game::check(e,t,e->currentOrigin,tr);in.visible=z.los.visible;}
    else in.visible=!trooperHidden(e,e->currentOrigin);
    if(losV3&&logOn&&(!z.losSeen||z.losVis!=in.visible||(!in.visible&&level.time>=z.losLogAt))){
        char by[24];kja_blos_game::byName(z.los,by);
        gi.Printf("AIDROID02 los slot=%d id=%08x vis=%d by=%s start_blocked=%d frac=%.2f sample=%s src_dz=%.0f dst_z=%.0f..%.0f dist=%.1f\n",i,s.id,
            int(in.visible),by,int(z.los.start_blocked),z.los.block_frac,kja_blos::sample_name(z.los.sample),z.los.src_dz,t->mins[2],t->maxs[2],dist);
        z.losSeen=true;z.losVis=in.visible;z.losLogAt=level.time+10000;}
    in.hp=s.grant.hp;in.yaw=cur;
    in.fire_request=!e5&&(cmd->buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK))!=0; // v001 grants: the stock JKA attack bit
    for(int j=0;j<int(KJA_NPC_SLOTS)&&in.nnb<8;++j){
        const Slot& o=slots[j];
        if(j==i||o.state!=KJA_NPC_JA_ACTIVE||!live(o)||o.ent==e||kja_companion::ally(o.grant))continue;
        kja_aid02::Neighbor& n=in.nb[in.nnb++];n.x=(o.ent->currentOrigin[0]-e->currentOrigin[0])/m;n.y=(o.ent->currentOrigin[1]-e->currentOrigin[1])/m;
        const float gap=sqrtf(n.x*n.x+n.y*n.y);if(gap<z.minGap)z.minGap=gap;
    }
    if(z.haveGoal){in.goal=true;in.gx=(z.goal[0]-e->currentOrigin[0])/m;in.gy=(z.goal[1]-e->currentOrigin[1])/m;}
    in.blocked=z.blocked;z.blocked=false;in.r1=Q_flrand(0.f,1.f);
    if(z.haveOrigin){const float dx=e->currentOrigin[0]-z.lastOrigin[0],dy=e->currentOrigin[1]-z.lastOrigin[1];
        const float step=sqrtf(dx*dx+dy*dy)/m;if(step<2.f)z.moved+=step;}
    VectorCopy(e->currentOrigin,z.lastOrigin);z.haveOrigin=true;
    kja_hk50ai::Order order;
    order.advanced=hkai01;
    if(hk){
        const auto& push=push13state[i];
        const uint64_t received=push.acknowledged&&push.f.landed&&push.id==s.id&&push.gen==s.generation&&
            push.owner==s.epoch&&push.host==k2.host_epoch?push.effect:0;
        z.retreat.observe(level.time,s.grant.hp,s.grant.max_hp,received,hkCfg);
        const auto assignment=dist<=squadM?squadRole(i,e,hkCfg,m,squadM):SquadAssignment{};
        const auto role=assignment.role;
        if(role!=z.hkRole&&logOn)
            gi.Printf("HK50AI01 role id=%08x role=%s target=%d\n",s.id,kja_hk50ai::name(role),t->s.number);
        z.hkRole=role;
        order.squad=role!=kja_hk50ai::Role::Solo;
        order.voluntary=assignment.can_move;
        if(hkai01)order.side=assignment.side;
        order.retreat=z.retreat.pending&&in.visible;
        order.shelter=level.time<z.retreat.hold_until;
    }
    if(cover50&&!hk){
        z.retreat.observe(level.time,s.grant.hp,s.grant.max_hp,0,hkCfg);
        order.retreat=z.retreat.pending&&in.visible;
        order.shelter=level.time<z.retreat.hold_until;
    }
    const bool hkCloseOn=hk02&&hkValue("kja_hk50ai02_close","1",0,1);
    const bool hkInside=hkCloseOn&&dist<=.01f*hkValue("kja_hk50ai02_close_cm","240",130,300);
    const bool hkFace=std::fabs(kja_aid02::wrap180(kja_aid02::bearing_deg(in.tx,in.ty)-cur))<=25.f;
    const bool hkHurt=z.lastHp>s.grant.hp;
    const bool hkHeld=s.held||s.frozen||KJA_NpcHeld(e)||PM_InKnockDown(&e->client->ps);
    if(stagger53&&!hkHeld&&s.grant.hp>0&&
       z.lastHp-s.grant.hp>=std::max(4,s.grant.max_hp/8)&&level.time>=z.droid53_rearm){
        z.droid53_stagger_until=level.time+250;
        z.droid53_rearm=level.time+1100;
        z.droid53_pulse[kja_droid53::Stagger]=level.time+350;
        z.st.settle_until=std::max(z.st.settle_until,z.droid53_stagger_until+p.settle_ms);
    }
    const bool recoil53=stagger53&&!hkHeld&&level.time<z.droid53_stagger_until;
    if(recoil53&&machine&&z.machine02.phase!=kja_droid02::recover){
        z.machine02.phase=kja_droid02::recover;
        z.machine02.until=z.droid53_stagger_until;
    }
    if(hk02&&hkValue("kja_hk50ai02_react","1",0,1)){
        const auto hit=kja_hk50ai02::hit(z.lastHp,s.grant.hp,
            hkValue("kja_hk50ai02_heavy_hp","8",1,50),hkHeld);
        if(hit!=kja_hk50ai02::Hit::None){
            const bool heavy=hit==kja_hk50ai02::Hit::Stagger;
            z.hkHeavyHit=heavy;
            const int anim=heavy?BOTH_PAIN2:BOTH_PAIN1;
            const int hold=heavy?hkValue("kja_hk50ai02_stagger_ms","320",120,450):
                hkValue("kja_hk50ai02_flinch_ms","180",80,300);
            NPC_SetAnim(e,SETANIM_TORSO,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART);
            if(e->client->ps.torsoAnim==anim){
                e->client->ps.torsoAnimTimer=std::min(e->client->ps.torsoAnimTimer,hold);
                z.hkHitUntil=level.time+e->client->ps.torsoAnimTimer;
            }
            if(hkTrace)gi.Printf("HK50AI02 reaction id=%08x gen=%u ep=%u hp=%d->%d heavy=%d pose=%d\n",
                s.id,s.generation,s.epoch,z.lastHp,s.grant.hp,int(heavy),int(e->client->ps.torsoAnim==anim));
        }
    }
    const bool hkReacting=hk02&&!hkHeld&&level.time<z.hkHitUntil;
    const int hkSkill=g_spskill?g_spskill->integer:1;
    const int hkCap=hkSkill<=0?hkValue("kja_hk50ai02_soft_seats","1",1,2):
        hkSkill>=2?hkValue("kja_hk50ai02_hard_seats","2",1,2):hkValue("kja_hk50ai02_normal_seats","2",1,2);
    const bool hkBashOn=hkCloseOn&&hkValue("kja_hk50ai02_bash","1",0,1);
    const bool rocket=hkai01&&hkai01RocketThink(s,e,in.visible&&
        z.st.mode!=kja_aid02::M_LEG&&kja_hkai01::rocket_range(dist)&&
        (z.hkRole==kja_hk50ai::Role::Solo||z.hkRole==kja_hk50ai::Role::Suppressor||
         s.calo.kitAttack==kja_calo::Rocket),hkHurt||hkHeld||hkReacting);
    const bool hkCanBash=hkBashOn&&hkInside&&!hkHeld&&!hkReacting&&!rocket;
    const bool hkBash=hk&&KJA_Hk50BashAdapter&&KJA_Hk50BashAdapter(
        e,dist,hkCanBash,in.visible&&hkFace,hkHurt||hkHeld||hkReacting||!hkBashOn,hkCap);
    const bool hkMayStep=!z.haveGoal&&level.time>=z.st.search_at;
    const bool hkSaber=hkInside&&t->client->ps.weapon==WP_SABER&&t->client->ps.SaberActive();
    const auto hkChoice=kja_hk50ai02::choose({hkCloseOn,in.visible,hkInside,hkBash,false,
        hkSaber,hkMayStep,weaponReady(e)});
    order.close_step=hkChoice==kja_hk50ai02::Close::Step;
    order.close_fire=hkChoice==kja_hk50ai02::Close::Shot;
    if(hkTrace&&z.hkClose!=hkChoice)gi.Printf("HK50AI02 close id=%08x ep=%u choice=%u dist=%.2f los=%d\n",
        s.id,s.epoch,unsigned(hkChoice),double(dist),int(in.visible));
    z.hkClose=hkChoice;
    kja_droid02::SquadTurn turn02{true,true};
    if(machine){
        order.squad=true;order.voluntary=false; // suppress roaming and lateral legs
        if(dist<=16.f*m)turn02=squad02(i,t,m,3000u);
    }
    bool regularRetreat=false,regularSettle=false;
    bool regularClose=!hk&&kja_e07::machine(s.grant)&&KJA_RegularDroidClose(
        e,dist,in.visible&&hkFace,hkHurt||hkHeld||recoil53,regularRetreat,regularSettle);
    // DROIDGAIT53 (Dec 3 2026; director: "the droids on peragus are sliding around"): a legged machine has one forward walk
    // clip on its KOTOR body, so it never back-pedals or side-steps while facing its target. It holds its ground at close
    // range (fires / bashes), and on a relocation leg it turns to the travel direction, walks forward and turns back.
    // Hover bodies (probe, sensor ball) keep the old gliding moves. kja_droidgait53 0 = the v0.2.4 behaviour.
    static cvar_t* gait53=nullptr;if(!gait53)gait53=gi.cvar("kja_droidgait53","1",CVAR_ARCHIVE);
    const bool legged53=machine&&machine->kind!=kja_droid02::probe&&gait53&&gait53->integer!=0;
    if(legged53&&regularRetreat){regularRetreat=false;regularClose=false;}
    kja_aid02::Out o;bool press=false;
    // HOVER darts: every 1.5-2.5 s a 0.4 s lateral dart (the tell), then a 2-shot window; decided BEFORE the fire decision.
    int dartSide=1;const bool darting=!regularClose&&!regularSettle&&!recoil53&&!(burst53&&legged53&&rb!=kja_eai05::RB_HOVER)&&e5&&(tune50.burst?tune50.dart:(!d13&&(rb==kja_eai05::RB_HOVER||kja_e07::machine(s.grant))))&&
        kja_bfire::dart_tick(z.fs,z.st,level.time,in.r1,z.st.mode==kja_aid02::M_STANCE&&in.visible,dartSide);
    // DAMAGE01 v004 Snap (bridge byte, kja_leth::snap needs ExactAim): v001 grants and ENEMYAI05 GUNNERs may open a burst inside
    // 20 deg after <= 200 ms of settle; ExactAim (kja_lethality_aim_DAMAGE01_v001.inl) points the bolt at the hull on that think.
    const uint8_t lethB=(!e5||rb==kja_eai05::RB_GUNNER)?KJA_NpcLethality():uint8_t(0);
    const float fireCone=tune50.burst?kja_aid02::FireConeDeg:kja_leth::fire_cone(lethB,kja_aid02::FireConeDeg);if(!d13&&!tune50.burst)p.settle_ms=kja_leth::settle_ms(lethB,p.settle_ms);
    if(burst53)p.settle_ms=std::max(p.settle_ms,450);
    // HEAT01 v001: per-shot heat of heavy/repeater grants (vent / lockout = not ready; ENEMYAI05 gap x (1 + 0.5 h/100)). HEAVY brains
    // fire reckless (to the lockout), everyone else disciplined (vent at 70). Inert (ready, x1) without HEAT01 or another weapon.
    float heatGap=1.f;const bool heatReady=KJA_HeatNpcGate(e,e5&&rb==kja_eai05::RB_HEAVY,&heatGap);
    if(!e5&&!heatReady)in.fire_request=false;
    if(hkBash||hkReacting||rocket||regularClose||recoil53){
        z.haveGoal=false;z.st.mode=kja_aid02::M_STANCE;z.settling=false;
        kja_d13_think::end_burst(z.st,z.fs);
        o.mode=kja_aid02::M_STANCE;o.face=kja_aid02::bearing_deg(in.tx,in.ty);o.block_fire=true;
        if(regularRetreat&&dist>.01f){
            const float x=-in.tx/dist,y=-in.ty/dist;
            for(const float angle:{0.f,.45f,-.45f}){
                const float co=cosf(angle),si=sinf(angle),dx=x*co-y*si,dy=x*si+y*co;
                vec3_t end,landed;VectorCopy(e->currentOrigin,end);
                end[0]+=dx*.80f*m;end[1]+=dy*.80f*m;
                if(!kja_eai04_game::walkable(e,end,landed))continue;
                o.mode=kja_aid02::M_LEG;o.move=true;o.mx=dx;o.my=dy;o.speed_mps=p.move_mps;
                break;
            }
        }
    }else if(e5){
        kja_bfire::Ctx cx;cx.now=level.time;cx.target=t->s.number;cx.holders=fireHolders(t->s.number,i);cx.weapon_ready=weaponReady(e)&&heatReady&&!(kja_e07::machine(s.grant)&&darting); // HEAT01; no phantom shot during a machine strafe
        cx.pressure=KJA_BrainCommittedOn(t->s.number);
        const int global=KJA_RangedAI02GlobalLimit();
        if(global&&KJA_RangedAI02GlobalUsed(i)>=global)cx.pressure=4; // v004: one shared attack pool with the melee brains (cap 4 per target)
        if(hkSquad&&!kja_hk50ai02::pressure(cx.holders,hkCap,z.fs.ticket,true))cx.pressure=4;
        cx.gap=kja_bfire::gap_ms(rb,e->client->ps.weapon>WP_NONE&&e->client->ps.weapon<WP_NUM_WEAPONS?weaponData[e->client->ps.weapon].fireTime:0);cx.dist_m=dist;
        if(d13)cx.gap=std::max(cx.gap,kja_d13::skill(tier13).gap_ms);
        if(heatGap>1.f)cx.gap=int(float(cx.gap)*heatGap+.5f); // HEAT01 v001: the cadence slows as the barrel heats
        if(machine){
            const auto previous=z.machine02.phase;
            const bool aimed=in.visible&&z.st.mode==kja_aid02::M_STANCE&&
                dist<=kja_bfire::max_range_m(p)&&
                fabsf(kja_aid02::wrap180(kja_aid02::bearing_deg(in.tx,in.ty)-in.yaw))<=(z.st.shots?18.f:12.f);
            const kja_droid02::Input facts{level.time,s.grant.hp,s.grant.max_hp,t->s.number,aimed,
                s.held||s.frozen,turn02.fire,cx.weapon_ready};
            cx.weapon_ready=kja_droid02::may_press(*machine,timing02,z.machine02,facts);
            if(previous==kja_droid02::burst&&z.machine02.phase!=previous)kja_d13_think::end_burst(z.st,z.fs);
            if(logOn&&previous!=z.machine02.phase)
                gi.Printf("DROIDAI02 state id=%08x epoch=%u profile=%s phase=%s target=%d\n",
                    s.id,s.epoch,machine->name,kja_droid02::name(z.machine02.phase),t->s.number);
        }
        const kja_bfire::Out r=d13?kja_d13_think::think(p,in,z.st,z.fs,cx,z.d13,order):kja_bfire::think(p,rb,in,z.st,z.fs,cx,fireCone);o=r.o;press=r.press;z.settling=r.settling;
        if(machine&&o.want_goal!=kja_aid02::W_CLOSE&&!turn02.advance)o.want_goal=kja_aid02::W_NONE;
        if(r.first&&logOn)gi.Printf("AIDROID02 fire slot=%d id=%08x ep=%u first_ms=%d dist=%.1f aim=%s e5=%s\n",i,s.id,s.epoch,r.first_ms,dist,
            kja_blos::sample_name(losV3?z.los.sample:kja_blos::S_NONE),kja_eai05::ranged_name(rb));
    }else o=kja_aid02::step(p,in,z.st,fireCone);
    const bool lock50=family50==kja_enemy02::Heavy&&z.settling&&in.visible&&
        !hkHeld&&dist<=kja_bfire::max_range_m(p);
    if(lock50&&!z.droidLock50){
        const auto sound=G_SoundIndex("sound/weapons/rocket/lock.wav");
        if(sound)G_Sound(e,sound);
        if(logOn)gi.Printf("DROIDFX50 lock id=%08x ep=%u aim_ms=%d sound=%d\n",s.id,s.epoch,p.settle_ms,sound);
    }
    z.droidLock50=lock50;
    if(regularSettle&&o.want_goal==kja_aid02::W_CLOSE)o.want_goal=kja_aid02::W_NONE;
    if(regularSettle&&z.haveGoal&&o.move&&o.mx*in.tx+o.my*in.ty<0.f){
        z.haveGoal=false; z.st.mode=kja_aid02::M_STANCE; o.move=false; o.mode=kja_aid02::M_STANCE;
    }
    if(o.leg_ended){
        if((hk||cover50)&&z.retreat.leg)z.retreat.arrived(level.time,hkCfg,in.goal&&!in.blocked&&
            std::hypot(in.gx,in.gy)<kja_aid02::GoalReachedM&&!in.visible&&
            !z.los.start_blocked&&z.los.blocker==-2);
        z.haveGoal=false;
    }
    if(o.flinched&&logOn&&level.time>=z.flinchLogAt){z.flinchLogAt=level.time+500;
        gi.Printf("AIDROID02 flinch slot=%d id=%08x hp=%d->%d\n",i,s.id,z.lastHp,s.grant.hp);}
    z.lastHp=s.grant.hp;
    float face=o.face;
    if(legged53&&o.mode==kja_aid02::M_LEG&&o.move)face=kja_aid02::bearing_deg(o.mx,o.my); // DROIDGAIT53: face the way it walks
    if(legged53&&o.want_goal==kja_aid02::W_CLOSE&&!((hk||cover50)&&(order.retreat||order.close_step)))
        o.want_goal=kja_aid02::W_NONE; // DROIDGAIT53: no backing away from a close target (retreat to cover still turns and walks)
    if(o.want_goal!=kja_aid02::W_NONE){
        vec3_t best;float legM=0.f,turnDeg=0.f;const bool retreat=(hk||cover50)&&(order.retreat||order.close_step)&&o.want_goal==kja_aid02::W_CLOSE;
        const bool hunt_leg=hunt53&&o.want_goal==kja_aid02::W_LOS;
        const bool found=search(e,i,p,o.want_goal,in,best,legM,turnDeg,losV3,hk||retreat,retreat,order.side,hunt_leg);
        if(retreat){
            z.retreat.planned(level.time,hkCfg,found);
            if(logOn)gi.Printf("HK50AI01 retreat id=%08x found=%d hp=%d max_hp=%d\n",s.id,int(found),s.grant.hp,s.grant.max_hp);
        }
        if(found){VectorCopy(best,z.goal);z.haveGoal=true;kja_aid02::set_goal(p,z.st,level.time,o.want_goal,legM,turnDeg);
            if(hunt_leg)z.droid53_pulse[kja_droid53::Hunt]=level.time+350;
            face=d13&&!legged53?kja_aid02::bearing_deg(in.tx,in.ty):kja_aid02::bearing_deg(best[0]-e->currentOrigin[0],best[1]-e->currentOrigin[1]);
            cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);press=false;}
        else if(d13){++z.st.searches_failed;z.st.search_at=level.time+700;}else kja_aid02::no_goal(z.st,level.time,o.want_goal);
        if(logOn&&(found||z.failedLogged==0||(z.st.searches_failed%10)==0)){if(!found)++z.failedLogged;
            gi.Printf("AIDROID02 leg slot=%d id=%08x why=%s found=%d leg_m=%.1f turn_deg=%.0f dist=%.1f\n",i,s.id,kja_aid02::why_name(o.want_goal),
                int(found),found?legM:0.f,found?turnDeg:0.f,dist);}
    }
    // Facing: turn-rate cap + deadband (kja_aid02::turn_step); the usercmd carries the absolute yaw (minus delta_angles).
    // HEAVY sweep: an open burst turns at most 30 deg/s from where it started (outrun it sideways).
    const float turnCap=(e5?kja_bfire::turn_cap(p,rb,z.st):p.turn_dps)*(legged53&&o.mode==kja_aid02::M_LEG?2.5f:1.f); // DROIDGAIT53: brisk pivot when relocating
    const float next=kja_aid02::turn_step(cur,face,turnCap,dt);
    const float turned=fabsf(kja_aid02::wrap180(next-cur));z.yawTravel+=turned;
    if(dt>0){const float rate=turned*1000.f/float(dt);if(rate>z.maxTurn)z.maxTurn=rate;}
    z.yaw=next;float cmdYaw=next;
    // Locomotion: AIDROID02 owns it (no strafing, no chase). Speed = the profile's walk rate in m/s (K2 appearance.2da walkdist,
    // so the native cwalk clip does not slide), scaled by K2's movement factor and the STEALTH01 cap.
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;e->client->ps.speed=0;
    if(darting&&o.mode==kja_aid02::M_STANCE){   // the dart itself: a lateral step at 2.5 m/s, no fire
        const float ux=dist>1e-3f?in.tx/dist:1.f,uy=dist>1e-3f?in.ty/dist:0.f;
        o.move=true;o.mx=-uy*float(dartSide);o.my=ux*float(dartSide);o.speed_mps=kja_bfire::DartMps;press=false;}
    if(o.move&&(x5.cap||machine)){ // DROIDMELEE01 G1/G4: legs stop at the contact floor; HOVER darts never move inward under standoff_min
        const float stepM=o.speed_mps*float(dt>0?dt:50)*.001f;
        const float floor02=machine&&p.standoff_min_m>floorM?p.standoff_min_m:floorM;
        if(kja_dm01_game::clampMove(e,i,o.mx,o.my,stepM,darting?p.standoff_min_m:floor02,"AIDROID02")&&o.mx*o.mx+o.my*o.my<1e-6f)o.move=false;}
    if(o.move){
        vec3_t forward,right,ang={0,next,0},ahead,landed;AngleVectors(ang,forward,right,nullptr);
        VectorCopy(e->currentOrigin,ahead);ahead[0]+=o.mx*32.f;ahead[1]+=o.my*32.f;
        if(!kja_eai04_game::walkable(e,ahead,landed)){z.blocked=true;const uint32_t b=z.st.blocked+1;
            if(logOn&&(b==1||b==10||b==100))gi.Printf("AIDROID02 blocked slot=%d id=%08x count=%u why=%s\n",i,s.id,b,kja_eai04_game::lastWhy);}
        else{const vec3_t dir={o.mx,o.my,0};VectorClear(e->client->ps.moveDir);
            e->client->ps.speed=int(KJA_StealthSpeed(e,o.speed_mps*m*KJA_NpcSpeedScale(e)));
            const float along=DotProduct(dir,forward);
            if(machine&&!regularRetreat){
                if(legged53?along>.83f:fabsf(along)>.83f)cmd->forwardmove=(signed char)(along*127.f); // DROIDGAIT53: forward only
            }else{
                cmd->forwardmove=(signed char)(along*127.f);
                cmd->rightmove=(signed char)(DotProduct(dir,right)*127.f);
            }}
    }
    if(e5){
        // The brain owns the trigger: the stock bit is always cleared; a press sets BUTTON_ATTACK for this think only.
        cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        if(press&&o.mode!=kja_aid02::M_LEG&&!o.move){
            vec3_t muzzle,aim,dir,ang;CalcEntitySpot(e,SPOT_WEAPON,muzzle);
            if(losV3&&z.los.visible){aim[0]=z.los.aim[0];aim[1]=z.los.aim[1];aim[2]=z.los.aim[2];}
            else{kja_blos::Hull h=kja_blos_game::hull(t);float pt[3];kja_blos::sample(h,kja_blos::S_UPPER,pt);aim[0]=pt[0];aim[1]=pt[1];aim[2]=pt[2];}
            VectorSubtract(aim,muzzle,dir);vectoangles(dir,ang);cmdYaw=ang[YAW];
            cmd->angles[PITCH]=ANGLE2SHORT(ang[PITCH])-e->client->ps.delta_angles[PITCH];
            cmd->buttons|=BUTTON_ATTACK;
            if(burst53&&(z.st.shots==1||(p.base.burst==1&&o.burst_end)))
                z.droid53_pulse[kja_droid53::Burst]=level.time+350;
        }
    }else if(o.block_fire||o.mode==kja_aid02::M_LEG)cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    // HEAT01 v001: a v001 grant never fires through a vent/lockout; each shot that leaves this think is counted once.
    if(!e5&&!heatReady)cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
    if((cmd->buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK))&&(e5||o.shot)){
        KJA_HeatNpcShot(e);
        if(machine){
            kja_droid02::pressed(z.machine02,level.time,timing02,o.burst_end);
            if(logOn)gi.Printf("DROIDAI02 fire id=%08x epoch=%u profile=%s phase=%s rolls=kotor\n",
                s.id,s.epoch,machine->name,kja_droid02::name(z.machine02.phase));
        }
    }
    if(machine)z.settling=z.machine02.phase==kja_droid02::telegraph&&!o.move;
    cmd->angles[YAW]=ANGLE2SHORT(cmdYaw)-e->client->ps.delta_angles[YAW];
    if(hkai01){
        using Clip=kja_hkai01::Clip;
        auto clip=Clip::aim;
        if(rocket)clip=Clip::launcher;
        else if(hkReacting)clip=z.hkHeavyHit?Clip::stagger:Clip::hit;
        else if(hkBash)clip=Clip::melee;
        else if(press)clip=Clip::fire;
        else if(order.shelter&&!in.visible)clip=Clip::cover;
        else if(o.move){
            if(z.st.why==kja_aid02::W_CLOSE)
                clip=std::abs(int(cmd->rightmove))>std::abs(int(cmd->forwardmove))?
                    (cmd->rightmove<0?Clip::evade_left:Clip::evade_right):Clip::evade;
            else if(z.st.why==kja_aid02::W_LANE||z.st.why==kja_aid02::W_CROWD)
                clip=cmd->rightmove<0?Clip::strafe_left:Clip::strafe_right;
            else clip=Clip::none;
        }
        if(z.hkPose!=clip&&logOn){
            const auto* name=kja_hkai01::name(clip);
            gi.Printf("HKAI01 motion id=%08x ep=%u role=%s pose=%s range=%.2f los=%d\n",
                s.id,s.epoch,kja_hk50ai::name(z.hkRole),name?name:"stock",dist,int(in.visible));
        }
        z.hkPose=clip;
    }
    z.valid=true;
    if(d13&&(level.time>=z.d13.log_at||z.d13.logged_reason!=z.d13.reason)){z.d13.log_at=level.time+2000;z.d13.logged_reason=z.d13.reason;
        gi.Printf("DROIDAI13S npc=%08x profile=%s tier=%u reason=%s dist_m=%.2f mode=%s shots=%u bursts=%u moved_m=%.2f blocked=%u heat_ready=%d rolls=k2\n",
            s.id,d13->name,tier13,kja_d13_think::reason_name(z.d13.reason),dist,kja_aid02::mode_name(o.mode),z.fs.presses,z.st.bursts,z.moved,z.st.blocked,int(heatReady));}
    if(logOn&&level.time>=z.statusAt){z.statusAt=level.time+5000;const auto& q=z.st;
        const float avg=q.stances?float(q.stance_ms_total)/float(q.stances)*.001f:float(level.time-q.mode_since)*.001f;
        char tail[128]="";   // v003: ENEMYAI05 grants only (v001 grants keep the v001/v002 line byte for byte)
        if(e5)Com_sprintf(tail,sizeof(tail)," fire=brain presses=%u first_ms=%d los_v=%d src_dz=%.0f wpn_wait=%u",z.fs.presses,
            z.fs.first_shot>=0?z.fs.first_shot-z.fs.entered:-1,losV3?3:13,losV3?z.los.src_dz:12.f,z.fs.not_ready_weapon);
        gi.Printf("AIDROID02 status slot=%d id=%08x mode=%s dist=%.1f los=%d moved_m=%.1f legs=%u failed=%u stance_avg_s=%.1f "
            "yaw_travel_deg=%.0f max_turn_dps=%.0f bursts=%u shots=%u held=%u flinches=%u blocked=%u min_gap=%.1f e5=%s settles=%u tickets_denied=%u darts=%u%s\n",i,s.id,
            kja_aid02::mode_name(o.mode),dist,int(in.visible),z.moved,q.legs,q.searches_failed,avg,z.yawTravel,
            z.maxTurn,q.bursts,q.shots_total,q.shots_blocked,q.flinches,q.blocked,z.minGap<1e8f?z.minGap:-1.f,kja_eai05::ranged_name(rb),z.fs.settles,
            z.fs.denied,z.fs.darts,tail);
        z.maxTurn=0.f;z.minGap=1e9f;
        if(debug){const playerState_t& ps=e->client->ps;
            gi.Printf("AIDROID02 debug slot=%d cmd=%d,%d buttons=0x%x speed=%d yaw=%.1f face=%.1f goal=%d vel=(%.0f,%.0f) wtime=%d shotTime=%d\n",
                i,int(cmd->forwardmove),int(cmd->rightmove),unsigned(cmd->buttons),ps.speed,next,face,int(z.haveGoal),ps.velocity[0],ps.velocity[1],
                ps.weaponTime,e->NPC->shotTime-level.time);}}
    return true;
}
// ENEMYAI05: while an ENEMYAI05 ranged grant settles its aim / spins up, K2 holds the aim clip (status word K_AIM).
int32_t aim_word(int i){
    if(!owned(i)||!on())return 0;const Glue& z=glue[i];const Slot& s=slots[i];
    if(!z.valid||z.id!=s.id||z.epoch!=s.epoch||level.time-z.lastThink>500||!z.settling)return 0;
    return kja_eai05::word_of(kja_eai05::A_TELL,kja_eai05::L_HOLD,kja_eai05::K_AIM,false,0);
}
}
uint32_t KJA_Droid53Status(int i){
    const auto& z=kja_aid02_game::glue[i];
    const auto& s=slots[i];
    if(!z.valid||z.id!=s.id||z.epoch!=s.epoch||s.held||s.frozen)return 0;
    uint32_t flags=0;
    for(unsigned n=0;n<kja_droid53::Count;++n)
        if(level.time<z.droid53_pulse[n])flags|=kja_droid53::status_bit(n);
    return flags;
}

// statusFor (anonymous namespace, earlier in this file) reports this yaw to K2 for deliberate droids.
bool KJA_Aid02BodyYaw(int slot,float& yaw_rad){return kja_aid02_game::body_yaw(slot,yaw_rad);}
uint32_t KJA_DroidLive53Status(int i){
    if(const auto tank=kja_cr02_game::droidliveTankStatus(i))return tank;
    return kja_aid02_game::droidlive53::snapshot(i);
}
// HEAT01 v001: bodies whose fire AIDROID02/ENEMYAI05 owns are left out of the stock-trooper ShootThink override (no double count).
uint32_t KJA_Hkai01Pose(int i){
    if(!kja_aid02_game::liveGlue(i)||!kja_hkai01::tagged(slots[i].grant.reserved[2]))return 0;
    return kja_hkai01::status(kja_aid02_game::glue[i].hkPose);
}
bool KJA_Hk147Owns(const gentity_t* ent) {
    const int i=slotIndex(ent);
    return i>=0 && kja_hkai01::tagged(slots[i].grant.reserved[2]) &&
        kja_aid02_game::owned(i);
}
bool KJA_Hk147AllowsShot(const gentity_t* ent) {
    return KJA_Hk147Owns(ent) && kja_aid02_game::liveGlue(slotIndex(ent)) &&
        kja_aid02_game::glue[slotIndex(ent)].hkGun.requested(level.time) &&
        !KJA_NpcHeld(ent) && !KJA_NpcFrozen(ent);
}
bool KJA_Hk148Projectile(gentity_t* ent) {
    if (!KJA_Hk147Owns(ent)) return false;
    auto& z=kja_aid02_game::glue[slotIndex(ent)];
    if (!z.hkGun.created(level.time)) return false;
    const int i=slotIndex(ent);
    if(kja_aid02_game::droidlive53::hkEnabled(slots[i])) {
        const unsigned pct=(k2.flags>>24)&255u;
        if(pct&&pct!=100)z.hkGun.next=level.time+
            int((unsigned(z.hkGun.next-level.time)*100u+pct-1u)/pct);
        kja_aid02_game::droidlive53::hkShot(i);
    }
    if (z.hkResumePending) {
        uint32_t target=0,generation=0;
        if (ent->enemy && KJA_CompIdentity(ent->enemy,target,generation) &&
            hktactic181::sameTarget(z.hkTargetId,z.hkTargetGen,target,generation)) {
            kja_aid02_game::hk147game::tacticEvent(slots[slotIndex(ent)],z,
                z.hkResumeRange>=hktactic181::retreatEnter?"rifle_resume":"rifle_fallback",
                z.hkResumeRange,z.hkRetreatCue);
            z.hkResumePending=false;
        }
    }
    KJA_HeatNpcShot(ent);
    z.fs.last_shot=level.time;
    return true;
}
bool KJA_Aid02Owns(const gentity_t* ent){const int i=slotIndex(ent);return i>=0&&kja_aid02_game::owned(i)&&
    (kja_hkai01::tagged(slots[i].grant.reserved[2])||kja_aid02_game::on());}
