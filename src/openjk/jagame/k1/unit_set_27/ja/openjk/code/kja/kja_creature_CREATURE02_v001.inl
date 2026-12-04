// TOPSTAB13M v001 (Claude 2026-11-14): kja_creature_CREATURE02_v002.inl = v001 + the 13m creature top-stab (director after 13l: "Jumping
// on top of larger creatures and stabbing them on the back still doesn't feel as smooth as it could be"; 13l: 2 stabs started, 0
// stamped hits). cvar kja_topstab13m 0 = the v001 glue. While a stab started by startTopStab runs: rooted rider (the stock stab-down
// lunge is zeroed in the mesh pre-move), clip at 1.6x with an 80 ms blend (saber animSpeedScale for the one SetAnim), blade contacts
// on the real skin only from 45 % to 85 % of the clip, an assured contact on the support triangle at 60 % if the blade has not
// touched (decision: a stab from a valid stance always lands; K2 makes it an automatic critical), chained stabs (press >= 50 %
// queues the next at 85 %, 100 ms blend, max 3 then 600 ms recovery), stamped-hit feedback (90 ms hit-stop, camera kick 1.2 deg /
// 180 ms in third person, stock JKA saberhit layer), two stamped stabs bring the warned shake due in 2.0 s (tamed never shake), row
// rider_ms, TOPSTAB01 lines only near a creature. First person framing unchanged.
// TOPSTAB13M v002 (Claude 2026-11-14, review v001 fixes): M1 the two stock externs (g_saberAnimSpeed, G_SoundAtSpot) are declared at
// GLOBAL scope (v001 declared them inside kja_cr02_game: unresolved at link). M2 the shake haste ships OFF (kja_topstab13m_haste 0)
// until CREATURE13M's RIDE13M buck tell accepts KJA_CR_IF_SHAKE, which this file now sets on the intent of a creature whose warned
// rider shake (its Bellow on the shake clip) runs (kja_topstab13m_shake_flag 1); while that warned shake runs no creature stab starts
// or chains, the running one is cut and the root is dropped, so the rider can always jump to evade (kja_topstab13m_tell_gate 1).
// TOPSTAB13N v001 (Claude 2026-11-14), director in the 13m session: "the stab move on top of them doesn't work consistently enough";
// addenda "while doing the top stab on creature's backs we can't fall off" and "we should be able to see it happen in first person
// too". TOPSTAB13M v002 above is taken without its A2 (row ride_size / rider_ms: policy v001 and the rows hash stay as in 13m). Added:
// air entry (a press while airborne over a creature stays pending 700 ms, kja_topstab13n_air), the stab lock begins with the first
// stab of a chain and ends at stab_end (KJA_MeshLockBegin/End, the mesh glue keeps the rider on the anchor; kja_topstab13n_lock),
// the warned shake cannot come due during the lock (deferred to the lock end + 0.3 s, then its 1.2 s tell), and one TOPSTAB13N
// stab line per creature on change of (state, why).
// GPL-2.0-only. CREATURE02 v001 (Claude 2026-10-09, framework lane F3; IMPLEMENTATION_PLAN_v001.md 1.4): JA glue for the
// creature brains. Included ONCE by kja_npc_ENEMY01_v002_STEALTH01_v005.cpp right after kja_enemyai_AIDROID02_v001.inl
// (rebase hook H-JA-1; with ENEMYAI05 v003 the include moves next to kja_enemyai05_ENEMYAI05_v003.inl, same translation
// unit), so it uses that unit's slots[], live(), metres and the npc mapping state. The decisions are the pure
// kja_cr02::Encounter (protocol/kja_creature_policy_CREATURE02_v001.h, offline-tested by tests_CREATURE02_v001.cpp); this
// file only measures (world traces, the player's REAL collider), keeps the hidden proxy body on the brain transform and
// moves the creature mapping "Local\KotorJABridge.creature.v1".
//
//  1. Hidden whitelisted proxy body (CR-D1): the ENEMY01 slot's spawned NPC (template from K2's grant) is frozen for JA
//     (KJA_NpcFrozen, hook H-JA-3: no JA AI, no JA physics, never climbs) and placed on the brain's feet/yaw every frame
//     with a box hull from GRANT, half-width capped at the 72 u navigation limit (logged once when the GRANT hull is
//     wider). K2 renders the native model and plays native clips; JA never poses it (status override, hook H-JA-4).
//  2. NAV/STEER: approach/creep/circle/backstep/reposition and every travel (charges, lunges, pounces) move through
//     Services::step (one hull box trace per <= 3 m sub-step + a floor trace; a ledge or a rise > STEPSIZE blocks: never
//     climbs, never falls) and Services::lane (charge lanes traced at hull width). World only (solid + monsterclip).
//  3. Contact: swept volumes on the ACKNOWLEDGED phase (landmark tracks per clip, loaded from
//     <kja_cr02_landmarks>/landmarks_<creature>_<scale>_v001.txt), LOS by MASK_SOLID traces, grounded rule 0.20 m from a
//     floor trace under the player's feet, one qualification per window (all inside the policy).
//  4. Coordinator host: one kja_cr02::Encounter (centralised tokens; HEAVY rank order).
//  5. Diagnostics: "CREATURE02 " lines on transitions only (commit/lock/qualify/whiff/cancel/wall/pass/rest, verdicts),
//     at most kja_cr02_log_rate lines per second; cvar kja_cr02_log 0 = silent.
// cvars: kja_cr02_ini (rows file, the SAME file as the bridge's [kja] creature02; empty = off), kja_cr02_landmarks (track
// directory; default = the rows file's directory + [creature02] landmarks=), kja_cr02_view_deg (on-screen half angle, 70).
#include "kja_creature_policy_CREATURE02_v001.h"
#include "kja_vfx_VFX01_v001.h"
#include "kja_topstab_core_TOPSTAB13M_v001.h" // TOPSTAB13M/13N: creature top-stab policy
#include "kja_topstab_core_TOPSTAB13N_v001.h" // TOPSTAB13N v001: footprint landing, air entry, stab lock, first-person view
#include "kja_epochkeep_EPOCHKEEP01_v001.h"
#include "kja_creature_win_CREATURE02_v001.h"
#include "kja_rancor02_v001.h"
#include "kja_slice_SLICE01_v001.h"
#include "kja_mesh_surface_game_MESHCOLL02_v001.h"
#include "kja_crsaber_CRSABER13N_v001.h" // CRSABER13N v001: visible-mesh saber gate (implementation after MESHCOLL02 in NPC185)
bool KJA_GripJkaSlot(int); // FORCEJKA victim transform owner
bool KJA_GripJkaAirborne(int);
extern qboolean PM_InRoll(playerState_t* ps);
extern qboolean PM_InCartwheel(int anim);
extern cvar_t* g_saberAnimSpeed; // TOPSTAB13M v002 M1: global (g_main.cpp), never kja_cr02_game::
extern void G_SoundAtSpot(vec3_t,int,qboolean); // TOPSTAB13M v002 M1: global (g_utils.cpp)
// BODY02: saber contact entry of kja_combat_impl_CB01 (K2 rolls every contact; CB01 admits one per swing)
bool KJA_CombatDamage(gentity_t* target,gentity_t* attacker,const vec3_t point,int damage,int flags,int mod,int hitLoc,int hand,gentity_t* missile,int blade);
void KJA_CombatCreatureHurt(uint32_t,int); // HITFX01, implementation in combat unit
#include "kja_dism_region_DISM03a_v001.h"
#include "kja_tank_muzzles_TANKDROID02_v001.h"

