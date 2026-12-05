#pragma include_alias("kja_companion_COMP01a_v001.h", "protocol/kja_companion_COMP01a_v001.h") // DUELNPC13P: one layered authority
#include "kja_stealth_STEALTH01_v004.h"
// KJA bridge, GPL-2.0-only. SP game and cgame share this DLL and mapping instance.
#include "kja_mapping.h"
#include "../game/g_local.h"
#include "../cgame/cg_local.h"
#include "present01_peer_v001.h"
#include "kja_game.h"
#include "kja_playfix12v_PLAYFIX12V_v001.h"
extern bool KJA_RancorHeld(const gentity_t*); // existing NPC185 definition
extern void KJA_RancorCmd(gentity_t*,usercmd_t*); // existing RANCOR02 input owner
#include "kja_pose.h"
#include "kja_equipment_v001.h"
#include "MDUI13S1_gamepad_v003.inl"
#include "kja_blasters_BLASTER01_v001.h"
#include "kja_items_IT01_v001.h"
#include "kja_vfx_VFX01_v001.h"
#include "kja_force_FP02_v001.h"
#include "kja_combat_CB01_v001.h"
#include "kja_throw_THROWNATIVE_v001.h"
#include "../game/wp_saber.h"
#include "kja_specialrc_SPECIALRC01_v001.h"
#include "kja_module_game_DOOR08_v001.h" // DOOR08 v001 (supersedes kja_module_game_MODRT01_v001.h): K2 yaw frame (Bearing+90), door solidity incl. cgame, trap guard
#include "kja_doorbash_DOORBASH01_v001.h" // DOORBASH01 v001: one "bash contact" per drawn melee swing on a DOOR08/MOD01b-bound door or placeable (K2 decides)
#include "kja_bashproxy_BASH02_v001.h" // BASH02 v001: the same swing also tests K2's bash hit proxies (placeables without JA collision)
#include "kja_classic_CM01_v001.h"
#include "kja_npc_game_ENEMY01_v002.h" // ENEMY01 v002: owned NPC follower
#include "kja_speed_game_SPEED01_v001.h" // SPEED01 movement multiplier
#include "kja_forcejka_speed_SPEEDFX13J_v002.h" // SPEEDFX13J: smooth world clock, real server cadence, unchanged player compensation
#include "kja_saberunlock_SABERUNLOCK01_v001.h" // SABERUNLOCK01 v001: one "use lightsaber contact" per lit saber swing on a bound door/placeable (K2 decides)
#include "kja_crash_CRASH02_v001.h" // CRASH02 v001: JA crash dump + unwound stack beside the DLL

static void KJA_Console01Release();
static kja::Mapping mapping;
static uint32_t ack = 0, frame = 0;
void KJA_WRIST355_TRACE(int gear,int eligible,int fresh,float recovery,float left,float aim){gi.Printf("WRIST355 press gear=%d eligible=%d fresh=%d recovery=%.2f left=%.2f aim=%.2f\n",gear,eligible,fresh,recovery,left,aim);}
#include "../game/bh_traverse.hpp"
#include "player_wrist_rocket_peer.inl"
static bool frozen = false, follow = false, live = false, resetting = false;
static bool wasFollowing = false;
// SABERTHROW01 v002; kja.cfg uses the same cvar syntax as the other JA switches.
bool KJA_OriginalSaberThrow(){
    static cvar_t* v=nullptr;
    if(!v){v=gi.cvar("kja_saber_throw_original","1",0);
        gi.Printf("SABERTHROW01 original JA v002 enabled=%d launch=off throw_pose=off hits=K2_native\n",v?v->integer!=0:0);}
    return v&&v->integer!=0;
}
static bool cancelled=false;
static uint32_t cancellations=0,followEpoch=0,followFrame=0;
extern void WP_ForcePowerStop(gentity_t*,forcePowers_t);
extern void WP_SaberCatch(gentity_t*,gentity_t*,qboolean);
static void CancelActions(gentity_t* ent) {
    if(!frozen){cancelled=false;return;}
    playerState_t& ps=ent->client->ps;
    // Also catch a command that was queued just before the freeze boundary.
    for(int i=0;i<NUM_FORCE_POWERS;++i)if(ps.forcePowersActive&(1<<i))WP_ForcePowerStop(ent,forcePowers_t(i));
    if(ps.saberInFlight&&ps.saberEntityNum>0&&ps.saberEntityNum<ENTITYNUM_WORLD)
        WP_SaberCatch(ent,&g_entities[ps.saberEntityNum],qfalse);
    if(!cancelled){
        ps.saberMove=ps.saberBounceMove=LS_READY;ps.saberBlocked=BLOCKED_NONE;
        ps.weaponstate=WEAPON_READY;ps.weaponTime=0;ps.weaponChargeTime=0;
        ps.legsAnimTimer=ps.torsoAnimTimer=0;ent->client->fireDelay=0;
        ps.forceJumpCharge=0;ps.forceJumpZStart=0;
        ps.pm_time=0;ps.pm_flags&=~(PMF_TIME_KNOCKBACK|PMF_JUMP_HELD);
        ++cancellations;cancelled=true;
    }
    ent->client->buttons=ent->client->oldbuttons=ent->client->latched_buttons=0;
    ent->client->usercmd.buttons=0;
    ent->client->usercmd.forwardmove=ent->client->usercmd.rightmove=ent->client->usercmd.upmove=0;
    VectorClear(ps.velocity);
}
static kja_k2_block input = {};
// SHOOTBASH53: slot 45 hands us the actual entity from the missile trace.
#include "../../../../protocol/kja_vfx_VFX01_v003.h"
#include "../../../../protocol/mdmove13s1_wire_v002.h"
bool KJA_MdcVfxId(gentity_t*, mdcombat01::Contact&);

