#define KJA_PATH347_IMPLEMENTATION
#pragma include_alias("kja_companion_COMP01a_v001.h", "protocol/kja_companion_COMP01a_v001.h") // One layered authority
#include "kja_stealth_STEALTH01_v004.h"
// 2.0-only. JA side: owned-NPC follower (design research/wf_v007/ENEMY01_DESIGN_v002.md).
//
//  K2 grants a hostile creature on mapping "Local\KotorJABridge.npc.v2"; this module spawns a stock JKA archetype NPC
//  (RebornFencer, ...) with its own AI for it, keeps it alive on K2's HP (JA damage never kills it), presents K2's effects
//  (knockdown, hold, unexplained HP drops), asks K2 before every Force power and applies Force physics only after K2's
//  reply, enforces the player's K2-derived saber skill, and publishes per-slot status and pose (slots 1..7).
//  Contacts in both directions are routed to K2's d20 by kja_combat_impl_CB01_v001.cpp.
// Versioned successor of kja_npc_ENEMY01_v002.cpp
//  aside); the only change is the kja_npc_debug status/ring throttle in KJA_NpcPublish (kja_npc_logthrottle_LOG08_v001.h).

#include "kja_mapping.h"
#include "protocol/force_power_wire_PUSHDIST13P_v001.h"
#include "../game/g_local.h"
#include "../game/jettravel243_legs_v001.h"
#include "present01_peer_v001.h"
#include "kja_enemykit01_policy_v001.h"
bool KJA_EnemyKitEnabled();
bool KJA_EnemyKitTryForce(gentity_t*,int);
void KJA_EnemyKitEndForce(int);

#include "kja_playfix12v_PLAYFIX12V_v001.h"
#include "../game/g_functions.h"
#include "../game/b_local.h"

extern void G_AddVoiceEvent(gentity_t*, int, int);
bool KJA_RangedAI02KitBusy(gentity_t*);
#include "../game/wp_saber.h"
#include "kja_vfx_VFX01_v001.h"
#include "wristvis233_peer_v001.h"
#include "kja_npc_game_ENEMY01_v002.h"
#include "../../../../protocol/npc_saber_form_v001.h"
#include "npclease141_wire_v001.h"
#include "kja_redflash_REDFLASH01_v001.h"
#include "kja_redflash_host_REDFLASH01_v001.h"
#include "kja_redflash_present_REDFLASH01_v002.h"
#include "kja_jetfall_game_v001.h"
#include "kja_jetfall_state_v001.h"
#include "kja_jetfall_ack_v001.h"
#include "hunteraim03_wire_v001.h"
#include "dual_policy_v001.h"
#include "huntertactics160_policy_v001.h"
#include "boba_combat_v001.h"
#include "hunterav162_wire_v001.h"
extern void Seeker_MaintainHeight();
extern void Seeker_Hunt(qboolean,qboolean);
extern qboolean Boba_Flying(gentity_t*);
extern bool KJA_BobaCameraClear(gentity_t*,const vec3_t,const vec3_t);
#include "kja_calo_wire_v001.h"
#include "../game/bh_visual.hpp"
#include <cmath>
#include <algorithm>
#include "kja_vertical_VERT01_v001.h"
#include "kja_unarmed13r_decl_v002.h"
#include "protocol/kja_unarmed13r_v004.h"
#include "../../../../protocol/kja_lethality_DAMAGE01_v001.h" // Exact existing wire policy required by selected AIDROID02
#include "kja_actor_equipment_COMP01c_v001.h"
#include "kja_npc_win_ENEMY01_v002.h"
#include "kja_npc_logic_ENEMY01_v002.h"
#include "kja_throw_THROWNATIVE_v001.h"
#include "kja_force_map_FP02_v001.h"
#include "kja_stun_body_GRIP01_v002.h"
#include "kja_stasis_body_STASIS13K_v001.h"
#include "kja_stunblock_body_STUNBLOCK13O_v001.h" // Helpless guard per owned slot (KJA_StunBlock13O, KJA_Stasis13KHeld)
#include "kja_grip_GRIP01_v002.h"
#include "kja_grip_owner_CRUSH03_v001.h"
#include "kja_enemy02_ENEMY02_v001.h"
#include "kja_enemy_policy_ENEMYAI07_v001.h"
#include "protocol/kja_droidai13s_DROIDAI13S_v001.h"
#include "kja_companion_COMP01a_v001.h"
#include "kja_tame_TAME01_v001.h"
#include "kja_enemy03_ENEMY03_v001.h"
#include "kja_brain_ENEMYAI05_v002.h" // current brain wire format, strict admission
#include "kja_echani_ECHANI01_v001.h" // (R17 items 13/16): duel stand-down + Echani footwork on melee grants
#include "kja_compfollow_wire_COMPFOLLOW01_v001.h"
#include "kja_follow_FOLLOW02_v001.h" // K2-style follow controller
#include "kja_npc_logthrottle_LOG08_v001.h" // (c008 A6): idle ENEMY01 debug-log throttle