namespace kja_cr02_game {
using kja_cr02::V3;
struct Glue {
    kja_cr_win::Mapping map;kja_cr02::Table T;kja_cr02::Encounter E;kja_cr02::TrackSet tracks[KJA_CR_P_COUNT];
    kja_cr_k2 k2{};bool haveK2=false,loaded=false,failed=false,mapFailed=false;char iniPath[260]={};uint32_t hash=0;
    int lastTime=-1;uint32_t verdictLogged=0;int logSecond=0,logLines=0;uint32_t torn=0,suppressed=0;
    uint16_t lastAtt[KJA_CR_SLOTS]{},lastLoco[KJA_CR_SLOTS]{};int lastAttack[KJA_CR_SLOTS]{};bool hullLogged[KJA_CR_SLOTS]{};
    int bodyNumber[KJA_CR_SLOTS]{};float hullR[KJA_CR_SLOTS]{},hullH[KJA_CR_SLOTS]{};
    int bodyTime[KJA_CR_SLOTS]{},bodyHitLog[KJA_CR_SLOTS]{};bool bodySoft[KJA_CR_SLOTS]{};float bodyAt[KJA_CR_SLOTS][3]{}; // BODY02
    int stabUntil[KJA_CR_SLOTS]{},stabStart[KJA_CR_SLOTS]{}; // TOPSTAB01
    bool stabHeld=false,stabPending=false;int stabInputAt=0,stabInputUntil=0;
    uint32_t stabRequest=0,stabTarget=0,stabGeneration=0,stabOwner=0;
    const char* stabReason="no_support"; // TOPSTAB01 input buffer, never a support lease
    // TOPSTAB13M v001
    bool stabRoot=false,freezeOn=false,stabNear=false;int stabSlot=-1,stabDur=0,stabTorso=0,stabSerial=0,stabLanded=0,freezeUntil=0,freezeStart=0,freezeTimer=0,freezeLegs=0;
    float stabDrift=0;kja_ts13::Chain chain;uint64_t kickQpc=0;int stampedRide[KJA_CR_SLOTS]{};double hasteDue[KJA_CR_SLOTS]{}; // > 0: brain clock of the hastened shake
    bool shakeFlag[KJA_CR_SLOTS]{},tellLogged[KJA_CR_SLOTS]{}; // TOPSTAB13M v002 M2: KJA_CR_IF_SHAKE state per slot (log on change), tell gate line
    bool lockOn=false,deferLogged=false,airPress=false;uint32_t ts13nId=0,airId=0;const char* ts13nState="";const char* ts13nWhy=""; // TOPSTAB13N v001
    uint32_t shakeSeen[KJA_CR_SLOTS]{},shakeGeneration[KJA_CR_SLOTS]{},shakeEpoch[KJA_CR_SLOTS]{},shakeOwner[KJA_CR_SLOTS]{};
    uint32_t focusId[KJA_NPC_SLOTS]{},focusGen[KJA_NPC_SLOTS]{},focusOwner[KJA_NPC_SLOTS]{},focusBeast[KJA_NPC_SLOTS]{};
    kja_epochkeep::Pose canonical[KJA_CR_SLOTS]; // no render-origin feedback on creature retirement
    uint16_t shakeWire[KJA_CR_SLOTS]{}; // RANCOR01 edge after traced physical release
};
Glue glue;
void close();
namespace r2 {void init(const std::string&);void frame(bool,uint64_t,uint64_t);void close();}
cvar_t *cvTestfix12l=nullptr,*cvTopstab01=nullptr;
cvar_t *cvTs13=nullptr,*cvTsRoot=nullptr,*cvTsSpeed=nullptr,*cvTsBlend=nullptr,*cvTsWinLo=nullptr,*cvTsWinHi=nullptr,*cvTsAssured=nullptr,*cvTsAssuredAt=nullptr,
    *cvTsChain=nullptr,*cvTsFreeze=nullptr,*cvTsKick=nullptr,*cvTsKickDeg=nullptr,*cvTsKickMs=nullptr,*cvTsSound=nullptr,*cvTsHaste=nullptr,*cvTsQuiet=nullptr, // TOPSTAB13M
    *cvTsTell=nullptr,*cvTsShakeFlag=nullptr, // TOPSTAB13M v002 M2
    *cvTs13nAir=nullptr; // TOPSTAB13N v001
cvar_t *cvIni=nullptr,*cvTracks=nullptr,*cvLog=nullptr,*cvRate=nullptr,*cvView=nullptr,*cvSteer=nullptr,*cvUnstick=nullptr,*cvBody=nullptr,*cvTop=nullptr,*cvHit=nullptr,*cvRide=nullptr,*cvStab=nullptr,*cvFree=nullptr,*cvRide13j=nullptr;
void cvars(){
    if(cvIni)return;
    cvIni=gi.cvar("kja_cr02_ini","",CVAR_ARCHIVE);cvTracks=gi.cvar("kja_cr02_landmarks","",CVAR_ARCHIVE);
    cvTestfix12l=gi.cvar("kja_testfix12l_diag","1",0);
    gi.Printf("TESTFIX12L JA diagnostics=%d default=1 source_v001\n",cvTestfix12l->integer);
    cvLog=gi.cvar("kja_cr02_log","1",CVAR_ARCHIVE);cvRate=gi.cvar("kja_cr02_log_rate","20",CVAR_ARCHIVE);
    cvView=gi.cvar("kja_cr02_view_deg","70",CVAR_ARCHIVE);
    cvSteer=gi.cvar("kja_cr02_steer","1",CVAR_ARCHIVE); // STEER01: 0 = the v001 straight step
    cvUnstick=gi.cvar("kja_cr02_unstick","1",CVAR_ARCHIVE); // UNSTICK01: 0 = a box that starts in the world never moves (JA006)
    cvBody=gi.cvar("kja_cr02_body","1",0); // BODY02: 0 = the JA007 body (unscaled skeleton, hull-height box, no ride, no blade test)
    cvTop=gi.cvar("kja_cr02_top","1.0",0);cvHit=gi.cvar("kja_cr02_hit","0.8",0);cvRide=gi.cvar("kja_cr02_ride","1",0);
    cvRide13j=gi.cvar("kja_ride13j","1",0);
    gi.Printf("RIDE13J config v001 enabled=%d footing=full_box_clearance carry=native_barycentric shake=hostile_only\n",cvRide13j?cvRide13j->integer:1);
    cvStab=gi.cvar("kja_cr02_topstab","1",0); // TOPSTAB01: 0 = a swing on top of a creature stays a normal swing
    cvTopstab01=gi.cvar("kja_topstab01","1",CVAR_ARCHIVE);
    gi.Printf("TOPSTAB01 input config v003 enabled=%d buffer_ms=300 support=existing_mesh_or_proxy\n",cvTopstab01->integer);
    cvFree=gi.cvar("kja_cr02_freeout","1",0); // UNSTICK02: 0 = UNSTICK01 only (retry toward the target on a smaller box)
    cvTs13=gi.cvar("kja_topstab13m","1",CVAR_ARCHIVE);cvTsRoot=gi.cvar("kja_topstab13m_root","1",0);cvTsSpeed=gi.cvar("kja_topstab13m_speed","1.6",0);
    cvTsBlend=gi.cvar("kja_topstab13m_blend_ms","80",0);cvTsWinLo=gi.cvar("kja_topstab13m_win_lo","0.45",0);cvTsWinHi=gi.cvar("kja_topstab13m_win_hi","0.85",0);
    cvTsAssured=gi.cvar("kja_topstab13m_assured","1",0);cvTsAssuredAt=gi.cvar("kja_topstab13m_assured_at","0.60",0);cvTsChain=gi.cvar("kja_topstab13m_chain","1",0);
    cvTsFreeze=gi.cvar("kja_topstab13m_freeze_ms","90",0);cvTsKick=gi.cvar("kja_topstab13m_kick","1",0);cvTsKickDeg=gi.cvar("kja_topstab13m_kick_deg","1.2",0);
    // M2: the haste stays OFF until the bridge's RIDE13M buck tell accepts KJA_CR_IF_SHAKE (no red flash for a hastened throw otherwise).
    cvTsKickMs=gi.cvar("kja_topstab13m_kick_ms","180",0);cvTsSound=gi.cvar("kja_topstab13m_sound","1",0);cvTsHaste=gi.cvar("kja_topstab13m_haste","0",0);
    cvTsQuiet=gi.cvar("kja_topstab13m_quiet","1",0);cvTsTell=gi.cvar("kja_topstab13m_tell_gate","1",0);cvTsShakeFlag=gi.cvar("kja_topstab13m_shake_flag","1",0);
    gi.Printf("TOPSTAB13M config v002 enabled=%d root=%d speed=%.2f blend_ms=%d window=%.2f..%.2f assured=%d assured_at=%.2f chain=%d(queue>=.50 start=.85 max=3 recover_ms=600) freeze_ms=%d kick=%d(%.1fdeg/%dms) sound=%d haste=%d(2 stabs -> 2.0 s) quiet=%d(8 m) tell_gate=%d(no stab/chain/root during the warned shake) shake_flag=%d(intent KJA_CR_IF_SHAKE)\n",
        cvTs13->integer,cvTsRoot->integer,cvTsSpeed->value,cvTsBlend->integer,cvTsWinLo->value,cvTsWinHi->value,cvTsAssured->integer,cvTsAssuredAt->value,
        cvTsChain->integer,cvTsFreeze->integer,cvTsKick->integer,cvTsKickDeg->value,cvTsKickMs->integer,cvTsSound->integer,cvTsHaste->integer,cvTsQuiet->integer,
        cvTsTell->integer,cvTsShakeFlag->integer);
    cvTs13nAir=gi.cvar("kja_topstab13n_air","1",0); // TOPSTAB13N
    gi.Printf("TOPSTAB13N config v001 air=%d air_ms=%d air_margin_m=%.2f lock=mesh_glue shake_defer_s=%.2f stab_line=on_change\n",cvTs13nAir->integer,kja_ts13n::AirMs,kja_ts13n::AirMarginM,kja_ts13n::DeferS);
}
bool ts13on(){return cvTs13&&cvTs13->integer!=0;}
bool logOk(){
    if(!cvLog||!cvLog->integer)return false;const int sec=level.time/1000;
    if(sec!=glue.logSecond){glue.logSecond=sec;glue.logLines=0;}
    if(glue.logLines>=clampi(cvRate?cvRate->integer:20,1,200)){++glue.suppressed;return false;}
    ++glue.logLines;return true;
}
// ---- rows + landmark tracks -------------------------------------------------------------------------------------
void dirOf(const char* path,char* out,size_t n){
    Q_strncpyz(out,path,int(n));char* s1=strrchr(out,'/');char* s2=strrchr(out,'\\');char* s=s1>s2?s1:s2;if(s)s[1]=0;else out[0]=0;
}
void loadTracks(){
    char dir[260]={};
    if(cvTracks->string[0])Q_strncpyz(dir,cvTracks->string,sizeof dir);
    else{dirOf(glue.iniPath,dir,sizeof dir);Q_strcat(dir,sizeof dir,glue.T.g.landmarks.c_str());}
    const size_t n=strlen(dir);if(n&&dir[n-1]!='/'&&dir[n-1]!='\\')Q_strcat(dir,sizeof dir,"/");
    for(const kja_cr02::Creature& c:glue.T.cr){if(c.profile>=KJA_CR_P_COUNT)continue;
        char specific[260]{};const char* trackDir=dir;
        if(!cvTracks->string[0]&&!c.landmarks.empty()){
            dirOf(glue.iniPath,specific,sizeof specific);Q_strcat(specific,sizeof specific,c.landmarks.c_str());
            Q_strcat(specific,sizeof specific,"/");trackDir=specific;
        }
        char path[300];Com_sprintf(path,sizeof path,"%slandmarks_%s_%.2f_v001.txt",trackDir,c.id.c_str(),c.scale);
        std::string text,err;kja_cr02::TrackSet& ts=glue.tracks[c.profile];ts.tracks.clear();glue.E.tracks[c.profile]=nullptr;
        if(!kja_cr02::load_file(path,text)){gi.Printf("CREATURE02 tracks %s: none (%s); node/cap volumes refuse, arcs/rings/lines/cones run\n",c.id.c_str(),path);continue;}
        if(!ts.load_text(text,err)){gi.Printf("CREATURE02 tracks %s refused: %s\n",c.id.c_str(),err.c_str());ts.tracks.clear();continue;}
        glue.E.tracks[c.profile]=&ts;gi.Printf("CREATURE02 tracks %s: %d clips (%s)\n",c.id.c_str(),int(ts.tracks.size()),path);}
}
bool load(){
    cvars();
    if(!cvIni->string[0]){if(glue.loaded||glue.failed)close();return false;}
    if(glue.loaded&&!strcmp(glue.iniPath,cvIni->string))return true;
    if(glue.failed&&!strcmp(glue.iniPath,cvIni->string))return false;
    const auto cr05_table = [](const char* path, const char* name) {
        const char* leaf = path;
        for (; *path; ++path) if (*path == '/' || *path == '\\') leaf = path + 1;
        return !strcmp(leaf, name);
    };
    if (glue.loaded &&
        (cr05_table(glue.iniPath, "kja_creature_rows_CREATUREAI05_v001.ini") ||
         cr05_table(cvIni->string, "kja_creature_rows_CREATUREAI05_v001.ini"))) {
        // Finish the old ownership session before publishing a new table hash.
        for (int i = 0; i < int(KJA_CR_SLOTS); ++i)
            if (glue.E.live[i] || glue.k2.grants[i].object_id) return true;
        close();
    }
    glue.loaded=glue.failed=false;Q_strncpyz(glue.iniPath,cvIni->string,sizeof glue.iniPath);
    std::string text;
    if(!kja_cr02::load_file(glue.iniPath,text)){glue.failed=true;gi.Printf("CREATURE02 rows unreadable: %s (off)\n",glue.iniPath);return false;}
    if(!kja_cr02::parse_table(text,glue.T)){glue.failed=true;gi.Printf("CREATURE02 rows refused: %s (off)\n",glue.T.error.c_str());return false;}
    const auto bad=kja_cr02::check_contract(glue.T);
    if(!bad.empty()){glue.failed=true;gi.Printf("CREATURE02 rows violate the contract: %s (off)\n",bad[0].c_str());return false;}
    uint32_t session=uint32_t(kja_cr_win::now())^(GetCurrentProcessId()<<12)^0x43523032u;if(!session)session=1;
    glue.E.init(&glue.T,session);loadTracks();glue.loaded=true;glue.hash=glue.T.hash;
    for(int i=0;i<int(KJA_CR_SLOTS);++i){glue.lastAttack[i]=-2;glue.bodyNumber[i]=-1;}
    gi.Printf("CREATURE02 v001 rows=%s creatures=%d attacks=%d spawn_slots=%d hash=%08x session=%08x\n",glue.iniPath,
        int(glue.T.cr.size()),int(glue.T.at.size()),int(glue.T.spawn.size()),glue.T.hash,session);
    gi.Printf("RANCOR01 JA source_v001 enabled=%d ride=host_ack shake=owned_roar blend_ms=100 damage=k2_d20\n",int(glue.T.g.rancor01));
    gi.Printf("KLOR01 JA source_v001 enabled=%d cohort=4 sectors=opposite retreat=confirmed_half_deaths\n",int(glue.T.g.klor01));
    gi.Printf("TAMEFEEL JA source_v001 enabled=host_grant player_share_pct=%d engagement_m=%.1f cadence=RANCOR01\n",
        glue.T.g.tame_player_share_pct,glue.T.g.tame_engagement_m);
    r2::init(text);return true;
}
// ---- world services (K2 metres in, JA units for traces) ---------------------------------------------------------
const int kWorld=CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_MONSTERCLIP;
float hullUnits(float r){return std::min(r*metres,72.f);} // JA navigation half-width cap (plan 1.4.1)
void toUnits(V3 m,vec3_t out){out[0]=m.x*metres;out[1]=m.y*metres;out[2]=m.z*metres;}
bool svcLos(void*,V3 a,V3 b){
    vec3_t s,e;toUnits(a,s);toUnits(b,e);trace_t t;gi.trace(&t,s,nullptr,nullptr,e,ENTITYNUM_NONE,MASK_SOLID,G2_NOCOLLIDE,0);
    return !t.startsolid&&!t.allsolid&&t.fraction>=1.f;
}
// STEER01 v001 (Claude 2026-11-10; s12rc3 driven test: the Souls brain ran in place against the first obstacle because travel() ends at
// a blocked step): a hull box stopped by a wall slides along it; head-on it follows the wall one way round (remembered near that
// position for 2.5 s, reversed when that way is closed too). Ledges and rises still block: never falls, never climbs. A slid step
// still reports "blocked" (< 1), so charges keep ending at walls. cvar kja_cr02_steer 0 = the v001 straight step exactly.
struct SteerMemo{float x=0,y=0;int sign=0;int until=0;};
SteerMemo steerMemo[8];
SteerMemo& steerOf(const vec3_t at){
    SteerMemo* best=nullptr;SteerMemo* oldest=&steerMemo[0];float bd=(3.f*metres)*(3.f*metres);
    for(SteerMemo& m:steerMemo){const float dx=m.x-at[0],dy=m.y-at[1],d=dx*dx+dy*dy;
        if(m.until>level.time&&d<bd){bd=d;best=&m;}
        if(m.until<oldest->until)oldest=&m;}
    if(best)return *best;
    *oldest=SteerMemo{};return *oldest;
}
bool steerGround(const vec3_t at,float r,float* z){ // the v001 floor rule: a floor within one step below, no ledge, no steep plane
    vec3_t down;VectorCopy(at,down);down[2]-=2.f*STEPSIZE;vec3_t top;VectorCopy(at,top);top[2]+=STEPSIZE;
    vec3_t fm={-r*.5f,-r*.5f,0},fx={r*.5f,r*.5f,1};trace_t f;gi.trace(&f,top,fm,fx,down,ENTITYNUM_NONE,kWorld,G2_NOCOLLIDE,0);
    if(f.startsolid||f.allsolid||f.fraction>=1.f||f.plane.normal[2]<.7f)return false;
    *z=f.endpos[2];return true;
}
// Full footprint qualification for the rancor; root support remains the centre on a coherent slope.
bool rancorGround(const vec3_t at,float r,float* z){
    float support=0,spread=0;
    const auto probe=[&](float x,float y,float hint,float& floor){
        const float reach=std::max(float(STEPSIZE),r*.65f);
        vec3_t top={x*metres,y*metres,hint*metres+reach};
        vec3_t down={top[0],top[1],hint*metres-reach-2.f*STEPSIZE};trace_t f;
        gi.trace(&f,top,nullptr,nullptr,down,ENTITYNUM_NONE,kWorld,G2_NOCOLLIDE,0);
        if(f.startsolid||f.allsolid||f.fraction>=1.f||f.plane.normal[2]<.7f)return false;
        floor=f.endpos[2]/metres;return true;
    };
    if(!kja_pt1cr::footprint(at[0]/metres,at[1]/metres,at[2]/metres,r/metres,probe,support,spread))return false;
    if(support*metres>at[2]+STEPSIZE||support*metres<at[2]-2.f*STEPSIZE)return false;
    *z=support*metres;return true;
}
// UNSTICK01 v001 (Claude 2026-11-10; director playing showcase 12d: "the borhek spawned stuck in a piece of geometry"): the brain takes
// a body where K2 left it, and K2 lets a creature stand closer to a wall than its JA box allows. A box that starts in the world used
// to end every step at once, so the creature ran in place for good. Now the step retries on a narrower, then lower box until one is
// free; the full box is tried first on every step, so it returns as soon as it fits. cvar kja_cr02_unstick 0 = the JA006 rule.
// UNSTICK02 v001 (Claude 2026-11-10; showcase 12e driven test: the Borhek stayed at (57.95,24.28) m for 2.5 minutes, 39 un-stick
// tries): UNSTICK01 only retried the step toward the target on a smaller box, so a body pushed into the dock front kept pushing
// into it. A full box that starts in the world now walks to the nearest spot where the full box is free: rings of 0.5 m up to
// 4 m, 16 directions, floor rule kept, straight line open for a thin probe; one step length per call. cvar kja_cr02_freeout.
bool freeSpot(const vec3_t s,float r,float h,vec3_t out){
    static float memoS[2]={0,0},memoC[3]={0,0,0};static int memoUntil=0;static bool memoOk=false;
    if(level.time<memoUntil&&level.time+1000>memoUntil&&std::fabs(memoS[0]-s[0])<24.f&&std::fabs(memoS[1]-s[1])<24.f){if(memoOk)VectorCopy(memoC,out);return memoOk;}
    memoS[0]=s[0];memoS[1]=s[1];memoUntil=level.time+250;memoOk=false;
    const vec3_t mins={-r,-r,float(STEPSIZE)},maxs={r,r,h},pmin={-4.f,-4.f,float(STEPSIZE)},pmax={4.f,4.f,float(STEPSIZE)+16.f};
    trace_t t;gi.trace(&t,s,pmin,pmax,s,ENTITYNUM_NONE,kWorld,G2_NOCOLLIDE,0);const bool buried=t.startsolid||t.allsolid;
    for(int ring=1;ring<=(buried?4:8);++ring){const float d=float(ring)*.5f*metres;
        for(int k=0;k<16;++k){const float ang=float(k)*float(M_PI)/8.f;vec3_t c={s[0]+std::cos(ang)*d,s[1]+std::sin(ang)*d,s[2]};float z=0;
            if(!steerGround(c,r,&z))continue;
            c[2]=z;gi.trace(&t,c,mins,maxs,c,ENTITYNUM_NONE,kWorld,G2_NOCOLLIDE,0);if(t.startsolid||t.allsolid)continue;
            if(!buried){gi.trace(&t,s,pmin,pmax,c,ENTITYNUM_NONE,kWorld,G2_NOCOLLIDE,0);if(t.startsolid||t.allsolid||t.fraction<1.f)continue;}
            VectorCopy(c,memoC);VectorCopy(c,out);memoOk=true;return true;}}
    return false;
}
float svcStepWorld(void*,V3 a,V3 b,float radius,V3* landed){
    float r=hullUnits(radius);const float h=std::max(STEPSIZE+8.f,2.5f*metres); // body box from step height to 2.5 m
    vec3_t mins={-r,-r,float(STEPSIZE)},maxs={r,r,h},s,e;toUnits(a,s);toUnits(b,e);e[2]=s[2];
    trace_t t;gi.trace(&t,s,mins,maxs,e,ENTITYNUM_NONE,kWorld,G2_NOCOLLIDE,0);
    if((t.startsolid||t.allsolid)&&cvUnstick&&cvUnstick->integer&&cvFree&&cvFree->integer){ // UNSTICK02: out to the nearest free spot
        vec3_t c;static int nextFreeLog=0;
        if(freeSpot(s,r,h,c)){
            const float dx=c[0]-s[0],dy=c[1]-s[1],d=std::sqrt(dx*dx+dy*dy);
            const float sx=e[0]-s[0],sy=e[1]-s[1],want=std::max(6.f,std::sqrt(sx*sx+sy*sy)),k=std::min(1.f,want/std::max(1.f,d));
            const vec3_t to={s[0]+dx*k,s[1]+dy*k,s[2]};float z=c[2];
            if(k>=1.f||steerGround(to,std::max(8.f,r*.3f),&z)){
                if(level.time>=nextFreeLog){nextFreeLog=level.time+1000;
                    gi.Printf("CREATURE02 freeout at (%.2f,%.2f,%.2f) m: the %.0f u box starts in the world, walking %.2f m to the free spot (%.2f,%.2f)\n",
                        a.x,a.y,a.z,r,d/metres,c[0]/metres,c[1]/metres);}
                *landed=k>=1.f?V3{c[0]/metres,c[1]/metres,c[2]/metres}:V3{to[0]/metres,to[1]/metres,z/metres};return .5f;}
        }
    }
    if((t.startsolid||t.allsolid)&&cvUnstick&&cvUnstick->integer){
        static const float kR[4]={.75f,.5f,.5f,.3f},kH[4]={1.f,1.f,.6f,.6f};static int nextLog=0;
        const float full=r;
        for(int k=0;k<4&&(t.startsolid||t.allsolid);++k){
            r=std::max(8.f,full*kR[k]);VectorSet(mins,-r,-r,float(STEPSIZE));VectorSet(maxs,r,r,std::max(STEPSIZE+8.f,h*kH[k]));
            gi.trace(&t,s,mins,maxs,e,ENTITYNUM_NONE,kWorld,G2_NOCOLLIDE,0);}
        if(level.time>=nextLog){nextLog=level.time+2000;
            gi.Printf("CREATURE02 unstick at (%.2f,%.2f,%.2f) m: the %.0f u box starts in the world, step on %.0f x %.0f u %s\n",a.x,a.y,a.z,
                full,r,maxs[2],(t.startsolid||t.allsolid)?"refused (still solid)":"allowed");}
    }
    if(t.startsolid||t.allsolid){*landed=a;return 0.f;}
    float z=0;
    if(t.fraction<1.f&&cvSteer&&cvSteer->integer){
        const float dx=e[0]-s[0],dy=e[1]-s[1],L=std::sqrt(dx*dx+dy*dy);
        const float nx=t.plane.normal[0],ny=t.plane.normal[1],nl=std::sqrt(nx*nx+ny*ny);
        if(L>1.f&&nl>.3f){ // a wall, not a floor or ceiling plane
            const float tx=-ny/nl,ty=nx/nl,along=(dx*tx+dy*ty)/L; // wall tangent and how much of the step runs along it
            SteerMemo& m=steerOf(s);
            int sign=along>.2f?1:along<-.2f?-1:(m.sign?m.sign:1);
            if(m.sign&&std::fabs(along)<.6f)sign=m.sign; // roughly head-on: keep going the same way round
            const float want=L*std::max(.7f,std::fabs(along));
            for(int k=0;k<2;++k,sign=-sign){
                vec3_t from={t.endpos[0]+nx/nl*.5f,t.endpos[1]+ny/nl*.5f,t.endpos[2]};
                vec3_t to={from[0]+tx*float(sign)*want,from[1]+ty*float(sign)*want,from[2]};
                trace_t u;gi.trace(&u,from,mins,maxs,to,ENTITYNUM_NONE,kWorld,G2_NOCOLLIDE,0);
                if(u.startsolid||u.allsolid||u.fraction*want<1.f)continue; // closed this way: try the other
                if(!steerGround(u.endpos,r,&z))continue;
                m.x=u.endpos[0];m.y=u.endpos[1];m.sign=sign;m.until=level.time+2500;
                *landed=V3{u.endpos[0]/metres,u.endpos[1]/metres,z/metres};return .5f;}
        }
    }
    if(!steerGround(t.endpos,r,&z)){*landed=a;return 0.f;} // ledge or wall: never falls/climbs
    *landed=V3{t.endpos[0]/metres,t.endpos[1]/metres,z/metres};return t.fraction;
}
// PT1CREATURE01: only allied rancors reserve their full body disc around the party.
// The world trace still owns terrain; this refuses displacement, never moves another actor.
float svcStep(void* ctx,V3 a,V3 b,float radius,V3* landed){
    const float fraction=svcStepWorld(ctx,a,b,radius,landed);
    int mover=-1;for(int i=0;i<int(KJA_CR_SLOTS);++i)if(glue.E.live[i]&&
        glue.E.brain[i].profile==KJA_CR_P_RANCOR&&(glue.k2.grants[i].flags&kja_tame::AllyCreature)&&
        kja_cr02::len2d(a-glue.E.brain[i].feet)<.01f&&std::fabs(a.z-glue.E.brain[i].feet.z)<.1f){mover=i;break;}
    // travel() can split a hitch into several <=3 m legs before Brain::feet is updated.
    // Carry the mover only across an adjacent leg in this same simulation frame.
    static int previous=-1,previousTime=-1;static uint32_t previousId=0,previousGen=0,previousEpoch=0;static V3 previousEnd{};
    if(mover<0&&previous>=0&&previousTime==level.time&&glue.E.live[previous]){
        const auto& p=glue.E.brain[previous];
        if(p.id==previousId&&p.generation==previousGen&&p.owner_epoch==previousEpoch&&
           std::fabs(p.C().hull_r-radius)<.001f&&kja_cr02::len2d(a-previousEnd)<.01f&&std::fabs(a.z-previousEnd.z)<.1f)mover=previous;
    }
    if(mover<0)return fraction;
    previous=mover;previousTime=level.time;previousId=glue.E.brain[mover].id;
    previousGen=glue.E.brain[mover].generation;previousEpoch=glue.E.brain[mover].owner_epoch;
    const auto& brain=glue.E.brain[mover];
    auto clear=[&](gentity_t* e){
        if(!e||!e->inuse||!e->client||e->health<=0)return true;
        const float bottom=(e->currentOrigin[2]+e->mins[2])/metres,top=(e->currentOrigin[2]+e->maxs[2])/metres;
        if(bottom>=a.z+brain.C().hull_h||top<=a.z)return true;
        const float r=radius+std::max(std::fabs(e->maxs[0]),std::fabs(e->maxs[1]))/metres+.25f;
        return kja_pt1cr::party_clear(a.x,a.y,landed->x,landed->y,e->currentOrigin[0]/metres,e->currentOrigin[1]/metres,r);
    };
    bool ok=clear(&g_entities[0]);
    for(int j=0;j<int(KJA_NPC_SLOTS)&&ok;++j)if(j!=mover&&live(slots[j])&&kja_companion::ally(slots[j].grant))ok=clear(slots[j].ent);
    if(!ok){*landed=a;previousEnd=a;return 0.f;}previousEnd=*landed;return fraction;
}
float svcFloor(void*,V3 at){
    vec3_t a,b;toUnits(at,a);a[2]+=2.f;b[0]=a[0];b[1]=a[1];b[2]=a[2]-6.f*metres;trace_t t;
    gi.trace(&t,a,nullptr,nullptr,b,ENTITYNUM_NONE,MASK_SOLID,G2_NOCOLLIDE,0);
    return !t.startsolid&&!t.allsolid&&t.fraction<1.f?t.endpos[2]/metres:at.z-100.f;
}
float svcLane(void*,V3 a,float yaw,float dist,float radius){
    const float r=hullUnits(radius);vec3_t mins={-r,-r,float(STEPSIZE)},maxs={r,r,std::max(STEPSIZE+8.f,2.5f*metres)},s,e;toUnits(a,s);
    e[0]=s[0]+std::cos(yaw)*dist*metres;e[1]=s[1]+std::sin(yaw)*dist*metres;e[2]=s[2];
    trace_t t;gi.trace(&t,s,mins,maxs,e,ENTITYNUM_NONE,kWorld,G2_NOCOLLIDE,0);
    return (t.startsolid||t.allsolid)?0.f:t.fraction*dist;
}
// The player's REAL collider in K2 metres + the grounded measurement (feet height above the traced floor).
kja_cr02::Target player(){
    kja_cr02::Target t;gentity_t* pl=&g_entities[0];if(!pl->inuse||!pl->client||pl->health<=0)return t;
    const playerState_t& ps=pl->client->ps;t.valid=true;
    t.col.feet=V3{pl->currentOrigin[0]/metres,pl->currentOrigin[1]/metres,(pl->currentOrigin[2]+pl->mins[2])/metres};
    t.col.radius=std::max(pl->maxs[0],pl->maxs[1])/metres;t.col.height=(pl->maxs[2]-pl->mins[2])/metres;
    vec3_t s={pl->currentOrigin[0],pl->currentOrigin[1],pl->currentOrigin[2]+pl->mins[2]+1.f},e={s[0],s[1],s[2]-6.f*metres};
    vec3_t fm={-4,-4,0},fx={4,4,1};trace_t f;gi.trace(&f,s,fm,fx,e,0,MASK_SOLID,G2_NOCOLLIDE,0);
    const float floorZ=(!f.startsolid&&f.fraction<1.f)?f.endpos[2]/metres:t.col.feet.z;
    t.floor_z=floorZ;t.col.above_floor=std::max(0.f,t.col.feet.z-floorZ);
    t.airborne=ps.groundEntityNum==ENTITYNUM_NONE; // jump/Force jump/wall-run: real physics state, not an input request
    t.down=PM_InKnockDown(const_cast<playerState_t*>(&ps))!=qfalse;t.held=playerHeld;
    t.weapon_firing=ps.weaponstate==WEAPON_FIRING;
    t.evaded=PM_InRoll(const_cast<playerState_t*>(&ps))!=qfalse||PM_InCartwheel(ps.legsAnim)!=qfalse;
    return t;
}
bool onScreen(const kja_cr02::Target& t,V3 at){
    gentity_t* pl=&g_entities[0];if(!pl->client)return true;
    const float view=float(clampi(cvView?cvView->integer:70,20,180))*float(M_PI)/180.f;
    const float yaw=pl->client->ps.viewangles[YAW]*float(M_PI)/180.f;const V3 d=at-t.col.feet;
    return std::fabs(kja_cr02::wrap(std::atan2(d.y,d.x)-yaw))<=view;
}
// ---- proxy body ---------------------------------------------------------------------------------------------------
bool bodyIndex(int i){
    if(i<0||i>=int(KJA_CR_SLOTS)||!glue.loaded||!glue.E.live[i])return false;const Slot& s=slots[i];
    const kja_cr02::Brain& b=glue.E.brain[i];
    return s.state==KJA_NPC_JA_ACTIVE&&s.id==b.id&&s.epoch==b.owner_epoch&&s.generation==b.generation&&live(s);
}
// ---- BODY02 v001 (Claude 2026-11-10) -------------------------------------------------------------------------------------
// Director, playing showcase 12d against the Oberon rancor: "I can not jump on top of it, I can't damage it from standing on pillars or
// jumping and swinging"; wanted: "collision for jumping on top of it ... and stabbing it while on top of it". That session's log has
// no saber and no blaster verdict against it in five minutes (61 bursts); every health drop was a saber throw or a Force cast.
// Cause: the JA body is the slot's hidden human NPC. Engine traces with Ghoul2 collision (blades, bolts) only count where they cross
// the UNSCALED human skeleton in the middle of the box, and the box was hull_height tall (13.76 m for Oberon: nothing to land on).
// With cvar kja_cr02_body 1 (0 = the JA007 body exactly):
//  1. the skeleton is scaled to fill the box (s.modelScale; origin 24*sz above the feet, as the engine expects of a player model);
//  2. the box is max(nav half-width, hull radius * kja_cr02_hit) wide and ends at the back (grant h_tell * kja_cr02_top), so the player
//     can land on it. The body reports "in the air", which keeps JA's landed-on-a-character rule (jump off + knock down, g_active)
//     away; while a living character is inside the box it is shot-solid only (CONTENTS_SHOTCLIP): nobody is held inside it;
//  3. a player standing on the box moves with it (kja_cr02_ride);
//  4. the player's blades are tested against the whole volume (upright cylinder, feet to hull height) every frame of an attack; a touch
//     goes through KJA_CombatDamage like every saber contact (CB01 admits one per swing), so K2 still rolls each hit.
struct BodyBox{float r=0,top=0,lift=0,sx=1,sy=1,sz=1;};
BodyBox bodyBox(const kja_cr_grant& g,float navR,float hullH){
    BodyBox x;const float full=g.hull_radius_cm*.01f*metres,tell=g.h_tell_cm*.01f*metres;
    const float hit=std::min(1.f,std::max(.3f,cvHit?cvHit->value:.8f)),topK=std::min(1.5f,std::max(.4f,cvTop?cvTop->value:1.f));
    x.r=std::max(navR,full*hit);x.top=std::min(hullH,std::max(48.f,(tell>1.f?tell:hullH)*topK));
    x.sz=x.top/60.f;x.sx=x.r/7.f;x.sy=x.r/12.f;x.lift=24.f*x.sz; // a JA humanoid: 60 u tall, about 7 u deep and 12 u wide each side
    return x;
}
bool bodyOccupied(const gentity_t* self,const vec3_t o,const BodyBox& x){ // would the solid box hold a living, moving character?
    const float lo=o[2]-x.lift,hi=lo+x.top;
    for(int n=0;n<globals.num_entities;++n){gentity_t* c=&g_entities[n];
        if(c==self||!c->inuse||!c->client||c->health<=0||KJA_NpcFrozen(c))continue;
        const float* p=c->client->ps.origin;const float pr=std::max(c->maxs[0],c->maxs[1]);
        if(std::fabs(p[0]-o[0])>=x.r+pr||std::fabs(p[1]-o[1])>=x.r+pr)continue;
        if(p[2]+c->mins[2]>=hi-.5f||p[2]+c->maxs[2]<=lo)continue; // standing on the top is not "inside"
        return true;}
    return false;
}
bool bodySegment(const vec3_t a,const vec3_t b,const vec3_t c,float r,float lo,float hi,vec3_t out){
    const auto t=kja_slice::cylinder(a,b,c,r,lo,hi);if(!t.hit)return false;
    for(int j=0;j<3;++j)out[j]=a[j]+(b[j]-a[j])*t.fraction;
    return true;
}
// SLICE01: JKA WP_SaberDamageTrace (wp_saber.cpp:4944-5083) traces the base,
// shaft at 8 then 12-unit intervals, and tip, with angular subdivisions (.33).
// BODY02 had only a current blade and tip path, so a jumping shaft could tunnel.
bool bodySweepSegment(const vec3_t a,const vec3_t b,const vec3_t c,float r,float lo,float hi,vec3_t out){
    if(!bodySegment(a,b,c,r,lo,hi,out))return false;
    trace_t wall;gi.trace(&wall,a,nullptr,nullptr,out,0,kWorld,G2_NOCOLLIDE,0);
    return !wall.startsolid&&!wall.allsolid&&wall.fraction>=1.f;
}
bool bodySweep(const bladeInfo_t& bl,const vec3_t tip,const vec3_t c,float r,float lo,float hi,vec3_t out){
    if(bl.lengthOld<4.f)return false;
    vec3_t was;VectorMA(bl.muzzlePointOld,bl.lengthOld,bl.muzzleDirOld,was);
    // Preserve BODY02's teleport/stale-pose bound and check the base as well.
    if(Distance(tip,was)>=160.f||Distance(bl.muzzlePoint,bl.muzzlePointOld)>=160.f)return false;
    if(bodySweepSegment(bl.muzzlePointOld,bl.muzzlePoint,c,r,lo,hi,out))return true;
    vec3_t oldAngles,newAngles;vectoangles(bl.muzzleDirOld,oldAngles);vectoangles(bl.muzzleDir,newAngles);
    const float dot=std::max(-1.f,std::min(1.f,DotProduct(bl.muzzleDirOld,bl.muzzleDir)));
    const int turns=std::max(1,int(std::ceil((1.f-dot)/.33f)));
    vec3_t base1,dir1;VectorCopy(bl.muzzlePointOld,base1);VectorCopy(bl.muzzleDirOld,dir1);
    for(int turn=1;turn<=turns;++turn){
        const float f=float(turn)/float(turns);vec3_t base2,dir2,angles;
        for(int j=0;j<3;++j){base2[j]=bl.muzzlePointOld[j]+(bl.muzzlePoint[j]-bl.muzzlePointOld[j])*f;
            angles[j]=LerpAngle(oldAngles[j],newAngles[j],f);}
        AngleVectors(angles,dir2,nullptr,nullptr);
        for(float step=8.f;step<std::min(bl.length,bl.lengthOld);step+=12.f){
            vec3_t a,b;VectorMA(base1,step,dir1,a);VectorMA(base2,step,dir2,b);
            if(bodySweepSegment(a,b,c,r,lo,hi,out))return true;
        }
        vec3_t end1,end2;
        const float len1=bl.lengthOld+(bl.length-bl.lengthOld)*float(turn-1)/float(turns);
        const float len2=bl.lengthOld+(bl.length-bl.lengthOld)*f;
        VectorMA(base1,len1,dir1,end1);VectorMA(base2,len2,dir2,end2);
        if(bodySweepSegment(end1,end2,c,r,lo,hi,out))return true;
        VectorCopy(base2,base1);VectorCopy(dir2,dir1);
    }
    return false;
}
// TOPSTAB01 v001 (Claude 2026-11-10; director: "the guaranteed damage should come from jumping on top of the large creatures and
// doing the stab move"): while the player stands on a large creature (hull half-width of 1 m or more), a saber swing becomes
// JA's stab-down (single, dual or staff clip). While that stab runs the slot's intent carries a stamp (reserved[1], unused in
// protocol v1); K2 makes the stab's blade contact an automatic hit and takes no tempo token for it. The blade test waits
// 250 ms so the stamp is in the shared block before the contact. cvar kja_cr02_topstab 0 = off.
const uint32_t kTopStab=0x42415453u; // bytes S,T,A,B
bool stabMove(int m){return m==LS_STABDOWN||m==LS_STABDOWN_STAFF||m==LS_STABDOWN_DUAL;}
// ---- TOPSTAB13M v001 helpers -------------------------------------------------------------------------------------------
// (v002 M1: g_saberAnimSpeed / G_SoundAtSpot are declared at global scope above the namespace.)
// v002 M2: the warned rider shake of slot i is running (the brain's Bellow on its shake clip, from the visible roar until the
// throw or its end). Tamed creatures never shake. While it runs: no creature stab starts or chains, a running one is cut, no root.
bool ts13Tell(int i){
    if(!ts13on()||!cvTsTell||!cvTsTell->integer||i<0||i>=int(KJA_CR_SLOTS)||!glue.E.live[i])return false;
    return glue.E.brain[i].shaking&&!(glue.k2.grants[i].flags&kja_tame::AllyCreature);
}
// E: the stab clip at speed k for this one SetAnim (PM_SaberStartTransAnim multiplies saber[0].animSpeedScale for BOTH_STABDOWN*,
// so torsoAnimTimer = 34 frames * 50 ms / 1.6 = 1062 ms); g_saberAnimSpeed != 1 (cheat cvar) keeps its own rate.
int playStab(gentity_t* pl,int anim,bool restart,int blend){
    playerState_t& ps=pl->client->ps;const float k=std::max(1.f,std::min(2.5f,cvTsSpeed?cvTsSpeed->value:1.6f));
    const float keep=ps.saber[0].animSpeedScale;if(!g_saberAnimSpeed||g_saberAnimSpeed->value==1.f)ps.saber[0].animSpeedScale=keep*k;
    NPC_SetAnim(pl,SETANIM_BOTH,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|(restart?SETANIM_FLAG_RESTART:0),blend);
    ps.saber[0].animSpeedScale=keep;return ps.torsoAnimTimer;
}
bool ts13_rooted(){const gentity_t* pl=&g_entities[0];return ts13on()&&cvTsRoot&&cvTsRoot->integer&&glue.stabRoot&&pl->client&&stabMove(pl->client->ps.saberMove)
    &&!ts13Tell(glue.stabSlot);} // v002 M2: never rooted during the warned shake
uint32_t ts13_root_id(){return glue.stabSlot>=0&&glue.stabSlot<int(KJA_CR_SLOTS)?slots[glue.stabSlot].id:0u;}
void ts13_drift(float m){if(glue.stabRoot)glue.stabDrift+=m;}
void ts13Unfreeze();
void ts13_freeze_hold(playerState_t& ps){if(!glue.freezeOn)return;if(level.time>=glue.freezeUntil||level.time<glue.freezeStart){ts13Unfreeze();return;}ps.torsoAnimTimer=glue.freezeTimer;ps.legsAnimTimer=glue.freezeLegs;if(ps.weaponTime>0)ps.weaponTime=glue.freezeTimer;}
void ts13Unfreeze(){
    gentity_t* pl=&g_entities[0];if(!glue.freezeOn)return;glue.freezeOn=false;
    if(glue.stabRoot&&glue.stabSlot>=0)glue.stabStart[glue.stabSlot]+=level.time-glue.freezeStart; // the clip did not advance while paused
    if(!pl->inuse||!pl->client||!pl->ghoul2.size()||pl->playerModel<0)return;CGhoul2Info* g2=&pl->ghoul2[pl->playerModel];const int t=KJA_TopStabCgTime();
    // Unpause only a bone that is still paused (a new SetAnim during the hold already cleared it).
    if(pl->rootBone>=0&&gi.G2API_IsPaused(g2,"model_root"))gi.G2API_PauseBoneAnimIndex(g2,pl->rootBone,t);
    if(pl->motionBone>=0&&gi.G2API_IsPaused(g2,"Motion"))gi.G2API_PauseBoneAnimIndex(g2,pl->motionBone,t);
    if(pl->lowerLumbarBone>=0&&gi.G2API_IsPaused(g2,"lower_lumbar"))gi.G2API_PauseBoneAnimIndex(g2,pl->lowerLumbarBone,t);
}
// Mesh support has its own stable ground reference. A proxy-top contact
// cannot stamp guaranteed damage once this actor is managed by the mesh.
bool meshRider(int i,int body){
    const auto& slot=slots[i];
    return KJA_MeshManaged(slot.id,slot.generation,slot.epoch,body)
        ?KJA_MeshStand(slot.id,slot.generation,slot.epoch,body)
        :g_entities[0].client->ps.groundEntityNum==body;
}
// TOPSTAB01 input v003: an actual attack command owns the request. PM_SaberInAttack
// excludes windups/transitions/bounces and is not an input test. Keep meshRider unchanged.
// TOPSTAB13M: a stab of startTopStab is running (or chained); the mesh pre-move roots the rider from here on.
void ts13Started(int i,bool chained){
    const playerState_t& ps=g_entities[0].client->ps;
    glue.stabRoot=true;glue.stabSlot=i;glue.stabDur=std::max(1,ps.torsoAnimTimer);glue.stabTorso=ps.torsoAnim;++glue.stabSerial;if(!chained)glue.stabDrift=0;
    kja_ts13::started(glue.chain,chained);
    if(!glue.lockOn&&KJA_MeshLockBegin(slots[i].id,i)){glue.lockOn=true;glue.deferLogged=false;} // TOPSTAB13N: the rider stays on the back for the whole chain
    gi.Printf("TOPSTAB13M stab v001 slot=%d id=%08x n=%d ms=%d speed=%.2f blend_ms=%d window=%.2f..%.2f assured_at=%.2f root=%d stock_forward=cleared\n",
        i,slots[i].id,glue.chain.count,ps.torsoAnimTimer,cvTsSpeed->value,chained?100:cvTsBlend->integer,cvTsWinLo->value,cvTsWinHi->value,cvTsAssuredAt->value,cvTsRoot->integer);
}
const char* startTopStab(int i,gentity_t* e,const kja_cr_grant& g,bool requested){
    gentity_t* pl=&g_entities[0];
    if(!cvStab||!cvStab->integer)return "disabled";
    if(requested&&(!cvBody||!cvBody->integer))return "body_disabled";
    if(g.hull_radius_cm<100)return "profile_too_small"; // existing grant-size admission
    if(!pl->inuse||!pl->client||pl->health<=0)return "player_dead";
    playerState_t& ps=pl->client->ps;
    if(ps.weapon!=WP_SABER)return "requires_saber";
    if(ps.saberInFlight)return "saber_in_flight";
    if(!meshRider(i,e->s.number))return "no_support";
    if(requested&&ts13on()&&cvTsChain&&cvTsChain->integer&&!stabMove(ps.saberMove)&&level.time<glue.chain.recover_until)return "recovering"; // TOPSTAB13M F
    if(requested&&(playerHeld||KJA_RancorHeld(pl)||PM_InKnockDown(&ps)||PM_InRoll(&ps)||PM_InCartwheel(ps.legsAnim)
        ||ps.pm_type!=PM_NORMAL||ps.saberLockTime>level.time||ps.weaponstate==WEAPON_DROPPING||ps.weaponstate==WEAPON_RAISING
        ||(ps.torsoAnimTimer>0&&(PM_ForceAnim(ps.torsoAnim)||PM_PainAnim(ps.torsoAnim)))))return "player_busy";
    if(stabMove(ps.saberMove)){glue.stabUntil[i]=level.time+300;return "already_active";}
    if(!ps.SaberActive())return "saber_inactive";
    if(!requested&&(!PM_SaberInAttack(ps.saberMove)||ps.saberBlocked!=BLOCKED_NONE))return "no_attack";
    if(ts13Tell(i))return "shake_telegraph"; // TOPSTAB13M v002 M2: the warned throw-off is running: keep the rider free to jump
    const int move=ps.dualSabers&&ps.saber[1].Active()?LS_STABDOWN_DUAL:ps.SaberStaff()?LS_STABDOWN_STAFF:LS_STABDOWN;
    const int anim=move==LS_STABDOWN_DUAL?BOTH_STABDOWN_DUAL:move==LS_STABDOWN_STAFF?BOTH_STABDOWN_STAFF:BOTH_STABDOWN;
    if(ts13on())playStab(pl,anim,false,clampi(cvTsBlend?cvTsBlend->integer:80,0,350)); // TOPSTAB13M E
    else NPC_SetAnim(pl,SETANIM_BOTH,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
    if(ps.torsoAnim!=anim||(requested&&ps.torsoAnimTimer<=0))return "animation_unavailable";
    ps.saberMove=move;ps.saberBlocking=BLK_TIGHT;ps.saberBlocked=BLOCKED_NONE;ps.weaponTime=ps.torsoAnimTimer;ps.weaponstate=WEAPON_FIRING;
    glue.stabStart[i]=level.time;glue.stabUntil[i]=level.time+300;
    gi.Printf("CREATURE02 top_stab slot=%d id=%08x move=%d anim=%d ms=%d\n",i,slots[i].id,move,anim,ps.torsoAnimTimer);
    if(ts13on())ts13Started(i,false);
    return "started";
}
void topStab(int i,gentity_t* e,const kja_cr_grant& g){
    // Off restores the old swing conversion. On only maintains an existing stab here;
    // fresh starts come from the captured command, before Pmove can consume it.
    if(!cvTopstab01||!cvTopstab01->integer||(g_entities[0].client&&stabMove(g_entities[0].client->ps.saberMove)))
        startTopStab(i,e,g,false);
}
void topStabResult(const char* result,const char* reason,int i){
    if(ts13on()&&cvTsQuiet&&cvTsQuiet->integer&&!glue.stabNear)return; // TOPSTAB13M J: TOPSTAB01 lines only within 8 m of a creature or on one
    if(strcmp(result,"request")){const uint32_t sid=i>=0?slots[i].id:glue.stabTarget; // TOPSTAB13N: one line per creature on change of (state, why)
        const char* state=!strcmp(result,"accepted")?(!strcmp(reason,"already_active")?"running":"started"):result;
        if(sid!=glue.ts13nId||strcmp(state,glue.ts13nState)||strcmp(reason,glue.ts13nWhy)){glue.ts13nId=sid;glue.ts13nState=state;glue.ts13nWhy=reason;
            gi.Printf("TOPSTAB13N stab id=%08x state=%s why=%s air=%d lock=%d\n",sid,state,reason,int(glue.airPress),int(glue.lockOn));}}
    const auto* pl=&g_entities[0];const auto* ps=pl->client?&pl->client->ps:nullptr;
    gi.Printf("TOPSTAB01 input v003 request=%u result=%s reason=%s slot=%d id=%08x gen=%u owner=%u ground=%d support=%d move=%d blocked=%d age_ms=%d\n",
        glue.stabRequest,result,reason,i,i>=0?slots[i].id:glue.stabTarget,i>=0?slots[i].generation:glue.stabGeneration,i>=0?slots[i].epoch:glue.stabOwner,
        ps?ps->groundEntityNum:ENTITYNUM_NONE,i>=0&&ps?int(meshRider(i,glue.bodyNumber[i])):0,
        ps?ps->saberMove:0,ps?ps->saberBlocked:0,level.time-glue.stabInputAt);
}
void topStabPending(){
    const auto now=kja_cr_win::now();
    const bool current=glue.loaded&&glue.haveK2&&usable&&kja_cr_win::fresh(glue.k2.qpc,now,kja_cr_win::frequency())
        &&(glue.k2.flags&KJA_CR_K_ENABLED)&&!(glue.k2.flags&(KJA_CR_K_PAUSED|KJA_CR_K_LOADING));
    if(!current||!cvTopstab01||!cvTopstab01->integer||level.time<glue.stabInputAt){
        // Release may have been consumed by GUI/pause rather than the live command hook.
        glue.stabHeld=false;
        if(glue.stabPending)topStabResult("refused","inactive_or_stale",-1);
        glue.stabPending=false;return;
    }
    if(!glue.stabPending)return;
    if(level.time>glue.stabInputUntil){topStabResult("refused",glue.stabReason,-1);glue.stabPending=false;return;}
    bool identity=false;
    for(int i=0;i<int(KJA_CR_SLOTS);++i)if(bodyIndex(i)){
        if(glue.stabTarget&&(slots[i].id!=glue.stabTarget||slots[i].generation!=glue.stabGeneration||slots[i].epoch!=glue.stabOwner))continue;
        identity=true;
        if(!meshRider(i,glue.bodyNumber[i]))continue;
        // Bind a buffered press to the first actual support; it cannot transfer to another beast.
        glue.stabTarget=slots[i].id;glue.stabGeneration=slots[i].generation;glue.stabOwner=slots[i].epoch;
        const char* why=startTopStab(i,slots[i].ent,glue.k2.grants[i],true);glue.stabReason=why;
        if(!strcmp(why,"saber_inactive")||!strcmp(why,"player_busy")||!strcmp(why,"recovering"))return; // short ignite/reaction/recovery window
        topStabResult(!strcmp(why,"started")||!strcmp(why,"already_active")?"accepted":"refused",why,i);
        glue.stabPending=false;return;
    }
    glue.stabReason=glue.stabTarget&&!identity?"support_identity_changed":"no_support";
    if(glue.stabTarget&&!identity){topStabResult("refused",glue.stabReason,-1);glue.stabPending=false;}
}
bool ts13Near(){
    const gentity_t* pl=&g_entities[0];if(!pl->inuse||!pl->client)return false;
    for(int i=0;i<int(KJA_CR_SLOTS);++i)if(bodyIndex(i)){if(meshRider(i,glue.bodyNumber[i]))return true;const auto& b=glue.E.brain[i];
        const float dx=pl->currentOrigin[0]/metres-b.feet.x,dy=pl->currentOrigin[1]/metres-b.feet.y,r=8.f+glue.k2.grants[i].hull_radius_cm*.01f;
        if(dx*dx+dy*dy<=r*r)return true;}
    return false;
}
// F: a press at >= 50 % of a running creature stab queues the next one (the v001 path keeps answering already_active otherwise).
bool ts13Queue(){
    gentity_t* pl=&g_entities[0];if(!cvTsChain||!cvTsChain->integer||!glue.stabRoot||glue.stabSlot<0||!pl->client||!stabMove(pl->client->ps.saberMove))return false;
    if(ts13Tell(glue.stabSlot))return false; // v002 M2: nothing queues during the warned shake (the press is answered shake_telegraph)
    const float f=kja_ts13::fraction(level.time,glue.stabStart[glue.stabSlot],glue.stabDur);
    if(kja_ts13::press(glue.chain,true,f,level.time,3,.5f)!=kja_ts13::Queued)return false;
    gi.Printf("TOPSTAB13M chain queued slot=%d id=%08x next=%d pressed_at=%.2f start_at=0.85 blend_ms=100\n",glue.stabSlot,slots[glue.stabSlot].id,glue.chain.count+1,f);
    glue.stabPending=false;return true;
}
// TOPSTAB13N air entry: a press while airborne over a creature's body (horizontal distance <= hull radius + 0.5 m, feet at least the
// back floor above its feet) stays pending kja_ts13n::AirMs; the existing pending loop starts the stab on the first real support.
void ts13nAir(gentity_t* pl){
    glue.airPress=false;if(!cvTs13nAir||!cvTs13nAir->integer||!pl->client||pl->client->ps.groundEntityNum!=ENTITYNUM_NONE)return;
    const float px=pl->currentOrigin[0]/metres,py=pl->currentOrigin[1]/metres,pz=(pl->currentOrigin[2]+pl->mins[2])/metres;
    for(int i=0;i<int(KJA_CR_SLOTS);++i)if(bodyIndex(i)){const auto& b=glue.E.brain[i];const auto& g=glue.k2.grants[i];
        const int cr=glue.T.find_profile(g.profile_id);const float hullH=cr>=0&&std::isfinite(glue.T.cr[size_t(cr)].hull_h)?glue.T.cr[size_t(cr)].hull_h:2.f;
        if(!kja_ts13n::air_over(px-b.feet.x,py-b.feet.y,pz-b.feet.z,g.hull_radius_cm*.01f,kja_ts13::back_floor_m(hullH)))continue;
        glue.stabInputUntil=level.time+kja_ts13n::AirMs;glue.airPress=true;
        if(glue.airId!=slots[i].id){glue.airId=slots[i].id;
            gi.Printf("TOPSTAB13N air_buffer id=%08x ms=%d dz_m=%.2f dh_m=%.2f\n",slots[i].id,kja_ts13n::AirMs,pz-b.feet.z,std::sqrt((px-b.feet.x)*(px-b.feet.x)+(py-b.feet.y)*(py-b.feet.y)));}
        return;}
    glue.airId=0;
}
void topStabCmd(gentity_t* pl,usercmd_t* cmd){
    if(pl!=&g_entities[0]||!pl->client||!cmd)return;
    cvars();const bool down=(cmd->buttons&BUTTON_ATTACK)!=0;
    if(!cvTopstab01->integer){glue.stabHeld=false;glue.stabPending=false;return;}
    const bool edge=down&&!glue.stabHeld;glue.stabHeld=down;
    if(edge&&ts13on()){glue.stabNear=ts13Near();if(ts13Queue()){topStabPending();return;}} // TOPSTAB13M F / J
    if(edge){
        if(glue.stabPending)topStabResult("refused","superseded",-1);
        glue.stabPending=true;glue.stabInputAt=level.time;glue.stabInputUntil=level.time+300;
        ts13nAir(pl); // TOPSTAB13N: airborne over a creature: the press waits for the landing (700 ms)
        ++glue.stabRequest;glue.stabTarget=glue.stabGeneration=glue.stabOwner=0;glue.stabReason="no_support";
        int supported=-1;
        // Capture identity even if a real reaction/ignite temporarily prevents the animation.
        for(int i=0;i<int(KJA_CR_SLOTS);++i)if(bodyIndex(i)&&meshRider(i,glue.bodyNumber[i])){
            glue.stabTarget=slots[i].id;glue.stabGeneration=slots[i].generation;glue.stabOwner=slots[i].epoch;supported=i;break;
        }
        topStabResult("request","attack_down",supported);
    }
    topStabPending();
}
// G + H: the first stamped contact of a stab (blade or assured): hit-stop, camera kick, stock JKA stab layer, shake haste.
void ts13Landed(int i,const float* at,const char* source){
    if(glue.stabLanded==glue.stabSerial)return;glue.stabLanded=glue.stabSerial;
    gentity_t* pl=&g_entities[0];playerState_t& ps=pl->client->ps;
    const int ms=clampi(cvTsFreeze?cvTsFreeze->integer:90,0,200);
    if(ms>0&&!glue.freezeOn&&pl->ghoul2.size()&&pl->playerModel>=0){CGhoul2Info* g2=&pl->ghoul2[pl->playerModel];const int t=KJA_TopStabCgTime();
        if(pl->rootBone>=0&&!gi.G2API_IsPaused(g2,"model_root"))gi.G2API_PauseBoneAnimIndex(g2,pl->rootBone,t);
        if(pl->motionBone>=0&&!gi.G2API_IsPaused(g2,"Motion"))gi.G2API_PauseBoneAnimIndex(g2,pl->motionBone,t);
        if(pl->lowerLumbarBone>=0&&!gi.G2API_IsPaused(g2,"lower_lumbar"))gi.G2API_PauseBoneAnimIndex(g2,pl->lowerLumbarBone,t);
        glue.freezeOn=true;glue.freezeStart=level.time;glue.freezeUntil=level.time+ms;glue.freezeTimer=ps.torsoAnimTimer;glue.freezeLegs=ps.legsAnimTimer;}
    if(cvTsKick&&cvTsKick->integer)glue.kickQpc=kja_cr_win::now();
    if(cvTsSound&&cvTsSound->integer){vec3_t p;VectorCopy(at,p);G_SoundAtSpot(p,G_SoundIndex("sound/weapons/saber/saberhit.wav"),qfalse);}
    const bool ally=(glue.k2.grants[i].flags&kja_tame::AllyCreature)!=0;if(!ally)++glue.stampedRide[i];
    bool haste=false;
    if(cvTsHaste&&cvTsHaste->integer&&!ally&&glue.stampedRide[i]>=2&&glue.hasteDue[i]<=0){auto& b=glue.E.brain[i];
        glue.hasteDue[i]=b.clock()+2.0;haste=true;KJA_MeshShakeHaste(slots[i].id);}
    gi.Printf("TOPSTAB13M stamped slot=%d id=%08x source=%s n=%d f=%.2f point=%.2f,%.2f,%.2f freeze_ms=%d kick=%d stab_sound=%d stamped_ride=%d haste=%d tamed=%d\n",
        i,slots[i].id,source,glue.chain.count,kja_ts13::fraction(level.time,glue.stabStart[i],glue.stabDur),at[0]/metres,at[1]/metres,at[2]/metres,
        glue.freezeOn?ms:0,int(cvTsKick&&cvTsKick->integer),int(cvTsSound&&cvTsSound->integer),glue.stampedRide[i],int(haste),int(ally));
}
// Decision: a stab from a valid stance always lands. A short synthetic stab through the support anchor (0.5 m above it to 0.3 m
// inside, old blade 6 cm aside) is staged for the bridge triangle confirm; the real blade data is restored at once; no cut plane.
void ts13Assured(int i,gentity_t* e){
    gentity_t* pl=&g_entities[0];playerState_t& ps=pl->client->ps;float P[3],N[3];
    if(!KJA_MeshSupportPoint(slots[i].id,P,N)){
        if(KJA_MeshManaged(slots[i].id,slots[i].generation,slots[i].epoch,e->s.number))return; // mesh support point not ready this frame
        // proxy-only creature (no mesh route): the contact is the rider's feet on the proxy top; the bridge has no triangle confirm then
        P[0]=pl->currentOrigin[0];P[1]=pl->currentOrigin[1];P[2]=pl->currentOrigin[2]+pl->mins[2];N[0]=N[1]=0;N[2]=1;}
    int n=-1,k=-1;for(int s=0;s<(ps.dualSabers?2:1)&&n<0;++s)if(ps.saber[s].Active())for(int q=0;q<ps.saber[s].numBlades&&q<MAX_BLADES;++q)if(ps.saber[s].blade[q].active){n=s;k=q;break;}
    if(n<0)return;
    bladeInfo_t& bl=ps.saber[n].blade[k];const bladeInfo_t keep=bl;
    vec3_t side={-N[1],N[0],0};if(VectorNormalize(side)<.01f)VectorSet(side,1,0,0);const vec3_t dir={-N[0],-N[1],-N[2]};const float len=.8f*metres;
    VectorMA(P,.5f*metres,N,bl.muzzlePoint);VectorCopy(dir,bl.muzzleDir);bl.length=len;
    VectorMA(bl.muzzlePoint,.06f*metres,side,bl.muzzlePointOld);VectorCopy(dir,bl.muzzleDirOld);bl.lengthOld=len;
    const vec3_t still={0,0,0};
    kja_dism03a::with_contact(e,pl,P,n,k,still,dir,false,[&]{return KJA_CombatDamage(e,pl,P,100,0,MOD_SABER,HL_CHEST,n,nullptr,k);});
    bl=keep;
    ts13Landed(i,P,"assured_support_triangle");
}
// After the blade test of this slot: start a queued chained stab at 85 %, or the assured contact at 60 %.
void ts13After(int i,gentity_t* e){
    if(!ts13on()||!glue.stabRoot||glue.stabSlot!=i)return;gentity_t* pl=&g_entities[0];if(!pl->client)return;playerState_t& ps=pl->client->ps;
    if(!stabMove(ps.saberMove)||glue.freezeOn)return;
    if(ts13Tell(i)){if(glue.chain.queued){glue.chain.queued=false;gi.Printf("TOPSTAB13M chain dropped slot=%d reason=shake_telegraph\n",i);}return;} // v002 M2
    const float f=kja_ts13::fraction(level.time,glue.stabStart[i],glue.stabDur);
    if(cvTsChain->integer&&kja_ts13::next_due(glue.chain,true,f,.85f)){
        if(!meshRider(i,e->s.number)){glue.chain.queued=false;gi.Printf("TOPSTAB13M chain dropped slot=%d reason=no_support\n",i);return;}
        const int anim=glue.stabTorso;playStab(pl,anim,true,100);
        if(ps.torsoAnim==anim&&ps.torsoAnimTimer>0){ps.weaponTime=ps.torsoAnimTimer;ps.weaponstate=WEAPON_FIRING;ps.saberBlocked=BLOCKED_NONE;
            glue.stabStart[i]=level.time;glue.stabUntil[i]=level.time+300;ts13Started(i,true);}
        else{glue.chain.queued=false;gi.Printf("TOPSTAB13M chain dropped slot=%d reason=animation_unavailable\n",i);}
        return;
    }
    if(cvTsAssured->integer&&glue.stabLanded!=glue.stabSerial&&f>=cvTsAssuredAt->value&&f<=cvTsWinHi->value&&meshRider(i,e->s.number))ts13Assured(i,e);
}
// Once per JA frame: stab end (chain bookkeeping, recovery), hit-stop end, shake haste kept against the per-hit postponement.
// v002 M2: KJA_CR_IF_SHAKE (defined on both sides of the wire, unused before 13m) marks the intent of a creature whose warned rider
// shake runs (brain Bellow on its shake clip, hostile). The bridge's RIDE13M buck tell can accept it in place of its dwell estimate,
// which is what lets a hastened throw-off still get its red flash. Written after the brains' step, before the mapping write.
void ts13ShakeFlags(bool on){
    for(int i=0;i<int(KJA_CR_SLOTS);++i){auto& in=glue.E.ja.intents[i];const auto& b=glue.E.brain[i];
        const bool want=on&&cvTsShakeFlag&&cvTsShakeFlag->integer&&glue.E.live[i]&&b.shaking&&!(glue.k2.grants[i].flags&kja_tame::AllyCreature);
        if(want)in.flags=uint16_t(in.flags|KJA_CR_IF_SHAKE);else in.flags=uint16_t(in.flags&~KJA_CR_IF_SHAKE);
        if(want!=glue.shakeFlag[i]){glue.shakeFlag[i]=want;
            gi.Printf("TOPSTAB13M shake_flag v002 slot=%d id=%08x on=%d hastened=%d stamped_ride=%d\n",i,b.id,int(want),int(glue.hasteDue[i]>0),glue.stampedRide[i]);}
    }
}
void ts13Frame(){
    if(glue.lockOn&&!KJA_MeshLocked(ts13_root_id())){glue.lockOn=false;} // TOPSTAB13N: the mesh glue ended the lock (safe exit)
    if(!ts13on()){if(glue.freezeOn)ts13Unfreeze();glue.stabRoot=false;ts13ShakeFlags(false);if(glue.lockOn){KJA_MeshLockEnd("topstab13m_off");glue.lockOn=false;}return;}
    gentity_t* pl=&g_entities[0];
    if(glue.freezeOn&&(level.time>=glue.freezeUntil||level.time<glue.freezeStart||!pl->inuse||!pl->client))ts13Unfreeze();
    ts13ShakeFlags(true);
    if(glue.stabRoot&&ts13Tell(glue.stabSlot)&&pl->inuse&&pl->client){ // v002 M2: the warned shake began during a stab: cut it, free the rider
        playerState_t& ps=pl->client->ps;
        if(stabMove(ps.saberMove)&&ps.torsoAnim==glue.stabTorso&&ps.torsoAnimTimer>0){
            const float f=kja_ts13::fraction(level.time,glue.stabStart[glue.stabSlot],glue.stabDur);
            if(glue.freezeOn)ts13Unfreeze();glue.chain.queued=false;
            ps.torsoAnimTimer=0;ps.legsAnimTimer=0;ps.weaponTime=0; // the stock saber code ends the stab-down as at its natural end (no stab-down clamp)
            if(glue.lockOn){KJA_MeshLockEnd("shake_telegraph");glue.lockOn=false;} // TOPSTAB13N (only reachable when the lock did not start)
            gi.Printf("TOPSTAB13M stab_cut v002 slot=%d id=%08x reason=shake_telegraph f=%.2f chain=%d landed=%d root=dropped jump=free\n",
                glue.stabSlot,slots[glue.stabSlot].id,f,glue.chain.count,int(glue.stabLanded==glue.stabSerial));
        }
    }
    if(glue.stabRoot){const playerState_t* ps=pl->inuse&&pl->client?&pl->client->ps:nullptr;
        const bool running=ps&&pl->health>0&&stabMove(ps->saberMove)&&ps->torsoAnim==glue.stabTorso&&ps->torsoAnimTimer>0;
        if(!running){if(glue.freezeOn)ts13Unfreeze();glue.stabRoot=false;const int n=glue.chain.count;kja_ts13::ended(glue.chain,level.time,3,600);
            if(glue.lockOn){KJA_MeshLockEnd(pl->health>0?"stab_end":"player_dead");glue.lockOn=false;} // TOPSTAB13N
            gi.Printf("TOPSTAB13M stab_end slot=%d chain=%d recover_ms=%d landed=%d drift_m=%.3f\n",glue.stabSlot,n,
                glue.chain.recover_until>level.time?glue.chain.recover_until-level.time:0,int(glue.stabLanded==glue.stabSerial),glue.stabDrift);}}
    for(int i=0;i<int(KJA_CR_SLOTS);++i){
        const gentity_t* p0=&g_entities[0];
        if(!bodyIndex(i)||!p0->inuse||!p0->client||p0->health<=0||!meshRider(i,glue.bodyNumber[i])){glue.stampedRide[i]=0;glue.hasteDue[i]=0;continue;}
        if(glue.lockOn&&glue.stabSlot==i&&KJA_MeshLocked(slots[i].id)){auto& b=glue.E.brain[i]; // TOPSTAB13N: no throw-off during the stab lock
            if(b.rider_since>=0&&!b.shaking){const double due=kja_ts13n::defer_due(b.rider_due,b.clock());
                if(due>b.rider_due+1e-6&&!glue.deferLogged){glue.deferLogged=true;gi.Printf("TOPSTAB13N shake_deferred id=%08x due_in_s=%.2f until=lock_end+%.2f\n",slots[i].id,b.rider_due-b.clock(),kja_ts13n::DeferS);}
                b.rider_due=due;}
            continue;}
        if(glue.hasteDue[i]>0){auto& b=glue.E.brain[i];if(b.rider_since>=0&&!b.shaking)b.rider_due=std::min(b.rider_due,glue.hasteDue[i]);}
    }
}
void bodySaber(int i,gentity_t* e,const vec3_t feet,const BodyBox& x,float hullH){
    gentity_t* pl=&g_entities[0];if(!pl->inuse||!pl->client||pl->health<=0)return;
    playerState_t& ps=pl->client->ps;if(ps.weapon!=WP_SABER||ps.saberInFlight)return;
    if(!PM_SaberInAttack(ps.saberMove)&&!PM_SaberInSpecialAttack(ps.torsoAnim))return; // no idle touch damage (CB01's own rule)
    const bool ts13Stab=ts13on()&&glue.stabRoot&&glue.stabSlot==i&&stabMove(ps.saberMove);
    const bool ts13Mesh=ts13Stab&&KJA_MeshManaged(slots[i].id,slots[i].generation,slots[i].epoch,e->s.number); // TOPSTAB13M: the back is the real skin, never the proxy top
    if(ts13Stab){const float f=kja_ts13::fraction(level.time,glue.stabStart[i],glue.stabDur);
        if(glue.freezeOn||glue.stabLanded==glue.stabSerial||!kja_ts13::in_window(f,cvTsWinLo->value,cvTsWinHi->value))return;} // E: 45-85 %, one contact per stab
    else if(stabMove(ps.saberMove)&&level.time<glue.stabStart[i]+250&&level.time>=glue.stabStart[i])return; // TOPSTAB01: the blade is still coming down
    const float lo=feet[2],hi=feet[2]+std::max(x.top,hullH);
    for(int n=0;n<(ps.dualSabers?2:1);++n){saberInfo_t& sb=ps.saber[n];if(!sb.Active())continue;
        for(int k=0;k<sb.numBlades&&k<MAX_BLADES;++k){bladeInfo_t& bl=sb.blade[k];if(!bl.active||bl.length<4.f)continue;
            vec3_t tip,at;VectorMA(bl.muzzlePoint,bl.length,bl.muzzleDir,tip);
            // CRSABER13N v001: with a live streamed K2 surface the visible mesh is the hitbox for the proposal (the same
            // previous->current blade quad CB01 stages for the bridge, plus the blade core radius); 0 = no contact and no
            // coarse proposal this frame. -1 (no usable surface or switch off) keeps the cylinder and sweeps below unchanged.
            vec3_t crOldTip;VectorMA(bl.muzzlePointOld,bl.lengthOld,bl.muzzleDirOld,crOldTip);
            const bool crJump=bl.lengthOld<4.f||Distance(tip,crOldTip)>=160.f||Distance(bl.muzzlePoint,bl.muzzlePointOld)>=160.f; // BODY02 stale-pose bound
            const int crsaber=KJA_Crsaber13nBlade(slots[i].id,crJump?bl.muzzlePoint:bl.muzzlePointOld,crJump?tip:crOldTip,bl.muzzlePoint,tip,at);
            if(crsaber==0)continue;
            bool hit=crsaber>0||(!ts13Mesh&&bodySegment(bl.muzzlePoint,tip,feet,x.r,lo,hi,at));const bool current=hit&&crsaber<0; // CRSABER13N + TOPSTAB13N
            if(!hit&&!ts13Mesh)hit=bodySweep(bl,tip,feet,x.r,lo,hi,at); // ground and air use the same CB01 contact path
            if(!hit){ // triangle blade gate is independent of standing/carry/camera
                vec3_t oldTip;VectorMA(bl.muzzlePointOld,bl.lengthOld,bl.muzzleDirOld,oldTip);
                hit=KJA_MeshBlade(slots[i].id,slots[i].generation,slots[i].epoch,bl.muzzlePointOld,oldTip,bl.muzzlePoint,tip,at);
            }
            if(!hit)continue;
            const float up=(at[2]-lo)/std::max(1.f,x.top);
            // Actual blade motion supplies cut directions; cylinder height never chooses a severed part.
            // A stationary/parallel blade still deals the existing K2 damage but cannot invent a cut plane.
            vec3_t was,swing;VectorMA(bl.muzzlePointOld,bl.lengthOld,bl.muzzleDirOld,was);VectorSubtract(tip,was,swing);
            kja_dism03a::with_contact(e,pl,at,n,k,swing,bl.muzzleDir,true,[&]{
                return KJA_CombatDamage(e,pl,at,100,0,MOD_SABER,up>.8f?HL_HEAD:up>.4f?HL_CHEST:HL_LEG_RT,n,nullptr,k);
            });
            if(ts13Stab&&meshRider(i,e->s.number))ts13Landed(i,at,"blade");
            if(cvLog&&cvLog->integer&&std::abs(level.time-glue.bodyHitLog[i])>=500){glue.bodyHitLog[i]=level.time;
                gi.Printf("CREATURE02 body_hit slot=%d id=%08x saber=%d blade=%d up=%.2f move=%d on_top=%d airborne=%d swept=%d\n",i,slots[i].id,n,k,up,ps.saberMove,
                    meshRider(i,e->s.number)?1:0,ps.groundEntityNum==ENTITYNUM_NONE?1:0,current?0:1);}
            return;}}
}
void placeBody(int i){
    Slot& s=slots[i];gentity_t* e=s.ent;const kja_cr02::Brain& b=glue.E.brain[i];const kja_cr_grant& g=glue.k2.grants[i];
    const float wantR=g.hull_radius_cm*.01f*metres,r=hullUnits(g.hull_radius_cm*.01f),h=std::max(32.f,g.hull_height_cm*.01f*metres);
    if(wantR>r+.5f&&!glue.hullLogged[i]){glue.hullLogged[i]=true;
        gi.Printf("CREATURE02 hull slot=%d id=%08x grant half-width %.0f u capped to the 72 u nav limit (contact volumes keep the full size)\n",i,s.id,wantR);}
    const bool body=cvBody&&cvBody->integer!=0;const BodyBox x=body?bodyBox(g,r,h):BodyBox{};
    vec3_t o={b.feet.x*metres,b.feet.y*metres,b.feet.z*metres+(body?x.lift:r)}; // above the feet: the box half (JA007) or the scaled model's 24*sz
    if(s.stasis.active&&!KJA_GripJkaSlot(i))VectorCopy(e->client->ps.origin,o); // freeze translation, retain hull/hit setup and grip placement
    if(!std::isfinite(o[0])||!std::isfinite(o[1])||!std::isfinite(o[2]))return;
    if(!body){
        if(glue.bodyTime[i]){glue.bodyTime[i]=0;VectorClear(e->s.modelScale);}
        gi.unlinkentity(e);
        VectorSet(e->mins,-r,-r,-r);VectorSet(e->maxs,r,r,h-r);e->contents=CONTENTS_BODY;
    }else{
        const bool cont=glue.bodyTime[i]>0&&level.time>=glue.bodyTime[i]&&level.time-glue.bodyTime[i]<250;
        gentity_t* pl=&g_entities[0];
        if(cont&&cvRide&&cvRide->integer&&!KJA_MeshManaged(s.id,s.generation,s.epoch,e->s.number)&&pl->inuse&&pl->client&&pl->health>0&&pl->client->ps.groundEntityNum==e->s.number){
            vec3_t d={o[0]-glue.bodyAt[i][0],o[1]-glue.bodyAt[i][1],o[2]-glue.bodyAt[i][2]},to;const float len2=DotProduct(d,d);
            if(len2>.0001f&&len2<48.f*48.f){VectorAdd(pl->client->ps.origin,d,to);trace_t c;
                gi.trace(&c,pl->client->ps.origin,pl->mins,pl->maxs,to,pl->s.number,CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP,G2_NOCOLLIDE,0);
                if(!c.startsolid&&!c.allsolid){VectorCopy(c.endpos,pl->client->ps.origin);VectorCopy(c.endpos,pl->currentOrigin);gi.linkentity(pl);}}}
        const bool soft=bodyOccupied(e,o,x);
        if((!cont||soft!=glue.bodySoft[i])&&cvLog&&cvLog->integer)
            gi.Printf("CREATURE02 body02 slot=%d id=%08x half=%.0f top=%.0f lift=%.0f scale=(%.2f,%.2f,%.2f) solid=%s\n",i,s.id,x.r,x.top,x.lift,x.sx,x.sy,x.sz,soft?"shots_only":"body");
        glue.bodySoft[i]=soft;
        gi.unlinkentity(e);
        VectorSet(e->mins,-x.r,-x.r,-x.lift);VectorSet(e->maxs,x.r,x.r,x.top-x.lift);e->contents=soft?CONTENTS_SHOTCLIP:CONTENTS_BODY;
        VectorSet(e->s.modelScale,x.sx,x.sy,x.sz);e->client->ps.groundEntityNum=ENTITYNUM_NONE;
    }
    G_SetOrigin(e,o);VectorCopy(o,e->client->ps.origin);VectorClear(e->client->ps.velocity);
    const float yawDeg=b.yaw*180.f/float(M_PI);e->client->ps.viewangles[YAW]=yawDeg;e->client->ps.legsYaw=yawDeg;
    e->currentAngles[YAW]=yawDeg;e->s.angles[YAW]=yawDeg;
    gi.linkentity(e);glue.bodyNumber[i]=s.number;glue.hullR[i]=r;glue.hullH[i]=h;
    if(g.flags&kja_epochkeep::Grant)glue.canonical[i]={b.id,b.generation,b.owner_epoch,b.feet.x,b.feet.y,b.feet.z,b.yaw};
    else glue.canonical[i]={};
    if(body){glue.bodyTime[i]=std::max(1,level.time);VectorCopy(o,glue.bodyAt[i]);
        topStab(i,e,g); // TOPSTAB01: before the blade test of this frame
        const vec3_t feet={o[0],o[1],o[2]-x.lift};bodySaber(i,e,feet,x,h);ts13After(i,e);}
}
// RANCOR01: physical rider support hook. CRCOLL must extend this to its secondary support entities.
bool svcRider(void*,int i){
    const gentity_t* pl=&g_entities[0];return i>=0&&i<int(KJA_CR_SLOTS)&&bodyIndex(i)&&pl->inuse&&pl->client&&pl->health>0&&
        meshRider(i,glue.bodyNumber[i]);
}
// TAMERIDE01 (Claude 2026-11-10). Director after showcase 12i: a tamed beast could no longer be jumped on; it must stay rideable
// while friendly (blasters, saber throw and Force powers from its back). The body stays with the slot (Beast Confusion now tames
// through kja_tm_cast like Beast Trick); here a tamed (allied) creature carries its rider (kja_cr02_ride) and only a hostile
// creature counts the ride towards its shake-off.
bool svcShakeRider(void* c,int i){
    if(i<0||i>=int(KJA_CR_SLOTS))return false;
    static bool said[KJA_CR_SLOTS]{};const bool on=svcRider(c,i);
    const bool ally=on&&(glue.k2.grants[i].flags&kja_tame::AllyCreature)!=0;
    if(ally!=said[i]){said[i]=ally;gi.Printf("TAMERIDE01 rider slot=%d id=%08x on_ally=%d shake_off=%s\n",i,slots[i].id,int(ally),ally?"off":"by_row");}
    return on&&!ally;
}
uint16_t ride13jShakeWire(int i){
    return cvRide13j&&cvRide13j->integer&&(glue.k2.grants[i].flags&kja_tame::AllyCreature)?0:glue.shakeWire[i];
}
void shakeRider(int i){
    const kja_cr02::Brain& b=glue.E.brain[i];
    if(glue.shakeGeneration[i]!=b.generation||glue.shakeEpoch[i]!=b.owner_epoch||glue.shakeOwner[i]!=b.id){
        glue.shakeGeneration[i]=b.generation;glue.shakeEpoch[i]=b.owner_epoch;glue.shakeOwner[i]=b.id;
        glue.shakeSeen[i]=b.shake_seq;glue.shakeWire[i]=0;}
    // RIDE13J: consume a queued hostile shake before telegraph/readiness after taming.
    // Keep the independent final ally guard below, also when this switch is off.
    if(cvRide13j&&cvRide13j->integer&&(glue.k2.grants[i].flags&kja_tame::AllyCreature)){
        if(b.shake_seq!=glue.shakeSeen[i])gi.Printf("RIDE13J shake_cancel id=%08x gen=%u epoch=%u seq=%u ally=1 release=0\n",b.id,b.generation,b.owner_epoch,b.shake_seq);
        glue.shakeSeen[i]=b.shake_seq;return; // keep the monotonic hostile event counter
    }
    if(b.shake_seq==glue.shakeSeen[i])return;
    if(KJA_MeshRecoveryEnabled()){
        const auto& ack=glue.k2.acks[i];
        const bool roar=b.shaking&&b.shake_clip_seq&&ack.clip_seq==b.shake_clip_seq&&
            ack.clip_id==uint16_t(b.C().clip_index(b.C().shake_clip.c_str()))&&ack.clip_state==KJA_CR_CS_PLAYING&&!(ack.creature_status&KJA_CR_ST_FREEZE);
        if(!roar){glue.shakeSeen[i]=b.shake_seq;return;} // a cancelled/replaced/stunned tell cannot release later
        if(!KJA_MeshShakeReady(b.id,ack.phase_ms))return;
    }
    glue.shakeSeen[i]=b.shake_seq;
    if((glue.k2.grants[i].flags&kja_tame::AllyCreature)||!svcRider(nullptr,i))return; // never execute a queued hostile shake after taming
    gentity_t* pl=&g_entities[0];playerState_t& ps=pl->client->ps;
    vec3_t dir={-std::sin(b.yaw),std::cos(b.yaw),0};bool clear=false;
    for(int n=0;n<4&&!clear;++n){const float ang=b.yaw+float(n)*float(M_PI)*.5f;
        VectorSet(dir,-std::sin(ang),std::cos(ang),0);vec3_t to;VectorMA(ps.origin,16.f,dir,to);trace_t tr;
        gi.trace(&tr,ps.origin,pl->mins,pl->maxs,to,0,CONTENTS_SOLID|CONTENTS_TERRAIN|CONTENTS_PLAYERCLIP,G2_NOCOLLIDE,0);
        clear=!tr.startsolid&&!tr.allsolid&&tr.fraction>.9f;
    }
    if(!clear){gi.Printf("RANCOR01 shake_blocked slot=%d id=%08x damage=0\n",i,b.id);return;}
    KJA_MeshRelease("shake_release");
    ps.groundEntityNum=ENTITYNUM_NONE;ps.velocity[0]=dir[0]*280.f;ps.velocity[1]=dir[1]*280.f;ps.velocity[2]=160.f;
    ++glue.shakeWire[i];if(!glue.shakeWire[i])++glue.shakeWire[i];
    gi.Printf("RANCOR01 shake_release slot=%d id=%08x seq=%u damage=0\n",i,b.id,unsigned(glue.shakeWire[i]));
    glue.stampedRide[i]=0;glue.hasteDue[i]=0; // TOPSTAB13M H: a new ride counts again
}
// ---- diagnostics --------------------------------------------------------------------------------------------------
void transitions(int i,const kja_cr02::Brain& b){
    const kja_cr_intent& in=glue.E.ja.intents[i];const int ev=b.last_event;
    const bool changed=in.attack_state!=glue.lastAtt[i]||b.x.a!=glue.lastAttack[i];
    const bool loud=ev==kja_cr02::EV_COMMIT||ev==kja_cr02::EV_QUALIFY||ev==kja_cr02::EV_WHIFF||ev==kja_cr02::EV_WALL||ev==kja_cr02::EV_PASS
        ||ev==kja_cr02::EV_CANCEL_STATUS||ev==kja_cr02::EV_CANCEL_CLIP||ev==kja_cr02::EV_CANCEL_TARGET||ev==kja_cr02::EV_CANCEL_LIFECYCLE
        ||ev==kja_cr02::EV_RESERVE_REFUSED||ev==kja_cr02::EV_ITEM_CHANGED||ev==kja_cr02::EV_BELLOW;
    if((changed||loud)&&logOk()){
        const char* atk=b.x.a>=0?glue.T.at[size_t(b.x.a)].id.c_str():"-";
        gi.Printf("CREATURE02 slot=%d id=%08x %s att=%s loco=%s attack=%s ev=%s clip=%u seq=%u phase_ms=%u ack_seq=%u strikes=%u aggr=%.0f ph=%d\n",
            i,b.id,b.C().id.c_str(),kja_cr02::att_name(kja_cr02::Att(in.attack_state)),kja_cr02::loco_name(kja_cr02::Loco(in.loco_state)),atk,
            kja_cr02::ev_name(ev),unsigned(in.clip_id),in.clip_seq,glue.k2.acks[i].phase_ms,glue.k2.acks[i].phase_seq,glue.E.strikes_sent,
            double(b.aggression),b.phase);}
    glue.lastAtt[i]=in.attack_state;glue.lastLoco[i]=in.loco_state;glue.lastAttack[i]=b.x.a;
}
#include "kja_tank_game_TANKDROID02_v001.inl"

void verdicts(){
    for(uint32_t q=glue.verdictLogged+1;q<=glue.k2.verdict_head&&q-glue.verdictLogged<=KJA_CR_VERDICTS;++q){
        const kja_cr_verdict& v=glue.k2.verdicts[q%KJA_CR_VERDICTS];if(v.ordinal!=q)continue;
        tankShove(v);
        if(!(glue.k2.flags&KJA_CR_K_PAUSED)&&v.slot<KJA_CR_SLOTS&&v.status==KJA_CR_VS_ROLLED
            &&v.result>=1&&v.result<=3&&v.damage>0&&v.target==glue.k2.player_id
            &&!(v.flags&KJA_CR_VF_KILLED)&&v.producer_session==glue.E.ja.producer_session
            &&v.attacker==glue.k2.grants[v.slot].object_id&&v.owner_epoch==glue.k2.grants[v.slot].owner_epoch)
            KJA_CombatCreatureHurt(v.target,int(v.damage));
        if(v.status==KJA_CR_VS_ROLLED&&(v.flags&KJA_CR_VF_KNOCKDOWN)&&((v.flags>>3)&3u)&&
           v.producer_session==glue.E.ja.producer_session&&v.slot<KJA_CR_SLOTS&&v.owner_epoch==glue.k2.grants[v.slot].owner_epoch&&
           v.attacker==glue.k2.grants[v.slot].object_id&&kja_cr_win::fresh(v.qpc,kja_cr_win::now(),kja_cr_win::frequency())&&
           (v.target!=glue.k2.player_id||v.reserved==glue.k2.player_generation))knock01Begin(v.target,v.reserved,1500u+500u*((v.flags>>3)&3u));
        if(logOk())gi.Printf("CREATURE02 verdict slot=%u strike=%u status=%u result=%u d20=%u damage=%d flags=0x%x token=%u\n",unsigned(v.slot),
            v.strike_seq,unsigned(v.status),unsigned(v.result),unsigned(v.natural),int(v.damage),unsigned(v.flags),v.token);}
    if(glue.k2.verdict_head>=glue.verdictLogged)glue.verdictLogged=glue.k2.verdict_head;
}
bool svcOnScreen(void* ctx,V3 at){return ctx?onScreen(*static_cast<const kja_cr02::Target*>(ctx),at):false;}
// Owner-scoped choices: no pointer cache. Pause/stale defers engine work, preserving cleanup on resume.
void tameThreats(bool fresh){
    auto& focusId=glue.focusId;auto& focusGen=glue.focusGen;auto& focusOwner=glue.focusOwner;auto& focusBeast=glue.focusBeast;
    for(int j=0;j<int(KJA_NPC_SLOTS);++j){auto& s=slots[j];
        const bool eligible=s.state==KJA_NPC_JA_ACTIVE&&live(s)
            &&!kja_companion::ally(s.grant)&&!bodyIndex(j)&&(kja_enemy02::valid(s.grant)||kja_enemy03::valid(s.grant));
        if(!eligible){focusId[j]=focusGen[j]=focusOwner[j]=focusBeast[j]=0;continue;}
        if(!fresh||s.frozen||s.held)continue;
        auto* e=s.ent;gentity_t* best=nullptr;uint32_t bid=0;float bd=glue.T.g.tame_engagement_m*metres;bd*=bd;
        for(int i=0;i<int(KJA_CR_SLOTS);++i){const auto& g=glue.k2.grants[i];const auto& a=glue.k2.acks[i];
            const int cr=glue.T.find_profile(g.profile_id);
            if(!bodyIndex(i)||cr<0||!glue.T.cr[size_t(cr)].rider_large()||g.state!=KJA_CR_G_ARMED
                ||!(g.flags&kja_tamefeel::Grant)||!(g.flags&kja_tame::AllyCreature)
                ||(a.creature_status&KJA_CR_ST_DEAD)||!slots[i].ent||!KJA_CompOpponents(e,slots[i].ent)||!KJA_StealthAllows(e,slots[i].ent))continue;
            auto* b=slots[i].ent;const float d=DistanceSquared(e->currentOrigin,b->currentOrigin);
            if(d<bd||(d==bd&&(!bid||g.object_id<bid))){best=b;bid=g.object_id;bd=d;}}
        const bool prior=focusId[j]==s.id&&focusGen[j]==s.generation&&focusOwner[j]==s.epoch&&focusBeast[j];
        gentity_t* target=best;
        if(best&&kja_tamefeel::on_player(s.id,glue.T.g.tame_player_share_pct)&&KJA_CompOpponents(e,&g_entities[0])&&KJA_StealthAllows(e,&g_entities[0]))target=&g_entities[0];
        if(!best&&prior){uint32_t id=0,gen=0;
            if(!e->enemy||!e->enemy->inuse||e->enemy->health<=0||!KJA_CompIdentity(e->enemy,id,gen)||id==focusBeast[j]){
            G_ClearEnemy(e);target=KJA_CompEnemyFor(e);
            if(KJA_CompOpponents(e,&g_entities[0])&&KJA_StealthAllows(e,&g_entities[0]))target=&g_entities[0];}}
        if(target&&e->enemy!=target){G_ClearEnemy(e);G_SetEnemy(e,target);
            uint32_t id=0,gen=0;KJA_CompIdentity(target,id,gen);
            gi.Printf("TAMEFEEL focus side=JA enemy=%08x target=%08x beast=%08x player_share_pct=%d\n",s.id,id,bid,glue.T.g.tame_player_share_pct);}
        focusId[j]=best?s.id:0;focusGen[j]=best?s.generation:0;focusOwner[j]=best?s.epoch:0;focusBeast[j]=bid;
    }
}
#include "rancor_game_RANCOR02_v001.inl"

// ---- frame --------------------------------------------------------------------------------------------------------
// DROIDLIVE53 status for the existing paired Tank Droid controller.
struct LiveTankStatus {
    uint32_t id=0, epoch=0;
    int pulse[kja_droidlive::Ability]{};
    unsigned lastClip=0;
    int moving=-1;
    bool reacting=false;
};
LiveTankStatus liveTankStatus[KJA_CR_SLOTS]{};

uint32_t droidliveTankStatus(int i) {
    using namespace kja_droidlive;
    if (!(tankControls&On)||!bodyIndex(i)||!glue.E.live[i])return 0;
    const auto& b=glue.E.brain[i];
    const auto& wire=glue.k2.grants[i];
    auto& m=liveTankStatus[i];
    if (!b.C().tank()||wire.state!=KJA_CR_G_ARMED||b.id!=slots[i].id||
        b.owner_epoch!=slots[i].epoch||(wire.flags&kja_tame::AllyCreature))return 0;
    if(m.id!=b.id||m.epoch!=b.owner_epoch){m={};m.id=b.id;m.epoch=b.owner_epoch;}
    const int now=level.time;
    const int travel=b.speed<=kja_pt1cr::StoppedMps?-1:
        b.loco==kja_cr02::Loco::Backstep?Retreat:b.loco==kja_cr02::Loco::Circle?Strafe:Advance;
    if((tankControls&Move)&&travel>=0&&travel!=m.moving)m.pulse[travel]=now+220;
    m.moving=travel;
    const auto& ack=glue.k2.acks[i];
    const bool hit=b.att==kja_cr02::Att::Stagger&&!(ack.creature_status&(KJA_CR_ST_FREEZE|KJA_CR_ST_HELD));
    if((tankControls&React)&&hit&&!m.reacting&&ack.damage_last>0)
        m.pulse[ack.damage_last>=4?Stagger:Flinch]=now+220;
    m.reacting=hit;
    unsigned pulses=DedicatedTank;
    for(unsigned n=0;n<Ability;++n)if(now<m.pulse[n])pulses|=1u<<n;
    return status(0,pulses,0);
}
#include "present01_creature_v001.inl"
void frame(bool npcUsable){
    if(!load())return;
    if(glue.mapFailed)return;
    if(!glue.map.open()){if(!glue.map.data){char suffix[48]={};const DWORD n=GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX",suffix,sizeof suffix);
            if(n>=sizeof suffix){glue.mapFailed=true;gi.Printf("CREATURE02 mapping disabled: bad suffix\n");}}return;}
    kja_cr_k2 next;if(kja_cr_win::read(glue.map.data->k2,next)){glue.k2=next;glue.haveK2=true;}else ++glue.torn;
    const uint64_t qpc=kja_cr_win::now(),f=kja_cr_win::frequency();
    const bool fresh=glue.haveK2&&kja_cr_win::fresh(glue.k2.qpc,qpc,f)&&npcUsable;
    if(!fresh||(glue.k2.flags&KJA_CR_K_PAUSED))++tankFlightEpoch;
    float dt=0.f;if(glue.lastTime>=0&&level.time>glue.lastTime)dt=float(level.time-glue.lastTime)*.001f;
    if(glue.lastTime>=0&&level.time+1000<glue.lastTime){glue.E.reset_all();for(auto& n:glue.bodyNumber)n=-1;} // new map: no brain survives
    glue.lastTime=level.time;
    r2::frame(fresh,qpc,f);
    kja_cr02::Target t=player();
    kja_cr02::Services svc;
    const float poise=gi.cvar("kja_cr04_poise_scale","1",0)->value;
    svc.poise_scale=std::isfinite(poise)&&poise>0.f?kja_cr02::clampf(poise,.5f,2.f):0.f;
    svc.creature_knockdown=gi.cvar("kja_cr04_knockdown","1",0)->integer!=0;
    svc.v105_ai=gi.cvar("kja_v105_creature", "1", CVAR_ARCHIVE)->integer != 0;
    svc.v105_red=gi.cvar("kja_v105_red", "1", CVAR_ARCHIVE)->integer != 0;
    svc.ctx=&t;svc.on_screen=&svcOnScreen;svc.los=&svcLos;svc.step=&svcStep;svc.lane=&svcLane;svc.floor=&svcFloor;svc.rider=&svcShakeRider;
    // Each brain calls the existing onScreen(t, own feet); shared player target is immutable.
    bool wasRider[KJA_CR_SLOTS]{};
    for(int i=0;i<int(KJA_CR_SLOTS);++i){const gentity_t* pl=&g_entities[0];
        wasRider[i]=glue.bodyTime[i]>0&&pl->inuse&&pl->client&&pl->client->ps.groundEntityNum==glue.bodyNumber[i];}
    // Local physics/shake timing only: keep the host's zero=disabled contract,
    // and never shorten a longer configured ride. No shared wire/table edits.
    if(KJA_MeshRecoveryEnabled())for(int s=0;s<int(KJA_CR_SLOTS);++s){auto& a=glue.k2.acks[s];if(!a.reserved)continue;
        if(glue.k2.grants[s].profile_id!=KJA_CR_P_TANKDROID)a.reserved=std::max(uint32_t(8000),a.reserved);} // TOPSTAB13N: TOPSTAB13M A2 (row rider_ms) not taken
    // FORCEJKA: cancel/refund any beast attack while the proven grip owns its body; K2 still owns the effect.
    for(int i=0;i<int(KJA_CR_SLOTS);++i)if(bodyIndex(i)&&(KJA_GripJkaSlot(i)||slots[i].stasis.active))glue.k2.acks[i].creature_status|=KJA_CR_ST_HELD;
    // MDCOMP13S1: runtime difficulty changes update existing brains and the coordinator, without restarting attacks.
    if(fresh&&kja_mdcomp13s1_policy::requested(k2.player.reserved)){
        const int d=kja_mdcomp13s1_policy::skill(k2.player.reserved,1);glue.T.g.difficulty=d;glue.E.co.configure(glue.T.g);
        for(int i=0;i<int(KJA_CR_SLOTS);++i){glue.k2.grants[i].difficulty=uint8_t(d);if(glue.E.live[i])glue.E.brain[i].difficulty=d;}
    }
    glue.E.playfix12v_rancor=kja_playfix12v::rancor_on();
    kja_droidlive::tankControls=fresh&&!(glue.k2.flags&KJA_CR_K_PAUSED)?k2.flags:0;
    glue.E.step(glue.k2,fresh,dt,!fresh||dt<=0.f,t,svc,qpc);
    for (int i = 0; i < int(KJA_CR_SLOTS); ++i)
        present01Creature(i, fresh, (glue.k2.flags & KJA_CR_K_PAUSED) != 0);
    // PT1CREATURE01: also settle a stationary rancor. Use its full row footprint,
    // not the 72-unit navigation cap; never settle a Force-held/airborne body.
    if(fresh&&dt>0.f&&!(glue.k2.flags&KJA_CR_K_PAUSED))for(int i=0;i<int(KJA_CR_SLOTS);++i)if(glue.E.live[i]){
        auto& b=glue.E.brain[i];const auto& ack=glue.k2.acks[i];
        if(b.profile!=KJA_CR_P_RANCOR||!bodyIndex(i)||KJA_GripJkaSlot(i)||slots[i].stasis.active||
           (ack.creature_status&KJA_CR_ST_FREEZE))continue;
        vec3_t at;toUnits(b.feet,at);float z=0;
        if(rancorGround(at,b.C().hull_r*metres,&z)){
            b.feet.z=z/metres;glue.E.ja.intents[i].feet.z=b.feet.z;
        }
    }
    for(int i=0;i<int(KJA_CR_SLOTS);++i)if(bodyIndex(i)&&KJA_GripJkaSlot(i)){
        auto* e=slots[i].ent;auto& b=glue.E.brain[i];const auto& ps=e->client->ps;
        b.feet={ps.origin[0]/metres,ps.origin[1]/metres,(ps.origin[2]+e->mins[2])/metres};
        auto& intent=glue.E.ja.intents[i];intent.feet={b.feet.x,b.feet.y,b.feet.z};intent.speed_cms=0;
    }
    if(cvTestfix12l&&cvTestfix12l->integer){
        for(int i=0;i<int(KJA_CR_SLOTS);++i)if(glue.E.live[i]){const auto& b=glue.E.brain[i];
            if(b.profile==KJA_CR_P_RANCOR&&b.last_event==kja_cr02::EV_COMMIT&&b.x.a>=0){const auto& a=glue.T.at[size_t(b.x.a)];
                gi.Printf("RANCORSCOOP commit id=%08x move=%s enabled=%d dist=%.3f window=%.3f..%.3f closing=%d gait_mps=%.3f clip=%s\n",b.id,a.id.c_str(),int(b.rancor_commit_window),double(kja_cr02::len2d(t.col.feet-b.feet)),double(a.commit_min),double(a.commit_max),int(b.x.closing),double(std::min(b.C().walk,b.C().walk_native)),b.x.seg_row[0].clip);
            }
        }
        static int nextLog[KJA_CR_SLOTS]{},lastMove[KJA_CR_SLOTS]{};static uint32_t lastId[KJA_CR_SLOTS]{};
        for(int i=0;i<int(KJA_CR_SLOTS);++i)if(glue.E.live[i]){const auto& b=glue.E.brain[i];
            if(b.C().profile!=KJA_CR_P_RANCOR||(glue.k2.grants[i].flags&kja_tame::AllyCreature))continue;
            if(lastId[i]==b.id&&lastMove[i]==b.x.a&&level.time<nextLog[i]&&level.time+6000>=nextLog[i])continue;
            lastId[i]=b.id;lastMove[i]=b.x.a;nextLog[i]=level.time+5000;
            const char* move=b.x.a>=0?glue.T.at[size_t(b.x.a)].id.c_str():"-";
            gi.Printf("TESTFIX12L creature slot=%d id=%08x fresh=%d paused=%d target_valid=%d reachable=%d dist=%.2f dz_player=%.2f unreach_up=%.2f dock_hold=%d perception=%.2f phase=%d hp_bucket=%u attack=%s state=%s down=%d held=%d evaded=%d\n",i,b.id,int(fresh),int((glue.k2.flags&KJA_CR_K_PAUSED)!=0),int(t.valid),int(t.reachable),double(kja_cr02::len2d(t.col.feet-b.feet)),double(t.col.feet.z-b.feet.z),double(b.C().unreach_up),int(t.valid&&(!t.reachable||t.col.feet.z-b.feet.z>b.C().unreach_up)),double(b.C().perception),b.phase,unsigned(b.hp_bucket),move,kja_cr02::att_name(b.att),int(t.down),int(t.held),int(t.evaded));
        }
    }
    KJA_MeshFrame(fresh); // current generation/owner brain now exists, before body carry
    topStabPending(); // retry the captured press against current support, before any blade test
    // Remove stale support before proxy release/reuse; no death impulse or horizontal relocation.
    for(int i=0;i<int(KJA_CR_SLOTS);++i)if(wasRider[i]&&!bodyIndex(i)){
        KJA_MeshRelease("rider_drop");
        playerState_t& ps=g_entities[0].client->ps;ps.groundEntityNum=ENTITYNUM_NONE;
        ps.velocity[0]=ps.velocity[1]=0;ps.velocity[2]=std::min(0.f,ps.velocity[2]);
        glue.bodyTime[i]=0;glue.shakeWire[i]=0;
        gi.Printf("RANCOR01 rider_drop slot=%d horizontal_impulse=0 damage=0\n",i);
    }
    for(int i=0;i<int(KJA_CR_SLOTS);++i){
        if(!glue.E.live[i])continue;
        if(bodyIndex(i)){
            placeBody(i);
            for(int shot=0;shot<glue.E.tank_views[i].count;++shot){
                const auto& view=glue.E.tank_views[i].shot[shot];
                if(view.fire!=kja_tank02::Fire::None){
                    auto& m=liveTankStatus[i];
                    const auto& b=glue.E.brain[i];
                    if((kja_droidlive::tankControls&kja_droidlive::Fire)&&view.fire==kja_tank02::Fire::Burst&&
                       m.id==b.id&&m.epoch==b.owner_epoch&&m.lastClip!=b.clip_seq){
                        m.lastClip=b.clip_seq;m.pulse[kja_droidlive::Burst]=level.time+220;
                    }
                    tankFire(i,view);continue;
                }
                vec3_t start,end;
                toUnits(view.from,start);toUnits(view.to,end);
                trace_t trace;
                gi.trace(&trace,start,nullptr,nullptr,end,slots[i].number,kWorld,G2_NOCOLLIDE,0);
                if(!trace.startsolid&&!trace.allsolid)KJA_VfxTankBeam(slots[i].ent,start,trace.endpos,view.hand);
            }
        }
        if(fresh&&dt>0.f&&!(glue.k2.flags&KJA_CR_K_PAUSED)){shakeRider(i);glue.E.ja.intents[i].reserved2=ride13jShakeWire(i);}
        glue.E.ja.intents[i].reserved[1]=level.time<glue.stabUntil[i]&&level.time+1000>glue.stabUntil[i]&&svcRider(nullptr,i)&&stabMove(g_entities[0].client->ps.saberMove)?kTopStab:0u; // TOPSTAB01 stamp
        transitions(i,glue.E.brain[i]);}
    if(glue.T.g.klor01){static uint32_t turn=0,pressure=0,retreat=0;
        const auto& p=glue.E.co.klor;
        if(turn!=p.turn_edges||pressure!=p.pressure_edges||retreat!=p.retreat_edges){
            turn=p.turn_edges;pressure=p.pressure_edges;retreat=p.retreat_edges;
            gi.Printf("KLOR01 pack initial=%d turn=%d busy=%d close=%d retreat=%d edges=%u/%u/%u\n",
                p.initial,p.turn,p.busy,int(p.closing()),int(p.retreating()),turn,pressure,retreat);
        }
    }
    ts13Frame(); // TOPSTAB13M: stab end / chain / hit-stop / shake haste
    tameThreats(fresh&&dt>0.f&&!(glue.k2.flags&KJA_CR_K_PAUSED));
    if(fresh)verdicts();
    kja_cr_win::write(glue.map.data->ja,glue.E.ja);
}
void close(){
    for (int i = 0; i < int(KJA_CR_SLOTS); ++i)
        PRESENT01_Clear(i, present01::Clear::Session);
    ++tankFlightEpoch;
    tankShoveTime=-10000;
    KJA_MeshClose();
    r2::close();
    if(glue.map.data&&glue.E.ja.producer_session){glue.E.reset_all();glue.E.ja.flags=0;glue.E.ja.qpc=kja_cr_win::now();
        kja_cr_win::write(glue.map.data->ja,glue.E.ja);}
    glue.map.close();glue=Glue{};
}
} // namespace kja_cr02_game
void KJA_TankProjectileImpact(gentity_t* missile,const gentity_t* other,const vec3_t at,const vec3_t normal){
    if(missile&&missile->s.number>0&&missile->s.number<MAX_GENTITIES&&KJA_TankProjectile(missile))
        kja_cr02_game::tankImpact(missile,other,at,normal);
}
bool KJA_Cr02Body(int slot){return kja_cr02_game::bodyIndex(slot);}
void KJA_Cr02Status(int slot,kja_npc_status& st){
    if(slot<0||slot>=int(KJA_CR_SLOTS))return;
    if(kja_cr02_game::bodyIndex(slot)){
        const kja_cr02::Brain& b=kja_cr02_game::glue.E.brain[slot];
        st.feet={b.feet.x,b.feet.y,b.feet.z};st.yaw=b.yaw;
    }else{
        const auto& p=kja_cr02_game::glue.canonical[slot];
        if(st.state!=KJA_NPC_JA_ACTIVE||!p.matches(st.object_id,st.generation,st.owner_epoch))return;
        st.feet={p.x,p.y,p.z};st.yaw=p.yaw;
    }
    st.flags|=KJA_NPC_S_GROUND;
    if(KJA_GripJkaAirborne(slot))
        st.flags&=~KJA_NPC_S_GROUND; // FORCEJKA: never acknowledge a hovering beast as landed
    st.flags&=~(KJA_NPC_S_ATTACKING|KJA_NPC_S_BLOCKING|KJA_NPC_S_KICKING|KJA_NPC_S_FORCE_ANIM|KJA_NPC_S_POSE|KJA_NPC_S_SABER_R|KJA_NPC_S_SABER_L);
}
void KJA_Cr02Frame(bool npcUsable){kja_cr02_game::frame(npcUsable);}
void KJA_Cr02Cmd(gentity_t* pl,usercmd_t* cmd){kja_cr02_game::topStabCmd(pl,cmd);}
void KJA_Cr02Close(){kja_cr02_game::close();}
float KJA_TopStabKickDeg(){ // TOPSTAB13M G: camera kick after a stamped hit (CAM01 v002 applies it in third person only)
    using namespace kja_cr02_game;if(!glue.kickQpc||!cvTsKick||!cvTsKick->integer||!ts13on())return 0.f;
    const double ms=double(kja_cr_win::now()-glue.kickQpc)*1000.0/double(kja_cr_win::frequency());
    return kja_ts13::kick_deg(float(ms),cvTsKickDeg?cvTsKickDeg->value:1.2f,float(cvTsKickMs?cvTsKickMs->integer:180));
}
bool KJA_RancorCounterAllowed(const gentity_t* e){return kja_cr02_game::r2::held(e)&&(kja_cr02_game::r2::host.flags&kja_og::SliceEnabled);}
bool KJA_RancorHeld(const gentity_t* e){return kja_cr02_game::r2::held(e);}
void KJA_RancorCmd(gentity_t* e,usercmd_t* cmd){kja_cr02_game::r2::cmd(e,cmd);}