void KJA_ShootBash53Witness(gentity_t* missile, const gentity_t* struck) {
    if (!missile || missile->owner != &g_entities[0] || !live || frozen || follow ||
        input.player_owner != KJA_OWNER_JA || input.combat_mode != KJA_COMBAT_ACTION ||
        kja_script_blocked(&input) || !kja::fresh(input)) return;
    kja_loadout load{};
    kja_get_loadout(&input, &load);
    if (!kja_valid_loadout(&load)) return;

    // Borrow the existing VFX track identity, including its original shooter.
    mdcombat01::Contact tracked{};
    tracked.shooter = load.player_id;
    if (!KJA_MdcVfxId(missile, tracked) || !tracked.projectile || !tracked.visualSession) return;

    static kja_vfx_hit::Mapping witness;
    if (!witness.open(false)) return;
    kja_vfx_hit::Hit hit{};
    hit.projectile = tracked.projectile;
    hit.session = tracked.visualSession;
    hit.epoch = tracked.visualEpoch;
    hit.sim_ms = uint32_t(level.time);
    hit.qpc = kja_vfx_hit::clock();
    using namespace kja_module_game_rt;
    if (boundEpoch && boundEpoch == appliedEpoch && struck && struck->s.number > 0 &&
        struck->s.number < ENTITYNUM_WORLD && (struck->contents & CONTENTS_SOLID)) {
        const auto* object = kja_doorbash_game::object_of(struck);
        if (object && !object->dynamic) {
            hit.object = object->bound;
            hit.kind = object->kind == 'd' ? kja_vfx_hit::door : kja_vfx_hit::placeable;
        }
    }
    witness.write(hit);
}
#include "kja_handoff_VERT02_v001.h"
#include "../../../../protocol/kja_resume_VERT03_v001.h"
#include "kja_input_INPUT02b_v001.h"
#include "kja_playdroid_PLAYDROID01_v001.h"
#include "kja_grip_GRIP02_v001.h" // GRIP02 (c007 F5): GRIP01 API + KJA_GripFHeld/LinkValid/Boundary
#include "kja_fcast_FCAST01_v001.h" // FCAST01 (Claude 2026-10-04): cast gesture from the K2 spells.2da row
#include "kja_cast_guard_CASTGUARD01_v001.h"
#include "kja_cast_gesture_GRIP02_v001.h" // GRIP02 (c007 F5): grip gesture window + stock-style hold sustain
#include "../../../../../protocol/kja_party_PARTY02_v002.h"
extern qboolean PM_PainAnim(int);
extern qboolean PM_InKnockDown(playerState_t*);
extern qboolean PM_SaberInBrokenParry(int);
extern qboolean PM_SuperBreakLoseAnim(int);
extern qboolean PM_SuperBreakWinAnim(int);
static kja_cast_guard::State castGuard;
static bool CastGuardEligible(gentity_t* ent){
    return ent&&ent->s.number==0&&ent->client&&live&&!frozen&&!resetting&&kja::fresh(input)
        &&input.player_owner==KJA_OWNER_JA&&input.combat_mode==KJA_COMBAT_ACTION
        &&!kja_script_blocked(&input)&&!kja_handoff_ja::moving()&&!KJA_NpcHeld(ent);
}
static bool CastGuardInterrupted(gentity_t* ent,bool interruptMelee=true){
    auto& ps=ent->client->ps;
    return ent->health<=0||ps.pm_type==PM_DEAD||PM_PainAnim(ps.torsoAnim)||PM_PainAnim(ps.legsAnim)
        ||PM_InKnockDown(&ps)||(interruptMelee && kja_cast_guard::pending_melee(ps))||PM_SaberInBrokenParry(ps.saberMove)||ps.saberBlocked==BLOCKED_PARRY_BROKEN
        ||PM_SuperBreakLoseAnim(ps.torsoAnim)||PM_SuperBreakWinAnim(ps.torsoAnim)
        ||(ps.eFlags&(EF_HELD_BY_WAMPA|EF_HELD_BY_RANCOR|EF_HELD_BY_SAND_CREATURE));
}
bool KJA_PlayerJetPowered(gentity_t*);
static bool SlamPlantEligible(gentity_t* ent) {
    if(KJA_PlayerJetPowered(ent))return false; // JETFLIGHT50
    const auto& ps=ent->client->ps;
    return !follow&&!ent->client->noclip&&!kja_classic::cursor(input)&&
        CastGuardEligible(ent)&&!CastGuardInterrupted(ent)&&!KJA_NpcFrozen(ent)&&!KJA_RancorHeld(ent)&&
        ps.pm_type==PM_NORMAL&&ps.groundEntityNum==ENTITYNUM_WORLD&&
        !(ps.pm_flags&(PMF_TIME_KNOCKBACK|PMF_TIME_NOFRICTION))&&!ent->s.m_iVehicleNum&&ent->waterlevel<2;
}
#include "kja_throwfix02_flight_v001.inl"
bool KJA_DominionCasterInterrupted(gentity_t* ent,uint32_t caster){
    kja_loadout load{};kja_get_loadout(&input,&load);
    // A parry, a pain clip or a missed input frame can interrupt the hand pose.
    // Victim motion follows the native grant until release or actual caster incapacitation.
    if (!ent || !ent->client || ent->s.number != 0) return true;
    auto& ps = ent->client->ps;
    const bool differentCaster = kja_valid_loadout(&load) && load.player_id != caster;
    return differentCaster || ent->health <= 0 || ps.pm_type == PM_DEAD ||
        KJA_NpcHeld(ent) || PM_InKnockDown(&ps) ||
        (ps.eFlags & (EF_HELD_BY_WAMPA | EF_HELD_BY_RANCOR | EF_HELD_BY_SAND_CREATURE));
}
void KJA_InterruptDominionGrip();
bool KJA_DominionGripInterrupted();
bool KJA_DominionGripActive();
bool KJA_DominionGripCaster(uint32_t caster);
namespace ff01_sp { namespace held_slam { static unsigned row_for_gesture(uint32_t); } }
static kja_cast_gesture02::Inputs CastGestureInput(gentity_t* ent,const kja_throw_state& t){
    kja_loadout load{};kja_get_loadout(&input,&load);
    kja_cast_gesture02::Inputs in;
    in.k2cast=t.tag==KJA_THROW_TAG&&(t.flags&KJA_THROW_FORCE_CAST)!=0;
    in.self=(t.flags&KJA_THROW_FORCE_SELF)!=0;
    in.link=KJA_GripLinkValid();in.fheld=KJA_GripFHeld();
    in.eligible=CastGuardEligible(ent)&&kja_valid_loadout(&load);in.hard=CastGuardInterrupted(ent);
    in.incomingRow=kja_throw_force_spell(&t);in.player=load.player_id;in.woundRow=KJA_GripWoundRow();
    in.dominionCaster=KJA_DominionGripCaster(in.player);
    in.dominion=KJA_DominionGripActive();
    const bool dominion=kja_cast_gesture02::dominion_frame(in,castGuard.active&&castGuard.spell==32);
    if (dominion && !KJA_DominionGripInterrupted() && KJA_DominionCasterInterrupted(ent, in.player))
        KJA_InterruptDominionGrip();
    static bool reportedGestureYield = false;
    if (!in.fheld) reportedGestureYield = false;
    if (dominion && in.fheld && in.hard && !KJA_DominionGripInterrupted() && !reportedGestureYield) {
        reportedGestureYield = true;
        gi.Printf("DOMINION257 hand_yield spell=32 held=1 torso=%d legs=%d saber_move=%d blocked=%d movement=native_grant\n",
                  ent->client->ps.torsoAnim, ent->client->ps.legsAnim,
                  ent->client->ps.saberMove, ent->client->ps.saberBlocked);
    }
    in.dominionBlocked=KJA_DominionGripInterrupted()||KJA_GripBoundary()!=kja_grip::None;
    in.grip_hold=dominion?in.dominion:KJA_GripGesture();
    const unsigned slam_row=ff01_sp::held_slam::row_for_gesture(in.player);
    if (slam_row && in.eligible && !in.hard) {
        in.incomingRow=slam_row;
        in.k2cast=true;
    }
    return in;
}
static bool CastGuardRead(gentity_t* ent){
    const auto in=CastGestureInput(ent,kja_get_throw(&input));
    if(kja_cast_gesture02::dominion_frame(in,castGuard.active&&castGuard.spell==32))
        return castGuard.observe(kja_cast_gesture02::dominion_source(in)!=kja_cast_gesture02::None,in.eligible,in.player,32);
    const uint32_t row=kja_cast_gesture02::uses_wound_pose(in.incomingRow,in.woundRow)?in.woundRow:
        in.grip_hold&&in.incomingRow==0xfffu&&castGuard.active&&castGuard.gesture==kja_fcast::G_GRIP?castGuard.spell:in.incomingRow;
    return castGuard.observe(in.grip_hold||in.k2cast,in.eligible,in.player,row);
}
bool KJA_CastGuardDefense(gentity_t* ent,const char* writer,bool consume){
    if(!ent||ent->s.number!=0||!ent->client)return false;
    auto& ps=ent->client->ps;const int blocked=ps.saberBlocked;
    const bool current=CastGuardRead(ent);
    if(!current)return false;
    const bool held=consume?castGuard.consume(ps,true,CastGuardInterrupted(ent))
        :castGuard.protects(ps,true,CastGuardInterrupted(ent));
    if(held&&castGuard.logged<8){++castGuard.logged;
        gi.Printf("CASTGUARD01 episode=%u gesture_epoch=%u actor=%08x spell=%u writer=%s frame=%u torso_old=%d torso_new=%d timer_old=%d timer_new=%d weapon_old=%d weapon_new=%d blocked_old=%d blocked_new=%d\n",
            castGuard.episode,castGuard.epoch,castGuard.actor,castGuard.spell,writer,input.frame,
            ps.torsoAnim,ps.torsoAnim,ps.torsoAnimTimer,ps.torsoAnimTimer,ps.weaponTime,ps.weaponTime,blocked,ps.saberBlocked);}
    return held;
}


bool KJA_MdcDashChord();
bool KJA_MdcCueLive();
#include "kja_md_mobility_game_MDFEATURES13M_v004.inl" // MOBFX13M v004 (supersedes MDFEATURES v003): same motion + K2 word, JKA woosh/cloth, stop reasons