#include "aj328_wire.h"
uint32_t KJA_Aj328Session();
extern gentity_t* NPC_Spawn_Do(gentity_t*, qboolean);
unsigned KJA_CombatCreatureHull50Cm(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
extern void NPC_PrecacheByClassName(const char*);
extern void ChangeWeapon(gentity_t*,int);
extern void WP_RemoveSaber(gentity_t*, int);
extern void WP_ForcePowerStop(gentity_t*, forcePowers_t);
extern qboolean WP_ForcePowerUsable(gentity_t*, forcePowers_t, int);
extern bool KJA_OriginalSaberThrow();
extern void WP_ForceKnockdown(gentity_t*, gentity_t*, qboolean, qboolean, qboolean);
extern void ForceGrip(gentity_t*);
extern void ForceLightning(gentity_t*);
extern void ForceHeal(gentity_t*);
extern void ForceDrain(gentity_t*, qboolean);
bool KJA_RancorCounterAllowed(const gentity_t*);
bool KJA_RancorHeld(const gentity_t*);void KJA_RancorCmd(gentity_t*,usercmd_t*);
bool KJA_GripDrawOrigin(int,const gentity_t*,uint32_t,uint32_t,float*);
void KJA_PublishGripPlacement();
void KJA_GripPlacement(int,const kja_npc_status&,bool,uint32_t,float); // CHOKEKILL13J final placement proof
void KJA_GripCorpseAim(const kja_npc_k2&,uint32_t,bool);
bool KJA_Cr02Body(int slot); void KJA_Cr02Status(int slot, kja_npc_status& st); void KJA_Cr02Frame(bool npcUsable); void KJA_Cr02Close();
void KJA_Cr02Cmd(gentity_t*,usercmd_t*); // TOPSTAB01 command adapter, defined by creature glue below
void KJA_BrainMotionRead();
void KJA_BrainMotionPublish(uint32_t frame,uint64_t qpc);
void KJA_BrainMotionClose();
int32_t KJA_BrainStatusWord(int slot); // Brain state word for K2's clip channel (0 = not a brain)
bool KJA_BrainBodyYaw(int slot, float& yaw_rad); // Brains report their turn-capped yaw
void KJA_BrainReleased(int slot, uint32_t reason); // K2 release (pack morale on a death, coordinator exit)
void KJA_NpcTurretCmd(gentity_t* ent, usercmd_t* cmd); // Stationary ENEMY02 turret controller
uint32_t KJA_Hkai01Pose(int);
bool KJA_Aid02BodyYaw(int slot, float& yaw_rad); // (R17 item 4): deliberate droids report their capped yaw
extern void ForceProtect(gentity_t*);
extern void ForceAbsorb(gentity_t*);
extern void ForceRage(gentity_t*);
extern void ForceSeeing(gentity_t*);
extern qboolean PM_InKnockDown(playerState_t*);
extern qboolean PM_CrouchAnim(int);
extern qboolean PM_SaberInAttack(int);
extern qboolean PM_SaberInSpecialAttack(int);
extern qboolean PM_SaberInParry(int);
extern qboolean PM_KickingAnim(int);
extern qboolean PM_ForceAnim(int);
extern qboolean PM_InRoll(playerState_t*);
extern qboolean PM_RunningAnim(int); // Status loco class / TORSO_BUSY
extern qboolean PM_WalkingAnim(int);
extern qboolean PM_PainAnim(int);
void KJA_EquipmentConfigureBlade(gentity_t*, int, const kja_equipped_weapon&);
// JA steering glue in kja_follow_FOLLOW02_v001.cpp. Think fills the JA half of `in`
// (positions, cvars, taken_mask, now) and returns the kja_follow::Branch; Forget starts the slot's State fresh.
int KJA_Follow02Think(gentity_t* e, int slot, uint32_t id, uint32_t epoch, float metres, kja_follow::In& in,
    const kja_follow::Stats* tmpl);
void KJA_Follow02Forget(int slot);
bool KJA_CompFollow01Enabled();
bool KJA_CompFollow01TrailClear(gentity_t*, float);

static_assert(NUM_FORCE_POWERS == KJA_NPC_FORCE_POWERS, "grant force_level[] must index JA FP_*");
static_assert(int(FP_PUSH) == kja_npc_logic::FpPush && int(FP_SEE) == kja_npc_logic::FpSee, "FP_* order");
static_assert(int(RANK_LT) == 4 && int(RANK_CAPTAIN) == 7, "grant rank uses JA rank_t (ai.h)");

#include "mdrag13s1_ja_v004.inl"
#include "droid_combat_DROIDABIL53_v001.h"
uint32_t KJA_Droid53Status(int);
uint32_t KJA_DroidLive53Status(int);
void KJA_DroidAI53Status(int,kja_npc_status&);
void KJA_PlayerJetForceDrop(struct gentity_s*,const char*); // JETFLIGHT50 link fix: global, defined in kja_game.cpp (was a block-scope extern inside the anonymous namespace)
namespace {
// A tagged bridge grant AND the JA switch are required. Unknown/unarmed/ally grants never enter.
cvar_t* droidai13sCv=nullptr;
const kja_d13::Profile* droid13Profile(const kja_npc_grant& g){
 if(!droidai13sCv)droidai13sCv=gi.cvar("droidai13s","0",CVAR_ARCHIVE);
 return droidai13sCv&&droidai13sCv->integer==1&&kja_e07::machine(g)&&!kja_eai05::stationary(g)&&kja_d13::tagged(g.reserved[2])?kja_d13::profile(kja_d13::code(g.reserved[2])):nullptr;
}
using namespace kja_npc_logic;

int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

cvar_t *dbg = nullptr, *spawnMs = nullptr, *knockThrow = nullptr, *pushKnock = nullptr, *leaseMs = nullptr,
    *refusedMs = nullptr, *cooldownMs = nullptr, *requestMs = nullptr, *staleMs = nullptr, *silentMs = nullptr,
    *jumpOn = nullptr, *jumpXY = nullptr, *jumpUp = nullptr, *jumpDown = nullptr, *jumpMs = nullptr,
    *followMode = nullptr, *followLog = nullptr, *ride02 = nullptr, *unarmed13r = nullptr;
// Npc status bits 10/11 (FOLLOW_PLAN stage 2; B proposed 1<<10), additive in
// protocol/kja_npc_ENEMY01_v002.h.
static_assert(KJA_NPC_S_FOLLOW == (1u << 10) && KJA_NPC_S_TORSO_BUSY == (1u << 11), "FOLLOW02 status bits");
void configure() {
    if (dbg) return;
    // Balance values are data (rule 8). Defaults mirror patches/kja_enemy_ai.ini (design 7.2); kja.cfg may override.
    dbg = gi.cvar("kja_npc_debug", "0", 0);
    unarmed13r = gi.cvar("kja_unarmed13r", "1", CVAR_ARCHIVE);
    gi.Printf("UNARMED13R JA config enabled=%d NPC_only=1 K2_rolls=1 grabs=stock_player_only\n",unarmed13r->integer);
    ride02 = gi.cvar("kja_ride02", "1", CVAR_ARCHIVE);
    gi.Printf("RIDE02 JA config v001 enabled=%d allied_beasts=body_only combat_gate=none party_follow=creature_target camera=mesh_checked\n",ride02?ride02->integer:1);
    spawnMs = gi.cvar("kja_npc_spawn_ms", "2000", CVAR_ARCHIVE); // NPC_Begin telefrag wait
    knockThrow = gi.cvar("kja_npc_k2_knockdown_throw", "150", CVAR_ARCHIVE); // G_Throw when K2 knocks a body down
    pushKnock = gi.cvar("kja_npc_push_knockback", "0 150 250 350", CVAR_ARCHIVE); // by level, cone-miss fallback
    leaseMs = gi.cvar("kja_npc_cast_lease_ms", "800", CVAR_ARCHIVE);
    refusedMs = gi.cvar("kja_npc_force_refused_cooldown_ms", "6000", CVAR_ARCHIVE);
    cooldownMs = gi.cvar("kja_npc_force_cooldown_ms", "2500", CVAR_ARCHIVE);
    requestMs = gi.cvar("kja_npc_force_request_timeout_ms", "7000", CVAR_ARCHIVE); // K2 cast_hard_timeout_ms
    staleMs = gi.cvar("kja_npc_stale_release_ms", "1000", CVAR_ARCHIVE); // Now only K2 fresh-but-unusable
    silentMs = gi.cvar("kja_npc_k2_silent_release_ms", "120000", CVAR_ARCHIVE); // K2 silent cap, 0 = never
    jumpOn = gi.cvar("kja_npc_jump", "1", CVAR_ARCHIVE);
    jumpXY = gi.cvar("kja_npc_jump_max_xy", "360", CVAR_ARCHIVE); // 10 m horizontal reach
    jumpUp = gi.cvar("kja_npc_jump_min_up", "48", CVAR_ARCHIVE); // feet rise that needs a jump;
                                                                            // stock STEER::SafeToGoTo still walks rises |dz|<50
    jumpDown = gi.cvar("kja_npc_jump_min_down", "40", CVAR_ARCHIVE); // feet drop that earns a jump down
    jumpMs = gi.cvar("kja_npc_jump_cooldown_ms", "1200", CVAR_ARCHIVE); // attempt cadence
    // 1 = K2-style trail/slot follow (kja_follow_FOLLOW02_v001.cpp), 0 = stock
    // NPC_BSFollowLeader. The follow log has its own switch so kja_npc_debug can stay 0 (FOLLOW_PLAN C2).
    followMode = gi.cvar("kja_comp_follow_mode", "1", CVAR_ARCHIVE);
    followLog = gi.cvar("kja_comp_follow_log", "1", 0);
}
float pushKnockback(int level) {
    float v[4] = {0, 150, 250, 350};
    if (pushKnock && pushKnock->string) sscanf(pushKnock->string, "%f %f %f %f", &v[0], &v[1], &v[2], &v[3]);
    const float k = v[clampi(level, 0, 3)];
    return std::isfinite(k) && k >= 0 && k <= 2000 ? k : 0.f;
}

bool bendakType(const char* carrier) { return !Q_stricmp(carrier, "br02_bendak"); }
bool caloType(const char* carrier) {
    return bendakType(carrier) || !Q_stricmp(carrier, "calo_hunter01");
}

bool hunterFlight(const struct Slot&);
struct CaloBrain {
    bool compbh50Owned=false, compbh50Flight=false;
    bool compbh50Right=false, compbh50DropContact=false;
    int compbh50Scan=0, compbh51MoveUntil=0, compbh51FireLogAt=0, compbh51SweepUntil=0;
    int compbh51Entity=ENTITYNUM_NONE, compbh51HoverMs=1800, compbh51CloseAttempts=0;
    uint32_t compbh51SweptTarget=0;
    bool compbh51PreferFlight=true, compbh51RightAfterMove=false;
    bool compbh51PreferFlame=false;
    vec3_t compbh51MoveGoal{};
    vec3_t compbh50Landing{};
    hunterav162::Flight avFlight;
    boba162::Combat combat162{};
    unsigned gear162=0;
    bool close162=false;
    uint32_t bobaTarget=0,bobaTargetGen=0;
    int bobaGravity=0;
    movetype_t bobaMoveType=MT_RUNJUMP;
    float bobaRadius=0.f, bobaPeak=0.f;
    int bobaCruise=0, bobaLandedAt=-1000, bobaSampleAt=0;
    int bobaStrafe=0;
    int npcFlightLift50=-1, npcFlightLegs50=-1, npcFlightTorso50=-1;
    bool npcFlightFast50=false;
    bool bobaIgnited=false, bobaTactical=false;
    bool bobaMotor=false,bobaDescending=false,bobaCustomGravity=false;
    uint32_t betaTarget = 0, betaTargetGen = 0, betaOffer = 0;
    int betaOfferAt = 0, betaRearm[4]{};
    const char* wristWait349 = "tell";
    kja_hunteraim::Request hunterRequest{};
    bool hunterEnrolled=false;
    int hunterFire=-1;
    int hunterDeviceUntil=0;
    unsigned hunterNextHand=0,hunterDeviceMask=0;
    int bendakTauntAt = 0;
    kja_calo::Move action = kja_calo::None;
    vec3_t start{}, end{}, stunDir{};
    float rise = 0;
    int duration = 0, tellAt = 0, moveAt = 0, motionAt = 0, nextSpecial = 0, recoverAt = 0;
    int stunNext = 0, stunUntil = 0, target = -1, hpAtTell = 0, burstShots = 0, fireAt = 0;
    uint32_t cue = 0, reposition = 0;
    bool started = false, thrust = false, fireArmed = false;
    kja_calo::Move kitAttack = kja_calo::None;
    uint32_t kitTell = 0, kitImpactAck = 0, kitShots = 0;
    int kitWristPoseUntil=0;
    int kitTellAt = 0, kitRocketAt = 0, kitRocketUntil = 0, kitTrailAt = 0;
    uint32_t kitCatchTarget = 0, kitCatchToken = 0, kitCatchEpoch = 0;
    bool kitCatchRolled = false;
    vec3_t kitAim{}, kitRocket{}, kitDir{};
    kja_calo::HitWindow kitHit{};
    kja_bhfxpull::Contact pull{};
    bool pullLeft = false;
    int pullStepAt = 0, pullDrawAt = 0;
    float pullTravel = 0.f;
    uint32_t kitTargetId=0, kitTargetGen=0;
    uint32_t pulseCue=0;
    int pulseAt=0, pulseLeft=0;
    bool kitLiftShown = false;
};
void caloPublish(int, struct Slot&, uint64_t);
bool hkai01RocketThink(struct Slot&,gentity_t*,bool,bool);
unsigned hkai147Ready(int,const struct Slot&);
bool hkai147WristPose(int,const struct Slot&);
struct Slot {
    CaloBrain calo;
    int bossForceAt=0;
    int testmap02Phase=0;
    kja_jetfall::Flight jetFlight;
    uint32_t state = KJA_NPC_JA_NONE, reason = KJA_NPC_JR_OK;
    uint32_t id = 0, generation = 0, epoch = 0; // echo keys of the grant this slot acts on
    gentity_t* ent = nullptr; int number = -1; gNPC_t* npc = nullptr;
    int spawnLevel = 0; uint64_t spawnQpc = 0;
    unsigned hull50Cm=0; int hull50Retry=0; bool hull50Installed=false;
    kja_npc_grant grant{}; // the grant as last applied
    bool held = false, frozen = false;
    uint32_t lastEffects = 0, effectsSeen = 0, hpDropSeen = 0;
    uint32_t naturalBlocks = 0, blockedByPlayer = 0, contactsOut = 0, forceRequests = 0, kicksOut = 0;
    uint32_t loadoutRevision = 0; kja_equipped_weapon right{}, left{};
    kja_npc_form::Style appliedSaberStyle{};
    unsigned loggedSaberAttackBanks = 0;
    int punchAt=0;
    kja_unarmed13r::Plan294 plan294;
    kja_unarmed13r::Motion martial;int martialMove=-1;bool martialNoFlee=false,originalNoFlee=false;
    // Duel stand-down edge (log once per edge), footwork window after every 2nd strike.
    bool echaniDown=false;int echaniStrikes=0,footFrom=0,footUntil=0,footSign=1;
    int tacticsAt=0,moveUntil=0;vec3_t coverGoal{};bool seekingCover=false;int strafeSign=0;
    int followLogAt=0; // COMP01 follow telemetry cadence
    // Template stats saved at configureOwned (restored on combat handoff), last follow
    // think time (status FOLLOW) and branch (status reserved[2] bits 8-15).
    kja_follow::Stats tpl{}; bool tplValid=false, followStats=false;
    int followAt=-100000; uint32_t followBranch=kja_follow::BRANCH_STOP;
    ForceGate force;
    kja_stun_body::State reaction;
    kja_stasis13k::State stasis;
    bool pushRecorded = false, pushPull = false; vec3_t pushDir{};
    bool poseValid = false; float feet[3]{}; float yaw = 0; uint32_t poseFrame = 0; uint64_t poseQpc = 0;
    int jumpEvalAt = 0, jumpLogAt = 0, jumpBelowSince = 0; uint32_t jumpFails = 0; bool jumpPending = false;
    const char* jumpWhy = nullptr;
};

kja_npc::Mapping npcMap;
kja_npc_k2 k2{};
kja_npc_ja ja{};
kja_npc::ReplyCursor replyCursor;
Slot slots[KJA_NPC_SLOTS];
float metres = KJA_DEFAULT_UNITS_PER_METRE;
bool haveK2 = false, usable = false, loggedDevmap = false, mappingFailed = false;
uint64_t lastUsable = 0, lastPublish = 0, unusableSince = 0; // First fresh-but-unusable K2 frame
uint32_t torn = 0, castDropped = 0, lastFrame = 0, publishes = 0;
kja_log08::Throttle logThrottle;
// KJA_NpcPublish indexes kja_log08::Plan::slot[max_slots] by KJA_NPC_SLOTS.
static_assert(int(KJA_NPC_SLOTS) <= kja_log08::max_slots, "LOG08: raise kja_log08::max_slots with KJA_NPC_SLOTS");
bool playerYield = false, playerHeld = false;
bool k2OwnsPlayer = false; // K2 drives the player (VERT/Classic/dialogue) this frame
kja_stun_body::State playerReaction;
uint32_t playerEffects = 0, playerEffectsSeen = 0, playerEffectsEpoch = 0, playerBlocks = 0, playerEffectsId = 0;
int playerThrownAt = -100000, lastLevelTime = -1;
int appliedDef = -1, appliedOff = -1, appliedSkill = -1;

bool live(const Slot& s) {
    if (!s.ent || s.number <= 0 || s.number >= ENTITYNUM_WORLD || level.time < s.spawnLevel) return false;
    gentity_t* e = &g_entities[s.number];
    return e == s.ent && e->inuse && e->client && e->NPC && e->NPC == s.npc && e->health > 0;
}
bool begun(const Slot& s) {
    return s.ent && s.number > 0 && s.number < ENTITYNUM_WORLD && level.time >= s.spawnLevel
        && &g_entities[s.number] == s.ent && s.ent->inuse && s.ent->client && s.ent->NPC == s.npc;
}
int slotIndex(const gentity_t* ent) {
    if (!ent) return -1;
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i)
        if (slots[i].ent == ent && slots[i].state == KJA_NPC_JA_ACTIVE && live(slots[i])) return i;
    return -1;
}
void bobaStopMotor(Slot&);
void freeBody(Slot& s) {
    bobaStopMotor(s);
    s.jetFlight = {};
    s.stasis.release(begun(s)?s.ent:nullptr,s.id,"body_release");
    KJA_GripForget(int(&s-slots));
    if (begun(s)) {
        gentity_t* e = s.ent; gentity_t* pl = &g_entities[0];
        if (pl->client && pl->client->ps.forceGripEntityNum == s.number) WP_ForcePowerStop(pl, FP_GRIP);
        if (pl->client && pl->client->ps.saberLockEnemy == s.number) {
            pl->client->ps.saberLockTime = 0; pl->client->ps.saberLockEnemy = ENTITYNUM_NONE;
        }
        const int saber = e->client->ps.saberEntityNum;
        if (saber > 0 && saber < ENTITYNUM_WORLD && g_entities[saber].inuse && g_entities[saber].owner == e)
            G_FreeEntity(&g_entities[saber]);
        G_FreeEntity(e);
    }
    s.ent = nullptr; s.number = -1; s.npc = nullptr; s.held = s.frozen = false; s.reaction = {};
    s.force = ForceGate{}; s.pushRecorded = false; s.poseValid = false;
}
void keys(Slot& s, const kja_npc_grant& g) { s.id = g.object_id; s.generation = g.generation; s.epoch = g.owner_epoch; }
void logLine(const char* text) { gi.Printf("%s", text); }

// Spawn and configure (design 6.1) --------------------------------------------------------------------------
// The slot is the lifetime of the installed width. CREATURE02 owns its own body.
bool hull50Active(const Slot& s){
    if(!s.hull50Installed||!live(s)||KJA_Cr02Body(int(&s-slots)))return false;
    const auto* e=s.ent;
    const float r=float(s.hull50Cm)*.01f*metres;
    return (e->contents&CONTENTS_BODY)&&(e->clipmask&CONTENTS_BODY)
        &&e->mins[0]==-r&&e->mins[1]==-r&&e->maxs[0]==r&&e->maxs[1]==r;
}
void hull50Install(Slot& s){
    if(!s.hull50Cm||hull50Active(s)||!live(s)
        ||s.held||s.stasis.active||KJA_Cr02Body(int(&s-slots))||level.time<s.hull50Retry)return;
    auto* e=s.ent;
    if(s.hull50Installed&&(!(e->contents&CONTENTS_BODY)||!(e->clipmask&CONTENTS_BODY)))return;
    const float r=float(s.hull50Cm)*.01f*metres;
    // Keep the existing Z origin, foot plane and crouch/knockdown behavior.
    const vec3_t mins={-r,-r,e->mins[2]},maxs={r,r,e->maxs[2]};
    trace_t at;
    gi.trace(&at,e->currentOrigin,mins,maxs,e->currentOrigin,e->s.number,
        MASK_NPCSOLID|CONTENTS_BODY,G2_NOCOLLIDE,0);
    if(at.startsolid||at.allsolid){
        if(!s.hull50Retry)gi.Printf("CREATUREHULL50 deferred id=%08x gen=%u epoch=%u radius_cm=%u hit=%d\n",
            s.id,s.generation,s.epoch,s.hull50Cm,at.entityNum);
        s.hull50Retry=level.time+250;
        return;
    }
    gi.unlinkentity(e);
    VectorCopy(mins,e->mins);VectorCopy(maxs,e->maxs);
    e->contents|=CONTENTS_BODY;
    e->clipmask|=CONTENTS_BODY;
    gi.linkentity(e);
    if(!s.hull50Installed)gi.Printf("CREATUREHULL50 linked id=%08x gen=%u epoch=%u ent=%d radius_cm=%u units=%.2f contents=0x%x mask=0x%x\n",
        s.id,s.generation,s.epoch,s.number,s.hull50Cm,double(r),unsigned(e->contents),unsigned(e->clipmask));
    s.hull50Installed=true;
}
bool spawn(Slot& s, const kja_npc_grant& g) {
    const vec3_t origin = {g.feet.x * metres, g.feet.y * metres, g.feet.z * metres + 24};
    if (!std::isfinite(origin[0]) || !std::isfinite(origin[1]) || !std::isfinite(origin[2]) || !std::isfinite(g.yaw))
        return false;
    gentity_t* sp = G_Spawn();
    if (!sp) return false;
    char type[KJA_NPC_TYPE_LEN + 1] = {};
    memcpy(type, g.npc_type, KJA_NPC_TYPE_LEN);
    G_SetOrigin(sp, origin);
    VectorCopy(origin, sp->s.origin); // Without it the Reborn spawned at (0,0,0)
    sp->NPC_type = G_NewString(type); sp->count = 1; sp->wait = 500; // CB01 spawner recipe (impl:271-280)
    sp->s.angles[YAW] = g.yaw * 180.f / float(M_PI);
    NPC_PrecacheByClassName(sp->NPC_type);
    gentity_t* e = NPC_Spawn_Do(sp, kja_companion::ally(g)?qfalse:qtrue);
    if (!e) { if (sp->inuse) G_FreeEntity(sp); return false; } // failed paths leave the spawner alive
    if (!e->client || !e->NPC) { G_FreeEntity(e); return false; }
#if defined(KJA_K1_CAMPAIGN)
    char map[MAX_QPATH]{};
    gi.Cvar_VariableStringBuffer("mapname",map,sizeof(map));
    if(!strncmp(map,"kja_k1_",7)&&!e->ghoul2.IsValid()){
        gi.Printf("K1NEWGAME01 proxy refused id=%08x type=%s reason=no_ja_skeleton\n",g.object_id,type);
        G_FreeEntity(e);return false;
    }
#endif
    // Set the team before the first NPC think; templates may default to ENEMY.
    kja_tame::apply_team(e,kja_companion::ally(g),TEAM_PLAYER,TEAM_ENEMY,&g_entities[0]);
    // K2 followers can occupy the same spot during a leader change. Keep
    // stock collision/telefrag protection, but find a nearby supported clear
    // point before NPC_Begin instead of waiting until K2's grant expires.
    if(kja_companion::ally(g)){
        trace_t blocked;
        gi.trace(&blocked,origin,e->mins,e->maxs,origin,e->s.number,MASK_NPCSOLID,G2_NOCOLLIDE,0);
        if(blocked.startsolid||blocked.allsolid){
            const float limit=std::max(0.f,std::min(2.f,gi.cvar("kja_comp_spawn_clearance_m","2",CVAR_ARCHIVE)->value))*metres;
            const float step=std::max(e->maxs[0]-e->mins[0],e->maxs[1]-e->mins[1])+2.f;
            bool placed=false;
            for(float radius=step;radius<=limit&&!placed;radius+=step)for(int n=0;n<8&&!placed;++n){
                const float a=float(n)*float(M_PI)*.25f;
                vec3_t at={origin[0]+std::cos(a)*radius,origin[1]+std::sin(a)*radius,origin[2]+1.f};
                trace_t wall,body,floor;vec3_t down={at[0],at[1],at[2]-4.f};
                gi.trace(&wall,origin,nullptr,nullptr,at,e->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
                gi.trace(&body,at,e->mins,e->maxs,at,e->s.number,MASK_NPCSOLID,G2_NOCOLLIDE,0);
                gi.trace(&floor,at,e->mins,e->maxs,down,e->s.number,MASK_NPCSOLID,G2_NOCOLLIDE,0);
                if(wall.startsolid||wall.allsolid||wall.fraction<1.f||body.startsolid||body.allsolid
                    ||floor.startsolid||floor.allsolid||floor.fraction>=1.f||floor.plane.normal[2]<.7f)continue;
                // An entity is not stable floor for a spawned companion.
                if(floor.entityNum!=ENTITYNUM_WORLD)continue;
                gi.unlinkentity(e);G_SetOrigin(e,floor.endpos);VectorCopy(floor.endpos,e->client->ps.origin);
                VectorCopy(floor.endpos,e->s.origin);gi.linkentity(e);placed=true;
                gi.Printf("COMP01 spawn clearance id=%08x offset_m=%.2f\n",g.object_id,radius/metres);
            }
        }
        // Run the deferred NPC_Begin now (team and clearance are set above, as COMP01c needs).
        // The thinkF_NPC_Begin think never fires while K2 pauses JA's world, so allies sat SPAWNING into ja_timeout/spawn_timeout.
        // A telefrag still re-arms stock NPC_Begin's own 500 ms retry.
        if(e->e_ThinkFunc==thinkF_NPC_Begin){e->e_ThinkFunc=thinkF_NULL;e->nextthink=0;NPC_Begin(e);}
    }
    s.ent = e; s.number = e->s.number; s.npc = e->NPC; s.spawnLevel = level.time; s.spawnQpc = kja_npc::now();
    s.hull50Cm=KJA_CombatCreatureHull50Cm(k2.host_epoch,k2.area_id,k2.player_id,g.object_id,g.generation);
    return true;
}
#include "aj328_fighter.inl"
// Admit only the body of a tamed beast, using the existing strict brain policy after removing the ally bit.
// Do not relax kja_eai05::valid globally: the hostile brain thinker and its damage route must still reject allies.
bool ride02AllyBeast(const kja_npc_grant& g){
    if(!ride02||!ride02->integer||!kja_companion::ally(g)||!kja_eai05::tagged(g)||!kja_eai05::beast_brain(kja_eai05::brain(g)))return false;
    auto policy=g;policy.flags&=~kja_companion::Ally;
    return kja_eai05::valid(policy);
}
bool ride02BodyPolicy(const kja_npc_grant& g){return kja_eai05::valid(g)||ride02AllyBeast(g);}

void configureSabers(Slot& s, const kja_npc_grant& g) {
    if(!kja_actor_equipment::slot_entity(s.number,g,s.id,s.generation,s.epoch)||!begun(s))return;
    gentity_t* e = s.ent; playerState_t& ps = e->client->ps;
    const kja_equipped_weapon& r = g.right.weapon_class == KJA_W_NONE ? g.left : g.right;
    if(kja_enemy02::valid(g)){
        WP_RemoveSaber(e,1);ps.SaberDeactivate();ps.dualSabers=qfalse;
        const auto p=kja_enemy02::profile(g);int w=p.simulation==kja_blaster::Pistol?WP_BLASTER_PISTOL:
            p.simulation==kja_blaster::Rifle?WP_BLASTER:p.simulation==kja_blaster::Repeater?WP_REPEATER:WP_DISRUPTOR;
        using namespace kja_enemy02;
        const unsigned family50=droid_family(g);
        switch(family50){
            case Spyder: case Sentry: case Probe: w=WP_BLASTER; break;
            case War: w=WP_REPEATER; break;
            case Assault: w=WP_FLECHETTE; break;
            case MiningOne: w=WP_DEMP2; break;
            case MiningTwo: w=WP_CONCUSSION; break;
            case Heavy: w=WP_ROCKET_LAUNCHER; break;
        }
        if(family50)gi.Printf("DROIDFX50 weapon id=%08x ep=%u family=%u wp=%d rolls=kotor\n",
            g.object_id,g.owner_epoch,family50,w);
        ps.weapon=w;e->s.weapon=w;ps.stats[STAT_WEAPONS]=(1<<w);
        for(int i=0;i<AMMO_MAX;++i)ps.ammo[i]=999;
        ChangeWeapon(e,w);s.loadoutRevision=g.loadout_revision;s.right=g.right;s.left=g.left;return;
    }
    if(ride02BodyPolicy(g)){ // Allied beast bodies also remain weaponless; CREATURE02 owns their thinker
        ps.SaberDeactivate();WP_RemoveSaber(e,1);WP_RemoveSaber(e,0);ps.dualSabers=qfalse;
        ps.weapon=WP_NONE;e->s.weapon=WP_NONE;ps.stats[STAT_WEAPONS]=0;
        s.loadoutRevision=g.loadout_revision;s.right=g.right;s.left=g.left;return;
    }
    if(kja_enemy03::valid(g)&&kja_enemy03::empty(g.right)){
        ps.SaberDeactivate();WP_RemoveSaber(e,1);WP_RemoveSaber(e,0);ps.dualSabers=qfalse;
        ps.weapon=WP_MELEE;e->s.weapon=WP_MELEE;ps.stats[STAT_WEAPONS]=1<<WP_MELEE;
        ChangeWeapon(e,WP_MELEE);s.loadoutRevision=g.loadout_revision;s.right=g.right;s.left=g.left;return;
    }
    const bool dual = kja_one_hand_blade(g.right.weapon_class) && kja_one_hand_blade(g.left.weapon_class);
    if (kja_blade_class(r.weapon_class)) {
        WP_RemoveSaber(e, 1);
        KJA_EquipmentConfigureBlade(e, 0, r); // sab, colour, length, SFL_NOT_DISARMABLE
        if (dual) KJA_EquipmentConfigureBlade(e, 1, g.left);
        ps.dualSabers = dual ? qtrue : qfalse;
    } else gi.Printf("ENEMY01 slot id=%08x keeps its template saber (grant class %u)\n", g.object_id, r.weapon_class);
    ps.weapon = WP_SABER; e->s.weapon = WP_SABER;
    const int style = clampi(g.saber_style, SS_FAST, SS_STAFF);
    uint32_t known = g.styles_known ? g.styles_known : (1u << style);
    known |= 1u << style;
    ps.saberStylesKnown = int(known); ps.saberAnimLevel = style;
    s.appliedSaberStyle={uint8_t(style),uint8_t(known)};
    s.loggedSaberAttackBanks=0;
    ps.SaberActivate();
    s.loadoutRevision = g.loadout_revision; s.right = g.right; s.left = g.left;
}
void enforceFlags(Slot& s, const kja_npc_grant& g) {
    playerState_t& ps = s.ent->client->ps;
    for (int i = 0; i < (ps.dualSabers ? 2 : 1); ++i) {
        if(kja_enemy03::valid(g)){
            ps.saber[i].saberFlags|=SFL_NOT_THROWABLE|SFL_NOT_ACTIVE_BLOCKING|SFL_NO_FLIPS|SFL_NO_CARTWHEELS
                |SFL_NO_WALL_RUNS|SFL_NO_WALL_FLIPS|SFL_NO_WALL_GRAB;
            ps.saber[i].animSpeedScale=float(kja_enemy03::cadence(g))*.001f;
        }
        ps.saber[i].saberFlags |= SFL_NOT_DISARMABLE; // every disarm site checks it (design 6.6)
        if (g.flags & KJA_NPC_G_KICKS) ps.saber[i].saberFlags &= ~SFL_NO_KICKS;
        else ps.saber[i].saberFlags |= SFL_NO_KICKS;
    }
}
#include "mdcomp13s1_ja_v002.inl"
bool profileForceJump(const kja_npc_grant& g) {
    return (kja_enemy02::valid(g)||kja_enemy03::valid(g))&&g.force_level[FP_LEVITATION]>0
        &&g.force_level[FP_LEVITATION]<=3&&!(g.flags&KJA_NPC_G_TRANSFORM_ONLY)
        &&!ride02BodyPolicy(g)&&!kja_eai05::stationary(g);
}
void updateHostileSaberStyle(Slot& s,const kja_npc_grant& g,playerState_t& ps) {
    if(kja_companion::ally(g)||!kja_npc_form::single(g)||ps.weapon!=WP_SABER||ps.dualSabers)return;
    const int style=clampi(g.saber_style,SS_FAST,SS_STAFF);
    const int known=g.styles_known|(1<<style);
    if(style==s.appliedSaberStyle.level&&known==s.appliedSaberStyle.known)return;
    const bool neutral=(ps.saberMove==LS_READY||ps.saberMove==LS_NONE)
        &&ps.saberBlocked==BLOCKED_NONE&&ps.pm_type==PM_NORMAL&&ps.weaponstate==WEAPON_READY
        &&!s.held&&!s.frozen&&g.state!=KJA_NPC_HOLD&&!PM_InKnockDown(&ps)&&!PM_InRoll(&ps)
        &&!(g.effects&(KJA_NPC_E_KNOCKDOWN|kja_stun::hold_bits));
    if(!kja_form_can_switch(neutral,ps.weaponTime,ps.torsoAnimTimer,ps.saberInFlight,
        ps.saberLockTime>level.time,g.hp>0))return;
    ps.saberAnimLevel=style;
    ps.saberStylesKnown=known;
    s.appliedSaberStyle={uint8_t(style),uint8_t(known)};
    s.loggedSaberAttackBanks=0;
    gi.Printf("NPCFORM222 apply id=%08x gen=%u epoch=%u style=%d known=0x%x move=%d torso=%d\n",
        s.id,s.generation,s.epoch,style,known,ps.saberMove,ps.torsoAnim);
}
void configureOwned(Slot& s, const kja_npc_grant& g, bool first) {
    gentity_t* e = s.ent; gclient_t* cl = e->client; playerState_t& ps = cl->ps;
    if (first) {
        e->NPC->rank = rank_t(clampi(g.rank, RANK_CIVILIAN, RANK_CAPTAIN));
        e->NPC->stats.aggression = clampi(g.aggression, 1, 5);
        e->NPC->stats.evasion = clampi(g.evasion, 1, 5);
        e->NPC->stats.intelligence = clampi(g.intelligence, 1, 5);
        e->NPC->stats.reactions = clampi(g.reactions, 1, 5);
        e->NPC->stats.move = clampi(g.move, 1, 5);
        // FOLLOW02 raises runSpeed for catch-up; keep the template to restore it on
        // combat handoff (nothing here ever reset the movement stats).
        s.tpl.run_speed = float(e->NPC->stats.runSpeed); s.tpl.walk_speed = float(e->NPC->stats.walkSpeed);
        s.tpl.yaw_speed = e->NPC->stats.yawSpeed; s.tplValid = true; s.followStats = false;
        ps.ping = e->NPC->stats.reactions * 50; // mirrors NPC_spawn.cpp NPC_Begin
        configureSabers(s, g);
        e->flags &= ~FL_NOTARGET;
        // Native awareness applies to initial acquisition as well as reacquisition.
        if(!kja_companion::ally(g)&&KJA_StealthAllows(e,&g_entities[0]))G_SetEnemy(e,&g_entities[0]);
        s.lastEffects = g.effects; s.effectsSeen = g.effects_revision; s.hpDropSeen = g.hp_drop_sequence;
    } else if (g.loadout_revision != s.loadoutRevision || memcmp(&g.right, &s.right, sizeof(s.right))
        || memcmp(&g.left, &s.left, sizeof(s.left))) {
        configureSabers(s, g); // K2 normally releases with LOADOUT first
    }
    // force_level is final (design 9.1): K2-known powers, saber skill, levitation; everything else 0.
    int known = 0;
    for (int p = 0; p < NUM_FORCE_POWERS; ++p) {
        const int l = clampi(g.force_level[p], 0, 3);
        ps.forcePowerLevel[p] = l; if (l) known |= 1 << p;
    }
    const int activeJump = ps.forcePowersActive & (1 << FP_LEVITATION);
    ps.forcePowersKnown = known;
    if(kja_enemy02::valid(g)){
        ps.forcePowersKnown=ps.forcePowersActive=0;memset(ps.forcePowerLevel,0,sizeof(ps.forcePowerLevel));
        e->NPC->stats.aim=int(kja_enemy02::accuracy(g));e->NPC->stats.aggression=g.aggression;
        e->NPC->scriptFlags|=SCF_CHASE_ENEMIES;e->NPC->scriptFlags&=~(SCF_ALT_FIRE|SCF_NAV_CAN_JUMP);
        for(int i=0;i<AMMO_MAX;++i)ps.ammo[i]=999;
    }
    if(ride02BodyPolicy(g)){ // Same physical brain-body restrictions for allied beasts
        ps.forcePowersKnown=ps.forcePowersActive=0;memset(ps.forcePowerLevel,0,sizeof(ps.forcePowerLevel));
        e->NPC->scriptFlags|=SCF_CHASE_ENEMIES;e->NPC->scriptFlags&=~(SCF_ALT_FIRE|SCF_NAV_CAN_JUMP);
    }
    if(kja_enemy03::valid(g)){
        // Keep the saber skill channels for physical blade parries; all actual powers are absent.
        // except a K2 Force ally (Kreia, G_FORCE) keeps its granted powers (minus levitation and
        // saber throw). Mask only: this runs every frame, so =0 on forcePowersActive cancelled any sustained power next frame.

        const bool forceAlly=kja_companion::ally(g)&&(g.flags&KJA_NPC_G_FORCE)&&!kja_enemy03::empty(g.right);
        const int keep=(1<<FP_SABER_DEFENSE)|(1<<FP_SABER_OFFENSE)
            |(forceAlly?int(g.force_mask&~((1u<<FP_LEVITATION)|(KJA_OriginalSaberThrow()?0u:(1u<<FP_SABERTHROW)))):0);
        ps.forcePowersActive&=keep;ps.forcePowersKnown=(ps.forcePowersKnown&keep)|(1<<FP_SABER_DEFENSE)|(1<<FP_SABER_OFFENSE);
        for(int p=0;p<NUM_FORCE_POWERS;++p)if(!(keep&(1<<p)))ps.forcePowerLevel[p]=0;
        e->NPC->scriptFlags|=SCF_CHASE_ENEMIES;e->NPC->scriptFlags&=~(SCF_ALT_FIRE|SCF_NAV_CAN_JUMP);
        if(kja_enemy03::empty(g.right)){ps.forcePowersKnown=0;memset(ps.forcePowerLevel,0,sizeof(ps.forcePowerLevel));}
    }
    const bool martial13r=unarmed13r&&unarmed13r->integer&&!kja_companion::ally(g)&&kja_enemy03::valid(g)
        &&kja_enemy03::empty(g.right)&&kja_enemy03::empty(g.left)&&!(g.flags&KJA_NPC_G_TRANSFORM_ONLY)&&kja_unarmed13r::tier(g)>=0;
    if(martial13r){
        if(!s.martialNoFlee){s.originalNoFlee=(e->NPC->scriptFlags&SCF_DONT_FLEE)!=0;s.martialNoFlee=true;
            // Cancel only stock autonomous surrender/flee on a K2-admitted hostile. Scripted K2 actors were never granted.
            e->NPC->surrenderTime=0;if(e->NPC->tempBehavior==BS_FLEE)e->NPC->tempBehavior=BS_DEFAULT;
            if(ps.torsoAnim==TORSO_SURRENDER_START||ps.torsoAnim==BOTH_COWER1||ps.torsoAnim==BOTH_COWER1_START||ps.torsoAnim==BOTH_COWER1_STOP){
                ps.torsoAnimTimer=ps.legsAnimTimer=0;NPC_SetAnim(e,SETANIM_BOTH,BOTH_STAND1,SETANIM_FLAG_OVERRIDE);}
            gi.Printf("UNARMED13R active id=%08x tier=%d no_flee=1 weapon=WP_MELEE\n",g.object_id,kja_unarmed13r::tier(g));
        }
        e->NPC->scriptFlags|=SCF_DONT_FLEE;
    }else if(s.martialNoFlee){if(!s.originalNoFlee)e->NPC->scriptFlags&=~SCF_DONT_FLEE;s.martialNoFlee=false;}
    if(profileForceJump(g)){
        const unsigned granted=g.force_level[FP_LEVITATION];
        const unsigned rank=KJA_VertNpcRank(granted>=1,granted>=2,granted>=3);
        if(rank){
            ps.forcePowerLevel[FP_LEVITATION]=rank;
            ps.forcePowersKnown|=1<<FP_LEVITATION;
            ps.forcePowersActive|=activeJump;
        }
    }
    // Weapon-profile NPCs use the guarded ledge route, never generic nav jumps.
    if(ps.forcePowerLevel[FP_LEVITATION]>0&&!kja_enemy02::valid(g)&&!kja_enemy03::valid(g))
        e->NPC->scriptFlags|=SCF_NAV_CAN_JUMP;
    else e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;
    enforceFlags(s, g);
    if(kja_companion::ally(g)&&kja_enemy03::saber_class(g.right.weapon_class)){
        ps.saberStylesKnown=g.styles_known;ps.saberAnimLevel=clampi(g.saber_style,SS_FAST,SS_STAFF);
    }else updateHostileSaberStyle(s,g,ps);
    if (!(ps.saberStylesKnown & (1 << ps.saberAnimLevel))) {
        // A deferred form still has the preceding legal style until its strike finishes.
        const int applied=s.appliedSaberStyle.level;
        ps.saberAnimLevel=(!kja_companion::ally(g)&&kja_npc_form::single(g)&&applied)
            ?applied:clampi(g.saber_style,SS_FAST,SS_STAFF);
    }
    // HP mirror: JA damage is swallowed for owned NPCs, so JA never kills one; K2 death removes it.
    e->health = g.hp > 1 ? g.hp : 1;
    e->max_health = g.max_hp > e->health ? g.max_hp : e->health;
    ps.stats[STAT_HEALTH] = e->health; ps.stats[STAT_MAX_HEALTH] = e->max_health; cl->pers.maxHealth = e->max_health;
    ps.forcePowerMax = 100;
    ps.forcePower = g.max_fp > 0 ? clampi(int(100LL * (g.fp > 0 ? g.fp : 0) / g.max_fp), 0, 100) : 0;
    if(k2.reserved[0]==kja_companion::Capability){
        kja_tame::apply_team(e,kja_companion::ally(g),TEAM_PLAYER,TEAM_ENEMY,&g_entities[0]);
        if(e->enemy&&(!KJA_CompOpponents(e,e->enemy)||!KJA_StealthAllows(e,e->enemy)))G_ClearEnemy(e);
        if(!e->enemy)G_SetEnemy(e,KJA_CompEnemyFor(e));
        if(kja_companion::ally(g)){
            e->client->leader=&g_entities[0];
            e->NPC->followDist=float((g.flags>>16)?(g.flags>>16):k2.reserved[2])*.01f*metres;
            if(k2.reserved[1])e->NPC->scriptFlags&=~SCF_CHASE_ENEMIES;
            else e->NPC->scriptFlags|=SCF_CHASE_ENEMIES;
        }
    }else{
        if(e->enemy&&!KJA_StealthAllows(e,e->enemy))G_ClearEnemy(e);
        if(!e->enemy)G_SetEnemy(e,KJA_CompEnemyFor(e));
    }
    s.grant = g;
}

// K2 effects (design 6.7) -----------------------------------------------------------------------------------
gentity_t* nearestOwned(const gentity_t* to) {
    gentity_t* best = nullptr; float bestD = 0;
    for (auto& s : slots) if (s.state == KJA_NPC_JA_ACTIVE && live(s)) {
        const float d = DistanceSquared(s.ent->currentOrigin, to->currentOrigin);
        if (!best || d < bestD) { best = s.ent; bestD = d; }
    }
    return best;
}
// K2 already decided the knockdown, so JKA's evasion chances (Jedi_StopKnockdown) and the player's strength gate in
// G_Knockdown must not veto it. This is G_Knockdown's animation choice without those two gates.
void forcedKnockdown(gentity_t* self, const vec3_t dir, float strength) {
    if (!self || !self->client || self->health <= 0) return;
    playerState_t& ps = self->client->ps;
    if (PM_InKnockDown(&ps)) return;
    if (ps.saberLockTime > level.time) { ps.saberLockTime = 0; ps.saberLockEnemy = ENTITYNUM_NONE; }
    if (strength > 0 && !(self->flags & FL_NO_KNOCKBACK)) G_Throw(self, dir, strength);
    int anim = BOTH_KNOCKDOWN1;
    if (PM_CrouchAnim(ps.legsAnim)) anim = BOTH_KNOCKDOWN4;
    else {
        vec3_t fwd, ang = {0, ps.viewangles[YAW], 0};
        AngleVectors(ang, fwd, nullptr, nullptr);
        if (DotProduct(fwd, dir) > 0.2f) anim = BOTH_KNOCKDOWN3;
        else if (strength > 150) anim = BOTH_KNOCKDOWN2;
    }
    NPC_SetAnim(self, SETANIM_BOTH, anim, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
    if (self->s.number >= MAX_CLIENTS) {
        const int add = Q_irand(-200, 200); ps.legsAnimTimer += add; ps.torsoAnimTimer += add;
    }
    ps.saberMove = LS_READY; ps.saberBlocked = BLOCKED_NONE;
}
void knockDir(const gentity_t* victim, const gentity_t* source, vec3_t dir) {
    if (source && source != victim) {
        VectorSubtract(victim->currentOrigin, source->currentOrigin, dir); dir[2] = 0;
        if (VectorNormalize(dir) > 1.f) return;
    }
    vec3_t ang = {0, victim->client->ps.viewangles[YAW], 0};
    AngleVectors(ang, dir, nullptr, nullptr); VectorScale(dir, -1, dir);
}
#include "kja_knock_KNOCK01_v001.inl"
#include "kja_force_power_FORCEPWR13J_v001.inl"
void effects(Slot& s, const kja_npc_grant& g) {
    gentity_t* e = s.ent; playerState_t& ps = e->client->ps;
    const uint32_t bits = g.effects;
    const bool force13=force13apply(e,unsigned(&s-slots),s.id,g.generation,g.owner_epoch,bits);
    if (g.effects_revision != s.effectsSeen) {
        const uint32_t up = rose(bits, s.lastEffects);
        // A JA push/pull (the player's FP02 cast) already threw it within 600 ms: that is the same knockdown.
        if (!force13 && (up & KJA_NPC_E_KNOCKDOWN) && !PM_InKnockDown(&ps) && e->forcePushTime <= level.time) {
            if(bits&kja_forcepwr13_wire::NativeDown){knock01Begin(s.id,g.generation,2500);
                gi.Printf("FORCEPWR13J JA receipt_wait target=%08x down_only=1\n",s.id);}
            else {
            vec3_t dir; knockDir(e, &g_entities[0], dir);
            forcedKnockdown(e, dir, knockThrow->value);
            }
            if (dbg->integer) gi.Printf("ENEMY01 effect slot id=%08x knockdown rev=%u\n", s.id, g.effects_revision);
        }
        s.effectsSeen = g.effects_revision;
    }
    s.lastEffects = bits;
    const bool h = held(bits);
    s.held = h; // kja_stun_body owns hold/reaction/release (Force stop, saber box, PM_FREEZE, anim, choke lift)
    s.stasis.step(e,s.id,bits,false);
    const bool grip_motion=KJA_GripBody(int(&s-slots),e,g,s.reaction);
    s.held=s.held||grip_motion;
    if(!grip_motion&&!push13Flying(e))kja_stun_body::apply(e, bits, s.reaction, (uint64_t(g.owner_epoch) << 32) | g.effects_revision);
    kja_groundclip13q_ja::body(e,s.id,"effects_pose_switch");
    s.stasis.maintain(e); // after legacy reaction/grip; preserve their physics and knockdown/death ownership
    kja_stunblock13o_ja::step(int(&s-slots),e,s.id,bits,s.held,s.stasis.active); // This frame's helpless guard (log on change)
    if (s.held) { s.force.leasePower = -1; s.force.leaseUntil = 0; }
    if (g.hp_drop_sequence != s.hpDropSeen) { // unexplained K2 HP drop (not a CB01 verdict): JKA pain
        s.hpDropSeen = g.hp_drop_sequence;
        if (!s.held && !(kja_e07::machine(g)&&kja_e07::light_hit(g.hp_drop_amount,g.max_hp))) {
            gentity_t* src = g.hp_drop_source == k2.player_id ? &g_entities[0] : &g_entities[ENTITYNUM_WORLD];
            GEntity_PainFunc(e, src, src, e->currentOrigin, g.hp_drop_amount > 0 ? g.hp_drop_amount : 1, MOD_UNKNOWN, HL_NONE);
            if (dbg->integer) gi.Printf("ENEMY01 hp_drop id=%08x seq=%u amount=%d src=%08x\n", s.id,
                g.hp_drop_sequence, g.hp_drop_amount, g.hp_drop_source);
        }
    }
}

void traceLease141(const char* event, int i, const kja_npc_grant& g, int entity, uint32_t reason) {
    gi.Printf("NPCLEASE141 %s host=%u session=%08x host_frame=%u host_qpc=%llu slot=%d id=%08x gen=%u epoch=%u ent=%d reason=%u\n",
        event,k2.host_epoch,ja.producer_session,k2.k2_frame,static_cast<unsigned long long>(k2.qpc),
        i,g.object_id,g.generation,g.owner_epoch,entity,reason);
}

// Follower (design 3.2) ---------------------------------------------------------------------------------------
void refuse(Slot& s, uint32_t reason, const char* why) {
    freeBody(s); s.state = KJA_NPC_JA_REFUSED; s.reason = reason;
    traceLease141("refused",int(&s-slots),s.grant,s.number,reason);
    gi.Printf("ENEMY01 refused id=%08x epoch=%u reason=%s\n", s.id, s.epoch, why);
}
void followSlot(int i, const kja_npc_grant& g) {
    Slot& s = slots[i];
    switch (follow(g, s.id, s.generation, s.epoch)) {
    case FollowRelease:
        if(g.state==KJA_NPC_RELEASING&&
           (s.state!=KJA_NPC_JA_RELEASED||s.id!=g.object_id||s.generation!=g.generation||s.epoch!=g.owner_epoch))
            traceLease141("release_ack",i,g,s.number,g.release_reason);
        KJA_BrainReleased(i, g.release_reason);
        if (s.ent || s.state == KJA_NPC_JA_SPAWNING || s.state == KJA_NPC_JA_ACTIVE)
            gi.Printf("ENEMY01 release slot=%d id=%08x reason=%u\n", i, s.id, g.release_reason);
        freeBody(s);
        if (g.object_id || g.owner_epoch) { keys(s, g); s.state = KJA_NPC_JA_RELEASED; s.reason = KJA_NPC_JR_OK; }
        else { s = Slot{}; }
        return;
    case FollowSpawn: {
        KJA_BrainReleased(i, KJA_NPC_R_LOADOUT);
        freeBody(s);
        const uint32_t nE = s.naturalBlocks, nB = s.blockedByPlayer, nC = s.contactsOut, nF = s.forceRequests, nK = s.kicksOut;
        s = Slot{}; s.naturalBlocks = nE; s.blockedByPlayer = nB; s.contactsOut = nC; s.forceRequests = nF; s.kicksOut = nK;
        keys(s, g); s.grant = g;
        // The generic Reborn prefix also matches the private paid-summon template.
        if (Q_stricmpn(g.npc_type, "reborn_aj271", sizeof("reborn_aj271")) == 0) {
            refuse(s, KJA_NPC_JR_TEMPLATE, "ajunta_paid_provider_unavailable");
            return;
        }
        if(kja_eai05::tagged(g)&&!ride02BodyPolicy(g)){refuse(s,KJA_NPC_JR_TEMPLATE,"invalid_brain_policy");return;}
        if(kja_enemy03::melee_class(g.right.weapon_class)&&!kja_enemy03::valid(g)&&!ride02BodyPolicy(g)){
            freeBody(s);s.state=KJA_NPC_JA_REFUSED;s.reason=KJA_NPC_JR_TEMPLATE;return;
        }
        if(kja_blaster::ranged(g.right.weapon_class)&&!kja_enemy02::valid(g)){
            refuse(s,KJA_NPC_JR_TEMPLATE,"missing_ranged_policy");return;
        }
        // A tamed beast uses its CREATURE02 target/follow data, including when the player has no party followers.
        if(kja_companion::ally(g)&&(k2.reserved[0]!=kja_companion::Capability||(!k2.reserved[2]&&!ride02AllyBeast(g)))){
            refuse(s,KJA_NPC_JR_TEMPLATE,"companion capability/follow data");return;}
        if(g.object_id==k2.player_id){refuse(s,KJA_NPC_JR_DUPLICATE,"controlled_actor");return;}
#if defined(KJA_K1_CAMPAIGN)
        const bool terminated=memchr(g.npc_type,0,KJA_NPC_TYPE_LEN)!=nullptr;
        const bool privateBoss=terminated &&
            (!Q_stricmp(g.npc_type,"bandon_tact01")||!Q_stricmp(g.npc_type,"calo_hunter01"));
        const bool foundryBendak=terminated && bendakType(g.npc_type) &&
            !Q_stricmp(level.mapname,"kja_kja_foundry") && !kja_companion::ally(g) &&
            g.right.weapon_class==KJA_W_PISTOL && g.left.weapon_class==KJA_W_PISTOL;
        if (!template_ok(g.npc_type)&&!privateBoss&&!foundryBendak) {
            refuse(s, KJA_NPC_JR_TEMPLATE, "template"); return;
        }
        if (foundryBendak) gi.Printf("BENDAKPEER204 accepted_template id=%08x gen=%u epoch=%u\n",
                                    g.object_id,g.generation,g.owner_epoch);
#else
        const bool arenaBoss=memchr(g.npc_type,0,KJA_NPC_TYPE_LEN)&&
            (caloType(g.npc_type)||!Q_stricmp(g.npc_type,"bandon_tact01")||
             !Q_stricmp(g.npc_type,"desann_malak01"));
        if ((!template_ok(g.npc_type)&&!arenaBoss)||
            (arenaBoss&&Q_stricmp(level.mapname,"kja_kja_foundry"))) {
            refuse(s, KJA_NPC_JR_TEMPLATE, "template"); return;
        }
#endif
        for (int j = 0; j < int(KJA_NPC_SLOTS); ++j)
            if (j != i && slots[j].id == g.object_id && (slots[j].state == KJA_NPC_JA_SPAWNING
                || slots[j].state == KJA_NPC_JA_ACTIVE) && begun(slots[j])) { refuse(s, KJA_NPC_JR_DUPLICATE, "duplicate"); return; }
        KJA_CombatDropProxy(g.object_id); // never two JA entities for one K2 id (no telefrag deferral either)
        if (!spawn(s, g)) { refuse(s, KJA_NPC_JR_SPAWN_FAILED, "spawn_failed"); return; }
        s.state = KJA_NPC_JA_SPAWNING;
        const bool hostileRetry=!kja_companion::ally(g)&&s.ent->e_ThinkFunc==thinkF_NPC_Begin;
        traceLease141(hostileRetry?"stock_retry":"spawn",i,g,s.number,0);
        if(ride02AllyBeast(g))gi.Printf("RIDE02 ally_body_admitted id=%08x gen=%u epoch=%u ride=mesh_foot_support combat_gate=none\n",g.object_id,g.generation,g.owner_epoch);
        char type[KJA_NPC_TYPE_LEN + 1] = {}; memcpy(type, g.npc_type, KJA_NPC_TYPE_LEN);
        gi.Printf("ENEMY01 spawn slot=%d id=%08x gen=%u epoch=%u type=%s ent=%d\n", i, g.object_id, g.generation,
            g.owner_epoch, type, s.number);
        break;
    }
    case FollowKeep: break;
    }
    if (s.state == KJA_NPC_JA_SPAWNING) {
        if (!begun(s)) { s.ent = nullptr; refuse(s, KJA_NPC_JR_SPAWN_FAILED, "spawn_lost"); return; }
        if (s.ent->e_ThinkFunc == thinkF_NPC_Think) {
            const bool calo=caloType(g.npc_type);
            const bool bandon=!Q_stricmp(g.npc_type,"bandon_tact01");
            const bool malak=!Q_stricmp(g.npc_type,"desann_malak01");
            if((calo&&s.ent->client->NPC_class!=CLASS_STORMTROOPER)||
               (bandon&&s.ent->client->NPC_class!=CLASS_TAVION)||
               (malak&&s.ent->client->NPC_class!=CLASS_DESANN)){
                refuse(s,KJA_NPC_JR_TEMPLATE,"foundry_class_mismatch");return;
            }
            configureOwned(s, g, true);
            if(calo||bandon||malak){
                s.bossForceAt=level.time+1800;
                gi.Printf("TESTMAP02 active id=%08x gen=%u epoch=%u class=%d style=%d\n",
                    s.id,s.generation,s.epoch,int(s.ent->client->NPC_class),s.ent->client->ps.saberAnimLevel);
            }
            effects(s, g); // A hold granted mid-effect applies on the first ACTIVE frame
            hull50Install(s);
            s.state = KJA_NPC_JA_ACTIVE; s.reason = KJA_NPC_JR_OK;
            traceLease141("active",i,g,s.number,0);
            const playerState_t& ps = s.ent->client->ps;
            gi.Printf("ENEMY01 active slot=%d id=%08x epoch=%u applied rank=%d def=%d off=%d lev=%d style=%d known=0x%x "
                "hp=%d/%d fp=%d force=0x%x kicks=%d spskill=%d\n", i, s.id, s.epoch, int(s.ent->NPC->rank),
                ps.forcePowerLevel[FP_SABER_DEFENSE], ps.forcePowerLevel[FP_SABER_OFFENSE], ps.forcePowerLevel[FP_LEVITATION],
                ps.saberAnimLevel, ps.saberStylesKnown, s.ent->health, s.ent->max_health, ps.forcePower, g.force_mask,
                (g.flags & KJA_NPC_G_KICKS) ? 1 : 0, g_spskill->integer);
        } else {
            const uint64_t limit = kja_npc::frequency() * uint64_t(clampi(spawnMs->integer, 100, 10000)) / 1000;
            if (kja_npc::now() - s.spawnQpc > limit) refuse(s, KJA_NPC_JR_SPAWN_TIMEOUT, "spawn_timeout");
        }
        return;
    }
    if (s.state == KJA_NPC_JA_ACTIVE) {
        if (!live(s)) {
            freeBody(s); s.state = KJA_NPC_JA_FAULT; s.reason = KJA_NPC_JR_ENTITY_LOST;
            gi.Printf("ENEMY01 fault slot=%d id=%08x reason=entity_lost\n", i, s.id);
            return;
        }
        configureOwned(s, g, false);
        effects(s, g);
        hull50Install(s);
        if (s.force.sequence && level.time - s.force.requestedAt > clampi(requestMs->integer, 1000, 60000)) {
            gi.Printf("ENEMY01 cast slot=%d seq=%u power=%d status=local_timeout\n", i, s.force.sequence, s.force.power);
            s.force.close(level.time, clampi(refusedMs->integer, 0, 60000));
        }
    }
    // REFUSED / FAULT / RELEASED: wait for K2's release (new epoch).
}

// Force (design 5.9 / 6.8) -----------------------------------------------------------------------------------
int powerOfRoute(int route) {
    switch (route) {
    case kja_force::Push: return FP_PUSH; case kja_force::Pull: return FP_PULL;
    case kja_force::Lightning: return FP_LIGHTNING; case kja_force::Grip: return FP_GRIP;
    case kja_force::Speed: return FP_SPEED; case kja_force::Heal: return FP_HEAL;
    case kja_force::Drain: return FP_DRAIN; case kja_force::Protect: return FP_PROTECT;
    case kja_force::Absorb: return FP_ABSORB; case kja_force::Rage: return FP_RAGE;
    case kja_force::Sight: return FP_SEE; default: return -1;
    }
}
#include "kja_forceai_FORCEAI01_v003.inl"

bool request(Slot& s, int slot, int p) {
    if (!kja_forceai01::allowRequest(s, slot, p)) return false;
    kja_npc_cast c{};
    c.owner_epoch = s.epoch; c.caster = s.id; c.target = self_power(p) ? s.id : k2.player_id;
    if(!self_power(p)&&k2.reserved[0]==kja_companion::Capability){uint32_t gen=0;
        if(!s.ent->enemy||!KJA_CompOpponents(s.ent,s.ent->enemy)||!KJA_StealthAllows(s.ent,s.ent->enemy)||!KJA_CompIdentity(s.ent->enemy,c.target,gen))return false;
    }
    c.ja_power = uint32_t(p); c.ja_level = uint32_t(s.ent->client->ps.forcePowerLevel[p]); c.slot = uint32_t(slot);
    c.qpc = kja_npc::now();
    if (!kja_npc::push_cast(ja, k2, c, castDropped)) return false;
    s.force.sequence = ja.cast_head; s.force.power = p; s.force.requestedAt = level.time; s.force.started = false;
    ++s.forceRequests;
    gi.Printf("ENEMY01 cast req slot=%d seq=%u power=%d level=%u target=%08x\n", slot, ja.cast_head, p, c.ja_level, c.target);
    return true;
}
void startCast(Slot& s, int p, uint32_t spell) {
    if(p==FP_SABERTHROW&&KJA_OriginalSaberThrow())return; // K2 owns the throw pose; never substitute BOTH_FORCEPUSH or lease a JA launch
    gentity_t* e = s.ent;
    const kja_force::Spell* sp = kja_force::lookup(spell);
    const bool real = sp && powerOfRoute(sp->route) == p;
    if (s.held) return; // K2 holds the caster; its effect still lands natively
    if (!real) { // K2-only gesture (e.g. Stasis behind the Grip decision)
        NPC_SetAnim(e, SETANIM_TORSO, BOTH_FORCEPUSH, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
        return;
    }
    s.force.lease(p, level.time, clampi(leaseMs->integer, 100, 5000));
    s.pushRecorded = false;
    playerState_t& ps = e->client->ps;
    if (ps.forcePower < 100) ps.forcePower = 100; // K2 paid already; JA's pool must not veto the presentation
    switch (p) {
    case FP_PUSH: ForceThrow(e, qfalse); break;
    case FP_PULL: ForceThrow(e, qtrue); break;
    case FP_SPEED: ForceSpeed(e); break;
    case FP_LIGHTNING: ForceLightning(e); break;
    case FP_GRIP: // Gesture only, even before K2 reports its result.
        s.force.consume(FP_GRIP);
        KJA_GripNpcGesture(e);break;
    case FP_HEAL: ForceHeal(e); break;
    case FP_DRAIN: ForceDrain(e, qtrue); break;
    case FP_PROTECT: ForceProtect(e); break;
    case FP_ABSORB: ForceAbsorb(e); break;
    case FP_RAGE: ForceRage(e); break;
    case FP_SEE: ForceSeeing(e); break;
    default: break;
    }
}
void applyPush(Slot& s, bool pull) {
    if(!pull&&push13cv&&push13cv->integer&&force13host.pushdist){gi.Printf("PUSHDIST13P cast_wait caster=%08x target=%08x reason=native_effect_required\n",s.id,k2.player_id);return;}
    gentity_t* pl = &g_entities[0]; gentity_t* e = s.ent;
    if (!pl->client || pl->health <= 0) return;
    vec3_t dir;
    if (s.pushRecorded) VectorCopy(s.pushDir, dir);
    else { // the player left JA's cone during K2's conjure time
        VectorSubtract(pl->currentOrigin, e->currentOrigin, dir);
        if (pull) VectorScale(dir, -1, dir);
        VectorNormalize(dir);
    }
    const float kb = pushKnockback(e->client->ps.forcePowerLevel[pull ? FP_PULL : FP_PUSH]);
    if (!(pl->flags & FL_NO_KNOCKBACK)) G_Throw(pl, dir, kb);
    if (pull) pl->forcePuller = e->s.number;
    if (pl->client->ps.groundEntityNum != ENTITYNUM_NONE && pl->client->ps.velocity[2] < kb)
        pl->client->ps.velocity[2] = kb; // stock ForceThrow shove-up
    WP_ForceKnockdown(pl, e, pull ? qtrue : qfalse, (!pull && kb > 150) ? qtrue : qfalse, qfalse); // stock player branch
    pl->forcePushTime = level.time + 600;
    playerThrownAt = level.time;
    gi.Printf("ENEMY01 push applied id=%08x pull=%d recorded=%d knockback=%.0f\n", s.id, pull, s.pushRecorded, kb);
    s.pushRecorded = false;
}
void reply(int slot, const kja_npc_cast_reply& r) {
    Slot& s = slots[slot];
    if (s.state != KJA_NPC_JA_ACTIVE || !live(s) || r.owner_epoch != s.epoch || r.sequence != s.force.sequence) return;
    const int p = s.force.power;
    kja_forceai01::castReply(s, slot, p, r);
    gentity_t* e = s.ent; gentity_t* pl = &g_entities[0];
    gi.Printf("ENEMY01 cast slot=%d seq=%u power=%d spell=%u status=%u save=%u fp=%d\n", slot, r.sequence, p,
        r.k2_spell, unsigned(r.status), unsigned(r.save), int(r.fp_after));
    switch (r.status) {
    case KJA_NPC_C_QUEUED: break;
    case KJA_NPC_C_STARTED:
        if (!s.force.started) { s.force.started = true; s.force.spell = r.k2_spell; startCast(s, p, r.k2_spell); }
        break;
    case KJA_NPC_C_EFFECT: {
        const kja_force::Spell* sp = kja_force::lookup(s.force.spell != 0xffffffffu ? s.force.spell : r.k2_spell);
        const bool real = sp && powerOfRoute(sp->route) == p;
        if (real && (p == FP_PUSH || p == FP_PULL) && r.target == k2.player_id) applyPush(s, p == FP_PULL);
        break; // grip/stasis/stun arrive as K2 effects (HELPLESS hold)
    }
    case KJA_NPC_C_RESISTED: case KJA_NPC_C_IMMUNE:
        if ((p == FP_PUSH || p == FP_PULL) && pl->client && !KJA_CombatPainBusy(pl)) {
            NPC_SetAnim(pl, SETANIM_TORSO, BOTH_RESISTPUSH, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
            if (pl->client->ps.torsoAnim == BOTH_RESISTPUSH && pl->client->ps.torsoAnimTimer > 400)
                pl->client->ps.torsoAnimTimer = 400; // brief and non-blocking, as PAIN01
        }
        s.pushRecorded = false;
        break;
    default:
        if (terminal_status(r.status)) {
            const bool refused = refused_status(r.status);
            const int cd = clampi((refused ? refusedMs : cooldownMs)->integer, 0, 60000);
            if (p >= 0 && p < NUM_FORCE_POWERS) {
                if (refused) e->client->ps.forcePowerDebounce[p] = level.time + cd;
                if (refused && s.force.started && (e->client->ps.forcePowersActive & (1 << p)))
                    WP_ForcePowerStop(e, forcePowers_t(p));
                s.force.consume(p);
            }
            s.force.close(level.time, cd); s.pushRecorded = false;
        }
        break;
    }
}

// Player profile and effects (design 6.2, 6.7) --------------------------------------------------------------
void playerProfile() {
    mdcomp13s1_ja::difficulty(); // independent of the player_levels switch
    gentity_t* pl = &g_entities[0];
    if (!pl->client) return;
    playerState_t& ps = pl->client->ps;
    if (k2.flags & KJA_NPC_K_PLAYER_LEVELS) {
        const int d = clampi(k2.player.saber_defense, 0, 3), o = clampi(k2.player.saber_offense, 0, 3);
        const int sk = kja_mdcomp13s1_policy::skill(k2.player.reserved,clampi(k2.player.spskill, 0, 3));
        ps.forcePowerLevel[FP_SABER_DEFENSE] = d; ps.forcePowerLevel[FP_SABER_OFFENSE] = o;
        if (d) ps.forcePowersKnown |= 1 << FP_SABER_DEFENSE; else ps.forcePowersKnown &= ~(1 << FP_SABER_DEFENSE);
        if (o) ps.forcePowersKnown |= 1 << FP_SABER_OFFENSE; else ps.forcePowersKnown &= ~(1 << FP_SABER_OFFENSE);
        if (g_spskill->integer != sk) gi.cvar_set("g_spskill", va("%d", sk));
        if (d != appliedDef || o != appliedOff || sk != appliedSkill) {
            appliedDef = d; appliedOff = o; appliedSkill = sk;
            gi.Printf("ENEMY01 player_levels def=%d off=%d spskill=%d (K2 level %u)\n", d, o, sk, k2.player.level);
        }
    } else if (!loggedDevmap) { loggedDevmap = true; gi.Printf("ENEMY01 player_levels=devmap\n"); }
    if (k2.host_epoch != playerEffectsEpoch || k2.player_id != playerEffectsId) { // revision restarts at a host_epoch change
        kja_stun_body::apply(pl, 0, playerReaction); playerReaction = {}; playerHeld = false; playerEffectsId = k2.player_id;
        playerEffectsEpoch = k2.host_epoch; playerEffectsSeen = k2.player.effects_revision; playerEffects = k2.player.effects;
    }
    const uint32_t bits = kja_stun::fresh_effects(k2.player.effects, k2.qpc, kja_npc::now(),
        kja_npc::frequency(), k2.host_epoch, KJA_CombatHostEpoch(), pl->health > 0 && (k2.flags & KJA_NPC_K_FAULTED) == 0);
    // The paired host has resolved applied effect, caster and spell.
    // A generic wound, kick, or unattributed helpless bit only runs its normal reaction.
    if(bits&kja_forcepwr13_wire::Jetflight50Incoming){
        ::KJA_PlayerJetForceDrop(pl,"incoming_k2_force"); // JETFLIGHT50 link fix: the global function in kja_game.cpp
    }
    const bool force13=force13apply(pl,7,k2.player_id,k2.host_epoch,k2.host_epoch,bits);
    if (k2.player.effects_revision != playerEffectsSeen) {
        const uint32_t up = rose(bits, playerEffects);
        if (!force13 && (up & KJA_NPC_E_KNOCKDOWN) && !PM_InKnockDown(&ps) && level.time - playerThrownAt > 500) {
            if(bits&kja_forcepwr13_wire::NativeDown){knock01Begin(k2.player_id,k2.host_epoch,2500);
                gi.Printf("FORCEPWR13J JA receipt_wait target=%08x down_only=1\n",k2.player_id);}
            else {
            vec3_t dir; knockDir(pl, nearestOwned(pl), dir);
            forcedKnockdown(pl, dir, knockThrow->value);
            }
            gi.Printf("ENEMY01 effect player knockdown rev=%u\n", k2.player.effects_revision);
        }
        playerEffectsSeen = k2.player.effects_revision;
    }
    playerEffects = bits;
    const bool h = held(bits);
    if (h != playerHeld) { playerHeld = h; gi.Printf("STUN01 player %s effect=%s ms=%d\n",
        h ? "held" : "released", kja_stun::name(bits), h ? 0 : level.time - playerReaction.since); }
    if(!push13Flying(pl))kja_stun_body::apply(pl, bits, playerReaction, (uint64_t(k2.host_epoch) << 32) | k2.player.effects_revision);
}

void releaseAllLocal(uint32_t reason) {
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
        Slot& s = slots[i];
        if (s.ent || s.state == KJA_NPC_JA_SPAWNING || s.state == KJA_NPC_JA_ACTIVE) {
            gi.Printf("ENEMY01 release slot=%d id=%08x reason=local_%s\n", i, s.id, reason == KJA_NPC_JR_STALE ? "stale" : "close");
            freeBody(s); s.state = KJA_NPC_JA_RELEASED; s.reason = reason;
        }
    }
    playerHeld = false;
    kja_stun_body::apply(&g_entities[0], 0, playerReaction);
}
// Status extras for LOCO01 (FOLLOW_PLAN stage 2 statusFor; kja_follow::status_word).
uint32_t locoClass(const playerState_t& ps) {
    if (ps.groundEntityNum == ENTITYNUM_NONE) return kja_follow::LOCO_AIR;
    const bool walk = PM_WalkingAnim(ps.legsAnim) != qfalse, run = PM_RunningAnim(ps.legsAnim) != qfalse;
    if ((walk || run) && (ps.pm_flags & PMF_BACKWARDS_RUN)) return kja_follow::LOCO_BACK;
    if (run) return kja_follow::LOCO_RUN;
    if (walk) return kja_follow::LOCO_WALK;
    const float v = sqrtf(ps.velocity[0] * ps.velocity[0] + ps.velocity[1] * ps.velocity[1]) / metres;
    return v < 0.2f ? kja_follow::LOCO_IDLE : kja_follow::LOCO_OTHER;
}
bool torsoBusy(const playerState_t& ps) { // torso attack / fire / pain: LOCO01 must leave the body to JA
    const int t = ps.torsoAnim;
    return PM_SaberInAttack(ps.saberMove) || PM_SaberInSpecialAttack(t) || PM_PainAnim(t)
        || t == BOTH_ATTACK1 || t == BOTH_ATTACK2 || t == BOTH_ATTACK3 || t == BOTH_MELEE1 || t == BOTH_MELEE2
        || (ps.weapon != WP_SABER && ps.weapon != WP_NONE && ps.weaponTime > 0);
}
float enemyMetres(gentity_t* e, const Slot& s) { // nearest hostile; -1 = none
    gentity_t* en = e->enemy;
    if (!en && usable && kja_companion::ally(s.grant)) en = KJA_CompEnemyFor(e);
    if (!en || !en->inuse || en->health <= 0) return -1.f;
    return Distance(e->currentOrigin, en->currentOrigin) / metres;
}
void dualAim163Publish(int,Slot&,uint32_t,uint64_t,const kja_npc_status&);
void statusFor(int i, uint32_t frame, uint64_t qpc, kja_npc_status& st) {
    Slot& s = slots[i];
    st = {};
    st.object_id = s.id; st.generation = s.generation; st.owner_epoch = s.epoch; st.state = s.state; st.reason = s.reason;
    st.frame = frame; st.qpc = qpc;
    st.natural_blocks = s.naturalBlocks; st.blocked_by_player = s.blockedByPlayer; st.contacts_out = s.contactsOut;
    st.force_requests = s.forceRequests; st.kicks_out = s.kicksOut;
    st.hp_drop_seen = s.hpDropSeen; st.effects_seen = s.effectsSeen;
    if (s.state != KJA_NPC_JA_ACTIVE || !live(s)) return;
    gentity_t* e = s.ent; playerState_t& ps = e->client->ps;
    st.entity = uint32_t(s.number);
    if (s.poseFrame == frame && s.poseQpc == qpc) {
        st.feet = {s.feet[0], s.feet[1], s.feet[2]}; st.yaw = s.yaw;
        if (s.poseValid) st.flags |= KJA_NPC_S_POSE;
    } else {
        st.feet = {e->currentOrigin[0] / metres, e->currentOrigin[1] / metres, (e->currentOrigin[2] + e->mins[2]) / metres};
        st.yaw = ps.legsYaw * float(M_PI) / 180.f;
    }
    if(!KJA_Cr02Body(i))KJA_BrainBodyYaw(i, st.yaw);
    KJA_Aid02BodyYaw(i, st.yaw); // The K2 body faces the turn-capped aim yaw, not the strafe-swung JKA legs yaw
    if (ps.groundEntityNum != ENTITYNUM_NONE) st.flags |= KJA_NPC_S_GROUND;
    if (ps.weapon == WP_SABER && ps.saber[0].Active()) st.flags |= KJA_NPC_S_SABER_R;
    if (ps.weapon == WP_SABER && ps.dualSabers && ps.saber[1].Active()) st.flags |= KJA_NPC_S_SABER_L;
    if (PM_SaberInAttack(ps.saberMove) || PM_SaberInSpecialAttack(ps.torsoAnim)) st.flags |= KJA_NPC_S_ATTACKING;
    if (ps.saberBlocked != BLOCKED_NONE || PM_SaberInParry(ps.saberMove)) st.flags |= KJA_NPC_S_BLOCKING;
    if (PM_InKnockDown(&ps)) st.flags |= KJA_NPC_S_KNOCKDOWN;
    if (PM_ForceAnim(ps.torsoAnim) || ps.forcePowersActive) st.flags |= KJA_NPC_S_FORCE_ANIM;
    if (s.held) st.flags |= KJA_NPC_S_HELD;
    st.flags |= KJA_Droid53Status(i);
    if(!s.held&&!s.frozen&&!PM_InKnockDown(&ps))
        if(const auto live53=KJA_DroidLive53Status(i))st.force_requests=live53;
    if(!s.held&&!s.frozen&&!PM_InKnockDown(&ps))st.flags|=KJA_Hkai01Pose(i);
    if (PM_KickingAnim(ps.legsAnim)) st.flags |= KJA_NPC_S_KICKING;
    // FOLLOW = an ally on the follow/stay path this think window (no enemy).
    // TORSO_BUSY = attack/fire/pain torso. Reserved[0]/[1] = horizontal m/s, reserved[2] = loco | branch<<8 | enemy dm<<16.
    const bool following = !e->enemy && kja_companion::ally(s.grant) && level.time - s.followAt <= 250;
    if (following) st.flags |= KJA_NPC_S_FOLLOW;
    if (torsoBusy(ps)) st.flags |= KJA_NPC_S_TORSO_BUSY;
    st.reserved[0] = kja_follow::float_bits(ps.velocity[0] / metres);
    st.reserved[1] = kja_follow::float_bits(ps.velocity[1] / metres);
    st.reserved[2] = kja_follow::status_word(locoClass(ps), following ? s.followBranch : 0u, enemyMetres(e, s));
    KJA_DroidAI53Status(i,st);
    st.legs_anim = ps.legsAnim; st.torso_anim = ps.torsoAnim; st.saber_move = ps.saberMove;
    if(kja_npc_form::single(s.grant)&&!kja_companion::ally(s.grant)&&ps.weapon==WP_SABER
        &&ps.saberMove>=LS_A_TL2BR&&ps.saberMove<=LS_A_T2B){
        const unsigned bank=kja_npc_form::basic_slash_bank(ps.torsoAnim,BOTH_A1_T__B_,SABER_ANIM_GROUP_SIZE);
        if(bank&&!(s.loggedSaberAttackBanks&(1u<<bank))){
            s.loggedSaberAttackBanks|=1u<<bank;
            gi.Printf("NPCFORM222 attack id=%08x gen=%u epoch=%u requested=%u style=%d known=0x%x move=%d torso=%d bank=%u\n",
                s.id,s.generation,s.epoch,unsigned(s.grant.saber_style),ps.saberAnimLevel,
                ps.saberStylesKnown,ps.saberMove,ps.torsoAnim,bank);
        }
    }
    if(!KJA_Cr02Body(i))if(const int32_t bw=KJA_BrainStatusWord(i)){st.saber_move=bw;if(kja_eai05::decode(bw).atk==kja_eai05::A_ACTIVE)st.flags|=KJA_NPC_S_ATTACKING;}
    st.rank_applied = uint8_t(e->NPC->rank);
    st.defense_applied = uint8_t(ps.forcePowerLevel[FP_SABER_DEFENSE]);
    st.offense_applied = uint8_t(ps.forcePowerLevel[FP_SABER_OFFENSE]);
    st.levitation_applied = uint8_t(ps.forcePowerLevel[FP_LEVITATION]);
    KJA_Cr02Status(i, st); // dedicated Souls owner has final status/feet authority
    if(hull50Active(s))st.flags|=KJA_NPC_S_CREATUREHULL50;
    s.stasis.status(e,metres,st); // the K2-visible transform must match the held JA body, after every brain override
    // A choke-held body publishes the same frame's pose transform (render origin/yaw of this body) so the bridge's
    // validate_npc pairs the JA pose (13n: reject=transform on ~90 % of held frames), and GROUND from the one air/ground truth.
    kja_chokeair13o::stasis_status(i,s.id,s.stasis.active&&kja_stun::reaction(s.stasis.reason)==kja_stun::Choke,
        s.poseValid&&s.poseFrame==frame&&s.poseQpc==qpc,s.feet,s.yaw,s.reaction.air13o,uint32_t(KJA_NPC_S_GROUND),st);
    // Final same-frame pairing for ALL stasis/knockdown transitions, not just choke.
    // Never widen validate_npc: absent/invalid captures retain the legacy fallback.
    if(kja_groundclip13q_ja::on()&&(s.stasis.active||s.reaction.knockdown.phase||(st.flags&KJA_NPC_S_KNOCKDOWN))&&s.poseValid&&s.poseFrame==frame&&s.poseQpc==qpc){
        st.feet={s.feet[0],s.feet[1],s.feet[2]};st.yaw=s.yaw;
    }
    float carriedOrigin[3];
    if (s.poseValid && s.poseFrame == frame && s.poseQpc == qpc &&
        KJA_GripDrawOrigin(i,e,s.id,s.epoch,carriedOrigin)) {
        // The published bone packet already uses this collision-resolved body frame.
        st.feet = {s.feet[0],s.feet[1],s.feet[2]};
    }
    KJA_GripPlacement(i,st,!KJA_Cr02Body(i),ja.producer_session,metres);
    const bool bandon=!Q_stricmp(s.grant.npc_type,"bandon_tact01");
    const bool malak=!Q_stricmp(s.grant.npc_type,"desann_malak01");
    if(s.state==KJA_NPC_JA_ACTIVE&&(bandon||malak)&&s.grant.hp>0&&s.grant.max_hp>0){
        const int hp=s.grant.hp,maxHp=s.grant.max_hp;
        const int phase=malak&&hp*10<=maxHp*3?2:(hp*10<=maxHp*(bandon?6:7)?1:0);
        if(phase>s.testmap02Phase){
            s.testmap02Phase=phase;
            gi.Printf("TESTMAP02 phase id=%08x epoch=%u phase=%d hp=%d/%d\n",s.id,s.epoch,phase,hp,maxHp);
        }
    }
    caloPublish(i,s,qpc);
    dualAim163Publish(i,s,frame,qpc,st);
}
// Ledge jumps -----------
// KJA maps have no nav nodes: STEER::SafeToGoTo (g_navigator.cpp:4467) refuses |dz|>=50, and Jedi_ClearPathToSpot
// (AI_Jedi.cpp:834) reports "clear" once its sweep clears the edge and hits the enemy, so no stock jump trigger fires.
bool grounded(gentity_t* e) { // groundEntityNum is forced NONE every frame while K2 owns the player (kja_game.cpp:97)
    if (e->client && e->client->ps.groundEntityNum != ENTITYNUM_NONE) return true;
    vec3_t down = {e->currentOrigin[0], e->currentOrigin[1], e->currentOrigin[2] - 6};
    trace_t t; gi.trace(&t, e->currentOrigin, e->mins, e->maxs, down, e->s.number, MASK_PLAYERSOLID, G2_NOCOLLIDE, 0);
    return !t.startsolid && !t.allsolid && t.fraction < 1.f && t.plane.normal[2] >= 0.7f;
}
// Landing origins on the enemy's own surface, our side first (0,+-35,+-70,+-110,+-145,180 deg from enemy->self) at box
// gaps 2/12/26 u (Chebyshev: boxes never overlap). Box rests on a walkable face at his feet height +-STEPSIZE, the origin
// point is over solid (NPC_TryJump(pos) point-tests the ground, NPC_move.cpp:299-305), and he can see the spot.
int landings(gentity_t* self, gentity_t* en, vec3_t out[], int max) {
    vec3_t d = {self->currentOrigin[0] - en->currentOrigin[0], self->currentOrigin[1] - en->currentOrigin[1], 0};
    if (VectorNormalize(d) < 1.f) { d[0] = 1; d[1] = 0; }
    static const float angles[] = {0, 35, -35, 70, -70, 110, -110, 145, -145, 180}, gaps[] = {2, 12, 26};
    const float base = atan2f(d[1], d[0]), sep = self->maxs[0] + en->maxs[0];
    const float stand = en->currentOrigin[2] + en->mins[2] - self->mins[2]; // our origin z standing at his feet height
    int n = 0;
    for (float a : angles) for (float g : gaps) {
        if (n >= max) return n;
        const float th = base + DEG2RAD(a), cx = cosf(th), cy = sinf(th), k = (sep + g) / (fabsf(cx) > fabsf(cy) ? fabsf(cx) : fabsf(cy));
        vec3_t top = {en->currentOrigin[0] + cx * k, en->currentOrigin[1] + cy * k, stand + STEPSIZE}, bot = {top[0], top[1], stand - STEPSIZE};
        trace_t t; gi.trace(&t, top, self->mins, self->maxs, bot, self->s.number, self->clipmask | CONTENTS_BOTCLIP, G2_NOCOLLIDE, 0);
        if (t.startsolid || t.allsolid || t.fraction >= 1.f || t.plane.normal[2] < 0.7f) continue;
        if (t.entityNum < ENTITYNUM_WORLD && g_entities[t.entityNum].client) continue; // never land on a body
        vec3_t under = {t.endpos[0], t.endpos[1], t.endpos[2] + self->mins[2] - 8};
        trace_t u; gi.trace(&u, t.endpos, vec3_origin, vec3_origin, under, self->s.number, self->clipmask, G2_NOCOLLIDE, 0);
        if (u.startsolid || u.fraction >= 1.f) continue; // origin overhangs the edge
        trace_t v; gi.trace(&v, en->currentOrigin, vec3_origin, vec3_origin, t.endpos, en->s.number, MASK_SOLID, G2_NOCOLLIDE, 0);
        if (v.fraction < 1.f) continue; // wall between him and the spot
        VectorCopy(t.endpos, out[n]); out[n][2] += 1.f; ++n;
    }
    return n;
}
void jumpLog(Slot& s, int i, const char* why, int ok, float dz, float xy, bool attempt, const float* land = nullptr) {
    if (!attempt && why == s.jumpWhy && level.time < s.jumpLogAt) return; // gate reasons: on change or every 2 s
    s.jumpWhy = why; s.jumpLogAt = level.time + 2000;
    const playerState_t& ps = s.ent->client->ps;
    if (land) gi.Printf("ENEMY01 jump slot=%d reason=%s ok=%d dz=%.0f xy=%.0f lev=%d land=%.0f,%.0f,%.0f vz=%.0f fails=%u\n", i, why,
        ok, dz, xy, ps.forcePowerLevel[FP_LEVITATION], land[0], land[1], land[2], ps.velocity[2], s.jumpFails);
    else gi.Printf("ENEMY01 jump slot=%d reason=%s ok=%d dz=%.0f xy=%.0f lev=%d\n", i, why, ok, dz, xy, ps.forcePowerLevel[FP_LEVITATION]);
}
} // namespace

// ================================================================================================================
#include "kja_jetfall_game_v001.inl"

void KJA_NpcFrame(const kja_k2_block& input, float unitsPerMetre) {
    jetJka = input.combat_mode == KJA_COMBAT_ACTION && input.player_owner == KJA_OWNER_JA;
    configure();
    if (std::isfinite(unitsPerMetre) && unitsPerMetre > 0) metres = unitsPerMetre;
    if (lastLevelTime >= 0 && level.time + 1000 < lastLevelTime) { // new map: entities are gone, drop handles only
        for(int i=0;i<int(KJA_NPC_SLOTS);++i)KJA_GripForget(i);
        for (auto& s : slots) { s.stasis.release(nullptr,s.id,"map_reset");s.jetFlight = {};s.ent = nullptr; s.number = -1; s.npc = nullptr; if (s.state == KJA_NPC_JA_ACTIVE
            || s.state == KJA_NPC_JA_SPAWNING) { s.state = KJA_NPC_JA_RELEASED; s.reason = KJA_NPC_JR_STALE; } }
    }
    if (lastLevelTime >= 0 && level.time + 1000 < lastLevelTime) { playerReaction = {}; playerHeld = false; }
    lastLevelTime = level.time;
    {   const kja_throw_state t = kja_get_throw(&input); playerYield = kja_throw_busy(&t) != 0; }
    k2OwnsPlayer = input.player_owner == KJA_OWNER_K2; // Trail reset when a K2-owned period ends
    if(mappingFailed || !jetJka || !haveK2) ajFighter::remove();
    if (mappingFailed) { playerHeld = false; kja_stun_body::apply(&g_entities[0], 0, playerReaction); return; }
    if (!npcMap.open()) {
        ajFighter::remove();
        playerHeld = false; kja_stun_body::apply(&g_entities[0], 0, playerReaction);
        if (!npcMap.data) {
            char suffix[48] = {};
            const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
            if (n >= sizeof(suffix)) { mappingFailed = true; gi.Printf("ENEMY01 npc mapping disabled: bad suffix\n"); }
        }
        return; // creator still initializing, or not openable this frame
    }
    if (!ja.producer_session) {
        ja.producer_session = uint32_t(kja_npc::now()) ^ (GetCurrentProcessId() << 16) ^ 0x4e504332u;
        if (!ja.producer_session) ja.producer_session = 1;
        gi.Printf("ENEMY01 npc v2 mapping ready session=%08x\n", ja.producer_session);
    }
    kja_npc_k2 next;
    const bool npcCopied=kja_npc::read(npcMap.data->k2, next);
    if (npcCopied) { k2 = next; haveK2 = true; } else ++torn;
    const uint64_t t = kja_npc::now(), f = kja_npc::frequency();
    const uint32_t combatEpoch = KJA_CombatHostEpoch();
    // ENABLED is not required: with npc_takeover=0 every grant is FREE, and the player's K2-derived saber skill
    // (PLAYER_LEVELS) is still honoured. Freshness and the combat v4 host_epoch are (design 4.2 rule 3).
    kja_loadout controlled{};kja_get_loadout(&input,&controlled);
    const bool wasUsable141=usable;
    usable = haveK2 && kja_npc::fresh(k2.qpc, t, f) && k2.host_epoch && combatEpoch && k2.host_epoch == combatEpoch
        &&controlled.player_id==k2.player_id;
    if(wasUsable141!=usable)gi.Printf("NPCLEASE141 peer_transition session=%08x host=%u combat_host=%u host_frame=%u host_qpc=%llu ja_qpc=%llu player=%08x controlled=%08x usable=%d\n",
        ja.producer_session,k2.host_epoch,combatEpoch,k2.k2_frame,static_cast<unsigned long long>(k2.qpc),
        static_cast<unsigned long long>(t),k2.player_id,controlled.player_id,int(usable));
    force13read();
    KJA_BrainMotionRead();
    KJA_StealthFrame(k2,usable);
    KJA_GripFrame(input,k2,{usable,npcCopied,combatEpoch,controlled.player_id});
    KJA_GripCorpseAim(k2, ja.producer_session, KJA_RagdollEnabled());
    if (usable) {
        lastUsable = t; unusableSince = 0;
        for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) { slots[i].frozen = false; followSlot(i, k2.grants[i]); }
        jetPoll(t, f);
        kja_npc_cast_reply r;
        while (replyCursor.next(k2, r)) if (r.slot < KJA_NPC_SLOTS) reply(r.slot, r);
        ja.reply_seen = replyCursor.seen;
        playerProfile();
    } else {
        bool any = false;
        for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(slots[i].state==KJA_NPC_JA_ACTIVE&&live(slots[i]))
            KJA_GripBody(i,slots[i].ent,slots[i].grant,slots[i].reaction);
        for (auto& s : slots) if (s.state == KJA_NPC_JA_ACTIVE || s.state == KJA_NPC_JA_SPAWNING) {
            auto& kit=s.calo;
            if (kit.betaTarget && kit.kitAttack!=kja_calo::None) {
                if (dbg && dbg->integer)
                    gi.Printf("HUNTERFLIGHT186 cancel reason=peer_unusable host=%u actor=%08x gen=%u epoch=%u cue=%u target=%08x tgen=%u qpc=%llu\n",
                        k2.host_epoch,s.id,s.generation,s.epoch,kit.kitTell,kit.betaTarget,kit.betaTargetGen,
                        static_cast<unsigned long long>(t));
                // The incoming cue cannot span a frozen ownership interval.
                // Leave in-flight effects and their settlement with their existing owners.
                kit.kitAttack=kja_calo::None;
            }
            s.frozen = true;
            any = true;
        }
        // K2 silent (focus pause, autosave, long frame) = freeze only; releasing after 1 s booked
        // every owned ally/enemy as FAULT + 5 s backoff on K2's side. Fresh-but-unusable (host_epoch / player mismatch) keeps
        // the 1 s release, timed from its own first frame so a long stall plus one mismatched frame does not release at once.
        const bool k2Silent = !haveK2 || !kja_npc::fresh(k2.qpc, t, f);
        if (k2Silent) unusableSince = 0; else if (!unusableSince) unusableSince = t;
        const uint64_t limit = f * uint64_t(clampi(staleMs->integer, 250, 10000)) / 1000;
        const uint64_t cap = f * uint64_t(clampi(silentMs->integer, 0, 3600000)) / 1000;
        if (any && !k2Silent && t - unusableSince > limit) releaseAllLocal(KJA_NPC_JR_STALE);
        else if (any && k2Silent && cap && (!lastUsable || t - lastUsable > cap)) releaseAllLocal(KJA_NPC_JR_STALE);
        playerHeld = false;
        kja_stun_body::apply(&g_entities[0], 0, playerReaction);
    }
    if (usable && kja_forceai01::settings().enabled->integer) kja_forceai01::sync();
    ajFighter::frame(usable && jetJka && KJA_CombatActive());
    KJA_Cr02Frame(usable);
    mdrag13s1_ja::frame(usable,metres);
    for(auto& s:slots)if(live(s))s.stasis.maintain(s.ent); // creature placement must not retarget facing
    if (!lastPublish || t - lastPublish > f / 10) KJA_NpcPublish(lastFrame, t); // no render: keep handshakes alive
}

void KJA_NpcPublish(uint32_t frame, uint64_t qpc) {
    if (!npcMap.data || !ja.producer_session) return;
    const bool wasReady141=(ja.flags&kja_npclease141::Ready)!=0;
    const uint32_t previousHost141=ja.player.reserved;
    ja.qpc = qpc; ja.ja_frame = frame; ja.flags = KJA_NPC_J_ACTIVE;
    kja_npclease141::publish(ja,k2,usable&&kja_npc::fresh(k2.qpc,qpc,kja_npc::frequency()));
    if((ja.flags&kja_npclease141::Ready)&&(!wasReady141||previousHost141!=k2.host_epoch))
        gi.Printf("NPCLEASE141 ready host=%u session=%08x host_frame=%u host_qpc=%llu ja_frame=%u ja_qpc=%llu\n",
            k2.host_epoch,ja.producer_session,k2.k2_frame,static_cast<unsigned long long>(k2.qpc),
            frame,static_cast<unsigned long long>(qpc));
    if (KJA_RagdollEnabled()) ja.flags |= 0x1000u;
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) statusFor(i, frame, qpc, ja.status[i]);
    gentity_t* pl = &g_entities[0];
    if (pl->client) {
        const playerState_t& ps = pl->client->ps;
        ja.player.defense_applied = uint8_t(ps.forcePowerLevel[FP_SABER_DEFENSE]);
        ja.player.offense_applied = uint8_t(ps.forcePowerLevel[FP_SABER_OFFENSE]);
        ja.player.spskill_applied = uint8_t(clampi(g_spskill->integer, 0, 255));
        ja.player.flags = (playerHeld ? KJA_NPC_JP_HELD : 0u)
            | (PM_InKnockDown(const_cast<playerState_t*>(&ps)) ? KJA_NPC_JP_KNOCKDOWN : 0u);
    }
    ja.player.reserved = k2.host_epoch; // Qualify the existing down/get-up status echo
    ja.player.effects_seen = playerEffectsSeen; ja.player.player_blocks = playerBlocks;
    KJA_BrainMotionPublish(frame,qpc);
    ja.reserved[0]=kja_companion::Capability;
    const bool closeFollow = usable && followMode && followMode->integer == 1 && KJA_CompFollow01Enabled();
    ja.reserved[1] = closeFollow ? kja_compfollow_wire::Capability : 0;
    ja.reserved[2] = closeFollow && KJA_CompFollow01TrailClear(pl, metres) ? kja_compfollow_wire::TrailClear : 0;
    KJA_PublishGripPlacement();
    kja_npc::write(npcMap.data->ja, ja);
    lastPublish = kja_npc::now(); lastFrame = frame;
    if (dbg && dbg->integer && !(++publishes % 120)) {
        // The throttle only picks which lines print (status on a slot
        // state change or while the slot holds a JA NPC, ring on a counter change, one idle summary per 30 s with no NPC).
        kja_log08::SlotView view[KJA_NPC_SLOTS];
        for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) { const Slot& s = slots[i];
            view[i].id = s.id; view[i].state = s.state; view[i].reason = s.reason; view[i].held = s.held; view[i].frozen = s.frozen; }
        kja_log08::RingView ring; ring.torn = torn; ring.cast_dropped = castDropped; ring.reply_lost = replyCursor.lost;
        ring.player_blocks = playerBlocks; ring.usable = usable ? 1 : 0;
        const uint64_t freq = kja_npc::frequency();
        const kja_log08::Plan plan = logThrottle.tick(view, int(KJA_NPC_SLOTS), ring, freq ? kja_npc::now() * 1000 / freq : 0);
        for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) { const Slot& s = slots[i]; if (!s.id || !plan.slot[i]) continue;
            gi.Printf("ENEMY01 status slot=%d id=%08x state=%u reason=%u held=%d frozen=%d blocks=%u blocked_by_player=%u "
                "contacts=%u kicks=%u force=%u hp=%d\n", i, s.id, s.state, s.reason, s.held, s.frozen, s.naturalBlocks,
                s.blockedByPlayer, s.contactsOut, s.kicksOut, s.forceRequests, s.ent && live(s) ? s.ent->health : 0); }
        if (plan.ring)
            gi.Printf("ENEMY01 ring torn=%u cast_dropped=%u reply_lost=%u player_blocks=%u usable=%d\n", torn, castDropped,
                replyCursor.lost, playerBlocks, usable);
        if (plan.idle)
            gi.Printf("ENEMY01 idle slots=0 idle_s=%u log_lines_skipped=%u torn=%u cast_dropped=%u reply_lost=%u player_blocks=%u usable=%d\n",
                plan.idle_seconds, plan.suppressed, torn, castDropped, replyCursor.lost, playerBlocks, usable);
    }
}

