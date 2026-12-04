#include "paths347.h"
#include "kja_overlay_guard64_v001.h" // OVERLAYGUARD64 v001: decline Discord overlay DLLs in the 64-bit JA peer (Dec 2 2026)
#pragma include_alias("kja_companion_COMP01a_v001.h", "protocol/kja_companion_COMP01a_v001.h") // DUELNPC13P: one layered authority
#include "protocol/blastfeel02_policy_v002.h"
#include "protocol/blasterfeel01_tunables_v001.h"
#include "../../../../protocol/kja_brain_ENEMYAI05_v002.h"
#include "kja_npcmodes_game_NPCMODES01_v001.h"
#include "kja_stealth_STEALTH01_v004.h"
// GPL-2.0-only. JA decides contacts; no K2 damage values enter this module.
#include "kja_mapping.h"
#include "kja_hitbox_core_HB01_v001.h"
#include "../game/g_local.h"
#include "../game/g_functions.h"
#include "../game/b_local.h"
#include "../game/wp_saber.h"
#include "kja_combat_CB01_v001.h"
#include "kja_stasis_decl_STASIS13K_v001.h"
#include "kja_stunblock_decl_STUNBLOCK13O_v001.h" // STUNBLOCK13O v001: K2-helpless guard (owner: kja_npc_ENEMY01)
#include "kja_slice_SLICE01_v001.h"
#include "vibrosfx13r_decl_v001.h"
#include "kja_blasters_BLASTER01_v001.h"
#include "kja_blasters_win_BLASTER01_v001.h"
#include "kja_vfx_VFX01_v001.h"
#include "kja_combat_win_CB01_v001.h"
#include <algorithm>
void KJA_DuelFxFrame();
void KJA_DuelFxLiveContact(gentity_t*,gentity_t*,const vec3_t,const vec3_t);
void KJA_DuelFxLiveContactSrc(gentity_t*,gentity_t*,const vec3_t,const vec3_t,int); // DUEL13M: S3 damage / S4 parry source tags
#include "kja_verdict_CB02_v001.h"
void KJA_DuelFxVerdict(const kja_cb_verdict&,bool); // DUEL13J: observation only
bool KJA_DuelFxHoldVerdict(const kja_cb_verdict&);void KJA_DuelFxHeldFlush(); // DUEL13N2: fighter hits held during a duel exchange, presented right after it
#include "sabervfx_event_SABERVFX03_v001.h"
extern void KJA_SaberFx03(const kja_sabervfx03::Event&);
#include "kja_combat02_v001.h"
#include "kja_presentation_CB02_v001.h"
#include "kja_ranged_in_DEFLPRES01_v001.h" // DEFLPRES01: K2 deflect/reflect on the player presents as a JKA block
#include "kja_dismember_DISM01_v001.h"
#include "kja_cut_query_GP1110_v001.h"
extern bool KJA_Cr02Body(int slot);
#define KJA_DISM03A_GAME_ADAPTER
#include "kja_dism_region_DISM03a_v001.h"
// DISM05 (c007): opt-in kja_dism_hand_arm 1 lets a hand hit propose the same-side arm; K2 profiles still qualify.
#define KJA_DISM05_GAME_ADAPTER
#include "kja_dism_hand_DISM05_v001.h"
// ENEMY01 v002: owned NPCs (real JKA AI) fight with JKA's natural blocks; every contact that gets through is rolled
// by K2's d20 in both directions (PROGRAM.md "Combat authority"). Kinematic proxies keep CB02's rule unchanged.
#include "kja_npc_game_ENEMY01_v002.h"
#include "protocol/kja_ranged_wire_RANGEDAI02_v001.h"
#include "kja_unarmed13r_decl_v002.h"
#include "kungfu01_game_v001.h"
extern bool KJA_Martial294Profile(const gentity_t*);
extern bool KJA_Martial294Target(gentity_t*,gentity_t*);
extern bool KJA_Martial294PairLive(gentity_t*,gentity_t*);
extern int KJA_Martial294GripDirection(gentity_t*);
extern bool KJA_Martial294Unspent(gentity_t*);
extern void KJA_Martial294Spend(gentity_t*);
extern bool KJA_Martial294Contact(gentity_t*,gentity_t*,int);
extern qboolean WP_SabersCheckLock2(gentity_t*,gentity_t*,sabersLockMode_t);
extern qboolean PM_HasAnimation(gentity_t*,int);
#include "kja_npc_logic_ENEMY01_v002.h"
#include "kja_enemy03_ENEMY03_v001.h"
#include "kja_echani_ECHANI01_v001.h" // ECHANI01 v001: no contact from a duel fighter that stood down
#include "kja_companion_COMP01a_v001.h"
#include "kja_mesh_contact_game_MESHCOLL01_v001.h"
#include "aj328_contract.h"
extern bool KJA_Aj328Body(const gentity_t*);
extern bool KJA_Aj328Target(gentity_t*);
extern gentity_t* KJA_Aj328Fighter();
extern uint32_t KJA_Aj328Ticket();
extern void KJA_Aj328Hit(int);
extern bool KJA_Aj328Incoming(kja_cb_event,const kja_cb_k2&);
namespace { void sampleAjSwing(gentity_t*,uint32_t); }
extern bool KJA_Aj308Body(const gentity_t*);
extern void WP_SaberBlockNonRandom(gentity_t*,vec3_t,qboolean);
extern qboolean PM_SaberInTransitionAny(int);
extern qboolean PM_SaberInBounce(int);
extern qboolean PM_SaberInKnockaway(int);
extern void G_Knockdown(gentity_t*,gentity_t*,const vec3_t,float,qboolean);
extern void NPC_SetPainEvent(gentity_t*);
extern cvar_t* g_dismemberment;
extern cvar_t* g_dismemberProbabilities;
extern cvar_t* g_saberRealisticCombat;
extern qboolean G_StandardHumanoid(gentity_t*);
namespace { int cutLoc=0;bool cutAllowed=false;vec3_t cutNormal{}; }
void KJA_CutContext_DISM01(int loc,bool allowed,const vec3_t direction,const vec3_t blade){
 cutLoc=loc;cutAllowed=allowed;CrossProduct(direction,blade,cutNormal);if(VectorNormalize(cutNormal)<0.01f)cutAllowed=false;
}