bool KJA_GameEnabled() {
    static bool ready_before=false;
    kja_crash::install(); // CRASH02 v001
    if (!gi.cvar("kja_enable", "0", 0)->integer) {
        ready_before=false;
        KJA_Console01Release();
        PRESENT01_Reset();
        bhgear::stopTraversal("disabled");
        castGuard.revoke();
        kja_droid_ja::restore(&g_entities[0]);kja_droid_ja::channel.close();
        kja_input_ja02::close();kja_classic::close();kja_classic::camera(kja_k2_block{});
        KJA_ForceClose(); KJA_VfxClose(); KJA_NpcClose(); KJA_CombatClose(); KJA_ItemsClose(); KJA_EquipmentForget(); mapping.close(); KJA_PoseClose(); frozen = follow = live = false; return false;
    }
    if (!mapping.data) ready_before=false;
    const char* error = mapping.open();
    if (error) {
        ready_before=false;
        bhgear::stopTraversal();
        castGuard.revoke();
        kja_droid_ja::restore(&g_entities[0]);
        if (*error) { gi.Printf("KJA: bridge disabled: %s\n", error); gi.cvar_set("kja_enable", "0"); mapping.close(); }
        return false;
    }
    // A map/DLL reload or JA restart must not replay the last acknowledged EXEC.
    if (!ready_before) {castGuard.revoke();ack = mapping.data->ja.ack_command_seq;ready_before=true;}
    KJA_PoseOpen();
    return true;
}

// PT1LOAD01: K2 owns the body while a fresh reverse transaction follows it.
// CG_Player's presentation yaw must not overwrite the exact legsYaw set by
// FollowPlayer before the strict position/clearance/yaw acknowledgement.
bool KJA_KeepFollowYawPT1LOAD01(gentity_t* ent) {
    return ent == &g_entities[0] && follow && kja_handoff_ja::fresh()
        && kja_handoff_ja::request.mode == kja_handoff::Mode::resume;
}

#include "kja_camfix_CAMFIX13P_v001.h" // all owned third-person camera paths, independent of combat
#include "mdcam13s1_ja_v001.h"
#include "kja_duelcam_DUELCAM13O_v001.h" // DUELCAM13O v001: duel framing + camera-distance setting; before CAM02/CAM01 (their hooks call it)
#include "kja_camera_CAM02_v001.h" // CAM02 v001: third-person combat camera ([kja] cam02, default off); before CAM01 (proxy caps)
#include "kja_freelook_game_FREELOOK02_v001.h"
#include "kja_camera_CAM01_v002.h" // TOPSTAB13N (TOPSTAB13M v002 file): riding camera (swept lift) + stamped-stab kick (third person only)
#include "kja_unstick_FREEZE02_v001.h" // FREEZE02 v001: post-hand-back hull check + bounded nudge (off unless the bridge's FREEZE02 link is enabled)
#include "kja_fp_eye_FPV05_v001.h" // FPV05 (c007 F4): first-person eye at the face, clamped by CAM01
#include "kja_aim_game_AIM13N_v001.h" // AIM13N v001: third-person shots to the crosshair point + the crosshair ray for the bridge

static void FollowPlayer(gentity_t* ent);
#include "kja_party_PARTY02_v002.inl"
#include "kja_console_CONSOLE01_v001.inl"
#include "spawnpick_flight_SPAWNPICK01_v001.inl"
static void KJA_Console01Release(){kja_console_ja::release(&g_entities[0]);kja_console_ja::channel.close();}
void KJA_PoseInput159(const kja_k2_block&,uint32_t,bool);
// An explicit native ownership packet is never a new movement or map request.
static bool observer352=true;
static bool scene352_observer(const kja_k2_block& b) {
    const auto scene=kja_get_script(&b);
    return !kja::fresh(b) || (scene.tag==KJA_SCRIPT_TAG && (scene.flags&KJA_SCRIPT_OBSERVER352));
}
static void ReadInput() {

    // Claude 2026-10-04 (playtest): a seqlock read that lands mid-write used to freeze JA for one frame (PAUSED flicker),
    // which swallowed key presses (the saber toggle). Keep the last good K2 block for up to 250 ms of failed reads.
    static int lastGood=-100000;
    kja_k2_block fresh{};
    bool have = mapping.read(fresh);
    const bool coherent352=have;
    if(have){
        kja_loadout oldLoad{},newLoad{};kja_get_loadout(&input,&oldLoad);kja_get_loadout(&fresh,&newLoad);
        if(newLoad.tag==KJA_EQUIP_TAG&&(newLoad.player_id!=oldLoad.player_id||newLoad.revision!=oldLoad.revision))
            gi.Printf("COMP01 player channel id=%08x rev=%u classes=%u/%u frame=%u seq=%u qpc=%llu\n",
                newLoad.player_id,newLoad.revision,newLoad.right.weapon_class,newLoad.left.weapon_class,
                fresh.frame,fresh.seq,static_cast<unsigned long long>(fresh.qpc));
        input=fresh;lastGood=level.time;
    }
    else if(level.time-lastGood<=250)have=true;
    // MODRT01 v001: JA owns or follows the player only on the K2 module's own map, and owns it only once that map is
    // READY for the current MOD01b epoch. A held or unmapped module keeps K2 in control (JA idles, no LIVE).
    const bool previously_observing=observer352;
    kja_handoff_ja::read();
    // VERT02 owns the actual grounded and clear pose for native handback.
    // Retire on a real save/transition or dialogue, including observer mode.
    if(kja_handoff_ja::fresh()){
        using Reason=kja_handoff::Reason;
        const auto& hand=kja_handoff_ja::request;
        const auto reason=hand.reason;
        if(hand.token && (reason==Reason::save || reason==Reason::load ||
                          reason==Reason::area_exit || reason==Reason::death) &&
           (kja_handoff_ja::moving() || hand.mode==kja_handoff::Mode::follow))
            bhgear::traversal().endFlight50(kja_handoff::name(reason));
    }
    if(coherent352 && kja::fresh(input)){
        const auto script=kja_get_script(&input);
        if(script.tag==KJA_SCRIPT_TAG && script.reason==KJA_SCRIPT_LOADING)
            bhgear::traversal().endFlight50("load_or_area_exit");
        else if(script.tag==KJA_SCRIPT_TAG && (script.reason==KJA_SCRIPT_SERVER_DIALOGUE ||
                script.reason==KJA_SCRIPT_CLIENT_DIALOGUE))
            bhgear::traversal().endFlight50("dialogue");
    }
    observer352=!coherent352 || scene352_observer(input);
    if(observer352) {
        if(!previously_observing) {
            kja_forcejka_speed::Restore("native-scene");
            kja_speed_ja::Disable();
            bhgear::stopTraversal();
        }
        live=false; follow=false; frozen=true;
        KJA_PoseOwner(KJA_OWNER_K2);
        return;
    }
    const auto moduleGate=kja_module_game_rt::gate(*mapping.data,input,have);
    KJA_PoseOwner(have&&!kja_script_blocked(&input)&&(moduleGate.live||input.player_owner!=KJA_OWNER_JA)?input.player_owner:KJA_OWNER_K2);
    live = have && moduleGate.live && kja::live(input);
    follow = have && moduleGate.follow && kja::following(input) && kja::finite(input.player_feet_k2) && std::isfinite(input.player_yaw_k2);
    // C007 v002 (L5): a VERT move transaction runs JA physics and K2 commits the result: only on the K2 module's own map.
    const auto mode=kja_resume::execution(live,follow,kja_handoff_ja::moving()&&moduleGate.coherent,
        kja_handoff_ja::hold(),have&&kja::fresh(input));
    live=mode.live;follow=mode.follow;frozen=mode.frozen;
    kja_droid_ja::frame(&g_entities[0],input,live,frozen,mapping.data->units_per_metre,mapping.data->feet_offset_units);
    // COMP01c: a leader swap relocates entity 0 BEFORE an outgoing-player
    // ally can spawn at its previous location. FollowPlayer also resets both
    // render snapshot endpoints, so a new command ack cannot carry old feet.
    static uint32_t controlled=KJA_ITEM_NONE;
    kja_loadout controlled_load{};kja_get_loadout(&input,&controlled_load);
    if(have&&kja::fresh(input)&&kja_valid_loadout(&controlled_load)
        &&controlled!=controlled_load.player_id&&g_entities[0].client
        &&kja::finite(input.player_feet_k2)&&std::isfinite(input.player_yaw_k2)){
        if(controlled!=KJA_ITEM_NONE)FollowPlayer(&g_entities[0]);
        controlled=controlled_load.player_id;
    }
    Party02Read(); // after COMP01c relocation, before outgoing ally spawn
    KJA_NpcFrame(input,mapping.data->units_per_metre); // ENEMY01: grants/claims before CB01 builds its proxies
    KJA_CombatFrame(input,mapping.data->units_per_metre);
    kja_classic::update(input,mapping.data->units_per_metre);
    kja_classic::camera(input);
    if(KJA_CombatPlayerDead()){live=false;frozen=true;}
    // COMP01c has relocated entity zero and PARTY02 has qualified its held pose.
    const bool bound=have && kja::fresh(input) && live && (!frozen || party02Holding) &&
        !follow && moduleGate.live && input.player_owner==KJA_OWNER_JA && !kja_script_blocked(&input) &&
        controlled!=KJA_ITEM_NONE && controlled==controlled_load.player_id &&
        kja_valid_loadout(&controlled_load) && g_entities[0].client;
    KJA_PoseInput159(input,controlled,bound);
    CastGuardRead(&g_entities[0]); // Also runs from PrepareView between ClientThink calls.
    kja_console_ja::pulse(input,mapping.data->units_per_metre);
}