void KJA_NpcClose() {
    ajFighter::remove();
    force13map.close();force13host={};for(auto& x:force13seen)x=0;force13epoch=0;for(auto& x:push13state)x={};
    KJA_Cr02Close();
    KJA_StealthClose();
    KJA_GripClose();
    releaseAllLocal(KJA_NPC_JR_OK);
    if (npcMap.data && ja.producer_session) { // tell K2 at once instead of waiting for staleness
        for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) statusFor(i, lastFrame, kja_npc::now(), ja.status[i]);
        ja.qpc = kja_npc::now(); ja.flags = 0; ja.reserved[0]=kja_companion::Capability;
    KJA_PublishGripPlacement();
    kja_npc::write(npcMap.data->ja, ja);
    }
    KJA_BrainMotionClose();
    npcMap.close();
    for (auto& s : slots) s = Slot{};
    k2 = {}; ja = {}; replyCursor = {}; haveK2 = usable = playerHeld = playerYield = false;
    logThrottle.reset();
    lastUsable = lastPublish = 0; playerEffects = playerEffectsSeen = playerEffectsEpoch = 0;
    appliedDef = appliedOff = appliedSkill = -1; lastLevelTime = -1;
}

// RANCOR02 is deliberately not native playerHeld, so normal ClientThink must call its counter handler.
void KJA_RancorCounterCmd(gentity_t* pl,usercmd_t* cmd){
    if(!playerHeld&&KJA_RancorCounterAllowed(pl))KJA_RancorCmd(pl,cmd);
    KJA_Cr02Cmd(pl,cmd); // Live player's actual attack command
}
#include "npc_ground_v001.inl"
#include "push_body262_decl_v001.h"
#include "npc_body262_v001.inl"
bool KJA_CreatureKnockHold(gentity_t* e){return knock01Hold(e);}
void KJA_NpcPlayerCmd(gentity_t* pl, usercmd_t* cmd) {
    KJA_Cr02Cmd(pl,cmd); // record a refused/buffered press before hold_input consumes it
    KJA_RancorCmd(pl,cmd);
    if(knock01Input(pl,cmd))return;
    if (!playerHeld || !pl || !pl->client) return;
    if (cmd) kja_stun::hold_input(*cmd);
    kja_stun_body::apply(pl, playerEffects, playerReaction, (uint64_t(k2.host_epoch) << 32) | k2.player.effects_revision);
}