extern gentity_t* NPC_Spawn_Do(gentity_t*,qboolean);
extern void NPC_PrecacheByClassName(const char*);
extern void WP_SaberUpdate(gentity_t*,usercmd_t*);
extern qboolean PM_SaberInAttack(int);
extern qboolean PM_SaberInSpecialAttack(int);
extern int PM_PowerLevelForSaberAnim(playerState_t*,int);
extern void WP_SaberHitSound(gentity_t*,int,int);
extern void G_SoundAtSpot(vec3_t,int,qboolean);
extern void WP_SaberBlockSound(gentity_t*,gentity_t*,int,int);
// PAIN01: JKA's own busy predicates (bg_pmove.cpp / bg_panimate.cpp). Each reads only its arguments, no pmove globals.
extern qboolean PM_PainAnim(int);
extern bool KJA_NpcMachineNoPain(const gentity_t*,int);
extern qboolean PM_InKnockDown(playerState_t*);
extern qboolean PM_InRoll(playerState_t*);
extern qboolean PM_FlippingAnim(int);
extern qboolean PM_SpinningSaberAnim(int);
extern qboolean PM_InSpecialJump(int);
extern qboolean PM_KickingAnim(int);
extern qboolean PM_InCartwheel(int);
extern qboolean PM_DodgeAnim(int);
extern qboolean PM_ForceAnim(int);
extern qboolean PM_InSaberLock(int);
extern int PM_PickAnim(gentity_t*,int,int);
namespace {
cvar_t *grace=nullptr,*knockMargin=nullptr,*missGlance=nullptr,*debug=nullptr,*visibleCut=nullptr;
cvar_t *painMs=nullptr,*painCooldown=nullptr,*painRoll=nullptr,*painRanged=nullptr,*painSound=nullptr; // PAIN01
cvar_t *creatureHurt=nullptr; // HITFX01 confirmed creature-verdict body reaction
cvar_t *inParry=nullptr,*kickMiss=nullptr,*rollInterval=nullptr; // ENEMY01
cvar_t *rangedInParry=nullptr; // DEFLPRES01 (default 0)
kja_combat02::Flags combat02_flags{};
// ORBIT01: JKA starts/refuses/pays for the kata; this layer only transports its existing contacts.
bool orbitEnabled=true,orbitWas=false;int orbitContactMs=200,orbitPush=80;
// SPECIAL48 (director, Nov 30: "Each swing from the special lightsaber moves needs to do damage"). A special move is ONE
// torso animation, so the one-contact-per-attack rule gave a whole kata a single hit check. While one of these multi-swing
// animations plays, the same target can be touched again after kja_special48_ms (one contact per swing). 0 = the old rule.
cvar_t* special48cv=nullptr;
int special48Ms(){if(!special48cv)special48cv=gi.cvar("kja_special48_ms","250",0);return std::clamp(special48cv->integer,0,1000);}
bool special48Anim(int anim){switch(anim){
    case BOTH_A1_SPECIAL:case BOTH_A2_SPECIAL:case BOTH_A3_SPECIAL:case BOTH_A7_SOULCAL:
    case BOTH_BUTTERFLY_LEFT:case BOTH_BUTTERFLY_RIGHT:case BOTH_BUTTERFLY_FL1:case BOTH_BUTTERFLY_FR1:
    case BOTH_SPINATTACK6:case BOTH_SPINATTACK7:case BOTH_JUMPATTACK6:case BOTH_JUMPATTACK7:
    case BOTH_A6_FB:case BOTH_A6_LR:case BOTH_ALORA_SPIN_SLASH:return true;
    default:return false;}}
bool orbitNow(const gentity_t* e){return orbitEnabled&&e&&e->inuse&&e->client&&e->s.number==0&&
    e->client->ps.weapon==WP_SABER&&e->client->ps.dualSabers&&!e->client->ps.saberInFlight&&
    e->client->ps.saberMove==LS_DUAL_SPIN_PROTECT&&e->client->ps.torsoAnim==BOTH_A6_SABERPROTECT;}
bool testMode=false;
unsigned traceProxy=0,traceReal=0;
uint32_t soundSequence=0;
kja_npc_logic::VerdictCursorAll verdictCursor; // ENEMY01: IN verdicts are ours too (CB02's cursor skips them)
} // temporarily close CB01 anonymous namespace
extern bool KJA_MDMoveArmedActive(gentity_t*);
extern uint32_t KJA_MDMoveArmedTag(gentity_t*);
extern bool KJA_MDMoveContactAllowed(gentity_t*,int);
extern void KJA_MDMoveContactSent(gentity_t*,int);
#include "protocol/mdmove13s1_wire_v002.h"
#include "guard_runtime_GUARDRUNTIME149_v001.h"
extern bool KJA_MdcGuard(gentity_t*);
extern bool KJA_GuardRuntime149Melee(mdcombat01::Contact&,unsigned,bool,bool);
bool KJA_GuardRuntime149Facing(const gentity_t* defender,const vec3_t toward,bool centered=false){
    if(!defender||!defender->client)return false;
    const vec3_t angles={0,defender->client->ps.viewangles[YAW],0};
    vec3_t forward,right;AngleVectors(angles,forward,right,nullptr);
    const float x=DotProduct(toward,forward),y=DotProduct(toward,right);
    return centered?guard_runtime149::centered(x,y):guard_runtime149::covers(x,y);
}
extern bool KJA_MdcContact(mdcombat01::Contact&);
extern bool KJA_MdcVfxId(gentity_t*,mdcombat01::Contact&);
extern void KJA_MdcMarkEnd(gentity_t*);
extern bool KJA_MdcReturnLive(uint32_t,uint32_t,uint32_t,uint64_t);
namespace {
struct MdcReturn {kja_cb_event source{};kja_vec3 direction{};uint32_t actor=0,victim=0,generation=0,area=0,epoch=0;uint64_t session=0;float range=0;};
void mdc_return(const MdcReturn&,const kja_cb_verdict&,const vec3_t,int);
}
namespace {
// One in-hand swing per attacker and defender, across both blades.
struct TransformSwing {
    uint32_t session=0, token=0, actor_epoch=0;
    bool matches(uint32_t s,uint32_t t,uint32_t e) const {
        return session!=0&&session==s&&token==t&&actor_epoch==e;
    }
};
cvar_t *transformContact=nullptr,*transformTrace=nullptr,*transformDefense=nullptr;
struct Pending {
    bool martial294Grab=false;
    int kungfuGrab=2; // -1/back, 0/neutral, 1/forward, 2/unpaired
    bool kungfuKick=false;
    MdcReturn mdc{};
    bool mdcManual=false,mdcSecondary=false;
    uint32_t mdcOriginal=0;
    bool mdArmed=false;uint32_t fxColor=0;int fxPower=0; kja_cb::PendingKey key;uint32_t revision=0,item=0,weapon=0,kind=0;int meshShotTime=0;
    int move=LS_NONE,power=0,hitLoc=0,time=0,saber=0,blade=0;bool thrown=false,orbit=false;vec3_t orbitDir{},point{};
    uint32_t transformEpoch=0,transformActorEpoch=0,transformActorGen=0;
    int transformActorSlot=-1;
    // ENEMY01: direction, kick and the deferred stock kick effect (applied only on a K2 hit).
    unsigned rangedFamily=0;
    bool multi=false,ranged=false,incoming=false,kick=false,deferred=false;int attackerNum=-1,victimNum=-1,kbranch=0;float kpush=0;vec3_t kdir{}; };
Pending pending[KJA_CB_EVENTS];
constexpr char kungfuKickTimer[]="kungfu01Kick";
constexpr char kungfuAttackerTimer[]="kungfu01Attacker";
constexpr char kungfuVictimTimer[]="kungfu01Victim";
struct KungFuPose {
    int entity=-1, anim=-1, end=0, marker=0;
    int aim=0, pain=0, push=0, from=0;
};
struct KungFuPair {
    uint32_t player=0, revision=0, target=0, generation=0, epoch=0, session=0, sequence=0;
    int started=0, direction=0, playerHp=0, victimHp=0;
    bool tail=false,direct=false,struck=false; // UNARMPAIR355: direct = the unarmed special started both clips at once
    int hitAt=0;
    KungFuPose a{}, b{};
} kungfuPair;
void clearPending(){for(auto& p:pending)p={};}
void configure(){if(grace)return;
    const char* combat02_path=gi.cvar("kja_combat02_config","",0)->string;
    const kja_paths347::Profile profile(combat02_path, L"\\game\\patch_config.toml");
    combat02_flags={profile.get("combat02_k2_deflection_only", L"combat02_k2_deflection_only", 1)==1,
        profile.get("combat02_ranged_reactions", L"combat02_ranged_reactions", 1)==1,
        profile.get("combat02_input_release", L"combat02_input_release", 1)==1,
        profile.get("combat02_body_impact_audio", L"combat02_body_impact_audio", 1)==1};
    gi.Printf("COMBAT02 config path=%s ranged_reactions=%d input_release=%d\n",profile.label(),combat02_flags.ranged_reactions,combat02_flags.input_release);
    const char* orbitIni=gi.cvar("kja_orbit_ini","",0)->string;
    const kja_paths347::Profile orbit(orbitIni, L"\\game\\patches\\kja_bridge.ini");
    orbitEnabled=orbit.get("orbit01", L"orbit01", 1)!=0;
    orbitContactMs=std::clamp(int(orbit.get("orbit01_contact_ms", L"orbit01_contact_ms", 200)),50,1000);
    orbitPush=std::clamp(int(orbit.get("orbit01_push", L"orbit01_push", 80)),0,200);
    gi.Printf("ORBIT01 config enabled=%d contact_ms=%d push=%d ini=%s\n",int(orbitEnabled),orbitContactMs,orbitPush,orbit.label());
    grace=gi.cvar("kja_cb_grace","150",CVAR_ARCHIVE);
    knockMargin=gi.cvar("kja_cb_knock_margin","10",CVAR_ARCHIVE);
    missGlance=gi.cvar("kja_cb_miss_glance","1",CVAR_ARCHIVE);
    debug=gi.cvar("kja_cb_debug","0",0);
    transformContact=gi.cvar("kja_hk50ai03","1",0);
    transformDefense=gi.cvar("kja_hk50ai03_defense","1",0);
    transformTrace=gi.cvar("kja_hk50ai03_trace","0",0);
    kja_dism03a::configure();
    visibleCut=gi.cvar("kja_dism_visible_query","1",0);
    gi.Printf("DISMEMBER GP1110_v001 JA visible_query=%d creature_anatomy=K2 lethal_authority=K2\n",visibleCut->integer);
    // PAIN01 balance values (director: every balance number is data). Defaults mirror JKA PlayerPain.
    painMs=gi.cvar("kja_pain_ms","400",CVAR_ARCHIVE);              // longest torso flinch in ms (0 = grunt only)
    painCooldown=gi.cvar("kja_pain_cooldown_ms","700",CVAR_ARCHIVE); // JKA painDebounceTime floor
    painRoll=gi.cvar("kja_pain_roll","1",CVAR_ARCHIVE);            // JKA chance Q_irand(0,10)<=damage
    painRanged=gi.cvar("kja_pain_ranged","0",CVAR_ARCHIVE);        // JKA: blaster hits only grunt
    painSound=gi.cvar("kja_pain_sound","1",CVAR_ARCHIVE);          // JA EV_PAIN grunt
    creatureHurt=gi.cvar("kja_hitfx01_body","1",CVAR_ARCHIVE);
    gi.Printf("HITFX01 JA config v001 body=%d route=PAIN01 input_wins=1\n",creatureHurt->integer);
    // ENEMY01 presentation data (design 6.4/6.5/7.2).
    inParry=gi.cvar("kja_npc_in_parry","1",CVAR_ARCHIVE);          // IN miss: player parry clip when idle and lit
    rangedInParry=gi.cvar("kja_ranged_in_parry","0",CVAR_ARCHIVE); // DEFLPRES01: K2 r8/r9 IN bolt -> stock block when free+lit
    kickMiss=gi.cvar("kja_npc_kick_miss","0",CVAR_ARCHIVE);        // 0 none, 1 stagger (300 ms torso pain)
    rollInterval=gi.cvar("kja_npc_roll_min_interval_ms","0",CVAR_ARCHIVE); // tempo stopgap; 0 = JKA cadence
    char suffix[48]{};GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX",suffix,sizeof(suffix));
    testMode=!strncmp(suffix,"CB02_",5)&&gi.cvar("kja_cb_selftest","0",0)->integer;
    if(testMode)gi.Printf("CB02 table_test %s\n",kja_cb02::table_test()?"PASS":"FAIL");
}kja_cb::Mapping combat;
kja_cb_k2 host{};
kja_cb_ja out{};
kja_loadout gear{};
float metres=36.f;
bool active=false,playerDead=false;
uint32_t epoch=0,react=0,attackToken=1;
int lastAnim=-1,lastTimer=0,lastLevelTime=-1;
int painUntil=0,painNext=0,painHp=-1; // PAIN01: flinch end, JKA-style debounce, K2 HP on the previous frame
struct Proxy { gentity_t* ent=nullptr;uint32_t id=0,generation=0,flags=0,weapon=0;
    uint32_t hitToken[2]{},blockToken[2]{},throwToken=0;
    uint32_t transformEpoch=0;
    TransformSwing transformSwings[KJA_NPC_SLOTS+1]{};
    uint32_t orbitToken[2]{};int orbitNext[2]{},special48Next[2]{}; // per target, per hand; reused slots reset through Proxy{}
    // ENEMY01 (owned records only): the player's kick token seen on this target, and this NPC's own swing/kick
    // tokens for its contacts on the player (token bumps when torsoAnim changes or torsoAnimTimer grows).
    uint32_t kickToken=0;int slot=-1;
    uint32_t inToken=1,inHit[2]{},inGuardPaid[2]{},inKick=1,inKickSeen=0;int inAnim=-1,inTimer=0,inKickAnim=-1,lastInRoll=-100000;
    bool inKicking=false; };
Proxy proxies[KJA_CB_ENTITIES];
Proxy owned[KJA_NPC_SLOTS];      // ENEMY01: one record per grant slot; the NPC module owns the entity
uint32_t kickToken=1,seenEpoch=0;int kickAnim=-1;bool kickingWas=false;
struct LastKick { bool valid=false;uint32_t seq=0;int kicker=-1,victim=-1,time=0; } lastKick;
struct Shot {uint32_t epoch=0;int time=0;kja_loadout load{};};
Shot shots[MAX_GENTITIES];
bool ours(const Proxy& p){return p.ent&&p.ent->inuse&&p.ent->classname&&!strcmp(p.ent->classname,"kja_cb01_proxy");}
void remove(Proxy& p){if(ours(p)){
    if(p.ent->client){int s=p.ent->client->ps.saberEntityNum;
        if(s>0&&s<ENTITYNUM_WORLD&&g_entities[s].inuse&&g_entities[s].owner==p.ent)G_FreeEntity(&g_entities[s]);}
    G_FreeEntity(p.ent);}p={};}
Proxy* lookup(gentity_t* ent){for(auto& p:proxies)if(p.ent==ent&&ours(p))return &p;return nullptr;}
Proxy* lookupOwned(const gentity_t* ent){
    if(!ent)return nullptr;for(auto& o:owned)if(o.ent==ent&&KJA_NpcOwned(ent))return &o;return nullptr;}
// ENEMY01 kicks (design 6.5): a kick is classified by animation, never as a saber contact (CB01 used to treat the
// kick clips as PM_SaberInSpecialAttack, bg_panimate.cpp:1241-1249). Same clips as G_KickTrace's branches.
bool kickAnimOf(const playerState_t& ps){
    return PM_KickingAnim(ps.legsAnim)||ps.torsoAnim==BOTH_A7_HILT||ps.legsAnim==BOTH_GETUP_BROLL_B
        ||ps.legsAnim==BOTH_GETUP_BROLL_F||ps.legsAnim==BOTH_GETUP_FROLL_B||ps.legsAnim==BOTH_GETUP_FROLL_F;
}
void refreshKick(const playerState_t& ps,uint32_t& token,bool& was,int& anim){
    const bool k=kickAnimOf(ps);const int a=ps.torsoAnim==BOTH_A7_HILT?ps.torsoAnim:ps.legsAnim;
    if(k&&(!was||a!=anim)){if(++token==0)++token;}
    was=k;anim=a;
}
void refreshSwing(Proxy& o,const playerState_t& ps){
    if(ps.torsoAnim!=o.inAnim||ps.torsoAnimTimer>o.inTimer){if(++o.inToken==0)++o.inToken;}
    o.inAnim=ps.torsoAnim;o.inTimer=ps.torsoAnimTimer;
}
Proxy* currentOwned(int slot){
    gentity_t* ent=nullptr;uint32_t id=0,gen=0;
    auto& record=owned[slot];
    if(!KJA_NpcTargetSlot(slot,ent,id,gen)){record={};return nullptr;}
    if(record.ent!=ent||record.id!=id||record.generation!=gen){
        record={};record.ent=ent;record.id=id;record.generation=gen;record.slot=slot;
    }
    return &record;
}
void refreshOwned(){
    for(int i=0;i<int(KJA_NPC_SLOTS);++i){
        auto* record=currentOwned(i);if(!record)continue;
        const auto& ps=record->ent->client->ps;
        refreshSwing(*record,ps);refreshKick(ps,record->inKick,record->inKicking,record->inKickAnim);
    }
}
void rememberTransform(Pending& q,Proxy& target,int actorSlot,uint32_t actorEpoch,uint32_t actorGen){
    q.transformEpoch=target.transformEpoch;
    q.transformActorSlot=actorSlot;
    q.transformActorEpoch=actorEpoch;
    q.transformActorGen=actorGen;
    target.transformSwings[actorSlot]={q.key.session,q.key.token,actorEpoch};
    if(transformTrace->integer)
        gi.Printf("HK50AI03 admit session=%u epoch=%u seq=%u token=%u attacker=%08x target=%08x gen=%u pair_ja=%d:%d hand=%u blade=%d\n",
            q.key.session,q.key.epoch,q.key.sequence,q.key.token,q.key.attacker,q.key.target,q.key.generation,
            q.attackerNum,q.victimNum,q.key.hand,q.blade);
}
uint32_t location(int loc){switch(loc){
    case HL_HEAD:return KJA_CB_HEAD;
    case HL_HAND_RT:case HL_HAND_LT:case HL_ARM_RT:case HL_ARM_LT:return KJA_CB_ARM;
    case HL_FOOT_RT:case HL_FOOT_LT:case HL_LEG_RT:case HL_LEG_LT:return KJA_CB_LEG;
    case HL_NONE:return KJA_CB_GENERIC;default:return KJA_CB_TORSO;}}
void publish(){if(combat.data){out.qpc=kja_cb::now();kja_cb::write(combat.data->ja,out);}}
void emit(Proxy& p,gentity_t* attacker,const vec3_t point,int hitLoc,int hand,uint32_t result,const Shot* shot=nullptr,int blade=0,bool transform=false,int kungfuGrab=2,bool kungfuKick=false){
    if(!active||!attacker||!attacker->client||attacker->s.number!=0||hand<0||hand>1)return;
    const int saber=hand;const bool orbitContact=!shot&&orbitNow(attacker);bool special48=false;
    if(!kja_cb::fresh(host.qpc,kja_cb::now(),kja_cb::frequency()))return;
    const auto& load=shot?shot->load:gear;
    if(!hand&&load.right.weapon_class==KJA_W_NONE&&load.left.weapon_class!=KJA_W_NONE)hand=1;
    const auto& w=hand?load.left:load.right;
    const uint32_t type=kja_cb::kind(w.weapon_class);if(!type)return;
    const auto& swing=p.transformSwings[KJA_NPC_SLOTS];
    if(transform&&(!kja_blade_class(w.weapon_class)||
        swing.matches(out.producer_session,attackToken,host.host_epoch)))return;
    if(shot&&type==KJA_CB_SABER){
        if(p.throwToken==uint32_t(shot->time))return;
        p.throwToken=uint32_t(shot->time);
    } else if(kja_blade_class(w.weapon_class)){
        if(!PM_SaberInAttack(attacker->client->ps.saberMove)
            &&!PM_SaberInSpecialAttack(attacker->client->ps.torsoAnim))return; // no idle touch damage
        uint32_t& seen=result==KJA_CB_LANDED?p.hitToken[hand]:p.blockToken[hand];
        special48=!orbitContact&&!transform&&special48Ms()>0&&special48Anim(attacker->client->ps.torsoAnim);
        if(orbitContact){
            if(p.orbitToken[hand]==attackToken&&level.time<p.orbitNext[hand])return;
        }else if(special48){if(level.time<p.special48Next[hand])return;} // SPECIAL48: once per swing, not once per move
        else{if(seen==attackToken)return;if(!transform)seen=attackToken;}
    }
    kja_cb_event e{};e.host_epoch=shot?shot->epoch:host.host_epoch;e.target_generation=p.generation;
    e.attacker=load.player_id;e.target=p.id;e.item_id=w.object_id;e.loadout_revision=load.revision;
    e.weapon_class=w.weapon_class;e.kind=type;e.location=location(hitLoc);
    if(e.location==KJA_CB_GENERIC && !p.ent->client && point){
        vec3_t center,d,forward,right,angles={0,p.ent->s.angles[YAW],0};
        VectorAdd(p.ent->absmin,p.ent->absmax,center);VectorScale(center,.5f,center);
        VectorSubtract(point,center,d);
        if(VectorNormalize(d)>0){AngleVectors(angles,forward,right,nullptr);
            e.location=kja_cb02::box_location(d[2],DotProduct(d,forward),DotProduct(d,right));}
    }
    e.critical_hint=e.location==KJA_CB_HEAD;e.result=result;e.hand=hand;e.attack_token=attackToken;
    e.qpc=kja_cb::now();
    if(point)e.point={point[0]/metres,point[1]/metres,point[2]/metres};
    else e.point={p.ent->currentOrigin[0]/metres,p.ent->currentOrigin[1]/metres,p.ent->currentOrigin[2]/metres};
    auto& contactContext=kja_dism03a::contact();
    const bool currentCut=contactContext.matches(p.ent,attacker,point,saber,blade);
    const bool creatureCut=p.slot>=0&&KJA_Cr02Body(p.slot);
    const bool candidate=!creatureCut&&currentCut&&cutAllowed&&result==KJA_CB_LANDED&&kja_blade_class(w.weapon_class)
        &&(host.flags&KJA_CB_DISMEMBER_CAPABLE)&&!shot&&p.ent->client&&G_StandardHumanoid(p.ent)
        // Cumulative JA location-damage mode has no authoritative K2 equivalent.
        // Fail closed there; native probabilistic or realistic mode is supported.
        &&(g_dismemberProbabilities->value>0||g_saberRealisticCombat->integer>1);
    const bool hadCut=cutAllowed; // M1FIX B8: kept for the no-proposal print below
    cutAllowed=false;
    uint32_t limb=0;
    if(candidate){switch(cutLoc){
        case HL_HEAD:if(g_dismemberment->integer>2)limb=KJA_CUT_HEAD;break;
        case HL_WAIST:if(g_dismemberment->integer>2&&!p.ent->message)limb=KJA_CUT_WAIST;break;
        case HL_ARM_RT:case HL_CHEST_RT:case HL_BACK_RT:if(g_dismemberment->integer)limb=KJA_CUT_RIGHT_ARM;break;
        case HL_ARM_LT:case HL_CHEST_LT:case HL_BACK_LT:if(g_dismemberment->integer&&!p.ent->message)limb=KJA_CUT_LEFT_ARM;break;
        case HL_LEG_RT:if(g_dismemberment->integer>1)limb=KJA_CUT_RIGHT_LEG;break;
        case HL_LEG_LT:if(g_dismemberment->integer>1)limb=KJA_CUT_LEFT_LEG;break;
        default:limb=kja_dism05::game_remap(cutLoc,p.ent,p.id,g_dismemberment->integer);break; // DISM05: hands only with kja_dism_hand_arm 1
    }}
    const auto box=kja_dism03a::propose(p.ent,attacker,point,saber,blade,e,host.flags,shot!=nullptr);if(box.enabled)limb=box.limb;
    const uint32_t ack=host.ack_session==out.producer_session?host.ack_sequence:0;
    const uint32_t mapped=limb; // M1FIX B8
    bool query=creatureCut&&currentCut&&visibleCut&&visibleCut->integer&&!shot
        &&result==KJA_CB_LANDED&&w.weapon_class>=KJA_W_SABER&&w.weapon_class<=KJA_W_SHORT
        &&(host.flags&KJA_CB_DISMEMBER_CAPABLE)&&(host.flags&kja_cut_query::Capability)
        &&g_dismemberment->integer>0;
    if(query){auto& sb=attacker->client->ps.saber[saber];
        const int veto=WP_SaberBladeUseSecondBladeStyle(&sb,blade)?SFL2_NO_DISMEMBERMENT2:SFL2_NO_DISMEMBERMENT;
        query=!(sb.saberFlags2&veto);}
    if((limb||query)&&uint32_t(out.head-ack)>KJA_CB_EVENTS-2){limb=0;query=false;} // preserve damage; reserve adjacent optional record
    // M1FIX B8 (Claude 2026-10-05): name why a landed blade hit on a cut-capable host carries no proposal (first 32 per session).
    static unsigned noCutPrints=0;
    if(!limb&&!query&&result==KJA_CB_LANDED&&kja_blade_class(w.weapon_class)&&(host.flags&KJA_CB_DISMEMBER_CAPABLE)&&noCutPrints<32){++noCutPrints;
        const char* why=box.enabled?box.reason(mapped!=0):shot?"thrown":!p.ent->client||!G_StandardHumanoid(p.ent)?"not_humanoid"
            :!(g_dismemberProbabilities->value>0||g_saberRealisticCombat->integer>1)?"location_damage_mode"
            :!hadCut?"no_cut_context":!mapped?"location":"backpressure";
        gi.Printf("DISM01 no_proposal reason=%s target=%08x owned=%d cut_loc=%d hit_loc=%d dismemberment=%d n=%u\n",
            why,p.id,p.slot>=0,cutLoc,hitLoc,g_dismemberment->integer,noCutPrints);
    }
    kja_mesh_game::stage(e,out,attacker,p.ent,nullptr,saber,blade,metres);
    const bool pushed=kja_cb::push(out,host,e);
    if(pushed){
        Pending& q=pending[(out.head-1)%KJA_CB_EVENTS];q={};
        q.key=kja_cb::pending_key(e,out.head,out.producer_session);q.revision=load.revision;
        q.item=w.object_id;q.weapon=w.weapon_class;q.kind=type;q.saber=saber;q.blade=blade;
        q.kungfuGrab=kungfuGrab;q.kungfuKick=kungfuKick;
        if(kungfuKick||kungfuGrab!=2)q.victimNum=p.ent->s.number;
        q.fxColor=KJA_COLOR_ENUM(w.color);q.fxPower=type==KJA_CB_SABER?PM_PowerLevelForSaberAnim(&attacker->client->ps,saber):0;
        q.hitLoc=int(e.location);q.time=level.time;q.thrown=shot!=nullptr;q.meshShotTime=shot?shot->time:0;q.orbit=orbitContact;
        if(orbitContact){p.orbitToken[hand]=attackToken;p.orbitNext[hand]=level.time+orbitContactMs;
            VectorSubtract(p.ent->currentOrigin,attacker->currentOrigin,q.orbitDir);q.orbitDir[2]=0;
            VectorNormalize(q.orbitDir);} // commit debounce only after push succeeds; queue pressure does not spend a contact
        else if(special48){p.special48Next[hand]=level.time+special48Ms();
            gi.Printf("SPECIAL48 swing contact target=%08x hand=%d anim=%d result=%u seq=%u time=%d\n",p.id,hand,attacker->client->ps.torsoAnim,result,out.head,level.time);}
        const auto& ps=attacker->client->ps;q.move=ps.saberMove;
        q.power=(ps.forcePowersActive&(1<<FP_SPEED))?FORCE_LEVEL_3:PM_PowerLevelForSaberAnim(&attacker->client->ps,saber);
        if(q.power){if(ps.forceRageRecoveryTime>level.time)q.power=FORCE_LEVEL_1;
            else if(ps.forcePowersActive&(1<<FP_RAGE))q.power+=ps.forcePowerLevel[FP_RAGE];}
        if(point)VectorCopy(point,q.point);else VectorCopy(p.ent->currentOrigin,q.point);
        if(transform){
            q.attackerNum=attacker->s.number;q.victimNum=p.ent->s.number;
            rememberTransform(q,p,KJA_NPC_SLOTS,host.host_epoch,0);
        }
        if(debug->integer)gi.Printf("CB02 contact seq=%u token=%u move=%d power=%d location=%d kind=%u time=%d\n",out.head,attackToken,q.move,q.power,q.hitLoc,q.kind,level.time);
        if(debug->integer && !shot && !transform && type == KJA_CB_MELEE && e.hand == 0 &&
            e.item_id == KJA_ITEM_NONE && load.right.weapon_class == KJA_W_NONE &&
            load.left.weapon_class == KJA_W_NONE && ps.weapon == WP_MELEE &&
            (ps.torsoAnim == BOTH_MELEE1 || ps.torsoAnim == BOTH_MELEE2))
            gi.Printf("UNARMEDRETAIL268 JA_contact session=%u host=%u seq=%u qpc=%llu "
                      "actor=%08x target=%08x target_gen=%u gear_rev=%u torso=%d "
                      "timer_ms=%d sim_ms=%d cmd_ms=%d point_m=%.4f,%.4f,%.4f\n",
                      out.producer_session, e.host_epoch, out.head,
                      static_cast<unsigned long long>(e.qpc), e.attacker, e.target,
                      e.target_generation, e.loadout_revision, ps.torsoAnim, ps.torsoAnimTimer,
                      level.time, ps.commandTime, double(e.point.x), double(e.point.y), double(e.point.z));
    }
    publish();
    if(pushed&&query){
        kja_cut_query::Query q{};q.host_epoch=e.host_epoch;q.target_generation=e.target_generation;q.attacker=e.attacker;
        q.target=e.target;q.hit_sequence=out.head;q.maximum_level=uint32_t(std::min(3,g_dismemberment->integer));
        q.kind=kja_cut_query::Kind;q.swing=contactContext.swing;q.blade=contactContext.axis;q.point=e.point;q.qpc=e.qpc;
        const bool sent=kja_cb::push(out,host,kja_cut_query::encode(q));
        static unsigned queryLogs=0;if(queryLogs<32){++queryLogs;gi.Printf("DISMEMBER query target=%08x hit=%u sent=%d source=visible_K2\n",e.target,q.hit_sequence,int(sent));}
    }
    if(pushed&&limb){
        kja_cut_event c{};c.host_epoch=e.host_epoch;c.target_generation=e.target_generation;c.attacker=e.attacker;
        c.target=e.target;c.hit_sequence=out.head;c.limb=limb;c.kind=KJA_CB_DISMEMBER;c.qpc=e.qpc;c.point=e.point;
        c.normal=box.enabled?contactContext.normal:kja_vec3{cutNormal[0],cutNormal[1],cutNormal[2]};
        vec3_t dir;VectorSubtract(point,p.ent->currentOrigin,dir);VectorNormalize(dir);
        const float impulse=(limb==KJA_CUT_HEAD||limb==KJA_CUT_LEFT_ARM||limb==KJA_CUT_RIGHT_ARM)?150.f:100.f;
        c.velocity=kja_dism03a::velocity(p.ent,dir,impulse,metres);
        kja_cb::push(out,host,kja_dism::encode(c));
    }
    publish();
}
// ENEMY01: the player's kick on a kinematic proxy or an owned NPC (design 4.4: hand=2, MELEE, item/class NONE).
void emitKick(Proxy& p,gentity_t* attacker,const vec3_t point,int hitLoc){
    if(!active||!attacker||!attacker->client||attacker->s.number!=0||!p.ent)return;
    if(!kja_cb::fresh(host.qpc,kja_cb::now(),kja_cb::frequency()))return;
    if(!KJA_MDMoveContactAllowed(attacker,p.ent->s.number)||KJA_KungFuKickMarked(attacker))return;
    refreshKick(attacker->client->ps,kickToken,kickingWas,kickAnim);
    if(p.kickToken==kickToken)return;p.kickToken=kickToken;  // one contact per kick per target
    kja_cb_event e{};e.host_epoch=host.host_epoch;e.target_generation=p.generation;e.attacker=gear.player_id;
    e.target=p.id;e.item_id=KJA_ITEM_NONE;e.loadout_revision=gear.revision;e.weapon_class=KJA_W_NONE;
    e.kind=KJA_CB_MELEE;e.location=location(hitLoc);e.critical_hint=0;e.result=KJA_CB_LANDED;
    e.hand=KJA_NPC_HAND_KICK;e.attack_token=kickToken|KJA_MDMoveArmedTag(attacker);e.qpc=kja_cb::now();
    const float* at=point?point:p.ent->currentOrigin;e.point={at[0]/metres,at[1]/metres,at[2]/metres};
    if(kja_cb::push(out,host,e)){
        Pending& q=pending[(out.head-1)%KJA_CB_EVENTS];q={};
        q.key=kja_cb::pending_key(e,out.head,out.producer_session);q.revision=gear.revision;q.item=KJA_ITEM_NONE;
        q.weapon=KJA_W_NONE;q.kind=KJA_CB_MELEE;q.kick=true;q.mdArmed=KJA_MDMoveArmedActive(attacker);KJA_MDMoveContactSent(attacker,p.ent->s.number);q.attackerNum=0;q.victimNum=p.ent->s.number;
        q.hitLoc=int(e.location);q.time=level.time;VectorCopy(at,q.point);
        lastKick={true,out.head,0,p.ent->s.number,level.time};
        if(p.slot>=0&&debug->integer)gi.Printf("ENEMY01 contact dir=OUT kick=1 seq=%u target=%08x token=%u\n",out.head,p.id,kickToken);
    }
    publish();
}
// ENEMY01: an owned NPC's unblocked contact on the player becomes a K2 roll with the NPC as attacker (design 5.6/6.4).
// JA damage and knockback are swallowed by the caller; no JA health ever changes on the player.
void emitIn(gentity_t* npc,const vec3_t point,int hitLoc,int hand,int blade,bool kick,gentity_t* victim=nullptr,Proxy* transformTarget=nullptr,bool grab294=false,bool aj308Contact=false,int localHit=0){
    if(KJA_Aj308Body(npc)!=aj308Contact) return;
    kja_npc_attack a{};
    if(!active||!npc||!npc->client||!KJA_NpcAttackInfo(npc,a)||KJA_NpcHeld(npc))return;
    if(!kja_cb::fresh(host.qpc,kja_cb::now(),kja_cb::frequency())||a.slot<0||a.slot>=int(KJA_NPC_SLOTS))return;
    auto* actor=transformTarget?currentOwned(a.slot):&owned[a.slot];
    if(!actor||actor->ent!=npc)return;
    auto& o=*actor;
    const playerState_t& ps=npc->client->ps;
    kja_npc_grant policy{};memcpy(policy.reserved,a.ranged_policy,sizeof(policy.reserved));policy.right=a.right;policy.left=a.left;
    policy.flags=a.flags;if(kja_echani::stand_down(policy))return; // ECHANI01 v001: K2 refuses it too (veto IN)
    const bool melee=kja_enemy03::valid(policy);
    const bool punch=melee&&ps.weapon==WP_MELEE&&kja_enemy03::empty(a.right)&&kja_enemy03::empty(a.left);
    const bool martialKick=kick&&punch&&KJA_Unarmed13RTier(npc)>=1;
    const bool trained = victim && victim->s.number==0 && KJA_Martial294Profile(npc);
    if (trained && (!(host.flags&KJA_CB_NATIVE_DAMAGE) || !punch || !KJA_Martial294Unspent(npc) ||
        !KJA_Martial294Contact(npc,victim,grab294?2:martialKick?1:0))) return;
    if (grab294 && (!punch || !victim || victim->s.number!=0 || ps.torsoAnim!=BOTH_KYLE_GRAB)) return;
    if(martialKick)kick=false; // hand-0 native unarmed damage, never kick-only knockdown/damage=none
    if(punch&&!martialKick&&!grab294&&(ps.torsoAnim!=BOTH_MELEE1&&ps.torsoAnim!=BOTH_MELEE2&&ps.torsoAnim!=BOTH_ATTACK1
        &&ps.torsoAnim!=BOTH_ATTACK2&&ps.torsoAnim!=BOTH_ATTACK3))return;
    if(!victim)victim=&g_entities[0];
    if(!KJA_CompOpponents(npc,victim))return;
    kja_cb_event e{};e.host_epoch=host.host_epoch;e.target_generation=0;e.attacker=a.id;e.target=host.player_id;
    if(!localHit && !KJA_CompIdentity(victim,e.target,e.target_generation))return;
    e.loadout_revision=a.revision;e.location=location(hitLoc);e.result=KJA_CB_LANDED;e.qpc=kja_cb::now();
    uint32_t token=0;
    if(kick){
        if(!(a.flags&KJA_NPC_G_KICKS))return;
        refreshKick(ps,o.inKick,o.inKicking,o.inKickAnim);
        if(o.inKickSeen==o.inKick)return;o.inKickSeen=o.inKick;token=o.inKick;
        e.item_id=KJA_ITEM_NONE;e.weapon_class=KJA_W_NONE;e.kind=KJA_CB_MELEE;e.hand=KJA_NPC_HAND_KICK;e.critical_hint=0;
    }else{
        refreshSwing(o,ps);
        if(!punch&&!PM_SaberInAttack(ps.saberMove)&&!PM_SaberInSpecialAttack(ps.torsoAnim))return; // no idle touch damage
        if(hand<0||hand>1)hand=0;
        if(!hand&&a.right.weapon_class==KJA_W_NONE&&a.left.weapon_class!=KJA_W_NONE)hand=1;
        const kja_equipped_weapon& w=hand?a.left:a.right;
        const uint32_t type=kja_cb::kind(w.weapon_class);
        if(!type||(!punch&&!kja_blade_class(w.weapon_class)))return;
        token=o.inToken;
        if(o.inHit[hand]==token)return;
        if(transformTarget){
            if(punch||transformTarget->transformSwings[a.slot].matches(out.producer_session,token,a.owner_epoch))return;
        }else o.inHit[hand]=token;
        e.item_id=w.object_id;e.weapon_class=w.weapon_class;e.kind=type;e.hand=uint32_t(hand);
        e.critical_hint=e.location==KJA_CB_HEAD;
    }
    if(melee){if(kick)return;e.reserved=kja_enemy03::ContactTag;e.loadout_revision=a.owner_epoch;}
    // All NPC pairs use full owner epoch; ordinary enemy->player keeps its established transport.
    const bool multi=victim->s.number!=0||KJA_CompAlly(npc);
    if(multi){e.reserved=kja_companion::Contact|uint32_t(a.slot+1);e.loadout_revision=a.owner_epoch;}
    if(aj308Contact) e.reserved=0xa3080000u|uint32_t(a.slot+1);
    const int interval=rollInterval?rollInterval->integer:0;
    if(interval>0&&level.time-o.lastInRoll<interval)return;
    o.lastInRoll=level.time;e.attack_token=token;
    const float* at=point?point:victim->currentOrigin;e.point={at[0]/metres,at[1]/metres,at[2]/metres};
    if(localHit){
        if(KJA_Aj328Incoming(e,host))KJA_Aj328Hit(localHit);
        return;
    }
    kja_mesh_game::stage(e,out,npc,victim,nullptr,hand,blade,metres);
    if(kja_cb::push(out,host,e)){
        Pending& q=pending[(out.head-1)%KJA_CB_EVENTS];q={};
        q.key=kja_cb::pending_key(e,out.head,out.producer_session);q.revision=a.revision;q.item=e.item_id;
        q.weapon=e.weapon_class;q.kind=e.kind;q.saber=kick?0:hand;q.blade=blade;q.incoming=true;q.kick=kick;
        if (trained) KJA_Martial294Spend(npc);
        q.martial294Grab=grab294;
        q.multi=multi;q.attackerNum=npc->s.number;q.victimNum=victim->s.number;q.hitLoc=int(e.location);q.time=level.time;q.move=ps.saberMove;
        if(!kick&&e.kind==KJA_CB_SABER){q.fxColor=KJA_COLOR_ENUM((hand?a.left:a.right).color);q.fxPower=PM_PowerLevelForSaberAnim(const_cast<playerState_t*>(&ps),q.saber);}
        q.power=(kick||punch)?0:PM_PowerLevelForSaberAnim(const_cast<playerState_t*>(&ps),q.saber);VectorCopy(at,q.point);
        vec3_t toward;VectorSubtract(npc->currentOrigin,victim->currentOrigin,toward);
        if(victim->s.number==0&&!kick&&!punch&&!ps.saberInFlight&&KJA_GuardRuntime149Facing(victim,toward)&&KJA_MdcGuard(victim)){
            mdcombat01::Contact guard{};guard.combatSession=out.producer_session;guard.combatEpoch=e.host_epoch;
            guard.event=out.head;guard.shooter=e.attacker;guard.defender=e.target;
            const bool paid=o.inGuardPaid[hand]==token;
            if(KJA_GuardRuntime149Melee(guard,guard_runtime149::saber_grade(q.power),paid,KJA_GuardRuntime149Facing(victim,toward,true))){
                o.inGuardPaid[hand]=token;
                if(debug&&debug->integer)
                    gi.Printf("GUARDRUNTIME149 contact session=%u epoch=%u seq=%u token=%u kind=%u new_charge=%d\n",
                              out.producer_session,e.host_epoch,out.head,e.attack_token,e.kind,int(!paid));
            }
        }
        if(transformTarget)rememberTransform(q,*transformTarget,a.slot,a.owner_epoch,a.generation);
        if(kick)lastKick={true,out.head,npc->s.number,0,level.time};
        KJA_NpcCount(a.slot,(kick||martialKick)?KJA_NPC_CNT_KICK:KJA_NPC_CNT_CONTACT);
        if(debug->integer)gi.Printf("ENEMY01 contact dir=IN kick=%d seq=%u attacker=%08x token=%u move=%d loc=%u\n",
            kick,out.head,a.id,token,ps.saberMove,e.location);
    }
    publish();
}
bool emitBrain(gentity_t* npc,uint32_t seq,gentity_t* victim,const float* bashPoint=nullptr,
               bool droidClose53=false){ // DROIDCLOSE53
    kja_npc_attack a{};
    if(!active||!npc||!npc->client||!KJA_NpcAttackInfo(npc,a)||KJA_NpcHeld(npc)||!seq)return false;
    if(!kja_cb::fresh(host.qpc,kja_cb::now(),kja_cb::frequency())||a.slot<0||a.slot>=int(KJA_NPC_SLOTS))return false;
    Proxy& o=owned[a.slot];if(o.ent!=npc)return false;
    if(!victim)victim=&g_entities[0];
    if(!victim->inuse||!victim->client||victim->health<=0||!KJA_CompOpponents(npc,victim))return false;
    kja_cb_event e{};e.host_epoch=host.host_epoch;e.target_generation=0;e.attacker=a.id;e.target=host.player_id;
    if(!KJA_CompIdentity(victim,e.target,e.target_generation))return false;
    if(victim->s.number==0&&e.target_generation)return false;
    e.loadout_revision=a.owner_epoch;e.location=location(HL_CHEST);e.result=KJA_CB_LANDED;e.qpc=kja_cb::now();
    // DROIDCLOSE53: the Mark I may carry its mining laser in its left slot.
    const bool offhand=droidClose53 && a.right.weapon_class==KJA_W_NONE && kja_blaster::ranged(a.left.weapon_class);
    const auto& weapon=offhand?a.left:a.right;
    if(droidClose53 && (!kja_blaster::ranged(weapon.weapon_class) || weapon.object_id==KJA_ITEM_NONE))return false;
    e.item_id=weapon.object_id;e.weapon_class=weapon.weapon_class;e.kind=KJA_CB_MELEE;e.hand=offhand?1:0;e.critical_hint=0;
    e.reserved=bashPoint?kja_ranged02::BashTag:kja_eai05::ContactTag;e.attack_token=seq;
    const float* at=bashPoint?bashPoint:victim->currentOrigin;e.point={at[0]/metres,at[1]/metres,at[2]/metres};
    const bool pushed=kja_cb::push(out,host,e);
    if(pushed){
        Pending& q=pending[(out.head-1)%KJA_CB_EVENTS];q={};
        q.key=kja_cb::pending_key(e,out.head,out.producer_session);q.revision=a.revision;q.item=e.item_id;
        q.weapon=e.weapon_class;q.kind=e.kind;q.saber=0;q.blade=0;q.incoming=true;q.kick=false;q.multi=false;
        q.multi=victim->s.number!=0;q.attackerNum=npc->s.number;q.victimNum=victim->s.number;q.hitLoc=int(e.location);q.time=level.time;q.move=0;q.power=0;VectorCopy(at,q.point);
        KJA_NpcCount(a.slot,KJA_NPC_CNT_CONTACT);
        if(debug->integer)gi.Printf("ENEMY01 contact dir=IN brain=1 seq=%u attacker=%08x target=%08x strike=%u\n",out.head,a.id,e.target,seq);
    }
    publish();
    return pushed;
}
saberMoveName_t parryFor(gentity_t* e,const vec3_t hit,int& blocked){
    vec3_t eye={e->currentOrigin[0],e->currentOrigin[1],e->currentOrigin[2]+e->maxs[2]-8},d,right;
    vec3_t ang={0,e->client->ps.viewangles[YAW],0};
    VectorSubtract(hit,eye,d);const float z=d[2];d[2]=0;VectorNormalize(d);AngleVectors(ang,nullptr,right,nullptr);
    const float r=DotProduct(right,d);
    if(z>-5)blocked=r>.3f?BLOCKED_UPPER_RIGHT:r<-.3f?BLOCKED_UPPER_LEFT:BLOCKED_TOP;
    else if(z>-22)blocked=r>.1f?BLOCKED_UPPER_RIGHT:r<-.1f?BLOCKED_UPPER_LEFT:BLOCKED_TOP;
    else blocked=r>=0?BLOCKED_LOWER_RIGHT:BLOCKED_LOWER_LEFT;
    switch(blocked){case BLOCKED_TOP:return LS_PARRY_UP;case BLOCKED_UPPER_RIGHT:return LS_PARRY_UR;
    case BLOCKED_UPPER_LEFT:return LS_PARRY_UL;case BLOCKED_LOWER_RIGHT:return LS_PARRY_LR;default:return LS_PARRY_LL;}
}
const char* painBusy(gentity_t* pl);
gentity_t* entityAt(int n){return n>=0&&n<ENTITYNUM_WORLD&&g_entities[n].inuse&&g_entities[n].client?&g_entities[n]:nullptr;}
bool saberFree(const playerState_t& ps){
    return !PM_SaberInAttack(ps.saberMove)&&!PM_SaberInTransitionAny(ps.saberMove)
        &&!PM_SaberInBounce(ps.saberMove)&&!PM_SaberInKnockaway(ps.saberMove);
}
bool saberLit(playerState_t& ps){return ps.weapon==WP_SABER&&!ps.saberInFlight&&ps.SaberActive();}
int clampMs(cvar_t* c,int lo,int hi){const int v=c?c->integer:lo;return v<lo?lo:v>hi?hi:v;}
// ENEMY01 OUT: the player's contact on an owned NPC was rolled. The NPC reacts with its own JKA code paths.
void applyOut(const kja_cb_verdict& v,const Pending& c,gentity_t* e){
    auto* pl=&g_entities[0];auto& ps=pl->client->ps;
    const bool killed=(v.flags&KJA_CB_VF_KILLED)!=0;
    // STUNBLOCK13O v001: a body K2 holds helpless never presents a parry / bounce / block sound; its K2 miss is a glance.
    const bool lit=e&&e->client&&saberLit(e->client->ps)&&!KJA_StunBlock13O(e);
    kja_cb_verdict pv=v;if(lit)pv.flags|=KJA_CB_VF_BLADE_DEFENDER;else pv.flags&=~KJA_CB_VF_BLADE_DEFENDER;
    const bool same=!c.thrown&&c.key.token==attackToken&&ps.weapon==WP_SABER&&ps.saberMove==c.move&&ps.saberBlocked==BLOCKED_NONE;
    const int margin=clampMs(knockMargin,1,100);
    const auto p=kja_cb02::present(pv,int(c.kind),c.hitLoc,ps.saberMove,c.power,same,level.time-c.time,
        clampMs(grace,0,1000),margin,missGlance->integer!=0);
    kja_npc_logic::Out plan;
    if(killed)KJA_NpcKilled(v.target,v.target_generation);   // K2 death: same-frame release, K2 plays the death
    else if(e&&KJA_NpcOwned(e)){
        plan=kja_npc_logic::plan_out(v,saberFree(e->client->ps),lit,margin);
        if(plan.plan==kja_npc_logic::OutPain&&!KJA_NpcHeld(e)&&!KJA_NpcMachineNoPain(e,v.damage)) // STUN01: hurt feedback never overwrites the hold reaction
            GEntity_PainFunc(e,pl,pl,c.point,v.damage>0?v.damage:1,MOD_SABER,HL_NONE); // NPC_Jedi_Pain picks + debounces
        else if(plan.plan==kja_npc_logic::OutParry&&!KJA_NpcHeld(e)){vec3_t at;VectorCopy(c.point,at);
            WP_SaberBlockNonRandom(e,at,qfalse);}                                     // stock parry selection
    }
    if(p.blocked!=BLOCKED_NONE){ps.saberBounceMove=p.move;ps.saberBlocked=p.blocked;ps.saberEventFlags|=SEF_BLOCKED;}
    soundSequence=v.event_sequence;
    if(p.sound==kja_cb02::Hit){if(!kja_slice::native_contact(v.reserved&0x7fffffffu)&&!kja_slice::sound(v.reserved&0x7fffffffu))WP_SaberHitSound(pl,c.saber,c.blade);}
    else if(p.sound==kja_cb02::Block&&!KJA_Vibro13RContact(pl,e,c.saber,c.power>=3?2u:1u,c.point,v.event_sequence))WP_SaberBlockSound(pl,e,c.saber,c.blade);
    soundSequence=0;
    if(debug->integer)gi.Printf("ENEMY01 verdict dir=OUT seq=%u result=%u d20=%u bonus=%d def=%u dmg=%d present=%s killed=%d bounce=%d\n",
        v.event_sequence,unsigned(v.result),unsigned(v.natural),int(v.bonus),unsigned(v.defense),int(v.damage),
        killed?"killed":kja_npc_logic::out_name(plan.plan),killed,p.blocked);
}
// ENEMY01 IN: an owned NPC's contact on the player was rolled. Hits present through PAIN01 (K2 HP loss); misses
// present as the player's natural parry and the NPC's bounce, never eating the player's input.
void applyIn(const kja_cb_verdict& v,const Pending& c){
    auto* pl=&g_entities[0];if(!pl->client)return;
    gentity_t* npc=entityAt(c.attackerNum);
    kja_npc_attack a{};const bool npcOk=npc&&KJA_NpcAttackInfo(npc,a)&&a.id==v.attacker;
    const char* busy=painBusy(pl);
    const int margin=clampMs(knockMargin,1,100);
    const auto plan=kja_npc_logic::plan_in(v,inParry&&inParry->integer,busy==nullptr,saberLit(pl->client->ps)&&!KJA_StunBlock13O(pl),margin); // STUNBLOCK13O: a helpless player never parries
    int bounce=BLOCKED_NONE;
    soundSequence=v.event_sequence;
    switch(plan.plan){
    case kja_npc_logic::InPain01:
        if(npcOk&&c.kind==KJA_CB_SABER&&!kja_slice::native_contact(v.reserved&0x7fffffffu)&&!kja_slice::sound(v.reserved&0x7fffffffu))WP_SaberHitSound(npc,c.saber,c.blade);
        break;
    case kja_npc_logic::InParry:{vec3_t at;VectorCopy(c.point,at);WP_SaberBlockNonRandom(pl,at,qfalse);}
        // fall through: the NPC's swing bounces off the player's blade as well
    case kja_npc_logic::InBounce:
        if(npcOk){auto& np=npc->client->ps;Proxy& o=owned[a.slot];
            kja_cb_verdict pv=v;pv.flags|=KJA_CB_VF_BLADE_DEFENDER;
            const bool same=np.weapon==WP_SABER&&np.saberMove==c.move&&np.saberBlocked==BLOCKED_NONE&&o.inToken==c.key.token;
            const auto p=kja_cb02::present(pv,int(c.kind),c.hitLoc,np.saberMove,c.power,same,level.time-c.time,
                clampMs(grace,0,1000),margin,false);
            if(p.blocked!=BLOCKED_NONE){np.saberBounceMove=p.move;np.saberBlocked=p.blocked;np.saberEventFlags|=SEF_BLOCKED;bounce=p.blocked;}
            if(c.kind==KJA_CB_SABER&&!KJA_Vibro13RContact(npc,pl,c.saber,c.power>=3?2u:1u,c.point,v.event_sequence))WP_SaberBlockSound(npc,pl,c.saber,c.blade);}
        break;
    default:break; // glance: FX01 sparks/sound on K2; REJECTED/DRY/FAULT: a harmless whiff (damage already swallowed)
    }
    soundSequence=0;
    if(debug->integer)gi.Printf("ENEMY01 verdict dir=IN seq=%u status=%u result=%u d20=%u bonus=%d def=%u dmg=%d present=%s busy=%s bounce=%d\n",
        v.event_sequence,unsigned(v.status),unsigned(v.result),unsigned(v.natural),int(v.bonus),unsigned(v.defense),
        int(v.damage),kja_npc_logic::in_name(plan.plan),busy?busy:"free",bounce);
}
// ENEMY01 kicks: the stock G_KickTrace effect was stored by KJA_KickDefer and is applied only on a K2 hit.
void applyKick(const kja_cb_verdict& v,const Pending& c){
    if(c.mdArmed)return; // MDMOVE13S1: K2 save/effect observer owns stagger; no JA knockdown on hit
    const auto plan=kja_npc_logic::plan_kick(v,kickMiss&&kickMiss->integer);
    gentity_t* kicker=entityAt(c.attackerNum);gentity_t* victim=entityAt(c.victimNum);
    bool knocked=false;
    if(plan==kja_npc_logic::KickApply&&c.deferred&&kicker&&victim&&victim->health>0&&!lookup(victim)){
        auto& vp=victim->client->ps;
        switch(c.kbranch){
        case kja_npc_logic::KickHilt:
            if(c.kpush>=150.f&&!Q_irand(0,1)){
                if(!(victim->flags&FL_NO_KNOCKBACK))G_Throw(victim,c.kdir,c.kpush/3.f);
                G_Knockdown(victim,kicker,c.kdir,300,qtrue);
            }else if(victim->s.number<MAX_CLIENTS)NPC_SetPainEvent(victim);
            else GEntity_PainFunc(victim,kicker,kicker,victim->currentOrigin,0,MOD_MELEE);
            vp.pm_flags|=PMF_TIME_KNOCKBACK;vp.pm_time=100;
            break;
        case kja_npc_logic::KickGetup:
            if(vp.groundEntityNum==ENTITYNUM_NONE){if(!(victim->flags&FL_NO_KNOCKBACK))G_Throw(victim,c.kdir,c.kpush);}
            else{vp.pm_flags|=PMF_TIME_KNOCKBACK;vp.pm_time=100;}
            G_Knockdown(victim,kicker,c.kdir,300,qtrue);
            break;
        default:
            if(!(victim->flags&FL_NO_KNOCKBACK))G_Throw(victim,c.kdir,c.kpush);
            if(c.kpush>=150.f&&!Q_irand(0,2))G_Knockdown(victim,kicker,c.kdir,300,qtrue);
            else G_Knockdown(victim,kicker,c.kdir,c.kpush,qtrue);
            break;
        }
        knocked=PM_InKnockDown(&vp)!=qfalse;
    }else if(plan==kja_npc_logic::KickStagger&&victim&&!lookup(victim)&&!KJA_NpcHeld(victim)
        &&(victim->s.number!=0||!painBusy(victim))){
        NPC_SetAnim(victim,SETANIM_TORSO,BOTH_PAIN1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
        if(victim->client->ps.torsoAnim==BOTH_PAIN1&&victim->client->ps.torsoAnimTimer>300)victim->client->ps.torsoAnimTimer=300;
    }
    if(debug->integer)gi.Printf("ENEMY01 kick dir=%s seq=%u status=%u result=%u d20=%u knockdown=%d deferred=%d branch=%d\n",
        c.incoming?"IN":"OUT",v.event_sequence,unsigned(v.status),unsigned(v.result),unsigned(v.natural),knocked,c.deferred,c.kbranch);
}
// ORBIT01: only accepted native K2 damage may impart a JA impulse. Native snapshots,
// held/creature brain bodies and death keep their own movement authority.
void orbitVerdict(const kja_cb_verdict& v,const Pending& c){
    if(!c.orbit)return;
    const char* why="no_hit";bool knocked=false;gentity_t* e=nullptr;
    const auto& w=c.key.hand?gear.left:gear.right;
    bool identity=active&&gear.revision==c.revision&&w.object_id==c.item&&w.weapon_class==c.weapon&&
        v.attacker==host.player_id&&level.time>=c.time&&level.time-c.time<=250&&
        kja_cb::fresh(host.qpc,kja_cb::now(),kja_cb::frequency());
    for(auto& o:owned)if(o.ent&&o.id==v.target&&o.generation==v.target_generation)e=o.ent;
    if(v.status==KJA_CB_VS_ROLLED&&v.result>=1&&v.result<=3&&v.damage>0){
        if(!identity)why="stale_identity";
        else if(v.flags&KJA_CB_VF_KILLED)why="killed";
        else if(!e||!KJA_NpcOwned(e))why="native_owner";
        else if(KJA_NpcFrozen(e)||KJA_NpcHeld(e))why="held_or_creature_owner";
        else if(!e->inuse||!e->client||e->health<=0)why="not_alive";
        else if(VectorLengthSquared(c.orbitDir)<.5f||!orbitPush)why="zero_impulse";
        else{vec3_t before;VectorCopy(e->client->ps.velocity,before);G_Throw(e,c.orbitDir,float(orbitPush));
            knocked=DistanceSquared(before,e->client->ps.velocity)>0.01f;why=knocked?"applied":"jka_immune";}
    }
    gi.Printf("ORBIT01 contact seq=%u token=%u target=%08x hand=%u status=%u d20=%u result=%u dmg=%d knock=%d reason=%s\n",
        v.event_sequence,v.attack_token,v.target,unsigned(v.hand),unsigned(v.status),unsigned(v.natural),unsigned(v.result),int(v.damage),int(knocked),why);
}
void presentTransform(const kja_cb_verdict& v,const Pending& c){
    if(!c.transformEpoch)return;
    const bool meshMiss=(v.flags&kja_mesh_wire::TriangleMissFlag)!=0;
    auto* target=entityAt(c.victimNum);auto* defender=lookupOwned(target);
    const bool bound=defender&&defender->id==v.target&&defender->generation==v.target_generation&&
        defender->transformEpoch==c.transformEpoch;
    if(meshMiss&&bound){
        auto& stamp=defender->transformSwings[c.transformActorSlot];
        if(stamp.matches(c.key.session,c.key.token,c.transformActorEpoch))stamp={};
    }
    const bool rolled=v.status==KJA_CB_VS_ROLLED;
    const bool defended=rolled&&v.result>=4&&v.result<=6;
    bool spark=false,bounce=false;
    if(defended&&bound&&transformDefense->integer){
        auto* actor=entityAt(c.attackerNum);
        auto liveToken=attackToken;
        bool current=false;
        if(c.transformActorSlot==KJA_NPC_SLOTS){
            const auto& w=c.key.hand?gear.left:gear.right;
            current=v.attacker==host.player_id&&c.transformActorEpoch==host.host_epoch&&
                gear.revision==c.revision&&w.object_id==c.item&&w.weapon_class==c.weapon;
        }else{
            kja_npc_attack info{};
            current=actor&&KJA_NpcAttackInfo(actor,info)&&info.slot==c.transformActorSlot&&
                info.id==v.attacker&&info.generation==c.transformActorGen&&info.owner_epoch==c.transformActorEpoch&&
                info.revision==c.revision;
            if(current)liveToken=owned[info.slot].inToken;
        }
        if(actor&&current&&KJA_CombatArmedTransformTarget(actor,target)&&!KJA_NpcHeld(target)&&!KJA_StunBlock13O(target)){
            kja_npc_attack guard{};
            if(KJA_NpcAttackInfo(target,guard)&&guard.owner_epoch==c.transformEpoch){
                auto& ps=actor->client->ps;
                // A defender with a blade can already emit native parry effects and audio.
                if(!kja_blade_class(guard.right.weapon_class)&&!kja_blade_class(guard.left.weapon_class)){
                    G_PlayEffect("saber/saber_block",c.point);
                    WP_SaberBlockSound(actor,target,c.saber,c.blade);
                    spark=true;
                }
                const int age=level.time-c.time;
                if(!KJA_NpcHeld(actor)&&!ps.saberInFlight&&liveToken==c.key.token&&
                    ps.weapon==WP_SABER&&ps.saberMove==c.move&&ps.saberBlocked==BLOCKED_NONE&&
                    age>=0&&age<=clampMs(grace,0,1000)&&PM_SaberInAttack(c.move)){
                    const auto move=PM_SaberBounceForAttack(c.move);
                    if(move!=LS_NONE){
                        ps.saberBounceMove=move;ps.saberBlocked=BLOCKED_ATK_BOUNCE;
                        ps.saberEventFlags|=SEF_BLOCKED;bounce=true;
                    }
                }
            }
        }
    }
    if(transformTrace->integer)
        gi.Printf("HK50AI03 result session=%u epoch=%u seq=%u token=%u attacker=%08x target=%08x gen=%u status=%u result=%u damage=%d hp=%d mesh_miss=%d spark=%d bounce=%d\n",
            c.key.session,c.key.epoch,c.key.sequence,c.key.token,c.key.attacker,c.key.target,c.key.generation,
            unsigned(v.status),unsigned(v.result),int(v.damage),int(v.target_hp),int(meshMiss),int(spark),int(bounce));
}
// JA timers identify the exact entity instances: G_FreeEntity clears their timer list.
bool kungfuOwnsPose(gentity_t* e,const KungFuPose& p,const char* tag){
    return e&&e->inuse&&e->client&&e->s.number==p.entity&&p.marker>=0&&TIMER_Get(e,tag)==p.marker;
}
KungFuPose kungfuTakePose(gentity_t* e,int anim,int duration,const char* tag,bool aim,bool pain,bool push){
    TIMER_Set(e,tag,duration+1000);
    return {e->s.number,anim,level.time+duration,TIMER_Get(e,tag),
        aim?e->aimDebounceTime:0,pain?e->painDebounceTime:0,push?e->forcePushTime:0,level.time};
}
bool kungfuHolding(gentity_t* e,const KungFuPose& p){
    const auto& ps=e->client->ps;
    return ps.legsAnim==p.anim&&ps.torsoAnim==p.anim&&ps.legsAnimTimer>0&&ps.torsoAnimTimer>0;
}
void kungfuReleasePose(gentity_t* e,const KungFuPose& p,const char* tag,int next){
    if(!kungfuOwnsPose(e,p,tag))return;
    TIMER_Remove(e,tag);
    auto& ps=e->client->ps;
    const bool legs=ps.legsAnim==p.anim, torso=ps.torsoAnim==p.anim;
    const int remaining=std::max(0,p.end-level.time);
    if(torso&&ps.weaponTime<=std::max(remaining,ps.torsoAnimTimer))ps.weaponTime=0;
    if(legs&&ps.pm_time<=std::max(remaining,ps.legsAnimTimer)&&
       (ps.pm_flags&PMF_TIME_KNOCKBACK)){
        ps.pm_time=0;ps.pm_flags&=~PMF_TIME_KNOCKBACK;
    }
    if(legs)ps.legsAnimTimer=0;
    if(torso)ps.torsoAnimTimer=0;
    if(p.aim&&e->aimDebounceTime==p.aim)e->aimDebounceTime=level.time;
    if(p.pain&&e->painDebounceTime==p.pain)e->painDebounceTime=level.time;
    if(p.push&&e->forcePushTime==p.push)e->forcePushTime=level.time;
    const int parts=(legs?SETANIM_LEGS:0)|(torso?SETANIM_TORSO:0);
    if(e->health>0&&ps.pm_type!=PM_DEAD&&parts){
        NPC_SetAnim(e,parts,next,SETANIM_FLAG_OVERRIDE|
            (next==BOTH_KYLE_MISS?SETANIM_FLAG_HOLD:0));
        if(torso&&next==BOTH_KYLE_MISS)ps.weaponTime=ps.torsoAnimTimer;
    }
}
void kungfuRelease(bool miss){
    const auto pair=kungfuPair;kungfuPair={};
    if(pair.a.entity<0)return;
    // Ownership of each pose is independent of the new player ID or target grant.
    kungfuReleasePose(entityAt(pair.a.entity),pair.a,kungfuAttackerTimer,
        miss?BOTH_KYLE_MISS:BOTH_STAND1);
    if(pair.b.entity>=0)
        kungfuReleasePose(entityAt(pair.b.entity),pair.b,kungfuVictimTimer,BOTH_STAND1);
}
bool kungfuScope(gentity_t* a){
    const auto& pair=kungfuPair;
    return active&&(host.flags&KJA_CB_NATIVE_DAMAGE)&&level.time>=pair.started&&
        kungfuOwnsPose(a,pair.a,kungfuAttackerTimer)&&a->health>0&&
        gear.player_id==pair.player&&gear.revision==pair.revision&&host.host_epoch==pair.epoch&&
        (pair.direct||host.player_hp>=pair.playerHp)&& // UNARMPAIR355: a hit taken does not stop a started special
        out.producer_session==pair.session&&host.player_hp>0&&KJA_KungFuKick(a)&&KJA_KungFuTier(a)>=2;
}
void kungfuGrabVerdict(const kja_cb_verdict& v,const Pending& c){
    auto* a=entityAt(0);
    const bool current=kungfuPair.sequence==v.event_sequence&&kungfuPair.session==v.producer_session&&
        kungfuPair.epoch==v.host_epoch&&kungfuPair.player==v.attacker&&
        kungfuPair.target==v.target&&kungfuPair.generation==v.target_generation;
    if(v.flags&KJA_CB_VF_KILLED){
        if(current)kungfuRelease(kungfuPair.direct?false:kungfuScope(a));
        KJA_NpcKilled(v.target,v.target_generation);
        return;
    }
    if(!current||kungfuPair.direct)return; // UNARMPAIR355: both clips already run; K2 only settled the damage
    auto* b=entityAt(c.victimNum);
    const auto* p=lookupOwned(b);
    if(!kungfuScope(a)||level.time>=kungfuPair.a.end||!p||p->id!=v.target||p->generation!=v.target_generation||
       v.status!=KJA_CB_VS_ROLLED||(v.flags&(kja_mesh_wire::TriangleMissFlag|guard_runtime149::Verdict))||
       v.result<KJA_CB_HIT||v.result>KJA_CB_AUTO||v.target_hp<=1||
       !KJA_KungFuGrabTarget(a,b)||a->client->ps.groundEntityNum==ENTITYNUM_NONE){
        kungfuRelease(kungfuScope(a));return;
    }
    const int direction=c.kungfuGrab;
    const auto mode=direction<0?LOCK_KYLE_GRAB2:direction>0?LOCK_KYLE_GRAB3:LOCK_KYLE_GRAB1;
    const int attack=direction<0?BOTH_KYLE_PA_3:direction>0?BOTH_KYLE_PA_2:BOTH_KYLE_PA_1;
    const int defend=direction<0?BOTH_PLAYER_PA_3:direction>0?BOTH_PLAYER_PA_2:BOTH_PLAYER_PA_1;
    const int pushBefore=b->forcePushTime;
    if(!PM_HasAnimation(a,attack)||!PM_HasAnimation(b,defend)||!WP_SabersCheckLock2(a,b,mode)){
        kungfuRelease(true);return;
    }
    kungfuPair.a=kungfuTakePose(a,attack,a->client->ps.legsAnimTimer,kungfuAttackerTimer,true,true,false);
    kungfuPair.b=kungfuTakePose(b,defend,b->client->ps.legsAnimTimer,kungfuVictimTimer,
        false,false,b->forcePushTime!=pushBefore);
    kungfuPair.victimHp=b->health;
    KJA_KungFuMove(a,kja_kungfu01::grappleName(direction),attack);
}
struct IncomingGrab294 {
    uint32_t event=0, session=0, epoch=0, player=0, playerGear=0, actor=0, generation=0, owner=0, gear=0;
    int entity=-1, until=0, started=0, actorHp=0, playerHp=0, direction=0;
    KungFuPose attacker{}, victim{};
} incoming294;

bool incomingScope294(gentity_t* a,gentity_t* b) {
    const auto& p=incoming294;
    kja_npc_attack n{};
    return active && (host.flags&KJA_CB_NATIVE_DAMAGE) && level.time>=p.started && level.time<p.until &&
        kja_cb::fresh(host.qpc,kja_cb::now(),kja_cb::frequency()) &&
        host.host_epoch==p.epoch && out.producer_session==p.session &&
        gear.player_id==p.player && gear.revision==p.playerGear && host.player_hp>1 &&
        kja_enemy03::empty(gear.left) && kja_enemy03::empty(gear.right) &&
        a && a->s.number==p.entity && KJA_NpcAttackInfo(a,n) && n.id==p.actor && n.generation==p.generation &&
        n.owner_epoch==p.owner && n.revision==p.gear && KJA_Unarmed13RTier(a)>=2 && KJA_Martial294Profile(a) &&
        kja_enemy03::empty(n.left) && kja_enemy03::empty(n.right) && a->health>=p.actorHp &&
        b==&g_entities[0] && b->client && b->inuse && b->health>1 && a->enemy==b &&
        !KJA_NpcFrozen(a) && !KJA_NpcHeld(a) && !KJA_SaberNonBlocking(b) && !KJA_NpcFrozen(b) &&
        !KJA_StunBlock13O(b) && KJA_CompOpponents(a,b) && KJA_StealthAllows(a,b) &&
        a->client->ps.weapon==WP_MELEE && (b->client->ps.weapon==WP_NONE || b->client->ps.weapon==WP_MELEE) &&
        a->client->ps.groundEntityNum!=ENTITYNUM_NONE && b->client->ps.groundEntityNum!=ENTITYNUM_NONE &&
        DistanceSquared(a->currentOrigin,b->currentOrigin)<=64.f*64.f &&
        std::abs(a->currentOrigin[2]-b->currentOrigin[2])<=8.f;
}
void releaseIncoming294() {
    const auto p=incoming294; incoming294={};
    if (p.attacker.entity>=0) kungfuReleasePose(entityAt(p.attacker.entity),p.attacker,"martial294Attacker",BOTH_STAND1);
    if (p.victim.entity>=0) kungfuReleasePose(entityAt(p.victim.entity),p.victim,"martial294Victim",BOTH_STAND1);
}
void incomingFrame294(bool force) {
    const auto& p=incoming294;
    if (!p.event) return;
    auto* a=entityAt(p.entity); auto* b=&g_entities[0];
    if (force || !incomingScope294(a,b) ||
        (p.victim.entity>=0 && (host.player_hp<p.playerHp ||
            !KJA_Martial294PairLive(a,b) || !kungfuHolding(a,p.attacker) || !kungfuHolding(b,p.victim))) ||
        (p.victim.entity<0 && a->client->ps.torsoAnim!=BOTH_KYLE_GRAB)) releaseIncoming294();
}
void incomingVerdict294(const kja_cb_verdict& v) {
    auto& p=incoming294;
    if (!p.event || p.event!=v.event_sequence || p.session!=v.producer_session ||
        p.epoch!=v.host_epoch || p.player!=v.target || v.target_generation!=0 || p.actor!=v.attacker) return;
    auto* a=entityAt(p.entity); auto* b=&g_entities[0];
    const int attack=p.direction<0?BOTH_KYLE_PA_3:p.direction>0?BOTH_KYLE_PA_2:BOTH_KYLE_PA_1;
    const int defend=p.direction<0?BOTH_PLAYER_PA_3:p.direction>0?BOTH_PLAYER_PA_2:BOTH_PLAYER_PA_1;
    const auto lock=p.direction<0?LOCK_KYLE_GRAB2:p.direction>0?LOCK_KYLE_GRAB3:LOCK_KYLE_GRAB1;
    if (!incomingScope294(a,b) || !KJA_Martial294Target(a,b) || kungfuPair.a.entity>=0 ||
        v.status!=KJA_CB_VS_ROLLED || v.result<KJA_CB_HIT || v.result>KJA_CB_AUTO || v.damage<=0 ||
        v.target_hp<=1 || (v.flags&(KJA_CB_VF_KILLED|kja_mesh_wire::TriangleMissFlag|guard_runtime149::Verdict)) ||
        !PM_HasAnimation(a,attack) || !PM_HasAnimation(b,defend) ||
        !WP_SabersCheckLock2(a,b,lock)) {
        releaseIncoming294(); return;
    }
    p.playerHp=v.target_hp; p.until=level.time+480;
    // Cap control immediately even if one of the poses is superseded before the next frame.
    for (auto* body : {a,b}) {
        auto& ps=body->client->ps;
        ps.pm_time=std::min<int>(ps.pm_time,480);
        ps.weaponTime=std::min<int>(ps.weaponTime,480);
    }
    a->aimDebounceTime=std::min(a->aimDebounceTime,p.until);
    a->painDebounceTime=std::min(a->painDebounceTime,p.until);
    if (p.direction>0) b->forcePushTime=std::min(b->forcePushTime,p.until);
    p.attacker=kungfuTakePose(a,attack,a->client->ps.legsAnimTimer,"martial294Attacker",true,true,false);
    p.victim=kungfuTakePose(b,defend,b->client->ps.legsAnimTimer,"martial294Victim",false,false,p.direction>0);
    TIMER_Set(b,"martial294Spacing",480+2000);
}
void applyVerdict(const kja_cb_verdict& v){
    Pending& slot=pending[(v.event_sequence-1)%KJA_CB_EVENTS];
    if(!kja_cb::take_pending(slot.key,v))return;
    const Pending c=slot;slot={}; // retire before any animation or sound call
    if(c.martial294Grab){incomingVerdict294(v);return;}
    if(c.kungfuGrab!=2){kungfuGrabVerdict(v,c);return;}
    if(v.status==KJA_CB_VS_ROLLED&&(v.flags&guard_runtime149::Verdict)){
        // The raw hit stays in the host's adoption receipt. The JA hit observer
        // interrupts duels, so this separate zero-damage disposition bypasses it.
        auto* player=&g_entities[0];
        if(v.target==host.player_id&&v.target_generation==0&&player->client&&saberLit(player->client->ps)&&
           !KJA_StunBlock13O(player)&&!painBusy(player)&&level.time>=c.time&&level.time-c.time<=250){
            vec3_t at;VectorCopy(c.point,at);WP_SaberBlockNonRandom(player,at,c.ranged?qtrue:qfalse);
            if(c.ranged&&c.mdc.actor)mdc_return(c.mdc,v,c.point,c.time);
            if(!c.ranged&&c.kind==KJA_CB_SABER){
                auto* attacker=entityAt(c.attackerNum);
                kja_npc_attack a{};
                if(attacker&&KJA_NpcAttackInfo(attacker,a)&&a.id==v.attacker)
                    WP_SaberBlockSound(attacker,player,c.saber,c.blade);
            }
        }
        return;
    }
    presentTransform(v,c);
    if((c.mdcManual||c.mdcSecondary)&&debug&&debug->integer){
        gi.Printf("MDCOMBAT01 verdict role=%s original=%u seq=%u session=%u epoch=%u attacker=%08x target=%08x generation=%u status=%u result=%u d20=%u damage=%d hp=%d mesh_miss=%u\n",
            c.mdcSecondary?"return":"guard",c.mdcSecondary?c.mdcOriginal:v.event_sequence,
            v.event_sequence,v.producer_session,v.host_epoch,v.attacker,v.target,v.target_generation,
            unsigned(v.status),unsigned(v.result),unsigned(v.natural),int(v.damage),int(v.target_hp),
            unsigned((v.flags&kja_mesh_wire::TriangleMissFlag)!=0));
    }
    if(v.flags&kja_mesh_wire::TriangleMissFlag){
        // An empty coarse volume did not spend the saber swing. A later frame
        // of the same swing can reach the visible surface. Ring/pending guards
        // above still bind this one verdict to its exact coarse proposal.
        if(!c.ranged&&v.hand<2){
            for(auto& p:proxies)if(p.id==v.target&&p.generation==v.target_generation){
                if(p.hitToken[v.hand]==v.attack_token)p.hitToken[v.hand]=0;
                if(c.thrown&&p.throwToken==uint32_t(c.meshShotTime))p.throwToken=0;
            }
            for(auto& p:owned){
                if(p.id==v.target&&p.generation==v.target_generation&&p.hitToken[v.hand]==v.attack_token)p.hitToken[v.hand]=0;
                if(p.id==v.attacker&&p.inHit[v.hand]==v.attack_token)p.inHit[v.hand]=0;
            }
        }
        return; // no JA hit sound, animation, impulse or severing
    }

    // DROIDFX50: play the existing JA effect only on the accepted K2 contact.
    if((v.reserved&0x80000000u)&&v.status==KJA_CB_VS_ROLLED&&v.damage>0&&
       std::isfinite(c.point[0])&&std::isfinite(c.point[1])&&std::isfinite(c.point[2])){
        vec3_t at,normal={0.f,0.f,1.f};
        VectorCopy(c.point,at);
        G_PlayEffect(c.ranged?"sparks/blueWeldSparks":"sparks/spark_nosnd",at,normal);
        if(debug&&debug->integer)gi.Printf("DROIDFX50 impact target=%08x seq=%u ranged=%d damage=%d\n",
            v.target,v.event_sequence,int(c.ranged),int(v.damage));
    }
    // Pending was retired above: exactly one event for this accepted K2 receipt.
    if(!c.kungfuKick)KJA_DuelFxVerdict(v,!c.kick&&!c.ranged&&!c.thrown&&(c.kind==KJA_CB_SABER||c.kind==KJA_CB_MELEE));
    const auto fxCause=kja_sabervfx03::accepted_cause(v.status,v.result,v.damage,c.kind,
        (v.flags&KJA_CB_VF_KILLED)!=0,c.fxPower);
    if(fxCause&&!c.kick&&!c.ranged){kja_sabervfx03::Event fx{};
        fx.cause=fxCause;fx.attacker=v.attacker;fx.victim=v.target;fx.sequence=v.event_sequence;
        fx.session=v.producer_session;fx.color=c.fxColor;fx.qpc=v.qpc;fx.point_known=1;
        for(unsigned i=0;i<3;++i)fx.point[i]=c.point[i]/metres;
        KJA_SaberFx03(fx);}
    orbitVerdict(v,c); // ORBIT01: duplicate verdicts cannot apply the impulse twice
    // SLICE01: receipt is stamped only after K2 accepts a saber hit. Retiring the
    // pending key first makes duplicate verdict reads silent. Do this before death,
    // multi-body and animation-grace branches; they must not lose accepted hit audio.
    const unsigned slice_sound=kja_slice::sound(v.reserved&0x7fffffffu);
    if(slice_sound&&v.status==KJA_CB_VS_ROLLED&&v.result>=1&&v.result<=3&&c.kind==KJA_CB_SABER&&!c.kick&&!c.ranged){
        vec3_t at;VectorCopy(c.point,at);
        G_SoundAtSpot(at,G_SoundIndex(va("sound/weapons/saber/saberhit%u.wav",slice_sound)),qfalse);
    }
    if(c.multi){
        if(v.status!=KJA_CB_VS_ROLLED)return;
        if(v.flags&KJA_CB_VF_KILLED){KJA_NpcKilled(v.target,v.target_generation);return;}
        if(c.attackerNum<0||c.victimNum<0)return;
        auto* a=&g_entities[c.attackerNum];auto* t=&g_entities[c.victimNum];uint32_t id=0,gen=0;
        if(!KJA_CompIdentity(a,id,gen)||id!=v.attacker||!KJA_CompIdentity(t,id,gen)||id!=v.target||gen!=v.target_generation)return;
        if(v.result>=1&&v.result<=3&&!KJA_NpcHeld(t)&&!KJA_NpcMachineNoPain(t,v.damage))GEntity_PainFunc(t,a,a,c.point,v.damage,MOD_SABER,HL_NONE);
        else if(v.result==KJA_CB_MISS&&t->client&&saberLit(t->client->ps)&&!KJA_NpcHeld(t)&&!KJA_StunBlock13O(t)){ // STUNBLOCK13O: no parry while K2 holds it helpless
            vec3_t at;VectorCopy(c.point,at);WP_SaberBlockNonRandom(t,at,qfalse);
        }
        return;
    }
    if(c.ranged && c.mdc.actor && v.status==KJA_CB_VS_ROLLED && v.result==KJA_CB_REFLECT && v.damage==0)
        mdc_return(c.mdc,v,c.point,c.time);
    if(c.ranged){
        if(v.status==KJA_CB_VS_ROLLED){
            if(v.flags&KJA_CB_VF_KILLED)KJA_NpcKilled(v.target,v.target_generation);
            else if(v.target!=host.player_id&&v.result>=1&&v.result<=3){
                // CRASH02 fix (Claude 2026-10-05, live dump: NPC_Jedi_Pain+0x23 read 0xC4 via applyVerdict): pain funcs
                // dereference the attacker (NPC_Jedi_Pain: other->s.weapon), so never pass NULL. Resolve the real shooter;
                // with no live attacker entity the K2 damage still applied, only the JA pain reaction is skipped.
                gentity_t* att=nullptr;
                if(v.attacker==host.player_id){if(g_entities[0].client)att=&g_entities[0];}
                else for(auto& a:owned)if(a.ent&&a.ent->client&&a.id==v.attacker){att=a.ent;break;}
                for(auto& o:owned)if(att&&o.ent&&o.ent->client&&o.id==v.target&&o.generation==v.target_generation&&!KJA_NpcHeld(o.ent)&&!KJA_NpcMachineNoPain(o.ent,v.damage))
                    {
                    auto& ps=o.ent->client->ps;
                    GEntity_PainFunc(o.ent,att,att,c.point,v.damage,MOD_BLASTER,HL_NONE);
                    if(v.damage>0&&v.attacker==host.player_id&&
                       (ps.torsoAnim==BOTH_PAIN1||ps.torsoAnim==BOTH_PAIN2||ps.torsoAnim==BOTH_PAIN3)){
                        const bool critical=v.result==2;
                        const auto mode=kja_blastfeel02::mode(c.rangedFamily);
                        const unsigned duration=critical?kja_blastfeel02::critical_flinch_ms:
                            kja_blastfeel02::tuning(mode).flinch_ms;
                        if(critical||mode==kja_blastfeel02::Mode::Power)NPC_SetAnim(o.ent,SETANIM_TORSO,BOTH_PAIN2,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
                        ps.torsoAnimTimer=int(duration);
                        gi.Printf("BLASTFEEL02 reaction seq=%u target=%08x crit=%d torso_ms=%d\n",
                                  v.event_sequence,v.target,int(critical),ps.torsoAnimTimer);
                    }
                }
                if(!att){static int warned=0;if(!warned++)gi.Printf("CRASH02 guard: ranged pain skipped, no attacker entity for %08x\n",v.attacker);}
            }
        }
        // A rolled ranged defense belongs to its current defender, including
        // an NPC. The pending key has already been consumed exactly once.
        if(combat02_flags.ranged_reactions){
            gentity_t* defender=nullptr;
            const int age=level.time-c.time;
            if(age>=0&&age<=250&&!(v.flags&KJA_CB_VF_KILLED)){
                if(v.target==host.player_id&&v.target_generation==0)defender=&g_entities[0];
                else if(host.entity_count<=KJA_CB_ENTITIES){
                    bool current=false;
                    for(uint32_t i=0;i<host.entity_count;++i){const auto& t=host.entities[i];
                        if(t.object_id==v.target&&t.generation==v.target_generation&&(t.flags&KJA_CB_ALIVE))current=true;}
                    if(current){
                        for(auto& o:owned)if(o.ent&&o.ent->inuse&&o.id==v.target&&o.generation==v.target_generation)defender=o.ent;
                        if(!defender)for(auto& p:proxies)if(ours(p)&&p.id==v.target&&p.generation==v.target_generation)defender=p.ent;
                    }
                }
            }
            if(defender&&defender->inuse&&defender->client&&defender->health>0&&!KJA_NpcHeld(defender)){
                const char* busy=painBusy(defender);
                const auto dp=kja_deflpres::plan(v.status==KJA_CB_VS_ROLLED,true,true,unsigned(v.result),true,
                    saberLit(defender->client->ps),busy==nullptr);
                if(dp==kja_deflpres::Parry){vec3_t at;VectorCopy(c.point,at);WP_SaberBlockNonRandom(defender,at,qtrue);}
                if(dp!=kja_deflpres::None&&debug&&debug->integer)gi.Printf("COMBAT02 ranged seq=%u target=%08x gen=%u result=%u present=%s busy=%s\n",
                    v.event_sequence,v.target,v.target_generation,unsigned(v.result),kja_deflpres::name(dp),busy?busy:"free");
            }
        }else{
        // DEFLPRES01: K2 deflected/reflected an NPC bolt at the player (native Deflect skill). Present JKA's stock
        // projectile block only when enabled, lit and free; outcome/damage/reflect untouched; busy bodies never overridden.
        if(g_entities[0].client){auto* pl=&g_entities[0];const char* busy=painBusy(pl);
            const auto dp=kja_deflpres::plan(v.status==KJA_CB_VS_ROLLED,c.incoming,v.target==host.player_id,unsigned(v.result),
                rangedInParry&&rangedInParry->integer,saberLit(pl->client->ps),busy==nullptr);
            if(dp==kja_deflpres::Parry){vec3_t at;VectorCopy(c.point,at);WP_SaberBlockNonRandom(pl,at,qtrue);}
            if(dp!=kja_deflpres::None&&debug&&debug->integer)gi.Printf("DEFLPRES01 in seq=%u result=%u present=%s busy=%s blocked=%d\n",
                v.event_sequence,unsigned(v.result),kja_deflpres::name(dp),busy?busy:"free",int(pl->client->ps.saberBlocked));}
        }
        if(debug&&debug->integer)gi.Printf("ENEMY02 ranged verdict dir=%s seq=%u result=%u damage=%d killed=%d\n",
            c.incoming?"IN":"OUT",v.event_sequence,unsigned(v.result),int(v.damage),(v.flags&KJA_CB_VF_KILLED)!=0);
        return;
    }
    if(c.kick){applyKick(v,c);return;}       // ENEMY01: both directions; REJECTED (old K2) applies nothing
    if(c.incoming){applyIn(v,c);return;}     // ENEMY01: routed by the pending record (attacker = NPC)
    auto* pl=&g_entities[0];if(!pl->client||v.status!=KJA_CB_VS_ROLLED)return;
    const auto& w=c.key.hand?gear.left:gear.right;
    if(gear.revision!=c.revision||w.object_id!=c.item||w.weapon_class!=c.weapon)return;
    // A killed target can be absent from the new snapshot. A replacement
    // generation, even with the same object id, must never receive old feedback.
    for(uint32_t i=0;i<host.entity_count;++i)if(host.entities[i].object_id==v.target
        &&host.entities[i].generation!=v.target_generation)return;
    Proxy* px=nullptr;for(auto& p:proxies)if(ours(p)&&p.id==v.target&&p.generation==v.target_generation){px=&p;break;}
    if(!px){for(auto& o:owned)if(o.ent&&o.id==v.target&&o.generation==v.target_generation){applyOut(v,c,o.ent);return;}
        if(KJA_NpcClaims(v.target)){applyOut(v,c,nullptr);return;}}  // owned body already released (death)
    if(!px&&!(v.flags&KJA_CB_VF_KILLED))return;
    auto& ps=pl->client->ps;
    const bool same=!c.thrown&&c.key.token==attackToken&&ps.weapon==WP_SABER
        &&ps.saberMove==c.move&&ps.saberBlocked==BLOCKED_NONE;
    const auto p=kja_cb02::present(v,int(c.kind),c.hitLoc,ps.saberMove,c.power,same,level.time-c.time,
        std::max(0,std::min(1000,grace->integer)),std::max(1,knockMargin->integer),missGlance->integer!=0);
    if(px&&px->ent->client&&!(v.flags&KJA_CB_VF_KILLED)){
        auto* e=px->ent;auto& dp=e->client->ps;
        if(p.parry){int blocked;auto move=parryFor(e,c.point,blocked);if(p.knock)move=PM_KnockawayForParry(blocked);
            dp.saberMove=move;dp.saberBlocking=saberMoveData[move].blocking;dp.saberBlocked=BLOCKED_NONE;
            NPC_SetAnim(e,SETANIM_TORSO,saberMoveData[move].animToUse,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
            dp.weaponTime=dp.torsoAnimTimer;
        }else if(p.flinch){NPC_SetAnim(e,SETANIM_TORSO,v.result==2?BOTH_PAIN2:BOTH_PAIN1,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
            dp.saberMove=LS_READY;dp.saberBlocking=BLK_NO;dp.saberBlocked=BLOCKED_NONE;dp.weaponTime=dp.torsoAnimTimer;}
    }
    if(p.blocked!=BLOCKED_NONE){ps.saberBounceMove=p.move;ps.saberBlocked=p.blocked;ps.saberEventFlags|=SEF_BLOCKED;}
    // Never play a saber impact for a blaster, fist or solid blade verdict.
    soundSequence=v.event_sequence;
    if(p.sound==kja_cb02::Hit){if(!kja_slice::native_contact(v.reserved&0x7fffffffu)&&!kja_slice::sound(v.reserved&0x7fffffffu))WP_SaberHitSound(pl,c.saber,c.blade);}
    else if(p.sound==kja_cb02::Block)WP_SaberBlockSound(pl,px?px->ent:nullptr,c.saber,c.blade);
    soundSequence=0;
    if(debug->integer)gi.Printf("CB02 verdict seq=%u result=%u age=%d blocked=%d move=%d anim=%d proxy_anim=%d sound=%d lost=%u\n",
        v.event_sequence,unsigned(v.result),level.time-c.time,p.blocked,p.move,
        p.move!=LS_NONE?saberMoveData[p.move].animToUse:-1,px&&px->ent->client?px->ent->client->ps.torsoAnim:-1,int(p.sound),verdictCursor.lost);
}
// PAIN01 (director 2026-10-04: the player's hurt animation "stops all other animations" during locomotion and saber
// use). Every K2 HP loss used to force BOTH_PAIN1 onto the torso with OVERRIDE|HOLD, which cut any swing, parry,
// bounce, kick, throw pose or force cast in half and restarted on every hit. Mirrors JKA PlayerPain (g_combat.cpp),
// made stricter: grunt once per debounce window; flinch only while the body is free; torso only; short; input wins.
constexpr int kPainInput=BUTTON_ATTACK|BUTTON_ALT_ATTACK|BUTTON_USE_FORCE|BUTTON_FORCEGRIP|BUTTON_FORCE_LIGHTNING
    |BUTTON_FORCE_DRAIN;
bool painInput(const usercmd_t& u){return (u.buttons&kPainInput)!=0||u.upmove>0;}
const char* painBusy(gentity_t* pl){auto& ps=pl->client->ps;
    if(ps.weaponTime>0)return "weapon_time";   // swing, transition, bounce, shot or cast still running
    if(ps.torsoAnimTimer>0)return "torso_held"; // any held torso clip: draw/putaway, force, taunt, an earlier flinch
    if(ps.saberMove!=LS_READY&&ps.saberMove!=LS_NONE)return "saber_move"; // JKA resets it to LS_READY; we never do
    if(ps.saberBlocked!=BLOCKED_NONE)return "blocking";
    if(ps.saberInFlight)return "saber_thrown";
    if(ps.forcePowersActive&((1<<FP_GRIP)|(1<<FP_LIGHTNING)|(1<<FP_DRAIN)))return "force_channel";
    if(PM_InKnockDown(&ps)||PM_InRoll(&ps)||PM_FlippingAnim(ps.legsAnim)||PM_SpinningSaberAnim(ps.legsAnim)
        ||PM_InSpecialJump(ps.legsAnim)||PM_KickingAnim(ps.legsAnim)||PM_InCartwheel(ps.legsAnim))return "body_move";
    if(PM_SaberInSpecialAttack(ps.torsoAnim)||PM_SpinningSaberAnim(ps.torsoAnim)||PM_DodgeAnim(ps.torsoAnim)
        ||PM_ForceAnim(ps.torsoAnim)||PM_InSaberLock(ps.torsoAnim))return "torso_move";
    if(painInput(pl->client->usercmd))return "input"; // the player is acting; never flinch over it
    return nullptr;
}
uint32_t damagerKind(){for(uint32_t i=0;i<host.entity_count;++i)if(host.entities[i].object_id==host.last_damager)
    return kja_cb::kind(host.entities[i].weapon_class);return 0;}
void painReact(gentity_t* pl,bool creature=false,int inflicted=0){auto& ps=pl->client->ps;
    const int lost=creature?inflicted:(painHp>=0?painHp-host.player_hp:10);
    if(painNext-level.time>10000)painNext=0; // level.time restarted (map load)
    if(level.time<painNext){
        if(debug->integer)gi.Printf("PAIN01 react=%u lost=%d result=cooldown left=%d\n",host.reaction_sequence,lost,painNext-level.time);
        return;}
    if(painSound->integer)G_AddEvent(pl,EV_PAIN,100);
    const uint32_t kind=creature?KJA_CB_MELEE:damagerKind();const int hold=std::max(0,std::min(900,painMs->integer));
    const char* why=painBusy(pl);
    if(!why&&kind==KJA_CB_BLASTER&&!painRanged->integer)why="ranged"; // JKA: only saber/melee hits flinch the player
    if(!why&&kind!=KJA_CB_MELEE&&painRoll->integer&&Q_irand(0,10)>lost)why="roll"; // JKA melee always flinches
    if(!why&&!hold)why="disabled";
    int anim=-1;
    if(!why){anim=PM_PickAnim(pl,BOTH_PAIN2,BOTH_PAIN3); // JKA: the two pain clips that read with a saber in hand
        NPC_SetAnim(pl,SETANIM_TORSO,anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD); // torso only; legs keep moving
        if(ps.torsoAnim==anim){ps.torsoAnimTimer=std::min(ps.torsoAnimTimer,hold);painUntil=level.time+ps.torsoAnimTimer;}
        else why="refused";}
    painNext=level.time+std::max(std::max(0,painCooldown->integer),why?0:ps.torsoAnimTimer);
    if(debug->integer)gi.Printf("PAIN01 react=%u lost=%d kind=%u result=%s anim=%d hold=%d torso=%d legs=%d move=%d\n",
        host.reaction_sequence,lost,kind,why?why:"flinch",anim,why?0:ps.torsoAnimTimer,ps.torsoAnim,ps.legsAnim,ps.saberMove);
}
// Input always wins: a playing flinch hands the torso back at once. The jump-attack test in PM_CheckJump reads
// PM_PainAnim(torsoAnim), so the torso takes the legs' clip and pmove re-picks its own torso clip this frame.
void painRelease(gentity_t* pl,const usercmd_t* current=nullptr){if(!painUntil)return;auto& ps=pl->client->ps;
    if(level.time>=painUntil||!PM_PainAnim(ps.torsoAnim)||ps.torsoAnimTimer<=0){painUntil=0;return;}
    if(!painInput(current?*current:pl->client->usercmd))return;
    ps.torsoAnimTimer=0;NPC_SetAnim(pl,SETANIM_TORSO,ps.legsAnim,SETANIM_FLAG_OVERRIDE);painUntil=0;
    if(debug->integer)gi.Printf("PAIN01 release=input legs=%d torso=%d\n",ps.legsAnim,ps.torsoAnim);
}
gentity_t* spawn(const kja_cb_entity& e){
    gentity_t* ent=G_Spawn();if(!ent)return nullptr;
    vec3_t origin={e.feet.x*metres,e.feet.y*metres,e.feet.z*metres+24};
    G_SetOrigin(ent,origin);
    if(e.flags&(KJA_CB_SABER_DEFENDER|4)){
        ent->NPC_type=G_NewString((e.flags&KJA_CB_SABER_DEFENDER)?"reborn":"stormtrooper");ent->count=1;ent->wait=500;
        ent->s.angles[YAW]=e.yaw*180.f/float(M_PI);
        NPC_PrecacheByClassName(ent->NPC_type);
        ent=NPC_Spawn_Do(ent,qtrue);if(!ent)return nullptr;
        if(!ent->client){G_FreeEntity(ent);return nullptr;}
        ent->enemy=&g_entities[0];
        if(e.flags&KJA_CB_SABER_DEFENDER){
        // NPC AI normally ignites and readies this saber. Locomotion/AI is not
        // run for a K2-owned body, so initialize only its native defense state.
        ent->client->ps.SaberActivate();
        ent->client->ps.saberMove=LS_READY;
        ent->client->ps.saberBlocking=BLK_WIDE;
        ent->client->ps.weaponTime=0;
        NPC_SetAnim(ent,SETANIM_BOTH,BOTH_SABERFAST_STANCE,SETANIM_FLAG_OVERRIDE);
        }
    }
    ent->classname="kja_cb01_proxy";ent->takedamage=qtrue;
    ent->health=10000;ent->contents=CONTENTS_BODY;ent->clipmask=MASK_NPCSOLID;
    ent->e_ThinkFunc=thinkF_NULL;ent->e_PainFunc=painF_NULL;ent->e_DieFunc=dieF_NULL;
    ent->flags&=~FL_NOTARGET;
    return ent;
}
}
#include "kja_blasters_impl_BLASTER01_v001.inl"
#include "kja_heat_npc_NPCHEAT01_v001.inl" // JA005: NPC-only heat closure (KJA_HeatNpcGate/Shot) beside the current player heat
// Called after command routing and hold masks, before this command's Pmove.
void KJA_CombatInput(gentity_t* ent,const usercmd_t* cmd){
    if(ent&&ent->s.number==0)KJA_KungFuPairFrame(false);
    if(combat02_flags.input_release&&active&&ent&&ent->client&&cmd)painRelease(ent,cmd);
}
// Body impact presentation follows K2's verdict. A beam must obey the same
// player-body ownership rule as a bolt; world impacts still belong to VFX.
bool KJA_CombatFeedbackOwnsImpact(gentity_t* target){
    return combat02_flags.body_impact_audio&&active&&target&&
        (target->s.number==0||KJA_CombatProxy(target)||KJA_NpcBody(target));
}
bool KJA_CombatProxy(gentity_t* ent){return lookup(ent)!=nullptr;}

gentity_t* KJA_CastVisNativeProxy(uint32_t area, uint32_t actor, uint32_t host_epoch,
                                uint32_t target, uint32_t generation) {
    if (!active || host.area_id != area || host.player_id != actor || host.host_epoch != host_epoch ||
        !kja_cb::fresh(host.qpc,kja_cb::now(),kja_cb::frequency()) || KJA_NpcClaims(target)) return nullptr;
    for (const auto& p : proxies)
        if (p.id == target && p.generation == generation && ours(p) && (p.ent->contents & CONTENTS_BODY))
            return p.ent;
    return nullptr;
}
bool KJA_RancorHeld(const gentity_t*); // existing capture owner
bool KJA_CombatPlayerDead(){return playerDead;}
// Called only for a fresh, matching, positive-damage creature receipt. PAIN01 owns debounce and release.
void KJA_CombatCreatureHurt(uint32_t player,int damage){
    if(!active||playerDead||!creatureHurt||!creatureHurt->integer||player!=host.player_id||damage<=0||host.player_hp<=0)return;
    auto* pl=&g_entities[0];if(!pl->inuse||!pl->client||KJA_NpcHeld(pl)||KJA_RancorHeld(pl))return;
    painReact(pl,true,damage);
    if(debug->integer)gi.Printf("HITFX01 JA hurt player=%08x damage=%d route=PAIN01\n",player,damage);
}
static void aj308Close();
void KJA_CombatClose(){aj308Close();KJA_KungFuPairFrame(true);orbitWas=false;KJA_BlasterChargeCancel();KJA_GunplayCloseFeedback();blasterMap.close();blasterState={};fireContext=false;beamShot={};for(auto& s:rangedShots)s={};clearPending();verdictCursor={};lastAnim=-1;lastTimer=0;lastLevelTime=-1;painUntil=painNext=0;painHp=-1;active=playerDead=false;for(auto& p:proxies)remove(p);combat.close();out={};epoch=0;
    for(auto& o:owned)o={};kickToken=1;kickAnim=-1;kickingWas=false;lastKick={};seenEpoch=0;} // ENEMY01
void KJA_CombatFrame(const kja_k2_block& input,float scale){
    configure();metres=scale;
    KJA_NpcModesFrame();
    if(g_entities[0].client)KJA_BlasterHeatFrame(&g_entities[0]);   // MODES02: HEAT01 JA half (cooling, lockout, status block)
    playerDead=false;
    sampleAjSwing(KJA_Aj328Fighter(),KJA_Aj328Ticket());
    refreshOwned(); // ENEMY01: owned NPC records follow the NPC module (it ran first this frame)
    if(!combat.open()){KJA_KungFuPairFrame(true);KJA_BlasterChargeCancel();active=false;seenEpoch=0;for(auto& p:proxies)remove(p);return;}
    if(!out.producer_session){out.producer_session=uint32_t(kja_cb::now())^GetCurrentProcessId();if(!out.producer_session)out.producer_session=1;}
    kja_cb_k2 next{};kja_loadout load{};kja_get_loadout(&input,&load);
    const bool got=kja_cb::read(combat.data->k2,next)&&kja_cb::fresh(next.qpc,kja_cb::now(),kja_cb::frequency());
    seenEpoch=got?next.host_epoch:0; // ENEMY01: the npc block is used only with this host_epoch (also while paused)
    active=got
        &&kja::live(input)&&input.combat_mode==KJA_COMBAT_ACTION&&next.combat_mode==KJA_COMBAT_ACTION
        &&(next.flags&KJA_CB_ENABLED)&&next.entity_count<=KJA_CB_ENTITIES&&next.host_epoch
        &&kja_valid_loadout(&load)&&load.player_id==next.player_id;
    playerDead=active&&next.player_hp<=0;active=active&&!playerDead;
    if(!active){KJA_KungFuPairFrame(true);orbitWas=false;KJA_BlasterChargeCancel();clearPending();for(auto& p:proxies)remove(p);out.proxy_count=0;publish();return;}
    host=next;gear=load;
    KJA_KungFuPairFrame(false);
    blasterFrame();
    KJA_DuelFxFrame();
    if(verdictCursor.sync(host))clearPending();
    if(epoch!=host.host_epoch){orbitWas=false;for(auto& p:proxies)remove(p);epoch=host.host_epoch;react=host.reaction_sequence;}
    if(g_entities[0].client){auto& ps=g_entities[0].client->ps;
        if(ps.torsoAnim!=lastAnim||ps.torsoAnimTimer>lastTimer){if(++attackToken==0)++attackToken;}
        const bool orbit=orbitNow(&g_entities[0]);
        if(orbit&&(!orbitWas||ps.torsoAnimTimer>lastTimer))gi.Printf("ORBIT01 start token=%u move=LS_DUAL_SPIN_PROTECT anim=BOTH_A6_SABERPROTECT ms=%d force=%d\n",attackToken,ps.torsoAnimTimer,ps.forcePower);
        orbitWas=orbit;
        lastAnim=ps.torsoAnim;lastTimer=ps.torsoAnimTimer;
        refreshKick(ps,kickToken,kickingWas,kickAnim); // ENEMY01: one kick contact per kick per target
        // HP is diagnostic only in JA. Native K2 death disables Action above.
        g_entities[0].health=ps.stats[STAT_HEALTH]=10000;
        // PAIN01: never OVERRIDE|HOLD over a busy body; see painReact.
        painRelease(&g_entities[0]);
        if(react!=host.reaction_sequence){react=host.reaction_sequence;painReact(&g_entities[0]);}
        painHp=host.player_hp;
    }
    for(auto& p:proxies){bool keep=false;
        for(uint32_t i=0;i<host.entity_count;++i){const auto& e=host.entities[i];
            if(kja_cb::valid(e)&&p.id==e.object_id&&p.generation==e.generation&&p.flags==e.flags&&p.weapon==e.weapon_class)keep=true;}
        if(!keep||KJA_NpcClaims(p.id))remove(p); // ENEMY01: never a kinematic proxy for an owned id
    }
    out.proxy_count=0;
    for(uint32_t i=0;i<host.entity_count;++i){const auto& e=host.entities[i];if(!kja_cb::valid(e)||(e.flags&kja_companion::Party)||e.object_id==host.player_id||KJA_NpcClaims(e.object_id))continue;
        Proxy* p=nullptr;
        for(auto& v:proxies)if(ours(v)&&v.id==e.object_id&&v.generation==e.generation){p=&v;break;}
        if(!p){for(auto& v:proxies)if(!ours(v)){p=&v;break;}}
        if(!p)break;
        if(!ours(*p)){*p={};p->ent=spawn(e);if(!p->ent)continue;p->id=e.object_id;p->generation=e.generation;p->flags=e.flags;p->weapon=e.weapon_class;}
        auto* ent=p->ent;gi.unlinkentity(ent);
        const auto box=kja_hb::bounds(e.radius,e.height,scale,ent->client!=nullptr);
        vec3_t pos={e.feet.x*scale,e.feet.y*scale,e.feet.z*scale+box.offset};
        G_SetOrigin(ent,pos);VectorClear(ent->s.pos.trDelta);ent->s.angles[YAW]=e.yaw*180.f/float(M_PI);
        VectorSet(ent->mins,-box.radius,-box.radius,-box.offset);
        VectorSet(ent->maxs,box.radius,box.radius,box.height-box.offset);
        if(ent->client)VectorSet(ent->s.modelScale,box.xy_scale,box.xy_scale,box.z_scale);
        if(ent->client){auto& ps=ent->client->ps;VectorCopy(pos,ps.origin);VectorClear(ps.velocity);
            vec3_t angles={0,e.yaw*180.f/float(M_PI),0};SetClientViewAngle(ent,angles);
            ps.legsYaw=angles[YAW];ps.stats[STAT_HEALTH]=10000;
            if(lastLevelTime!=level.time){usercmd_t cmd{};cmd.serverTime=level.time;
                ps.torsoAnimTimer=std::max(0,ps.torsoAnimTimer-(level.time-level.previousTime));
                ps.legsAnimTimer=std::max(0,ps.legsAnimTimer-(level.time-level.previousTime));
                ps.weaponTime=std::max(0,ps.weaponTime-(level.time-level.previousTime));
                if((e.flags&KJA_CB_SABER_DEFENDER)&&ps.weaponTime==0&&ps.torsoAnimTimer==0){ps.saberMove=LS_READY;ps.saberBlocking=BLK_WIDE;ps.saberBlocked=BLOCKED_NONE;
                    NPC_SetAnim(ent,SETANIM_TORSO,BOTH_SABERFAST_STANCE,SETANIM_FLAG_OVERRIDE);}
                WP_SaberUpdate(ent,&cmd);}
            // CB02: K2 is the only outcome authority. Proxy blades are posed
            // but never collidable (including the spawn frame and repeated reads).
            const int saber=ps.saberEntityNum;
            if(saber>0&&saber<ENTITYNUM_WORLD&&g_entities[saber].inuse&&g_entities[saber].owner==ent){
                g_entities[saber].contents=0;gi.linkentity(&g_entities[saber]);}
            PlayerStateToEntityState(&ps,&ent->s);
        }
        ent->health=10000;gi.linkentity(ent);++out.proxy_count;
        if(testMode){
            auto* probe=gi.cvar("kja_hb_probe","0",0);
            if(probe->integer){
                trace_t shot{},above{},move{};vec3_t from,to;
                const float z=e.feet.z*scale;
                VectorSet(from,pos[0]-box.radius-64,pos[1],z+box.height*.5f);
                VectorSet(to,pos[0]+box.radius+64,pos[1],from[2]);
                gi.trace(&shot,from,nullptr,nullptr,to,0,MASK_SHOT,G2_COLLIDE,10);
                from[2]=to[2]=z+box.height+8;
                gi.trace(&above,from,nullptr,nullptr,to,0,MASK_SHOT,G2_COLLIDE,10);
                const float mover=15.f,d=(box.radius+mover)/sqrtf(2.f)+.5f;
                VectorSet(from,pos[0]+d,pos[1]+d,z+25);
                vec3_t lo={-mover,-mover,-24},hi={mover,mover,40};
                gi.trace(&move,from,lo,hi,from,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
                gi.Printf("HB01 probe=%d row=%u r=%.4f h=%.4f feet=%.4f top=%.4f g2=%d hit=%d above=%d allsolid=%d startsolid=%d\n",
                    probe->integer,e.reserved,e.radius,e.height,ent->absmin[2]+1,ent->absmax[2]-1,
                    ent->client!=nullptr,shot.entityNum==ent->s.number,above.entityNum==ent->s.number,move.allsolid,move.startsolid);
                gi.cvar_set("kja_hb_probe","0");
            }
        }
    }
    lastLevelTime=level.time;
    kja_cb_verdict verdict{};KJA_DuelFxHeldFlush();
    while(verdictCursor.next(host,out.producer_session,verdict)){
        const auto& contact=pending[(verdict.event_sequence-1)%KJA_CB_EVENTS];
        const bool kungfu=contact.key.sequence==verdict.event_sequence&&contact.key.session==verdict.producer_session&&
            (contact.kungfuGrab!=2||contact.kungfuKick||contact.martial294Grab);
        if(kungfu||!KJA_DuelFxHoldVerdict(verdict))applyVerdict(verdict);
    }
    KJA_DuelFxHeldFlush(); // DUEL13N2: held fighter hits are presented in order as soon as the exchange released
    out.verdict_seen=verdictCursor.seen;publish();
}
// The CB02 contact classifier, shared by kinematic proxies and (ENEMY01) owned NPCs as defenders.
extern bool KJA_OriginalSaberThrow();
static void contact(Proxy& p,gentity_t* attacker,const vec3_t point,int mod,int hitLoc,int hand,gentity_t* missile,int blade,bool ownedTarget){
    if(KJA_OriginalSaberThrow()&&mod==MOD_SABER&&attacker&&attacker->client&&attacker->client->ps.saberInFlight)return; // stale JA flight cannot add a CB01 hit
    (void)ownedTarget; // M1FIX B4 (Claude 2026-10-05): owned NPCs propose cuts like proxies; K2's DISM01 Gate still decides
    if(mod==MOD_SABER&&attacker&&attacker->client&&attacker->client->ps.saberInFlight){
        const int saber=attacker->client->ps.saberEntityNum;
        if(saber>0&&saber<ENTITYNUM_WORLD&&g_entities[saber].inuse&&g_entities[saber].owner==attacker){
            const auto& shot=shots[saber];if(shot.epoch&&shot.epoch==host.host_epoch)
                emit(p,attacker,point,hitLoc,0,KJA_CB_CONTACT,&shot,blade);
        }
    } else if((mod==MOD_SABER||mod==MOD_MELEE)&&attacker&&attacker->client&&attacker->s.number==0
        &&kickAnimOf(attacker->client->ps))emitKick(p,attacker,point,hitLoc); // ENEMY01: kicks are MELEE hand=2
    else if(mod==MOD_SABER||mod==MOD_MELEE)emit(p,attacker,point,hitLoc,hand,KJA_CB_CONTACT,nullptr,blade);
    else if(mod==MOD_BRYAR||mod==MOD_BRYAR_ALT||mod==MOD_BLASTER||mod==MOD_BLASTER_ALT||mod==MOD_REPEATER){
        if(missile&&missile->s.number>0&&missile->s.number<MAX_GENTITIES){const auto& shot=shots[missile->s.number];
            if(shot.epoch&&shot.time==missile->s.pos.trTime)emit(p,attacker,point,hitLoc,0,KJA_CB_CONTACT,&shot,blade);}
    }
}
bool KJA_CompIdentity(gentity_t* e,uint32_t& id,uint32_t& gen){
    if(!e||!e->inuse)return false;if(e->s.number==0){id=host.player_id;gen=0;return active;}
    auto* p=lookupOwned(e);if(!p)p=lookup(e);if(!p)return false;id=p->id;gen=p->generation;return true;
}
bool KJA_DuelNpc13pOpponents(gentity_t*,gentity_t*); // DUELNPC13P: keyed K2 reputation, implemented in the duel include
bool KJA_CompOpponents(gentity_t* a,gentity_t* b){
    if(KJA_Aj328Body(a))return a==KJA_Aj328Fighter() && KJA_Aj328Target(b);
    if(KJA_Aj328Body(b))return b==KJA_Aj328Fighter() && KJA_NpcOwned(a) && KJA_Aj328Target(a);
    uint32_t ai=0,ag=0,bi=0,bg=0;
    return KJA_CompIdentity(a,ai,ag)&&KJA_CompIdentity(b,bi,bg)&&
        (kja_companion::direction(host,ai,bi)!=0||KJA_DuelNpc13pOpponents(a,b));
}
bool KJA_CombatArmedTransformTarget(gentity_t* attacker,gentity_t* target){
    if(!active||!(host.flags&KJA_CB_NATIVE_DAMAGE)||!transformContact||!transformContact->integer||!attacker||!target||
        attacker==target||!attacker->inuse||!attacker->client||attacker->health<=0||
        !target->inuse||!target->client||target->health<=0||KJA_CompAlly(target)||
        !kja_cb::fresh(host.qpc,kja_cb::now(),kja_cb::frequency()))return false;
    kja_npc_attack grant{};
    if(!KJA_NpcAttackInfo(target,grant)||!grant.owner_epoch||!(grant.flags&KJA_NPC_G_TRANSFORM_ONLY)||
        KJA_Cr02Body(grant.slot))return false;
    const auto armed=[](const kja_equipped_weapon& w){
        return w.object_id!=KJA_ITEM_NONE&&(kja_blade_class(w.weapon_class)||kja_cb::kind(w.weapon_class)==KJA_CB_BLASTER);
    };
    if(!armed(grant.right)&&!armed(grant.left))return false;
    const auto* snapshot=kja_npc_core::snapshot_entity(host,grant.id);
    if(!snapshot||snapshot->generation!=grant.generation||!kja_cb::valid(*snapshot)||
        (snapshot->flags&kja_companion::Party))return false;
    uint32_t source=0,generation=0;
    return KJA_CompIdentity(attacker,source,generation)&&
        kja_companion::direction(host,source,grant.id)==1;
}
float KJA_CompAi13oRank(gentity_t*,gentity_t*,float); // COMPAI13O v001 (unit 185, kja_compai13o_COMPAI13O_v001.inl): ally target score
bool KJA_CompAi13oPlayerHp(int& hp,int& max_hp){if(!active)return false;hp=host.player_hp;max_hp=host.player_max_hp;return max_hp>0;} // COMPAI13O: K2 player HP (ally heals)
bool KJA_Mdcomp13s1Pick(gentity_t*,gentity_t*&); // defined globally in NPC unit 185
bool KJA_CompFollow01AutoTarget(gentity_t*, gentity_t*);
gentity_t* KJA_CompEnemyFor(gentity_t* a){
    gentity_t* ordered=nullptr;if(!KJA_Aj328Body(a) && KJA_Mdcomp13s1Pick(a,ordered))return ordered;
    gentity_t* best=nullptr;float dist=1e30f;
    auto consider=[&](gentity_t* b){if(b&&b!=a&&b->inuse&&b->health>0&&KJA_CompOpponents(a,b)&&KJA_StealthAllows(a,b)&&KJA_CompFollow01AutoTarget(a,b)){
        const float d=KJA_CompAi13oRank(a,b,DistanceSquared(a->currentOrigin,b->currentOrigin));if(d<dist){dist=d;best=b;}}}; // COMPAI13O: allies score, others keep distance
    consider(KJA_Aj328Fighter());consider(&g_entities[0]);for(auto& p:owned)consider(p.ent);for(auto& p:proxies)if(ours(p))consider(p.ent);return best;
}

extern qboolean PM_LockedAnim(int);
extern qboolean PM_InOnGroundAnim(playerState_t*);
bool KJA_KungFuTarget(gentity_t* a,gentity_t* b) {
    if(!active||!(host.flags&KJA_CB_NATIVE_DAMAGE)||!a||!b||!b->inuse||!b->client||b->health<=0||a==b||
       !KJA_CompOpponents(a,b)) return false;
    const auto* p=lookupOwned(b);
    return p&&p->slot>=0&&!KJA_Cr02Body(p->slot);
}
// The stock trace chooses the target. Only a fresh, owned unarmed humanoid pair can queue one K2 contact.
bool KJA_KungFuGrabTarget(gentity_t* a,gentity_t* b) {
    if(!KJA_KungFuTarget(a,b)||!a->client||
       KJA_KungFuTier(a)<2||a->client->ps.weapon!=WP_MELEE||
       a->client->ps.torsoAnim!=BOTH_KYLE_GRAB||!G_StandardHumanoid(b)||
       KJA_NpcHeld(b)||KJA_NpcFrozen(b)||KJA_StunBlock13O(b)||
       !KJA_CompOpponents(a,b)) return false;
    const auto* target=lookupOwned(b);
    kja_npc_attack victim{};
    if(!target||target->slot<0||KJA_Cr02Body(target->slot)||!KJA_NpcAttackInfo(b,victim)||
       !kja_enemy03::empty(victim.right)||!kja_enemy03::empty(victim.left))return false;
    const auto& p=b->client->ps;
    return kja_enemy03::empty(gear.right)&&kja_enemy03::empty(gear.left)&&
        (p.weapon==WP_MELEE||p.weapon==WP_NONE)&&
        p.groundEntityNum!=ENTITYNUM_NONE&&p.saberLockTime<=level.time&&!p.saberInFlight&&
        !PM_LockedAnim(p.torsoAnim)&&!PM_LockedAnim(p.legsAnim)&&!PM_InOnGroundAnim(&b->client->ps)&&
        std::abs(a->currentOrigin[2]-b->currentOrigin[2])<=8.f&&
        DistanceSquared(a->currentOrigin,b->currentOrigin)<=64.f*64.f;
}
void KJA_KungFuKickStart(gentity_t* a,int duration){
    if(a&&a->inuse)TIMER_Set(a,kungfuKickTimer,duration);
}
bool KJA_KungFuKickMarked(gentity_t* a){
    return a&&a->s.number==0&&!TIMER_Done(a,kungfuKickTimer);
}
bool KJA_KungFuKickContact(gentity_t* a,gentity_t* b,const vec3_t point){
    if(!KJA_KungFuKickMarked(a)||!KJA_KungFuKick(a)||!KJA_KungFuTarget(a,b)||
       !KJA_MDMoveContactAllowed(a,b->s.number)||
       !kja_enemy03::empty(gear.right)||!kja_enemy03::empty(gear.left))return false;
    auto* p=lookupOwned(b);
    refreshKick(a->client->ps,kickToken,kickingWas,kickAnim);
    if(p->kickToken==kickToken)return false;
    const uint32_t before=out.head;
    emit(*p,a,point,HL_NONE,0,KJA_CB_LANDED,nullptr,0,false,2,true);
    if(out.head==before)return false;
    p->kickToken=kickToken;
    return true;
}
// PM_CheckJump calls this once at the accepted take-off. The body trace never queues a fire event.
void KJA_Martial294WallContact(gentity_t* a, gentity_t* b, const float* point) {
    if (!KJA_KungFuKick(a) || KJA_KungFuKickMarked(a) || kungfuPair.a.entity>=0 ||
        !KJA_KungFuTarget(a,b) || !KJA_MDMoveContactAllowed(a,b->s.number) ||
        !kja_enemy03::empty(gear.right) || !kja_enemy03::empty(gear.left) ||
        !TIMER_Done(a,"martial294Wall")) return;
    auto* target = lookupOwned(b);
    const uint32_t before = out.head;
    emit(*target,a,point,HL_NONE,0,KJA_CB_LANDED,nullptr,0,false,2,true);
    if (out.head != before) {
        TIMER_Set(a,"martial294Wall",250);
        KJA_KungFuMove(a,"body_flip",a->client->ps.legsAnim);
    }
}
void KJA_KungFuGrabStart(gentity_t* a,int direction){
    // A stock PM_TryGrab started this reach. Do not inherit any earlier pair.
    kungfuRelease(false);
    kungfuPair.player=gear.player_id;kungfuPair.revision=gear.revision;
    kungfuPair.epoch=host.host_epoch;kungfuPair.session=out.producer_session;
    kungfuPair.started=level.time;kungfuPair.playerHp=host.player_hp;kungfuPair.direction=direction<0?-1:direction>0?1:0;
    kungfuPair.a=kungfuTakePose(a,BOTH_KYLE_GRAB,a->client->ps.torsoAnimTimer,
        kungfuAttackerTimer,false,true,false);
}
bool KJA_KungFuGrabReaching(gentity_t* a){
    return a&&a->s.number==0&&kungfuPair.a.entity==0&&kungfuPair.b.entity<0;
}
bool KJA_KungFuGrabVictim(const gentity_t* e){
    return e&&kungfuOwnsPose(const_cast<gentity_t*>(e),kungfuPair.b,kungfuVictimTimer);
}
void KJA_KungFuGrabTail(gentity_t* b,int anim){
    if(!KJA_KungFuGrabVictim(b)||b->client->ps.legsAnim!=anim||b->client->ps.torsoAnim!=anim||
       (anim==BOTH_PLAYER_PA_3_FLY&&kungfuPair.b.anim!=BOTH_PLAYER_PA_3)||
       (anim==BOTH_KNOCKDOWN2&&kungfuPair.b.anim!=BOTH_PLAYER_PA_1))return;
    const bool push=anim==BOTH_PLAYER_PA_3_FLY;
    kungfuPair.b=kungfuTakePose(b,anim,b->client->ps.legsAnimTimer,kungfuVictimTimer,false,false,push);
    kungfuPair.tail=true;
}
bool KJA_Martial294Target(gentity_t* a,gentity_t* b) {
    if (!a || b!=&g_entities[0] || !b->client || !active || !(host.flags&KJA_CB_NATIVE_DAMAGE) ||
        !KJA_Martial294Contact(a,b,2) || KJA_Unarmed13RTier(a)<2 || !G_StandardHumanoid(b) ||
        a->client->ps.torsoAnim!=BOTH_KYLE_GRAB || a->client->ps.groundEntityNum==ENTITYNUM_NONE ||
        !kja_enemy03::empty(gear.right) || !kja_enemy03::empty(gear.left) || b->health<=1 ||
        host.player_hp<=1 || (b->client->ps.weapon!=WP_MELEE && b->client->ps.weapon!=WP_NONE) ||
        b->client->ps.groundEntityNum==ENTITYNUM_NONE || b->client->ps.saberInFlight ||
        b->client->ps.saberLockTime>level.time || KJA_StunBlock13O(b) ||
        PM_LockedAnim(b->client->ps.torsoAnim) || PM_LockedAnim(b->client->ps.legsAnim) ||
        PM_InOnGroundAnim(&b->client->ps) || PM_InRoll(&b->client->ps) ||
        (b->client->ps.pm_flags&PMF_TIME_KNOCKBACK) || kungfuPair.a.entity>=0 ||
        DistanceSquared(a->currentOrigin,b->currentOrigin)>64.f*64.f ||
        std::abs(a->currentOrigin[2]-b->currentOrigin[2])>8.f) return false;
    trace_t trace;
    gi.trace(&trace,a->currentOrigin,nullptr,nullptr,b->currentOrigin,a->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    return !trace.startsolid && !trace.allsolid && (trace.fraction==1.f || trace.entityNum==b->s.number);
}
void KJA_Martial294KickTrace(gentity_t* a,gentity_t* b,const float* point) {
    if (KJA_Martial294Contact(a,b,1) && kickAnimOf(a->client->ps))
        emitIn(a,point,HL_NONE,0,0,true,b);
}
bool KJA_Martial294Grab(gentity_t* a,gentity_t* b) {
    if (!KJA_Martial294Target(a,b)) return false;
    if (incoming294.event) return incoming294.entity==a->s.number && incoming294.victim.entity<0;
    if (!TIMER_Done(a,"martial294Spent")) return false;
    kja_npc_attack n{};
    if (!KJA_NpcAttackInfo(a,n)) return false;
    const uint32_t before=out.head;
    emitIn(a,b->currentOrigin,HL_CHEST,0,0,false,b,nullptr,true);
    if (out.head==before) return false;
    auto& p=incoming294;
    p.event=out.head; p.session=out.producer_session; p.epoch=host.host_epoch;
    p.player=gear.player_id; p.playerGear=gear.revision;
    p.actor=n.id; p.generation=n.generation; p.owner=n.owner_epoch; p.gear=n.revision;
    p.direction=KJA_Martial294GripDirection(a);
    p.entity=a->s.number; p.actorHp=a->health; p.started=level.time; p.until=level.time+350;
    TIMER_Set(a,"martial294Spent",2000);
    a->client->ps.torsoAnimTimer=a->client->ps.weaponTime=350;
    return true;
}
bool KJA_Martial294Victim(gentity_t* e) {
    return kungfuOwnsPose(e,incoming294.victim,"martial294Victim");
}
// UNARMPAIR356: the two bodies of a running special.
static int unarmPairLost[2]{};
bool KJA_UnarmPairLive(const gentity_t* e){
    if(!e||!kungfuPair.direct||kungfuPair.a.entity<0)return false;
    auto* body=const_cast<gentity_t*>(e);
    return (e->s.number==kungfuPair.a.entity&&kungfuOwnsPose(body,kungfuPair.a,kungfuAttackerTimer))||
        (e->s.number==kungfuPair.b.entity&&kungfuOwnsPose(body,kungfuPair.b,kungfuVictimTimer));
}
// What ends a special early; nullptr = nothing does.
static const char* unarmPairStop(gentity_t* a,gentity_t* b){
    const auto& p=kungfuPair;
    if(!a||!a->client||a->health<=0||host.player_hp<=0)return "player_down";
    if(a->client->ps.weapon!=WP_MELEE)return "weapon_drawn";
    if(!kungfuOwnsPose(a,p.a,kungfuAttackerTimer))return "player_body";
    if(!kungfuOwnsPose(b,p.b,kungfuVictimTimer))return "victim_body";
    const auto* t=lookupOwned(b);
    if(!t||t->id!=p.target||t->generation!=p.generation)return "victim_owner";
    if(b->health<=0||b->client->ps.pm_type==PM_DEAD)return "victim_down";
    if(host.host_epoch!=p.epoch||out.producer_session!=p.session)return "session";
    if(!p.tail&&DistanceSquared(a->currentOrigin,b->currentOrigin)>180.f*180.f)return "apart";
    return nullptr;
}
// Keeps the body in its clip until the clip's end; called before and after the body's own movement. A clip that something replaced
// continues at the frame it would have reached.
void KJA_UnarmPairHold(gentity_t* e){
    if(!KJA_UnarmPairLive(e))return;
    const bool victim=e->s.number==kungfuPair.b.entity;
    const auto& p=victim?kungfuPair.b:kungfuPair.a;
    auto& ps=e->client->ps;const int left=p.end-level.time;
    if(left<=60||(victim&&ps.legsAnimTimer<=100&&ps.legsAnim==p.anim&&left<=160))return; // the stock tail takes over
    if(ps.legsAnim!=p.anim||ps.torsoAnim!=p.anim){
        ++unarmPairLost[victim];
        static int lines=0;if(lines++<60)gi.Printf("UNARMPAIR356 hold %s clip=%d had legs=%d torso=%d timers=%d/%d left=%d\n",victim?"victim":"player",p.anim,ps.legsAnim,ps.torsoAnim,ps.legsAnimTimer,ps.torsoAnimTimer,left);
        ps.legsAnimTimer=ps.torsoAnimTimer=0;
        NPC_SetAnim(e,SETANIM_BOTH,p.anim,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD|SETANIM_FLAG_RESTART,0);
        const auto& clip=level.knownAnimFileSets[e->client->clientInfo.animFileIndex].animations[p.anim];
        if(e->playerModel>=0&&clip.numFrames>1&&clip.frameLerp>0){
            const float at=clip.firstFrame+std::min(float(clip.numFrames-1),std::max(0.f,float(level.time-p.from)/float(clip.frameLerp)));
            for(const int bone:{e->rootBone,e->lowerLumbarBone,e->motionBone})
                if(bone!=-1)gi.G2API_SetBoneAnimIndex(&e->ghoul2[e->playerModel],bone,clip.firstFrame,clip.firstFrame+clip.numFrames,BONE_ANIM_OVERRIDE_FREEZE,50.f/clip.frameLerp,level.time,at,0);
        }
    }
    ps.legsAnimTimer=ps.torsoAnimTimer=left;
    ps.weaponTime=std::max(ps.weaponTime,left);
    ps.pm_time=left;ps.pm_flags|=PMF_TIME_KNOCKBACK;
    ps.saberMove=ps.saberMoveNext=LS_NONE;e->client->fireDelay=0;
    e->painDebounceTime=std::max(e->painDebounceTime,p.end);
    if(!kungfuPair.tail||!victim){ps.velocity[0]=ps.velocity[1]=0;}
}
void KJA_KungFuPairFrame(bool forceRelease){
    incomingFrame294(forceRelease);
    const auto& pair=kungfuPair;
    if(pair.a.entity<0)return;
    auto* a=entityAt(pair.a.entity);
    if(pair.direct){ // UNARMPAIR356: the special has its own rules
        auto* victim=entityAt(pair.b.entity);
        const char* why=forceRelease?"closed":unarmPairStop(a,victim);
        if(!why&&level.time>=pair.a.end&&level.time>=pair.b.end)why="done";
        if(why){
            gi.Printf("UNARMPAIR356 stop reason=%s at_ms=%d direction=%d struck=%d lost=%d/%d player=%d/%d victim=%d/%d\n",why,level.time-pair.started,pair.direction,
                int(pair.struck),unarmPairLost[0],unarmPairLost[1],a?a->client->ps.legsAnim:-1,a?a->client->ps.torsoAnim:-1,victim?victim->client->ps.legsAnim:-1,victim?victim->client->ps.torsoAnim:-1);
            kungfuRelease(false);return;
        }
        if(!pair.struck&&level.time>=pair.hitAt){ // the move's own moment of impact; K2 rolls and owns the damage
            kungfuPair.struck=true;const uint32_t before=out.head;
            emit(*lookupOwned(victim),a,victim->currentOrigin,HL_CHEST,0,KJA_CB_LANDED,nullptr,0,false,pair.direction);
            if(out.head!=before)kungfuPair.sequence=out.head;
        }
        KJA_UnarmPairHold(a);KJA_UnarmPairHold(victim);
        return;
    }
    if(forceRelease||!kungfuScope(a)){kungfuRelease(false);return;}
    kungfuPair.playerHp=host.player_hp;
    if(pair.b.entity<0){
        // Reach owns only the attacker. The stock miss can already have changed its clip.
        if(a->client->ps.torsoAnim!=BOTH_KYLE_GRAB){kungfuRelease(false);return;}
        if(level.time>=pair.a.end)kungfuRelease(true);
        return;
    }
    auto* b=entityAt(pair.b.entity);
    const auto* target=lookupOwned(b);
    kja_npc_attack victim{};
    if(!target||target->id!=pair.target||target->generation!=pair.generation||
       !kungfuOwnsPose(b,pair.b,kungfuVictimTimer)||b->health<=0||(!pair.direct&&b->health<pair.victimHp)||b->client->ps.pm_type==PM_DEAD||
       !KJA_NpcAttackInfo(b,victim)||!kja_enemy03::empty(victim.right)||!kja_enemy03::empty(victim.left)||
       (b->client->ps.weapon!=WP_MELEE&&b->client->ps.weapon!=WP_NONE)||
       b->client->ps.saberInFlight||KJA_NpcHeld(b)||KJA_NpcFrozen(b)||KJA_StunBlock13O(b)||
       !KJA_CompOpponents(a,b)){
        kungfuRelease(false);return;
    }
    if(!pair.tail&&DistanceSquared(a->currentOrigin,b->currentOrigin)>(pair.direct?140.f*140.f:64.f*64.f)){
        kungfuRelease(false);return;
    }
    kungfuPair.victimHp=b->health;
    const bool attackerDone=level.time>=pair.a.end;
    const bool victimDone=level.time>=pair.b.end;
    const bool aHolding=kungfuHolding(a,pair.a), bHolding=kungfuHolding(b,pair.b);
    if((!aHolding&&!attackerDone&&(!bHolding||pair.a.end-level.time>100))||
       (!bHolding&&!victimDone&&(!aHolding||pair.b.end-level.time>100))||
       (attackerDone&&victimDone))kungfuRelease(false);
}
// UNARMPAIR355 (director Nov 29 2026: "It should play the full animation of the enemy and player from JKA for the special moves"): the special
// starts JKA's own two-body move at once (headlock 0, pummel 1, throw -1); no reach that any hit taken would cancel.
bool KJA_UnarmSpecPair(gentity_t* a,gentity_t* b,int direction){
    const auto no=[&](const char* why){static int lines=0;if(lines++<60)gi.Printf("UNARMPAIR355 refused reason=%s\n",why);return false;};
    if(!KJA_KungFuTarget(a,b)||!a->client||!b->client)return no("target");
    if(KJA_KungFuTier(a)<2||!G_StandardHumanoid(b))return no("body");
    if(KJA_NpcHeld(b)||KJA_NpcFrozen(b)||KJA_StunBlock13O(b))return no("victim_busy");
    const auto* target=lookupOwned(b);kja_npc_attack victim{};
    if(!target||target->slot<0||!KJA_NpcAttackInfo(b,victim)||!kja_enemy03::empty(victim.right)||!kja_enemy03::empty(victim.left)||
       !kja_enemy03::empty(gear.right)||!kja_enemy03::empty(gear.left))return no("armed");
    auto& pa=a->client->ps;const auto& pb=b->client->ps;
    if(pa.groundEntityNum==ENTITYNUM_NONE||pb.groundEntityNum==ENTITYNUM_NONE)return no("airborne");
    if(pb.saberLockTime>level.time||pa.saberLockTime>level.time||PM_LockedAnim(pb.torsoAnim)||PM_LockedAnim(pb.legsAnim)||PM_LockedAnim(pa.torsoAnim)||PM_InOnGroundAnim(&b->client->ps))return no("locked");
    if(std::abs(a->currentOrigin[2]-b->currentOrigin[2])>16.f||DistanceSquared(a->currentOrigin,b->currentOrigin)>76.f*76.f)return no("distance");
    const auto mode=direction<0?LOCK_KYLE_GRAB2:direction>0?LOCK_KYLE_GRAB3:LOCK_KYLE_GRAB1;
    const int attack=direction<0?BOTH_KYLE_PA_3:direction>0?BOTH_KYLE_PA_2:BOTH_KYLE_PA_1;
    const int defend=direction<0?BOTH_PLAYER_PA_3:direction>0?BOTH_PLAYER_PA_2:BOTH_PLAYER_PA_1;
    if(!PM_HasAnimation(a,attack)||!PM_HasAnimation(b,defend))return no("animation");
    kungfuRelease(false);
    const int pushBefore=b->forcePushTime;
    pa.weaponTime=0;pa.torsoAnimTimer=pa.legsAnimTimer=0;
    if(!WP_SabersCheckLock2(a,b,mode))return no("lock");
    a->client->fireDelay=b->client->fireDelay=0;unarmPairLost[0]=unarmPairLost[1]=0; // UNARMPAIR356: no punch that was already on its way
    auto& pair=kungfuPair;
    pair.player=gear.player_id;pair.revision=gear.revision;pair.epoch=host.host_epoch;pair.session=out.producer_session;
    pair.started=level.time;pair.playerHp=host.player_hp;pair.direction=direction<0?-1:direction>0?1:0;
    pair.target=target->id;pair.generation=target->generation;pair.direct=true;pair.victimHp=b->health;
    pair.a=kungfuTakePose(a,attack,pa.legsAnimTimer,kungfuAttackerTimer,true,true,false);
    pair.b=kungfuTakePose(b,defend,b->client->ps.legsAnimTimer,kungfuVictimTimer,false,false,b->forcePushTime!=pushBefore);
    pair.hitAt=level.time+std::clamp(pa.legsAnimTimer*45/100,350,1600);
    KJA_UnarmPairHold(a);KJA_UnarmPairHold(b);
    pair.a.pain=a->painDebounceTime;pair.b.pain=b->painDebounceTime;
    KJA_KungFuMove(a,kja_kungfu01::grappleName(direction),attack);
    gi.Printf("UNARMPAIR355 start direction=%d attacker_ms=%d victim_ms=%d hit_ms=%d\n",pair.direction,pa.legsAnimTimer,b->client->ps.legsAnimTimer,pair.hitAt-level.time);
    return true;
}
bool KJA_KungFuGrabContact(gentity_t* a,gentity_t* b){
    if(!KJA_KungFuGrabReaching(a)||!kungfuScope(a)||!KJA_KungFuGrabTarget(a,b)||
       a->client->ps.groundEntityNum==ENTITYNUM_NONE)return false;
    auto& pair=kungfuPair;
    if(pair.sequence)return true; // The pending verdict owns this reach.
    const uint32_t before=out.head;
    auto* target=lookupOwned(b);
    emit(*target,a,b->currentOrigin,HL_CHEST,0,KJA_CB_LANDED,nullptr,0,false,pair.direction);
    if(out.head==before)return false;
    pair.sequence=out.head;pair.target=target->id;pair.generation=target->generation;
    a->client->ps.torsoAnimTimer=350;
    a->client->ps.weaponTime=350;
    a->painDebounceTime=level.time+350;
    pair.a=kungfuTakePose(a,BOTH_KYLE_GRAB,350,kungfuAttackerTimer,false,true,false);
    return true;
}

// Slot 180. A refused private contact is still owned at G_Damage.
extern bool KJA_Aj308Body(const gentity_t*);
extern bool KJA_Aj308Target(gentity_t*,gentity_t*);
namespace {
struct Aj308Shot { gentity_t* entity; int freeTime; };
Aj308Shot aj308Shots[MAX_GENTITIES]{};
bool aj308Tracked(gentity_t* e) {
    if(!e || !e->inuse || e->s.eType!=ET_MISSILE || e->s.number<=0 || e->s.number>=ENTITYNUM_WORLD) return false;
    const auto& s=aj308Shots[e->s.number];
    return s.entity==e && s.freeTime==e->freetime;
}
void aj308Shot(gentity_t* e,gentity_t* owner) {
    if(!e || e->s.number<=0 || e->s.number>=ENTITYNUM_WORLD) return;
    // The creation callback replaces any stamp from the preceding occupant.
    const bool privateSource=KJA_Aj328Body(owner) || KJA_Aj308Body(owner) || aj308Tracked(owner);
    aj308Shots[e->s.number]=privateSource?Aj308Shot{e,e->freetime}:Aj308Shot{};
}
bool aj308Indirect(gentity_t* e) {
    return e && (aj308Tracked(e) || KJA_Aj308Body(e->owner));
}
#include "aj328_contact.inl"
bool aj308Block(gentity_t* defender,gentity_t* attacker,int hand) {
    if(!KJA_Aj308Body(attacker)) return false;
    if(active && host.combat_mode==KJA_COMBAT_ACTION && hand==0 && attacker->client &&
       KJA_Aj308Target(attacker,defender)) {
        const int i=KJA_NpcSlotOf(attacker);
        if(i>=0 && i<int(KJA_NPC_SLOTS) && owned[i].ent==attacker) {
            auto& body=owned[i];
            refreshSwing(body,attacker->client->ps);
            body.inHit[0]=body.inToken;
        }
    }
    return true;
}
bool aj308Damage(gentity_t* target,gentity_t* attacker,const vec3_t point,int damage,int flags,
                 int mod,int hitLoc,int hand,gentity_t* inflictor,int blade) {
    const bool direct=KJA_Aj308Body(attacker);
    if(!direct && !KJA_Aj308Body(inflictor) && !aj308Indirect(attacker) && !aj308Indirect(inflictor)) return false;
    if(direct && (!inflictor || inflictor==attacker) && target && target!=attacker &&
       active && host.combat_mode==KJA_COMBAT_ACTION && damage>0 && !(flags&DAMAGE_NO_DAMAGE) &&
       mod==MOD_SABER && hand==0 && attacker->client && !attacker->client->ps.saberInFlight &&
       !kickAnimOf(attacker->client->ps) && !KJA_NpcHeld(attacker) && KJA_Aj308Target(attacker,target)) {
        emitIn(attacker,point,hitLoc,0,blade,false,target,nullptr,false,true);
    }
    return true;
}
}

static void aj308Close(){for(auto& s:aj308Shots) s={};}
bool KJA_CombatDamage(gentity_t* target,gentity_t* attacker,const vec3_t point,int damage,int flags,int mod,int hitLoc,int hand,gentity_t* missile,int blade){
    if(ajDamage(target,attacker,point,damage,flags,mod,hitLoc,hand,missile,blade))return true;
    if(aj308Damage(target,attacker,point,damage,flags,mod,hitLoc,hand,missile,blade)) return true;
    // Consume stale melee callbacks from an issued command even after the grant/target changes.
    if (attacker && attacker->client && !missile && mod==MOD_MELEE &&
        !TIMER_Done(attacker,"martial294Strike") &&
        (target!=&g_entities[0] || !KJA_Martial294Contact(attacker,target,0))) return true;
    if(target&&attacker&&(KJA_NpcBody(target)||target->s.number==0||lookup(target))
        &&(KJA_NpcBody(attacker)||attacker->s.number==0)&&!KJA_CompOpponents(attacker,target))return true;
    // STUN01: cancel in-flight melee/saber contacts from a disabled actor. Already-fired missiles remain valid.
    if(attacker&&KJA_NpcHeld(attacker)&&!missile&&(mod==MOD_SABER||mod==MOD_MELEE))return true;
    // DUELTRIG13K: actual qualified saber/melee contact, before ordinary pain presentation.
    // Keep all existing damage/contact dispatch below; this only proposes a visual exchange.
    if(damage>0&&!(flags&DAMAGE_NO_DAMAGE)&&(!missile||(mod==MOD_MELEE&&missile==attacker))&&(mod==MOD_SABER||mod==MOD_MELEE)&& // DUELHAND355: a punch names its own attacker as the inflictor
       attacker&&attacker->client&&!attacker->client->ps.saberInFlight&&!kickAnimOf(attacker->client->ps)){
        const vec3_t normal={0,0,1};KJA_DuelFxLiveContactSrc(attacker,target,point,normal,3); // DUEL13M S3
    }
    // Use the current owned slot even if this is its first trace before CB01's next frame.
    if(damage>0&&!(flags&DAMAGE_NO_DAMAGE)&&!missile&&mod==MOD_SABER&&attacker&&attacker->client&&
        !attacker->client->ps.saberInFlight&&!kickAnimOf(attacker->client->ps)&&
        !orbitNow(attacker)&&KJA_CombatArmedTransformTarget(attacker,target)){
        kja_npc_attack grant{};KJA_NpcAttackInfo(target,grant);
        if(auto* body=currentOwned(grant.slot)){
            if(body->transformEpoch!=grant.owner_epoch){
                for(auto& stamp:body->transformSwings)stamp={};
                body->transformEpoch=grant.owner_epoch;
            }
            if(attacker->s.number==0)emit(*body,attacker,point,hitLoc,hand,KJA_CB_CONTACT,nullptr,blade,true);
            else emitIn(attacker,point,hitLoc,hand,blade,false,target,body);
            return true; // one proposal path, including duplicates and full rings
        }
    }
    if(damage>0&&!(flags&DAMAGE_NO_DAMAGE)&&rangedDamage(target,attacker,missile,point,mod,hitLoc))return true;
    Proxy* p=lookup(target);
    // ENEMY01: an owned NPC never takes JA damage (K2 HP is mirrored) and the player never takes an owned NPC's.
    const bool ownedTarget=!p&&target&&KJA_NpcBody(target);
    const bool ownedAttacker=attacker&&attacker!=target&&KJA_NpcBody(attacker);
    const bool playerTarget=target&&target->s.number==0;
    const bool ruled=p||ownedTarget||(playerTarget&&(active||ownedAttacker));
    if(ruled)++traceProxy;else ++traceReal;
    if((playerTarget||ownedTarget||p)&&ownedAttacker){
        if(damage>0&&!(flags&DAMAGE_NO_DAMAGE)&&attacker->client){
            if((mod==MOD_SABER||mod==MOD_MELEE)&&kickAnimOf(attacker->client->ps))emitIn(attacker,point,hitLoc,0,blade,true,target);
            else if(mod==MOD_SABER||(mod==MOD_MELEE&&KJA_NpcBrawler(attacker)))emitIn(attacker,point,hitLoc,hand,blade,false,target);
        } // MOD_FORCE_* and the rest: K2 applies its own Force results natively
        return true;
    }
    if(ownedTarget){
        Proxy* op=lookupOwned(target);
        if(op&&damage>0&&!(flags&DAMAGE_NO_DAMAGE)&&attacker&&attacker->s.number==0)
            contact(*op,attacker,point,mod,hitLoc,hand,missile,blade,true);
        return true;
    }
    if(!p)return ruled; // JA may react, never decides K2 HP/death
    if(damage<=0||(flags&DAMAGE_NO_DAMAGE))return true;
    contact(*p,attacker,point,mod,hitLoc,hand,missile,blade,false);
    return true;
}
void KJA_CombatShot(gentity_t* missile,gentity_t* owner){
    aj308Shot(missile,owner);
    rangedCreated(missile,owner);
    if(missile&&owner&&owner->s.number==0&&fireContext){const unsigned f=beamShot.metadata&255u;const float k=f==kja_blaster::Sniper?1.7f:f==kja_blaster::Power?.85f:1.f;
        if(k!=1.f)VectorScale(missile->s.pos.trDelta,k,missile->s.pos.trDelta);}   // MODES02: sniper bolts fast and flat, power bolts heavy (before the VFX event)
    KJA_VfxCreated(missile);
    if(!missile||missile->s.number<=0||missile->s.number>=MAX_GENTITIES)return;
    auto& s=shots[missile->s.number];s={};
    if(active&&owner&&owner->s.number==0){s.epoch=host.host_epoch;s.time=missile->s.pos.trTime;s.load=gear;}
}
bool KJA_GuardRuntime149Parry(gentity_t* defender,gentity_t* attacker,const vec3_t point,int hand,int blade){
    if(!active||!defender||defender->s.number!=0||!attacker||!attacker->client||
       attacker->client->ps.saberInFlight||!KJA_MdcGuard(defender)||!KJA_CompOpponents(attacker,defender)||
       KJA_NpcHeld(attacker))return false;
    kja_npc_attack grant{};
    if(!KJA_NpcAttackInfo(attacker,grant)||grant.slot<0||grant.slot>=int(KJA_NPC_SLOTS)||owned[grant.slot].ent!=attacker||
       !kja_cb::fresh(host.qpc,kja_cb::now(),kja_cb::frequency()))return false;
    const auto& ps=attacker->client->ps;
    if(!PM_SaberInAttack(ps.saberMove)&&!PM_SaberInSpecialAttack(ps.torsoAnim))return false;
    const vec3_t normal={0,0,1};
    KJA_DuelFxLiveContactSrc(attacker,defender,point,normal,4); // Preserve DUEL13M S4 before rerouting.
    emitIn(attacker,point,HL_NONE,hand,blade,false,defender);
    return true;
}
void KJA_CombatBlock(gentity_t* defender,gentity_t* attacker,const vec3_t point,int hand){
    if(KJA_Aj328Body(attacker)){
        if(attacker==KJA_Aj328Fighter() && !hand && ajSwinging(attacker) && KJA_Aj328Target(defender)){
            sampleAjSwing(attacker,KJA_Aj328Ticket());ajSwing.inHit[0]=ajSwing.inToken;
        }
        return;
    }
    if(KJA_Aj328Body(defender)){
        if(KJA_Aj328Target(attacker))if(auto* p=lookupOwned(attacker)){
            refreshSwing(*p,attacker->client->ps);p->inHit[hand==1]=p->inToken;
        }
        return;
    }
    if(aj308Block(defender,attacker,hand)) return;
    const vec3_t normal={0,0,1};KJA_DuelFxLiveContactSrc(attacker,defender,point,normal,4); // DUELTRIG13K natural parry (DUEL13M S4), no d20/damage added
    if(auto* p=lookup(defender)){emit(*p,attacker,point,HL_NONE,hand,KJA_CB_CONTACT);return;} // classification only; never a JA outcome
    // ENEMY01: a natural JKA block between real bodies is final: telemetry only, no event, no roll. The blocked swing's
    // token is spent for this defender, so a later frame of the same swing cannot become a contact.
    if(!defender||!attacker||!attacker->client)return;
    const int h=hand==1?1:0;
    if(Proxy* o=lookupOwned(defender)){
        if(attacker->s.number==0){o->hitToken[h]=attackToken;KJA_NpcCount(o->slot,KJA_NPC_CNT_NATURAL_BLOCK);
            if(debug->integer)gi.Printf("ENEMY01 natural_block def=npc id=%08x move=%d\n",o->id,attacker->client->ps.saberMove);}
        return;
    }
    if(defender->s.number==0){const int slot=KJA_NpcSlotOf(attacker);
        if(slot>=0&&owned[slot].ent==attacker){Proxy& o=owned[slot];refreshSwing(o,attacker->client->ps);o.inHit[h]=o.inToken;
            KJA_NpcCount(slot,KJA_NPC_CNT_BLOCKED_BY_PLAYER);KJA_NpcCountPlayerBlock();
            if(debug->integer)gi.Printf("ENEMY01 natural_block def=player attacker=%08x move=%d\n",o.id,attacker->client->ps.saberMove);}
    }
}
// ENEMY01 hooks (design 6.3/6.5) and exports for the NPC module.
bool KJA_CombatParryHook(gentity_t* victim,gentity_t* attacker,const vec3_t loc,int saberNum){
    if(lookup(victim)){KJA_CombatBlock(victim,attacker,loc,saberNum);return true;} // CB02 kinematic: K2 decides
    return KJA_SaberNonBlocking(victim)||KJA_StunBlock13O(victim); // held NPC, held or yielding player: the swing continues to the d20 (STUNBLOCK13O: any K2-helpless body)
}
void KJA_SaberBoxGate(gentity_t* self,gentity_t* saberent){if(saberent&&(KJA_SaberNonBlocking(self)||KJA_StunBlock13O(self)))saberent->contents=0;} // STUNBLOCK13O: no blade box while K2 holds it helpless
bool KJA_KickDefer(gentity_t* kicker,gentity_t* victim,const vec3_t dir,float push,int branch){
    if(!kicker||!victim||!kicker->client)return false;
    if(KJA_NpcHeld(kicker))return true; // STUN01: swallowed, never rolled
    if(KJA_MDMoveArmedActive(kicker))return true; // never defer an unrolled JA shove/knockdown
    if(KJA_Unarmed13RTier(kicker)>=0&&(victim->s.number==0||lookup(victim)||KJA_NpcBody(victim)))return true; // K2 unarmed hit/damage; no free JA throw/knockdown
    const bool outgoing=kicker->s.number==0&&(lookup(victim)||KJA_NpcBody(victim));
    const bool incoming=victim->s.number==0&&KJA_NpcBody(kicker);
    if(!outgoing&&!incoming)return false;
    if(lastKick.valid&&lastKick.time==level.time&&lastKick.kicker==kicker->s.number&&lastKick.victim==victim->s.number){
        Pending& q=pending[(lastKick.seq-1)%KJA_CB_EVENTS];
        if(q.key.valid&&q.key.sequence==lastKick.seq&&q.kick){q.deferred=true;VectorCopy(dir,q.kdir);q.kpush=push;q.kbranch=branch;}
        lastKick.valid=false;
    }
    return true; // no throw, knockdown or pain without a K2 hit
}
// CREATUREHULL50: NPC spawn precedes CombatFrame, so read the fresh snapshot.
unsigned KJA_CombatCreatureHull50Cm(uint32_t epoch,uint32_t area,uint32_t player,uint32_t id,uint32_t generation){
    kja_cb_k2 cb{};
    if(!combat.data||!kja_cb::read(combat.data->k2,cb)
        ||!kja_cb::fresh(cb.qpc,kja_cb::now(),kja_cb::frequency())
        ||!epoch||cb.host_epoch!=epoch||cb.area_id!=area||cb.player_id!=player
        ||!(cb.flags&KJA_CB_ENABLED)||cb.entity_count>KJA_CB_ENTITIES)return 0;
    for(uint32_t i=0;i<cb.entity_count;++i){
        const auto& body=cb.entities[i];
        if(body.object_id!=id||body.generation!=generation||!kja_cb::valid(body))continue;
        const unsigned cm=(body.flags>>16u)&0xffu;
        return cm>=15u&&cm<=125u?cm:0u;
    }
    return 0;
}
uint32_t KJA_CombatHostEpoch(){
    // COMP01c: NPC runs before CombatFrame. A cached seenEpoch was one read
    // behind on every resume/switch and could falsely expire live NPC leases.
    kja_cb_k2 current{};
    return combat.data&&kja_cb::read(combat.data->k2,current)
        &&kja_cb::fresh(current.qpc,kja_cb::now(),kja_cb::frequency())?current.host_epoch:0;
}
uint32_t KJA_CombatPlayerId(){return active?host.player_id:0;}
uint32_t KJA_Aj328Session(){return active?out.producer_session:0;}
bool KJA_CombatActive(){return active;}
void KJA_CombatDropProxy(uint32_t id){for(auto& p:proxies)if(ours(p)&&p.id==id)remove(p);}
const char* KJA_CombatPainBusy(gentity_t* pl){return pl&&pl->client?painBusy(pl):"none";}

void KJA_CombatTraceBegin(){traceProxy=traceReal=0;}
bool KJA_CombatTraceProxyOnly(){return traceProxy&&!traceReal;}
void KJA_CombatHitSound(){if(debug&&debug->integer)gi.Printf("CB02 hit_sound verdict_seq=%u proxy=%u real=%u\n",soundSequence,traceProxy,traceReal);}

bool KJA_MeleeCannotDeflect(const gentity_t* e){
    if(KJA_Stasis13KHeld(e))return true; // missile saber gate, including physical melee blades
    if(!e||!e->client)return false;
    if(e->s.number==0)return kja_valid_loadout(&gear)&&kja_enemy03::cannot_deflect(gear.right.weapon_class,gear.left.weapon_class);
    kja_npc_attack a{};if(KJA_NpcAttackInfo(e,a))return kja_enemy03::cannot_deflect(a.right.weapon_class,a.left.weapon_class);
    return false;
}

uint32_t KJA_StealthFlights(uint32_t id,uint32_t gen,uint32_t epoch){
    uint32_t count=0;
    for(int i=1;i<MAX_GENTITIES;++i){const auto& s=rangedShots[i];const auto& e=g_entities[i];
        // Reflection changes credited actor/generation, not the original firing lease.
        // Keep that lease until its bolt/contact drains, including reflected bolts.
        gentity_t* source=nullptr;uint32_t sourceId=0,sourceGen=0;
        if(s.valid&&!s.used&&s.sourceSlot>=0&&s.load.player_id==id&&s.sourceEpoch==epoch
            &&KJA_NpcTargetSlot(s.sourceSlot,source,sourceId,sourceGen)&&sourceId==id&&sourceGen==gen
            &&s.epoch==host.host_epoch&&e.inuse&&e.s.eType==ET_MISSILE&&e.s.pos.trTime==s.birth)++count;
    }
    return count;
}
void KJA_StealthContactFence(uint32_t& session,uint32_t& head){session=out.producer_session;head=out.head;}

#include "kja_npcmodes_impl_NPCMODES01_v001.inl"
#include "kja_forcecatch_sp_v001.inl"
#include "kja_deflect_FOUNDRYAI01_v001.inl" // FOUNDRYAI01: aimed deflection back at the shooter

bool KJA_CombatBrainStrike(gentity_t* npc,uint32_t seq,gentity_t* victim){return emitBrain(npc,seq,victim);}
bool KJA_CombatRangedBash(gentity_t* npc,unsigned seq,gentity_t* victim,const vec3_t point){
    return point && victim && emitBrain(npc,seq,victim,point);
}
bool KJA_CombatDroidClose53(gentity_t* npc,unsigned seq,gentity_t* victim,const vec3_t point){
    return point && victim && emitBrain(npc,seq,victim,point,true);
}

#include "sabervfx_lock_SABERVFX03_v001.inl"
#include <duelfx02_ja_v002.inl> // DUEL13M: admission v002, transport v5 (supersedes duelfx02_ja_v001.inl)