static void FollowPlayer(gentity_t* ent) {
    playerState_t& ps = ent->client->ps;
    float scale = mapping.data->units_per_metre;
    gi.unlinkentity(ent);
    VectorSet(ps.origin, input.player_feet_k2.x * scale, input.player_feet_k2.y * scale,
        input.player_feet_k2.z * scale + mapping.data->feet_offset_units);
    ps.groundEntityNum = ENTITYNUM_NONE;
    if(!ent->client->noclip)kja_handoff_ja::floor_clearance(ent); // CONSOLE01 flight is not a floor placement
    VectorCopy(ps.origin, ent->currentOrigin);
    VectorClear(ps.velocity);
    ps.forceJumpZStart = 0;
    ps.pm_time = 0;
    ps.pm_flags &= ~(PMF_TIME_KNOCKBACK | PMF_JUMP_HELD);
    vec3_t angles = {0, input.player_yaw_k2 * 180.0f / float(M_PI), 0};
    if(kja_classic::cursor(input)){angles[PITCH]=ps.viewangles[PITCH];angles[YAW]=ps.viewangles[YAW];}
    SetClientViewAngle(ent, angles);
    ps.legsYaw = input.player_yaw_k2 * 180.0f / float(M_PI);
    PlayerStateToEntityState(&ps, &ent->s);
    gi.linkentity(ent);
    // DL13 pauses world snapshots while following. Seed BOTH interpolation
    // endpoints, otherwise the first unpaused view publishes the pre-dialogue
    // position and K2 would pull the body back before a fresh snapshot arrives.
    cg.predicted_player_state=ps;
    for(snapshot_t* snapshot : {cg.snap,cg.nextSnap})if(snapshot){
        snapshot->ps=ps;
        for(int i=0;i<snapshot->numEntities;++i)
            if(snapshot->entities[i].number==ent->s.number)snapshot->entities[i].pos=ent->s.pos;
    }
    centity_t& cent=cg_entities[0];
    VectorCopy(ps.origin,cent.lerpOrigin);
    cent.currentState.pos=ent->s.pos;
    VectorClear(cg.predictedError);cg.predictedErrorTime=0;
    const auto s=kja_get_script(&input);
    followEpoch=s.tag==KJA_SCRIPT_TAG?s.epoch:0;followFrame=input.frame;
}

// Playtest 2026-10-04: a K2-snapped position (floor inside a pillar) wedged the player inside a brush. Never leave the
// player box in solid: step up to the first free space (<= 13 m) and settle onto the surface below it.
static bool BoxSolid(gentity_t* ent, const vec3_t p) {
    trace_t t;
    gi.trace(&t, p, ent->mins, ent->maxs, p, 0, MASK_PLAYERSOLID, G2_NOCOLLIDE, 0);
    return t.startsolid || t.allsolid;
}
static bool ResumeSafe(gentity_t* ent) {
    if(ent->client->noclip)return true; // CONSOLE01: deliberate movement through solid space
    if(kja_handoff_ja::safe())return kja_handoff_ja::exact_clear(ent);
    vec3_t p;VectorCopy(ent->client->ps.origin,p);
    if(!BoxSolid(ent,p))return true;
    // The existing SP brush-plane clearance is the only permitted correction.
    // A K2 pose deeper inside different JA geometry keeps K2 in control.
    p[2]+=1.0f;return !BoxSolid(ent,p);
}
static void Unstick(gentity_t* ent) {
    if(ent->client->noclip)return; // CONSOLE01: native PM_NOCLIP owns the flight
    if(kja_handoff_ja::safe())return;
    vec3_t p; VectorCopy(ent->client->ps.origin, p);
    if (!BoxSolid(ent, p)) return;
    for (int i = 1; i <= 120; ++i) {
        vec3_t q = {p[0], p[1], p[2] + i * 4.0f};
        if (BoxSolid(ent, q)) continue;
        trace_t t; vec3_t down = {q[0], q[1], p[2]};
        gi.trace(&t, q, ent->mins, ent->maxs, down, 0, MASK_PLAYERSOLID, G2_NOCOLLIDE, 0);
        VectorCopy(t.endpos, ent->client->ps.origin);
        VectorCopy(t.endpos, ent->currentOrigin);
        VectorClear(ent->client->ps.velocity);
        ent->client->ps.groundEntityNum = ENTITYNUM_NONE;
        gi.linkentity(ent);
        gi.Printf("KJA: unstuck %.0f units up\n", t.endpos[2] - p[2]);
        return;
    }
}

static void ReleaseFollow(gentity_t* ent) {
    if (!wasFollowing || follow || frozen) return;
    if(kja_handoff_ja::safe()){VectorClear(ent->client->ps.velocity);wasFollowing=false;KJA_Freeze02Handback(ent);
        kja_playfix12v::handback(ent,input.player_feet_k2.z,mapping.data->units_per_metre,mapping.data->feet_offset_units);return;} // FREEZE02: hand-back check under the latch too
    // K2 feet commonly lie exactly on a brush plane. Apply SP's collision clearance
    // only if that exact pose is solid, so a floor handback does not wedge Pmove.
    trace_t trace;
    vec3_t start;
    VectorCopy(ent->client->ps.origin, start);
    gi.trace(&trace, start, ent->mins, ent->maxs, start, 0, MASK_PLAYERSOLID, G2_NOCOLLIDE, 0);
    if (trace.startsolid || trace.allsolid) {
        start[2] += 1.0f;
        gi.trace(&trace, start, ent->mins, ent->maxs, start, 0, MASK_PLAYERSOLID, G2_NOCOLLIDE, 0);
        if (!trace.startsolid && !trace.allsolid) {
            VectorCopy(start, ent->client->ps.origin);
            VectorCopy(start, ent->currentOrigin);
            gi.linkentity(ent);
        }
    }
    if(!followEpoch)Unstick(ent); // DL13 requires a safe final-pose acknowledgement.
    VectorClear(ent->client->ps.velocity);
    wasFollowing = false;
    KJA_Freeze02Handback(ent); // FREEZE02 v001
    kja_playfix12v::handback(ent,input.player_feet_k2.z,mapping.data->units_per_metre,mapping.data->feet_offset_units);
}

static bool MDMove13S1Receive(const char*);
static void Commands(gentity_t* ent) {
    if (!kja::fresh(input) || !(input.flags & KJA_K2_RUNNING) || input.command_seq == ack) return;
    // SPECIALRC01 EXEC is synchronous game input, never a console command. Ack follows the actual attempt/publication.
    if(kja_specialrc_ja::receive(input))return;
    // Acknowledge a command once, including rejected invalid poses. No protocol error field exists.
    ack = input.command_seq;
    switch (input.command) {
    case KJA_CMD_TELEPORT:
        if(kja_handoff_ja::safe())break; // VERT02 uses exact native-follow + clearance ack
        if(kja_script_blocked(&input))break; // ack/discard an obsolete activation
        if (kja::finite(input.command_pos_k2) && std::isfinite(input.command_yaw_k2)) {
            const float s = mapping.data->units_per_metre;
            vec3_t origin = {input.command_pos_k2.x*s, input.command_pos_k2.y*s,
                input.command_pos_k2.z*s + mapping.data->feet_offset_units};
            vec3_t angles = {0, input.command_yaw_k2 * 180.0f / float(M_PI), 0};
            // Preserve SP's one-unit lift: an exact brush-plane origin is allsolid.
            // Pmove then settles at its native 0.125-unit collision clearance.
            TeleportPlayer(ent, origin, angles);
            ent->client->ps.groundEntityNum = ENTITYNUM_NONE;
            ent->client->ps.forceJumpZStart = 0;
            ent->client->ps.pm_time = 0;
            ent->client->ps.pm_flags &= ~(PMF_TIME_KNOCKBACK | PMF_JUMP_HELD);
            Unstick(ent);
        } else gi.Printf("KJA: rejected non-finite TELEPORT\n");
        break;
    case KJA_CMD_RESET:
        if(kja_script_blocked(&input))break;
        // SP respawn() loads an autosave. ClientSpawn(eNO) is the actual map-spawn path.
        KJA_ForceClose(); KJA_VfxClose(); kja_classic::close(); kja_classic::camera(kja_k2_block{}); KJA_NpcClose(); KJA_CombatClose(); KJA_EquipmentForget();
        castGuard.revoke();
        resetting = true;
        ClientSpawn(ent, eNO);
        resetting = false;
        VectorClear(ent->client->ps.velocity);
        break;
    case KJA_CMD_EXEC: {
        char text[130];
        memcpy(text, input.command_text, 128);
        text[128] = 0;
        if(MDMove13S1Receive(text))break;
        size_t len = strlen(text);
        text[len] = '\n'; text[len + 1] = 0;
        gi.SendConsoleCommand(text);
        break;
    }
    default: break;
    }
}