bool KJA_NpcOwned(const gentity_t* ent) { return slotIndex(ent) >= 0; }
bool KJA_Aj328Body(const gentity_t* e){
    return e && e->inuse && e->NPC_type && !Q_stricmp(e->NPC_type,"aj328_reborn");
}
gentity_t* KJA_Aj328Fighter(){return ajFighter::usableRow()?ajFighter::body.ent:nullptr;}
uint32_t KJA_Aj328Ticket(){return ajFighter::usableRow()?ajFighter::row.ticket:0;}
bool KJA_Aj328Target(gentity_t* e){return ajFighter::target(e);}
void KJA_Aj328Hit(int damage){ajFighter::hit(damage);}
bool KJA_Aj328Incoming(kja_cb_event e,const kja_cb_k2& host){
    kja_cb::DamageRequest permission{};
    return ajFighter::usableRow() && kja_companion::direction(host,e.attacker,host.player_id)==2 &&
        (e.kind==KJA_CB_BLASTER? kja_enemy02::request(e,host,k2.grants,kja_npc::now(),kja_npc::frequency(),permission):
         kja_companion::request(e,host,k2.grants,kja_npc::now(),kja_npc::frequency(),permission));
}
bool KJA_Aj308Body(const gentity_t* ent) {
    if(!ent || !ent->inuse) return false;
    for(const auto& s:slots) if(s.ent==ent && begun(s) &&
       !Q_stricmpn(s.grant.npc_type,"reborn_aj271",sizeof("reborn_aj271"))) return true;
    return false;
}
bool KJA_Aj308Target(gentity_t* attacker,gentity_t* target) {
    const int i=slotIndex(attacker);
    if(!usable || i<0 || !target || !target->inuse || target->health<=0 ||
       target==attacker || target->s.number==0 || !KJA_Aj308Body(attacker) ||
       !KJA_NpcBody(target) || KJA_CompAlly(target) || !KJA_CompOpponents(attacker,target) ||
       !KJA_StealthAllows(attacker,target)) return false;
    const auto& s=slots[i]; const auto& g=s.grant;
    uint32_t id=0,gen=0;
    const uint32_t caster=g.reserved[2];
    return s.state==KJA_NPC_JA_ACTIVE && g.state==KJA_NPC_OWNED && kja_companion::ally(g) &&
        s.id==g.object_id && s.generation==g.generation && s.epoch==g.owner_epoch &&
        caster && caster!=0x7f000000u && caster!=0xffffffffu && caster!=s.id &&
        KJA_CompIdentity(target,id,gen) && id && gen && id!=caster && id!=s.id && id!=k2.player_id &&
        id==g.reserved[1] && gen==g.reserved[3];
}
bool KJA_NpcBody(const gentity_t* ent) {
    if (!ent) return false;
    for (auto& s : slots)
        if (s.ent == ent && (s.state == KJA_NPC_JA_SPAWNING || s.state == KJA_NPC_JA_ACTIVE) && begun(s)) return true;
    return false;
}
int KJA_NpcSlotOf(const gentity_t* ent) { return slotIndex(ent); }
int KJA_NpcSlotOfNumber(int number) {
    if (number <= 0 || number >= ENTITYNUM_WORLD) return -1;
    return slotIndex(&g_entities[number]);
}
bool KJA_NpcClaims(uint32_t id) {
    if (!id || id == KJA_ITEM_NONE) return false;
    for (auto& s : slots) if (s.id == id && (s.state == KJA_NPC_JA_SPAWNING || s.state == KJA_NPC_JA_ACTIVE)) return true;
    if (haveK2) for (auto& g : k2.grants) if (g.object_id == id && wants(g.state)) return true;
    return false;
}
// Every STASIS13K defense-off site (wp_saber / AI_Jedi / CB01) also covers the other K2-helpless states.
bool KJA_Stasis13KHeld(const gentity_t* ent) { const int i=slotIndex(ent);return i>=0&&(slots[i].stasis.active||kja_stunblock13o_ja::slot_on(i,ent)); }
bool KJA_StunBlock13O(const gentity_t* ent) { // (kja_stunblock_decl_STUNBLOCK13O_v001.h)
    if(!ent)return false;
    if(ent->s.number==0)return kja_stunblock13o_ja::player_on(ent,playerHeld,playerEffects);
    const int i=slotIndex(ent);return i>=0&&kja_stunblock13o_ja::slot_on(i,ent);
}
bool KJA_NpcHeld(const gentity_t* ent) { if(push13Flying(ent))return true; if(ent&&ent->s.number!=0&&KJA_RancorHeld(ent))return true; if (ent && ent->s.number == 0) return playerHeld; const int i = slotIndex(ent); return i >= 0 && (slots[i].held || slots[i].jetFlight.phase==kja_jetfall::Phase::Controlled); }
// graph: NAV::GoTo / FindPath could not route and STEER::SafeToGoTo failed beyond 400 u (NPCs stood, e.g. Duncan in the ring).
// g_main.cpp / g_navigator.cpp are prebuilt link objects 41 / 48 (no unit compiles them), so NAV57 lives here and uses only the
// public NAV API (declarations below match the exported symbols in the peer map). Once per area, when the JA player is in it
// and the area has no graph, waypoints are flood-filled over the walkable floor: lattice kja_nav57_step (default 90 u = 2.5 m
// at 36 u/m), widened x1.35 up to 3 times when the area exceeds kja_nav57_cap nodes. Seeds: the player, every client NPC and
// spawn points. A child is kept only on walkable floor (normal z >= 0.7) within 40 u of its parent height, when the stock
// SpawnedPoint start-solid box (20 x 60 u, MASK_NPCSOLID | BOTCLIP) is clear and the same box sweeps parent -> child with floor
// under every <= 80 u segment. Then the STOCK NAV::LoadFromEntitiesAndSaveToFile connects them (4 nearest, same floor, <= 500 u.
// PVS) and verifies every edge with its own traces (Phase III), builds regions and cells; CP_FindCombatPointWaypoints follows.
// Built per area at load, no cache (stock SAVE_LOAD = 0). FOLLOW02 breadcrumbs stay the backstop. kja_nav57 0 = as shipped.
// No new C runtime calls (K1 JA link rule): engine traces, cvars and Printf only.


namespace NAV {
typedef int TNodeHandle;
enum EPointType { PT_NONE = 0, PT_WAYNODE, PT_COMBATNODE, PT_GOALNODE, PT_MAX };
bool LoadFromEntitiesAndSaveToFile(const char* filename, int checksum);
void SpawnedPoint(gentity_t* ent, EPointType type);
TNodeHandle GetNearestNode(const vec3_t& position, TNodeHandle previous, TNodeHandle goal, int ignoreEnt, bool allowZOffset);
bool OnNeighboringPoints(TNodeHandle A, TNodeHandle B);
}
extern int giMapChecksum;
extern void CP_FindCombatPointWaypoints(void);
// (gameplay): lastFrame -> nav57LastFrame (unit 185 has an anonymous-namespace lastFrame)
namespace kja_nav57 {
enum { CAP_HARD = 960, MAX_SEEDS = 64, CELLS = 32, CELL_CAP = 55, MED_R = 20, MED_H = 60, EDGE_FLOOR = 60, EDGE_LEN = 500 };
static bool  armed = false;
static int   armTime = 0, nav57LastFrame = -1;
static char  lastMap[64] = {};
static float pts[CAP_HARD][3];
static int   handle[CAP_HARD];
static bool  keep[CAP_HARD];
static float sd[MAX_SEEDS][3];
static int   count = 0;
static float step = 90.f;
static bool  capped = false;
static float absf(float v) { return v < 0.f ? -v : v; }
static int cvarInt(const char* name, const char* def) { cvar_t* c = gi.cvar(name, def, 0); return c ? c->integer : 0; }
static bool floorAt(const float* above, float drop, float* out) {
    trace_t tr; vec3_t from = {above[0], above[1], above[2]}, mins = {-8.f, -8.f, 0.f}, maxs = {8.f, 8.f, 1.f}, end = {above[0], above[1], above[2] - drop};
    gi.trace(&tr, from, mins, maxs, end, ENTITYNUM_NONE, MASK_NPCSOLID & ~CONTENTS_BODY, (EG2_Collision)0, 0);
    if (tr.startsolid || tr.allsolid || tr.fraction >= 1.f || tr.plane.normal[2] < 0.7f) return false;
    out[0] = tr.endpos[0]; out[1] = tr.endpos[1]; out[2] = tr.endpos[2] + 24.f; // a standing origin (floor + 24)
    return true;
}
static bool sweep(const float* a, const float* b, int pass, int contents) {
    trace_t tr; vec3_t from = {a[0], a[1], a[2]}, to = {b[0], b[1], b[2]}, mins = {-float(MED_R), -float(MED_R), 0.f}, maxs = {float(MED_R), float(MED_R), float(MED_H)};
    gi.trace(&tr, from, mins, maxs, to, pass, contents, (EG2_Collision)0, 0);
    return !tr.allsolid && !tr.startsolid && tr.fraction >= 1.f;
}
static bool clearAt(const float* p) { // the stock SpawnedPoint CHECK_START_SOLID test: MoveTrace(p, p+5z, medium box, ent 0, BOTCLIP, no retry)
    const float up[3] = {p[0], p[1], p[2] + 5.f};
    return sweep(p, up, 0, MASK_NPCSOLID | CONTENTS_BOTCLIP);
}
static bool reach(const float* a, const float* b) {
    if (!sweep(a, b, ENTITYNUM_NONE, (MASK_NPCSOLID | CONTENTS_BOTCLIP) & ~CONTENTS_BODY)) return false;
    const float dx = b[0] - a[0], dy = b[1] - a[1], d2 = dx * dx + dy * dy;
    int n = 1; while (n < 8 && float(n * 80) * float(n * 80) < d2) ++n;
    for (int k = 1; k < n; ++k) {
        const float f = float(k) / float(n); const float m[3] = {a[0] + dx * f, a[1] + dy * f, a[2] + (b[2] - a[2]) * f}; float fl[3];
        if (!floorAt(m, 24.f + float(EDGE_FLOOR), fl)) return false; // no hole or ledge under the edge
    }
    return true;
}
static bool nearAny(const float* p, float r) {
    for (int i = 0; i < count; ++i)
        if (absf(pts[i][0] - p[0]) < r && absf(pts[i][1] - p[1]) < r && absf(pts[i][2] - p[2]) < 48.f) return true;
    return false;
}
static float radiusAt(const float* p) { // stock waypoint_getRadius is static in g_nav.cpp: same idea, 8 directions, 256 u
    static const float dir[8][2] = {{1,0},{.7071f,.7071f},{0,1},{-.7071f,.7071f},{-1,0},{-.7071f,-.7071f},{0,-1},{.7071f,-.7071f}};
    float best = 256.f; vec3_t from = {p[0], p[1], p[2]}, mins = {-2.f, -2.f, 0.f}, maxs = {2.f, 2.f, 2.f};
    for (int d = 0; d < 8; ++d) {
        trace_t tr; vec3_t end = {p[0] + dir[d][0] * 256.f, p[1] + dir[d][1] * 256.f, p[2]};
        gi.trace(&tr, from, mins, maxs, end, ENTITYNUM_NONE, MASK_NPCSOLID & ~CONTENTS_BODY, (EG2_Collision)0, 0);
        if (tr.fraction * 256.f < best) best = tr.fraction * 256.f;
    }
    return best + 15.f; // + DEFAULT_MAXS_0, as the stock waypoint radius (>= 20 keeps human-size edges)
}
static void flood(int ns, int cap) {
    count = 0; capped = false;
    for (int s = 0; s < ns && count < cap; ++s)
        if (!nearAny(sd[s], step * 0.6f)) { pts[count][0] = sd[s][0]; pts[count][1] = sd[s][1]; pts[count][2] = sd[s][2]; ++count; }
    static const int dxy[8][2] = {{1,0},{0,1},{-1,0},{0,-1},{1,1},{-1,1},{-1,-1},{1,-1}};
    for (int i = 0; i < count && !capped; ++i)
        for (int d = 0; d < 8; ++d) {
            const float above[3] = {pts[i][0] + dxy[d][0] * step, pts[i][1] + dxy[d][1] * step, pts[i][2] + 24.f}; float c[3];
            if (!floorAt(above, 24.f + 24.f + 40.f, c) || absf(c[2] - pts[i][2]) > 40.f || nearAny(c, step * 0.6f) ||
                !clearAt(c) || !reach(pts[i], c)) continue;
            if (count >= cap) { capped = true; break; }
            pts[count][0] = c[0]; pts[count][1] = c[1]; pts[count][2] = c[2]; ++count;
        }
}
static void build(gentity_t* pl) {
    const int t0 = gi.Milliseconds();
    int cap = cvarInt("kja_nav57_cap", "900"); if (cap < 64) cap = 64; if (cap > CAP_HARD) cap = CAP_HARD;
    int st = cvarInt("kja_nav57_step", "90"); if (st < 48) st = 48; if (st > 240) st = 240;
    const NAV::TNodeHandle had = NAV::GetNearestNode(pl->currentOrigin, 0, 0, ENTITYNUM_NONE, false);
    if (had > 0) { gi.Printf("NAV57 skipped area=%s reason=map_graph node=%d\n", level.mapname, had); return; }
    int ns = 0;
    for (int e = 0; e < MAX_GENTITIES && ns < MAX_SEEDS; ++e) {
        gentity_t* ent = &g_entities[e];
        if (!ent->inuse) continue;
        const bool spawnPt = ent->classname && (!Q_stricmp(ent->classname, "info_player_start") || !Q_stricmp(ent->classname, "info_player_deathmatch"));
        if (!(ent->client && ent->health > 0) && !spawnPt) continue;
        const float above[3] = {ent->currentOrigin[0], ent->currentOrigin[1], ent->currentOrigin[2] + 8.f};
        if (floorAt(above, 160.f, sd[ns]) && clearAt(sd[ns])) ++ns;
    }
    step = float(st); int attempts = 0;
    for (;;) {
        ++attempts; flood(ns, cap);
        if (!capped || attempts >= 4 || step * 1.35f > 240.f) break;
        step *= 1.35f;
    }
    // stock cells hold 60 nodes each (32 x 32 over the node bounds): never let one overflow (fill_cells_nodes stops filling)
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
    for (int i = 0; i < count; ++i) for (int a = 0; a < 2; ++a) { if (pts[i][a] < lo[a]) lo[a] = pts[i][a]; if (pts[i][a] > hi[a]) hi[a] = pts[i][a]; }
    static unsigned char cell[CELLS][CELLS];
    for (int x = 0; x < CELLS; ++x) for (int y = 0; y < CELLS; ++y) cell[x][y] = 0;
    int dropped = 0;
    for (int i = 0; i < count; ++i) {
        int cx = int((pts[i][0] - lo[0]) / (hi[0] - lo[0] + 1.f) * CELLS), cy = int((pts[i][1] - lo[1]) / (hi[1] - lo[1] + 1.f) * CELLS);
        if (cx < 0) cx = 0; if (cx >= CELLS) cx = CELLS - 1; if (cy < 0) cy = 0; if (cy >= CELLS) cy = CELLS - 1;
        keep[i] = cell[cx][cy] < CELL_CAP; if (keep[i]) ++cell[cx][cy]; else ++dropped;
    }
    int added = 0;
    gentity_t* t = count > 3 ? G_Spawn() : nullptr; // one scratch entity for every point (SpawnedPoint reads origin / radius / flags / names)
    if (t) {
        t->classname = "kja_nav57"; t->spawnflags = 0;
        for (int i = 0; i < count; ++i) {
            handle[i] = 0;
            if (!keep[i]) continue;
            t->currentOrigin[0] = pts[i][0]; t->currentOrigin[1] = pts[i][1]; t->currentOrigin[2] = pts[i][2];
            t->radius = radiusAt(pts[i]); t->waypoint = 0;
            NAV::SpawnedPoint(t, NAV::PT_WAYNODE);
            if (t->waypoint > 0) { handle[i] = t->waypoint; ++added; }
        }
        G_FreeEntity(t);
    }
    const int seedMs = gi.Milliseconds() - t0;
    if (added <= 3) {
        gi.Printf("NAV57 graph area=%s nodes=%d (pth=0 wok=%d) edges=0 seeds=%d reason=too_few\n", level.mapname, added, added, ns);
        return;
    }
    const int t1 = gi.Milliseconds();
    NAV::LoadFromEntitiesAndSaveToFile(level.mapname, giMapChecksum); // stock connect: edges verified by its own traces
    CP_FindCombatPointWaypoints();
    const int connectMs = gi.Milliseconds() - t1;
    int edges = 0, islands = 0;
    for (int i = 0; i < count; ++i) {
        if (!handle[i]) continue;
        int mine = 0;
        for (int j = 0; j < count; ++j) {
            if (j == i || !handle[j] || absf(pts[j][2] - pts[i][2]) > float(EDGE_FLOOR) ||
                absf(pts[j][0] - pts[i][0]) > float(EDGE_LEN) || absf(pts[j][1] - pts[i][1]) > float(EDGE_LEN)) continue;
            if (NAV::OnNeighboringPoints(handle[i], handle[j])) { ++mine; if (j > i) ++edges; }
        }
        if (!mine) ++islands;
    }
    const NAV::TNodeHandle at = NAV::GetNearestNode(pl->currentOrigin, 0, 0, ENTITYNUM_NONE, false);
    gi.Printf("NAV57 graph area=%s nodes=%d (pth=0 wok=%d) edges=%d islands=%d seeds=%d step_u=%.0f attempts=%d capped=%d "
        "cell_dropped=%d player_node=%d seed_ms=%d connect_ms=%d build=per_area_load cache=0\n", level.mapname, added, added, edges,
        islands, ns, step, attempts, int(capped), dropped, at, seedMs, connectMs);
}
} // namespace kja_nav57