#include "jump13r_ja_v004.inl" // JUMP13R press lifetime and Pmove acknowledgement
#include "mdmove13s1_ja_v004.inl"
extern bool KJA_MdcDuelOwns(gentity_t*);
extern qboolean PM_KickMove(int);
#include "unarmspec355_ja_v001.inl"
#include "mdcombat01_ja_v001.inl"
static bool MDMove13S1Receive(const char* text){return mdmove13s1_ja::receive(text);}
void KJA_MdForce13S1Frame(gentity_t*,usercmd_t*,const kja_k2_block&,bool,bool);
#include "mdjet13s1_ja_v002.inl" // MDJET13S1 bounded trace-only burst
void KJA_RancorCounterCmd(gentity_t*,usercmd_t*); // OBERONGRAB paired NPC185 entry
#include "kjfp_sp.inl"
#if defined(KJA_K1_CAMPAIGN)
#include "forcefix01_campaign_ja_v001.inl"
#endif
#include "kjfd_presentation.inl"
static bool KJA_BHGear02Key(const kja_k2_block& state, const char* name) {
    // 355: the launcher's key file does not carry the gear keys, so the shipped defaults live here (DIK codes).
    static const struct { const char* id; const char* key; } defaults[] = {{"kja_gearuse_key","43"},{"kja_gearnext_key","209"},
        {"kja_gearreel_key","201"},{"kja_gearmenu_key","40"},{"kja_gearflight_key","49"},{"kja_gearboost_key","57"}};
    const char* stock = "0";
    for (const auto& d : defaults) if (!Q_stricmp(name,d.id)) stock = d.key;
    const auto* setting = gi.cvar(name, stock, 0);
    const int key = setting ? setting->integer : 0;
    return key > 0 && key < 256 && (state.keys_down[key >> 5] & (1u << (key & 31))) != 0;
}
void KJA_PlayerJetForceDrop(gentity_t* e,const char* reason){
    if(e && e==&g_entities[0])bhgear::traversal().endFlight50(reason);
}
bool KJA_PlayerJetBoost50(){return bhgear::traversal().boostKey;}
bool KJA_PlayerJetCushion(gentity_t* e) {
    auto& t=bhgear::traversal();
    return e && e->s.number==0 && e->health>0 && t.available && t.equippedAndTrained(bhgear::Gear::jet);
}
bool KJA_PlayerJetPowered(gentity_t* e){return bhgear::traversal().flightOwned(e);}
bool KJA_PlayerJetMoved(gentity_t* e){
    const auto& t=bhgear::traversal();
    return t.flightOwned(e) && t.sim.jetActive;
}
bool KJA_PlayerJetTakeoffPose(){return bhgear::traversal().consumeTakeoffPose();}
bool KJA_PlayerJetAnimatingLift(){return bhgear::traversal().animateLift;}
float KJA_PlayerJetUnits(){return bhgear::traversal().wristUnits;}
static bool flameCamera273(kja_ja_block& view) {
    const auto& packet=mapping.data->ja;
    const auto seq=packet.seq;
    MemoryBarrier();
    if (seq&1u) return false;
    memcpy(&view,&packet,sizeof view);
    MemoryBarrier();
    const auto now=kja::now();
    return packet.seq==seq && view.frame && view.qpc && view.qpc<=now &&
        now-view.qpc<=kja::frequency()*150/1000 &&
        (view.flags&(KJA_JA_RUNNING|KJA_JA_INPUT_LIVE))==(KJA_JA_RUNNING|KJA_JA_INPUT_LIVE) &&
        !(view.flags&(KJA_JA_DEAD|KJA_JA_FOLLOWING|KJA_JA_PAUSED)) &&
        std::isfinite(view.fov_x_deg) && view.fov_x_deg>0.f &&
        kja::finite(view.cam_pos_k2) && kja::finite(view.cam_forward);
}