// Called from KJA_NpcFrozen (G_RunFrame, every in-use entity): runs once per frame. A new area (map name or frame counter reset)
// arms one build; it runs kja_nav57_delay_ms (1500) after the area starts, once the JA player entity is in use.
static void KJA_Nav57Tick() {
    using namespace kja_nav57;
    if (level.framenum == nav57LastFrame) return;
    const bool fresh = level.framenum < nav57LastFrame || Q_stricmp(lastMap, level.mapname) != 0;
    nav57LastFrame = level.framenum;
    if (fresh) {
        Q_strncpyz(lastMap, level.mapname, sizeof(lastMap));
        armed = cvarInt("kja_enable", "0") && cvarInt("kja_nav57", "1") && Q_stricmpn(level.mapname, "kja_", 4) == 0;
        armTime = level.time;
        if (armed) gi.Printf("NAV57 armed area=%s step_u=%d cap=%d\n", level.mapname, cvarInt("kja_nav57_step", "90"), cvarInt("kja_nav57_cap", "900"));
    }
    if (!armed || level.time < armTime + cvarInt("kja_nav57_delay_ms", "1500")) return;
    gentity_t* pl = &g_entities[0];
    if (!pl->inuse || !pl->client) {
        if (level.time > armTime + 120000) { armed = false; gi.Printf("NAV57 skipped area=%s reason=no_player\n", level.mapname); }
        return;
    }
    armed = false;
    build(pl);
}
// end NAV57 -------------------------------------------------------------------------------------------------------------
bool KJA_NpcFrozen(const gentity_t* ent) {
    KJA_Nav57Tick(); // Once per frame, one graph build per KJA area
    if(push13Flying(ent))return true;
    if(KJA_RancorHeld(ent))return true;
    const int i = slotIndex(ent); return i >= 0 && (slots[i].held || slots[i].frozen || KJA_Cr02Body(i));
}
bool KJA_SaberNonBlocking(const gentity_t* ent) {
    if(KJA_RancorHeld(ent))return true;
    if (!ent) return false;
    if (ent->s.number == 0) return playerHeld || playerYield; // stasis on the player; THROWNATIVE yield
    const int i = slotIndex(ent); return i >= 0 && slots[i].held;
}
uint8_t KJA_NpcLethality() { return (k2.flags & KJA_NPC_K_ENABLED) ? kja_leth::sanitize(k2.player.reserved8) : uint8_t(0); }
bool KJA_NpcTargetSlot(int slot, gentity_t*& ent, uint32_t& id, uint32_t& generation) {
    if (slot < 0 || slot >= int(KJA_NPC_SLOTS)) return false;
    Slot& s = slots[slot];
    if (s.state != KJA_NPC_JA_ACTIVE || !live(s)) return false;
    ent = s.ent; id = s.id; generation = s.generation; return true;
}
bool KJA_NpcAttackInfo(const gentity_t* ent, kja_npc_attack& out) {
    const int i = slotIndex(ent);
    if (i < 0) return false;
    const Slot& s = slots[i];
    out.slot = i; out.id = s.id; out.generation = s.generation; out.revision = s.grant.loadout_revision;
    out.flags = s.grant.flags; out.right = s.grant.right; out.left = s.grant.left;
    out.owner_epoch=s.epoch;memcpy(out.ranged_policy,s.grant.reserved,sizeof(out.ranged_policy));
    return true;
}
void KJA_NpcCount(int slot, int counter) {
    if (slot < 0 || slot >= int(KJA_NPC_SLOTS)) return;
    Slot& s = slots[slot];
    switch (counter) {
    case KJA_NPC_CNT_NATURAL_BLOCK: ++s.naturalBlocks; break;
    case KJA_NPC_CNT_BLOCKED_BY_PLAYER: ++s.blockedByPlayer; break;
    case KJA_NPC_CNT_CONTACT: ++s.contactsOut; break;
    case KJA_NPC_CNT_KICK: ++s.contactsOut; ++s.kicksOut; break;
    default: break;
    }
}
void KJA_NpcCountPlayerBlock() { ++playerBlocks; }
void KJA_NpcKilled(uint32_t id, uint32_t generation) {
    for (int i = 0; i < int(KJA_NPC_SLOTS); ++i) {
        Slot& s = slots[i];
        if (s.id != id || s.generation != generation || (s.state != KJA_NPC_JA_ACTIVE && s.state != KJA_NPC_JA_SPAWNING)) continue;
        if(KJA_GripKilled(s.ent))return; // K2 death stands; gravity landing precedes body disposal.
        gi.Printf("ENEMY01 release slot=%d id=%08x reason=killed_verdict\n", i, id);
        freeBody(s); s.state = KJA_NPC_JA_RELEASED; s.reason = KJA_NPC_JR_OK;
    }
}