bool KJA_ClientThink(gentity_t* ent, usercmd_t* cmd) {
    slam349::restore();
    if (ent->s.number != 0 || !ent->client || resetting) return false;
    if (!KJA_GameEnabled()) { bhgear::stopTraversal(); kja_md_game::Disable(); follow = false; ReleaseFollow(ent); kja_speed_ja::Disable(); kja_forcejka_speed::Restore("disabled"); return false; }
    ReadInput();
    if(observer352) return true;
    { kja_loadout gearLoad={};kja_get_loadout(&input,&gearLoad);
      using FlameStop=flamelive273::Stop;
      const auto script=kja_get_script(&input);
      const auto& ps=ent->client->ps;
      FlameStop flameStop=FlameStop::Authority;
      if (script.reason==KJA_SCRIPT_LOADING) flameStop=FlameStop::Load;
      else if (input.combat_mode!=KJA_COMBAT_ACTION) flameStop=FlameStop::Classic;
      else if (ent->health<=0 || KJA_CombatPlayerDead()) flameStop=FlameStop::Death;
      else if (PM_InKnockDown(&ent->client->ps)) flameStop=FlameStop::Knockdown;
      else if (KJA_NpcHeld(ent) || (ps.forcePowersActive&(1<<FP_GRIP))) flameStop=FlameStop::Grip;
      else if (script.reason==KJA_SCRIPT_SERVER_DIALOGUE || script.reason==KJA_SCRIPT_CLIENT_DIALOGUE)
          flameStop=FlameStop::Dialogue;
      else if (input.flags&KJA_K2_GUI_OPEN) flameStop=FlameStop::Menu;
      else if (!kja::live(input)) flameStop=FlameStop::Focus;
      bhgear::syncTraversal(kja::fresh(input) && kja::live(input) && !kja_script_blocked(&input) &&
          kja::finite(input.player_feet_k2) && live && !frozen && !follow && !kja_handoff_ja::moving() &&
          !kja_classic::cursor(input) && input.combat_mode == KJA_COMBAT_ACTION && input.player_owner == KJA_OWNER_JA &&
          !KJA_NpcHeld(ent) && !KJA_NpcFrozen(ent) && !KJA_CombatPlayerDead() && ent->client->ps.pm_type==PM_NORMAL &&
          kja_valid_loadout(&gearLoad) && CastGuardEligible(ent), // JETFLIGHT50: pain/parry is not a gear boundary
          flameStop,input.module_name,gearLoad.player_id,input.frame,input.qpc);
      bhgear::traversal().wristUnits=mapping.data->units_per_metre;
      bhgear::traversal().boostKey=(input.keys_down[42/32]&(1u<<(42%32))) || (input.keys_down[54/32]&(1u<<(54%32)));
      bhgear::traversal().physicalKeys({
          KJA_BHGear02Key(input, "kja_gearuse_key"), KJA_BHGear02Key(input, "kja_gearnext_key"),
          KJA_BHGear02Key(input, "kja_gearreel_key"), KJA_BHGear02Key(input, "kja_gearmenu_key")},
          KJA_BHGear02Key(input, "kja_gearflight_key"), (input.keys_down[57/32]&(1u<<(57%32)))!=0,
          ((input.keys_down[0] & (1u<<29)) || (input.keys_down[157>>5] & (1u<<(157&31)))));
      bhgear::traversal().prepareFlight(ent,cmd);
      if (bhgear::traversal().available) {
          const bool swapping=ps.weaponstate==WEAPON_DROPPING || ps.weaponstate==WEAPON_RAISING;
          if (flameStop==FlameStop::Grip || flameStop==FlameStop::Knockdown || swapping ||
              !cmd || ent->waterlevel || ent->client->noclip ||
              cmd->serverTime-ps.commandTime>200) {
              bhgear::traversal().flameSuspend(swapping && flameStop==FlameStop::Authority ?
                  FlameStop::WrongItem : flameStop);
          } else {
              kja_ja_block view{};
              bhgear::traversal().flameFrame(*ent,flameCamera273(view)?&view:nullptr);
          }
      }
    }
    md13s1_ja::apply(ent,cmd,input,live&&!frozen&&!follow&&!resetting&&!kja_handoff_ja::moving()&&!KJA_NpcHeld(ent));
    // Advance the native jump channel even during flight so a Space press cannot replay on landing.
    jump13r_ja::frame(ent,cmd);
    if (cmd && KJA_PlayerJetPowered(ent)) cmd->upmove=0;
    if(kja_handoff_ja::moving()){cmd->buttons=0;cmd->generic_cmd=0;cmd->upmove=0;}
    KJA_VfxPulse(input,mapping.data->units_per_metre);
    Commands(ent);
    const auto slam_cast_state=kja_get_throw(&input);
    const auto slam_cast_row=kja_throw_force_spell(&slam_cast_state);
    const bool slam_plant_signal=kja_throw_busy(&slam_cast_state)&&
        (slam_cast_row==310u||slam_cast_row==311u);
    const bool slam_plant=slam_plant_signal&&SlamPlantEligible(ent);
    const int gunplayPhysicalButtons=cmd?cmd->buttons:0;
    KJA_EquipmentApply(ent,input,cmd);
    KJA_ItemsPulse(input,*mapping.data,live);
    kja_console_ja::restore(ent);
    KJA_ForceFrame(input,cmd,mapping.data->units_per_metre);
    kjfd_fx::tick(ent,live&&!frozen&&!follow&&!resetting,mapping.data->units_per_metre);
    kja_console_ja::apply(ent);
#if defined(KJA_K1_CAMPAIGN)
    forcefix01_campaign_frame(ent,live && !frozen,follow,mapping.data->units_per_metre);
#else
    kjfp::presentation(ent,live && !frozen,mapping.data->units_per_metre);
#endif
    kja_input_ja02::apply(ent,input,cmd,live);
    kja_paid_throw::frame(ent);
    KJA_BlasterChargeInput(ent,cmd,gunplayPhysicalButtons,live&&!frozen&&kja::live(input)&&
        input.combat_mode==KJA_COMBAT_ACTION&&kja_input_ja02::state.drawn&&!kja_classic::cursor(input)&&
        !kja_handoff_ja::moving()&&!KJA_NpcHeld(ent)&&!KJA_NpcFrozen(ent));
    {   // THROWNATIVE v001 (director 2026-10-04: the saber throw is gated behind KOTOR's Lightsaber Throw power and is
        // KOTOR's native throw at the targeted enemy). K2 publishes kja_throw_state (protocol/kja_throw_THROWNATIVE_v001.h).
        // JA launches its own saber only when K2 says the power is known and payable and K2 is not throwing natively; a
        // lone alt attack is dropped otherwise (attack+alt katas stay). While K2's native throw plays, JA holds attacks
        // and movement so the K2 throw animation is not dragged around.
        const kja_throw_state t=kja_get_throw(&input);
        playerState_t& ps=ent->client->ps;
        // Verification v001: PM_SaberThrowable (bg_pmove.cpp) needs the pmove globals, so mirror it here. A staff stance or
        // a non-throwable saber kicks with a lone alt attack; that kick stays unless K2 throws natively on the press.
        auto throwable=[&ps]()->int{
            if(ps.saberAnimLevel==SS_STAFF)return 0;
            if(!(ps.saber[0].saberFlags&SFL_NOT_THROWABLE))return 1;
            if(!(ps.saber[0].saberFlags&SFL_SINGLE_BLADE_THROWABLE)||ps.saber[0].numBlades<=1)return 0;
            int on=0;for(int i=0;i<ps.saber[0].numBlades;++i)if(ps.saber[0].blade[i].active)++on;
            return on==1;};
        if(cmd&&ps.weapon==WP_SABER&&kja_throw_drop_alt(&t,(cmd->buttons&BUTTON_ALT_ATTACK)!=0,(cmd->buttons&BUTTON_ATTACK)!=0,ps.saberInFlight,throwable())){
            cmd->buttons&=~BUTTON_ALT_ATTACK;
            static int dropped=0;if(dropped++<8||dropped%100==0)gi.Printf("KJA: saber throw input held by K2 (tag=%d flags=0x%x spell=%u)\n",t.tag==KJA_THROW_TAG,t.flags,t.spell);
        }
        // merge v004z: FP02's K2-acquired gate stays as the fallback while K2 publishes no throw state (older bridge).
        if(cmd&&t.tag!=KJA_THROW_TAG&&ps.weapon==WP_SABER&&!KJA_ForceAllowed(ent,FP_SABERTHROW))cmd->buttons&=~BUTTON_ALT_ATTACK;
         if(cmd&&kja_throw_busy(&t)&&(!slam_plant_signal||slam_plant)){
             cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);
             if(!KJA_PlayerJetPowered(ent)){cmd->forwardmove=cmd->rightmove=0;if(cmd->upmove>0)cmd->upmove=0;}
         }
        // Claude 2026-10-04: a native K2 Force cast keeps JA locomotion; play JKA's torso gesture once per cast.
        // FCAST01 (Claude 2026-10-04): the gesture follows the K2 cast row (older K2 bridge: row 0xFFF -> push); lightning,
        // grip and drain hold for K2's cast window, then release. Pose only: K2's beam/VFX are what the player sees.
        // GRIP02 (c007 F5, 2026-10-06): versioned FCAST01/CASTGUARD01 block, kja_cast_gesture_GRIP02_v001.h run() (same order
        // and castGuard calls). A grip gesture follows the JA GRIP hold once one was seen in this episode (F-up -> victim
        // suspended -> RELEASE once); before it, K2's cast window counts only while F is held. The grip hold pose is sustained
        // every think like stock JA ForceGrip (no restart on timer expiry, timer floor 100, saber kept out).
        // Lightning/drain/push/self keep the FCAST01 rule.
        {static kja_cast_gesture02::Window castWindow;static kja_cast_gesture02::Throttle castLog;
         const auto in=CastGestureInput(ent,t);
         const auto r=kja_cast_gesture02::run(castWindow,castGuard,ps,in,
             [ent](int a){
                 NPC_SetAnim(ent,SETANIM_TORSO,a,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
             });
         if((r.begin||r.ended)&&castLog.next())
             gi.Printf("CASTGUARD02 %s episode=%u gesture=%d spell=%u source=%s valid=%d boundary=%s fheld=%d k2cast=%d grip_hold=%d"
                 " interrupted=%d eligible=%d hard=%d torso=%d timer=%d\n",r.begin?"begin":r.release?"release":"end",castGuard.episode,
                 r.begin?r.gesture:r.oldGesture,r.row,kja_cast_gesture02::source_name(r.source),int(in.link),
                 kja_grip::reason_name(KJA_GripBoundary()),int(in.fheld),int(in.k2cast),int(in.grip_hold),int(castGuard.interrupted),
                 int(in.eligible),int(in.hard),ps.torsoAnim,ps.torsoAnimTimer);
          if(r.begin && KJA_PlayerJetPowered(ent))
              gi.Printf("JETFLIGHT50 cast spell=%u gesture=%d torso=%d legs=%d\n",
                        r.row,r.gesture,ps.torsoAnim,ps.legsAnim);
          if(r.force_now&&cmd)cmd->buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);}

    }
    // CM01: attacks stay native; JA's walk modifier and movement axes survive.
    if(kja_classic::cursor(input)&&cmd){cmd->buttons&=BUTTON_WALKING;cmd->generic_cmd=0;}
    kja_handoff_ja::steer(ent,cmd);
    CancelActions(ent);
    ReleaseFollow(ent);
    if (follow) wasFollowing = true;
    // SPEED01 v001: scale for this think's ClientAlterSpeed (1 while frozen, STUN01-held or VERT02 safe-moving).
    kja_speed_ja::Frame(ent,input,live,frozen,KJA_NpcHeld(ent),kja_handoff_ja::moving());
    kja_forcejka_speed::Frame(ent,input,live,frozen||KJA_NpcHeld(ent)||kja_handoff_ja::moving());
    kja_droid_ja::command(ent,cmd);
    kja_specialrc_ja::prepare(ent,input,cmd,live&&!frozen&&!kja_classic::cursor(input)
        &&!kja_handoff_ja::moving()&&!KJA_NpcHeld(ent)&&!KJA_NpcFrozen(ent)&&kja_input_ja02::state.drawn);
    if(live&&!frozen&&!follow&&!kja_handoff_ja::moving())unarmspec355::frame(ent,cmd); // UNARMSPEC355
    mdc_ja::frame(ent,cmd);
    kja_md_game::Frame(ent,cmd); // MDFEATURES: native Pmove speed, no blocking or damage rule changes
    mdmove13s1_ja::frame(ent,cmd);
    // MDFORCE13S1 reuses the EXISTING dash action; no keymap or JUMP13R press changes.
    KJA_MdForce13S1Frame(ent,cmd,input,live&&!frozen&&!kja_handoff_ja::moving()&&!slam_plant
        &&CastGuardEligible(ent)&&!CastGuardInterrupted(ent)&&!KJA_NpcHeld(ent)&&!KJA_NpcFrozen(ent)
        &&!KJA_RancorHeld(ent)&&!kja_classic::cursor(input)&&!kja_droid_ja::active
        &&!KJA_GripGesture()&&!PM_InKnockDown(&ent->client->ps)
        &&!(cmd->buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK))&&ent->client->ps.weaponTime<=0,
        kja_md_game::dashDik&&kja_md_game::key(input,kja_md_game::dashDik->integer));
    if(mdc_ja::enabled)mdc_ja::publish(); // after both movement owners spend this frame
    // STUN01 is last: adapters above cannot reintroduce attacks/motion. Camera angles stay live.
    if(!frozen&&live&&KJA_NpcHeld(ent)) {
        KJA_NpcPlayerCmd(ent,cmd);
        PM_UpdateViewAngles(&ent->client->ps,cmd,ent);
        ent->client->usercmd=*cmd;ent->client->ps.commandTime=cmd->serverTime;
        PlayerStateToEntityState(&ent->client->ps,&ent->s);gi.linkentity(ent);
        return true; // no stock Force update, weapon fire, jump, Pmove or idle overwrite during a hold
    }
    if(!frozen&&live&&kja_playfix12v::rancor_on()&&KJA_RancorHeld(ent)){
        KJA_RancorCmd(ent,cmd); // also service K2-roll escape when hand-cut is disabled
        // Counter/Force input remains authoritative. Stock ClientThink_real
        // resets PM_FREEZE to PM_NORMAL and would let gravity fight the live hand.
        PM_UpdateViewAngles(&ent->client->ps,cmd,ent);
        ent->client->usercmd=*cmd;ent->client->ps.commandTime=cmd->serverTime;
        PlayerStateToEntityState(&ent->client->ps,&ent->s);gi.linkentity(ent);
        return true;
    }
    if(!frozen&&live)KJA_RancorCounterCmd(ent,cmd);
    // Stop voluntary carry-through before stock Pmove, after the movement adapters.
    // Leave gravity, ground traces, knockback, vehicles and moving supports to Pmove.
    if(cmd&&slam_plant&&SlamPlantEligible(ent)){
        auto& slam_ps=ent->client->ps;
        cmd->forwardmove=cmd->rightmove=cmd->upmove=0;
        slam_ps.velocity[0]=slam_ps.velocity[1]=0.f;
    }
    if (!frozen) { KJA_CombatInput(ent,cmd); Unstick(ent); if(!ent->client->noclip)KJA_Freeze02Think(ent, cmd); return false; } // FREEZE02 v001: grace self-check + bridge nudge requests
    if (follow) FollowPlayer(ent);
    else VectorClear(ent->client->ps.velocity);
    // Skip Pmove entirely: PM_FREEZE alone can still be reset by ClientThink_real.
    cmd->forwardmove = cmd->rightmove = cmd->upmove = 0;
    cmd->buttons = 0;cmd->generic_cmd=0;
    ent->client->usercmd = *cmd;
    ent->client->ps.commandTime = cmd->serverTime;
    PlayerStateToEntityState(&ent->client->ps, &ent->s);
    return true;
}

void KJA_PrepareView() {
    slam349::restore();
    KJA_PoseBeginFrame();
    if (!KJA_GameEnabled() || !g_entities[0].client) {
        KJA_PaidThrowCancel(&g_entities[0]);
        KJA_PaidThrowEnd(kja_throwfix02::End::mode_switch);
        kja_forcejka_speed::Restore("view_disabled");
        return;
    }
    ReadInput();
    if(observer352) return;
    kja_forcejka_speed::Boundary(input,live&&!frozen&&g_entities[0].health>0);
    KJA_VfxPulse(input,mapping.data->units_per_metre);
    KJA_EquipmentApply(&g_entities[0],input,nullptr);
    kja_input_ja02::apply(&g_entities[0],input,nullptr,live);
    kja_paid_throw::frame(&g_entities[0]);
    KJA_ItemsPulse(input,*mapping.data,live);
    kja_console_ja::restore(&g_entities[0]);
    KJA_ForceFrame(input,nullptr,mapping.data->units_per_metre);
    kja_console_ja::apply(&g_entities[0]);
    CancelActions(&g_entities[0]);
    ReleaseFollow(&g_entities[0]);
    if(live)KJA_NpcPlayerCmd(&g_entities[0],nullptr); // STUN01: keep the reaction after equipment/Force adapters
    // Following is evaluated every rendered frame, even between server commands.
    if (follow) { FollowPlayer(&g_entities[0]); wasFollowing = true; }
    if (frozen) {
        VectorClear(g_entities[0].client->ps.velocity);
        cg.predicted_player_state = g_entities[0].client->ps;
        VectorClear(cg.predictedError);
    }
    slam349::present(g_entities[0]);
}

static kja_vec3 Vec(const vec3_t v, float divisor = 1.0f) {
    kja_vec3 out = {v[0]/divisor, v[1]/divisor, v[2]/divisor}; return out;
}
static bool Wall(int a) {
    return (a >= BOTH_WALL_RUN_RIGHT && a <= BOTH_WALL_FLIP_LEFT)
        || (a >= BOTH_FORCEWALLRUNFLIP_START && a <= BOTH_FORCEWALLRELEASE_RIGHT)
        || a == BOTH_WALL_FLIP_BACK1 || a == BOTH_WALL_FLIP_BACK2;
}
static bool Acrobat(int a) {
    return Wall(a) || (a >= BOTH_FLIP_F && a <= BOTH_ROLL_R)
        || (a >= BOTH_ARIAL_LEFT && a <= BOTH_BUTTERFLY_RIGHT)
        || (a >= BOTH_ARIAL_F1 && a <= BOTH_BUTTERFLY_FL1)
        || (a >= BOTH_FLIP_ATTACK7 && a <= BOTH_FLIP_LAND) || a == BOTH_ROLL_STAB
        || (a >= BOTH_GETUP_BROLL_B && a <= BOTH_GETUP_FROLL_R);
}