bool KJA_NpcForceAllowed(gentity_t* self, int p) {
    const int i = slotIndex(self);
    if (i < 0) return true; // non-owned NPCs: unchanged
    Slot& s = slots[i];
    if (p < 0 || p >= NUM_FORCE_POWERS) return false;
    if (s.held || s.frozen) return false; // STUN01 includes levitation and saber powers
    if (p == FP_SABER_DEFENSE || p == FP_SABER_OFFENSE) return true;
    if (p == FP_LEVITATION) return s.grant.force_level[p]>0
        &&(!profileForceJump(s.grant)||self->client->ps.forcePowerLevel[p]>0);
    if (s.held || s.frozen) return false;
    if(!kja_npc_core::self_power(uint32_t(p))&&(!self->enemy||!KJA_StealthAllows(self,self->enemy)))return false;
    if(p==FP_SABERTHROW&&KJA_OriginalSaberThrow()){
        if(usable&&(k2.flags&KJA_NPC_K_FORCE)&&(s.grant.flags&KJA_NPC_G_FORCE)
            &&(s.grant.force_mask&(1u<<p))&&s.force.may_request(p,level.time))request(s,i,p);
        return false; // one asynchronous K2 cast, no JA entity or JA throw pose
    }
    if (s.force.leased(p, level.time)) return true;
#if defined(KJA_K1_CAMPAIGN)
    const bool malak=!Q_stricmp(s.grant.npc_type,"desann_malak01");
    const bool bandon=!Q_stricmp(s.grant.npc_type,"bandon_tact01");
    const bool timed=(malak&&gi.cvar("kja_v105_malak", "1", CVAR_ARCHIVE)->integer)||
                     (bandon&&gi.cvar("kja_v105_bandon", "1", CVAR_ARCHIVE)->integer);
    if(timed&&level.time<s.bossForceAt)return false;
    // The JA AI decides when and what; K2 decides whether. Ask, and let the AI's own timers retry.
    if (usable && (k2.flags & KJA_NPC_K_FORCE) && (s.grant.flags & KJA_NPC_G_FORCE) && (s.grant.force_mask & (1u << p))
        && s.force.may_request(p, level.time)&&request(s,i,p)&&timed){
        const bool urgent=bandon
            ?s.grant.hp*10<=s.grant.max_hp*6
            :(!Q_stricmp(level.mapname,"kja_k1_lev_m40ac")
                ?s.grant.hp*10<=s.grant.max_hp*7:s.grant.hp<=200);
        const int skill=g_spskill?clampi(g_spskill->integer,0,2):1;
        s.bossForceAt=level.time+(urgent?4600:6400)-skill*550;
        gi.Printf("K1BOSS01 force_request id=%08x power=%d pressure=%d skill=%d next=%d\n",
            s.id,p,int(urgent),skill,s.bossForceAt);
    }
#else
    const bool bandon=!Q_stricmp(s.grant.npc_type,"bandon_tact01");
    const bool malak=!Q_stricmp(s.grant.npc_type,"desann_malak01");
    const bool duel=bandon||malak;
    if(duel&&level.time<s.bossForceAt)return false;
    // The JA AI decides when and what; K2 decides whether. Ask, and let the AI's own timers retry.
    if (usable && (k2.flags & KJA_NPC_K_FORCE) && (s.grant.flags & KJA_NPC_G_FORCE) && (s.grant.force_mask & (1u << p))
        && s.force.may_request(p, level.time)&&request(s,i,p)&&duel){
        const int skill=g_spskill?clampi(g_spskill->integer,0,2):1;
        const int delay=s.testmap02Phase==2?3400:s.testmap02Phase==1?4600:6400;
        s.bossForceAt=level.time+delay-skill*550;
    }
#endif
    return false;
}
bool KJA_ForceAi01Think(gentity_t* actor, usercmd_t* cmd) {
    const int i = slotIndex(actor);
    return cmd && i >= 0 && kja_forceai01::managed(slots[i], i)
        && kja_forceai01::think(slots[i], i, *cmd, request);
}

extern void KJA_DuelFxCancel(gentity_t*);
#include "kja_stealth_SABER53_v001.inl"
void KJA_NpcForceStarted(gentity_t* self, int p) { KJA_DuelFxCancel(self); const int i = slotIndex(self); if (i >= 0) slots[i].force.consume(p); }
bool KJA_NpcForceTarget(gentity_t* self, gentity_t*, int) { return slotIndex(self) >= 0; } // K2 applies the results
bool KJA_NpcDeferPush(gentity_t* self, gentity_t* target, bool pull) {
    if(!pull&&push13cv&&push13cv->integer&&force13host.pushdist&&slotIndex(self)>=0&&target&&(target->s.number==0||slotIndex(target)>=0))return true; // all K2-owned victims wait for their own applied-effect receipt
    const int i = slotIndex(self);
    if(i<0||!target)return false;
    if(target->s.number!=0){uint32_t id=0,gen=0;return KJA_CompIdentity(target,id,gen);}
    Slot& s = slots[i];
    VectorSubtract(target->currentOrigin, self->currentOrigin, s.pushDir);
    if (pull) VectorScale(s.pushDir, -1, s.pushDir);
    VectorNormalize(s.pushDir);
    s.pushRecorded = true; s.pushPull = pull;
    return true; // no JA push/pull on the player until K2's EFFECT
}
bool KJA_NpcDeferGrip(gentity_t* self, gentity_t* target) {
    const int i = slotIndex(self);
    if(i<0||!target)return false;
    if(target->s.number!=0){uint32_t id=0,gen=0;return KJA_CompIdentity(target,id,gen);}
    NPC_SetAnim(self, SETANIM_TORSO, BOTH_FORCEPUSH, SETANIM_FLAG_OVERRIDE | SETANIM_FLAG_HOLD);
    return true; // K2's grip/stasis arrives as the HELPLESS hold
}
// Enemy feet higher than a step (or
// lower than a drop) and within reach: hand a landing origin on his surface to JKA's NPC_TryJump(pos) (arc solver, flip.
// jump sound, PMF_JUMPING, wall back-off). True = launched or backing off, so Jedi_Combat returns.
static bool tryLedgeJump(gentity_t* self, bool weaponProfile) {
    const int i = slotIndex(self);
    if (i < 0 || self != NPC) return false; // non-owned NPCs: stock JKA
    configure();
    Slot& s = slots[i]; gNPC_t* npc = self->NPC; playerState_t& ps = self->client->ps; gentity_t* en = self->enemy;
    if (s.jumpPending && !npc->jumpBackupTime) { // NPC_JumpBackingUp (NPC.cpp:1867) retried after its 1 s back-off
        s.jumpPending = false; const bool ok = npc->jumpTime != 0; s.jumpFails = ok ? 0 : s.jumpFails + 1;
        jumpLog(s, i, "backup_retry", ok, 0, 0, true, npc->jumpDest);
    }
    if (npc->jumpTime || npc->jumpBackupTime || !jumpOn->integer || !en || !en->client || en->health <= 0) return false;
    const float dz = (en->currentOrigin[2] + en->mins[2]) - (self->currentOrigin[2] + self->mins[2]); // feet to feet
    const float xy = DistanceHorizontal(self->currentOrigin, en->currentOrigin);
    const bool up = dz > jumpUp->value, down = dz < -jumpDown->value;
    if (!down) s.jumpBelowSince = 0; else if (!s.jumpBelowSince) s.jumpBelowSince = level.time;
    if (!up && !down) return false;
    const int lev = clampi(ps.forcePowerLevel[FP_LEVITATION], 0, 3);
    const char* why = nullptr;
    if (!lev) why = "no_levitation"; // No authorized Jump rank
    else if (xy > jumpXY->value) why = "too_far";
    else if (up && dz > forceJumpHeightMax[lev] - 8) why = "too_high"; // lev 1/2/3 = 130/226/418 u
    else if (npc->scriptFlags & SCF_NO_ACROBATICS) why = "no_acrobatics";
    else if (s.held || ps.groundEntityNum == ENTITYNUM_NONE || PM_InKnockDown(&ps) || PM_InRoll(&ps)) why = "not_ready";
    else if (!grounded(en)) why = "enemy_air"; // never chase a hop
    else if (down && level.time - s.jumpBelowSince < 500) why = "settle"; // he must stay down 0.5 s
    if (why) { jumpLog(s, i, why, 0, dz, xy, false); return false; }
    if (level.time < s.jumpEvalAt || level.time < npc->jumpNextCheckTime) return false; // quiet: attempt cadence
    s.jumpEvalAt = level.time + clampi(jumpMs->integer, 250, 10000);
    vec3_t spots[6]; const int n = landings(self, en, spots, 6);
    if (!n) { ++s.jumpFails; jumpLog(s, i, "no_landing", 0, dz, xy, true); return false; }
    const int k = int(s.jumpFails % uint32_t(n)); // a refused arc tries the next spot next time
    if(weaponProfile&&!KJA_VertNpcJumpPointAllowed(self,spots[k])){
        ++s.jumpFails;
        jumpLog(s,i,"no_jump_zone",false,dz,xy,true,spots[k]);
        return false;
    }
    npc->scriptFlags |= SCF_NAV_CAN_JUMP; // NPC_CanTryJump gate (NPC_move.cpp:275)
    const qboolean ok = NPC_TryJump(spots[k], jumpXY->value + 64.f, -1000.f);
    if(weaponProfile)npc->scriptFlags&=~SCF_NAV_CAN_JUMP;
    const bool backup = ok && npc->jumpBackupTime > level.time; // wall within 34 u: JKA backs off 1 s, then retries
    if (backup) s.jumpPending = true; else s.jumpFails = ok ? 0 : s.jumpFails + 1;
    jumpLog(s, i, backup ? "backup" : up ? "up" : "down", ok && !backup, dz, xy, true, spots[k]);
    return ok != qfalse;
}
bool KJA_NpcLedgeJump(gentity_t* self) {
    const int i=slotIndex(self);
    if(i>=0&&profileForceJump(slots[i].grant))return false; // handled before weapon tactics
    return tryLedgeJump(self,false);
}

bool KJA_NpcProfileForceJump(gentity_t* self, bool allow) {
    const int i=slotIndex(self);
    if(i<0||self!=NPC||!self->client||!self->NPC||!profileForceJump(slots[i].grant))return false;
    Slot& s=slots[i];
    auto& ps=self->client->ps;
    auto* npc=self->NPC;
    allow=allow&&usable&&!s.held&&!s.frozen&&TIMER_Done(self,"DEMP2_StunTime")
        &&!kja_echani::stand_down(s.grant);
    if(allow&&NPC_Jumping())return true;
    configure();
    const bool ready=allow&&jumpOn->integer
        &&!(npc->scriptFlags&(SCF_NO_ACROBATICS|SCF_PILOT))
        &&self->enemy&&self->enemy->client&&self->enemy->health>0&&KJA_StealthAllows(self,self->enemy)
        &&ps.groundEntityNum!=ENTITYNUM_NONE&&!PM_InKnockDown(&ps)&&!PM_InRoll(&ps)
        &&KJA_VertNpcJumpPointAllowed(self,self->currentOrigin)&&WP_ForcePowerUsable(self,FP_LEVITATION,0);
    if(s.jumpPending&&npc->jumpBackupTime){
        if(ready&&KJA_VertNpcJumpPointAllowed(self,npc->jumpDest)){
            npc->scriptFlags|=SCF_NAV_CAN_JUMP;
            const bool handled=NPC_JumpBackingUp()!=qfalse;
            npc->scriptFlags&=~SCF_NAV_CAN_JUMP;
            return handled;
        }
        npc->jumpBackupTime=0;
        s.jumpPending=false;
    }
    return ready&&tryLedgeJump(self,true);
}
bool KJA_NpcClampStyle(gentity_t* self, int newLevel) {
    const int i = slotIndex(self);
    if (i < 0) return false;
    playerState_t& ps = self->client->ps;
    const int lvl = clampi(newLevel, SS_FAST, SS_STAFF);
    if (ps.saberStylesKnown & (1 << lvl)) ps.saberAnimLevel = lvl;
    else if (!(ps.saberStylesKnown & (1 << ps.saberAnimLevel))) ps.saberAnimLevel = clampi(slots[i].grant.saber_style, SS_FAST, SS_STAFF);
    return true; // K2's style set wins over the Reborn rank rules
}

bool KJA_NpcPoseInfo(int slot, kja_npc_pose_info& out) {
    if (slot < 0 || slot >= int(KJA_NPC_SLOTS)) return false;
    Slot& s = slots[slot];
    if (s.state != KJA_NPC_JA_ACTIVE || !live(s)) return false;
    out.ent = s.ent; out.id = s.id; out.epoch = s.epoch; return true;
}
void KJA_NpcPosePublished(int slot, const float feet[3], float yaw, bool valid, uint32_t frame, uint64_t qpc) {
    if (slot < 0 || slot >= int(KJA_NPC_SLOTS)) return;
    Slot& s = slots[slot];
    s.feet[0] = feet[0]; s.feet[1] = feet[1]; s.feet[2] = feet[2]; s.yaw = yaw; s.poseValid = valid;
    s.poseFrame = frame; s.poseQpc = qpc;
}