#include "engine13s_game_v001.h"
void KJA_PublishView() {
    struct RestoreSlamView { ~RestoreSlamView(){slam349::restore();} } restoreSlamView;
    kja_k2_block latest{};
    // HEARTBEAT353: only an explicit, current native scene packet silences the publisher. With no host yet (the launcher
    // waits for two heartbeats before it starts the game) or a stale host, the heartbeat goes out as before SCENEGUARD352.
    if(!mapping.data) return;
    if(mapping.read(latest) && kja::fresh(latest)) {
        const auto scene353=kja_get_script(&latest);
        if(scene353.tag==KJA_SCRIPT_TAG && (scene353.flags&KJA_SCRIPT_OBSERVER352)) return;
    }
    PRESENT01_PumpCue();
    if (!KJA_GameEnabled() || !cg.snap || !g_entities[0].client) return;
    const playerState_t& ps = cg.predicted_player_state;
    const centity_t& cent = cg_entities[0];
    const float scale = mapping.data->units_per_metre;
    kja_ja_block out = {};
    kja_specialrc_ja::publish(ack,input.command_seq); // SPECIALRC01: native result, not an estimated animation delay
    out.frame = ++frame; out.qpc = kja::now(); out.ack_command_seq = ack;
    out.flags = KJA_JA_RUNNING;
    out.feet_k2 = Vec(cent.lerpOrigin, scale);
    out.feet_k2.z -= mapping.data->feet_offset_units / scale;
    out.velocity_k2 = Vec(ps.velocity, scale);
    out.body_yaw_k2 = kja_droid_ja::body_yaw(g_entities[0].client->ps.legsYaw * float(M_PI) / 180.0f);
    out.view_yaw_k2 = ps.viewangles[YAW] * float(M_PI) / 180.0f;
    out.view_pitch_deg = ps.viewangles[PITCH];
    out.cam_pos_k2 = Vec(cg.refdef.vieworg, scale);
    out.cam_forward = Vec(cg.refdef.viewaxis[0]);
    out.cam_left = Vec(cg.refdef.viewaxis[1]);
    out.cam_up = Vec(cg.refdef.viewaxis[2]);
    out.fov_x_deg = cg.refdef.fov_x; out.fov_y_deg = cg.refdef.fov_y;
    // SP has separate legsAnimTimer/torsoAnimTimer and no MP ANIM_TOGGLEBIT in anim numbers.
    out.legs_anim = ps.legsAnim; out.torso_anim = ps.torsoAnim; out.legs_anim_time_s = -1;
    out.pm_type = ps.pm_type; out.pm_flags = ps.pm_flags;
    out.ground_entity = ps.groundEntityNum == ENTITYNUM_NONE ? -1 : ps.groundEntityNum;
    out.health = ps.stats[STAT_HEALTH]; out.force_power = ps.forcePower;
    if (out.ground_entity >= 0) out.flags |= KJA_JA_ON_GROUND; else out.flags |= KJA_JA_IN_AIR;
    if (ps.pm_flags & PMF_DUCKED) out.flags |= KJA_JA_CROUCHED;
    if (cg.renderingThirdPerson) out.flags |= KJA_JA_THIRD_PERSON;
    if (ps.forceJumpZStart && out.ground_entity < 0) out.flags |= KJA_JA_FORCE_JUMP;
    if (Wall(out.legs_anim) || Wall(out.torso_anim)) out.flags |= KJA_JA_WALL_MOVE;
    if (Acrobat(out.legs_anim) || Acrobat(out.torso_anim)) out.flags |= KJA_JA_ACROBATIC;
    if (out.health <= 0) out.flags |= KJA_JA_DEAD;
    if (live) out.flags |= KJA_JA_INPUT_LIVE;
    if (frozen && !follow) out.flags |= KJA_JA_PAUSED;
    if (follow) out.flags |= KJA_JA_FOLLOWING;
    // The lit state comes from the authoritative game ps (cg.predicted_player_state only mirrors it while following).
    if (g_entities[0].client && g_entities[0].client->ps.weapon == WP_SABER && g_entities[0].client->ps.SaberActive()) out.flags |= KJA_JA_SABER_LIT;
    vec3_t start, end;
    VectorCopy(cent.lerpOrigin, start);
    start[2] -= mapping.data->feet_offset_units;
    start[2] += 0.25f;
    VectorCopy(start, end); end[2] -= scale * 1024.0f;
    trace_t trace;
    gi.trace(&trace, start, NULL, NULL, end, 0, MASK_SOLID, G2_NOCOLLIDE, 0);
    out.ground_below_m = trace.fraction == 1.0f ? -1.0f : (start[2] - trace.endpos[2] - 0.25f) / scale;
    if (out.ground_below_m < 0 && trace.fraction < 1.0f) out.ground_below_m = 0;
    gi.Cvar_VariableStringBuffer("mapname", out.map_name, sizeof(out.map_name));
    KJA_EquipmentStatus(out);
    KJA_ItemsStatus(*mapping.data);
    // SABERUNLOCK01 v001: a lit saber swing that touches a bound door/placeable reports one contact; K2 runs its own Use Lightsaber.
    kja_saberunlock_game::frame(&g_entities[0],input,live&&!frozen&&!follow&&input.player_owner==KJA_OWNER_JA
        &&input.combat_mode==KJA_COMBAT_ACTION&&!kja_script_blocked(&input),scale);
    KJA_ForcePublish();
    // DOORBASH01 v001: a drawn melee swing that touches a bound door/placeable reports one contact; K2 runs its own Bash.
    kja_doorbash_game::frame(&g_entities[0],input,live&&!frozen&&!follow&&input.player_owner==KJA_OWNER_JA
        &&input.combat_mode==KJA_COMBAT_ACTION&&!kja_script_blocked(&input),scale);
    // BASH02 v001: same swing, same one-contact rule; tests the K2-published boxes of bashable objects JA has no brush for.
    kja_bashproxy_game::frame(&g_entities[0],input,live&&!frozen&&!follow&&input.player_owner==KJA_OWNER_JA
        &&input.combat_mode==KJA_COMBAT_ACTION&&!kja_script_blocked(&input),scale);
    if(follow||party02Holding){
        // Render interpolation can still describe the pre-dialogue position.
        // Handoff acknowledgement must describe the pose actually followed.
        out.feet_k2=Vec(g_entities[0].client->ps.origin,scale);
        out.feet_k2.z-=mapping.data->feet_offset_units/scale;
        // Classic preserves view yaw independently. CG_PlayerAngles can swing
        // hidden JA legs toward that view after FollowPlayer; restore native body
        // heading at publication, without turning the cursor camera.
        if(kja_classic::cursor(input))g_entities[0].client->ps.legsYaw=input.player_yaw_k2*180.f/float(M_PI);
        out.body_yaw_k2=g_entities[0].client->ps.legsYaw*float(M_PI)/180.f;
    }
    const auto& native=g_entities[0].client->ps;
    kja_script_status status={KJA_SCRIPT_TAG,followEpoch,followFrame,
        (frozen?KJA_SCRIPT_FROZEN:0u)|(follow?KJA_SCRIPT_FOLLOWED:0u),
        uint32_t(native.forcePowersActive),native.weaponTime,native.weaponstate,native.saberMove,
        uint32_t(g_entities[0].client->usercmd.buttons),cancellations,uint32_t(level.time)};
    const auto scripted=kja_get_script(&input);
    if(follow&&scripted.tag==KJA_SCRIPT_TAG&&((scripted.flags&KJA_SCRIPT_RESUMING)
        ||((input.flags&KJA_K2_PASSTHROUGH)&&!kja_script_blocked(&input)))
        &&ResumeSafe(&g_entities[0]))status.flags|=KJA_SCRIPT_RESUME_SAFE;
    kja_put_script_status(&out,&status);
    const FpEyeFPV05 fpEyeFPV05=KJA_FpEyeBeginFPV05(out); // FPV05: face offset BEFORE CAM01 so its swept cube clamps it
    if(!g_entities[0].client->noclip&&!CameraExportCAM01(out))out.fov_x_deg=out.fov_y_deg=0; // CONSOLE01 flight uses JA camera without a collision clamp
    KJA_FpEyeEndFPV05(fpEyeFPV05,out);
    KJA_Cam02Observe(out); // CAM02 v001: camera statistics for the live log only (the packet is unchanged)
    KJA_Aim13nView(out); // AIM13N v001: the camera K2 renders (after CAM01/FPV05) and the point under its centre
    kja_handoff_ja::publish(&g_entities[0]);
    mapping.publish(out);
    KJA_PublishPose(out, scale, live);
    Party02Publish(out); // acknowledge only after matching view + pose publication
    KJA_PublishNpcPoses(scale, out.frame, out.qpc); // ENEMY01: slots 1..7, same frame/qpc as slot 0
    KJA_NpcPublish(out.frame, out.qpc);             // status records echo that frame/qpc
    KJA_Engine13SView(out); // first complete JA view/pose, after normal entity pairing
}

// STEALTH01 never caps the existing safe hand-back steering or native/paused follow.
bool KJA_StealthPlayerMotion(){return live&&!frozen&&!follow&&!kja_handoff_ja::moving()&&!kja_handoff_ja::safe();}

#include "present01_peer_v001.inl"