// Stock Stormtrooper AI keeps aim/fire/behavior decisions. This small
// terrain adapter supplies cover/strafe goals where a converted module has no
// authored JKA combat points. Every candidate is capsule-, floor- and sight-tested.
bool KJA_Mdcomp13s1Pick(gentity_t* e,gentity_t*& out){return mdcomp13s1_ja::pick(e,out);}
bool KJA_CompAlly(const gentity_t* e){const int i=slotIndex(e);return i>=0&&kja_companion::ally(slots[i].grant);}
// Put the template movement stats back whenever FOLLOW02 stops steering this ally
// (combat handoff, solo/stock mode, K2 block unusable): catch-up runSpeed must not leak into JKA combat (FOLLOW_PLAN
// 1003-1005; configureOwned never reset them). The follow log shows each restore.
static void followRestore(int i,const char* why){
    Slot& s=slots[i];
    if(!s.tplValid||!s.ent||!s.ent->NPC)return;
    gNPC_t* n=s.ent->NPC;
    const kja_follow::Stats t=kja_follow::apply_stats(s.tpl,nullptr,metres);
    const int run=int(t.run_speed+.5f),walk=int(t.walk_speed+.5f);
    const bool changed=n->stats.runSpeed!=run||n->stats.walkSpeed!=walk||n->stats.yawSpeed!=t.yaw_speed;
    if(!changed&&!s.followStats)return;
    const int wasRun=n->stats.runSpeed;const float wasYaw=n->stats.yawSpeed;
    n->stats.runSpeed=run;n->stats.walkSpeed=walk;n->stats.yawSpeed=t.yaw_speed;
    if(s.followStats)KJA_Follow02Forget(i); // the trail/target is stale after combat: start the State fresh
    s.followStats=false;
    // 'restore' token so the UA harness restore_lines count (grep -ci restor) sees it.
    if(followLog&&followLog->integer)gi.Printf("COMP01 follow02 restore id=%08x handoff=%s run=%d->%d walk=%d yaw=%.0f->%.0f\n",
        s.id,why,wasRun,run,walk,wasYaw,t.yaw_speed);
}
// An ordered target retains its existing priority. Autonomous targets must stay relevant to the group.
static bool aj328Range(gentity_t* e,gentity_t* enemy){
    const auto& leader = g_entities[0];
    const float partyRange = Distance(leader.currentOrigin, enemy->currentOrigin) / metres;
    const float allyRange = Distance(e->currentOrigin, enemy->currentOrigin) / metres;
    if (partyRange <= 9.f || (enemy->enemy == e && allyRange <= 5.f)) return true;
    if (partyRange > 22.f || allyRange > 16.f) return false;
    vec3_t from, to;
    CalcEntitySpot(e, SPOT_HEAD, from);
    CalcEntitySpot(enemy, SPOT_HEAD, to);
    trace_t sight;
    gi.trace(&sight, from, nullptr, nullptr, to, e->s.number, MASK_SOLID, G2_NOCOLLIDE, 0);
    return !sight.startsolid && !sight.allsolid && sight.fraction >= 1.f;
}
bool KJA_Aj328Audience(gentity_t* observer,gentity_t* target){
    if(KJA_Aj328Body(observer))return observer==KJA_Aj328Fighter() && ajFighter::target(target) && aj328Range(observer,target);
    uint32_t id=0,gen=0;
    return target==KJA_Aj328Fighter() && ajFighter::target(observer) && KJA_NpcOwned(observer) &&
        KJA_CompIdentity(observer,id,gen) && aj328::hostileToCaster(ajFighter::witness,id,gen);
}
static bool closeFollowEnemy(gentity_t* e, gentity_t* enemy) {
    if (!enemy || !enemy->inuse || enemy->health <= 0 ||
        !KJA_CompOpponents(e, enemy) || !KJA_StealthAllows(e, enemy)) return false;
    return aj328Range(e,enemy);
}
bool KJA_CompFollow01AutoTarget(gentity_t* e, gentity_t* enemy) {
    if(KJA_Aj328Body(e))return ajFighter::target(enemy) && closeFollowEnemy(e,enemy);
    const int i = slotIndex(e);
    if (i < 0 || !usable || !kja_companion::ally(slots[i].grant) ||
        !followMode || followMode->integer != 1 || !KJA_CompFollow01Enabled() ||
        k2.reserved[1] || mdcomp13s1_ja::hold(e)) return true;
    const unsigned party = kja_follow::slot_bits(k2.reserved[3], unsigned(i)) & kja_follow::PARTY_INDEX_MASK;
    return (party != 1 && party != 2) || closeFollowEnemy(e, enemy);
}
bool KJA_CompFollow(gentity_t* e){
    if(KJA_Aj328Body(e)){
        if(!ajFighter::usableRow() || e!=ajFighter::body.ent)return true;
        if(e->enemy && !KJA_CompFollow01AutoTarget(e,e->enemy))G_ClearEnemy(e);
        if(!e->enemy){auto* target=KJA_CompEnemyFor(e);if(target)G_SetEnemy(e,target);}
        if(e->enemy)return false; // stock Jedi pursuit, attack and defense
        e->client->leader=&g_entities[0];NPC_BSFollowLeader();return true;
    }
    const int i=slotIndex(e); // Slot first, so an ally that leaves the follow path gets its stats back
    if(i<0||!kja_companion::ally(slots[i].grant))return false;
    if(!usable){followRestore(i,"unusable");return false;}
    Slot& s=slots[i];
    const bool solo=k2.reserved[1]!=0||mdcomp13s1_ja::hold(e),mode02=followMode&&followMode->integer==1;
    const unsigned party=kja_follow::slot_bits(k2.reserved[3],unsigned(i))&kja_follow::PARTY_INDEX_MASK;
    const bool close=mode02&&(party==1||party==2)&&KJA_CompFollow01Enabled()&&!solo;
    mdcomp13s1_ja::target(e);
    if(e->enemy&&(!e->enemy->inuse||e->enemy->health<=0||!KJA_CompOpponents(e,e->enemy)||!KJA_StealthAllows(e,e->enemy)))G_ClearEnemy(e);
    gentity_t* orderTarget=nullptr;
    if(close&&e->enemy&&!mdcomp13s1_ja::pick(e,orderTarget)&&!closeFollowEnemy(e,e->enemy))
        G_ClearEnemy(e);
    if(!e->enemy)G_SetEnemy(e,KJA_CompEnemyFor(e));
    if(e->enemy){followRestore(i,"combat");return false;} // ordinary Jedi or trooper combat behavior
    s.followAt=level.time;
    // Follow/solo telemetry, 2 s per slot. Gated on
    // kja_comp_follow_log (was kja_npc_debug); in FOLLOW02 mode kja_follow_FOLLOW02_v001.cpp prints the richer line instead.
    if(!mode02&&followLog&&followLog->integer&&level.time>=s.followLogAt){s.followLogAt=level.time+2000;
        gi.Printf("COMP01 follow id=%08x dist_m=%.1f want_m=%.1f solo=%d\n",s.id,Distance(e->currentOrigin,g_entities[0].currentOrigin)/metres,
            e->NPC->followDist/metres,solo?1:0);}
    if(mode02){ // K2-style trail/slot follow; the K2 half of In comes from npc.k2
        kja_follow::In in{};
        in.leader_id=k2.player_id;in.area_id=k2.area_id;in.solo=solo;in.leader_k2_owned=k2OwnsPlayer;
        in.range_m=float(k2.reserved[2])*.01f; // FOLLOW_PLAN :322: range from k2.reserved[2]; flags>>16 is informational
        in.k2_bits=kja_follow::slot_bits(k2.reserved[3],unsigned(i));
        in.walk_rate_mps=s.tplValid?s.tpl.walk_speed/metres:0.f;in.run_rate_mps=s.tplValid?s.tpl.run_speed/metres:0.f;
        e->client->leader=&g_entities[0];
        s.followBranch=uint32_t(KJA_Follow02Think(e,i,s.id,s.epoch,metres,in,s.tplValid?&s.tpl:nullptr));s.followStats=s.tplValid;
        return true;
    }
    followRestore(i,solo?"solo":"stock");
    s.followBranch=solo?uint32_t(kja_follow::BRANCH_SOLO):uint32_t(kja_follow::BRANCH_COUNT); // COUNT = stock JKA follow
    if(solo){NPC_UpdateAngles(qtrue,qtrue);return true;}
    e->client->leader=&g_entities[0];NPC_BSFollowLeader();return true;
}
#include "kja_holster13s1_v001.h"
void KJA_CompAi13oCmd(gentity_t*,usercmd_t*,bool); // kja_compai13o_COMPAI13O_v001.inl (end of this unit)
namespace { void compbh50Command(gentity_t*,usercmd_t*,int); }
void KJA_CompCmd(gentity_t* e,usercmd_t* cmd){
    if(cmd&&usable&&KJA_CompAlly(e))KJA_CompAi13oCmd(e,cmd,k2.reserved[1]!=0); // Ally combat layer (K2 solo/stay: no movement, shot-line hold only)
    if(cmd&&usable&&KJA_CompAlly(e)){const int h13slot=slotIndex(e);
        if(h13slot>=0)kja_holster13s1_ja::companion(e,cmd,slots[h13slot].grant);}
    if(cmd&&usable&&KJA_CompAlly(e))mdcomp13s1_ja::cmd(e,cmd); // after COMPAI, last movement directive
    if(cmd&&KJA_CompAlly(e))compbh50Command(e,cmd,slotIndex(e));
    if(!cmd||!usable||!KJA_CompAlly(e)||!k2.reserved[1])return;
    cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    e->client->ps.velocity[0]=e->client->ps.velocity[1]=0;
    VectorClear(e->client->ps.moveDir);
}
bool KJA_CaloOwned(const gentity_t* e){
    const int i=slotIndex(e);
    return usable&&i>=0&&caloType(slots[i].grant.npc_type);
}
bool KJA_Testmap02Malak(const gentity_t* e){
    const int i=slotIndex(e);
    return i>=0&&!Q_stricmp(slots[i].grant.npc_type,"desann_malak01");
}
bool KJA_NpcTrooper(const gentity_t* e){int i=slotIndex(e);return usable&&i>=0&&kja_enemy02::valid(slots[i].grant);}
float KJA_NpcSpeedScale(const gentity_t* e){int i=slotIndex(e);return usable&&i>=0&&!slots[i].frozen&&!slots[i].held? (kja_enemy03::valid(slots[i].grant)?kja_enemy03::speed(slots[i].grant):kja_d13::speed(slots[i].grant.reserved[2],kja_enemy02::speed(slots[i].grant))):1.f;}
namespace {
bool trooperStep(gentity_t* e,const vec3_t desired,vec3_t landed){
    trace_t t;gi.trace(&t,e->currentOrigin,e->mins,e->maxs,desired,e->s.number,e->clipmask,G2_NOCOLLIDE,0);
    if(t.startsolid||t.allsolid||t.fraction<1.f)return false;
    vec3_t down;VectorCopy(desired,down);down[2]-=STEPSIZE+8;
    gi.trace(&t,desired,e->mins,e->maxs,down,e->s.number,e->clipmask,G2_NOCOLLIDE,0);
    if(t.startsolid||t.allsolid||t.fraction>=1.f||t.plane.normal[2]<.7f)return false;
    VectorCopy(t.endpos,landed);landed[2]+=1;return true;
}
bool trooperHidden(gentity_t* e,const vec3_t at){
    if(!e->enemy||!e->enemy->client)return false;
    vec3_t eye;VectorCopy(e->enemy->currentOrigin,eye);eye[2]+=e->enemy->client->ps.viewheight;
    vec3_t chest;VectorCopy(at,chest);chest[2]+=12;
    trace_t t;gi.trace(&t,chest,vec3_origin,vec3_origin,eye,e->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
    return !t.startsolid&&t.fraction<1.f&&t.entityNum!=e->enemy->s.number;
}
}
#include "kja_enemyai_ENEMYAI04_v001.inl" // (R16 item 9): dynamic ranged tactics for Tactics-flagged hostile grants
#include "kja_contact_DROIDMELEE01_v001.inl" // Exact ancestor contact-floor dependency for selected callsites
#include "kja_creature_CREATURE02_v001.inl"
#include "kja_mesh_surface_game_MESHCOLL02_v001.inl"
#include "kja_crsaber_game_CRSABER13N_v001.inl" // Creature saber gate on the MESHCOLL02 stream (needs kja_ms_game above)
#include "kja_enemyai_AIDROID02_v002.inl" // (R17 item 4): style=deliberate droids (stance/leg/turn cap)
void KJA_DroidAI53Status(int i,kja_npc_status& st){kja_aid02_game::droidlive53::aiStatus(i,st);}
int KJA_DroidAI53Mode(gentity_t* e){return kja_aid02_game::droidlive53::modeRequest(e);}
void KJA_DroidAI53Shot(gentity_t* e){kja_aid02_game::droidlive53::confirmShot(e);}
#include "kja_enemyai05_ENEMYAI05_v003.inl"
#include "kja_squad_FOUNDRYAI01_v001.inl" // Squad tactics for untagged hostile blaster grants
bool KJA_RangedAI01GrenadePreparing(gentity_t*);
#include "kja_ranged_RANGEDAI01_v001.inl"
#include "kja_compai13o_COMPAI13O_v001.inl" // Companion combat layer (reads the CREATURE02 / ENEMYAI05 glue above)
#include "kja_forcecatch_sp_v001.h"
#include "trackrocket243_peer_v001.h"
#include "forcefix05_contract_v001.h"
#include "forcefix06_rocket_contract_v001.h"
#include "kja_calo_game_v001.inl"
#include "hunteraim03_fire_ja_v001.inl"
void KJA_NpcTrooperCmd(gentity_t* e,usercmd_t* cmd){
    if(!cmd||!KJA_NpcTrooper(e))return;Slot& s=slots[slotIndex(e)];
    if(kja_aid02_game::command147(e,cmd,slotIndex(e)))return;
    if(s.frozen||s.held||PM_InKnockDown(&e->client->ps)||!e->enemy||!e->enemy->client){
        kja_aid02_game::interrupt02(slotIndex(e));
        s.seekingCover=false;s.moveUntil=0;cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;return;}
    // NPC_TryJump is an acrobatic ballistic solver. Leave it disabled for this profile.
    e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;
    if(caloCarrier(s)&&(s.calo.action!=kja_calo::None||level.time<s.calo.recoverAt)){
        cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
        VectorClear(e->client->ps.moveDir);
        if(s.calo.action!=kja_calo::Hover)cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
        return;
    }
    if(kja_eai05::stationary(s.grant)){KJA_NpcTurretCmd(e,cmd);return;}
    if(kja_aid02_game::command(e,cmd,slotIndex(e)))return; // Deliberate droids own movement, facing and trigger
    if(kja_eai04_game::command(e,cmd,slotIndex(e)))return; // Owns movement + trigger cadence (no ENEMY02 strafe/cover/jump)
    if(kja_fai01_game::command(e,cmd,slotIndex(e)))return; // Squad movement
    if(level.time>=s.tacticsAt){
        s.tacticsAt=level.time+int(kja_enemy02::interval(s.grant));s.seekingCover=false;
        s.moveUntil=level.time+int(kja_enemy02::strafe_ms(s.grant));s.strafeSign=Q_irand(0,1)?1:-1;
        if(Q_irand(0,99)<int(kja_enemy02::cover(s.grant))){
            float best=1e30f;const float radius=kja_enemy02::cover_metres(s.grant)*metres;
            for(int ring=1;ring<=2;++ring)for(int j=0;j<8;++j){
                const float angle=j*float(M_PI)/4;vec3_t at,landed;
                VectorCopy(e->currentOrigin,at);at[0]+=cosf(angle)*radius*ring*.5f;at[1]+=sinf(angle)*radius*ring*.5f;
                if(!trooperStep(e,at,landed)||!trooperHidden(e,landed))continue;
                const float d=DistanceSquared(e->currentOrigin,landed);if(d<best){best=d;VectorCopy(landed,s.coverGoal);s.seekingCover=true;}}
            if(s.seekingCover)s.moveUntil=s.tacticsAt;
        }
        if(dbg->integer)gi.Printf("ENEMY02 tactics id=%08x cover=%d strafe=%d aim=%d force_jump=0 scale=%.3f\n",s.id,
            s.seekingCover,s.seekingCover?0:s.strafeSign,e->NPC->stats.aim,KJA_NpcSpeedScale(e));
    }
    if(level.time<s.moveUntil){
        vec3_t forward,right,ang={0,e->client->ps.viewangles[YAW],0},desired,landed;
        AngleVectors(ang,forward,right,nullptr);
        if(s.seekingCover){
            VectorSubtract(s.coverGoal,e->currentOrigin,desired);desired[2]=0;
            if(VectorNormalize(desired)<16){cmd->forwardmove=cmd->rightmove=0;cmd->upmove=-127;return;}
        }else VectorScale(right,float(s.strafeSign),desired);
        vec3_t next;VectorMA(e->currentOrigin,32,desired,next);
        if(trooperStep(e,next,landed)){
            VectorClear(e->client->ps.moveDir);
            cmd->forwardmove=(signed char)(DotProduct(desired,forward)*127);
            cmd->rightmove=(signed char)(DotProduct(desired,right)*127);
        }else{s.moveUntil=0;s.seekingCover=false;}
    }
    // Only a normal Pmove jump, only at a low obstruction with clear headroom and
    // a traced landing on the same floor. No Force velocity/animation/levitation.
    if(kja_enemy02::jumps(s.grant)&&cmd->forwardmove>0&&e->client->ps.groundEntityNum!=ENTITYNUM_NONE){
        vec3_t f,ang={0,e->client->ps.viewangles[YAW],0},end,raised,raisedEnd;
        AngleVectors(ang,f,nullptr,nullptr);VectorMA(e->currentOrigin,48,f,end);
        trace_t low,high;gi.trace(&low,e->currentOrigin,e->mins,e->maxs,end,e->s.number,e->clipmask,G2_NOCOLLIDE,0);
        if(!low.startsolid&&low.fraction<1.f){
            VectorCopy(e->currentOrigin,raised);raised[2]+=32;VectorCopy(end,raisedEnd);raisedEnd[2]+=32;
            gi.trace(&high,e->currentOrigin,e->mins,e->maxs,raised,e->s.number,e->clipmask,G2_NOCOLLIDE,0);
            if(!high.startsolid&&high.fraction==1.f){
                gi.trace(&high,raised,e->mins,e->maxs,raisedEnd,e->s.number,e->clipmask,G2_NOCOLLIDE,0);
                if(!high.startsolid&&high.fraction==1.f){vec3_t down;VectorCopy(raisedEnd,down);down[2]-=48;
                    gi.trace(&high,raisedEnd,e->mins,e->maxs,down,e->s.number,e->clipmask,G2_NOCOLLIDE,0);
                    if(!high.startsolid&&high.fraction<1.f&&high.plane.normal[2]>=.7f)cmd->upmove=127;}
            }
        }
    }
}

// Bypass the stock brain entirely; target selection retains the
// existing K2 hostility/stealth/tamed-creature relation in CompEnemyFor.
bool KJA_NpcMachineNoPain(const gentity_t* e,int damage){
    const int i=slotIndex(e);return i>=0&&kja_e07::machine(slots[i].grant)&&kja_e07::light_hit(damage,slots[i].grant.max_hp);
}
bool KJA_NpcMachineCmd(gentity_t* e,usercmd_t* cmd){
    const int i=slotIndex(e);if(i<0||!cmd||!e||!e->client||!e->NPC||!kja_e07::machine(slots[i].grant))return false;
    cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
    e->enemy=KJA_CompEnemyFor(e);e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;
    if(kja_eai05::stationary(slots[i].grant))VectorClear(e->client->ps.velocity);
    KJA_NpcTrooperCmd(e,cmd);return true;
}

// Native Grenadier behavior already chases and punches with WP_MELEE.
bool KJA_NpcBrawler(const gentity_t* e){const int i=slotIndex(e);
    return i>=0&&kja_enemy03::valid(slots[i].grant)&&kja_enemy03::empty(slots[i].grant.right);}
#include "kja_unarmed13r_body_v003.inl"
void KJA_NpcMeleeCmd(gentity_t* e,usercmd_t* cmd){
    const int i=slotIndex(e);if(i<0||!cmd||!kja_enemy03::valid(slots[i].grant))return;
    Slot& s=slots[i];auto& ps=e->client->ps;
    if(KJA_Unarmed13RCmd(e,cmd))return;
    // Leave jump commands off for melee tactics. The profiled Jedi ledge
    // route owns its traced jump velocity in NPC_RunBehavior.
    // A K2 Force ally (Kreia) keeps the buttons of its granted powers (each still asks K2 via
    // KJA_NpcForceAllowed); ALT_ATTACK (saber throw) is always cleared.
    const bool forceAlly=kja_companion::ally(s.grant)&&(s.grant.flags&KJA_NPC_G_FORCE)&&!kja_enemy03::empty(s.grant.right);
    auto granted=[&](int p){return forceAlly&&((s.grant.force_mask>>p)&1u);};
    if(KJA_OriginalSaberThrow()&&granted(FP_SABERTHROW)&&(cmd->buttons&BUTTON_ALT_ATTACK))KJA_NpcForceAllowed(e,FP_SABERTHROW); // request K2 before clearing alt; never turn the throw into a JA kick
    cmd->buttons&=~(BUTTON_ALT_ATTACK|(forceAlly?0:BUTTON_USE_FORCE)|(granted(FP_GRIP)?0:BUTTON_FORCEGRIP)
        |(granted(FP_LIGHTNING)?0:BUTTON_FORCE_LIGHTNING)|(granted(FP_DRAIN)?0:BUTTON_FORCE_DRAIN));
    if(s.frozen||s.held||PM_InKnockDown(&ps)){cmd->buttons=0;cmd->forwardmove=cmd->rightmove=cmd->upmove=0;return;}
    cmd->upmove=0;ps.forceJumpCharge=0;e->NPC->scriptFlags&=~SCF_NAV_CAN_JUMP;
    // A duel fighter sits on the K2 floor (Min1HP): stand down in place (no strike, no step) so K2's own end
    // script (OnDamaged -> user event -> dialogue) takes over; K2 also refuses contacts both ways from this moment.
    if(kja_echani::stand_down(s.grant)){
        cmd->buttons=0;cmd->forwardmove=cmd->rightmove=0;s.footUntil=0;
        if(!s.echaniDown){s.echaniDown=true;gi.Printf("ECHANI01 ja stand_down id=%08x epoch=%u yield=%d player_down=%d hp=%d\n",s.id,s.epoch,
            int((s.grant.flags&kja_echani::Yield)!=0),int((s.grant.flags&kja_echani::PlayerDown)!=0),s.grant.hp);}
        return;
    }
    if(s.echaniDown){s.echaniDown=false;gi.Printf("ECHANI01 ja resume id=%08x epoch=%u\n",s.id,s.epoch);}
    if(!KJA_NpcBrawler(e))return;
    if(level.time<s.punchAt)cmd->buttons&=~BUTTON_ATTACK;
    else if((cmd->buttons&BUTTON_ATTACK)&&ps.weaponTime<=0&&e->client->fireDelay<=0){
        s.punchAt=level.time+int(kja_enemy03::delay(s.grant));
        // ECHANI01 footwork: a 1-2 combo, then a short side-step once the second strike has landed (BOTH_MELEE2 is 650 ms).
        // alternating sides: readable rhythm with a counter window (presentation only; K2 still rolls every contact).
        if(kja_echani::footwork(s.grant)&&(++s.echaniStrikes&1)==0){s.footFrom=level.time+450;s.footUntil=s.footFrom+300;s.footSign=-s.footSign;}
    }
    if(kja_echani::footwork(s.grant)&&level.time>=s.footFrom&&level.time<s.footUntil){
        cmd->rightmove=static_cast<signed char>(s.footSign*80);if(cmd->forwardmove>0)cmd->forwardmove=0;cmd->buttons&=~BUTTON_ATTACK;
    }
}

bool KJA_NpcStealthKey(const gentity_t* e,uint32_t& id,uint32_t& gen,uint32_t& epoch){
    for(const auto& s:slots)if(s.ent==e&&(s.state==KJA_NPC_JA_ACTIVE||s.state==KJA_NPC_JA_SPAWNING)&&begun(s)){
        id=s.id;gen=s.generation;epoch=s.epoch;return true;}
    return false;
}

