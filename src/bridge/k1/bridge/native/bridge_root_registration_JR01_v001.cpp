#include "campaign_startup_EGPROFILE01_v002.h"
#include "console363_index.h"
#include <string_view>
#include <atomic>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
namespace kja_throwfix02 { struct SaberImage; }
#include "menu_switch_core_MENUSWITCH02_v001.h"
namespace kja_menuhost02 {void set_reporter(void(*)(const char*));}
#include "menu_navigation_MENUIMPL03_v001.h" // Compile guarded callback surface; native owner still required
#include "campaign_chargen_K1CCIMPL01_v003.h" // No native capability asserted
#include "spawnui02_pixels_v001.h"
#include <intrin.h>
#include <deque>
#include <map>
#include <Xinput.h>
#pragma push_macro("small")
#include <xaudio2.h>
#pragma pop_macro("small")
#include "hunterav162_wire_v001.h"
#include "packstall241_policy_v001.h"
#include "packstall241_timing_v001.h"
namespace packstall241 { inline bool beginDroidSuspend(); inline void endDroidSuspend(); }
#include "MDUI13S1_pad_wire_v003.h"
#include "console01_spawn_CONSOLE01_v001.h"
#include "console01_policy_CONSOLE01_v001.h"
#include "console02_policy_CONSOLE02_v001.h"
#include "console03_pins_CONSOLE03_v001.h"
#include "console03_catalog_CONSOLE03_v001.h"
#include "console03_lease_CONSOLE03_v001.h"
#include "console03_policy_CONSOLE03_v001.h"
#include "console04_pins_CONSOLE04_v001.h"
#include "console04_catalog_CONSOLE04_v001.h"
#include "console04_policy_CONSOLE04_v001.h"
#include "console01_wire_CONSOLE01_v001.h"
#include "devcon_core_DEVCON01_v001.h"
#include "devcon_catalog_DEVCON01_v002.h"
#include "devcon_status_DEVCON01_v002.h"
namespace mdmove13s1_bridge {bool hud_values(int&,int&,int&);extern bool mdcombat;extern int guardKey;bool manual_effective149();}
namespace kja_guardruntime149 {int read(); bool write(int); const char* binding(); bool qualified();}
#define KJA_MDC_HUD 1
namespace {bool devcon_capture();bool console01_noclip_active();void console01_god_frame();bool console01_wrist_plot_lease(uint32_t,uint32_t,uintptr_t);}
#include "../../protocol/kja_souls01_v001.h"
#include "../../protocol/kja_equipment_v001.h"
#include "../../protocol/kja_form_rules_FORM02_v001.h"
#include "../../protocol/kja_style_buffs_FORM02_v001.h"
#include "../../protocol/kja_kickkey_KICKKEY01_v001.h" // (c010 r20): RMB = JKA alt-attack kick whenever not armed
#include "fp_gpu327.h"
#include "perf_io_PERF106_v001.h" // Cached INI sampling, kept-open CSVs, PERF01 slow-frame breadcrumbs
#include "perf61_v001.h" // Once-a-second frame-time percentiles + section averages ([kja] perf61, default off)
#define KJA_TAKEOVER_V003 1
// Each world frame, before Camera::Render, the
// player transform comes from JA and the camera goes through the engine's own override (0x00435F00 reads
// 0x00A32A58 pos / 0x00A32A70 quat when 0x00A32A54 != 0; RE01). INI switches: native, mask_keys.
#include "authority_MODRT02_v001.h" // (c008 A3): supersedes authority_v002.h (DLG01 strict ack, defect D2)
#include "authority_INT04_v001.h" // INT04 (c009 r15): kja_int04::Authority = MODRT02 + lease, no resume over 0x10, yaw fast-accept
#include "authority_B2HANDZ_v001.h" // kja_b2z::Authority = INT04 + the plain-mode K2->JA ground gate (DL13 resume, lease/classic release, TELEPORT re-sync)
#include "overlay_guard_v001.h"
#include "bink_guard_BINK01_v001.h" // (R17 crash): IAT guard for binkw32 BinkGetSummary's TotalReadSpeed overflow (0xC0000095 @ binkw32+0x12296); [kja] bink_summary_guard, default 0
#include "handoff_runtime_VERT02_v001.h"
#include "handoff_process_VERT05a_v001.h"
#include "handoff_boundary_VERT05a_v001.h"
#define KJA_VERT05_BOUNDARY 1
#include "handoff_hooks_VERT02_v001.h"
#include "classic_native_CM01_v001.h"
#include "self_attack_native_K1SELFATK01_v004.h"
#include "campaign_classes_K1CLASS01_v001.h"
#include "issuer_trace_K1SELFATK01_v002.h"
#define KJA_CLASSIC_ROUND_WITNESS 1
#include "stream_fade_K1STUNT01_v001.h"
#include "scripted_DLG01_v001.h"
#include "scene_guard_SCENESAFE01_v001.h"
#include "scene_guard352.h"
#include "scene_modules_SCENESAFE01_v001.h"
#include "input_v002.h"
#include "runtime_INPUT01_v001.h"
#include "classic_hold_trace_v001.h"
#include "interact_native_INT03_v001.h" // INT03 (c008 A1): supersedes interact_INPUT01_v001.h (never include both)
#include "actions_native_INT04_v001.h" // INT04 (c009 r15): holstered action selector over K2's own target action lists
#include "interact_approach_native_INTFIX01_v001.inl"
#include "scene_ownership_K1PLAYFIX01_v001.h"
#include "interact_flow_INT04_v001.h" // INT04: frame driver (lease, drained/stall hold, selector dispatch, Bash waiver arm)
#include "mines_native_MINES01_v001.h" // Disarm/Recover mines in JKA 3P/FP + blaster bolts fire mines natively
#include "ranged_mode_key_RMODE01_v002.h" // (FIREMODE13M): supersedes ranged_mode_key_RMODE01_v001.h (never include both: C2084)
#include "keymap_INTERACT01_v001.h" // (c010 r19): post-resolve R bind in the Action context (signature unchanged)
#include "retreat_native_INT04_v001.h" // INT04: K2-side retreat when JA reports its hull not clear at the hand-back spot
#include "pose_runtime_v004.h"
#include "../../protocol/kja_party_PARTY02_v002.h"
#include <bcrypt.h>
#include <cstdio>
#include <cstdarg>
#include <cwchar>
#include <cstdlib>
#include <intrin.h>
#include "equipment_v001.h"
#include "forcefix05_contract_v001.h"
#include "livekeep_policy_LIVEKEEP01_v001.h"
#include "jkaready13r_policy_v002.h"
#include "engine13s_policy_v001.h"
#include "jkaswitch13s1_policy_v002.h"
#include "module_runtime_MODCOV01_v001.h"
#include "dlg01_sidecar_MODRT02_v001.h" // (c008 A3): VERT02 sidecar resume hold for the DLG01 strict ack (D2)
#include "jkaready13r_wire_bridge_v001.h"
#include "engine13s_wire_bridge_v001.h"
#include "baton_native_BATON01_runtime_v001.h"
#include "playdroid_native_DROIDWHEEL01_v001.h" // (c010 r19): supersedes playdroid_native_PLAYDROID01_v001.h (facts + pure enumerate, native feat abilities)
#include "droidsnd_native_DROIDSND01_v002.h" // K2's own droid servo for the JA-driven Live player; hand-back restore + K2 state gates; animator feed opt-in
#include "../../protocol/kja_actor_equipment_COMP01c_v001.h"
#include "../base/protocol/wristvis233_tracks_v001.h"
#include "wristvis233_media_v001.h"
#include "vfx_native_VFX01_v003.h"
#include "blaster02_native_DUALBLAST03_v001.h"
#include "third_person_actions_native_TPACTION01_v001.h" // Lower-priority inspect/heat presentation
#include "grenade13n_core_GRENADE13N_v001.h" // Grenade knobs, charge strength, tumble (pure; before IT01 draw_grenade)
#include "items_runtime_IT01_v002.h"
#include "../../protocol/kja_grenade_GRENADE01_v001.h" // Shared K2/JA grenade types + aim/arc channel
#include "ads57_v002.h" // Third-person blaster aim, attack bonuses, aim zoom, fire shake (before HEAT01 / FORM02 / DUELCAM13O / FPV01)
#include "combat_runtime_CB01_v002.h" // Corpse ledger keyed on the DISM04 outcome, saber-throw kills, finisher flag
#include "meleefeat57_v002.h" // (ENEMY53): Z melee feat modes in Live Combat (CLASH57)
#include "throwfix02_policy_v001.h"
#include "combat_config_COMBAT01_v001.h"
#include "combat_config_COMBAT02_v001.h"
#include "dism_native_DISM04_v004.h"
#include "mesh_collision_native_MESHCOLL01_v001.h"
#include "crsaber_native_CRSABER13N_v001.h" // Blade radius config + creature saber split line
#include "fp_universal_native_FPUNI01_v001.h"
#include "dism_droid_native_DISMDROID01_v001.h" // Mining-droid mechanical layer (torch break, K2-origin cuts, K2-native FX)
#include "footstep_native_FOOTSTEP01_v001.h" // (R19): K2 PlayFootstep on JA foot contacts for Live bodies (no hook)
#include "hud_target_core_HUD02_v001.h"
#include "items_present_ITEMANIM02_v001.h" // (R15): native item use state played on the K2 body during the IT02 hold
#include "first_person_core_FPV01_v001.h"
#include "first_person_debounce_FPV07_v002.h"
#include "first_person_visibility_FPV02_v001.h"
#include "first_person_race_native_FPV06_v001.h"
#include "fp365_mesh_plan.h"
#include "fp365_profile.h"
#include "sb_campaign_callbacks_v001.h"
#include "sblive01_producers_v001.h"
#include "sbseam03_native_v001.h"
#include "space_campaign158_v001.h"
#include "taris_native_v001.h"
#include "lehon_204_native.h"
#include "leviathan_204_native.h"
#include "galaxy_travel204_native.h"
#include "dlgnull355_v001.h" // Talkers without a model
#include "areafix355_v001.h" // Room map overrun in LoadArea
#include "varlimit355_v001.h" // Global variable limits
#include "first_person_arms_FPV03-PERAGUS_v001.h" // Data-driven FP arm bodies ([kja] first_person_body_arms, default 0)
#include "first_person_presentation_FPV03_v001.h"
#include "first_person_presentation_FPV05_v001.h" // (c007 F4): [kja] first_person_hfov (default 90) + two-sided FP arm draw
// DROIDEYE01 droid optics (QW6). Pure headers here; bridge glue after the CAM01 include.

#include "first_person_fov_FPV09_v001.h"
#include "fp_sabers_FP19B_v001.h"
#include "first_person_weapon_FPWEAP02_v003.h" // Per-family pose rows, species scale, off-hand rotation, pistol off-hand lock
#include "fp_human_runtime_FPHUMAN_v001.h"
#include "fpfix_grips_FPFIX01_v001.h"
#include "fp_grip_FPGRIP01_v001.h" // FPANIM02 FPGRIP01: per weapon model first-person hand contacts ([kja] fp_grip01, default 0)
#include "fp_hand_shot_FPACTION03_v001.h"
#include "fp_flourish_route_FPRIFLE01_v001.h" // First-person X queue / clip route
#include "droid_optics_DROIDEYE01_v001.h"
#include "first_person_gui_FPV08_v002.h"
#include "cursor_native_CURSOR01_v001.h" // Native software/hardware cursor gates
#include "first_person_continuity_FPCONT01_v001.h" // Pure rule, FP kept for K2 GUIs/popups and in-range interactions
#include "crash354_capture.h" // K2 host crash capture (txt + minidump in patches/)
#include "../../protocol/kja_input_win_INPUT02b_v001.h"
#include "input_core_INPUT02b_v001.h"
#include "force_tiers_native_FORCETIER01_v002.h"
#include "wheel_text_INPUT02b_v001.h"
#include "force_selector_native_HUD03_v002.h" // Native K2-control Force selector (GL bar = force_bar_gl fallback)
#include "ordnance243_aim_v001.h"
#include "ordnance243_input_v001.h"
namespace { namespace kja_calo_host { bool playerCordExit62(float out[3], bool* rightSleeve); } } // Whipcord start (body in wristair163_host_v001.inl).
namespace { namespace kja_calo_host { int playerOwnCue62(uint32_t actor,uint32_t area,uint32_t epoch,uint32_t item,unsigned kind); uint32_t playerOwnItem62(); } }
#include "bhkit57_whip_v001.h" // Whipcord row id, cord timeline, JA pull mailbox
#include "bhkit57_g5_v001.h" // Toxic Darts row id
#include "bench57_v001.h" // Hosted-K1 workbench lists tier-0 items
#include "quickslot_native_QUICKSLOT01_v002.h" // Keys 2-7 -> native quick-slot click 0x007516B0 (cycle 0x00752450 with AlternateActions) + KOTOR-font digit labels
#include "force_selector_quickbar_QUICKSLOT01_v002.h" // HUD03 selector in the quick bar's frame/arrows/slot size
#include "gl_quickbar_QUICKSLOT01_v002.h" // Quick-bar-styled GL fallback in the same gap
#include "force_gl_icons_FORCETIER01_v001.h"
#include "force_gate_FP02_v002.h"
#include "saber_gate_v004u.h"
#include "drawsnd01_native_v001.h"
#include "blade_draw_BLADE13K_v001.h" // existing ring diagnostic latches
#include "blade_core_BLADE13L_v004.h"
#include "attack_gate_INT04_v001.h" // INT04: supersedes attack_gate_v004v.h
#include "flourish_FLOURISH04_v001.h" // Custom clip as the Live flourish + latched body yaw (replaces FLOURISH03; never include both)
#include "rage_present_RAGEANIM01_v001.h" // Wookiee Rage + SION01 revival play K2's native forcerage on the body in JKA mode
#include "native_cast_observer_CASTOBS01_v001.h"
#include "native_cast_pose_CASTOBS01_v001.h"
#include "native_cast_receipt_CASTOBS02_v001.h"
#include "native_cast_trace_CASTTRACE01_v001.h"
#include "native_cast_application_CASTOBS01_v001.h"
#include "gui_native_GUI03_v001.h"
#include "camera_distance_native_DUELCAM13O_v001.h" // Gameplay options "Camera Distance" row (GUI03 method)
#include "options_native_OPTMENU13P_v003.h" // Native clone subpage and footer entry
#include "mdcam13s1_decl_v004.h" // Camera presentation declarations
#include "headtex_native_HEADTEX01_v011.h" // HEADTEX01 exact-registry preview qualification

// BUNK50 observes the original calls on the pinned x86 host. Inactive wrappers
// forward unchanged, including if a partial installation could not be rolled back.
namespace kja_bunk50 {
using Word = uint32_t;
using Ptr = uintptr_t;
using Logger = void(*)(const char*, ...);
inline Logger report = nullptr;
inline DWORD owner_thread = 0;
inline volatile LONG enabled = 0;
// Black screen while the KOTOR I wake-up conversation waits for its scene (readiness 0 -> presentation).
// Recorded on t355dw with the movie skipped: the engine draws the standing player + HUD for ~0.8 s
// here whatever global fade the scripts set (the fade takes effect only when the scene presents). Set only for the tracked opening
// dialogue (k_ef02_abort + m01aa_c01_cam); cleared on presentation and on the end callback; 6 s at most. Render reads only this.
inline uint64_t black52_until = 0;
inline bool black52_active() { return black52_until && GetTickCount64() < black52_until; }

inline bool active() {
    return GetCurrentThreadId() == owner_thread && InterlockedCompareExchange(&enabled,0,0) != 0;
}

inline Word read(Ptr address, Word unavailable = 0xffffffffu) {
    __try { return address ? *reinterpret_cast<const Word*>(address) : unavailable; }
    __except(EXCEPTION_EXECUTE_HANDLER) { return unavailable; }
}

template<size_t N>
bool resref_is(Ptr address, const char (&name)[N]) {
    static_assert(N <= 17, "Native CResRef holds 16 bytes");
    constexpr size_t size = N < 17 ? N : 16;
    __try { return address && std::memcmp(reinterpret_cast<const void*>(address),name,size) == 0; }
    __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline bool opening(Ptr dialog) {
    return active() && dialog && resref_is(dialog+0x2c,"k_ef02_abort") &&
           resref_is(dialog+0x50,"m01aa_c01_cam");
}

enum class Check { gate, speaker, listener, stunt, owner, participant_models };
struct ReadyCheck {
    Check check = Check::gate;
    Word id = 0x7f000000u;
    bool found = false;
    bool combat_paused = false;
};
inline ReadyCheck* readiness = nullptr;
inline bool presenting = false;
inline Ptr stop_call = 0;

inline int __fastcall select_entry(Ptr dialog, void*, Ptr owner) {
    const auto tracked = opening(dialog);
    const int index = reinterpret_cast<int(__thiscall*)(Ptr,Ptr)>(0x6c8110)(dialog,owner);
    if (tracked) report("BUNK50 root owner=%08x entry=%d check=%s",read(owner+4),index,
                        index < 0 ? "no_eligible_starting_link" : "selected");
    return index;
}

inline int __fastcall present_entry(Ptr dialog, void*, Ptr owner, int player, Word entry, int* status) {
    const auto original = reinterpret_cast<int(__thiscall*)(Ptr,Ptr,int,Word,int*)>(0x6cc140);
    if (!active()) return original(dialog,owner,player,entry,status);
    const bool previous = presenting;
    const bool tracked = opening(dialog);
    int result = 0;
    if (tracked) report("BUNK50 present begin owner=%08x entry=%d player_arg=%d",read(owner+4),int(entry),player);
    if (tracked) black52_until = 0; // The scene presents - no more black
    presenting = tracked;
    __try { result = original(dialog,owner,player,entry,status); }
    __finally { presenting = previous; }
    if (tracked) {
        const Word native_status = read(reinterpret_cast<Ptr>(status));
        const char* check = native_status == 10 ? "node_participant_not_ready" :
                            result ? "accepted" : entry == 0xffffffffu ? "no_eligible_starting_link" : "presentation_returned_zero";
        report("BUNK50 present end owner=%08x entry=%d result=%d status=%u check=%s wait=%08x deadline=%08x:%08x",
               read(owner+4),int(entry),result,native_status,check,read(owner+0x5c),read(owner+0x3c),read(owner+0x38));
    }
    return result;
}

inline void __fastcall cue(Ptr dialog, void*, Ptr owner, Ptr script) {
    if (active() && presenting && resref_is(script,"k_ef02_first"))
        report("BUNK50 cue script=k_ef02_first owner=%08x",read(owner+4));
    reinterpret_cast<void(__thiscall*)(Ptr,Ptr,Ptr)>(0x6c8070)(dialog,owner,script);
}

inline void __fastcall end_dialog(Ptr dialog, void*, Ptr owner, int native_arg) {
    if (opening(dialog)) {
        black52_until = 0;
        const Ptr call = reinterpret_cast<Ptr>(_ReturnAddress())-5;
        const Word completed = read(dialog+0x70), already_ran = read(dialog+0x168);
        const char* callback = completed == 0xffffffffu || already_ran == 0xffffffffu ? "unreadable" :
                               completed && !already_ran ? "k_ef02_end" : "k_ef02_abort";
        report("BUNK50 end callback=%s owner=%08x call=%08x stop_call=%08x entry=%d completed=%u end_already_ran=%u arg=%d",
               callback,read(owner+4),Word(call),Word(stop_call),int(read(dialog+0x74)),completed,already_ran,native_arg);
    }
    reinterpret_cast<void(__thiscall*)(Ptr,Ptr,int)>(0x6cf740)(dialog,owner,native_arg);
}

inline int __fastcall stop_dialog(Ptr object, void*) {
    const auto original = reinterpret_cast<int(__thiscall*)(Ptr)>(0x546900);
    if (!active()) return original(object);
    const Ptr previous = stop_call;
    int result = 0;
    stop_call = reinterpret_cast<Ptr>(_ReturnAddress())-5;
    __try { result = original(object); }
    __finally { stop_call = previous; }
    return result;
}

inline const char* failed_readiness(const ReadyCheck& step, Word requested, Word since, Word pause_flags) {
    switch (step.check) {
    case Check::speaker: return step.found ? "speaker_client_cast" : "speaker_client_lookup";
    case Check::listener: return step.found ? "listener_client_cast" : "listener_client_lookup";
    case Check::stunt: return step.found ? "PLAYER_client_cast" : "PLAYER_client_lookup";
    case Check::owner: return step.found ? "owner_server_cast" : "owner_server_lookup";
    case Check::participant_models: return "PLAYER_main_model_slot";
    default:
        if (step.combat_paused) return "combat_paused";
        if (pause_flags == 0xffffffffu) return "readiness_unreadable";
        if (pause_flags & 1u) return "client_paused";
        return !requested || !since ? "readiness_unarmed" : "readiness_timer";
    }
}

inline int __fastcall ready(Ptr client, void*, Word speaker, Word listener, Ptr dialog) {
    const auto original = reinterpret_cast<int(__thiscall*)(Ptr,Word,Word,Ptr)>(0x79c5b0);
    if (!active()) return original(client,speaker,listener,dialog);
    const bool tracked = opening(dialog);
    ReadyCheck step;
    auto* const previous = readiness;
    int result = 0;
    readiness = tracked ? &step : nullptr;
    __try { result = original(client,speaker,listener,dialog); }
    __finally { readiness = previous; }
    if (!tracked) return result;
    if (!result && !black52_until) { black52_until = GetTickCount64() + 6000; report("TRASK52 black hold on (wake-up scene not ready)"); }
    else if (result && black52_until) { black52_until = 0; report("TRASK52 black hold off (wake-up scene ready)"); }
    const Word requested = read(client+0x228), since = read(client+0x22c);
    const char* check = result ? "ready" : failed_readiness(step,requested,since,read(client+0x384));
    static Ptr last_dialog = 0;
    static const char* last_check = nullptr;
    static Word last_id = 0;
    if (dialog != last_dialog || check != last_check || step.id != last_id) {
        last_dialog = dialog;
        last_check = check;
        last_id = step.id;
        report("BUNK50 readiness result=%d check=%s object=%08x speaker=%08x listener=%08x owner=%08x requested=%08x since=%08x ready=%u models_sent=%u",
               result,check,step.id,speaker,listener,read(dialog+0x84),requested,since,read(client+0x230),read(client+0x234));
    }
    return result;
}

inline int __fastcall combat_paused(Ptr client, void*) {
    const int result = reinterpret_cast<int(__thiscall*)(Ptr)>(0x79bf00)(client);
    if (active() && readiness) readiness->combat_paused = result != 0;
    return result;
}

template<Check Which, Ptr Original>
Ptr __fastcall lookup(Ptr object_array, void*, Word id) {
    const Ptr result = reinterpret_cast<Ptr(__thiscall*)(Ptr,Word)>(Original)(object_array,id);
    if (active() && readiness) *readiness = {Which,id,result != 0};
    return result;
}

inline int __fastcall models(Ptr gui, void*, Word player, Word count, Ptr ids, Ptr names, Ptr camera, Ptr ambient) {
    auto* const tracked = active() && count == 1 && resref_is(names,"m01aa_c01_char01") ? readiness : nullptr;
    const Word id = tracked ? read(ids) : 0x7f000000u;
    if (tracked) *tracked = {Check::participant_models,id,false};
    const int result = reinterpret_cast<int(__thiscall*)(Ptr,Word,Word,Ptr,Ptr,Ptr,Ptr)>(0x7cc530)
                           (gui,player,count,ids,names,camera,ambient);
    if (tracked) {
        tracked->found = result != 0;
        report("BUNK50 stunt participant=PLAYER slot=0 client_id=%08x resource=m01aa_c01_char01 result=%d check=%s",
               id,result,result ? "participant_setup_returned_success" : "main_model_slot_missing");
    }
    return result;
}

template<bool Head>
int __fastcall apply_addin(Ptr gob, void*, Ptr name) {
    // The original two instructions dispatched this same virtual slot and
    // left the native callee responsible for the single stack argument.
    const Ptr vtable = *reinterpret_cast<const Ptr*>(gob);
    const Ptr method = *reinterpret_cast<const Ptr*>(vtable+0x20);
    const int result = reinterpret_cast<int(__thiscall*)(Ptr,Ptr)>(method)(gob,name);
    if (active() && readiness && resref_is(name,"m01aa_c01_char01"))
        report("BUNK50 stunt addin participant=PLAYER model_slot=%s client_id=%08x result=%d",
               Head ? "head" : "main",readiness->id,result);
    return result;
}

inline void __fastcall camera_load(Ptr module, void*, Ptr model) {
    reinterpret_cast<void(__thiscall*)(Ptr,Ptr)>(0x7f66e0)(module,model);
    if (active() && readiness && resref_is(model,"m01aa_c01_cam"))
        report("BUNK50 camera load resref=m01aa_c01_cam model=%08x",read(module+0x130));
}

inline int __fastcall camera_setup(Ptr gui, void*, uint16_t animation, float fov) {
    const int result = reinterpret_cast<int(__thiscall*)(Ptr,uint16_t,float)>(0x7c3f50)(gui,animation,fov);
    if (active() && presenting && !result)
        report("BUNK50 camera setup anim=%u check=shot_camera_fallback model_latched=%u",unsigned(animation),read(gui+0xf08));
    return result;
}

inline float __fastcall camera_play(Ptr module, void*, uint16_t animation, float fov, Word target) {
    const float duration = reinterpret_cast<float(__thiscall*)(Ptr,uint16_t,float,Word)>(0x7f67f0)
                               (module,animation,fov,target);
    if (active() && presenting)
        report("BUNK50 camera play anim=%u target=%08x model=%08x seconds=%.3f",unsigned(animation),target,
               read(module+0x130),double(duration));
    return duration;
}

struct Site { Ptr address, hook; unsigned char expected[5]; };
inline void install(bool qualified, DWORD thread, Logger logger) {
    if (!qualified || !thread || thread != GetCurrentThreadId() ||
        reinterpret_cast<Ptr>(GetModuleHandleW(nullptr)) != 0x400000u) {
        logger("BUNK50 install=refused exe_or_thread_or_campaign");
        return;
    }
    const Site sites[] = {
        {0x545f84,reinterpret_cast<Ptr>(&select_entry),{0xe8,0x87,0x21,0x18,0x00}},
        {0x5465bf,reinterpret_cast<Ptr>(&present_entry),{0xe8,0x7c,0x5b,0x18,0x00}},
        {0x6cd43e,reinterpret_cast<Ptr>(&cue),{0xe8,0x2d,0xac,0xff,0xff}},
        {0x546602,reinterpret_cast<Ptr>(&end_dialog),{0xe8,0x39,0x91,0x18,0x00}},
        {0x5466d2,reinterpret_cast<Ptr>(&end_dialog),{0xe8,0x69,0x90,0x18,0x00}},
        {0x546767,reinterpret_cast<Ptr>(&end_dialog),{0xe8,0xd4,0x8f,0x18,0x00}},
        {0x5469da,reinterpret_cast<Ptr>(&end_dialog),{0xe8,0x61,0x8d,0x18,0x00}},
        {0x6c9342,reinterpret_cast<Ptr>(&end_dialog),{0xe8,0xf9,0x63,0x00,0x00}},
        {0x5468eb,reinterpret_cast<Ptr>(&stop_dialog),{0xe8,0x10,0x00,0x00,0x00}},
        {0x546b7f,reinterpret_cast<Ptr>(&stop_dialog),{0xe8,0x7c,0xfd,0xff,0xff}},
        {0x546bb9,reinterpret_cast<Ptr>(&stop_dialog),{0xe8,0x42,0xfd,0xff,0xff}},
        {0x563f26,reinterpret_cast<Ptr>(&stop_dialog),{0xe8,0xd5,0x29,0xfe,0xff}},
        {0x6ce81d,reinterpret_cast<Ptr>(&stop_dialog),{0xe8,0xde,0x80,0xe7,0xff}},
        {0x740459,reinterpret_cast<Ptr>(&ready),{0xe8,0x52,0xc1,0x05,0x00}},
        {0x79c6ad,reinterpret_cast<Ptr>(&combat_paused),{0xe8,0x4e,0xf8,0xff,0xff}},
        {0x79c7aa,reinterpret_cast<Ptr>(&lookup<Check::speaker,0x73f4d0>),{0xe8,0x21,0x2d,0xfa,0xff}},
        {0x79c813,reinterpret_cast<Ptr>(&lookup<Check::listener,0x73f4d0>),{0xe8,0xb8,0x2c,0xfa,0xff}},
        {0x79c8a7,reinterpret_cast<Ptr>(&lookup<Check::stunt,0x73f4d0>),{0xe8,0x24,0x2c,0xfa,0xff}},
        {0x79c92b,reinterpret_cast<Ptr>(&lookup<Check::owner,0x51c0a0>),{0xe8,0x70,0xf7,0xd7,0xff}},
        {0x6cac23,reinterpret_cast<Ptr>(&models),{0xe8,0x08,0x19,0x10,0x00}},
        {0x7c847a,reinterpret_cast<Ptr>(&apply_addin<false>),{0x8b,0x50,0x20,0xff,0xd2}},
        {0x7c84b4,reinterpret_cast<Ptr>(&apply_addin<true>),{0x8b,0x50,0x20,0xff,0xd2}},
        {0x7c40a5,reinterpret_cast<Ptr>(&camera_load),{0xe8,0x36,0x26,0x03,0x00}},
        {0x7cc3f5,reinterpret_cast<Ptr>(&camera_setup),{0xe8,0x56,0x7b,0xff,0xff}},
        {0x7c4038,reinterpret_cast<Ptr>(&camera_play),{0xe8,0xb3,0x27,0x03,0x00}},
    };
    constexpr size_t count = sizeof(sites)/sizeof(sites[0]);
    struct Memory {
        const Site* sites;
        DWORD protection[count]{};
        bool saved[count]{};
        unsigned char replacement[count][5]{};

        bool matches(size_t i, bool original) const noexcept {
            __try { return std::memcmp(reinterpret_cast<const void*>(sites[i].address),
                                       original ? sites[i].expected : replacement[i],5) == 0; }
            __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
        }

        bool write(size_t i, bool restore) noexcept {
            auto* const address = reinterpret_cast<void*>(sites[i].address);
            DWORD old = 0, ignored = 0;
            if (!VirtualProtect(address,5,PAGE_EXECUTE_READWRITE,&old)) return false;
            if (!saved[i]) { protection[i] = old; saved[i] = true; }
            bool copied = false;
            __try { std::memcpy(address,restore ? sites[i].expected : replacement[i],5); copied = true; }
            __except(EXCEPTION_EXECUTE_HANDLER) {}
            const bool protected_ok = VirtualProtect(address,5,protection[i],&ignored) != 0;
            const bool flushed = FlushInstructionCache(GetCurrentProcess(),address,5) != 0;
            return copied && protected_ok && flushed;
        }
    } memory{sites};
    for (size_t i = 0; i < count; ++i) {
        if (!memory.matches(i,true)) {
            logger("BUNK50 install=refused callsite=%08x",Word(sites[i].address));
            return;
        }
        kja_headtex_native::relative_jump(memory.replacement[i],0xe8,sites[i].address,sites[i].hook);
    }
    const auto result = kja_headtex::install_hook_batch(memory,count,true);
    if (result.installed) {
        owner_thread = thread;
        report = logger;
        InterlockedExchange(&enabled,1);
    }
    logger("BUNK50 install=%s writes=%u",result.installed ? "ready" :
           result.rollback_complete ? "refused_rolled_back" : "fault_rollback",result.writes);
}
} // namespace kja_bunk50
#include "headtex_registry_HEADREG01_v001.h"
#include "s1_invocation_native_JR01_v001.h" // Fixed root-admitted S1 owner transaction; default off.
extern "C" void __cdecl KjaS1ConsoleGateV1(const char*);
#include "chargen_native_CHARGEN05_v003_RACE01UI_v005.h"
#include "chargen_drag_CHARGEN07_v001.h"
#include "c4_runtime_v004.h" // Native-styled option/value chargen rows ([kja] chargen_v2, default 0; replaces CHARGEN02)
#include "input_log_LOG08_v001.h" // (c008 A6): "LOG08 key=..." press/release lines for the test-plan keys ([kja] input_log, default 1)
#include "doorbash_DOORBASH01_v002.h" // A drawn melee swing on a DOOR08 door/placeable runs K2's own Bash (INT04 path)
#include "bashproxy_BASH02_v001.h" // Hit proxies for bashable doors/placeables JA cannot trace (locked footlockers, crates); DOORBASH01 path unchanged
#include "race_package_native_RACE01_v005.h"
#include "lock_feats_native_LOCKFEAT01_v001.h"
#include "transition_abort_native_TRABORT01_v001.h"
#include "testkit_native_TESTKIT01_v001.h"
#include "../base/protocol/kja_bh_channel_v004.h"
#include "racial_traits_native_RACEBUFF01_v001.h" // TEST ONLY level-1 kit through native CreateItemOnObject ([kja] testkit_vk, default 0)
// "You cannot equip this item. You don't have the prerequisites" on a lightsaber, Feats Required: Weapon Proficiency - Lightsaber).
// KOTOR I only (this header is included by the K1 tree alone). The Dantooine script k_pdan_makejedi gives XP, then AddMultiClass
// (routine 389): the Jedi class enters a class slot at level 0 and the class's automatic ("granted") feats arrive only through the
// following level-ups. A player whose Jedi class levels arrived without them keeps a Jedi class without its automatic feats.
// Safety net: on the game thread, VM idle, every 2 s, for the player (GetFirstPC) only: for every class slot holding a Jedi class
// (K1 3 / 4 / 5, prestige 11-16), every feat the class table grants at a level <= that slot's class level and the player lacks is
// added with native GrantFeat (786; the server owns persistence, so the next save keeps it). Add only, never remove. Feats
// 0xd4-0xdb stay with the engine's own level-up code. Existing saves are repaired on load; new Jedi right after their level-up.
// Log: "K1FEAT55 granted feat=<row> class=<id> class_level=<n> slot=<i> pc=<id>"; a failed add is logged once per feat.
// What they would get is
// logged once per member + feat per session: "K1FEAT55 would-grant feat=.. class=.. class_level=.. slot=.. who=.. appearance=..".
// Called with the plain
// world-ready gate (also in JKA mode), and one "K1FEAT55 check..." line whenever the player's class state changes, plus a
// once-per-reason "K1FEAT55 skip reason=.." line for every early return, so a silent refusal cannot hide again.
// The idle VM stack is not always empty. Keep the size found
// when the tick opens the VM (vm_base), compare against it and restore to it (TESTKIT01 pattern); GrantFeat through add_feat
// with the same base. One "K1FEAT55 vm_base=N" line the first time the base is not 0.

namespace kja_k1feat55 {
namespace tn=kja_testkit_native;
inline bool enabled=true,faulted=false;inline ULONGLONG next_pulse=0;inline unsigned granted=0,failed=0;
inline uint32_t failed_mask[16]{}; // feats whose add failed once (logged once, not retried this session)
inline uint64_t would_seen[256]{};inline unsigned would_count=0; // (member id << 16 | feat) already logged
using Log=void(*)(const char*);
inline Log report=nullptr;
inline uint64_t last_state=~0ull;inline uint32_t skip_seen=0;
inline int vm_base=0;inline bool base_logged=false;
inline void skip(unsigned bit,const char* why){if(skip_seen&(1u<<bit))return;skip_seen|=1u<<bit;
 if(report){char line[160];snprintf(line,sizeof(line),"K1FEAT55 skip reason=%s",why);report(line);}}
inline bool jedi_class(unsigned t){return t==3||t==4||t==5||(t>=11&&t<=16);}
inline bool would_new(uint32_t who,unsigned feat){
 const uint64_t k=(uint64_t(who)<<16)|feat;for(unsigned i=0;i<would_count;++i)if(would_seen[i]==k)return false;
 if(would_count<256)would_seen[would_count++]=k;return would_count<256;
}
// GrantFeat (786) keeping the stack size the tick found (vm_base).
inline bool add_feat(const tn::Vm& vm,kja_racial_native::LoadedStore& store,uint32_t pc,uint16_t feat){
 if(tn::depth(vm)!=vm_base)return false;
 const auto table=reinterpret_cast<const uintptr_t*>(vm.table);
 if(table[786]!=0x6884b0||memcmp(reinterpret_cast<const void*>(0x6884b0),"\x55\x8b\xec\x83\xec\x2c\x89\x4d",8))return false;
 const bool ok=tn::push_object(vm,pc)&&tn::push_int(vm,int(feat))&&tn::run(vm,786,2)>=0;
 tn::restore(vm,vm_base);bool present=false;
 return ok&&tn::depth(vm)==vm_base&&store.has(feat,present)&&present;
}
inline void repair(const tn::Vm& vm,uint32_t pc,bool grant=true){
 const auto app=tn::at<uintptr_t>(tn::app_global,0),server=app?tn::at<uintptr_t>(app,8):0;
 if(!server){if(grant)skip(0,"no_server");return;}
 const auto c=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(0x51c100)(server,pc);
 if(!c||tn::at<uint8_t>(c,8)!=5||tn::at<uint32_t>(c,0x14)!=pc){if(grant)skip(1,"creature");return;}
 const auto stats=tn::at<uintptr_t>(c,0x1198);if(!stats){if(grant)skip(2,"stats");return;}
 const auto rules=tn::at<uintptr_t>(0xa1b4d0,0);if(!rules){if(grant)skip(3,"rules");return;}
 const auto classes=tn::at<uintptr_t>(rules,0x124);const unsigned class_count=tn::at<uint8_t>(rules,0x121),feat_count=tn::at<uint16_t>(rules,0x11c);
 if(!classes||!class_count||class_count>64||!feat_count){if(grant)skip(4,"class_table");return;}
 const unsigned slots=tn::at<uint8_t>(stats,0x8d);if(!slots||slots>3){if(grant)skip(5,"slots");return;}
 if(grant){uint64_t st=uint64_t(pc)<<24|slots;for(unsigned i=0;i<slots&&i<2;++i)st=st*1000003u+(tn::at<uint8_t>(stats,0xab+i*0x28)<<8|tn::at<uint8_t>(stats,0xac+i*0x28));
  if(st!=last_state){last_state=st;if(report){char line[192];snprintf(line,sizeof(line),"K1FEAT55 check pc=%08x slots=%u class0=%u/%u class1=%u/%u feats=%d",pc,slots,
   unsigned(tn::at<uint8_t>(stats,0xab)),unsigned(tn::at<uint8_t>(stats,0xac)),slots>1?unsigned(tn::at<uint8_t>(stats,0xab+0x28)):0u,slots>1?unsigned(tn::at<uint8_t>(stats,0xac+0x28)):0u,
   tn::at<int>(stats,4));report(line);}}}
 kja_racial_native::LoadedStore store{&vm,stats,pc};
 for(unsigned i=0;i<slots;++i){
  const unsigned type=tn::at<uint8_t>(stats,0xab+i*0x28),level=tn::at<uint8_t>(stats,0xac+i*0x28);
  if(!jedi_class(type)||type>=class_count||!level||level>50)continue;
  const auto cls=classes+type*0x238;const auto list=tn::at<uintptr_t>(cls,0x1e4);const unsigned n=tn::at<uint16_t>(cls,0x1e8);
  if(!list||n>1024)continue;
  for(unsigned k=0;k<n;++k){
   const auto e=list+k*0xc;const unsigned feat=tn::at<uint16_t>(e,0),at_level=tn::at<uint8_t>(e,2),flag=tn::at<uint8_t>(e,3);
   if(flag!=0||!at_level||at_level>level||feat>=feat_count||(feat>=0xd4&&feat<=0xdb))continue;
   if(feat<512&&(failed_mask[feat>>5]&(1u<<(feat&31))))continue;
   bool present=false;if(!store.has(uint16_t(feat),present)){if(grant)skip(6,"feat_list");return;}
   if(present)continue;
   char line[192];
   if(!grant){ // Party member: log only
    if(would_new(pc,feat)&&report){snprintf(line,sizeof(line),"K1FEAT55 would-grant feat=%u class=%u class_level=%u slot=%u who=%08x appearance=%u",
     feat,type,level,i,pc,unsigned(tn::at<uint16_t>(stats,0x194)));report(line);}
    continue;}
   const bool ok=add_feat(vm,store,pc,uint16_t(feat));
   if(ok){++granted;snprintf(line,sizeof(line),"K1FEAT55 granted feat=%u class=%u class_level=%u slot=%u pc=%08x",feat,type,level,i,pc);}
   else{++failed;if(feat<512)failed_mask[feat>>5]|=1u<<(feat&31);
        snprintf(line,sizeof(line),"K1FEAT55 add_failed feat=%u class=%u class_level=%u slot=%u pc=%08x",feat,type,level,i,pc);}
   if(report)report(line);
  }
 }
}
// Same gate as RACEBUFF01's tick (parent bridge: exact EXE, game thread, VM idle, no GUI / pause / load / scene).
inline void tick(DWORD thread,bool ready){
 if(!enabled||faulted||!ready||GetCurrentThreadId()!=thread||GetModuleHandleW(nullptr)!=reinterpret_cast<HMODULE>(0x400000))return;
 const auto now=GetTickCount64();if(now<next_pulse)return;
 next_pulse=now+2000;
 tn::Vm v{};const auto o=tn::open(v);if(o!=tn::Open::ok){skip(o==tn::Open::busy?7:8,o==tn::Open::busy?"vm_busy":"vm_open");return;}
 vm_base=tn::depth(v);if(vm_base<0||vm_base>4096){skip(9,"vm_depth");return;} // Keep a non-empty idle stack
 if(vm_base&&!base_logged&&report){base_logged=true;char line[96];snprintf(line,sizeof(line),"K1FEAT55 vm_base=%d",vm_base);report(line);}
 __try{
  uint32_t pc=tn::invalid_object;
  if(tn::run(v,548,0)>=0&&tn::pop_object(v,&pc)&&pc&&pc!=tn::invalid_object&&tn::depth(v)==vm_base){
   repair(v,pc);
   for(int i=0;i<3;++i){uint32_t who=tn::invalid_object; // Party members, log only
    if(tn::depth(v)!=vm_base||!tn::push_int(v,i)||tn::run(v,577,1)<0||!tn::pop_object(v,&who)){tn::restore(v,vm_base);break;}
    if(who&&who!=tn::invalid_object&&who!=pc)repair(v,who,false);}
  }else skip(10,"no_pc");
 }__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;if(report)report("K1FEAT55 fault: repair off for this session");}
 tn::restore(v,vm_base);
}
}
#include "testkit_kit01_KIT01_v001.h" // "already given", S1 Stealth rank and K2 messages on top of TESTKIT01 ([kja] testkit_vk)
#include "../../protocol/kja_throw_THROWNATIVE_v001.h" // See below)
#include "saberunlock_SABERUNLOCK01_v002.h" // A lit-saber swing on a locked door runs K2's own Use Lightsaber (INT04 path); FP shows it through the K2 camera
#include "bash03_BASH03_v001.h" // (R16 item 2): threat-evidence combat rule, world-click hold during holds, scene-free bash round, same-target coalescing (all [kja] keys default off)
#include "bashlive_BASHLIVE01_v001.h" // (R17 item 6): a live melee swing on a locked door/container applies K2's melee damage directly
#include "saber_gui_native_SABERGUI02_v001.h" // [kja] saber01_gui, default 0)
#include "saber_preview_steady_FLICKER01_v001.h" // GP1110 row 33: picker-only current blade history at RenderParts
#include "saber_gui_lifecycle_native_FOUNDATION01_v001.h" // Accepted GUI -> sole RACE Saber consumer; qualified resources required, default off
#include "outfit_lifecycle_native_FOUNDATION01_v001.h" // Qualified default-clothing grant via the sole RACE owner; default off
#include "../../protocol/kja_camera_core_CAM01_v001.h"
#include "ua_frame_native_UA12_v002.h" // Default-inert supervisor-owned post-frame evidence

#include "huyang_spar_native_HY7INPUT01_v001.h"
#include "enclave_attack_tutorial.h"
#include "enclave_first_spar_native.h"

namespace {
kja_pose::Runtime pose_stream;
kja_livekeep::State livekeep01; // Player intent, never ownership
void livekeep01_configure(const wchar_t*);
kja_modrt::Runtime module_rt; // READY manifest row + JA READY + pose ack, or native K2 control
bool jkaswitch13s1_enabled=true;
void jkaswitch13s1_begin(uint64_t,const char*);void jkaswitch13s1_request(bool);
void jkaswitch13s1_hide_attempt();void jkaswitch13s1_hide_done();void jkaswitch13s1_service(const kja_ja_block*);
bool engine13s_enabled=true;uint32_t engine13s_limit_ms=4000;
bool engine13s_on_hide(const uint32_t*);void engine13s_service(const kja_ja_block*);void engine13s_reset_wire();
bool jkaready13r_enabled=true,jkaready13r_done=false;uint64_t jkaready13r_seen_ready=0;
kja_ready13r_wire::Mapping jkaready13r_map;kja_ready13r_wire::Request jkaready13r_request{};
void jkaready13r_observe(unsigned,uintptr_t,const uint32_t*);void jkaready13r_tick(bool);
kja_dlg02::SidecarResume dlg02_sidecar; // (D2): sidecar in mode=resume while the DL13 Authority resumes
bool modrt_reason_injected=false; // This frame's scripted_reason is only MODRT01's module hold (TESTKIT01 ignores it)
bool testkit_native_busy=false; // (L7): native item animation or interact approach this frame (masked by that hold)
bool party02_enabled=false;
kja_party02::Rebind party02;
bool party02_writes_allowed();
kja_cast_observer::State cast_observer;
kja_cast_pose::Proof cast_pose_proof;
kja_cast_receipt::Ledger cast_receipts;
bool cast_blend_enabled=true;
uint64_t cast_serial=0,cast_log_revision=~0ull,cast_log_at=0;
uint64_t cast_runs_at=0,cast_runs_serial=0;
bool cast_logged_applied=false;
kja_cast_trace::Gate cast_trace_gate;
kja_cast_application::Evidence cast_application;
kja_cast_observer::Context cast_observer_context(kja_cast_trace::Trace* trace=nullptr);
void cast_context_log(uint64_t serial,uint32_t spell,const char* stage,const kja_cast_trace::Trace& t,int snapshot_valid,bool baseline_same);
kja_cast_observer::Snapshot cast_observer_snapshot(kja_cast_trace::Trace* trace=nullptr,kja_cast_source::Key* observed_source=nullptr);
void cast_observer_sample();
void cast_application_sample(uint64_t writes_before);
void cast_observer_log(bool force=false);
kja_blaster02_native::Runtime blaster02_arms;
kja_tpaction_native::Runtime third_person_actions;
void tpaction01_tick(bool stun_held);void tpaction01_sample(uintptr_t g);
void gunsl01_sample(bool stun_held);void gunsl01_close();
kja_blaster02::Frames blaster02_frames;bool blaster02_telemetry=false;
uint64_t pose_csv_clock=0;
constexpr char EXPECTED_SHA[]="306f3cf9c45b8d9a086afe10964a3512fc202477d7f8398511b297550990ae51";
constexpr unsigned char SITE_BYTES[]={0x83,0x3d,0xe8,0xb4,0xa1,0,0};
bool native_enabled=true,mask_keys=true,override_on=false,wrote_player=false;
uint64_t camera_override_version=1; // increments before every compiled KJA camera override write
bool trabort_enabled=true; // additive Harbinger abort anchor; exact native resources required
kja_vec3 written_feet{};
// Root transform written this frame, re-applied in KjaPoseBeforeSkin after K2's render-time re-snap.
// Cull override. Gobs with byte +0x12 set are drawn even outside the frustum (cull 0x00499610 tests the
// K2-floored position, so above a certain height the player was culled = the height flicker).
uintptr_t cull_gob=0;uint8_t cull_saved=0;
// The head and hand-held items are separate Gobs attached with CAurBehaviorAttach (0x00504810), which registers
// "propagaterender" (handler 0x005046E0, context = the child Gob) and "propagateviewvolume" on the body. Each is listed
// for drawing on its own (+0x11 in view, model flag 0x40, or +0x12 always-draw), so they get +0x12 like the body.
// Handler table: Gob +0x1BC (entries), +0x1C0 (count); entry = name[0x20], +0x20 function, +0x24 context.

struct CullEntry{uintptr_t gob;uint8_t saved;};CullEntry cull_list[24]{};int cull_count=0;uint32_t cull_scan_frame=0;
bool cull_has(uintptr_t g){for(int i=0;i<cull_count;++i)if(cull_list[i].gob==g)return true;return false;}
void cull_add(uintptr_t g){if(!g||cull_has(g)||cull_count>=24)return;__try{cull_list[cull_count].gob=g;cull_list[cull_count].saved=*reinterpret_cast<uint8_t*>(g+0x12);++cull_count;*reinterpret_cast<volatile uint8_t*>(g+0x12)=1;}__except(EXCEPTION_EXECUTE_HANDLER){}}
int collect_attachments(uintptr_t gob,uintptr_t* out,int n,int max,int depth){
    if(!gob||depth>2)return n;
    const int start=n;
    __try{
        const uintptr_t entries=*reinterpret_cast<uintptr_t*>(gob+0x1bc);const int count=*reinterpret_cast<int*>(gob+0x1c0);
        if(!entries||count<0||count>512)return n;
        for(int i=0;i<count&&n<max;++i){const uintptr_t e=*reinterpret_cast<uintptr_t*>(entries+i*4);
            if(!e||*reinterpret_cast<uintptr_t*>(e+0x20)!=0x5046e0)continue;
            const uintptr_t child=*reinterpret_cast<uintptr_t*>(e+0x24);if(!child||child==gob)continue;
            bool dup=false;for(int k=0;k<n;++k)if(out[k]==child)dup=true;if(!dup)out[n++]=child;}
    }__except(EXCEPTION_EXECUTE_HANDLER){return n;}
    const int end=n;for(int i=start;i<end;++i)n=collect_attachments(out[i],out,n,max,depth+1);
    return n;
}
// Rebuilt from the live handler table on every scan: entries no longer attached are forgotten without a write (their Gob
// may already be freed by an equipment change), new ones are flagged.
void cull_refresh(uintptr_t body,bool add){
    uintptr_t now[24]{};const int n=collect_attachments(body,now,0,24,0);int k=0;
    for(int i=0;i<cull_count;++i){bool still=false;for(int j=0;j<n;++j)if(now[j]==cull_list[i].gob)still=true;if(still)cull_list[k++]=cull_list[i];}
    cull_count=k;if(add)for(int j=0;j<n;++j)cull_add(now[j]);
}
void cull_restore_all(){for(int i=0;i<cull_count;++i){__try{*reinterpret_cast<volatile uint8_t*>(cull_list[i].gob+0x12)=cull_list[i].saved;}__except(EXCEPTION_EXECUTE_HANDLER){}}cull_count=0;}
// Attached Gobs (head,
// hair, hand-held weapons) are world-space Gobs. K2 places each one from a body socket through CAurBehaviorAttach (slot
// +0x20 = 0x005047B0 -> Part::GetWorldTransform 0x00457510, which reads the body's live +0xA4/+0xB0). The bridge writes
// the body's transform directly, so attachments kept K2's floored transform and were culled/drawn at the floor. After
// every body write, send the engine's own "UpdateDependentPosition" (Gob::SendMessage, vtable +0x1B4, handlers matched
// by name) so every attachment is re-derived from the live body and its current (JA) pose.
uint32_t dependents_sent=0,dependents_faults=0;
void update_dependents(uintptr_t g){
    using Send=void(__thiscall*)(void*,const char*,int);
    __try{uintptr_t vt=*reinterpret_cast<uintptr_t*>(g);Send send=vt?*reinterpret_cast<Send*>(vt+0x1b4):nullptr;
        if(send){send(reinterpret_cast<void*>(g),"UpdateDependentPosition",0);++dependents_sent;}}
    __except(EXCEPTION_EXECUTE_HANDLER){++dependents_faults;}
}
uintptr_t root_gob=0,cal_gob=0;kja_vec3 root_feet{};float root_q[4]{1,0,0,0};uint32_t root_frame=0xffffffffu;float camera_q[4]{};
// KjaBeforeCull state (armed by the takeover, consumed by the first scene cull of the frame = the world scene).
uint32_t cull_hook_frame=0xffffffffu;uint32_t cull_hook_hits=0;
// The live skeleton of a body the pose maps reject is written once per model to kja_skeleton_<model>.txt.
char skeleton_dumped[33]{};
kja::Keymap filter_map; // K2-side mask: JA keys minus the ones K2 keeps seeing (W/S, so K2 still plays its run anim)
HMODULE module_handle;
wchar_t directory[MAX_PATH]{};
SRWLOCK input_lock=SRWLOCK_INIT;
uint32_t keys[8]{},buttons=0,dx=0,dy=0,wheel=0;
// `buttons` = LOGICAL mouse state (what every reader uses); bind55::phys = PHYSICAL buttons.
// [bindings] in the player-owned patches\kja_gameplay_options.ini (Setup / updates never restore it), read by bind55_configure.
namespace bind55 {
constexpr bool block_on_rmb_default=true; // Caps Lock stays)
uint32_t phys=0;int block_key=0,block_mouse=-1,alt_mouse=-1,alt_key=-1;bool on_rmb=false,found=false;volatile bool armed=false;
volatile bool ranged=false;bool alt_default=false;char prompt_prefix[24]="Click/R";
bool keyalt=false;int throw_key=-1;unsigned throw_hold_ms=300; // Left Alt = alt attack, hold R = saber throw
inline bool key_down(int k){return k>0&&k<256&&((keys[k>>5]>>(k&31))&1u)!=0;}
inline uint32_t logical(){
    uint32_t b=phys;
    if(block_mouse>=0)b&=~(1u<<block_mouse); // The block button is never alt attack (RMB aims with blasters later)
    if(alt_mouse>=0){b&=~(1u<<alt_mouse);if(phys&(1u<<alt_mouse))b|=2u;}
    if(key_down(alt_key)){if(!ranged)b|=2u;else if(b&1u)b=(b&~1u)|2u;} // Blaster alt fire = alt key + LMB; key alone = nothing
    return b;
}
inline bool block_down(){return block_mouse>=0&&(phys&(1u<<block_mouse))!=0;}
}
void bind55_log_bindings();
volatile LONG toggle_pending=0;
volatile LONG scene352_granted=0;
// Startup switches; all input paths consult current area ownership.
bool fix13r_cursor_enabled=true,fix13r_dancer_enabled=true;
volatile LONG fix13r_raw_mouse=0;
bool scene352_passive();
bool scene352_input_hold();
void scene352_revoke(bool world);
void scene352_focus_lost();
bool scene352_consumer(unsigned,const uint32_t*);
bool fix13r_area_mode();bool fix13r_mouse_gate();bool fix13r_cursor_requested();void fix13r_cursor_tick();void fix13r_dancer_skin(uintptr_t);
volatile PVOID game_window=nullptr;
UINT toggle_vk=VK_F10;
// Kotor Academy pause key (default middle mouse; Space is JA's jump). It toggles K2's own player pause (server
// SetPauseState 0x0051C760, mask 1), which puts the bridge in full KOTOR mode: free cursor, K2 input, JA frozen.
UINT pause_vk=VK_MBUTTON;volatile LONG pause_pending=0;bool pause_was=false;uint8_t last_pause_mask=0xff;
// The pause key now injects K2's own Space press (key down + up) into the buffered DirectInput keyboard events at
// the KjaKeyboard hook.
// reverted it the next frame, because the client owns the player pause request.
volatile LONG k2_space_inject=0;
// Key 1 toggles the JA lightsaber (KJA_JA_SABER_LIT); KOTOR's blade follows through the native
// SetLightsaberPowered client path 0x0077DB10(override=1, powered, transition=0) (thiscall on the client creature.
// ret 0Ch; EQUIP01 research/equip01_v001). Called only on changes so K2 never replays its ignite effect every frame.
int saber_power_state=-1;uint32_t saber_power_rev=0;
// X stays KOTOR's flourish. The JA pose yields while K2 plays it (until 3.2 s pass or a JA move/attack input).
// (flourish_FLOURISH_v001.h): JA input is withheld, K2's animation plays from its start and the pose crossfades JA -> K2 -> JA.

kja_flourish::Machine flourish;kja_flourish::Config flourish_cfg;bool flourish_was=false;
kja_flourish::DirectLease flourish_direct;uint32_t flourish_revision=0;
float flourish_ja_yaw=0,flourish_k2_yaw=0;
uint32_t flourish_keys_was[8]{},flourish_buttons_was=0;
bool gob_yaw_measured=false;
uint32_t frame=0;
DWORD game_thread=0;
bool initialized=false,registered_console=false,failed=false;
HANDLE mapping=nullptr,owner=nullptr;
kja_shared* shared=nullptr;
kja_k2_block output{};
kja_b2z::Authority control; // (authority_B2HANDZ_v001.h): INT04 + K2->JA ground gate; INT04 (authority_INT04_v001.h): MODRT02 + lease, unsafe-resume refusal, yaw fast-accept, retreat request
kja_int04::Stuck int04_stuck;kja_int04::StuckConfig int04_stuck_cfg;unsigned int04_heal_frames=0,int04_lease_draws=0; // INT04 D
int int04_toggle_phase=0;bool int04_active_was=false;
// Real-hand-back signature (non-heal lease releases + DL13 resume accepts), Live-on edge, pending arm; B2 heal keep.
uint32_t int04_hb_sig=0,int04_heal_syncs_seen=0;bool int04_hb_pending=false,int04_requested_was=false;
kja_int04::Retreat int04_retreat;kja_int04::RetreatConfig int04_retreat_cfg; // INT04 A3/B
kja_handoff::Runtime handoff;
void handoff_off();
void peer05_initialize();
void peer05_status();
void peer05_overlay_tick();
void peer05_overlay_restore();
void peer05_console(int);
void handoff_step(kja::HostState&,bool,const kja_ja_block*,uint64_t,uint64_t,kja_k2_block&,kja::Pose&);
bool handoff_boundary(kja_handoff::Reason,bool);
void handoff_visible(kja_vec3);
kja::Keymap keymap;
kja_input::Table input01;
kja_input::Filter input01_filter;
kja_input::Freelook02 freelook02_input;
kja_input::Latch input01_latch;
bool input01_physical[kja_input::key_count]{}, input01_effective[kja_input::key_count]{};
bool input01_native_was[256]{};
uint64_t input01_repeat_at[256]{};
kja::KeyboardFilter keyboard_filter;
kja::MouseTotals mouse_totals;
kja::HostState host;
kja_classic::Policy classic_policy;
kja_classic_native::Sample classic_sample;
bool classic_gameplay=false,classic_cursor=false,classic_hold_queue=false,classic_fault=false;
uint32_t classic_interrupts=0;
bool classic_gate(uintptr_t actor);
bool item_animation_boundary(uintptr_t actor);
bool quickitem355_context(); // (QUICKITEM355 / MEDPACBLEND355 port): quick-slot self items stay JA-owned
void quickitem355_present(const kja_item_native::Use& use);
void quickitem355_tick(const kja_ja_block* peer, bool blocked);
namespace quickitem355 { void layer(kja_pose::Cache&, kja_pose::PartTRS*, void*); }
void quickitem355_cancel();
uint32_t item_animation_epoch(){return handoff.epoch;}
void camera_restore_CAM01();
void camera_retire_native_scene350();
void fpv01_tick();
namespace holster326 {
bool enabled=false;
void sample(const kja_ja_block*, const kja_script::Sample&);
void before_skin(uintptr_t);
}
namespace holster13s1 {
extern bool enabled;bool owned(uintptr_t);void cut(uint32_t);
void tick(const kja_ja_block*,bool,bool);void before_skin(uintptr_t);
void configure(const wchar_t*);void keyboard(kja::KeyEvent**,uint32_t*,const kja_script::Sample&);
bool claims_native(unsigned,const kja_script::Sample&);bool blade_control(bool&);
void prepare(bool);void publish_action_drawn();
}
namespace kja_calo_host {
void playerWristStop(bool);
void playerWristCapture(uintptr_t,uint32_t);
void playerWristLayer(kja_pose::Cache&,kja_pose::PartTRS*,void*);
}
namespace kja_calo_host { void paidWristPush(uint32_t,uint32_t,uint32_t); void configureHunterAim(const wchar_t*); void frame(bool,bool); void before_skin(uintptr_t); bool busy(unsigned,const kja_npc_grant&); }
namespace playerjet148_pose { void start(DWORD,DWORD,DWORD,DWORD); void stop(bool); }
namespace mdjet13s1 {void configure(const wchar_t*);void frame(const kja_ja_block*,bool,bool);bool owned(uintptr_t);void cut(uint32_t);void before_skin(uintptr_t);bool command(const std::string&);}
void holster01_configure(const wchar_t*);void holster01_tick(const kja_ja_block*,bool,bool,bool,bool);void holster01_before_skin(uintptr_t); // Kjk holster system (holster_bridge_HOLSTER01_v002.inl)
void fpv02_status();void fpv06_status();void fp1_status();extern bool fpv06_enabled;
void camera_entities_CAM01();
void release_camera();
void formstance01_configure(const wchar_t*,const wchar_t*);
void fp19b_configure(const wchar_t* ini);void fp19b_status();
void fp19b_mask_begin(uintptr_t gob,uintptr_t bp);void fp19b_mask_end(uintptr_t bp);void fp19b_mask_release();
void talk56_configure(const wchar_t* ini); // (scene_bridge_SCENESAFE01_v001.inl, patch_talk56_v001)
void cam03_configure(const wchar_t* ini);void cam03_status(); // (camera_k2match_CAM03_v001.h): K2-match 3P camera
bool camint13r_cut_seed(); // camera-only scene return; false when camint13r=0
bool camint13r_freeze_fp_gui();
bool camint13r_workbench_gui(uint32_t);
void camstab13n_configure(const wchar_t* ini); // (camera_stability_CAMSTAB13N_v001.inl): one final camera owner per frame
void aim13n_configure(const wchar_t* ini);void aim13n_tick(); // (aim13n_bridge_AIM13N_v002.inl): 3P crosshair, aim wire, 3P bolt, cursor line
namespace saberthrow02 { void tick(bool); }
void release_visuals();
void dlgpose13s_finish();bool dlgpose13s_poll();void dlgpose13s_release_player();void dlgpose13s_restored();void dlgpose13s_render();void dlgpose13s_configure(const wchar_t*);
kja_scene_safe::Guard scene_safe_guard;
bool scripted_barrier();
void scene_safe_sample(const kja_script::Sample&,bool=false);
bool entryclk62_on=false;
void entryclk62_bind();
void talk355(const kja_script::Sample&);
static bool scene_safe_grip_impact(uint32_t id);
bool scene_safe_admit_npc(const char*,const char*);
bool scene_safe_protected(const char*,const char*);
kja_loadout polled_equipment{};
namespace kja_bhabil_classic {
void configure(const wchar_t*);
void frame(uint32_t,uint32_t,const char*,bool,bool);
}
void gunplay01_configure(const wchar_t*);void gunplay01_frame();
namespace wristvis233_host { inline void configure(const wchar_t*); }
namespace hunterav162_host { void frame(bool,bool,bool,uint32_t,uint32_t,uint32_t,const kja_ja_block*); void before_skin(uintptr_t); }
void gore62_configure(const wchar_t*);void blaster13n_configure(const wchar_t*);void blaster13n_tick(); // Defined in blaster13n_feel_BLASTER13N_v001.inl (global scope)
namespace hitfx01 {void configure(const wchar_t*);void boundary();void camera(float&,float&);}
namespace sabervfx03d {void configure(const wchar_t*);}
namespace sabervfx02 {void configure(const wchar_t*);}
namespace sabervfx03c {void configure(const wchar_t*);void configure_look05(const wchar_t*);void configure_motion06(const wchar_t*);void clear();void render(uint64_t,const kja_fpmuzzle::Camera&);bool staff_enabled();float staff_opacity();void pass_tick();void pass_begin(uintptr_t,uintptr_t,bool);void pass_end(uintptr_t,bool);}
namespace saberthrow02 { bool same_paid_image(const kja_throwfix02::SaberImage&); }
namespace sabervfx03c {
bool arm_paid(const kja_throwfix02::SaberImage&, uintptr_t, const kja_pose::T&);
void render_paid(const kja_fpmuzzle::Camera&);
}
namespace sabervfx03 {
void configure(const wchar_t*);void boundary();void clear(uint64_t);
bool event(const kja_vfx_event&,const kja_loadout&);
void camera(float&,float&);void fp_camera(uintptr_t);void draw(const kja_fpmuzzle::Camera&);
}
namespace sabervfx03b {void configure(const wchar_t*);}
namespace crsaber13n_fx {void configure(const wchar_t*);} // (crsaber_feedback_CRSABER13N_v001.inl)
namespace saberspray13m {void body_hit(uint32_t,float,float,float,float,float,float,const char*,unsigned);} // SABERBODY13M SPRAY: called by score13l_body_v003.inl, defined in saberspray_bridge_SABERBODY13M_v002.inl
namespace forcevisible139_host { inline void configure(const wchar_t*); inline void frame_flame_shell(); inline void frame_impact(bool); }
void sabervfx01_configure(const wchar_t*);
void sabervfx01_boundary();
namespace slice13n {void configure(const wchar_t*);} // Glowing saber slice lines on creature/enemy bodies (slice13n_bridge_SLICE13N_v001.inl)
void orbit01_configure(const wchar_t*); // Source-only dual kata
void pblast01_configure(bool enabled,bool light);
void gunplay01_prepare(const kja_fpmuzzle::Context&,uint64_t,const kja_fpmuzzle::Camera&);
void gunplay01_draw(const kja_fpmuzzle::Context&,uint64_t);
void gunplay01_disruptor(const kja_vfx_event&,const kja_fpmuzzle::Emission*);
kja_vfx_native::Runtime vfx01; // KOTOR bolts/muzzle/impacts/sounds from JA projectile events ([kja] vfx01)
kja_cb_native::Runtime combat_stream;
kja_vert::Runtime vertical;
kja_fp02::Gate force_gate;
// The player's saber items (right, left) and the powered state Action mode keeps on them (-1 = not owned).
uintptr_t saber_owned_items[2]{};int saber_owned_state=-1;
bool k2_scripted_scene=false;bool brief50_interaction=false;
bool hud_enabled=true;
// TEST ONLY ([kja] debug_form_vk, default 0 = off). Cycles the player creature CurrentForm (+0x1110: none, 258..264)
// so ST01 form->stance mapping can be checked without driving K2's form UI. Native form effects are not re-applied.
UINT debug_form_vk=0;bool debug_form_was=false;int debug_form_index=0;
// TEST ONLY ([kja] debug_script_vk / debug_script, debug_script2_vk / debug_script2; default 0 = off): run a test
// NCS through CVirtualMachine::RunScript 0x006FD8D0 (thiscall on [0x00A1B4A8], (CExoString*, OBJECT_ID self, BOOL), ret 0xC)
// with the player as OBJECT_SELF. Used to spawn KIT02's opponents without driving K2's console UI.
UINT debug_script_vk[2]{};bool debug_script_was[2]{};char debug_script[2][17]{}; // [kja] action_hud=0 disables the Action-mode HUD
// TEST ONLY ([kja] testkit_vk, default 0 = off). One press grants
// the level-1 Peragus kit (clothing, stealth field generator, 2 energy shields, medpacs, stims) to the controlled player
// through K2's native CreateItemOnObject handler, topping up to the target counts so repeats never duplicate. Refused in
// Classic, dialogue/cutscenes, menus, pause, droid control and while a script runs. [kja] testkit_items overrides the kit.
// testkit_hide_message=1 hides K2's item-received feedback. "kja testkit" on the console queues the same grant.
UINT testkit_vk=0;bool testkit_was=false,testkit_console=false,testkit_hide=false;kja_testkit::Kit testkit_kit{};
// TEST ONLY with TESTKIT01: a second press reports
// "already given" (generator possessed or a Stealth_Unit in the belt slot) and grants nothing; after a first grant, S1 adds
// +1 Stealth rank only from 0 ([kja] testkit_stealth_rank, default 1); grant/already/refusal text reaches the player
// through K2's SendMessageToPC ([kja] testkit_messages, default 1). Bridge-log lines stay the evidence.
kja_kit01::Config kit01_cfg{};
int enemy_saber_state(uintptr_t item); // (defined after enemy_runtime_ENEMY01_v002.h)
static bool player_saber_authority(){
    return kja_intfix01::owns_saber(control.requested,control.active,output.player_owner==KJA_OWNER_JA,
        classic_cursor,host.gui||host.paused||host.scripted_reason!=0);
}
static int saber_owned(uintptr_t item){
    if(const int npc=enemy_saber_state(item);npc>=0)return npc; // An owned NPC's blade follows its JA saber
    if(saber_owned_state<0||!item||(item!=saber_owned_items[0]&&item!=saber_owned_items[1])||
        GetCurrentThreadId()!=game_thread||!player_saber_authority()||
        kja_script::reason(kja_script::read(),true)!=KJA_SCRIPT_NONE)return -1;
    return saber_owned_state;
}
// Refuse native add-attack actions for the player while Action mode owns combat (attack_gate_v004v.h).
uint64_t castcontrol241_until=0;
bool castcontrol241_plant_enabled=true;
void castcontrol241_trace(bool render,bool peer=false,bool valid_pose=false,double age_ms=-1.);
bool force_cast_window=false;
bool throw_upper13k=true; // Native upper body/hooks over live JA locomotion
bool throw_move=true; // [kja] saber_throw_move, a native saber throw keeps JA locomotion
bool player_combat_lease02(){
    if(GetCurrentThreadId()!=combat_stream.game_thread||!control.requested||!control.active||
        control.combat_mode!=KJA_COMBAT_ACTION||output.player_owner!=KJA_OWNER_JA||
        module_rt.held()||!scene_safe_guard.decision.allows()||!host.foreground||
        kja_script::reason(kja_script::read(),host.player_valid)!=KJA_SCRIPT_NONE)return false;
    kja_ja_block peer{};
    if(!shared||!kja::header(*shared)||!kja::read(shared->ja,peer))return false;
    const uint64_t now=kja::now();
    return peer.qpc&&peer.qpc<=now&&kja::age_ms(peer.qpc,now,kja::frequency())<=KJA_STALE_MS&&
        (peer.flags&KJA_JA_RUNNING)&&!(peer.flags&(KJA_JA_DEAD|KJA_JA_PAUSED|KJA_JA_FOLLOWING))&&
        peer.ack_command_seq==output.command_seq;
}
bool refuse_player_attack(uintptr_t attacker){
    if(!player_combat_lease02())return false;
    // Whenever Action mode is selected and kja is on, including the tactical pause (a click queued while paused would
    // otherwise run K2 rounds after resume). Cutscenes/dialogue hand ownership to K2 and stay untouched.
    if(GetCurrentThreadId()!=combat_stream.game_thread||!control.requested||control.combat_mode!=KJA_COMBAT_ACTION
        ||k2_scripted_scene||combat_stream.state.player_id==KJA_ITEM_NONE)return false;
    // Live: Force Lightning's native action passes through add-attack-action (round case 9 -> 0x00568540); refusing it
    // dropped the cast (no VFX, no damage). Only inside an accepted F-cast window.
    if(force_cast_window)return false;
    __try{return kja_cb_native::field<uint32_t>(attacker,4)==combat_stream.state.player_id;}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool suppress_player_round(uintptr_t attacker){
    if(!player_combat_lease02())return false;
    if(control.combat_mode!=KJA_COMBAT_ACTION)return false; // mode changes precede CB01's next publication
    if(GetCurrentThreadId()!=combat_stream.game_thread||!combat_stream.native_damage||combat_stream.faulted
        ||!(combat_stream.state.flags&KJA_CB_ENABLED)||combat_stream.state.combat_mode!=KJA_COMBAT_ACTION)return false;
    __try {
        if(kja_cb_native::field<uint32_t>(attacker,4)!=combat_stream.state.player_id)return false;
        ++combat_stream.state.reserved[0];return true;
    } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// INT04: the target-scoped Bash waiver (attack_gate_INT04_v001.h waive) and the player-scoped round waiver while it is
// armed (kja_cb_gate passes only the attacker). Armed only by an INT04 Bash dispatch, for that door/placeable and hold.
bool int04_attack_waive(uintptr_t attacker,uint32_t target){
    __try{return kja_int04::waive(kja_cb_native::field<uint32_t>(attacker,4),target,GetTickCount64(),false);}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool (*int04_round_inner)(uintptr_t)=nullptr;
bool int04_round_waived(uintptr_t attacker){
    __try{return kja_int04::waive_round(kja_cb_native::field<uint32_t>(attacker,4),GetTickCount64());}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool int04_round_gate(uintptr_t attacker){return int04_round_inner&&int04_round_inner(attacker)&&!int04_round_waived(attacker);}
kja::InputContext input_context=kja::InputContext::gui;
uint32_t routed_dx=0,routed_dy=0,routed_wheel=0;
uint32_t pre_render_frame=0,pre_render_hits=0,pre_render_other=0,keyboard_polls=0;
kja_vec3 camera_observed{},client_observed{};
// checks). Local\KotorJABridge.testcam.v1 = {magic 'KJAC', seq, qpc, pos[3], quat WXYZ[4], fov_deg, the camera object's
// render pos} written from the pre-render camera sample (the global 0x00A32A48 is 0 outside the override).

struct TestCam{uint32_t magic,seq;uint64_t qpc;float pos[3],q[4],fov;uint32_t valid;};
TestCam* testcam=nullptr;
static void publish_testcam(uintptr_t camera){
    static bool tried=false;
    if(!testcam&&!tried){tried=true;HANDLE h=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(TestCam),L"Local\\EGTEST01_v002.KotorJABridge.testcam.v1");
        if(h)testcam=static_cast<TestCam*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(TestCam)));}
    if(!testcam)return;
    __try{testcam->magic=0x43414a4b;memcpy(testcam->pos,reinterpret_cast<void*>(camera+0xa8),12);memcpy(testcam->q,reinterpret_cast<void*>(camera+0xb4),16);
        testcam->fov=*reinterpret_cast<float*>(camera+0x204);testcam->qpc=kja::now();testcam->valid=1;InterlockedIncrement(reinterpret_cast<volatile LONG*>(&testcam->seq));}
    __except(EXCEPTION_EXECUTE_HANDLER){}
}
float camera_fov=0;
bool camera_valid=false,client_valid=false;
wchar_t game_ini[MAX_PATH]{};
HANDLE raw_thread=nullptr;
volatile LONG raw_ready=0;
// Attended polling observation: no input generation or raw-owner takeover.
bool raw_input_requested=false,ua12_poll_foreground=false;
uint32_t ua12_poll_completed_frame=0;
uint64_t last_csv=0;

void path(wchar_t* dst,const wchar_t* file) {swprintf_s(dst,MAX_PATH,L"%s\\%s",directory,file);}
// Rotation split out of append_file unchanged (same size rule and rotated name), so
// the kept-open bridge log below rotates exactly like before.
// The four newest old pieces stay. Their names carry the time, so name order is age order.
void logkeep355(const wchar_t* full) {
    wchar_t pattern[MAX_PATH],names[32][MAX_PATH];swprintf_s(pattern,L"%s.2*",full);
    WIN32_FIND_DATAW f{};const HANDLE h=FindFirstFileW(pattern,&f);if(h==INVALID_HANDLE_VALUE)return;
    unsigned n=0;do{if(!(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&n<32)wcscpy_s(names[n++],f.cFileName);}while(FindNextFileW(h,&f));
    FindClose(h);
    const wchar_t* slash=wcsrchr(full,L'\\');const size_t dir=slash?size_t(slash-full)+1:0;
    while(n>4){
        unsigned old=0;for(unsigned i=1;i<n;++i)if(wcscmp(names[i],names[old])<0)old=i;
        wchar_t path355[MAX_PATH]{};if(dir+wcslen(names[old])<MAX_PATH){wcsncpy_s(path355,full,dir);wcscat_s(path355,names[old]);DeleteFileW(path355);}
        --n;if(old!=n)wcscpy_s(names[old],names[n]);
    }
}
bool rotate_full(const wchar_t* full,uint64_t limit) {
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if(GetFileAttributesExW(full,GetFileExInfoStandard,&a)) {
        uint64_t size=(uint64_t(a.nFileSizeHigh)<<32)|a.nFileSizeLow;
        if(size>=limit) {
            SYSTEMTIME t;GetSystemTime(&t);wchar_t rotated[MAX_PATH];
            swprintf_s(rotated,L"%s.%04u%02u%02u_%02u%02u%02u_%llu",full,t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,GetTickCount64());
            if(!MoveFileW(full,rotated)) return false;
            logkeep355(full);
        }
    }
    return true;
}
FILE* append_file(const wchar_t* name,uint64_t limit,bool* empty=nullptr) {
    wchar_t full[MAX_PATH];path(full,name);
    if(!rotate_full(full,limit)) return nullptr;
    FILE* f=_wfopen(full,L"ab");
    if(f&&empty) {_fseeki64(f,0,SEEK_END);*empty=_ftelli64(f)==0;}
    return f;
}
// FOLLOW_PLAN side item. Opening, stat-ing and closing kja_bridge.log for every line cost
// about 10 ms per line (a 2-ally grant frame spanned 60-113 ms). The log now stays open. Each line is formatted into a
// local buffer first (no lock is held while caller data is formatted, so an SEH-caught fault there cannot strand the lock)
// and goes out in one WriteFile with FILE_APPEND_DATA: not buffered, so a crash still keeps every line (K2CAP01 relies on
// the last ones) and no flush timer is needed. Rotation at 5 MB counts the bytes written instead of a stat per line.
// FILE_SHARE_DELETE lets another K2 instance (inert writer) still rotate the file.
SRWLOCK log_lock=SRWLOCK_INIT;HANDLE log_handle=INVALID_HANDLE_VALUE;uint64_t log_size=0;
constexpr uint64_t log_limit=5ull*1024*1024;
void log(const char* fmt,...);
// At 13:39 KOTOR II stayed behind after closing (one idle thread) until it was ended by hand. Once
// ExitProcess has ended the other threads, a lock one of them held is never released (SRW locks have no owner): on the way
// out the logger only tries its lock and the file hooks call straight through.
static BOOLEAN(NTAPI* const exit49_fn)()=reinterpret_cast<BOOLEAN(NTAPI*)()>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlDllShutdownInProgress"));
inline bool exit49_down(){return exit49_fn&&exit49_fn();}
#include "iowarm47_v001.inl" // File-read timing on slow frames + read-ahead of what live play loads
void log(const char* fmt,...) {
    constexpr size_t cap=1024;char stack[cap];char* line=stack;size_t len=0;
    int h=snprintf(stack,cap,"qpc=%llu frame=%u ",kja::now(),frame);if(h<0)h=0;
    va_list ap;va_start(ap,fmt);va_list aq;va_copy(aq,ap);
    int n=vsnprintf(stack+h,cap-size_t(h),fmt,ap);va_end(ap);if(n<0)n=0;
    if(size_t(h)+size_t(n)+2<=cap){len=size_t(h)+size_t(n);}
    else if(char* heap=static_cast<char*>(malloc(size_t(h)+size_t(n)+2))){ // long lines ("kja keys" report)
        memcpy(heap,stack,size_t(h));vsnprintf(heap+h,size_t(n)+1,fmt,aq);line=heap;len=size_t(h)+size_t(n);
    }else len=cap-2; // out of memory: keep the truncated line
    va_end(aq);
    line[len++]='\n';
    if(!exit49_down())AcquireSRWLockExclusive(&log_lock);
    else if(!TryAcquireSRWLockExclusive(&log_lock)){if(line!=stack)free(line);return;} // The line is dropped, the exit goes on
    if(log_handle!=INVALID_HANDLE_VALUE&&log_size>=log_limit){CloseHandle(log_handle);log_handle=INVALID_HANDLE_VALUE;}
    if(log_handle==INVALID_HANDLE_VALUE){
        wchar_t full[MAX_PATH];path(full,L"kja_bridge.log");
        const bool rotated355=rotate_full(full,log_limit); // Someone else has the file open: keep writing, try again after 256 KB
        {
            log_handle=CreateFileW(full,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
            LARGE_INTEGER s{};log_size=(log_handle!=INVALID_HANDLE_VALUE&&GetFileSizeEx(log_handle,&s))?uint64_t(s.QuadPart):0;
            if(!rotated355)log_size=log_limit-256u*1024u;
        }
    }
    if(log_handle!=INVALID_HANDLE_VALUE){DWORD wrote=0;
        if(WriteFile(log_handle,line,DWORD(len),&wrote,nullptr))log_size+=wrote;
        else{CloseHandle(log_handle);log_handle=INVALID_HANDLE_VALUE;} // reopen (and re-check rotation) on the next line
    }
    ReleaseSRWLockExclusive(&log_lock);
    if(line!=stack)free(line);
}
#define KJA_FORM_LOG(...) log(__VA_ARGS__)
#include "forms_runtime_FORM02_v001.h"
bool forms_requested(){return native_enabled&&control.requested;}
// CB04 and CB06 own these capability switches.
bool combat_tempo_active(){return combat_stream.enabled&&combat_stream.native_damage&&combat_stream.tempo.active();} // (R16)
bool staff_offhand_roll_active(){return false;}
void forms_tick(bool loading,bool valid,bool gui) {
    kja_form_native::context(loading,valid);
    if(loading||!valid)return;
    __try {
        const uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);
        const uintptr_t srv=app?*reinterpret_cast<uintptr_t*>(app+8):0;
        const uintptr_t cli=app?*reinterpret_cast<uintptr_t*>(app+4):0;
        const uintptr_t pc=srv?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,unsigned)>(0x51c100)(srv,polled_equipment.player_id):0;
        const uintptr_t cc=cli?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(cli):0;
        if(pc&&cc)kja_form_native::poll(cc,pc,polled_equipment,gui,combat_tempo_active(),staff_offhand_roll_active(),host.in_combat,frame,output.module_name);
        kja_form_native::feedback(polled_equipment.player_id);
    } __except(EXCEPTION_EXECUTE_HANDLER){kja_form_native::fault();log("FORM02 frame resolution fault");}
}
bool forms_handoff_boundary(kja_handoff::Reason why,bool forced){
    if(why==kja_handoff::Reason::load)kja_form_native::context(true,false);
    return handoff_boundary(why,forced);
}
#include "gui_bridge_GUI03_v001.h"
#include "camera_distance_DUELCAM13O_v001.inl" // CameraDistance preference, push to JA, kja camdist
// X in Action mode starts K2's native flourish (0x007408A0) with JA
// input withheld and a JA->K2->JA pose crossfade; the Gob yaw offset is K2's -90 deg convention
// JA's yaw was already written); K2 key states are tracked in KOTOR mode so masked releases cannot stick in K2.
// TEST-ONLY debug_script hotkeys (RunScript a fixture NCS).
// ST01 integrated (forms -> JA styles); TEST-ONLY debug_form_vk hotkey.
// Attack gate on 0x00568540 (no K2 round-based attacks for the player in Action mode); HUD debounce.
// Action-mode HUD: hide K2's target action buttons, combat
// queue, Cancel Combat and action description in Action mode by swapping those controls to bridge-owned vtable copies
// whose Render/HitTest are no-ops; the target name and health bar stay. Classic/pause/scripts restore the native vtables.

} // anonymous namespace; HUD02 core and native adapter share their global namespace
#define KJA_HUD_LOG(...) log(__VA_ARGS__)
#include "hud_action_mode_HUD02_v001.h"
#include "tall57_v002.h" // The launcher lock and the rocket burst reach tall targets (AC-PT walker)
#include "target_INPUT02b_INT03_v001.h" // INT03 (c008 A1): supersedes target_INPUT02b_HUD05_v001.h (HUD05 hold kept; RC1 fix)
#include "hud_target_FPV01_v003.h"
#include "hud_target_INT03_v001.h" // (c008 A2): holstered interact prompt, chained in front of fpv01_overlay
#include "hud_prompt_INT04_v001.h" // INT04: the action ring as the INT03b prompt text (3P and FP)
#include "quickslot_overlay_QUICKSLOT01_v002.h" // Digit overlay arms HUD02's main copy only when main_render cannot un-hide K2's combat UI
namespace {
bool hud02_boundary() {
    if(!kja_hud02::allowed(hud_enabled&&native_enabled,control.requested,control.active,host.foreground,
        host.paused,host.gui,kja_script_blocked(&output),control.combat_mode,output.player_owner))return false;
    // Read fresh barriers at GUI render without changing authority from inside Render.
    const auto s=kja_script::read();
    return kja_script::reason(s,true)==KJA_SCRIPT_NONE;
}
// GetSpellAcquired 0x006BD9C0) and, in Action mode, cast natively through AddCastSpellActions 0x00565310 at the hostile
// under the JA crosshair; the JA pose yields to K2's throw animation for the cast window. [kja] throw_mode 2/1/0.

#define KJA_THROW_LOG(...) log(__VA_ARGS__)
#define KJA_LOS_LOG(...) log(__VA_ARGS__)
#include "los_waiver_THROWPLAT01_v001.h"
#include "freeze_bridge_FREEZE02_v001.inl" // "JA owns but the body is immobile" watchdog (replaces INT04 Stuck when [kja] freeze02=1) + the JA nudge link
#include "handback_bridge_B2HANDZ_v002.inl" // K2-valid feet at every JA->K2 edge and every K2->JA hand-back ([kja] handback_z, default 1)
#include "throw_native_THROWNATIVE_v001.h"
#define KJA_THROW_TRACE_LOG(...) log(__VA_ARGS__)
#include "throw_trace_native_THROWNATIVE02_v001.h"
namespace kja_classic_throw02 { void observe(bool,uint32_t,uint32_t); void harvest(); void action_frame51(bool); }
namespace classic_slam294 { void boundary(); void tick(); void configure(const wchar_t*,bool); extern bool setterInstalled; }
namespace classic_impact { void frame(bool); void invalidate(); void configure(); bool world_clear(); bool admit_target(uint32_t); }
#include "kja_jetfall_stock_v001.inl"
#include "dism_throw_kill_DISM13M_v001.inl" // THROWNATIVE02 lethal returns -> combat_stream.note_throw_kill (read-only)
#define KJA_SABERTHROW_LOG(...) log(__VA_ARGS__)
#include "saber_throw_SABERTHROW01_v001.h" // Saber throw damage floor at the thrown weapon's dice
#include "speed_native_SPEED01_v001.h" // K2 player movement factor/tier -> TN01 flags bits 8..15/28..31
kja_speed_native::Config speed01;
#include "force_DROIDWHEEL01_v001.h" // Supersedes force_INPUT02b_v001.h (droid feat entries, icon stems, entry log)


// Game-thread ownership, real-time input and clock restoration.
#include "forcejka_wire_SPEEDFX13J_v002.h"
#include "clash57_option_v002.h" // (ENEMY53): Game options "Dueling" = Kotor Mix | Off
namespace forcewheel50 {
constexpr int default_key=0x21;
constexpr unsigned normal=100;
constexpr uint64_t resume_ms=150;
constexpr float pi=3.14159265358979323846f;
bool wheel_mode=false,qualified=false,capturing=false,drain_chord=false,drain_pointer=false;
bool prior_chord=false,frame_input=false,hud_fault=false,drain_escape=false,escape_was=false;
bool clock_hooked=false;
int key=default_key;
unsigned rate=20,current_rate=normal,previous_rate=normal;
uint64_t resume_at=0,clock_sample_at=0;
uint32_t owner=~0u,area=~0u,epoch=0,last_x=0,last_y=0;
uint32_t learned_owner=~0u,learned_area=~0u,learned_epoch=0;
uint32_t pending=~0u,active=~0u,pad_x=0,pad_y=0,last_pad_x=0,last_pad_y=0;
float x=0,y=0;
int hovered=-1;
wchar_t options_path[MAX_PATH]{};
// The style choice lives in the player-owned
// patches\kja_gameplay_options.ini of BOTH campaigns (Setup / updates never replace it); kja_bridge.ini is only read as a fallback.
wchar_t pref_path[MAX_PATH]{},pref_other[MAX_PATH]{};
void pref_paths(const wchar_t* ini){ // ini = <install>\<game|k1game>\patches\kja_bridge.ini
    pref_path[0]=pref_other[0]=0;wchar_t p[MAX_PATH];wcscpy_s(p,ini);wchar_t* a=wcsrchr(p,L'\\');if(!a)return;
    *a=0;swprintf_s(pref_path,L"%s\\kja_gameplay_options.ini",p); // <camp>\patches\kja_gameplay_options.ini
    wchar_t* b=wcsrchr(p,L'\\');if(!b)return;*b=0;wchar_t* c=wcsrchr(p,L'\\');if(!c)return; // p = <install>\<camp>
    const wchar_t* other=!_wcsicmp(c+1,L"game")?L"k1game":!_wcsicmp(c+1,L"k1game")?L"game":nullptr;if(!other)return;
    *c=0;wchar_t dir[MAX_PATH];swprintf_s(dir,L"%s\\%s\\patches",p,other);
    const DWORD at=GetFileAttributesW(dir);if(at==INVALID_FILE_ATTRIBUTES||!(at&FILE_ATTRIBUTE_DIRECTORY))return;
    swprintf_s(pref_other,L"%s\\kja_gameplay_options.ini",dir);
}
char binding_label[32]="Alt+F";
std::vector<uint32_t> learned,entries;
kja_forcewheel50_wire::Mapping wire;

using Timers=std::array<uintptr_t,5>;
Timers clock_timers{};
using Getter=uintptr_t(__thiscall*)(uintptr_t);
bool timers(Timers& value,uintptr_t& client) {
    __try {
        const auto app=*reinterpret_cast<const uintptr_t*>(0xa1b4a4);
        if(!app)return false;
        client=*reinterpret_cast<const uintptr_t*>(app+4);
        const auto server=*reinterpret_cast<const uintptr_t*>(app+8);
        if(!client||!server)return false;
        value={reinterpret_cast<Getter>(0x73f3b0)(client),reinterpret_cast<Getter>(0x73f3d0)(client),
               reinterpret_cast<Getter>(0x73f3f0)(client),reinterpret_cast<Getter>(0x51c370)(server),
               reinterpret_cast<Getter>(0x51c3b0)(server)};
        return std::all_of(value.begin(),value.end(),[](uintptr_t timer){return timer!=0;});
    } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool all_at(const Timers& value,unsigned percent) {
    __try {
        for(auto timer:value)if(*reinterpret_cast<const unsigned*>(timer+8)!=percent)return false;
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
void restore_clock(const char* reason) {
    if(current_rate==normal)return;
    Timers found{};uintptr_t client=0;
    unsigned restored=0;
    if(timers(found,client)) {
        for(size_t i=0;i<found.size();++i) {
            __try {
                const auto value=*reinterpret_cast<const unsigned*>(found[i]+8);
                if(found[i]==clock_timers[i]&&(value==current_rate||value==previous_rate)){
                    reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(0x51b240)(found[i],1.f);
                    ++restored;
                }
            } __except(EXCEPTION_EXECUTE_HANDLER){}
        }
    }
    current_rate=previous_rate=normal;clock_timers={};
    log("FORCEWHEEL50 host_clock restore reason=%s timers=%u/5 percent=100",reason,restored);
}
bool set_clock(unsigned percent) {
    if(percent==normal){restore_clock("ramp_complete");return true;}
    Timers value{};uintptr_t client=0;
    if(!timers(value,client)||(current_rate!=normal&&value!=clock_timers)||!all_at(value,current_rate))return false;
    if(percent==current_rate)return true;
    clock_timers=value;previous_rate=current_rate;current_rate=percent;
    // The native setter truncates float*100 to int. The quarter-point bias preserves the intended integer.
    __try {reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(0x79c3f0)(client,(float(percent)+.25f)/100.f);}
    __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    if(!all_at(value,percent))return false;
    previous_rate=current_rate;return true;
}
void publish(uint64_t now){wire.send({owner,area,epoch,current_rate,now});}
void stop(const char* reason) {
    if(capturing)log("FORCEWHEEL50 close result=cancel reason=%s",reason);
    capturing=false;pending=~0u;resume_at=0;
    restore_clock(reason);publish(GetTickCount64());
}
void cancel_escape(){drain_escape=true;stop("escape");}
bool save_load(){
    __try{return kja_form_native::save_load_flag();}
    __except(EXCEPTION_EXECUTE_HANDLER){return true;}
}
using SetSpeed=void(__thiscall*)(uintptr_t,float);
constexpr uintptr_t speed_fn=0x79c3f0,retail_slow_call=0x7828a6,retail_unity_call=0x7828b9;
void __fastcall native_unity(uintptr_t self,uintptr_t,float speed){
    if(GetCurrentThreadId()==game_thread&&current_rate!=normal){
        const uint64_t now=GetTickCount64();
        if(save_load())stop("save_load");
        else if(!clock_sample_at||now-clock_sample_at>350)stop("host_watchdog");
        else speed=(float(current_rate)+.25f)/100.f;
    }
    reinterpret_cast<SetSpeed>(speed_fn)(self,speed);
}
void __fastcall native_slow(uintptr_t self,uintptr_t,float speed){
    if(GetCurrentThreadId()==game_thread&&(capturing||resume_at))stop("native_slow_motion");
    reinterpret_cast<SetSpeed>(speed_fn)(self,speed);
}
uint32_t target_rel(uintptr_t site,uintptr_t target){return uint32_t(target-site-5);}
bool targets(uintptr_t site,uintptr_t target){
    const auto code=reinterpret_cast<const unsigned char*>(site);
    uint32_t rel=0;memcpy(&rel,code+1,4);
    return code[0]==0xe8&&rel==target_rel(site,target);
}
bool install_clock(){
    if(clock_hooked)return true;
    if(!qualified||!targets(retail_slow_call,speed_fn)||!targets(retail_unity_call,speed_fn))return false;
    using kja_droidsnd2_native::write_rel;
    if(!write_rel(retail_slow_call,target_rel(retail_slow_call,reinterpret_cast<uintptr_t>(native_slow))))return false;
    if(!write_rel(retail_unity_call,target_rel(retail_unity_call,reinterpret_cast<uintptr_t>(native_unity)))){
        write_rel(retail_slow_call,target_rel(retail_slow_call,speed_fn));return false;
    }
    clock_hooked=true;return true;
}
void uninstall_clock(){
    if(!clock_hooked)return;
    for(const auto site:{retail_unity_call,retail_slow_call}){
        const auto thunk=site==retail_unity_call?reinterpret_cast<uintptr_t>(native_unity):reinterpret_cast<uintptr_t>(native_slow);
        if(targets(site,thunk)&&!kja_droidsnd2_native::write_rel(site,target_rel(site,speed_fn)))
            log("FORCEWHEEL50 clock hook restore deferred site=%08x",unsigned(site));
    }
    clock_hooked=targets(retail_unity_call,reinterpret_cast<uintptr_t>(native_unity))&&
        targets(retail_slow_call,reinterpret_cast<uintptr_t>(native_slow));
}
bool read_option(){return wheel_mode;}
bool use_radial(){return wheel_mode&&clock_hooked&&!hud_fault;}
const char* binding_name(){return binding_label;}
bool toggle_option(){
    const bool next=!wheel_mode;
    if(next&&!install_clock())return false;
    if(!pref_path[0]||!WritePrivateProfileStringW(L"kja",L"force_selection_wheel",next?L"1":L"0",pref_path)){
        if(next)uninstall_clock();return false;
    }
    const bool both=pref_other[0]&&WritePrivateProfileStringW(L"kja",L"force_selection_wheel",next?L"1":L"0",pref_other)!=0;
    if(!next){stop("option");uninstall_clock();}
    wheel_mode=next;
    log("FORCEWHEEL54 preference_saved selection=%s both_campaigns=%d",next?"wheel":"scroll",int(both));return true;
}
void configure(const wchar_t* ini,kja_input::MenuKey choice,bool exact){
    wcscpy_s(options_path,ini);
    pref_paths(ini); // Own gameplay options first, then the old kja_bridge.ini line, then scroll
    {int v=pref_path[0]?int(GetPrivateProfileIntW(L"kja",L"force_selection_wheel",-1,pref_path)):-1;const char* src="gameplay_options";
     if(v<0){v=int(GetPrivateProfileIntW(L"kja",L"force_selection_wheel",-1,ini));src=v<0?"default":"bridge_ini";}
     bool moved=false; // an old kja_bridge.ini choice is copied into this campaign's gameplay options once, so a later Repair cannot lose it
     if(v>=0&&src[0]=='b'&&pref_path[0])moved=WritePrivateProfileStringW(L"kja",L"force_selection_wheel",v>0?L"1":L"0",pref_path)!=0;
     wheel_mode=v>0;log("FORCEWHEEL54 kept selection=%s source=%s other_campaign=%d migrated=%d",wheel_mode?"wheel":"scroll",src,int(pref_other[0]!=0),int(moved));}
    kja_clash57::configure(ini); // Same options ini
    kja_meleefeat57::configure(ini,&log);kja_meleefeat57_hook=&kja_meleefeat57::step;kja_meleefeat57_style=&kja_meleefeat57::style;
    rate=std::clamp<unsigned>(GetPrivateProfileIntW(L"kja",L"force_wheel_percent",20,ini),10,90);
    key=choice.saved?choice.dik:default_key;
    if(key==1||key==0x38||key==0xb8||key==input01.special("toggle")||key>=256)key=-1;
    if(key>0)_snprintf_s(binding_label,_TRUNCATE,"Alt+%s",kja_input::key_name(key).c_str()); // Never fatal
    else strncpy_s(binding_label,"Unbound",_TRUNCATE);
    const unsigned char prologue[]={0x55,0x8b,0xec,0x83,0xec,0x20,0x89,0x4d,0xe0,0x83,0x3d,0xa4,0xb4,0xa1,0x00,0x00};
    qualified=exact&&!memcmp(reinterpret_cast<const void*>(0x79c3f0),prologue,sizeof prologue);
    if(wheel_mode&&!install_clock())log("FORCEWHEEL50 clock hook refused; using scroll selector");
    log("FORCEWHEEL50 config selection=%s key=%d modifier=Alt clock_qualified=%d percent=%u resume_ms=150",
        wheel_mode?"wheel":"scroll",key,int(qualified),rate);
}
int ring_inner(int count){return count<=12?count:count/3;}
void slot(int index,int count,float& sx,float& sy){
    const int inner=ring_inner(count);const bool outer=index>=inner;
    const int slots=outer?count-inner:inner;
    const float angle=(2.f*pi*float(outer?index-inner:index))/float(slots);
    const float radius=count<=12?.76f:outer?.9f:.47f;
    sx=std::sin(angle)*radius;sy=std::cos(angle)*radius;
}
void move(uint32_t dx,uint32_t dy){
    x+=float(int32_t(dx-last_x))/340.f;y-=float(int32_t(dy-last_y))/340.f;
    last_x=dx;last_y=dy;
    const float len=std::sqrt(x*x+y*y);
    if(len>1.1f){x*=1.1f/len;y*=1.1f/len;}
    hovered=-1;
    if(len<.13f)return;
    const int count=int(entries.size());const int inner=ring_inner(count);
    const bool outer=count>12&&len>.685f;
    float best=1.e6f;
    for(int i=outer?inner:0;i<(outer?count:inner);++i){
        float sx=0,sy=0;slot(i,count,sx,sy);
        const float d=(x-sx)*(x-sx)+(y-sy)*(y-sy);
        if(d<best){best=d;hovered=i;}
    }
}
void refresh_learned(const std::vector<uint32_t>& source,const std::vector<uint32_t>& grouped,
                     uint32_t player,uint32_t area_id,uint32_t force_epoch){
    learned_owner=player;learned_area=area_id;learned_epoch=force_epoch;
    learned.clear();
    for(auto id:grouped)if(std::find(source.begin(),source.end(),id)!=source.end())learned.push_back(id);
    for(auto id:source)if(id!=~0u&&std::find(learned.begin(),learned.end(),id)==learned.end())learned.push_back(id);
}
void list(const std::vector<uint32_t>& source,std::vector<uint32_t>& grouped,
          uint32_t player,uint32_t area_id,uint32_t force_epoch){
    if(!use_radial())return;
    refresh_learned(source,grouped,player,area_id,force_epoch);
    grouped=learned;
}
bool commit(kja_force_tiers::Wheel& selection,uint32_t player,uint32_t area_id,uint32_t force_epoch){
    const uint32_t next=pending;pending=~0u;
    if(next==~0u)return false;
    if(!use_radial()||owner!=player||area!=area_id||learned_epoch!=force_epoch||
       std::find(learned.begin(),learned.end(),next)==learned.end()) {
        log("FORCEWHEEL50 close result=cancel reason=power_or_owner_changed");return false;
    }
    const uint32_t old=selection.selected;
    selection.selected=next;selection.shown=GetTickCount64();
    log("FORCEWHEEL50 close result=equip old=%u spell=%u player=%08x",old,next,player);
    return old!=next;
}
void sample(bool allowed,bool data_ready,uint32_t player,uint32_t area_id,uint32_t host_epoch,
            bool alt,bool down,bool escape,bool right,bool any_click,uint32_t dx,uint32_t dy){
    const bool chord=alt&&down;
    const bool press=chord&&!prior_chord;prior_chord=chord;
    const bool owned=capturing;
    frame_input=false;
    if(pending!=~0u){pending=~0u;log("FORCEWHEEL50 close result=cancel reason=selection_tick_unavailable");}
    if(!down)drain_chord=false;
    if(!escape&&escape_was)drain_escape=false;
    escape_was=escape;
    if(!any_click&&!capturing)drain_pointer=false;
    if(!use_radial()||!allowed||!data_ready||!host_epoch){
        if(capturing||resume_at)stop("boundary");return;
    }
    const uint64_t now=GetTickCount64();
    clock_sample_at=now;
    if(press)drain_chord=true; // A refused Alt+key never turns into a plain cast.
    static uint64_t next_open=0;
    if(!wire.packet&&now>=next_open){next_open=now+500;wire.open(true);}
    const bool same=owner==player&&area==area_id&&epoch==host_epoch;
    if((capturing||resume_at)&&(!same||!wire.peer_ready(now))){stop(same?"peer_lost":"identity");return;}
    if(press&&!capturing&&learned_owner==player&&learned_area==area_id&&
       learned_epoch==kja_force02::epoch&&!learned.empty()) {
        if(!wire.peer_ready(now)){
            log("FORCEWHEEL50 open refused reason=peer_clock_unready");
        } else if(!escape&&!right&&set_clock(rate)) {
            owner=player;area=area_id;epoch=host_epoch;resume_at=0;capturing=true;drain_chord=true;
            entries=learned;active=kja_force02::wheel.selected;hovered=-1;x=y=0;last_x=dx;last_y=dy;
            if(kja_force02::held.active)kja_force02::hold_end("cancelled","forcewheel50",now);
            kja_force02::equip_grip_input.pending=false;
            log("FORCEWHEEL50 open player=%08x area=%08x epoch=%u count=%u rings=%u active=%u percent=%u",
                owner,area,epoch,unsigned(entries.size()),entries.size()>12?2u:1u,active,rate);
        } else if(current_rate!=normal&&!resume_at)stop("host_clock_refused");
    }
    frame_input=owned||capturing;
    if(capturing){
        drain_pointer=true;
        if(escape){cancel_escape();return;}
        if(right){stop("right_click");return;}
        move(dx,dy);
        if(!chord){
            pending=hovered<0?~0u:entries[size_t(hovered)];
            capturing=false;resume_at=now;
            if(pending==~0u)log("FORCEWHEEL50 close result=cancel reason=no_hover");
        }
    }
    if(capturing||resume_at){
        const unsigned wanted=capturing?rate:rate+(normal-rate)*unsigned((std::min)(now-resume_at,resume_ms))/unsigned(resume_ms);
        if(!set_clock(wanted)){stop("host_clock_lost");return;}
        if(wanted==normal)resume_at=0;
        publish(now);
    } else if(wire.packet) {
        owner=player;area=area_id;epoch=host_epoch;publish(now);
    }
}
bool cast_block(){return wheel_mode&&(frame_input||drain_chord);}
bool pointer_block(){return wheel_mode&&(frame_input||capturing||drain_pointer);}
bool cancel_message(UINT msg,WPARAM wp){
    if(!wheel_mode)return false;
    if(msg==WM_KILLFOCUS||(msg==WM_ACTIVATEAPP&&!wp)){
        drain_escape=false;
        if(capturing||resume_at)stop("focus");return false;
    }
    if(wp==VK_ESCAPE){
        if(msg==WM_KEYDOWN||msg==WM_SYSKEYDOWN){
            if(capturing)cancel_escape();
            if(drain_escape)return true;
        }
        if(drain_escape&&(msg==WM_KEYUP||msg==WM_SYSKEYUP)){drain_escape=false;return true;}
    }
    if(capturing&&(msg==WM_RBUTTONDOWN||msg==WM_RBUTTONDBLCLK)){stop("right_click");return true;}
    return pointer_block()&&((msg>=WM_MOUSEMOVE&&msg<=WM_MBUTTONDBLCLK)||msg==WM_MOUSEWHEEL||
        (msg>=WM_XBUTTONDOWN&&msg<=WM_XBUTTONDBLCLK));
}
void route_pad(uint32_t dx,uint32_t dy){
    if(!frame_input){pad_x+=dx-last_pad_x;pad_y+=dy-last_pad_y;}
    last_pad_x=dx;last_pad_y=dy;
}
}
#include "kja_forcefix03_v001.h"
#include "kja_forcefix03_k2_v001.inl"
#include "cast_armor_FCAST01_v001.h" // K2's native forbidden-armour gate honours force_ignore_armor
// the back button". Windows fault record: swkotor2.exe c0000005 at 0x0091609B = CSWGuiQuickPanel::OnSelectPortraitButton
// (0x00915F60). After it opens the portrait panel it plays "pause2" on preview parts 0xFF and 0xFE of the creature's animation
// base (panel +0x68 creature -> +0x68 -> vfunc +8 = part -> vfunc +0x18 = play) and never tests the part. A whole-body species
// (the crash: Weequay, recipe row 18593) has no 0xFE (head) part: mov edx,[eax] with eax = 0. CSWGuiCustomPanel:.
// OnSelectPortraitButton (0x00914BF0) carries the same two blocks. Each 35-byte block is rewritten in place to the same call
// behind a null test (a missing part is skipped); the four stack arguments ("pause2", 1.0f, 0, 0.0f) and the callee clean-up
// are unchanged, [ebp-0x14] is not read afterwards. Exact-byte gated per site: a site that differs is left native and counted.

namespace kja_cgguard01 {
constexpr uintptr_t sites[4]={0x91603f,0x916082,0x914ccf,0x914d12}; // quick body, quick head, custom body, custom head
constexpr uint8_t lead[22]={0x89,0x45,0xEC,0x51,0xD9,0xEE,0xD9,0x1C,0x24,0x6A,0x00,0x51,0xD9,0xE8,0xD9,0x1C,0x24,0x68,0x54,0xF3,0x99,0x00};
constexpr uint8_t tail_body[13]={0x8B,0x4D,0xEC,0x8B,0x11,0x8B,0x4D,0xEC,0x8B,0x42,0x18,0xFF,0xD0};
constexpr uint8_t tail_head[13]={0x8B,0x45,0xEC,0x8B,0x10,0x8B,0x4D,0xEC,0x8B,0x42,0x18,0xFF,0xD0};
// test eax,eax; jz +0x1F; mov ecx,eax; push 0; push 0; push 0x3F800000; push 0x0099F354; mov eax,[ecx]; call [eax+0x18]; nop x10
constexpr uint8_t guarded[35]={0x85,0xC0,0x74,0x1F,0x8B,0xC8,0x6A,0x00,0x6A,0x00,0x68,0x00,0x00,0x80,0x3F,0x68,0x54,0xF3,0x99,0x00,
    0x8B,0x01,0xFF,0x50,0x18,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90};
inline int install(){
    int done=0;
    for(int i=0;i<4;++i){
        auto* p=reinterpret_cast<uint8_t*>(sites[i]);
        if(!memcmp(p,guarded,35)){++done;continue;}
        if(memcmp(p,lead,22)||memcmp(p+22,(i&1)?tail_head:tail_body,13))continue;
        DWORD old=0;if(!VirtualProtect(p,35,PAGE_EXECUTE_READWRITE,&old))continue;
        memcpy(p,guarded,35);VirtualProtect(p,35,old,&old);FlushInstructionCache(GetCurrentProcess(),p,35);++done;
    }
    return done;
}
}
bool md13s1_pad_action(const char*);
void dominion_edge_route_sample(bool routedPhysicalF);
#include "input_bridge_INPUT02b_v001.inl"
#include "MDUI13S1_native_v007.inl"
#include "jump13r_bridge_v004.inl" // JUMP13R raw press sidecar
bool fpv03_paused();
bool fpv04_hud_hidden(); // (first_person_pause_FPV04_v001.inl): full native HUD while a FP pause holds
// KJA_SCRIPT_CLASSIC); FPV04 keeps the frozen FP camera through one that starts on its resume bridge.

bool fpv04_item_anim_seen=false;uint32_t fpv04_item_anim_frame=0;
float fpv03_fov=95.f; // Unreviewed wider candidate, at shipped cg_fov 80 baseline.
// Defined in first_person_weapon_native_FPWEAP02_v001.inl, first_person_fov_native_FPV09_v001.inl
// and droid_optics_native_DROIDEYE01_v001.inl (included around camera_native_FPV01_v003.h).
void fpsuper01_configure(const wchar_t* ini);
void duelfx02_configure(const wchar_t*);void duelfx02_tick();void duelfx02_stop();
void fpv09_configure(const wchar_t* ini);void fpweap02_configure(const wchar_t* ini);void droideye_configure(const wchar_t* ini);
void fpvm01_fire(const kja_vfx_event& e,const kja_loadout& gear);
void fpsound1_configure(const wchar_t*);void fpsound1_fire(const kja_vfx_event&,const kja_loadout&);void fpsound1_tick(); // FPPOLISH1 B
void fpweap02_fire(const kja_vfx_event& e,const kja_loadout& gear);void fpweap02_swing(const kja_vfx_event& e);
bool fpweap02_converge(const kja_vfx_event& e,const kja_vec3& muzzle,kja_vec3& velocity,kja_vec3& offset,float& conv);
void barrel1_configure(const wchar_t*);void barrel1_fire(const kja_vfx_event&,const kja_loadout&);void barrel1_skin(uintptr_t); // FPPOLISH1 A
void fpweap02_measure();void fpweap02_status();void droideye_status();
void fpvm01_prepare_camera(uintptr_t mod,uintptr_t camera,bool first,int w,int h);
void fpvm01_finish_camera(uintptr_t mod,uintptr_t camera,bool first,int w,int h);
bool fpvm01_accept(const kja_vfx_event&,const kja_loadout&,kja_fpmuzzle::Context&);
void fpvm01_release_pass();bool fpvm01_exclusive();bool fpvm01_world_weapon(uintptr_t gob);bool fpvm01_mask_pending();void fpvm01_masks_committed(bool dedicated);

bool fpfix01_body_owner(uintptr_t gob,const char* model);
void fpvm01_configure(const wchar_t* ini);void fpvm01_frame();void fpvm01_status();bool fpvm01_block_fire();void fpvm01_recover_draw_input(bool draw_block,bool busy);bool fpvm01_request_flourish(const kja_flourish::Input& input);uint64_t fp10_flourish_request=0;
// Heat arc + crosshair dim (heat_hud_HEAT01_v001.inl, included after FPV08), status line.
void heat01_overlay(float dt);float heat01_crosshair_alpha();void heat01_status();
#include "quickslot_bridge_QUICKSLOT01_v002.inl" // Config, key claim (table untouched), gate, poll swallow+latch, dispatch, digit overlay
#include "force_selector_bridge_QUICKSLOT01_v002.inl" // Supersedes force_selector_bridge_HUD03_v003.inl (never include both)
#include "heat_hud_HEAT01_v001.inl" // Heat arc at the crosshair (fpv01_overlay calls heat01_overlay)
#include "first_person_bridge_FPV08_v002.inl" // (c010): supersedes INT04 first_person_bridge_FPV01_v004.inl
#include "window_WIN01_v001.inl" // (c007 F3): [kja] window_borderless test option (default 0 = untouched)
#include "first_person_minimal_hud_HUD04_v001.inl" // (c007 F3): FP quickbar backdrop + native stealth toggle
#include "hud_fit_HUD06_v001.inl" // (c008 A5, D5): bottom HUD groups fit the work area in windowed mode ([kja] hud_fit_work_area, default 1)
#include "first_person_hud_bridge_FPHUD02_v001.inl" // FP party portraits + top-right menu bar + swap button (native draws), key caps, F2/F3 party keys, H swap confirmation
#include "ranged_mode_bridge_RMODE01_v002.inl" // (FIREMODE13M): supersedes ranged_mode_bridge_RMODE01_v001.inl (never include both)
bool ordnance243_player_air_steering(uint32_t actor,uint32_t area,uint32_t epoch);
#include "grenade_bridge_GRENADE01_v002.inl"
#include "tame_feedback_TAME13N_v001.inl" // Beast Tame result + busy-hold notices ([kja] beast_tame_feedback/_weardown/_spells, cast_busy_hold_ms)
bool appear01_player(uintptr_t creature,uintptr_t gob);
} // anonymous namespace;
// The KIT02 Sith fights like a JKA Reborn. JA owns the
// body, blocking and Force decisions; K2's d20 decides every contact that gets through, both directions. [kja]
// npc_takeover=1 (default 0) installs L3/L5/L7; with 0 nothing below runs and every CB01 hook stays null.
#include "enemy_runtime_ENEMY01_v002.h"
#include "interact_combat_native_INTFIX03_v001.inl"
#include "../../protocol/kja_camera_core_CAM03_v002.h"
struct CompFollowCamera {
    kja_comp13n::View view;
    uint32_t expected_frame=0, player=0, area=0;
    uint64_t qpc=0;
    float aim_yaw=0.f, aim_pitch=0.f;
};
CompFollowCamera compfollow_camera;
void compfollow_render_camera(uintptr_t camera,const kja_ja_block& j){
    const auto pos=*reinterpret_cast<const kja_vec3*>(camera+0xa8);
    const auto f=kja_cam03::quat_forward(reinterpret_cast<const float*>(camera+0xb4));
    compfollow_camera.view={{pos.x,pos.y,pos.z},{f.x,f.y,f.z},true};
    compfollow_camera.expected_frame=frame+1;
    compfollow_camera.qpc=kja::now();
    compfollow_camera.player=kja_enemy::runtime.player;
    compfollow_camera.area=kja_enemy::runtime.area;
    compfollow_camera.aim_yaw=j.view_yaw_k2;
    compfollow_camera.aim_pitch=j.view_pitch_deg;
}

#include "mdrag13s1_native_v005.h"
#include "ragdoll01_visible_v001.inl"
bool held_throw_boundaries = false;
#include "hk50_recovery_native_HK50REC01_v001.h"
#include "fp_visibility_FPVIS01_v001.h"
#include "fp_viewmodel_native_FPVM01_v001.h" // Dedicated private arm scene, default off
#include "fp_weapon_native_FPWEAPON01_v001.h"
#include "fp_flash_render_FP7_v002.h"
#include "fp_muzzle_render_FPMUZZLE01_v005.h"
#include "fp_family_registry_FPFAMILY01_v001.h" // file-scope immutable intake namespace
#include "fp_presentation_sample_FPFAMILY01_v001.h"
#include "fp_camera_lease_FPMUZZLE03_v001.h"
#include "fp_muzzle_obstruction_native_FPMUZZLE03_v001.h" // owned copy, dependent-first cleanup
#include "fp_weapon_idpins_FPWEAPON01_v001.h" // existing native client-ID map, complete spans
#include "echani_duel_ECHANI01_v001.h" // Existing duel rules and Min1HP owner.
#include "enemy_boss_native_ENEMYAI08B_v003.h" // Native floor handoff, bounded observations
#include "throwfix02_host_v001.inl"
#include "enemy_scale_native_SCALEALL01_v001.h"
#include "sionboss13q_native_v003.h" // SIONBOSS13Q exact test scope; no new native detour // SCALEALL01 (SCALEALL13O): one enemy HP rule for the whole game in JKA mode (after ENEMYAI08B, ECHANI01)
#include "lethality_min1hp_DAMAGE01_v001.h" // Player Min1HP clamp outside any duel (log / clear), ECHANI01 natives
#include "melee_native_MELEE01_v001.h" // Progression, per-opponent tiers and native grab/throw effects.
#include "acro_feats_native_FEATS02_v001.h" // Acrobatics feat chain (GetHasFeat by label) + DODGE01 eligibility bits
#include "mdmove13s1_decl_v001.h"
#include "grip_native_GRIP02_v001.h" // (c007 F5): status-7 Choke attribution, soft-stop retention, Suspended echo
#include "forcefix05_summon_host_v001.inl"
#include "forcejka_native_SPEEDFX13J_v004.h" // SPEEDFX13J clock continuity, real FOV and temporal history
#include "mobility_fx_native_MOBFX13M_v002.h" // Sprint/dash lens, HUD02-underlay screen quads, dust, 3P sprint bob; after SPEEDFX13J (yields to it)
#include "force_hand_beam_native_FORCEFX01_v001.h"
#include "native_crush_CRUSH02_v001.inl"
#include "repulse147_native_v001.inl"
#include "triggers_bridge_TRIG01_v001.inl" // (c010 r19): native trigger enter/exit (transitions, OnEnter/OnExit, traps, encounters) in Live
#include "mode_global_MODEGLOBAL01_v001.inl"
#include "../../protocol/kja_rancor02_v001.h"
#include "force_power_status_FORCEPWR13J_v001.h"
#include /* RANCOR02 capture owner */ "creature_bridge_CREATURE02_v002.inl"   // (H-K2-1): creature layer on ENEMY01-owned creatures ([kja] creature02, default off)
#include "slamheld242_vm_v001.h"
#include "aj308_observe_v001.inl"
namespace { namespace kja_calo_host { unsigned jetPoweredCue(unsigned,const kja_npc_grant&); } }
#include "force_power_native_FORCEPWR13J_v001.h"
#include "forcevisible139_draw_v001.h"
#include "mesh_surface_native_MESHCOLL02_v001.h"
#include "topstab_feedback_TOPSTAB13M_v001.h" // Stamped top-stab K2 burst + result log
#include "holster_native_HOLSTER01_v002.h" // holster core, rows and native adapter
#include "force_judgment_trace_native_JUDGMENT294_v001.inl"
#include "saber_special_SPECIALRC01_v001.h"
#include "vibrosfx13r_bridge_v004.inl" // VIBROSFX13R sole audible contact owner
void saber_ring_fix(uintptr_t gob); // global scope (defined after KjaBeforeCull)
bool blade13k_player_part(uintptr_t part); // same draw ownership gates as the player attachment solve
namespace {
#include "hk50_recovery_bridge_HK50REC01_v001.inl"
#include "grenade13n_bridge_GRENADE13N_v001.inl" // Fuse light on player IT01 + NPCMODES01 grenades, credit, status
bool gob_match(uintptr_t g,const kja_vec3& pos);
int enemy_saber_state(uintptr_t item){return kja_enemy::runtime.saber_state(item);}
bool forcefx01_owned_caster(uint32_t id){
    if(!initialized||failed||GetCurrentThreadId()!=game_thread||!control.active||host.paused||host.gui||!host.foreground||kja_script_blocked(&output))return false;
    if(id==polled_equipment.player_id)return output.player_owner==KJA_OWNER_JA&&pose_stream.ready&&pose_stream.lease.owned&&pose_stream.cache.identity();
    auto& rt=kja_enemy::runtime;if(!rt.live())return false;const int i=rt.owner.find_owning(id);
    return i>=0&&rt.slot[i].pose.ready&&rt.slot[i].pose.lease.owned&&rt.slot[i].pose.cache.identity();
}
uint32_t shield_owner_epoch(uint32_t id){
    const auto& rt=kja_enemy::runtime;const int i=rt.owner.find(id);
    return i>=0?rt.owner.slot[i].owner_epoch:0;
}
// server z that SetPosition 0x00543F50 commits and the walkmesh snap rewrites (kja_los::npc_feet, read by waive/pick).

bool enemy_feet_THROWPLAT01(uint32_t id,kja_vec3& out){
    auto& r=kja_enemy::runtime;if(!r.live())return false;const int i=r.owner.find_owning(id);
    if(i<0||!r.slot[i].have_transform||!kja_cb::finite(r.slot[i].feet))return false;
    out=r.slot[i].feet;return true;
}
// L1/L2 (design 5.2): the player predicates OR "owned by ENEMY01".
bool refuse_attack_ENEMY01(uintptr_t attacker){
    if(refuse_player_attack(attacker))return true;
    if(!kja_enemy::runtime.veto_npc02(attacker,"attack"))return false;
    ++kja_enemy::runtime.attack_refused;
    return true;
}
bool suppress_round_ENEMY01(uintptr_t attacker){
    if(suppress_player_round(attacker))return true;
    if(!kja_enemy::runtime.veto_npc02(attacker,"round"))return false;
    ++kja_enemy::runtime.round_suppressed;
    return true;
}
void pose_status() {
    const auto& p=pose_stream;log("pose enabled=%d faulted=%d state=%s reject=%s frame=%u epoch=%u generation=%u model=%s gob=%p root=%p writes=%llu reposed=%llu cache_builds=%llu cpu_us=%.3f",p.enabled,p.faulted,p.state,kja_pose::reason(p.rejection),p.packet.frame,p.packet.ownership_epoch,p.packet.entity_generation,p.cache.name,reinterpret_cast<void*>(p.cache.gob),reinterpret_cast<void*>(p.cache.root),p.writes,p.reposed,p.cache_builds,p.retarget_us);
    if(p.cache.map)for(int i=0;i<p.cache.map->count;++i){const char* n=p.cache.map->entries[i].name;
        for(const char* chosen:{"pelvis_g","lfoot_g","rfoot_g","Lhand_g","Rhand_g","headhook","lhand","rhand"})if(!_stricmp(n,chosen))log("pose Part %s=%p local_xyz=%p local_wxyz=%p",n,reinterpret_cast<void*>(p.cache.h[i].part),reinterpret_cast<void*>(p.cache.h[i].part+8),reinterpret_cast<void*>(p.cache.h[i].part+0x14));}
}
bool devcon_capture();
bool devcon_window_message(UINT,WPARAM,LPARAM);
void devcon_tick();
sblive02::HeldAction campaignScriptObserver = nullptr;
bool campaignScriptObserverPending = false;
bool foreground() {
    auto w=static_cast<HWND>(InterlockedCompareExchangePointer(&game_window,nullptr,nullptr));
    return w&&GetForegroundWindow()==w&&!kja::space_window251::inputHeld();
}
#include "trace_host_v001.inl"
// DirectInput mask never sees, so Live-mode swings also reached K2 (combat queue, tutorials, round attacks). While Live
// control owns the mouse, swallow button and wheel messages; the bridge itself polls GetAsyncKeyState.

volatile LONG mouse_mask_live=0,wm_wheel_total=0; /* wm_wheel_total: INPUT02b power wheel when raw input is off */WNDPROC mouse_prev_proc=nullptr;HWND mouse_hooked=nullptr;bool mouse_hook_unicode=true;
#include "pause_mouse_PAUSE02_v001.inl" // Pause-time mouse policy, RMB-UP tracker, latch repair
// BASH03 RC2 ([kja] bash_click_hold): while an INT04/DOORBASH01/SABERUNLOCK01 hold or an INT04 lease is in flight, the
// world-click button's window messages (K2's ActivateWorldClick path) are kept from K2; published once per KjaFrame.
volatile LONG bash03_hold=0;kja_bash03::ClickFilter bash03_click;
volatile LONG interact01_swallow=0;bool interact01_r_bound=false; // R presses kept from K2 while a hold runs
bool bash03_filter(UINT m,WPARAM wp){
    return bash03_click.on_message(kja_pause02::classify(m,uintptr_t(wp)),InterlockedCompareExchange(&bash03_hold,0,0)!=0,
        kja_pause02::Filter::click_button(InterlockedCompareExchange(&pause02_swap,0,0)!=0));
}
#include "host_window_v001.inl"
LRESULT CALLBACK mouse_filter_proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(GetCurrentThreadId()==game_thread&&forcewheel50::cancel_message(m,wp))return 0;
    if (m==WM_KILLFOCUS || (m==WM_ACTIVATEAPP && !wp)) scene352_focus_lost();
    if (scene352_input_hold()) {
        if (GetCurrentThreadId()==game_thread)
            (void)pause02_mouse.on_message(m,uintptr_t(wp),false,false);
        return mouse_hook_unicode ? CallWindowProcW(mouse_prev_proc,w,m,wp,lp) : CallWindowProcA(mouse_prev_proc,w,m,wp,lp);
    }

    if(kja::space_window251::inputHeld()&&((m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST)||(m>=WM_KEYFIRST&&m<=WM_KEYLAST)||m==WM_INPUT))return m==WM_INPUT?DefWindowProcW(w,m,wp,lp):0;
    if (GetCurrentThreadId()==game_thread) {
        if (w==mouse_hooked) dominion_return_message(m,wp,lp);
        if (m==WM_KILLFOCUS || (m==WM_ACTIVATEAPP && !wp)) {
            classic_slam294::boundary();
            ordnance_host::windowBlur();
        }
        if (m==WM_SYSCOMMAND && (wp&0xfff0u)==SC_KEYMENU && lp==0 && bind55::keyalt) return 0; // A lone Alt tap (Left / Right) never opens the window menu
        if (initialized && !failed && ordnance_host::windowMessage(m,wp,lp)) return 0;
        const bool picking=ordnance_host::keyboard.picker();
        if ((m==WM_LBUTTONDOWN || m==WM_LBUTTONUP || m==WM_LBUTTONDBLCLK) &&
            ordnance_host::pointer.blocked(picking)) {
            uint32_t x=0,y=0;
            AcquireSRWLockShared(&input_lock);
            x=dx;y=dy;
            ReleaseSRWLockShared(&input_lock);
            ordnance_host::mouseTotals(x,y);
            ordnance_host::button(m!=WM_LBUTTONUP);
            return 0;
        }
        if ((m==WM_RBUTTONDOWN || m==WM_RBUTTONUP || m==WM_RBUTTONDBLCLK) &&
            ordnance_host::rightPointer.blocked(picking)) {
            ordnance_host::rightPointer.sample(m!=WM_RBUTTONUP,picking);
            return 0;
        }
    }
    if(fix13r_cursor_enabled&&((m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST)||m==WM_INPUT)&&!fix13r_mouse_gate())
        return mouse_hook_unicode?CallWindowProcW(mouse_prev_proc,w,m,wp,lp):CallWindowProcA(mouse_prev_proc,w,m,wp,lp);
    if(mdcam13s1_message(m,wp,lp))return 0;
    if(devcon_window_message(m,wp,lp))return 0;
    // The wheel already reaches INPUT02 through KjaMouse (K2's DirectInput read); counting WM_MOUSEWHEEL doubled each notch.
    // Same Live swallow set, except the RMB UP of a press K2 saw (g_RightMouseButtonDown never sticks), orphan
    // LMB UPs (no ActivateWorldClick for a Live press released in a pause) and RMB DOWNs in a first-person pause.
    if(!bash03_filter(m,wp))return 0; // BASH03 RC2: in front of PAUSE02 (a swallowed press never enters its K2-held tracker)
    if(!pause02_filter(m,wp))return 0;
    return mouse_hook_unicode?CallWindowProcW(mouse_prev_proc,w,m,wp,lp):CallWindowProcA(mouse_prev_proc,w,m,wp,lp);
}
void mouse_filter_install(HWND w){
    if(!w||w==mouse_hooked||!IsWindow(w))return;
    const bool uni=IsWindowUnicode(w)!=FALSE;
    const LONG_PTR prev=uni?SetWindowLongPtrW(w,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(mouse_filter_proc))
                          :SetWindowLongPtrA(w,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(mouse_filter_proc));
    if(prev){mouse_prev_proc=reinterpret_cast<WNDPROC>(prev);mouse_hooked=w;mouse_hook_unicode=uni;dominion_return_edges.invalidate();pause02_installed();log("MOUSEFILTER installed hwnd=%p unicode=%d",w,int(uni));}
}
void clear_input() {
    AcquireSRWLockExclusive(&input_lock);memset(keys,0,sizeof(keys));buttons=0;bind55::phys=0;ReleaseSRWLockExclusive(&input_lock);
}
LRESULT CALLBACK raw_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_TIMER) {if(!foreground())clear_input();return 0;}
    if(msg!=WM_INPUT) return DefWindowProcW(w,msg,wp,lp);
    if(devcon_capture()){clear_input();return DefWindowProcW(w,msg,wp,lp);}
    if(!foreground()) {clear_input();return DefWindowProcW(w,msg,wp,lp);}
    RAWINPUT ri{};UINT bytes=sizeof(ri);
    if(GetRawInputData(reinterpret_cast<HRAWINPUT>(lp),RID_INPUT,&ri,&bytes,sizeof(RAWINPUTHEADER))==UINT(-1))
        return DefWindowProcW(w,msg,wp,lp);
    // Real mouse activity for "the mouse wins" (SendInput events, the pad cursor included, carry no device handle)
    if(ri.header.dwType==RIM_TYPEMOUSE&&ri.header.hDevice!=nullptr&&(ri.data.mouse.lLastX||ri.data.mouse.lLastY||ri.data.mouse.usButtonFlags))
        InterlockedIncrement64(&pad53_phys_mouse);
    AcquireSRWLockExclusive(&input_lock);
    if(!InterlockedCompareExchange(&scene352_granted,0,0)) {
        ReleaseSRWLockExclusive(&input_lock);
        return DefWindowProcW(w,msg,wp,lp);
    }
    if(ri.header.dwType==RIM_TYPEKEYBOARD) {
        auto& k=ri.data.keyboard;
        // Ignore fake E1 prefixes (Pause/PrintScreen); E0 DIK extension is explicit.
        int code=kja::raw_dik(k.MakeCode,k.Flags,k.VKey);
        if(code>=0) {
            UINT dik=static_cast<UINT>(code); uint32_t mask=1u<<(dik&31);
            bool was=(keys[dik>>5]&mask)!=0,down=(k.Flags&RI_KEY_BREAK)==0;
            if(down)keys[dik>>5]|=mask;else keys[dik>>5]&=~mask;
            if(bind55::alt_key>0&&int(dik)==bind55::alt_key)buttons=bind55::logical();
            if((k.VKey==toggle_vk||dik==keymap.toggle_dik)&&down&&!was) InterlockedExchange(&toggle_pending,1);
        }
    } else if(ri.header.dwType==RIM_TYPEMOUSE) {
        // INPUTSINK is an observer (no NOLEGACY/CAPTUREMOUSE); do not consume off-area deltas.
        if(fix13r_cursor_enabled&&!InterlockedCompareExchange(&fix13r_raw_mouse,0,0)){ReleaseSRWLockExclusive(&input_lock);return DefWindowProcW(w,msg,wp,lp);}
        auto& m=ri.data.mouse;
        if(!(m.usFlags&MOUSE_MOVE_ABSOLUTE)) {dx+=uint32_t(m.lLastX);dy+=uint32_t(m.lLastY);}
        if(m.usButtonFlags&RI_MOUSE_WHEEL)wheel+=uint32_t(int32_t(SHORT(m.usButtonData)));
        for(unsigned i=0;i<5;++i) {
            if(m.usButtonFlags&(1u<<(i*2)))bind55::phys|=1u<<i;
            if(m.usButtonFlags&(2u<<(i*2)))bind55::phys&=~(1u<<i);
        }
        buttons=bind55::logical(); // Physical -> logical (block / alt_attack bindings)
    }
    ReleaseSRWLockExclusive(&input_lock);
    return DefWindowProcW(w,msg,wp,lp);
}
DWORD WINAPI input_thread(void*) {
    // Raw-input registration is process-wide. Do not displace another plugin's owner.
    RAWINPUTDEVICE existing[32];UINT n=32;
    UINT found=GetRegisteredRawInputDevices(existing,&n,sizeof(RAWINPUTDEVICE));
    if(found==UINT(-1))return 1;
    for(UINT i=0;i<found;++i) if(existing[i].usUsagePage==1&&(existing[i].usUsage==2||existing[i].usUsage==6))return 2;
    WNDCLASSW wc{};wc.lpfnWndProc=raw_proc;wc.hInstance=module_handle;wc.lpszClassName=L"KJA.RawInput.v002";
    if(!RegisterClassW(&wc))return 3;
    HWND w=CreateWindowExW(0,wc.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,module_handle,nullptr);
    if(!w)return 4;
    RAWINPUTDEVICE devices[]={{1,6,RIDEV_INPUTSINK,w},{1,2,RIDEV_INPUTSINK,w}};
    if(!RegisterRawInputDevices(devices,2,sizeof(RAWINPUTDEVICE))) {DestroyWindow(w);return 5;}
    if(!SetTimer(w,1,25,nullptr)) {DestroyWindow(w);return 6;}
    InterlockedExchange(&raw_ready,1);
    MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0) {TranslateMessage(&msg);DispatchMessageW(&msg);}
    InterlockedExchange(&raw_ready,0);DestroyWindow(w);return 0;
}
char measured_exe_sha[65]{};
bool exact_exe() {
    measured_exe_sha[0]=0;
    wchar_t exe[MAX_PATH]{};
    const DWORD length=GetModuleFileNameW(nullptr,exe,MAX_PATH);
    if(!length||length>=MAX_PATH)return false;
    const wchar_t* leaf=wcsrchr(exe,L'\\');if(!leaf||_wcsicmp(leaf+1,L"swkotor2.exe"))return false;
    if(GetModuleHandleW(nullptr)!=reinterpret_cast<HMODULE>(0x400000))return false;
    HANDLE file=CreateFileW(exe,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
    unsigned char digest[32],buffer[65536];DWORD got=0;bool ok=false;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0
       && BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)>=0) {
        ok=true;
        for(;;) {
            if(!ReadFile(file,buffer,sizeof(buffer),&got,nullptr)) {ok=false;break;}
            if(!got)break;
            if(BCryptHashData(hash,buffer,got,0)<0){ok=false;break;}
        }
        if(ok) ok=BCryptFinishHash(hash,digest,sizeof(digest),0)>=0;
    }
    if(hash)BCryptDestroyHash(hash);if(alg)BCryptCloseAlgorithmProvider(alg,0);CloseHandle(file);
    if(!ok)return false;
    char text[65];for(int i=0;i<32;++i)sprintf_s(text+i*2,3,"%02x",digest[i]);
    if(strcmp(text,EXPECTED_SHA))return false;
    const unsigned char pre[]={0x8b,0x55,0xdc,0x8b,0x42,0x40};
    const unsigned char key[]={0x8b,0x45,0x08,0x8b,0x4d,0xfc};
    const bool sites_ok=memcmp(reinterpret_cast<void*>(0x4081ee),SITE_BYTES,sizeof(SITE_BYTES))==0
        &&memcmp(reinterpret_cast<void*>(0x7f3750),pre,sizeof(pre))==0
        &&memcmp(reinterpret_cast<void*>(0x732dd1),key,sizeof(key))==0
        &&memcmp(reinterpret_cast<void*>(0x4b3d80),"\x55\x8b\xec\x83\xec\x44",6)==0;
    if(sites_ok)memcpy(measured_exe_sha,text,sizeof(measured_exe_sha));
    return sites_ok;
}
// Every pointer is re-resolved on the game thread. No cached object pointers.
bool player(kja_vec3& p,float& yaw,kja_loadout* equipment=nullptr,uint32_t* sampled_id=nullptr) {
    __try {
        uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);if(!app)return false;
        void* server=*reinterpret_cast<void**>(app+8);if(!server)return false;
        using Id=uint32_t(__thiscall*)(void*);using Creature=uintptr_t(__thiscall*)(void*,uint32_t);
        uint32_t id=reinterpret_cast<Id>(0x51c8f0)(server);if(id==0x7f000000)return false;
        uintptr_t creature=reinterpret_cast<Creature>(0x51c100)(server,id);if(!creature)return false;
        if(sampled_id)*sampled_id=id;
        if(equipment)kja_baton_native::read(creature,id,*equipment);
        p=*reinterpret_cast<kja_vec3*>(creature+0x94);
        auto orientation=*reinterpret_cast<kja_vec3*>(creature+0xa0);
        host.in_combat=*reinterpret_cast<int*>(creature+0x520)!=0;
        yaw=std::atan2(orientation.y,orientation.x);
        void* client=*reinterpret_cast<void**>(app+4);
        using Client=uintptr_t(__thiscall*)(void*);
        uintptr_t cc=client?reinterpret_cast<Client>(0x73f450)(client):0;
        if(cc) {client_observed=*reinterpret_cast<kja_vec3*>(cc+0x24);client_valid=kja::finite(client_observed);}
        return kja::finite(p)&&std::isfinite(yaw);
    } __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
}
bool open_mapping() {
    mapping=CreateFileMappingA(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(kja_shared),KJA_SHM_NAME);
    if(!mapping)return false;bool created=GetLastError()!=ERROR_ALREADY_EXISTS;
    shared=static_cast<kja_shared*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(kja_shared)));
    if(!shared){CloseHandle(mapping);mapping=nullptr;return false;}
    if(created) {
        shared->version=KJA_VERSION;shared->total_size=sizeof(kja_shared);shared->creator=1;
        shared->units_per_metre=KJA_DEFAULT_UNITS_PER_METRE;shared->feet_offset_units=KJA_DEFAULT_FEET_OFFSET;
        MemoryBarrier();InterlockedExchange(reinterpret_cast<volatile LONG*>(&shared->magic),KJA_MAGIC);
    }
    return true;
}
// Both 10 Hz CSVs keep their handle open (LOG-01 pattern). Before, every row did a stat, an
// _wfopen("ab"), a seek/tell, fprintf and fclose on a 7-10 MB file on the K2 game thread (1.0-1.2 ms median, 16-19 ms
// tails measured, and a file-open that real-time AV scanning can intercept). Same rows, header and rotation rule.
kja_perf106::KeptAppender telemetry_csv,pose_csv;
bool csv_row(kja_perf106::KeptAppender& out,const wchar_t* name,uint64_t limit,const char* header,const char* fmt,...) {
    char row[1536];va_list ap;va_start(ap,fmt);int n=vsnprintf(row,sizeof(row),fmt,ap);va_end(ap);
    if(n<0)return false;if(size_t(n)>=sizeof(row))n=int(sizeof(row)-1);
    wchar_t full[MAX_PATH];path(full,name);return out.write(full,limit,header,row,size_t(n),&rotate_full);
}
void telemetry(const kja_ja_block* j,bool h) {
    uint64_t clock=kja::now(),freq=kja::frequency();if(clock-last_csv<freq/10)return;last_csv=clock;
    const double nan=std::numeric_limits<double>::quiet_NaN();
    csv_row(telemetry_csv,L"kja_bridge_telemetry.csv",50ull*1024*1024,
        "k2_frame,ja_seq,age_ms,ja_x,ja_y,ja_z,server_written_x,server_written_y,server_written_z,render_x,render_y,render_z,camera_x,camera_y,camera_z,k2_flags,ja_flags,header_ok,native_qualified,server_observed_x,server_observed_y,server_observed_z,combat_mode,player_owner,pre_render_hits,pre_render_other,keyboard_polls,client_observed_x,client_observed_y,client_observed_z,camera_observed_x,camera_observed_y,camera_observed_z,camera_fov_y,raw_ready\n",
        "%u,%u,%.3f,%.9g,%.9g,%.9g,nan,nan,nan,nan,nan,nan,nan,nan,nan,%u,%u,%d,0,%.9g,%.9g,%.9g,%u,%u,%u,%u,%u,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%ld\n",
        frame,j?j->seq:0,j?kja::age_ms(j->qpc,clock,freq):nan,j?j->feet_k2.x:nan,j?j->feet_k2.y:nan,j?j->feet_k2.z:nan,
        output.flags,j?j->flags:0,h,host.feet.x,host.feet.y,host.feet.z,output.combat_mode,output.player_owner,
        pre_render_hits,pre_render_other,keyboard_polls,
        client_valid?client_observed.x:nan,client_valid?client_observed.y:nan,client_valid?client_observed.z:nan,
        camera_valid?camera_observed.x:nan,camera_valid?camera_observed.y:nan,camera_valid?camera_observed.z:nan,
        camera_valid?camera_fov:nan,InterlockedCompareExchange(&raw_ready,0,0));
}
// (read once per body on the game thread; same C2DA reader as PLAYDROID01).

static bool droidsnd_describe(uintptr_t cc,kja_droidsnd2_native::Info& out){
    __try{
        const auto rules=*reinterpret_cast<uintptr_t*>(0xa1b4d0),arrays=rules?*reinterpret_cast<uintptr_t*>(rules+0x130):0;
        const auto appearance=arrays?*reinterpret_cast<uintptr_t*>(arrays+0x10):0,steps=arrays?*reinterpret_cast<uintptr_t*>(arrays+0x5c):0;
        const auto cache=*reinterpret_cast<uintptr_t*>(cc+0x224);if(!cache||!appearance)return false;
        out.row=*reinterpret_cast<uint16_t*>(cache+0x18);char text[32]{};
        if(kja_playdroid_native::cell(appearance,int(out.row),"footsteptype",text,sizeof(text)))out.footsteptype=atoi(text);
        if(steps&&out.footsteptype>=0)kja_playdroid_native::cell(steps,out.footsteptype,"rolling",out.rolling,sizeof(out.rolling));
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// The duel-end script queues ActionJumpToObject on the player about 1 s AFTER its dialogue closed; JA owns the player again by then
// and takeover wrote JA's feet over K2's +0x94 the next frame, undoing the jump. The bridge's own K2 commits move the player at
// most ~5 m (B2HANDZ / INT04 repairs, FindNearbyValidPosition 5 m), so a K2 position more than min_m from takeover's own last
// write (same player, same area, write fresh) is a game / script move: keep it and re-sync JA onto it (the party-switch re-sync.
// need_sync -> TELEPORT). [kja] scriptjump53=1, scriptjump53_m=8, scriptjump53_fresh_ms=400, scriptjump53_cooldown_ms=1500.

struct ScriptJump53{bool enabled=true,valid=false,pending=false,waiting_logged=false;uint32_t id=0,area=0,count=0;
    kja_vec3 feet{},to{};uint64_t at=0,pending_at=0,last_resync=0;float min_m=8.f;uint32_t fresh_ms=400,cooldown_ms=1500;};
static ScriptJump53 sj53;
// A K2 position with z=0 at the same xy as our own last write is no
// script jump (no walkmesh height; B2HANDZ repaired it 0.45 m away). [kja] scriptjump61_zero_guard=1.
struct SjZero61{bool enabled=true;uint32_t count=0;};
static SjZero61 sjz61;
// SCRIPTJUMP53's re-sync was fire-and-forget; a CM01 /
// INT04 release in the same frames cleared need_sync without the TELEPORT and takeover wrote JA's old feet over the jump.
// An issued re-sync now HOLDS the game's position until JA reports feet within ack_cm of it; a hand-back without the TELEPORT
// re-issues it, a new game jump re-targets it, no cooldown while unconfirmed. [kja] scriptjump56=1 (0 = SCRIPTJUMP53 only).
struct ScriptJump56{bool enabled=true,hold=false;uint32_t ack_cm=200,hold_ms=10000,restart_ms=400,restarts=0;uint64_t hold_at=0,req_at=0;};
static ScriptJump56 sj56;
// The gate
// of the BLASTER02 ready-arms clip and the head aim had no JA body-move test, so both kept their arm / head pose on top of JA's rolls.
// flips, dodges, cartwheels, wall runs, knockdowns and get-ups (with a saber that layer is off, so rolls looked right). While JA's
// legs or torso anim is one of those, both stand down; the arm clip is stopped and swept as on any other gate drop.
// [kja] rollarms53=1. Log: "ROLLARMS53 config", "ROLLARMS53 stand down legs_anim=.. torso_anim=..", "ROLLARMS53 resume".
struct RollArms53{bool enabled=true,down=false;uint32_t count=0,told=0;};
static RollArms53 ra53;
static bool rollarms53_body_move(int a){ // kja_fp4_anim ids (fp_live_anim_FP4_v001.h)
    return a==856||a==914||(a>=1163&&a<=1170)||(a>=1175&&a<=1186)||(a>=1201&&a<=1253);
}
// The client player creature (CClientExoApp 0x0073F450), the body takeover writes; 0 when none.
static uintptr_t droidsnd_client_player(){
    __try{const uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);void* client=app?*reinterpret_cast<void**>(app+4):nullptr;
        return client?reinterpret_cast<uintptr_t(__thiscall*)(void*)>(0x73f450)(client):0;}
    __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
#include "calokit01_native_v003.inl"
#include "companionkit181_policy.h"
namespace companionkit181 { extern bool enabled; bool forbid_flight(uint32_t); }
#include "bhgear02_host_v001.inl"
#include "companionkit181_host.inl"
#include "body_sound349.inl"
bool startup_channel_ready() {
    static ULONGLONG next_probe=0;
    static bool reported=false;
    const auto now=GetTickCount64();
    if(now<next_probe)return false;
    next_probe=now+1000;
    if(!owner) {
        owner=CreateMutexW(nullptr,TRUE,L"Local\\EGTEST01_v002.KJA.K2.Writer.v1");
        if(owner&&GetLastError()==ERROR_ALREADY_EXISTS) {
            CloseHandle(owner);owner=nullptr;
        }
    }
    if(owner && (shared || open_mapping())) {
        MemoryBarrier();
        if(kja::header(*shared))return true;
        // Never write an unpublished or incompatible peer page. Drop our
        // reference so an abandoned page can disappear with its creator.
        UnmapViewOfFile(shared);shared=nullptr;
        CloseHandle(mapping);mapping=nullptr;
    }
    if(owner){ReleaseMutex(owner);CloseHandle(owner);owner=nullptr;}
    if(!reported){reported=true;log("KJA waiting for exclusive writer and compatible mapping");}
    return false;
}
void initialize() {
    // Both KjaFrameBody and the standby promoter check failed on return.
    // Keep initialized false until the first fully admitted attempt.
    if(!startup_channel_ready()){failed=true;return;}
    failed=false;
    crash354::game_thread_ready();
    log("CRASH354 armed ring=%d veh=%d thread_storage=%d full_dump=%d output=%ls primary_error=%lu",
        int(crash354::ring!=nullptr),int(crash354::veh!=nullptr),int(crash354::tls_index!=FLS_OUT_OF_INDEXES),
        int(crash354::rich_writer!=nullptr),crash354::prefix,crash354::setup_error);
    if (kja_overlay::startup_status) log("overlay_guard %s", kja_overlay::startup_status);
    initialized=true;
    game_thread=GetCurrentThreadId();
    kill364::log=log;
    kill364::lookup=[](uint32_t id)->kill364::Body {
        kill364::Body body{};
        __try{
            auto& rt=kja_enemy::runtime;
            body.id=id;
            if(GetCurrentThreadId()!=game_thread || id==KJA_ITEM_NONE)return body;
            const auto server=kja_cb_native::server();
            body.actor=server?kja_cb_native::creature(server,id):0;
            if(!body.actor)return body;
            body.area=kja_enemy::nat::field<uint32_t>(body.actor,0x90);
            body.generation=rt.live()?rt.generation(id):0;
            body.client=kja_fb::ccreature(id);
            body.gob=kja_enemy::nat::gob_of(body.client);
            if(body.gob){
                body.root=kja_enemy::nat::field<uintptr_t>(body.gob,0x98);
                body.model=kja_enemy::nat::field<uintptr_t>(body.gob,0x84);
            }
        }__except(EXCEPTION_EXECUTE_HANDLER){body={}; body.id=id;}
        return body;
    };
    kja_menuhost02::set_reporter(+[](const char* s){log("%s",s);});
    log("DLGNULL355 install=%s",kja_dlgnull::reason);
    {int rows[4];kja_varlimit::complete(rows);log("VARLIMIT355 install=%s booleans=%d numbers=%d locations=%d strings=%d",kja_varlimit::reason,rows[0],rows[1],rows[2],rows[3]);}
    log("AREAFIX355 install=%s",kja_areafix355::reason);
    HMODULE pin=nullptr;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&initialize),&pin);
    wchar_t ini[MAX_PATH];path(ini,L"kja_bridge.ini");
    sbcampaign01::configure(so01::Campaign::k1,game_thread,log);
    const char* stunt_status = pin && kja_k1class::admitted_for(ini)
        ? kja_stunt_fade::install(&log) : "refused_profile_or_pin";
    log("K1STUNT01 fade guard %s", stunt_status);
    kja_bunk50::install(pin && !std::strcmp(measured_exe_sha,EXPECTED_SHA) &&
        kja_k1class::matches_ini(ini),game_thread,log);
    if(std::strcmp(kja_k1class::attach_result.status,"inactive"))
        log("K1CLASS01 %s va=0x%08lx",kja_k1class::attach_result.status,
            static_cast<unsigned long>(kja_k1class::attach_result.va));
    kja_tame_native::configure(directory,&log);
    kja_mindtrick_native::configure(ini,&log); // [kja] mind_trick_ally / _turn / _cadence_ms / _flip_window_ms
    kja_race_native::config.enabled=GetPrivateProfileIntW(L"kja",L"race_pkg_enable",0,ini)==1;
    kja_race_native::config.native_ready=false;
    {wchar_t wide[512]{};const DWORD count=GetPrivateProfileStringW(L"kja",L"race_pkg_species",L"",wide,512,ini);
     std::string species;bool valid=count<511;
     for(DWORD i=0;i<count;++i){if(wide[i]>127)valid=false;species+=wide[i]<128?char(wide[i]):'?';}
     kja_race_native::requested_species=valid?species:"?invalid_or_truncated";
     wchar_t filename[MAX_PATH];path(filename,L"kja_race_pkg_rt_v005.json");kja_race_native::runtime_path=filename;
     path(filename,L"kja_race_pkg_bind.json");kja_race_native::binding_path=filename;
     path(filename,L"kja_race_pkg_trust.json");kja_race_native::trust_path=filename;}
    kja_stealth_runtime::configure(ini,game_thread,log);
    {wchar_t baton_ini[MAX_PATH];path(baton_ini,L"kja_baton_BATON01_runtime_v001.ini");
     kja_baton_native::guard=GetPrivateProfileIntW(L"baton01",L"guard_unqualified",0,baton_ini)==1;}
    // BLASTER01/TEMPO01/ENEMY01 configure.

    kja_lethality_native::configure(ini,log);
    {wchar_t blasters[MAX_PATH];path(blasters,L"kja_blasters.ini");
     kja_heat_keys::configure(ini,blasters,log); // [kja] heat01* + [heat.*] (before BLASTER01: d20 family of repeater/heavy LMB)
     kja_blaster_native::configure(blasters);
     combat_stream.diagnostic=log;log("BLASTER01 configured enabled=%d",kja_blaster_native::enabled);}
    log("BINK01 guard v001 enabled=%ld installed=%ld layout=%ld stamp=%08x reason=%s summaries_before_init=%ld",
        kja_bink01::g_state.enabled,kja_bink01::g_state.installed,kja_bink01::g_state.layout,kja_bink01::g_state.stamp,
        kja_bink01::g_state.reason?kja_bink01::g_state.reason:"not_run",kja_bink01::g_state.calls); // (installed in DllMain)
    toggle_vk=GetPrivateProfileIntW(L"kja",L"toggle_vk",VK_F10,ini);
    pause_vk=GetPrivateProfileIntW(L"kja",L"pause_vk",VK_MBUTTON,ini);if(pause_vk>254)pause_vk=VK_MBUTTON;
    if(toggle_vk<1||toggle_vk>254||toggle_vk==VK_ESCAPE||toggle_vk==VK_OEM_3)toggle_vk=VK_F10;
    kja_stance_length::enabled=GetPrivateProfileIntW(L"kja",L"stance_blade_length",0,ini)!=0;
    // Do not reuse an old command sequence if K2 restarts while JA/mapping stays alive.
    if(kja::header(*shared)) {
        kja_k2_block prior{};kja_ja_block peer{};
        kja::read(shared->k2,prior);kja::read(shared->ja,peer);
        control.seed_sequence(prior.command_seq,peer.ack_command_seq);
    }
    // With the CSWGuiFade rule CURSOR01 really hides the cursor in play, so the bridge console / spawn window (mouse
    // clicks) and Classic mode (cursor targeting) keep the stock cursor.
    fix13r_cursor_enabled=GetPrivateProfileIntW(L"kja",L"fix13r_cursor",1,ini)!=0;
    fix13r_dancer_enabled=GetPrivateProfileIntW(L"kja",L"fix13r_dancer",1,ini)!=0;
    log("FIX13R dancer enabled=%d policy=measured_missing_bind native_timing=unchanged",int(fix13r_dancer_enabled));
    kja_cursor01_native::io.requested=fix13r_cursor_requested;
    log("CURSOR01 install=%d software_site=00411747 hardware_site=0072e975 policy=requested_draw_time",
        int(kja_cursor01_native::install(game_thread)));
    kja_form_native::configure(directory,game_thread,GetPrivateProfileIntW(L"kja",L"form_rules",0,ini)!=0,forms_requested);
    combat_stream.game_thread=game_thread;
    kja_cb_native::enclave_training_cap=+[](uint32_t attacker,uint32_t target,uint32_t area,int max_hp)->int {
        if(GetCurrentThreadId()!=game_thread||control.combat_mode!=KJA_COMBAT_ACTION||
            kja_modb::campaign_session.campaign!=kja_modb::Campaign::k1||_stricmp(output.module_name,"danm13")!=0||
            !kja_hy7input::damage_pair(attacker,target,area))return 0;
        return kja_hy7train::lesson_cap(max_hp);
    };
    kja_cb_native::enclave_training_log=&log;
    kja_hy244::owned_lesson=+[](uint32_t actor,uint32_t target)->bool {
        return GetCurrentThreadId()==game_thread && kja_modb::campaign_session.campaign==kja_modb::Campaign::k1
            && _stricmp(output.module_name,"danm13")==0 && actor==polled_equipment.player_id
            && kja_hy7input::active_tutor_for_grant(target,actor,party01_area);
    };
    kja_hy244::report=&log;
    log("ENCLAVEDEBRIEF244 attack tutorial admission installed=%d", int(kja_hy244::install()));
    log("HY7TRAIN211 enabled admitted Enclave tutor saber contact");
    combat_stream.lock_feats=kja_lock_feats_native::sample;
    kja_fb::runtime.game_thread=game_thread; kja_fb::runtime.diag=&log;
    // Diagnostic only, default off; exact EXE gate already passed.
    wchar_t self_attack_campaign[8]{};
    GetPrivateProfileStringW(L"kja",L"campaign_folder",L"",self_attack_campaign,8,ini);
    const bool self_attack_requested=std::wcscmp(self_attack_campaign,L"k1")==0
        && GetPrivateProfileIntW(L"kja",L"k1_self_attack_guard",1,ini)!=0;
    const bool self_attack_installed=self_attack_requested&&kja_self_attack_native::install(game_thread,log);
    if(self_attack_installed){
        kja_attack_gate::refuse_self=kja_self_attack_native::refuse_queue;
        kja_classic_native::gate::before_actions=kja_self_attack_native::before_actions;
        kja_throw_trace::refuse_self_damage=kja_self_attack_native::refuse_damage;
    }
    log("K1SELFATK01 native requested=%d installed=%d",int(self_attack_requested),int(self_attack_installed));
    if (self_attack_installed) {
        const bool issuer_installed = kja_self_attack_native::issuer::install(
            game_thread, log, reinterpret_cast<uintptr_t>(&kja_cast_gate::dispatch));
        log("K1SELFATK01 issuer trace installed=%d cap=320", int(issuer_installed));
    }
    const bool force_audit_requested=GetPrivateProfileIntW(L"kja",L"force_damage_trace",0,ini)!=0;
    kja_forcefix03_k2::classic_enabled=GetPrivateProfileIntW(L"kja",L"forcefix03_classic",0,ini)!=0;
    kja_force02::tutaremove57=GetPrivateProfileIntW(L"kja",L"tuta57_removed",1,ini)!=0; // New key, default removed
    log("TUTAREMOVE57 config removed=%d classic_passive=%d",int(kja_force02::tutaremove57),
        int(kja_forcefix03_k2::classic_enabled&&!kja_force02::tutaremove57));
    kja_forcefix03_k2::forcefix08_native_ward_enabled=GetPrivateProfileIntW(L"kja",L"forcefix08_native_ward",1,ini)!=0;
    kja_forcefix03_k2::placeholder_enabled=GetPrivateProfileIntW(L"kja",L"forcefix03_placeholder",0,ini)!=0;
    log("FORCEFIX05 ward slot=%s provider=%s", kja_forcefix05::ward_slot,
        kja_forcefix03_k2::placeholder_enabled ? "native_point_row_2300" : "disabled");
    const bool corpse_classic_native=
        GetPrivateProfileIntW(L"ragdism07",L"enabled",1,ini)!=0&&
        GetPrivateProfileIntW(L"kja",L"md13s1_world_ragdolls",0,ini)!=0&&
        GetPrivateProfileIntW(L"kja",L"corpses256_classic_native",1,ini)!=0;
    const bool native_throw51=GetPrivateProfileIntW(L"ragdism07",L"enabled",1,ini)!=0&&
        GetPrivateProfileIntW(L"kja",L"dismember_throw_kills",1,ini)!=0;
    if(native_throw51||corpse_classic_native||GetPrivateProfileIntW(L"kja",L"throw_trace",0,ini)||force_audit_requested||kja_forcefix03_k2::classic_enabled||kja_forcefix03_k2::forcefix08_native_ward_enabled)
        log("THROWNATIVE02 trace install=%d (shared damage dispatch)",int(kja_throw_trace::install(game_thread)));
    if(corpse_classic_native)classic_impact::configure();
    kja_throw_trace::force_damage_trace=force_audit_requested&&kja_throw_trace::enabled;
    if(kja_throw_trace::enabled&&(kja_forcefix03_k2::classic_enabled||kja_forcefix03_k2::forcefix08_native_ward_enabled))
        kja_throw_trace::ward_damage_dispatch=&kja_forcefix03_k2::dispatch;
    kja_force02::forcefix03_visual=&kja_forcefix03_k2::ward_event;
    log("FORCEAUDIT01 enabled=%d budget=512 (native damage unchanged; unknown attribution stays unknown)",int(kja_throw_trace::force_damage_trace));
    // K2's throw handler rolls floor(level/2)d6, 0 at level 1. [kja] saber_throw_damage 1 (default) = at least the thrown
    // weapon's own baseitems dice, vanilla level dice once they are larger; 2 = both added; 0 = ROLLBACK (no patch at all).

    kja_saberthrow::mode=kja_saberthrow::parse(GetPrivateProfileIntW(L"kja",L"saber_throw_damage",1,ini));
    log("THROWFIX06 native_throw_adjustment=off held_damage_mode=%d", kja_saberthrow::mode);
    // K2's cast range/LOS
    // re-check 0x00585CC0 treats the placeable a JA-driven player stands on as a wall (call 0x00585E77).
    if(GetPrivateProfileIntW(L"kja",L"throw_los_waiver",1,ini))
        log("THROWPLAT01 los waiver install=%d (call 0x00585E77 -> TraceLineOfSight 0x0052BB60)",int(kja_los::install(game_thread)));
    kja_los::npc_feet=enemy_feet_THROWPLAT01;
    // AIActionCastSpell's forbidden-armour gate (call 0x005B9B86 -> 0x0058AD80) silently drops
    // Lightning/Shock/Storm/Drain/Speed in armour; the thunk waives armour bits for the Live player only.

    if(GetPrivateProfileIntW(L"kja",L"fcast_armor_waiver",1,ini))
        log("FCAST01 armor gate %s site=0x005B9B86",kja_cast_armor::install()?"installed":"REFUSED (bytes differ)");
    else log("FCAST01 armor gate off ([kja] fcast_armor_waiver=0; K2's forbidden-armour test stays native)");
    {const int guarded_sites=kja_cgguard01::install();log("CGGUARD01 creator preview part guard sites=%d/4%s",guarded_sites,guarded_sites==4?"":" (a site differs: left native)");}
    kja_classic_native::gate::hold=classic_gate;
    kja_item_runtime::animate_self=GetPrivateProfileIntW(L"kja",L"item_use_animation",1,ini)!=0;
    kja_item_runtime::animation_boundary=item_animation_boundary;kja_item_runtime::animation_epoch_source=item_animation_epoch;
    kja_item_runtime::animation_log=log;
    kja_item_runtime::quick_live=GetPrivateProfileIntW(L"kja",L"quick_item_live",1,ini)!=0; // Default on
    kja_item_runtime::quick_live_trace=GetPrivateProfileIntW(L"kja",L"quick_item_live_trace",0,ini)!=0;
    kja_item_runtime::quick_live_context=quickitem355_context;
    kja_item_runtime::quick_live_present=quickitem355_present;
    kja_force02::quick_enabled=GetPrivateProfileIntW(L"kja",L"quick_force_live",1,ini)!=0; // Quick-slot powers -> F path
    kja_item_present::enabled=GetPrivateProfileIntW(L"kja",L"item_use_direct",1,ini)!=0;kja_item_present::diag=log; // (R15)
    castcontrol241_plant_enabled=GetPrivateProfileIntW(L"kja",L"slam_pose",1,ini)!=0;
    kja_rageanim::diag=log;kja_rageanim::configure(ini); // [kja] rage_anim, rage_anim_npc, rage_anim_in_ms, rage_anim_out_ms
    // Initialize only inside the existing exact-EXE startup gate.
    kja_shield_native::configure(GetPrivateProfileIntW(L"kja",L"shield_diagnostics",0,ini)!=0,game_thread,log,
        item_animation_epoch,shield_owner_epoch,GetPrivateProfileIntW(L"kja",L"shield_log_limit",2048,ini),
        GetPrivateProfileIntW(L"kja",L"shield_poll_ms",250,ini));
    classic_fault=!kja_classic_native::gate::install();
    if(classic_fault)log("CM01 queue gate rejected; Classic passthrough unavailable");
    handoff.enabled=GetPrivateProfileIntW(L"kja",L"safe_handoff",0,ini)!=0;
    handoff.cleardiag62=GetPrivateProfileIntW(L"kja",L"cleardiag62",0,ini)!=0;
    log("CLEARDIAG62 v001 config on=%d",int(handoff.cleardiag62));
    sj53.enabled=GetPrivateProfileIntW(L"kja",L"scriptjump53",1,ini)!=0;
    sjz61.enabled=GetPrivateProfileIntW(L"kja",L"scriptjump61_zero_guard",1,ini)!=0;
    {const int m=int(GetPrivateProfileIntW(L"kja",L"scriptjump53_m",8,ini));sj53.min_m=float(m<4?4:m>200?200:m);}
    sj53.fresh_ms=GetPrivateProfileIntW(L"kja",L"scriptjump53_fresh_ms",400,ini);
    sj53.cooldown_ms=GetPrivateProfileIntW(L"kja",L"scriptjump53_cooldown_ms",1500,ini);
    log("SCRIPTJUMP53 config enabled=%d min_m=%.0f fresh_ms=%u cooldown_ms=%u",int(sj53.enabled),double(sj53.min_m),sj53.fresh_ms,sj53.cooldown_ms);
    log("SCRIPTJUMP61 v001 config zero_guard=%d",int(sjz61.enabled));
    sj56.enabled=GetPrivateProfileIntW(L"kja",L"scriptjump56",1,ini)!=0;
    sj56.ack_cm=GetPrivateProfileIntW(L"kja",L"scriptjump56_ack_cm",200,ini);if(sj56.ack_cm<50)sj56.ack_cm=50;
    sj56.hold_ms=GetPrivateProfileIntW(L"kja",L"scriptjump56_hold_ms",10000,ini);if(sj56.hold_ms<2000)sj56.hold_ms=2000;
    sj56.restart_ms=GetPrivateProfileIntW(L"kja",L"scriptjump56_restart_ms",400,ini);if(sj56.restart_ms<100)sj56.restart_ms=100;
    log("SCRIPTJUMP56 config enabled=%d ack_cm=%u hold_ms=%u restart_ms=%u",int(sj56.enabled),sj56.ack_cm,sj56.hold_ms,sj56.restart_ms);
    kja_cr02_bridge::ka57_on=GetPrivateProfileIntW(L"kja",L"keyart57b",0,ini)!=0; // (key art on the startup load only)
    if(kja_cr02_bridge::ka57_on&&!kja_cr02_bridge::keyart57b_install())log("KEYART57B skip why=sites_differ");
    else if(!kja_cr02_bridge::ka57_on)log("KEYART57B skip why=off");
    log("KEYART57B v002 config enabled=%d installed=%d sites=7 image=load_ka57ld_v001 scope=startup_load",int(kja_cr02_bridge::ka57_on),int(kja_cr02_bridge::ka57_installed));
    ra53.enabled=GetPrivateProfileIntW(L"kja",L"rollarms53",1,ini)!=0;
    log("ROLLARMS53 config enabled=%d (blaster ready arms + head aim stand down during JA rolls / flips / dodges / knockdowns / get-ups)",int(ra53.enabled));
    handoff.health.stale_ms=std::clamp(int(GetPrivateProfileIntW(L"kja",L"handoff_stale_ms",250,ini)),1,10000);
    handoff.health.retake_ms=std::clamp(int(GetPrivateProfileIntW(L"kja",L"handoff_retake_ms",500,ini)),500,10000);
    log("VERT peer hysteresis handoff_stale_ms=%u handoff_retake_ms=%u",handoff.health.stale_ms,handoff.health.retake_ms);
    control.sg61_on=GetPrivateProfileIntW(L"kja",L"stalegrace61",1,ini)!=0;
    control.sg61_ms=uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja",L"stalegrace61_ms",800,ini)),260,1500));
    control.sg61_slow_ms=uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja",L"stalegrace61_slow_ms",50,ini)),20,1000));
    control.sg61_window_ms=uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja",L"stalegrace61_window_ms",1500,ini)),100,10000));
    log("STALEGRACE61 v001 config enabled=%d grace_ms=%u slow_ms=%u window_ms=%u (keep JKA through a stale JA heartbeat only after a slow K2 frame)",
        int(control.sg61_on),control.sg61_ms,control.sg61_slow_ms,control.sg61_window_ms);
    control.sp62_on=GetPrivateProfileIntW(L"kja",L"spawngrace62",1,ini)!=0;
    control.sp62_ms=uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja",L"spawngrace62_ms",2000,ini)),800,3000));
    control.sp62_window_ms=uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja",L"spawngrace62_window_ms",2000,ini)),500,5000));
    log("SPAWNGRACE62 v002 config enabled=%d grace_ms=%u window_ms=%u (one stale-heartbeat extension per NPC spawn batch, started inside window_ms)",
        int(control.sp62_on),control.sp62_ms,control.sp62_window_ms);
    handoff.thread=game_thread;handoff.log=&log;control.safe_handoff=handoff.enabled;
    handoff.config.speed=std::clamp(int(GetPrivateProfileIntW(L"kja",L"handoff_speed_cm_s",250,ini)),50,500)/100.f;
    handoff.config.move_timeout_ms=std::clamp(int(GetPrivateProfileIntW(L"kja",L"handoff_move_timeout_ms",4000,ini)),500,10000);
    engine13s_reset_wire(); // stale prior-session screen hold cannot affect rollback
    jkaswitch13s1_enabled=GetPrivateProfileIntW(L"kja",L"jkaswitch13s1",1,ini)!=0;
    engine13s_enabled=GetPrivateProfileIntW(L"kja",L"engine13s",1,ini)!=0;
    engine13s_limit_ms=jkaswitch13s1_enabled?kja_switch13s1::hold_limit(GetPrivateProfileIntW(L"kja",L"jkaswitch13s1_hold_ms",0,ini))
        :std::min(15000u,GetPrivateProfileIntW(L"kja",L"engine13s_hold_ms",4000,ini));
    log("JKASWITCH13S1 config enabled=%d hold_ms=%u warm_hz_max=59 worlds=1 ownership=ordinary_gates",int(jkaswitch13s1_enabled),engine13s_limit_ms);
    kja_engine13s_native::on_hide=engine13s_enabled?engine13s_on_hide:nullptr;
    jkaready13r_enabled=engine13s_enabled&&GetPrivateProfileIntW(L"kja",L"jkaready13r",1,ini)!=0;
    if(jkaready13r_map.open(false)){kja_ready13r_wire::Request empty{};kja_mod::put(jkaready13r_map.data->request,empty);}
    kja_handoff_hooks::observe352=scene352_consumer;
    if(handoff.enabled)kja_handoff_hooks::boundary=forms_handoff_boundary;
    if(jkaready13r_enabled)kja_handoff_hooks::preload=jkaready13r_observe;
    if(handoff.enabled||jkaready13r_enabled){
        const bool hooks=(!handoff.enabled||handoff.open())&&kja_handoff_hooks::install();
        held_throw_boundaries=hooks;
        rag01_visible::saveObserver=hooks;
        if(hooks) {
            classic_slam294::setterInstalled=rag01_visible::death_play::install();
            log("RAGDISM10 creature_animation_hook=%d",int(classic_slam294::setterInstalled));
        }
        if(hooks){
            kja_handoff_hooks::aj322_boundary=aj308_observe::revokeWorld;
            kja_handoff_hooks::aj322_death=aj308_observe::revokeDeath;
            aj308_observe::boundaryInstalled=true;
            aj328::validate=aj308_observe::validateClaim;
        }
    if(hooks)kja_handoff_hooks::observe_boundary=+[](kja_handoff::Reason r) {
            classic_slam294::boundary();
            kja_throwfix02_host::boundary(r);
        };
        kja_force02::throw_ready=kja_throwfix02_host::suitable;
        kja_force02::throw_active=kja_throwfix02_host::active;
        kja_force02::throw_dispatch=kja_throwfix02_host::admit;
        if(handoff.enabled){handoff.qualified=hooks;log("VERT safe_handoff=1 qualified=%d (default remains 0)",handoff.qualified);}
        if(!hooks)kja_handoff_hooks::preload=nullptr;
        kja_engine13s_native::enabled=engine13s_enabled&&hooks&&kja_handoff_hooks::hold_qualified;
        kja_engine13s_native::thread=GetCurrentThreadId();
        log("ENGINE13S config enabled=%d qualified=%d hold_ms=%u rollback=13r",int(engine13s_enabled),int(kja_engine13s_native::enabled),engine13s_limit_ms);
        log("JKAREADY13R config enabled=%d hooks=%d destination_hook=%d hold_ms=0 hold=unqualified_native_seam warm=engine_managed",
            int(jkaready13r_enabled),int(hooks),int(kja_handoff_hooks::preload_destination));
    }else log("JKAREADY13R config enabled=0 rollback=13q");
    trig01_configure(ini); // [kja] native_triggers (1) + npcs/max_step/min_move/log_limit
    vertical.enabled=GetPrivateProfileIntW(L"kja",L"vertical_rules",0,ini)!=0;
    vertical.force_user_base_rank=std::min(3u,GetPrivateProfileIntW(L"kja",L"force_user_jump_level",1,ini));
    // JKA acrobatics level for Jedi classes (wall run/flips at 2, wall jump/run-up flip at 3), capped per module by
    // kja_jump_rules.ini max_acrobatics_level. Independent of the Force Jump height rank above.
    vertical.force_user_acro_base=std::min(3u,GetPrivateProfileIntW(L"kja",L"force_user_acrobatics_level",kja_acro::default_base,ini));
    // The acrobatics feats own the tiers (Acrobatics 2, Advanced Acrobatics 3). The Jedi base drops to 1 (the stock
    // level-1 moves) unless the INI sets force_user_acrobatics_level itself.

    kja_feats02_native::runtime.enabled=GetPrivateProfileIntW(L"kja",L"acrobatics_feats",1,ini)!=0;
    if(kja_feats02_native::runtime.enabled)vertical.force_user_acro_base=std::min(3u,GetPrivateProfileIntW(L"kja",L"force_user_acrobatics_level",kja_feats02::default_base,ini));
    kja_feats02_native::runtime.override_level=int(std::min(255u,GetPrivateProfileIntW(L"kja",L"acrobatics_override",0,ini)));
    kja_feats02_native::runtime.jump_progression=GetPrivateProfileIntW(L"kja",L"jump_advanced_feat_progression",1,ini)!=0;
    jump13r_bridge::configure(ini);
    mdmove13s1_bridge::configure(ini);
    // (v016final): failed GetHasFeat frames keep the last good MELEE02 tier / FEATS02 feats for up to N frames

    {const unsigned fh=kja_feathold::clamp_hold((long long)(int)GetPrivateProfileIntW(L"kja",L"feat_hold_frames",int(kja_feathold::DefaultMaxHold),ini));
     kja_melee_feat_native::tier_hold.max_hold=fh;kja_feats02_native::runtime.hold.max_hold=fh;
     log("FEATHOLD01 config hold_frames=%u (0 = v015 fail closed)",fh);}
    log("FEATS02 config feats=%d base=%u override=%d",kja_feats02_native::runtime.enabled,vertical.force_user_acro_base,
        kja_feats02::override_valid(kja_feats02_native::runtime.override_level)?kja_feats02_native::runtime.override_level:-1);
    force_gate.enabled=GetPrivateProfileIntW(L"kja",L"force_throw_gate",0,ini)!=0;
    combat_stream.enabled=GetPrivateProfileIntW(L"kja",L"combat_bridge",0,ini)!=0;
    combat_stream.native_damage=GetPrivateProfileIntW(L"kja",L"combat_native",0,ini)!=0;
    kja_tempo_native::configure(combat_stream.tempo,ini,log); // (R16): [kja] combat_tempo (0) + combat_pace[_<family>]
    kja_equip::baton_blade_mm=(std::min)(2000u,GetPrivateProfileIntW(L"kja",L"baton_blade_mm",0,ini)); // Torch JA reach
    log("TEMPO01 baton_blade_mm=%u (%.1f JA units; 0 = kja_vibro 40)",kja_equip::baton_blade_mm,kja_equip::baton_blade_mm*.036);
    kja_equip::saber_mv_colours=GetPrivateProfileIntW(L"kja",L"saber_mv_colours",0,ini)!=0; // K2 MV -> JA hilt + colour
    log("SABERSHIP01 saber_mv_colours=%d",kja_equip::saber_mv_colours?1:0);
    wchar_t combat01_toml[MAX_PATH];path(combat01_toml,L"..\\patch_config.toml");
    const auto combat01_flags=kja_combat01::read_config(combat01_toml);
    const auto combat02_flags=kja_combat02::read_config(combat01_toml);
    kja_blaster_native::combat01_k2_deflection_only=combat01_flags.k2_deflection_only||combat02_flags.k2_deflection_only;
    kja_fb::runtime.combat02_body_impact_audio=combat02_flags.body_impact_audio;
    log("COMBAT02 config k2_deflection_only=%d ranged_reactions=%d input_release=%d body_impact_audio=%d",combat02_flags.k2_deflection_only,combat02_flags.ranged_reactions,combat02_flags.input_release,combat02_flags.body_impact_audio);
    kja_fb::runtime.combat01_impact_audio_owner=combat01_flags.impact_audio_owner;
    kja_fb::runtime.projectile_audio_live=[](){return kja_combat01::projectile_audio_live(vfx01.enabled,vfx01.faulted,vfx01.wasActive,vfx01.session);};
    log("COMBAT01 config k2_deflection_only=%d impact_audio_owner=%d",kja_blaster_native::combat01_k2_deflection_only,kja_fb::runtime.combat01_impact_audio_owner);
    kja_fb::runtime.slice_enabled=GetPrivateProfileIntW(L"kja",L"saber_slice",1,ini)!=0;
    log("SLICE01 config v001 saber_slice=%d mark=4004 audio=JKA_saberhit1..3 receipt=SL/1",int(kja_fb::runtime.slice_enabled));
    auto& feedback=kja_fb::runtime.cfg;
    feedback.enabled=GetPrivateProfileIntW(L"kja",L"combat_feedback",0,ini)!=0;
    feedback.cinematic=GetPrivateProfileIntW(L"kja",L"feedback_cinematic",0,ini)!=0;
    feedback.debug=GetPrivateProfileIntW(L"kja",L"feedback_debug",0,ini)!=0;
    feedback.cooldown_ms=(std::min)(5000u,GetPrivateProfileIntW(L"kja",L"feedback_cooldown_ms",250,ini));
    feedback.parry_ms=(std::min)(60000u,GetPrivateProfileIntW(L"kja",L"feedback_parry_ms",600,ini));
    feedback.pain_percent=(std::min)(100u,GetPrivateProfileIntW(L"kja",L"feedback_pain_percent",20,ini));
    combat_stream.dismember=GetPrivateProfileIntW(L"kja",L"dismember_telemetry",0,ini)!=0;
    kja_mesh_native::configure(ini,game_thread,log);
    kja_ms_native::foot_support=GetPrivateProfileIntW(L"kja",L"meshcoll_foot_support",1,ini)!=0;
    kja_ms_native::route_keep=GetPrivateProfileIntW(L"kja",L"meshcoll_route_keep",1,ini)!=0;
    kja_ms_native::camera_escape=GetPrivateProfileIntW(L"kja",L"meshcoll_camera_escape",1,ini)!=0;
    kja_mesh_native::meshcollf=GetPrivateProfileIntW(L"kja",L"meshcollf",1,ini)!=0;
    kja_enemy::unarmed13r=GetPrivateProfileIntW(L"kja",L"unarmed13r",1,ini)!=0;
    log("UNARMED13R config enabled=%d tiers=K2_data player=unchanged story=K2",int(kja_enemy::unarmed13r));
    kja_enemy::ride02=GetPrivateProfileIntW(L"kja",L"ride02",1,ini)!=0;
    log("RIDE02 config v001 enabled=%d ally_beast_body=1 generation=live_client combat_gate=none camera=mesh_checked",int(kja_enemy::ride02));
    kja_ms_native::configure();
    kja_ms_native::meshcolle_config_line();
    log("MESHCOLLF native config v001 enabled=%d cache=physical receipt_epoch=strict ack=latest_wins",int(kja_mesh_native::meshcollf));
    combat_stream.mesh_frame=kja_ms_native::frame;
    combat_stream.mesh_confirm=kja_mesh_native::confirm;
    combat_stream.mesh_refine=kja_mesh_native::refine;
    kja_crsaber13n::configure(ini,log,combat_stream.mesh_frame,combat_stream.mesh_confirm); // Wraps both hooks (chained)
    kja_mdrag13s1::protect_huyang=[](uint32_t id){
        char tag[32]{};kja_companion_native::tag(id,tag);
        if(kja_ragdism07::huyang(tag))return true;
        char model[33]{};
        return kja_dismdroid_native::model_seh(id,model)&&kja_ragdism07::huyang(model);
    };
    kja_dism4_native::configure(directory,game_thread,log,ini); // patches/kja_dismember.ini; enabled=0 or any parse error keeps it off
    kja_dism4_native::runtime.backend.texture_exact=true; // initialize is reached only after EXPECTED_SHA succeeds
    kja_dism4_native::runtime.backend.texture_keep=GetPrivateProfileIntW(L"kja",L"dismember_texture_keep",1,ini)!=0;
    log("DISMTEX config v001 keep=%d source=resolved_K2 bindings=7 caps=authored readback=before_publish_and_tick",int(kja_dism4_native::runtime.backend.texture_keep));
    kja_dismtrace::config.enabled=kja_dism4_native::presentation_enabled&&(kja_ragdism07::legacyProfiles
        ?GetPrivateProfileIntW(L"kja",L"dismember_kill_path",1,ini)!=0
        :kja_dism4_native::runtime.config.enabled);
    kja_dismtrace::config.force=GetPrivateProfileIntW(L"kja",L"dismember_force_saber_kill",0,ini)!=0;
    kja_dismtrace::config.trace=GetPrivateProfileIntW(L"kja",L"dismember_screen_trace",1,ini)!=0;
    kja_dismtrace::config.chance=(std::min)(100u,UINT(GetPrivateProfileIntW(L"kja",L"dismember_kill_chance",100,ini)));
    kja_dismtrace::config.attachment_select=GetPrivateProfileIntW(L"kja",L"dismember_safe_joint_select",1,ini)!=0;
    kja_dismtrace::config.party_kills=GetPrivateProfileIntW(L"kja",L"dismember_party_kills",1,ini)!=0;
    kja_dismtrace::config.late_death=GetPrivateProfileIntW(L"kja",L"dismember_late_death",1,ini)!=0;
    kja_dismtrace::config.refusal_changes=GetPrivateProfileIntW(L"kja",L"dismember_refusal_changes",1,ini)!=0;
    log("DISM13L config safe_joint=%d party=%d late_death=%d deadline_ms=100 native_without_receipt=refused",int(kja_dismtrace::config.attachment_select),int(kja_dismtrace::config.party_kills),int(kja_dismtrace::config.late_death));
    log("DISM13L creature_joint_names=%d source=profile_node_identity",int(kja_dism4_native::runtime.config.creature_joint_names));
    log("DISM13L refusal_changes=%d scope=DISM01_and_DISM04",int(kja_dismtrace::config.refusal_changes));
    combat_stream.propose_saber_kill=kja_dism4_native::propose_saber_kill;
    combat_stream.select_assist51=kja_dism4_native::select_assist51;
    combat_stream.select_throw51=kja_dism4_native::select_throw51;
    combat_stream.assist51_ms=(std::min)(10000u,UINT(GetPrivateProfileIntW(L"kja",L"dismember_assist_ms",2000,ini)));
    kja_throw_trace::action_party51=[](uint32_t id){
        return combat_stream.dism51_active()&&kja_dism13m::config.throw_kills&&combat_stream.companion51(id);
    };
    log("DISM51 config assist_ms=%u native_throw_observer=%d party_kills=%d",
        combat_stream.assist51_ms,int(native_throw51&&kja_throw_trace::enabled),int(kja_dismtrace::config.party_kills));
    combat_stream.exact_dismember_target=kja_dismdroid_native::exact_target;
    log("DISMTRACE01 config kill_path=%d force=%d chance=%u screen_trace=%d authority=K2_lethal assets=reviewed_only",int(kja_dismtrace::config.enabled),int(kja_dismtrace::config.force),kja_dismtrace::config.chance,int(kja_dismtrace::config.trace));
    combat_stream.visual_cut=kja_dism4_native::accept;
    combat_stream.resolve_cut_query=kja_dism4_native::resolve_query;
    combat_stream.visible_cut_query=GetPrivateProfileIntW(L"kja",L"dismember_visible_query",1,ini)!=0;
    log("DISMEMBER GP1110_v001 K2 visible_query=%d cap_geometry=reviewed_profiles lethal_gate=DISM01",int(combat_stream.visible_cut_query));
    kja_dism4_native::configure13m(ini); // [kja] dismember_weapon_limbs/ledger_after_visual/piece_motion/...
    kja_mdrag13s1_native::configure(ini,game_thread,log);
    combat_stream.ragdism_qual_trace=kja_dism4_native::qual_trace;
    kja_mdrag13s1::rag01_grip_pose=kja_grip_native::owns_grip_pose;
    rag01_visible::protected_native_target=kja_throwfix02_host::protected_target;
    if(!kja_dism4_native::presentation_enabled){kja_mdrag13s1::world=false;kja_mdrag13s1::dismember=false;}
    // Patches/kja_dismember_mech.ini; missing or invalid = the legacy saber-only dispatch.
    kja_dismdroid_native::configure(directory,game_thread,log);
    if(kja_dismdroid_native::cfg.enabled){combat_stream.visual_cut_weapon=kja_dismdroid_native::accept;combat_stream.receipt_observer=kja_dismdroid_native::observe;}
    combat_stream.dismember=combat_stream.dismember||kja_dism4_native::runtime.config.enabled;
    kja_cb_native::miss_parry_cfg=GetPrivateProfileIntW(L"kja",L"combat_miss_parry",0,ini)!=0;
    // build does not compile, so K2 kept rolling the stab from on top (driven test s12p). They are wired here, in the real root.

    kja_cb_native::creature_autohit_cfg=GetPrivateProfileIntW(L"kja",L"creature_contact_autohit",0,ini)!=0; // Default 0
    kja_cb_native::creature_body=[](uint32_t id){return kja_cr02_bridge::owns(id);};
    kja_cb_native::top_stab_cfg=GetPrivateProfileIntW(L"kja",L"creature_top_stab",1,ini)!=0;
    kja_cb_native::special48_cfg=GetPrivateProfileIntW(L"kja",L"special_swing_autohit",1,ini)!=0;
    kja_cb_native::special48_swing=[]{kja_ja_block j{}; // the JA player's torso animation as it is at the moment of the contact
        return shared&&kja::read(shared->ja,j)&&kja::age_ms(j.qpc,kja::now(),kja::frequency())<=KJA_STALE_MS&&kja_cb_native::special48_anim(j.torso_anim);};
    log("SPECIAL48 config v001 special_swing_autohit=%d",int(kja_cb_native::special48_cfg));
    kja_cb_native::stabdown56_cfg=GetPrivateProfileIntW(L"kja",L"ground_stab_autohit",1,ini)!=0;
    kja_cb_native::stabdown56_swing=[]{kja_ja_block j{}; // the JA player's torso animation as it is at the moment of the contact
        return shared&&kja::read(shared->ja,j)&&kja::age_ms(j.qpc,kja::now(),kja::frequency())<=KJA_STALE_MS&&kja_cb_native::stabdown56_anim(j.torso_anim);};
    log("STABDOWN56 config v001 ground_stab_autohit=%d",int(kja_cb_native::stabdown56_cfg));
    kja_cb_native::creature_top_stab=[](uint32_t id){ // the JA creature block as it is at the moment of the contact
        if(!kja_cr02_bridge::owns(id)||!kja_cr02_bridge::mapping.data)return false;
        static kja_cr_ja now;const kja_cr_ja* ja=kja_cr_win::read(kja_cr02_bridge::mapping.data->ja,now)?&now:&kja_cr02_bridge::ja_copy;
        for(uint32_t i=0;i<KJA_CR_SLOTS;++i)if(ja->intents[i].object_id==id&&ja->intents[i].reserved[1]==0x42415453u)return true;
        return false;};
    log("TOPSTAB01 config v002 top_stab=%d creature_contact_autohit=%d",int(kja_cb_native::top_stab_cfg),int(kja_cb_native::creature_autohit_cfg));
    hud_enabled=GetPrivateProfileIntW(L"kja",L"action_hud",1,ini)!=0;
    kja_hud02::runtime.enabled=GetPrivateProfileIntW(L"kja",L"hud02_targeting",0,ini)!=0;
    kja_hud::hudone62_enabled=GetPrivateProfileIntW(L"kja",L"hudone62",0,ini)!=0;
    log("HUDONE62 v001 config on=%d",int(kja_hud::hudone62_enabled));
    kja_hud02::runtime.compact=GetPrivateProfileIntW(L"kja",L"hud02_compact",1,ini)!=0;
    kja_hud02::runtime.top=GetPrivateProfileIntW(L"kja",L"hud02_top",0,ini)!=0;
    kja_hud02::runtime.top_y=std::clamp(int(GetPrivateProfileIntW(L"kja",L"hud02_top_y",78,ini)),0,2000);
    kja_hud02::runtime.top_right=std::clamp(int(GetPrivateProfileIntW(L"kja",L"hud02_top_right",240,ini)),0,8000);
    kja_hud02::runtime.combat_m=float(std::clamp(int(GetPrivateProfileIntW(L"kja",L"hud02_combat_m",12,ini)),0,40));
    log("HUDALWAYS50 top=%d y=%d right=%d combat_m=%d",int(kja_hud02::runtime.top),kja_hud02::runtime.top_y,kja_hud02::runtime.top_right,int(kja_hud02::runtime.combat_m));
    kja_hud02::runtime.boundary=hud02_boundary;
    kja_hud02::runtime.enabled=true; // INPUT02b selection and wheel share this Render dispatcher.
    // Native selector by default;
    fpv06_enabled=GetPrivateProfileIntW(L"kja",L"first_person_wookiee_arms",0,ini)!=0;
    kja_fpv02::requested=GetPrivateProfileIntW(L"kja",L"first_person_pmbem_arms",0,ini)!=0;
    kja_fpv03p::configure(GetPrivateProfileIntW(L"kja",L"first_person_body_arms",0,ini));
    log("FPV03P configured first_person_body_arms=%d table_ok=%d rows=%u",kja_fpv03p::level,int(kja_fpv03p::table_ok),kja_fpv03p::body_count);
    kja_fpall::full_body_enabled=GetPrivateProfileIntW(L"kja",L"first_person_full_body_blades",1,ini)!=0;
    kja_fpall::blade_arms_only_enabled=GetPrivateProfileIntW(L"kja",L"first_person_blade_arms_only",1,ini)!=0;
    log("SABERFP01 config v001 first_person_blade_arms_only=%d fpall_override=%d fpv09_override=%d legs=hidden arms=body blade=unchanged third_person=unchanged",
        int(kja_fpall::blade_arms_only_enabled),int(kja_fpall::blade_arms_only_enabled),int(kja_fpall::blade_arms_only_enabled));
    log("FPALL config v001 full_body_blades=%d pose=body_only visibility=FP1_exact camera=JA_CAM01 contact_review=pending",int(kja_fpall::full_body_enabled));
    kja_fpfix01::enabled=GetPrivateProfileIntW(L"kja",L"fpfix01",1,ini)!=0;
    kja_blaster13j::body_rows=GetPrivateProfileIntW(L"kja",L"blaster13j_body_rows",1,ini)!=0;
    kja_blaster13j::trace=GetPrivateProfileIntW(L"kja",L"blaster13j_trace",1,ini)!=0;
    log("BLASTER13J body_rows=%d supplemental=PMBEM,PMBOM exact_compiled_map=1 trace=%d",int(kja_blaster13j::body_rows),int(kja_blaster13j::trace));
    kja_fpfix01::logger=&log;
    kja_fpuni::enabled=GetPrivateProfileIntW(L"kja",L"fpuni01",1,ini)!=0;
    kja_fpuni_native::logger=&log;kja_fpuni_native::thread=game_thread;
    log("FPUNI01 config v001 enabled=%d table_rows=%u derive=%d framing=0",int(kja_fpuni::enabled),
        kja_fpfix01::enabled?kja_fpfix_bodies::body_count:kja_fp1::body_count,int(kja_fpuni::enabled));
    log("FPFIX01 config v001 enabled=%d bodies=%u stale_fixed=%u vm_fallback=%d",int(kja_fpfix01::enabled),
        kja_fpfix01::enabled?kja_fpfix_bodies::body_count:kja_fp1::body_count,
        kja_fpfix01::enabled?kja_fpfix01::stale_fixed:0u,int(kja_fpfix01::enabled));
    if(kja_fpfix01::enabled)log("FPFIX01 bodies v005 rows=%u",kja_fpfix_bodies::body_count);
    kja_fphuman::enabled=GetPrivateProfileIntW(L"kja",L"fp_human_overhand",1,ini)!=0;
    kja_fphuman::body_clip_route=GetPrivateProfileIntW(L"kja",L"fp_human_body_flourish",0,ini)!=0;
    kja_fphuman::heavy_flourish=GetPrivateProfileIntW(L"kja",L"flourish_heavy13k",1,ini)!=0;
    kja_fphuman::heavy_tipup=GetPrivateProfileIntW(L"kja",L"flourish_heavy13l",1,ini)!=0;
    log("HVYFLR13L config enabled=%d fp=fp_hvy13l tp=tp_hvy13l seconds=2.4 tip_deg=52 barrel_turns=2",int(kja_fphuman::heavy_tipup));
    log("HVYFLR13K config enabled=%d fp=fp_hvy_flr tp=tp_hvy_flr right=heavy left=empty seconds=1.8",int(kja_fphuman::heavy_flourish));
    log("FPHUMAN body_clip_route=%d requires=FPALL_body_clips private_admission=unchanged",int(kja_fphuman::body_clip_route));
    kja_fphuman::lower_fraction=std::clamp(int(GetPrivateProfileIntW(L"kja",L"fp_human_heavy_lower_percent",9,ini)),0,15)/100.0;
    log("FPHUMAN config v001 overhand=%d bodies=30 models=3 lower_percent=%.1f saved_rows=preserved source_only_native_review=pending",int(kja_fphuman::enabled),100*kja_fphuman::lower_fraction);
    kja_fpv01::hud.keep=GetPrivateProfileIntW(L"kja",L"first_person_hud",0,ini)!=0;
    // (c007 F3): FPV03 subset + LBL_MOULDING3 backdrop + TB_STEALTH; both keys 0 = fpv03_minimal_hud unchanged.
    kja_fpv01::hud.subset=hud04_configure(GetPrivateProfileIntW(L"kja",L"first_person_hud_backdrop",1,ini)!=0,
        GetPrivateProfileIntW(L"kja",L"first_person_hud_stealth",1,ini)!=0,log,hud06_info,fpv03_minimal_hud); // FP entry line reports fit=work_area
    kja_fpv01::hud.subset=fphud02_configure(ini,kja_fpv01::hud.subset); // Wraps the HUD04 subset ([kja] first_person_hud_party/menu/swap = 0 -> HUD04 unchanged)
    win01_configure(ini); // (c007 F3): only window_borderless=1 enables it
    hud06_configure(ini,kja_hud03_native::api.panel_extent); // (c008 A5): work-area fit + HUD03/FP viewport seam (key 0 = untouched)
    // [kja] first_person_hfov, default 90 (A/B 95/85 between runs; 0 = JA's own cg_fov).

    kja_fpv05::config.hfov_key=GetPrivateProfileIntW(L"kja",L"first_person_hfov",-1,ini);
    kja_fpv05::config.legacy_key=GetPrivateProfileIntW(L"kja",L"first_person_fov",-1,ini);
    kja_fpv05::config.two_sided=GetPrivateProfileIntW(L"kja",L"first_person_two_sided_arms",1,ini)!=0;
    fpv09_configure(ini);fp19b_configure(ini);
    fpv03_fov=kja_fpv05::config.hfov=kja_fpv05::hfov_setting(kja_fpv05::config.hfov_key,kja_fpv09::clamp_hfov_max(kja_fpv09::config.hfov_max)); // Max
    log("FPV05 config hfov=%.0f first_person_hfov=%d legacy_first_person_fov=%d(ignored) two_sided_arms=%d eye=JA cvars kja_fp_eye_forward_cm/kja_fp_eye_up_cm/kja_fp_eye_facing",
        double(fpv03_fov),kja_fpv05::config.hfov_key,kja_fpv05::config.legacy_key,int(kja_fpv05::config.two_sided));
    // (c008 A4, D3): [kja] first_person_stale_hold_ms, default 250 (max 250, the render path's own stale hold).
    // 0 restores the c007 behaviour (FPV01 off/on on every JA stale blip).
    fpv07.hold_ms=kja_fpv07::clamp_hold(GetPrivateProfileIntW(L"kja",L"first_person_stale_hold_ms",int(kja_fpv07::max_hold_ms),ini));
    log("FPV07 config hold_ms=%.0f first_person_stale_hold_ms (0 = c007 off/on on a JA stale blip)",fpv07.hold_ms);
    fpweap02_configure(ini);fpsuper01_configure(ini);duelfx02_configure(ini);
    droideye_configure(ini);
    fpvm01_configure(ini); // Compose real arm scene before existing optics/HUD
    kja_forcejka::configure(ini,log); // Completed native HUD, before visible overlay chain
    kja_mobfx::configure(ini,log); // [kja] mobility_fx*; chains after the FPVM01/DROIDEYE01 underlay installed just above
    kja_forcefx::logger=log;
    kja_forcefx::enabled=GetPrivateProfileIntW(L"kja",L"force_hand_fx",1,ini)!=0;
    kja_forcefx_native::owned_caster=forcefx01_owned_caster;
    const bool forcefx01_beam_route=kja_forcefx::enabled&&kja_forcefx_native::install();
    log("FORCEFX01 config enabled=%d hook=Cache_apply socket=handconjure default_hand=left native_cast=animated_hand head_beam_route=%d site=00672646",int(kja_forcefx::enabled),int(forcefx01_beam_route));
    kja_fpv01::hud.hidden=fpv04_hud_hidden; // fpv01_hud_hidden, except the full native HUD in a FP pause
    kja_fpv01::hud.requested=fpv01_boundary;
    fpcont01_configure(ini);
    holster326::enabled = GetPrivateProfileIntW(L"kja", L"holster326_trace", 0, ini) != 0;
    holster01_configure(ini); // [kja] holster01* (after DISM installed the CB01 cut entry points it wraps)
    fpv08_configure(ini); // [kja] fpv08_gui_in_fp (default 1; 0 = c009), fpv08_approach_m 1.5, fpv08_reach_m 1.0, fpv08_return_ms 2000
    // (c008 A2): the interact prompt draws first, then chains to fpv01_overlay (crosshair + Force selector).
    kja_int03_hud::api.view=[]{kja_int03_hud::View v;v.active=kja_target02::active;v.drawn=kja_target02::drawn;
        v.compact=kja_hud02::runtime.compact;v.fp=kja_fpv01::wants_hud();v.hud_target=kja_hud02::runtime.target.id;
        v.shown=kja_target02::shown;return v;};
    kja_int03_hud::enabled=GetPrivateProfileIntW(L"kja",L"interact_prompt",1,ini)!=0;
    kja_hud02::runtime.overlay=kja_int03_hud::chain([](uintptr_t mi,float dt){ fp327::timed(fp327::hud, [&]{ return fpv01_overlay(mi,dt); }); });
    // JKA-native bashing. [kja] door_bash_melee (1), door_bash_lease (1; 0 = refused.
    // reason=lease_off), door_bash_reach_dm (30), door_bash_cooldown_ms (700), door_bash_window_ms (6000), door_bash_round_ms
    // (3500). It needs INT04's waivers (kja_int04::cfg.bash, [kja] interact_bash); without them every contact is refused with
    // reason=waiver_off. Refused in combat unless the door is the selected target. The refusal text is drawn once per target
    // and reason on the INT03b prompt line, chained in front of the HUD02 overlay.
    kja_doorbash::report=log;
    kja_doorbash::cfg.enabled=GetPrivateProfileIntW(L"kja",L"door_bash_melee",1,ini)!=0;
    kja_doorbash::cfg.lease=GetPrivateProfileIntW(L"kja",L"door_bash_lease",1,ini)!=0;
    kja_doorbash::cfg.reach_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"door_bash_reach_dm",30,ini),10u,60u))/10.f;
    kja_doorbash::cfg.cooldown_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"door_bash_cooldown_ms",700,ini),0u,5000u);
    kja_doorbash::cfg.window_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"door_bash_window_ms",6000,ini),1000u,15000u);
    kja_doorbash::cfg.round_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"door_bash_round_ms",3500,ini),1000u,10000u);
    kja_doorbash::hud.text=[](const char* s,float,float,const float* rgb,float alpha,int gw,int gh){kja_int03_hud::notice(s,rgb,alpha,gw,gh);};
    kja_doorbash::hud.gui_size=[](int& w,int& h){return kja_int03_hud::native_gui_size(w,h);};
    kja_doorbash::hud.previous=kja_hud02::runtime.overlay;kja_hud02::runtime.overlay=kja_doorbash::overlay;
    // K2's native "Use Lightsaber" (CSWCDoor::OnSaberAction 0x87BAD0, id 0x407.
    // action 0x43 + animation 0x28BD) for a lit-saber swing on a door K2 lists it for. The holstered INT04 wheel already offers it
    // ("Click: Use Lightsaber"). [kja] saber_unlock_swing (1), saber_unlock_lease (1; 0 = swing refused, lease_off).
    // saber_unlock_fp_camera (1: in first person the hold is shown by the K2 camera, the c008 approach hand-off).
    // saber_unlock_reach_dm (30), saber_unlock_cooldown_ms (700), saber_unlock_result_ms (9000). Refusal text once per
    // target/reason, one line under DOORBASH01's. In combat only the selected door; a door K2 refused is not re-cut by swings.
    kja_saberunlock::report=log;
    kja_saberunlock::cfg.enabled=GetPrivateProfileIntW(L"kja",L"saber_unlock_swing",1,ini)!=0;
    kja_saberunlock::cfg.lease=GetPrivateProfileIntW(L"kja",L"saber_unlock_lease",1,ini)!=0;
    kja_saberunlock::cfg.fp_k2_camera=GetPrivateProfileIntW(L"kja",L"saber_unlock_fp_camera",1,ini)!=0;
    kja_saberunlock::cfg.reach_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"saber_unlock_reach_dm",30,ini),10u,60u))/10.f;
    kja_saberunlock::cfg.cooldown_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"saber_unlock_cooldown_ms",700,ini),0u,5000u);
    kja_saberunlock::cfg.result_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"saber_unlock_result_ms",9000,ini),3000u,15000u);
    kja_saberunlock::hud.text=kja_doorbash::hud.text;kja_saberunlock::hud.gui_size=kja_doorbash::hud.gui_size;
    kja_saberunlock::hud.previous=kja_hud02::runtime.overlay;kja_hud02::runtime.overlay=kja_saberunlock::overlay;
    log("SABERUNLOCK01 config v002 enabled=%d lease=%d fp_camera=%d reach=%.1fm cooldown_ms=%u result_ms=%u ring_allows=%d",
        int(kja_saberunlock::cfg.enabled),int(kja_saberunlock::cfg.lease),int(kja_saberunlock::cfg.fp_k2_camera),
        double(kja_saberunlock::cfg.reach_m),kja_saberunlock::cfg.cooldown_ms,kja_saberunlock::cfg.result_ms,
        int(kja_saberunlock::ring_allows(kja_int03::Kind::door)));
    log("DOORBASH01 config v002 enabled=%d lease=%d reach=%.1fm cooldown_ms=%u window_ms=%u round_ms=%u waivable=%d",int(kja_doorbash::cfg.enabled),
        int(kja_doorbash::cfg.lease),double(kja_doorbash::cfg.reach_m),kja_doorbash::cfg.cooldown_ms,kja_doorbash::cfg.window_ms,
        kja_doorbash::cfg.round_ms,int(kja_doorbash::gate_waivable));
    // Every bashable door/placeable within range whose K2 menu offers Bash
    // is published as an oriented hit box (model bounds) for JA's drawn-melee swing test; hits come back as DOORBASH01 contacts.
    // [kja] bash_proxy (1), bash_proxy_range_dm (60), bash_proxy_refresh_ms (250), bash_proxy_max (12, hard cap 16).
    // bash_proxy_min_height_dm (16: low containers reach 1.6 m; JKA slashes cross at ~1.2 m).
    kja_bash02::report=log;
    kja_bash02::cfg.enabled=GetPrivateProfileIntW(L"kja",L"bash_proxy",1,ini)!=0;
    kja_bash02::cfg.range_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"bash_proxy_range_dm",60,ini),20u,120u))/10.f;
    kja_bash02::cfg.refresh_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"bash_proxy_refresh_ms",250,ini),100u,2000u);
    kja_bash02::cfg.max_proxies=std::clamp(GetPrivateProfileIntW(L"kja",L"bash_proxy_max",12,ini),1u,unsigned(KJA_BASHPROXY_MAX));
    kja_bash02::cfg.min_height_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"bash_proxy_min_height_dm",16,ini),0u,20u))/10.f;
    log("BASH02 config enabled=%d range=%.1fm refresh_ms=%u max=%u min_height=%.1fm",int(kja_bash02::cfg.enabled),
        double(kja_bash02::cfg.range_m),kja_bash02::cfg.refresh_ms,kja_bash02::cap(kja_bash02::cfg),double(kja_bash02::cfg.min_height_m));
    cam03_configure(ini); // [kja] cam03, cam03_* keys; chains the 3P aim reticle into the HUD overlay
    talk56_configure(ini); // (#13): [kja] talk56_universal (1), talk56_entry_ms (8000)
    entryclk62_on=GetPrivateProfileIntW(L"kja",L"entryclk62",0,ini)!=0;
    log("ENTRYCLK62 v001 config on=%d",int(entryclk62_on));
    camstab13n_configure(ini); // [kja] camstab13n (1; 0 = 13n camera), camstab13n_* keys
    aim13n_configure(ini); // [kja] aim13n_* keys; chains the 3P crosshair into the HUD overlay, CURSOR01 fade rule
    // [kja] bash_threat_rule (0; "in combat" = K2 +0x520 AND a live CB01 hostile within bash_threat_dm), bash_threat_dm (100).
    // bash_click_hold (0; World-click window messages kept from K2 during holds/leases), door_bash_pause_clock (0; The
    // round budget counts scene-free time, no queue clear under a popup), door_bash_coalesce (0; same-target swings fold into the
    // pending bash), door_bash_coalesce_rounds.

    kja_bash03::report=log;
    kja_bash03::cfg.threat_rule=GetPrivateProfileIntW(L"kja",L"bash_threat_rule",0,ini)!=0;
    kja_bash03::cfg.threat_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"bash_threat_dm",100,ini),20u,400u))/10.f;
    kja_bash03::cfg.click_hold=GetPrivateProfileIntW(L"kja",L"bash_click_hold",0,ini)!=0;
    kja_bash03::cfg.pause_clock=GetPrivateProfileIntW(L"kja",L"door_bash_pause_clock",0,ini)!=0;
    kja_bash03::cfg.coalesce=GetPrivateProfileIntW(L"kja",L"door_bash_coalesce",0,ini)!=0;
    kja_bash03::cfg.coalesce_rounds=std::clamp(GetPrivateProfileIntW(L"kja",L"door_bash_coalesce_rounds",2,ini),0u,4u);
    log("BASH03 config v001 threat_rule=%d threat=%.1fm click_hold=%d pause_clock=%d coalesce=%d coalesce_rounds=%u",
        int(kja_bash03::cfg.threat_rule),double(kja_bash03::cfg.threat_m),int(kja_bash03::cfg.click_hold),int(kja_bash03::cfg.pause_clock),
        int(kja_bash03::cfg.coalesce),kja_bash03::cfg.coalesce_rounds);
    // [kja] bash_live
    // menu, INT04 hold and lease), bash_live_roll (0 = every touching swing hits through ResolveAttackRoll's forced-result branch.
    // 1 = K2's d20). The wheel's Bash (INT04) stays native either way.
    kja_bashlive::report=log;
    kja_bashlive::cfg.enabled=GetPrivateProfileIntW(L"kja",L"bash_live",0,ini)!=0;
    kja_bashlive::cfg.shot=GetPrivateProfileIntW(L"kja",L"shoot_bash_live",1,ini)!=0;
    kja_bashlive::cfg.roll=GetPrivateProfileIntW(L"kja",L"bash_live_roll",0,ini)!=0;
    log("BASHLIVE01 config v001 enabled=%d roll=%d reach=%.1fm cooldown_ms=%u (wheel Bash stays native)",int(kja_bashlive::cfg.enabled),
        int(kja_bashlive::cfg.roll),double(kja_doorbash::cfg.reach_m),kja_doorbash::cfg.cooldown_ms);
    kja_hud03_native::runtime.thread=GetCurrentThreadId();
    kja_hud03_native::runtime.report=hud03_log;
    kja_hud03_native::runtime.snapshot=hud03_snapshot;
    kja_hud03_native::runtime.read_icon=hud03_icon;
    kja_hud03_native::runtime.enabled=GetPrivateProfileIntW(L"kja",L"force_bar_native",1,ini)!=0;
    kja_hud03_native::runtime.gl=GetPrivateProfileIntW(L"kja",L"force_bar_gl",0,ini)!=0;
    kja_hud03_native::runtime.dump_donors=GetPrivateProfileIntW(L"kja",L"force_bar_donor_dump",0,ini)!=0; // Once per DLL lifetime
    kja_hud03_native::runtime.step_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"force_bar_slide_ms",150,ini),50u,500u);
    log("HUD03 force selector native=%d gl=%d slide_ms=%u",int(kja_hud03_native::runtime.enabled),int(kja_hud03_native::runtime.gl),
        unsigned(kja_hud03_native::runtime.step_ms));
    kja_wheel_text::fade_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"force_wheel_fade_ms",1200,ini),100u,5000u);
    kja_force_tiers_native::configure(ini,game_thread,hud03_log);
    kja_grip_native::configure(ini,game_thread,log);
    const bool repulse147_installed=kja_repulse147_native::install(game_thread,
        pin&&!std::strcmp(measured_exe_sha,EXPECTED_SHA),log);
    log("POWERSET147 native_repulse hook=%d",int(repulse147_installed));
    kja_forcepwr13::configure(ini,log);
    const bool slamheld242_ready=kja_slamheld_vm::install(game_thread,
        pin&&!std::strcmp(measured_exe_sha,EXPECTED_SHA),+[]() {
            return control.combat_mode==KJA_COMBAT_ACTION &&
                (gui03_enabled ? gui03_preference.live : control.requested);
        });
    if (slamheld242_ready) kja_slamheld_vm::fdLookup=kja_forcepwr13::destructair::lookup;
    log("SLAMHELD242 native mode/contact hook qualified=%d site=0067dc45",int(slamheld242_ready));
    classic_slam294::configure(ini,slamheld242_ready);
    kja_enemy::runtime.slam270b_enabled=slamheld242_ready&&GetPrivateProfileIntW(L"kja",L"slam270b_presentation",0,ini)!=0&&
        kja_slam294::configure(kja_enemy::runtime.slam270b_k1,ini,game_thread);
    const auto inheritance = kja_slam294::inheritance(kja_enemy::runtime.slam270b_enabled,
        [ini](const wchar_t* key, int fallback) { return GetPrivateProfileIntW(L"kja",key,fallback,ini); });
    kja_enemy::runtime.slam270b_action_inherited = inheritance.action;
    kja_enemy::runtime.slam270b_inherited = inheritance.classic;
    kja_grip_native::return_input=dominion_fresh_input;
    kja_grip_native::return_publish=dominion_fresh_publish;
    kja_grip_native::return_queue=&dominion_queue_sample;
    kja_grip_native::dominion_marker=kja_forcepwr13::offence01::dominion_marker;
    kja_grip_native::throw_knockdown=kja_cr02_bridge::op_red_effect; // CRUSH02/KNOCK: one native knockdown source
    kja_grip_native::verbose=GetPrivateProfileIntW(L"kja",L"grip_verbose",0,ini)!=0; // k2_hold skip lines
    kja_enemy::runtime.grip_defer_death=kja_grip_native::defer_death;
    kja_enemy::runtime.grip_transform_ok=kja_grip_native::transform_ok;
    kja_enemy::runtime.gripctrl_transform_required=kja_grip_native::gripctrl_transform_required;
    kja_enemy::runtime.gripctrl_pose=kja_grip_native::gripctrl_pose;
    kja_enemy::runtime.dominion_render_owner=kja_grip_native::dominion_render_owner;
    kja_enemy::runtime.dominion_lease_retire=kja_grip_native::dominion_lease_retire;
    kja_enemy::runtime.dominion_lease_offer=kja_grip_native::dominion_lease_offer;
    kja_enemy::runtime.dominion_lease_offered=kja_grip_native::dominion_lease_offered;
    kja_grip_native::dominion_lease_actor=kja_forcepwr13::offence01::live_actor;
    kja_enemy::runtime.gripctrl_native_hold02=scene_safe_grip_impact;
    kja_enemy::runtime.forcepwr_mask=kja_forcepwr13::mark;
    kja_enemy::runtime.pushdist_transport=kja_forcepwr13::pushdist_transport;
    kja_enemy::runtime.calo_busy=kja_calo_host::busy;
    // The K2 effect word of a contacted creature for CB01 (stunblock_STUNBLOCK13O_v001.h).
    static_assert(kja_stunblock13o::Knockdown==uint32_t(KJA_NPC_E_KNOCKDOWN)&&kja_stunblock13o::Helpless==uint32_t(KJA_NPC_E_HELPLESS)&&
        kja_stunblock13o::Feared==uint32_t(KJA_NPC_E_FEARED)&&kja_stunblock13o::Choked==uint32_t(KJA_NPC_E_CHOKED_STUN01)&&
        kja_stunblock13o::Whirl==kja_forcepwr13_wire::Whirl,"STUNBLOCK13O: NPC effect word bits");
    kja_stunblock13o::configure(ini,log);
    vibrosfx13r::configure(ini);
    kja_stunblock13o::effects_of=[](uint32_t id)->uint32_t{ // owned slot: the word JA acts on; anyone else: the same native detector
        auto& rt=kja_enemy::runtime;
        if(rt.faulted||kja_enemy_native::faulted||GetCurrentThreadId()!=rt.thread)return 0u;
        const int i=rt.live()?rt.owner.find_owning(id):-1;
        if(i>=0)return rt.slot[i].effects.mask;
        const uintptr_t c=kja_enemy_native::creature(id);return c?rt.read_effects(c):0u;};
    kja_crush_native::ground_choke=GetPrivateProfileIntW(L"kja",L"force_choke_ground",1,ini)!=0;
    log("CRUSH02 ground force_choke_ground=%d clip=choke source=loaded_model receipt=ordinary_controller",int(kja_crush_native::ground_choke));
    kja_crush_native::configure_air(ini,log);
    kja_enemy::runtime.crush_prepare=kja_crush_native::prepare;
    kja_enemy::runtime.crush_stop=kja_crush_native::stop;
    kja_enemy::runtime.crush_forget=kja_crush_native::forget;
    kja_npc_pose::crush_mix=kja_crush_native::mix;
    kja_pose::crush_player357=kja_crush_native::player_weight357;
    kja_npc_pose::crush_committed=kja_crush_native::committed;
    // FORCETIER01's native-resource icons share HUD03's ACTION0 donor check; when that refuses
    // (live: donor1 parent!=0) the bar drew empty frames. Default to the extracted K2 icon files; opt in with force_bar_native_icons=1.
    if(GetPrivateProfileIntW(L"kja",L"force_bar_native_icons",0,ini)!=0)kja_wheel_text::draw_native_icons=kja_force_gl_icons::draw;
    kja_heal01::self_actions=GetPrivateProfileIntW(L"kja",L"force_self_actions",1,ini)!=0;
    kja_heal01::enabled=GetPrivateProfileIntW(L"kja",L"force_self_audit",1,ini)!=0;
    kja_heal01::flame_player=[](uint32_t id){return id&&id!=kja_heal01::none&&id==polled_equipment.player_id;};
    const bool heal01_hooks=!kja_heal01::enabled||kja_heal01::install(game_thread);
    if (GetPrivateProfileIntW(L"kja", L"judgment294_trace", 0, ini) == 1) {
        const bool ready = pin && !std::strcmp(measured_exe_sha, EXPECTED_SHA) &&
            kja_heal01::enabled && heal01_hooks && forcefx01_beam_route && kja_judgment294::world_pin_matches();
        if (ready) {
            kja_judgment294::report = log;
            kja_judgment294::trace_thread = game_thread;
            kja_heal01::impact_observer = kja_judgment294::begin;
            kja_forcefx_native::beam_observer = kja_judgment294::constructed;
            kja_judgment294::enabled = true;
        }
        log("JUDGMENT294 config ready=%d impact_hook=%d beam_hook=%d", int(ready),
            int(kja_heal01::enabled && heal01_hooks), int(forcefx01_beam_route));
    }
    if(GetPrivateProfileIntW(L"kja",L"ajunta308_observe",1,ini)==1) {
        const bool ready=pin && !std::strcmp(measured_exe_sha,EXPECTED_SHA) && slamheld242_ready &&
            kja_heal01::enabled && heal01_hooks;
        if(ready) {
            kja_heal01::aj308Cost=aj308_observe::cost;
            kja_heal01::aj308Enter=aj308_observe::enter;
            kja_heal01::aj308Finish=aj308_observe::finish;
            kja_slamheld_vm::aj308Query=aj308_observe::query;
            aj308_sink::requested=true;
        }
        log("AJ328 config enabled=%d caster_route=CB01",int(ready));
    }
    log("HEAL01 config source_v001 self_actions=%d audit=%d hooks=%d effect_owner=K2 pose_observer=independent",
        int(kja_heal01::self_actions),int(kja_heal01::enabled),int(heal01_hooks));
    kja_force02::ignore_armor=GetPrivateProfileIntW(L"kja",L"force_ignore_armor",1,ini)!=0;
    kja_force02::fallback_range=float(std::clamp(int(GetPrivateProfileIntW(L"kja",L"force_range_fallback_m",15,ini)),2,60));
    {wcsncpy_s(kja_wheel_text::icon_dir,ini,_TRUNCATE);wchar_t* slash=wcsrchr(kja_wheel_text::icon_dir,L'\\');if(slash){slash[1]=0;wcscat_s(kja_wheel_text::icon_dir,L"kja_force_icons\\");}else kja_wheel_text::icon_dir[0]=0;}
    kja_wheel_text::stems=kja_force02::icon_stems;kja_wheel_text::report=hud03_log; // Droid keys -> r_<native icon>.rgba
    kja_target02::range_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"target_hold_range_dm",400,ini),10u,400u))/10.f;
    kja_target02::hold_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"target_aim_hold_ms",600,ini),0u,2000u); // 0 = c006 behaviour
    // INT03 (c008 A1): holstered interaction. Defaults are the C008_PLAN values; only interact_approach=k2 exists in c008.
    kja_int03::report=log;
    kja_int03::cfg.cone_deg=float(std::clamp(GetPrivateProfileIntW(L"kja",L"interact_cone_deg",20,ini),5u,45u));
    kja_int03::cfg.facing_deg=float(std::clamp(GetPrivateProfileIntW(L"kja",L"interact_facing_deg",30,ini),0u,60u));
    kja_int03::cfg.range_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"interact_range_dm",100,ini),20u,200u))/10.f;
    kja_int03::cfg.approach_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"interact_approach_max_dm",40,ini),10u,100u))/10.f;
    kja_int03::cfg.manual_release_deg=float(std::clamp(GetPrivateProfileIntW(L"kja",L"interact_manual_release_deg",35,ini),10u,90u));
    kja_int03::cfg.timeout_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"interact_timeout_ms",10000,ini),2000u,30000u);
    {wchar_t approach[16]{};GetPrivateProfileStringW(L"kja",L"interact_approach",L"k2",approach,16,ini);
     if(_wcsicmp(approach,L"k2"))log("INT03 interact_approach=%ls is not available in c008 (INT03c is wave C); using k2",approach);}
    log("INT03 config approach=k2 cap=%.1fm cone=%.0fdeg facing=%.0fdeg range=%.1fm manual_release=%.0fdeg timeout_ms=%u prompt=%d",
        double(kja_int03::cfg.approach_m),double(kja_int03::cfg.cone_deg),double(kja_int03::cfg.facing_deg),double(kja_int03::cfg.range_m),
        double(kja_int03::cfg.manual_release_deg),kja_int03::cfg.timeout_ms,int(kja_int03_hud::enabled));
    // INT04 (c009 r15 items 6-10): lease hand-off (no JA pause, no LIVEDROP), drained/stall hold, the wheel action selector
    // with its prompt in 3P and FP, exact native dispatch (Open/Use/Talk, Security, tools, Bash with the plasma torch, items).
    // never a forced resume over JA "not clear" (0x10), third-person yaw fast-accept, K2-side retreat, stuck heal.
    kja_int04::report=log;
    kja_int04_flow::cfg.selector=GetPrivateProfileIntW(L"kja",L"interact_selector",1,ini)!=0;
    kja_int04_flow::cfg.lease=GetPrivateProfileIntW(L"kja",L"interact_lease",1,ini)!=0;
    kja_lootlive61::cfg.enabled=GetPrivateProfileIntW(L"kja",L"lootlive61",0,ini)!=0; // Ini row [kja] lootlive61=1 turns it on
    kja_int04_flow::cfg.hold.timeout_ms=kja_int03::cfg.timeout_ms;
    kja_int04_flow::cfg.hold.stall_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"interact_stall_ms",3000,ini),0u,30000u);
    kja_int04::cfg.wheel=GetPrivateProfileIntW(L"kja",L"interact_wheel",1,ini)!=0;
    kja_int04::cfg.invert=GetPrivateProfileIntW(L"kja",L"interact_wheel_invert",0,ini)!=0;
    kja_int04::cfg.traps=GetPrivateProfileIntW(L"kja",L"interact_traps",1,ini)!=0; kja_int04::cfg.keydoor_open_first=GetPrivateProfileIntW(L"kja",L"interact_keydoor_open_first",1,ini)!=0;
    kja_int04::cfg.bash=GetPrivateProfileIntW(L"kja",L"interact_bash",1,ini)!=0; // both waivers are wired below
    kja_int04_hud::enabled=GetPrivateProfileIntW(L"kja",L"interact_prompt_actions",1,ini)!=0;
    kja_int04_hud::shown=[]{return kja_target02::shown.id;};kja_int04_hud::first_person=[]{return kja_fpv01::wants_hud();};
    kja_int04_hud::install(); // chained in front of the INT03b text drawer (gl_text)
    control.policy.refuse_unsafe=GetPrivateProfileIntW(L"kja",L"resume_refuse_unsafe",1,ini)!=0;
    control.policy.yaw_frames=std::clamp(GetPrivateProfileIntW(L"kja",L"resume_yaw_frames",3,ini),0u,120u);
    control.policy.retreat_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"resume_retreat_ms",250,ini),50u,5000u);
    int04_retreat_cfg.enabled=GetPrivateProfileIntW(L"kja",L"resume_retreat",1,ini)!=0;
    kja_int04_retreat::api.visible=[](const float* p){handoff_visible(kja_vec3{p[0],p[1],p[2]});};
    int04_stuck_cfg.enabled=GetPrivateProfileIntW(L"kja",L"interact_unstick",1,ini)!=0;
    int04_stuck_cfg.window_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"unstick_ms",600,ini),200u,5000u);
    int04_stuck_cfg.cooldown_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"unstick_cooldown_ms",3000,ini),500u,60000u);
    int04_stuck_cfg.handback_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"unstick_handback_ms",10000,ini),0u,600000u);
    int04_stuck_cfg.toggle=GetPrivateProfileIntW(L"kja",L"unstick_toggle",1,ini)!=0;
    int04_stuck_cfg.toggle_spread_rad=float(std::clamp(GetPrivateProfileIntW(L"kja",L"unstick_toggle_deg",60,ini),0u,180u))*.017453293f;
    int04_stuck_cfg.check_ms=std::max(int04_stuck_cfg.cooldown_ms,2*int04_stuck_cfg.window_ms+500u);
    log("INT04 config selector=%d lease=%d wheel=%d invert=%d bash=%d traps=%d prompt_actions=%d stall_ms=%u refuse_unsafe=%d "
        "yaw_frames=%u retreat=%d retreat_ms=%u unstick=%d unstick_ms=%u cooldown_ms=%u handback_ms=%u toggle=%d toggle_deg=%.0f",
        int(kja_int04_flow::cfg.selector),int(kja_int04_flow::cfg.lease),int(kja_int04::cfg.wheel),int(kja_int04::cfg.invert),
        int(kja_int04::cfg.bash),int(kja_int04::cfg.traps),int(kja_int04_hud::enabled),kja_int04_flow::cfg.hold.stall_ms,
        int(control.policy.refuse_unsafe),control.policy.yaw_frames,int(int04_retreat_cfg.enabled),control.policy.retreat_ms,
        int(int04_stuck_cfg.enabled),int04_stuck_cfg.window_ms,int04_stuck_cfg.cooldown_ms,int04_stuck_cfg.handback_ms,
        int(int04_stuck_cfg.toggle),double(int04_stuck_cfg.toggle_spread_rad)*57.29578);
    // R interact key in Live (holstered + drawn, never an
    // attack), the native placeable rescue (OpenInventory + K2's own used event 0x19) on an in-reach stall, the KOTOR-mode
    // observer, hex op labels, the hold trace and GUI edges.
    kja_interact01::report=log;kja_interact01::game_thread=game_thread;kja_int04_flow::shown_target=[]{return kja_target02::shown.id;};
    kja_lootlive61::report=log;kja_lootlive61::config_line();
    {auto& c=kja_interact01::cfg;
     c.enabled=GetPrivateProfileIntW(L"kja",L"interact01",1,ini)!=0;
     c.key_drawn=GetPrivateProfileIntW(L"kja",L"interact_key_drawn",1,ini)!=0;
     c.key_combat=GetPrivateProfileIntW(L"kja",L"interact_key_combat",0,ini)!=0;
     c.rescue=GetPrivateProfileIntW(L"kja",L"interact_rescue",1,ini)!=0;
     c.rescue_ms=kja_interact01::rescue_ms_for(GetPrivateProfileIntW(L"kja",L"interact_rescue_ms",1500,ini),kja_int04_flow::cfg.hold.stall_ms);
     c.pending_ms=kja_interact01::pending_ms_for(GetPrivateProfileIntW(L"kja",L"interact_rescue_pending_ms",2750,ini),c.rescue_ms,
                                                 kja_int04_flow::cfg.hold.stall_ms); // K2's own open pending (+0x4A8)
     c.reach_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"interact_rescue_reach_dm",25,ini),10u,30u))/10.f;
     c.dz_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"interact_rescue_dz_dm",12,ini),5u,20u))/10.f;
     c.settle_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"interact_rescue_settle_ms",750,ini),0u,3000u);
     c.cooldown_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"interact_rescue_cooldown_ms",1500,ini),0u,60000u);
     c.rescue_kotor=GetPrivateProfileIntW(L"kja",L"interact_rescue_kotor",1,ini)!=0;
     c.observe=GetPrivateProfileIntW(L"kja",L"interact_kotor_observe",1,ini)!=0;
     c.trace=GetPrivateProfileIntW(L"kja",L"interact_trace",1,ini)!=0;
     if(!c.enabled){c=kja_interact01::Config{};c.enabled=false;c.key_drawn=c.rescue=c.rescue_kotor=c.observe=c.trace=false;}
     kja_int03::collect_ops=c.enabled;kja_int04::prompt_prefix=c.enabled?bind55::prompt_prefix:"Click"; /* Follows the bound interact key */kja_int03_hud::key_hint=c.enabled;
     if(c.enabled&&c.key_drawn)kja_int03_hud::api.drawn_text=[]()->const char*{return kja_interact01::drawn_text(GetTickCount64());};
     const bool sig_ok=c.enabled&&kja_interact01::check_signatures(kja_throw_trace::enabled);
     if(c.enabled&&!sig_ok)log("INTERACT01 seam disabled why=sig:%08x (rescue off; native dispatch unaffected)",unsigned(kja_interact01::sig.bad));
     log("INTERACT01 config v003 enabled=%d drawn=%d combat=%d rescue=%d ms=%u pending_ms=%u reach_dm=%d dz_dm=%d settle_ms=%u "
        "cooldown_ms=%u kotor=%d observe=%d trace=%d sig=%s throw_trace_detour=%d",int(c.enabled),int(c.key_drawn),int(c.key_combat),
        int(c.rescue),c.rescue_ms,c.pending_ms,int(c.reach_m*10.f+.5f),int(c.dz_m*10.f+.5f),c.settle_ms,c.cooldown_ms,
        int(c.rescue_kotor),int(c.observe),int(c.trace),sig_ok?"ok":c.enabled?"mismatch":"off",int(kja_throw_trace::enabled));}
    debug_form_vk=GetPrivateProfileIntW(L"kja",L"debug_form_vk",0,ini);if(debug_form_vk>254)debug_form_vk=0;
    kja_freeze02_bridge::config(ini); // [kja] freeze02 + freeze02_* keys
    // flourish_ignite=0 keeps the
    // blade in the JA state during K2's flourish; flourish_in_ms / flourish_out_ms / flourish_ms (K2's g?w1 lasts 1.5 s).
    flourish_cfg.enabled=GetPrivateProfileIntW(L"kja",L"flourish",1,ini)!=0;
    flourish_cfg.running=GetPrivateProfileIntW(L"kja",L"flourish_run",1,ini)!=0;
    flourish_cfg.ignite=GetPrivateProfileIntW(L"kja",L"flourish_ignite",1,ini)!=0;
    flourish_cfg.in_s=std::clamp(int(GetPrivateProfileIntW(L"kja",L"flourish_in_ms",200,ini)),20,1000)/1000.0;
    flourish_cfg.out_s=std::clamp(int(GetPrivateProfileIntW(L"kja",L"flourish_out_ms",250,ini)),20,1000)/1000.0;
    flourish_cfg.length_s=std::clamp(int(GetPrivateProfileIntW(L"kja",L"flourish_ms",1500,ini)),500,5000)/1000.0;
    // flourish_custom:
    // 0 = stock g?w1 row, 1 = the custom patch's *_upper clip over K2's ready base (default; the look approved in KOTOR
    // mode), 2 = full-body kpm_*. flourish_ms now caps only the stock row; a custom clip holds to its own end, capped by
    // flourish_max_ms (alternate = 6.0 s).
    flourish_cfg.custom=std::clamp(int(GetPrivateProfileIntW(L"kja",L"flourish_custom",1,ini)),0,2);
    flourish_cfg.custom_alt=GetPrivateProfileIntW(L"kja",L"flourish_custom_alt",1,ini)!=0;
    flourish_cfg.custom_audio=GetPrivateProfileIntW(L"kja",L"flourish_custom_audio",1,ini)!=0;
    flourish_cfg.fp_block_stock=GetPrivateProfileIntW(L"kja",L"flourish_fp_block_third_person",1,ini)!=0;
    log("CLAUDEFIX12R config v001 mesh_verts_cap=49152 mesh_tris_cap=32768 flourish_fp_block_third_person=%d",flourish_cfg.fp_block_stock?1:0);
    log("CLAUDEFIX12S config v001 viewmodel_arm_supermodel=NULL arms=5 console_quarantine_timeout_ms=1500");
    flourish_cfg.max_s=std::clamp(int(GetPrivateProfileIntW(L"kja",L"flourish_max_ms",8000,ini)),1500,10000)/1000.0;
    gob_yaw_measured=GetPrivateProfileIntW(L"kja",L"gob_yaw_measured",0,ini)!=0;
    const bool qa_script_hotkeys=GetPrivateProfileIntW(L"kja",L"qa_script_hotkeys",0,ini)==1;
    for(int k=0;k<2;++k){debug_script_vk[k]=!qa_script_hotkeys?0:GetPrivateProfileIntW(L"kja",k?L"debug_script2_vk":L"debug_script_vk",0,ini);if(debug_script_vk[k]>254)debug_script_vk[k]=0;
        wchar_t w[17]{};GetPrivateProfileStringW(L"kja",k?L"debug_script2":L"debug_script",L"",w,17,ini);
        for(int c=0;c<16&&w[c];++c)debug_script[k][c]=(w[c]<128)?char(w[c]):'_';}
    testkit_vk=GetPrivateProfileIntW(L"kja",L"testkit_vk",0,ini); // TEST ONLY, default off
    if(testkit_vk>254||testkit_vk==VK_ESCAPE)testkit_vk=0; // (L10): toggle/pause are checked after INPUT01 resolved them
    if(testkit_vk){testkit_kit=kja_testkit::default_kit();testkit_hide=GetPrivateProfileIntW(L"kja",L"testkit_hide_message",0,ini)!=0;
        wchar_t w[512]{};GetPrivateProfileStringW(L"kja",L"testkit_items",L"",w,512,ini);
        if(w[0]){char a[512]{};for(int c=0;c<511&&w[c];++c)a[c]=(w[c]<128)?char(w[c]):'?';
            kja_testkit::Kit k{};std::string error;
            if(kja_testkit::parse(a,k,error))testkit_kit=k;else log("TESTKIT01 testkit_items rejected (%s); default kit kept",error.c_str());}}
    const bool ja_attack_gate=GetPrivateProfileIntW(L"kja",L"attack_gate",1,ini)!=0;
    if(ja_attack_gate||self_attack_installed){
        if(ja_attack_gate)kja_attack_gate::refuse=refuse_player_attack;
        if(!kja_attack_gate::install(0x568540))log("v004v attack gate rejected (site bytes differ); K2 may queue player rounds");
    }
    if(self_attack_installed)log("K1SELFATK01 queue guard=%d run_actions guard=%d",int(kja_attack_gate::original!=nullptr),int(!classic_fault));
    kja_blade13k::configure(false,game_thread,blade13k_player_part,[](const char* line){log("%s",line);}); // retired slab-producing model pass
    kja_blade13l::fill_any=GetPrivateProfileIntW(L"kja",L"blade13m_fill_any",1,ini)!=0; // (13m): 0 = the 13l zero-area-only rule
    kja_blade13l::configure(GetPrivateProfileIntW(L"kja",L"blade13l_steady_core",1,ini)!=0,game_thread,
        blade13k_player_part,[](const char* line){log("%s",line);});
    if(GetPrivateProfileIntW(L"kja",L"saber_gate",1,ini)){kja_saber_gate::owned_state=saber_owned;
        if(!kja_saber_gate::install(0x7fe6c0))log("v004u saber gate rejected (site bytes differ); K2 may re-ignite the blade");}
    if(combat_stream.enabled&&combat_stream.native_damage){
        kja_cb_gate::suppress=suppress_player_round;
        if(!kja_cb_gate::install(0x6e0b10)){combat_stream.native_damage=false;combat_stream.faulted=true;
            log("CB01 native round gate rejected; combat disabled");}
    }
    kja_surface357::note=&log;
    log("SURFACE357 guard installed=%d site=00455860",int(kja_surface357::install()));
    kja_camfollow364::note=&log;
    log("CAMFOLLOW364 guard installed=%d site=007ED450",int(kja_camfollow364::install()));
    kja_appear::configure(ini,directory,game_thread,&log);
    kja_enemy::runtime.configure(ini,directory,game_thread,&log);
    kja_enemy::runtime.scene_admit=scene_safe_admit_npc;
    kja_enemy::runtime.suppression_scope02=[](){
        return control.requested&&control.active&&output.player_owner==KJA_OWNER_JA&&
            control.combat_mode==KJA_COMBAT_ACTION&&!module_rt.held()&&scene_safe_guard.decision.allows()&&
            host.foreground&&kja_script::reason(kja_script::read(),host.player_valid)==KJA_SCRIPT_NONE;
    };
    kja_eai05_k2::rt.cue_sound=[](const char* name,kja_vec3 pos)->bool{return kja_vfx_native::sound(name,pos);};
    kja_lethality_native::melee_default(ini,kja_eai05::enemy03_contact_rolls(),log,kja_eai05_k2::rt.enabled);
    kja_enemy::runtime.trig01_move=trig01_npc; // Owned-NPC commits run K2's subarea update first ([kja] native_triggers_npcs)
    // (R16 item 9): [kja] npc_takeover_ready=1 lets ENEMY01/02/03/DROID01 own NPCs in every MODRT01-READY/ENGAGED
    // module besides npc_takeover_modules (plcaa); [kja] enemy_tactics names the dynamic ranged-tactics table. Defaults 0/empty.
    kja_enemyai04::configure(ini,directory,&log);
    if(kja_enemyai04::settings.takeover_ready)kja_enemy::runtime.module_ready=[](const char* m){
        return kja_enemyai04::gate(module_rt.enabled,module_rt.phase==kja_modrt::Phase::ready,module_rt.module,m);};
    vfx01.npc_source=[](uint32_t id,uint32_t epoch,kja_loadout& load,uintptr_t& cc){return kja_enemy::runtime.visual_source(id,epoch,load,cc);}; // ([kja] npc_takeover, default 0)
    if(kja_enemy::runtime.enabled){
        auto& enemy=kja_enemy::runtime;
        enemy.update_dependents=update_dependents;enemy.collect=collect_attachments;enemy.saber_fix=saber_ring_fix;enemy.gob_match=gob_match;
        const bool cb_ready=combat_stream.enabled&&combat_stream.native_damage&&!combat_stream.faulted&&kja_cb_gate::original;
        if(enemy.install(cb_ready,kja_attack_gate::original!=nullptr,GetPrivateProfileIntW(L"kja",L"pose",0,ini)!=0,
            kja_enemy::hook_cast_refuse,kja_enemy::hook_endround_owned,kja_enemy::hook_item_owned)){
            kja_attack_gate::refuse=refuse_attack_ENEMY01;kja_cb_gate::suppress=suppress_round_ENEMY01;
            kja_endround_guard::replace=kja_enemy::hook_endround_duel; // (patch_duel55_v003): only consulted for owned creatures
            kja_cb_gate::observed=[](uintptr_t c,uintptr_t){kja_enemy::runtime.native09_observe(c);};kja_enemy::wire_cb01();
        }
    }
    // Duel session (Min1HP guard, floors -> JA stand-down), K2 forfeit
    // rules on the JKA-mode paths (CB01 weapon contacts, bridge-originated casts through L3, FP02 ranks). Inert unless an
    // echani_duel profile is owned or K2 posts SetForfeitConditions. Lines: "ECHANI01 config|seams|forfeit|duel|yield|veto|cast".
    kja_melee_native::configure(directory);
    kja_cr02_bridge::layer.ride13j=GetPrivateProfileIntW(L"kja",L"ride13j",1,ini)!=0;
    log("RIDE13J native config v001 enabled=%d shake_receipt=current_hostile_untamed",int(kja_cr02_bridge::layer.ride13j));
    kja_cr02_bridge::tamefeel=GetPrivateProfileIntW(L"kja",L"creature_tamefeel",0,ini)!=0;
    kja_cr02_bridge::klor01=GetPrivateProfileIntW(L"kja",L"creature_klor01",0,ini)!=0;
    log("KLOR01 config source_v001 enabled=%d cohort=4 attacks=turns damage=k2_d20",int(kja_cr02_bridge::klor01));
    kja_cr02_bridge::sound01=GetPrivateProfileIntW(L"kja",L"creature_sound01",0,ini)!=0;
    log("CRSOUND01 config source_v001 requested=%d source_only state_edges=1 hit=k2_verdict",int(kja_cr02_bridge::sound01));
    kja_enemy::testfix12l_diagnostics=GetPrivateProfileIntW(L"kja",L"testfix12l_diagnostics",1,ini)!=0;
    kja_cr02_bridge::layer.testfix12l_logs=kja_enemy::testfix12l_diagnostics;
    kja_cr02_bridge::epochkeep01=GetPrivateProfileIntW(L"kja",L"epochkeep01",1,ini)!=0;
    log("EPOCHKEEP01 config source_v001 enabled=%d default=1 creature_lifetime=scope pause=owned_run ground=once",int(kja_cr02_bridge::epochkeep01));
    combat_stream.testfix12l_diagnostics=kja_enemy::testfix12l_diagnostics;
    log("TESTFIX12L config source_v001 diagnostics=%d default=1 damage_changes=0",int(kja_enemy::testfix12l_diagnostics));
    kja_cr02_bridge::layer.rancor_commit_window=GetPrivateProfileIntW(L"kja",L"rancor_commit_window",1,ini)!=0;
    log("RANCORSCOOP config source_v001 rancor_commit_window=%d default=1 close=native_walk contact=measured_hand epoch=monotonic_ring",int(kja_cr02_bridge::layer.rancor_commit_window));
    kja_cr02_bridge::r2::playfix12v_rancor=GetPrivateProfileIntW(L"kja",L"playfix12v_rancor",1,ini)!=0;
    log("PLAYFIX12V rancor native config v001 enabled=%d close_m=5.5..7.5 facing_deg=20 capture_chance=1 contact=live_hand damage=k2_d20",int(kja_cr02_bridge::r2::playfix12v_rancor));
    kja_cr02_bridge::r2::carry12q_on=GetPrivateProfileIntW(L"kja",L"rancor_hold_carry",1,ini)!=0;
    log("CLAUDEFIX12Q config v001 rancor_hold_carry=%d default=1 speed_mps=12 step_cap_m=0.25 (a held victim is carried to the hand; a clip start no longer drops the grab)",int(kja_cr02_bridge::r2::carry12q_on));
    kja_cr02_bridge::r2::oberon_on=GetPrivateProfileIntW(L"kja",L"oberon_grab",1,ini)!=0;
    kja_cr02_bridge::layer.oberon_grab=kja_cr02_bridge::r2::oberon_on;
    kja_cr02_bridge::layer.oberon_tracking=GetPrivateProfileIntW(L"kja",L"oberon_tracking",1,ini)!=0;
    kja_cr02_bridge::r2::slice_on=GetPrivateProfileIntW(L"kja",L"creature_hand_cut",1,ini)!=0;
    kja_cr02_bridge::r2::sync_on=GetPrivateProfileIntW(L"kja",L"oberon_sync_log",1,ini)!=0;
    log("OBERONGRAB config v001 grab=%d hand_cut=%d tracking=%d sync=%d threshold_hp=20 legacy_rancor=preserved",int(kja_cr02_bridge::r2::oberon_on),int(kja_cr02_bridge::r2::slice_on),int(kja_cr02_bridge::layer.oberon_tracking),int(kja_cr02_bridge::r2::sync_on));
    combat_stream.held_saber=kja_cr02_bridge::r2::held_saber;
    combat_stream.held_saber_result=kja_cr02_bridge::r2::slice;
    { // One K2 burst at the contact of a stamped creature top-stab, chained after the slice observer above.

        const bool ts13_burst=GetPrivateProfileIntW(L"kja",L"topstab13m_burst",1,ini)!=0;const UINT ts13_vfx=GetPrivateProfileIntW(L"kja",L"topstab13m_burst_vfx",4003,ini);
        kja_ts13_native::install(combat_stream.held_saber_result,ts13_burst,ts13_vfx,&log);
        log("TOPSTAB13N bridge config v001 burst=%d burst_vfx=%u observer=chained_after_rancor02_slice result=automatic_hit critical=off",int(ts13_burst),unsigned(ts13_vfx));
    }
    kja_cr02_bridge::r2::requested=GetPrivateProfileIntW(L"kja",L"creature_rancor_grab",1,ini)!=0;
    log("RANCOR02 switch creature_rancor_grab=%d source_v001",int(kja_cr02_bridge::r2::requested));
    kja_cr02_bridge::rancor01=GetPrivateProfileIntW(L"kja",L"creature_rancor01",0,ini)!=0;
    const UINT r1_ride=GetPrivateProfileIntW(L"kja",L"creature_rider_ms",6000,ini);
    kja_cr02_bridge::rider_ms=kja_cr02_bridge::rancor01?std::max(1000u,std::min(60000u,r1_ride)):0u;
    log("RANCOR01 config source_v001 enabled=%d rider_ms=%u damage=k2_d20 pressure=table choke=owned_clip",
        int(kja_cr02_bridge::rancor01),unsigned(kja_cr02_bridge::rider_ms));
    kja_cr02_bridge::configure(ini,directory,&log); // (H-K2-5): [kja] creature02=<rows file>; absent = off
    kja_cr02_bridge::layer.borhek_gp1110=GetPrivateProfileIntW(L"kja",L"borhek_gp1110",1,ini)!=0;
    kja_hud02::runtime.borhek_target=[](uint32_t id){
        const auto& l=kja_cr02_bridge::layer;const int i=l.slot_of(id);
        return l.borhek_gp1110&&i>=0&&l.s[i].cr>=0&&l.T.cr[size_t(l.s[i].cr)].profile==KJA_CR_P_BORHEK&&l.T.cr[size_t(l.s[i].cr)].borhek_gp1110;
    };
    log("BORHEK_GP1110 config v001 presentation=%d rows=gp1110(default1) death=cdie_final_hold heavy=d20_then_native_knock bar=native_and_compact",int(kja_cr02_bridge::layer.borhek_gp1110));
    kja_melee::veto=kja_melee_native::veto;kja_melee::after_hit=mdmove13s1_bridge::after;
    kja_echani_native::runtime.configure(ini,game_thread,&log);
    if(kja_echani_native::runtime.cfg.enabled){
        auto& echani=kja_echani_native::runtime;
        echani.load_profile(directory); // appends [profile.echani_duel] (kja_echani.ini or built-in) to the ENEMY01 table
        echani.show=[](const char* text){_snprintf_s(kja_doorbash::banner.text,sizeof kja_doorbash::banner.text,_TRUNCATE,"%s",text);
            kja_doorbash::banner.until=GetTickCount64()+kja_doorbash::cfg.show_ms;};
        kja_enemy::runtime.grant_filter=kja_melee_native::grant;
        kja_cb_native::enemy.duel_veto=kja_echani_native::hook_veto;
        force_gate.lockout=kja_echani_native::hook_fp02_lockout;
        if(kja_cast_gate::installed()){echani.inner_cast=kja_cast_gate::refuse;kja_cast_gate::refuse=kja_echani_native::hook_cast;echani.cast_lock_ready=true;}
        log("ECHANI01 seams grant_filter=1 cb01_veto=1 fp02_lockout=1 l3_cast_lock=%d (L3 needs npc_takeover=1)",int(echani.cast_lock_ready));
    }
    kja_eai06::configure(ini,directory,&log); // ENEMYAI06 source-only defaults; no K2 rule changes
    kja_e08b_native::configure(ini,directory,&log);
    kja_scaleall::configure(ini,&log);
    kja_sion13q_native::configure(ini,&log); // [kja] scaleall01 (default 1), after the ENEMYAI08B boss inventory
    kja_lethality_min1::install(log); // [kja] lethality_min1hp_guard (preset native/intense = 2), CB01 after_in_hit seam
    // INT04: the Bash waiver on both KJA combat gates, around whichever predicates were installed above.
    kja_attack_gate::waive=int04_attack_waive;
    if(kja_cb_gate::suppress&&kja_cb_gate::suppress!=int04_round_gate){int04_round_inner=kja_cb_gate::suppress;kja_cb_gate::suppress=int04_round_gate;}
    native_enabled=GetPrivateProfileIntW(L"kja",L"native",1,ini)!=0;
    if (native_enabled) log("SMALLFIX349 native body material lookup=%s",
        body_sound349::install(pin && !strcmp(measured_exe_sha,EXPECTED_SHA)) ? "ready" : "refused");
    const bool intfix01_requested=GetPrivateProfileIntW(L"kja",L"interact_stale_approach_clear",0,ini)!=0;
    kja_intfix01::enabled=false; // Native approach has no exclusive ownership token.
    log("INTFIX01 config stale_approach_clear=%d requested=%d min_ms=%llu min_frames=%u",int(kja_intfix01::enabled),
        int(intfix01_requested),kja_intfix01::stale_ms,kja_intfix01::stale_frames);
    trabort_enabled=GetPrivateProfileIntW(L"kja",L"transition_abort_fix",1,ini)!=0;
    hk50_recovery_enabled=GetPrivateProfileIntW(L"kja",L"hk50_recover_stranded",0,ini)!=0;
    log("HK50REC01 explicit stranded-save recovery enabled=%d (default off, one attempt per process)",int(hk50_recovery_enabled));
    if(handoff.enabled&&!handoff.qualified){native_enabled=false;log("VERT native takeover disabled: hook/mapping qualification failed");}
    blaster02_arms.configure(ini);blaster02_arms.diag=&log;
    log("FPPOLISH1 longgun_both enabled=%d TPBLEND01_support_fire=1 native_kotor_pose=unchanged",int(blaster02_arms.longgun_both));
    third_person_actions.configure(ini);third_person_actions.native.diag=&log;
    vfx01.npc_muzzle=GetPrivateProfileIntW(L"kja",L"blaster02_npc_arms",0,ini)!=0; // Default-off NPC hand hook path
    blaster02_arms.pose_ready=[](uintptr_t g){
        const bool ok=pose_stream.cache.gob==g&&pose_stream.cache.identity();
        if(kja_blaster13j::trace){static uintptr_t og=0;static uint32_t gen=0;static int prior=-1;
            if(og!=g||gen!=pose_stream.cache.generation||prior!=int(ok)){
                og=g;gen=pose_stream.cache.generation;prior=int(ok);
                log("BLASTER13J pose_cache result=%s body=%.32s generation=%u same_gob=%d keep_ja=1",
                    ok?"ready":"deferred",pose_stream.cache.name,pose_stream.cache.generation,int(pose_stream.cache.gob==g));}}
        return ok;};
    third_person_actions.native.pose_ready=blaster02_arms.pose_ready;
    third_person_actions.ready=&blaster02_arms;
    blaster02_telemetry=GetPrivateProfileIntW(L"kja",L"blaster02_telemetry",0,ini)!=0;
    fp327::configure(ini);
    {const int perf01_ms=int(GetPrivateProfileIntW(L"kja",L"perf01_slow_ms",0,ini)); // PERF106 PERF01: 0 = off
     kja_perf106::perf01::configure(perf01_ms>0&&perf01_ms<50?50:perf01_ms);
     if(kja_perf106::perf01::on)log("PERF01 slow-frame breadcrumbs on slow_ms=%.0f",kja_perf106::perf01::slow_ms);}
    perf61::configure(GetPrivateProfileIntW(L"kja",L"perf61",0,ini)!=0); // After PERF01 (may switch its collection on)
    if(perf61::on)log("PERF61 on: once-a-second frame times (perf01 collect=%d perf01_lines=%d)",int(kja_perf106::perf01::on),int(kja_perf106::perf01::slow_ms<1e29));
    gunplay01_configure(ini);vfx01.gunplay_disruptor=gunplay01_disruptor;
    orbit01_configure(ini); // after the existing world-effects overlay is chained
    blaster13n_configure(ini); // After GUNWORLD01 / ORBIT01 chained their overlays
    gore62_configure(ini); // kja_dism4_native is configured earlier
    barrel1_configure(ini); // FPPOLISH1 A
    kja_throw::original=GetPrivateProfileIntW(L"kja",L"saber_throw_original",1,ini)!=0; // Before VFX configuration
    sabervfx02::configure(ini); // SABERVFX02 source-qualified trail gate; unsupported effects stay off
    fpsound1_configure(ini); // FPPOLISH1 B
    forcevisible139_host::configure(ini);
    wristvis233_host::configure(ini);
    kja_heal01::wrist_push_presentation=kja_calo_host::paidWristPush;
    sabervfx01_configure(ini); // SABERVFX01 presentation only, after ORBIT
    sabervfx03d::configure(ini); // SABERVFX03 bounded sprite + one-shot swing grains
    sabervfx03c::configure(ini); // SABERVFX03 fixed staff/NPC histories, optional analytic throw
    sabervfx03c::configure_look05(ini); // SABERVFX05 scoped shipped-texture throw look; gameplay unchanged
    sabervfx03c::configure_motion06(ini); // SABERVFX06 timestamped presentation; preserves look 2
    { // At shutdown K2 clears a script stack after the
      // object that owns its values became abstract, and the abstract call ends in the runtime error box. Skip exactly that call.
        static const unsigned char expected[5]={0x8b,0x50,0x18,0xff,0xd2};auto* site=reinterpret_cast<unsigned char*>(0x6ff3ab);
        static const unsigned char stub[]={0x8b,0x50,0x18,0x81,0xfa,0xd1,0xd3,0x91,0x00,0x74,0x02,0xff,0xe2,0xc2,0x08,0x00}; // mov edx,[eax+18h]; cmp edx,_purecall; je skip; jmp edx; skip: ret 8
        static const unsigned char pure[6]={0xff,0x35,0x0c,0x0a,0xa8,0x00};DWORD old=0;bool done=false;
        if(!memcmp(site,expected,5)&&!memcmp(reinterpret_cast<void*>(0x91d3d1),pure,6))
            if(auto* code=static_cast<unsigned char*>(VirtualAlloc(nullptr,sizeof stub,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE))){
                memcpy(code,stub,sizeof stub);
                if(VirtualProtect(code,sizeof stub,PAGE_EXECUTE_READ,&old)&&VirtualProtect(site,5,PAGE_EXECUTE_READWRITE,&old)){
                    const int rel=int(code-(site+5));unsigned char call[5]={0xe8};memcpy(call+1,&rel,4);memcpy(site,call,5);
                    DWORD ignore=0;VirtualProtect(site,5,old,&ignore);FlushInstructionCache(GetCurrentProcess(),site,5);done=true;}
            }
        log("EXIT355 script_stack_guard=%d",int(done));
    }
    sabervfx03b::configure(ini); // SABERVFX03 successful DISM04 cap presentation
    slice13n::configure(ini); // After SABERVFX01 (chains its saber_feedback verdict, same arguments) and SABERVFX03; chains the HUD02 overlay
    sabervfx03::configure(ini); // SABERVFX03 accepted-event feel, route c
    hitfx01::configure(ini); // HITFX01 confirmed creature damage, independent comfort switches
    crsaber13n_fx::configure(ini); // Kick + blade flash on every K2-accepted big-creature saber hit (after SABERVFX03)
    kja_specialrc::configure(ini);
    {const bool pb=GetPrivateProfileIntW(L"kja",L"power_blast_vfx01",0,ini)!=0;
     const bool light=GetPrivateProfileIntW(L"kja",L"power_blast_light01",0,ini)!=0;
     pblast01_configure(pb,light);
     log("PBLAST01 config source_v001 enabled=%d light=%d gunplay_assets=%d world_hook_required=1",int(pb),int(light),int(vfx01.gunplay_mode_assets));}
    vfx01.blaster02_warm_enabled=GetPrivateProfileIntW(L"kja",L"blaster02_prewarm",0,ini)!=0;
    vfx01.fp_accept=fpvm01_accept;
    vfx01.blaster02_fire=[](const kja_vfx_event& e,const kja_loadout& gear){barrel1_fire(e,gear);blaster02_arms.shot(e,gear);kja_enemy::runtime.fire(e);fpsound1_fire(e,gear);fpweap02_fire(e,gear);fpvm01_fire(e,gear);third_person_actions.fire(e,gear);kja_ads57::fire(e.owner==gear.player_id&&kja_blaster::ranged(e.weapon_class),e.weapon_class==KJA_W_HEAVY||e.weapon_class==KJA_W_REPEATER);}; // + FP recoil; Fire shake
    vfx01.fp_swing=fpweap02_swing;vfx01.fp_converge=fpweap02_converge; // (QW3 melee ATTACK, QW4 bolt convergence); inert while the layer is off
    vfx01.blaster02_phase=[](int phase,unsigned weapon){blaster02_frames.mark(static_cast<kja_blaster02::Phase>(phase),weapon);};
    vfx01.enabled=GetPrivateProfileIntW(L"kja",L"vfx01",0,ini)!=0;vfx01.diag=&log;
    if(vfx01.enabled)log("v004z VFX01b vfx01=1 (mapping KotorJABridge.vfx02 v2; \"kja vfx status\")");
    // Detected mines are INT03/INT04 targets in JKA 3P and FP (K2's own
    // Disable Mine / Recover Mine, its Demolitions rolls, animation, timing bar and failure detonation; FPCONT01/FPV08 keep FP
    // through the INT04 lease), and a player blaster bolt that passes through a detected mine's volume asks K2 to fire that
    // trap exactly as AIActionDisarmMine's failure does (K2 decides damage, area and targets).
    {auto& m=kja_mines01::cfg;kja_mines01::report=log;kja_mines01::game_thread=game_thread;
     m.enabled=GetPrivateProfileIntW(L"kja",L"mines01",1,ini)!=0;
     m.interact=GetPrivateProfileIntW(L"kja",L"mines01_interact",1,ini)!=0;
     m.bolts=GetPrivateProfileIntW(L"kja",L"mines01_bolts",1,ini)!=0;
     m.shoot_party=GetPrivateProfileIntW(L"kja",L"mines01_shoot_party",0,ini)!=0;
     m.los=GetPrivateProfileIntW(L"kja",L"mines01_bolt_los",1,ini)!=0;
     m.reach_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"mines01_reach_dm",40,ini),10u,80u))/10.f;
     m.radius_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"mines01_hit_radius_cm",40,ini),10u,100u))/100.f;
     m.up_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"mines01_hit_up_cm",45,ini),0u,150u))/100.f;
     m.down_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"mines01_hit_down_cm",25,ini),0u,100u))/100.f;
     m.range_m=float(std::clamp(GetPrivateProfileIntW(L"kja",L"mines01_bolt_range_m",60,ini),5u,120u));
     m.stall_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"mines01_stall_ms",7000,ini),3000u,30000u);
     m.timeout_ms=std::clamp(GetPrivateProfileIntW(L"kja",L"mines01_timeout_ms",16000,ini),5000u,60000u);
     m.rate_per_s=std::clamp(GetPrivateProfileIntW(L"kja",L"mines01_rate",4,ini),1u,20u);
     const bool select=m.enabled&&m.interact;
     kja_int03::mines=select;kja_int04::cfg.mines=select;kja_int03::cfg.mine_reach_m=m.reach_m;
     kja_int04_flow::hold_for=select?&kja_mines01::hold_for:nullptr;
     const bool sig_ok=m.enabled&&m.bolts&&kja_mines01::check_signatures(kja_throw_trace::enabled);
     vfx01.mines_observe=sig_ok?&kja_mines01::observe:nullptr;
     if(m.enabled&&m.bolts&&!sig_ok)log("MINES01 bolts disabled why=sig:%08x (Disarm/Recover unaffected)",unsigned(kja_mines01::sig.bad));
     if(sig_ok&&!vfx01.enabled)log("MINES01 bolts need [kja] vfx01=1 (JA projectile events); bolt detonation inactive");
     log("MINES01 config v001 enabled=%d interact=%d bolts=%d sig=%s vfx01=%d shoot_party=%d los=%d reach_dm=%d radius_cm=%d up_cm=%d "
        "down_cm=%d range_m=%.0f stall_ms=%u timeout_ms=%u rate=%u",int(m.enabled),int(select),int(m.bolts),
        sig_ok?"ok":m.enabled&&m.bolts?"mismatch":"off",int(vfx01.enabled),int(m.shoot_party),int(m.los),int(m.reach_m*10.f+.5f),
        int(m.radius_m*100.f+.5f),int(m.up_m*100.f+.5f),int(m.down_m*100.f+.5f),double(m.range_m),m.stall_ms,m.timeout_ms,m.rate_per_s);}
    if(force_gate.enabled)log("v004z FP02 force_throw_gate=1 combat_bridge=%d (mapping KotorJABridge.Force.FP02.v2, acquisition-only rows 4/49; \"kja force status\")",combat_stream.enabled);
    kja_item_runtime::configure(GetPrivateProfileIntW(L"kja",L"items_bridge",0,ini)!=0,GetPrivateProfileIntW(L"kja",L"items_native",0,ini)!=0,game_thread);
    if(kja_item_runtime::enabled)log("v004z IT01 items_bridge=1 items_native=%d installed=%d faulted=%d (runtime detours 0x005B8000, 0x0057B4C0)",kja_item_runtime::native,kja_item_runtime::original&&kja_item_runtime::original_select,kja_item_runtime::faulted);
    pose_stream.enabled=GetPrivateProfileIntW(L"kja",L"pose",0,ini)!=0;
    kja_cloth_kit03c::logger=log;
    kja_cloth13s::frame_id=[]()->uint64_t{return frame;};
    kja_cloth13s::paused=[]()->bool{return host.paused;};
    kja_pose::form01_configure(directory);
    party02_enabled=GetPrivateProfileIntW(L"kja",L"party_continuous",0,ini)!=0;
    pose_stream.feedback_log=log;
    pose_stream.configure(ini);
    dlgpose13s_configure(ini);
    formstance01_configure(ini,directory);
    {
        namespace u=kja_unarmed355;
        u::enabled=GetPrivateProfileIntW(L"kja",L"unarmed355",1,ini)!=0;
        u::strike_weight=double(std::clamp(int(GetPrivateProfileIntW(L"kja",L"unarmed355_strike_pct",100,ini)),0,100))/100.;
        u::guard_weight=double(std::clamp(int(GetPrivateProfileIntW(L"kja",L"unarmed355_guard_pct",85,ini)),0,100))/100.;
        u::logger=log;
        u::rigid_head=GetPrivateProfileIntW(L"kja",L"rigid_head",1,ini)!=0; // As the pose policy
        kja_specialrc::hint355_on=int(GetPrivateProfileIntW(L"kja",L"unarmspec355_hint",1,ini));unarmspec355_hint=kja_specialrc::hint355;
        u::player=[]()->uint32_t{return polled_equipment.player_id;};
        u::bare=[](uint32_t id)->bool{
            if(!id)return polled_equipment.right.weapon_class==KJA_W_NONE&&polled_equipment.left.weapon_class==KJA_W_NONE&&
                polled_equipment.right.object_id==KJA_ITEM_NONE&&polled_equipment.left.object_id==KJA_ITEM_NONE;
            auto& rt=kja_enemy::runtime;const int i=rt.owner.find_owning(id);if(i<0)return false;
            const auto& g=rt.slot[i].grant;return g.right.weapon_class==KJA_W_NONE&&g.left.weapon_class==KJA_W_NONE;
        };
        u::fighting=[](uint32_t id)->bool{
            if(!id)return (output.flags&KJA_K2_IN_COMBAT)!=0;
            // A granted ALLY
            // takes the K2 unarmed guard only while the party is in combat (the player's rule); enemies keep it while they echo.
            auto& rt=kja_enemy::runtime;const int i=rt.owner.find_owning(id);if(i<0||rt.slot[i].grant.hp<=0||!rt.slot[i].active_echo)return false;
            return !kja_companion::ally(rt.slot[i].grant)||(output.flags&KJA_K2_IN_COMBAT)!=0;
        };
        log("UNARMED355 enabled=%d strike=%.2f guard=%.2f clips=%d keys=%d",u::enabled,u::strike_weight,u::guard_weight,int(sizeof(u::clips)/sizeof(u::clips[0])),int(sizeof(u::keys)/sizeof(u::keys[0])));
        log("UNARMHEAD55 v001 rigid_head=%d ally_guard=party_combat",int(u::rigid_head));
    }
    { // K2's own PlayFootstep
        // 0x00765E90 on JA's foot contacts (pose v2 reserved[0]) for the Live player and owned NPCs. No call-site patch.
        namespace fs=kja_footstep_native;
        fs::cfg.enabled=GetPrivateProfileIntW(L"kja",L"footstep01",1,ini)!=0; // 0 = inert (no view, no native call)
        fs::cfg.npc=GetPrivateProfileIntW(L"kja",L"footstep01_npc",1,ini)!=0; // 0 = player slot only
        fs::cfg.native_skip=GetPrivateProfileIntW(L"kja",L"footstep01_native_skip",1,ini)!=0;
        fs::cfg.max_burst=std::clamp(int(GetPrivateProfileIntW(L"kja",L"footstep01_max_burst",2,ini)),1,4);
        fs::cfg.min_mps=float(std::clamp(int(GetPrivateProfileIntW(L"kja",L"footstep01_min_cms",30,ini)),0,500))/100.f;
        fs::log=log;fs::cell=kja_playdroid_native::cell;fs::thread=game_thread;
        log("FOOTSTEP01 v001 enabled=%d npc=%d max_burst=%d native_skip=%d min_mps=%.2f moving_hold_ms=%u air_ms=%u play=0x00765E90 hook=none",
            int(fs::cfg.enabled),int(fs::cfg.npc),fs::cfg.max_burst,int(fs::cfg.native_skip),double(fs::cfg.min_mps),fs::cfg.moving_hold_ms,fs::cfg.air_ms);
    }
    cast_blend_enabled=GetPrivateProfileIntW(L"kja",L"force_cast_blend",1,ini)!=0;
    log("CASTOBS01 config enabled=%d supported=Lightning native_clip_required=1",int(cast_blend_enabled));
    // 1 step 4a, rigid_girdle from
    // the same policy object, so the A/B state is visible at init.
    log("THROWANIM pose constraints: rigid_fingers=%d rigid_head=%d head_follow=%.2f head_max_deg=%.0f rigid_girdle=%d",int(pose_stream.policy.rigid_fingers),
        int(pose_stream.policy.rigid_head),pose_stream.policy.head_follow,pose_stream.policy.head_max*180/kja_pose::pi,int(pose_stream.policy.rigid_girdle));
    {char arms02[160]{};kja_arms02::describe(arms02,sizeof(arms02));log("ARMS02 config %s (1 = player, 2 = player + JA-posed NPCs)",arms02);}
    {const auto& sg=kja_sabergrip::config;log("SABERGRIP01 config saber_grip=%d lo_deg=%.0f hi_deg=%.0f pivot_mm=%.0f (0 = v017 hand-rigid hilts, 1 = JA reverse-grip swing, 2 = JA tag blade always)",
        sg.mode,sg.lo*180/kja_pose::pi,sg.hi*180/kja_pose::pi,sg.pivot_m*1000);}
    kja_playdroid_native::configure(ini,directory,game_thread);
    log("DROIDWHEEL01 config v001 playdroid01=%d feats=%d icons=r_<native icon>.rgba then <row>.rgba (learned powers: <row>.rgba only) native_icons=%d",
        int(kja_playdroid_native::enabled),int(kja_playdroid_native::feats),int(kja_wheel_text::draw_native_icons!=nullptr));
    {
        // call-site rewrite(s) in CSWCCreature::Update; exact EXE gate already passed. [kja] droidsnd01=0 = no patch at all.
        // droidsnd01_anim=1 opts in to the animator feed (HK-47/step droids; default 0, site not proven for the Live player).
        // droidsnd01_anim_gate=0 drops only the client-animation class gate.
        namespace ds=kja_droidsnd2_native;
        ds::cfg.enabled=GetPrivateProfileIntW(L"kja",L"droidsnd01",1,ini)!=0;
        ds::cfg.anim_feed=GetPrivateProfileIntW(L"kja",L"droidsnd01_anim",0,ini)!=0;
        ds::cfg.anim_gate=GetPrivateProfileIntW(L"kja",L"droidsnd01_anim_gate",1,ini)!=0;
        ds::cfg.stop_hold_ms=float(std::clamp(int(GetPrivateProfileIntW(L"kja",L"droidsnd01_stop_hold_ms",120,ini)),0,1000));
        ds::log=log;ds::describe=droidsnd_describe;
        ds::stale_timer_begin=packstall241::beginDroidSuspend;
        ds::stale_timer_end=packstall241::endDroidSuspend;
        const bool rolling=ds::install(game_thread);
        log("DROIDSND01 v002 enabled=%d anim_feed=%d anim_gate=%d rolling_site=0x007672C2 %s anim_site=0x00766A8F %s start_mps=%.2f stop_mps=%.2f "
            "stop_hold_ms=%.0f run_fraction=%.2f run_band_mps=%.2f",int(ds::cfg.enabled),int(ds::cfg.anim_feed),int(ds::cfg.anim_gate),
            !ds::cfg.enabled?"off":rolling?"installed":"REFUSED(bytes differ)",
            !ds::cfg.enabled||!ds::cfg.anim_feed?"off":ds::anim_site.patched?"installed":"REFUSED(bytes differ)",
            double(ds::cfg.start_mps),double(ds::cfg.stop_mps),double(ds::cfg.stop_hold_ms),double(ds::cfg.run_fraction),double(ds::cfg.run_band_mps));
    }
    mask_keys=GetPrivateProfileIntW(L"kja",L"mask_keys",1,ini)!=0;
    // K2 knows and can pay for the power, 0 = ungated (old behaviour, test only). throw_button = JA-routed mouse button
    // index (1 = Mouse2 = JKA alt attack), throw_range_dm (140 = 14 m, under the 15 m native range), throw_cone_deg (20).

    {UINT m=GetPrivateProfileIntW(L"kja",L"throw_mode",KJA_THROW_MODE_NATIVE,ini);kja_throw::rt.mode=m<=2?int(m):KJA_THROW_MODE_NATIVE;
     UINT b=GetPrivateProfileIntW(L"kja",L"throw_button",1,ini);kja_throw::rt.button=b<5?b:1;
     UINT r=GetPrivateProfileIntW(L"kja",L"throw_range_dm",140,ini);kja_throw::rt.range_m=(r>=10&&r<=150?float(r):140.f)/10.f;
     UINT c=GetPrivateProfileIntW(L"kja",L"throw_cone_deg",20,ini);kja_throw::rt.cone_deg=c>=2&&c<=60?float(c):20.f;}
    // saber_throw_move 1 (default) = the native throw window keeps JA locomotion like an F-cast; 0 = the THROWNATIVE hold.

    if(kja_throw::original)kja_throw::rt.mode=KJA_THROW_MODE_NATIVE; // supersedes legacy throw_mode while enabled
    throw_upper13k=GetPrivateProfileIntW(L"kja",L"saber_throw_upper_move13k",1,ini)!=0;
    throw_move=(!kja_throw::original||throw_upper13k)&&GetPrivateProfileIntW(L"kja",L"saber_throw_move",1,ini)!=0;
    log("THROWMOVE13K config enabled=%d move=%d upper=K2_observed root_legs=JA hooks=K2 flight_damage_return=K2",int(throw_upper13k),int(throw_move));
    log("SABERTHROW01 original v002 enabled=%d body=%s flight=K2 trail=K2 return=K2 in_flight=1 JA_launch=off analytic=off hits=K2_native RMB=range_throw_close_special",int(kja_throw::original),kja_throw::original&&throw_move?"K2_upper_JA_lower":"K2");
    log("THROWMOVE01 saber_throw_move=%d (1 = move during a native saber throw, 0 = THROWNATIVE hold)",int(throw_move));
    // [kja] speed01=1 publishes the K2 player's movement factor (GetMovementRateFactor 0x00576610) and the
    // Force Speed tier to JA; speed01_spells = spells.2da row:tier (1 Burst, 2 Knight, 3 Master); Override rows are data.
    {speed01.enabled=GetPrivateProfileIntW(L"kja",L"speed01",1,ini)!=0;wchar_t w[128]{};
     GetPrivateProfileStringW(L"kja",L"speed01_spells",L"8:1,34:2,37:3",w,128,ini);kja_speed_native::parse(w,speed01);
     log("SPEED01 speed01=%d spells=%d (GetMovementRateFactor 0x00576610 + Force Speed rows -> TN01 flags; v1 multiplier only)",
        int(speed01.enabled),speed01.n);}
    GetModuleFileNameW(nullptr,game_ini,MAX_PATH);wchar_t* slash=wcsrchr(game_ini,L'\\');
    if(slash)wcscpy_s(slash+1,MAX_PATH-(slash+1-game_ini),L"swkotor2.ini");
    control.combat_mode=KJA_COMBAT_ACTION; // GUI03 retires the CM01 user preference.
    wchar_t keyfile[MAX_PATH];path(keyfile,L"kja_keymap.ini");
    kja_input::Ini keybind50_game;
    input01=kja_input::load(keyfile,game_ini,&keybind50_game);
    freelook02_input.enabled=GetPrivateProfileIntW(L"kja",L"fp_polish_freelook",1,ini)!=0&&GetPrivateProfileIntW(L"kja",L"md13s1_freelook",0,ini)!=0;
    kja_freelook_bridge02::enabled=freelook02_input.enabled;
    mdcam13s1_configure(ini);
    log("FREELOOK02 config v001 enabled=%d modifier=%s attack_release=physical aim=body",int(freelook02_input.enabled),kja_input::key_name(input01.special("freelook")).c_str());
    // R (K2's DefaultAction key) becomes the bridge's interact key in the Action context only (GUI and Classic keep
    // K2's R).
    if(kja_interact01::cfg.enabled){std::string why;
        // Interact on E ([bindings] interact= in kja_gameplay_options.ini wins); Q / E
        // target previous / next unbound in Live Combat while on their default keys (kja_keymap.ini can bind them; pads keep R3 / L3).
        int keydef_key=0x12;{wchar_t kf[MAX_PATH],kb[32]{};path(kf,L"kja_gameplay_options.ini");GetPrivateProfileStringW(L"bindings",L"interact",L"",kb,32,kf);
            std::string ks;for(const wchar_t* p=kb;*p;++p)ks+=char(*p<128?*p:'?');ks=kja_input::trim(ks);if(!ks.empty())keydef_key=kja_input::key_code(ks);}
        const auto keydef_defaults=kja_input::defaults();
        for(const char* id:{"targetprev","targetnext"}){int def=-1;for(const auto& x:keydef_defaults)if(x.id==id)def=x.key;
            for(auto& tb:input01.bindings)if(tb.id==id&&def>0&&def<256&&tb.key==def){
                const bool to_interact=def==keydef_key;input01.owners[kja_input::Action][def]=to_interact?kja_input::K2:kja_input::Blocked;
                input01.action[kja_input::Action][def]=to_interact?std::string():"unbound:"+std::string(id);input01.native_action[kja_input::Action][def]=-1;tb.key=-1;
                log("KEYDEF55 %s unbound in Live Combat (was %s; kja_keymap.ini can bind it; pad unchanged)",id,kja_input::key_name(def).c_str());}}
        interact01_r_bound=keydef_key>0&&keydef_key<256&&kja_input::interact01_bind(input01,keydef_key,why);
        if(!interact01_r_bound&&keydef_key!=0x13){log("KEYDEF55 interact=%s refused (%s); interact stays on R",kja_input::key_name(keydef_key).c_str(),why.c_str());
            interact01_r_bound=kja_input::interact01_bind(input01,0x13,why);}
        {const std::string kn=interact01_r_bound?kja_input::key_name(input01.special("interact")):std::string("R");
         _snprintf_s(bind55::prompt_prefix,sizeof bind55::prompt_prefix,_TRUNCATE,"Click/%s",kn.c_str());kja_int04::prompt_prefix=bind55::prompt_prefix;
         const char* keydef_verbs[4]={"Talk","Open","Disarm","Use"};
         for(int i=0;i<4;++i)_snprintf_s(kja_int03_hud::key_text[i],sizeof kja_int03_hud::key_text[i],_TRUNCATE,"Click/%s: %s",kn.c_str(),keydef_verbs[i]);
         _snprintf_s(kja_int04_flow::drawn_key,sizeof kja_int04_flow::drawn_key,_TRUNCATE,"%s",kn.c_str());}
        log("INTERACT01 %s key=%s ctx=Action drawn=%d combat=%d rescue=%d ms=%u reach_dm=%d kotor=%d observe=%d sig=%s signature=%u%s%s",
            interact01_r_bound?"ready":"key unbound",kja_input::key_name(input01.special("interact")).c_str(),int(kja_interact01::cfg.key_drawn),int(kja_interact01::cfg.key_combat),
            int(kja_interact01::cfg.rescue),kja_interact01::cfg.rescue_ms,int(kja_interact01::cfg.reach_m*10.f+.5f),
            int(kja_interact01::cfg.rescue_kotor),int(kja_interact01::cfg.observe),kja_interact01::sig.ok?"ok":"mismatch",input01.signature,
            interact01_r_bound?"":" why=",interact01_r_bound?"":why.c_str());}
    md13s1_configure(ini);
    qs01_configure(ini);if(md13s1_hud)qs01_cfg.force_style=true;qs01_claim_keys(); // Which of 2-7 are ours (after INTERACT01, before maps; the INPUT01 table is not modified)
    const auto keybind50_guard=kja_input::menu_key(keybind50_game,"action266");
    const auto keybind50_fall=kja_input::menu_key(keybind50_game,"action267");
    const auto keybind50_ranged=kja_input::menu_key(keybind50_game,"action269");
    forcewheel50::configure(ini,kja_input::menu_key(keybind50_game,"action227"),
        native_enabled&&pin&&!std::strcmp(measured_exe_sha,EXPECTED_SHA));
    kja_force02::radial_list=forcewheel50::list;kja_force02::radial_choose=forcewheel50::commit;
    kja_force02::radial_enabled=forcewheel50::use_radial;
    kja_ranged_mode_key::Reserved keybind50_reserved;
    if(keybind50_guard.dik>0||keybind50_fall.dik>0||keybind50_ranged.dik>0){
        // Preserve the approved gear keys emitted in the JA config.
        if(bhgear_binding::configured(ini)){
            auto projected=input01;
            for(const auto& gear:bhgear_binding::claim(projected,ini,game_ini)){
                keybind50_reserved.add(gear.requested,gear.action);
                keybind50_reserved.add(gear.accepted,gear.action);
            }
        }
        if(GetPrivateProfileIntW(L"kja",L"spawnui02",1,ini)&&
           GetPrivateProfileIntW(L"kja",L"spawnui02_hotkey",0,ini))
            kja_ranged_mode_key::add_vk(keybind50_reserved,
                GetPrivateProfileIntW(L"kja",L"spawnui02_open_vk",VK_F7,ini),"spawnui02_open_vk");
    }
    ranged_mode_configure(ini,keybind50_ranged,keybind50_reserved);
    mdcam13s1_claim(ini); // Refuse all K2/KJA/bridge conflicts, no keymap header edit
    tame13n_configure(ini);
    ordnance_host::flightSteering=ordnance243_player_air_steering;
    grenade01_configure(ini); // G grenade key (press swallow like QUICKSLOT01; INPUT01 table untouched)
    mdmove13s1_bridge::claim_inputs(ini,keybind50_guard,keybind50_fall,keybind50_reserved);
    kja_bhabil_classic::configure(ini);
    kja_calo_host::configureHunterAim(ini);
    kja_pose::Cache::player_wrist_layer=quickitem355::layer; // Inject blend, then chains kja_calo_host::playerWristLayer
    bhgear02_host::configure(ini);
    companionkit181::configure(ini);
    bhgear02_host::playerJetWristPose=playerjet148_pose::start;
    bhgear02_host::claim(ini);
    kja_input::maps(input01,keymap,filter_map);
    bind55_log_bindings(); // Every binding once at start
    // The mouse is always native during Classic.
    keymap.ja[2][0x2E]=filter_map.ja[2][0x2E]=true;
    memset(keymap.mouse[2],0,sizeof(keymap.mouse[2]));memset(filter_map.mouse[2],0,sizeof(filter_map.mouse[2]));
    kja_throw::rt.button=1; // semantic altattack below is normalized only for the existing native throw adapter
    toggle_vk=MapVirtualKeyW((keymap.toggle_dik&0x7f)|((keymap.toggle_dik&0x80)?0xe000:0),MAPVK_VSC_TO_VK_EX);
    const int pk=input01.special("pause");
    const UINT mouseVK[]={VK_LBUTTON,VK_RBUTTON,VK_MBUTTON,VK_XBUTTON1,VK_XBUTTON2};
    pause_vk=pk>=256&&pk<=260?mouseVK[pk-256]:MapVirtualKeyW((pk&0x7f)|((pk&0x80)?0xe000:0),MAPVK_VSC_TO_VK_EX);
    if(!input01.valid){native_enabled=false;log("INPUT01 invalid keymap: native takeover disabled; use kja keys");}
    wchar_t generated[MAX_PATH];path(generated,L"kja_binds.cfg");
    if(input01.valid&&!kja_input::write_binds(input01,generated)){native_enabled=false;log("INPUT01 generated bind write failed; takeover disabled");}
    const bool intfix03_requested=GetPrivateProfileIntW(L"kja",L"interact_combat_release",1,ini)!=0;
    const bool intfix03_installed=intfix03_requested&&native_enabled&&kja_intfix03::install();
    log("INTFIX03 config enabled=%d requested=%d native=%d",int(intfix03_installed),int(intfix03_requested),int(native_enabled));
    log("INPUT01 resolved signature=%u; JA launcher must use the same keymap/INI (kja keys)",input01.signature);
    log("KEYSIG57 v001 reported=%u routed=%u legacy_freelook=%d (JA binds = the launcher's kja_keys table; KEYALT57 routing kept)",
        input01.signature,kja_input::keysig57_routed,int(kja_input::keysig57_legacy));
    if(!kja_input::keysig57_freelook_dropped.empty())log("KEYSIG57 v002 [bind.freelook] key=%s ignored: free look takes LALT, or RALT with confirmed=1 "
        "(the launcher's JA key table); free look stays unbound",kja_input::keysig57_freelook_dropped.c_str());
    // (L10): the kit key against the RESOLVED Live toggle/pause keys (the INPUT01 keymap wins over the INI vks).
    if(testkit_vk&&kja_testkit::key_reserved(testkit_vk,toggle_vk,pause_vk)){
        log("TESTKIT01 refused testkit_vk=%u: it is the resolved Live toggle (%u) or pause (%u) key; kit off",testkit_vk,toggle_vk,pause_vk);testkit_vk=0;}
    if(testkit_vk)log("TESTKIT01 armed vk=%u rows=%u hide_message=%d (TEST ONLY)",testkit_vk,testkit_kit.count,int(testkit_hide));
    if(testkit_vk){kit01_cfg.stealth_rank=GetPrivateProfileIntW(L"kja",L"testkit_stealth_rank",1,ini)!=0;
        kit01_cfg.messages=GetPrivateProfileIntW(L"kja",L"testkit_messages",1,ini)!=0;
        for(int k=0;k<2;++k)if(debug_script_vk[k]==testkit_vk){debug_script_vk[k]=0;
            log("KIT01: debug_script%s_vk=%u equals testkit_vk; that debug script hotkey is disabled",k?"2":"",testkit_vk);}
        const UINT sc=MapVirtualKeyW(testkit_vk,MAPVK_VK_TO_VSC);
        if(sc&&sc<256)for(int c=0;c<3;++c)if(!input01.action[c][sc].empty())
            log("KIT01 WARNING testkit_vk=%u (scan %02x) is also %s in %s; the c007 INI uses 122 (F11)",testkit_vk,sc,
                input01.action[c][sc].c_str(),kja_input::context_name(c));
        log("KIT01 armed key=%s stealth_rank=%d messages=%d (TEST ONLY)",kja_kit01::key_label(testkit_vk).c_str(),
            int(kit01_cfg.stealth_rank),int(kit01_cfg.messages));}
    fphud02_claim_keys(); // Swap/ChangeChar/menu key caps from the RESOLVED table + F2/F3 party-key claim (table untouched; toggle/pause/debug/testkit keys final here)
    holster13s1::configure(ini); // post-resolve key claim, keymap signature unchanged
    mdjet13s1::configure(ini);
    classic_hold_trace_on=pin&&GetPrivateProfileIntW(L"kja",L"classic_hold_trace",0,ini)==1;
    {const UINT log08_scan=testkit_vk?MapVirtualKeyW(testkit_vk,MAPVK_VK_TO_VSC):0u; // Codes from the RESOLVED INPUT01 keymap
     kja_keylog::logger.enabled=GetPrivateProfileIntW(L"kja",L"input_log",1,ini)!=0;
     kja_keylog::logger.codes=kja_keylog::codes_from(input01,log08_scan);log("%s",kja_keylog::logger.describe().c_str());}
    { // [kja] kickkey01=0

        kickkey01_enabled=GetPrivateProfileIntW(L"kja",L"kickkey01",1,ini)!=0;
        auto label=[](int code,char* out,size_t n){const char* m=kja_kickkey::mouse_label(code);
            _snprintf_s(out,n,_TRUNCATE,"%s",m?m:kja_input::key_name(code).c_str());};
        const int punch=input01.special("attack"),kick=input01.special("altattack");
        label(punch,kja_melee_native::punch_label,sizeof kja_melee_native::punch_label);
        label(kick,kja_melee_native::kick_label,sizeof kja_melee_native::kick_label);
        log("KICKKEY01 v%u enabled=%d punch=%s kick=%s holstered_rmb=%s droid_rmb=masked alt_key=unbound (JKA: attack punches, alt-attack kicks, both grab; Unarmed II+ for kicks)",
            kja_kickkey::version,int(kickkey01_enabled),kja_melee_native::punch_label,kja_melee_native::kick_label,
            kickkey01_enabled?"kick":"masked");}
    peer05_initialize();
    // Per-module JA collision gate. Manifest = kja_modules.ini beside kja_bridge.ini.
    // [kja] module_runtime=0 keeps the c006 behaviour exactly (no mapping, no gate, watchdog/resume unchanged).
    // absent = on iff kja_modules.ini exists. Only READY manifest rows ever reach JA mode; plcaa is the legacy exemption.
    module_rt.configure(directory,ini,&log);
    {wchar_t peer_ini[MAX_PATH],modules_ini[8]{};path(peer_ini,L"kja_handoff.ini");
     GetPrivateProfileStringW(L"peer",L"modules_ini",L"",modules_ini,8,peer_ini);
     if(module_rt.enabled&&!modules_ini[0])log("MODRT01 NOTE kja_handoff.ini [peer] modules_ini is empty: a VERT05-restarted JA gets no module cvars on its command line"
        " and uses <homepath>/base/kja_modules_launch.cfg (written by the JA launcher's module check)");}
    livekeep01_configure(ini); // LIVEKEEP01 default ON; all setup belongs to this compiled root
    wchar_t gameplay_options_ini[MAX_PATH]{};
    path(gameplay_options_ini,L"kja_gameplay_options.ini");
    sboption01::configure(ini,game_thread,gameplay_options_ini);
    kja::taris_return181::configure(measured_exe_sha, game_thread, log, {
        nullptr, nullptr,
        +[](void*) { if (!foreground()) return false; clear_input(); return true; },
        +[](void*) { return static_cast<HWND>(InterlockedCompareExchangePointer(&game_window, nullptr, nullptr)); },
        +[](void*) {
            for (int key = VK_LBUTTON; key <= VK_OEM_CLEAR; ++key)
                if (GetAsyncKeyState(key) & 0x8000) return false;
            return true;
        },
        +[](void*) { clear_input(); }, nullptr,
        +[](void*, bool active) {
            clear_input();
            InterlockedExchange(&toggle_pending, 0);
            log("SPACEFOCUS218 host_snapshot_reset=1 foreground=%d", int(active));
        }
    });
    kja::galaxy_travel204::inActionMode = +[]() { return control.combat_mode == KJA_COMBAT_ACTION; };
    kja::galaxy_travel204::partyLevel = +[]() -> int {
        __try {
            int highest = 0;
            for (int slot = 0; slot < 3; ++slot) {
                const auto member = kja_companion_native::member_raw(slot);
                if (member != KJA_ITEM_NONE && member) {
                    const int level = kja_enemy_native::level_of(member);
                    log("SPACE355 party slot=%d id=%08x level=%d",slot,member,level);
                    if (level < 1 || level > 50) continue;
                    highest = std::max(highest, level);
                }
            }
            // Aboard the Hawk the party list can be empty or not map to a server creature; the player is always there.
            if (!highest) {
                const int own = kja_enemy_native::level_of(polled_equipment.player_id);
                log("SPACE355 party player=%08x level=%d",unsigned(polled_equipment.player_id),own);
                if (own >= 1 && own <= 50) highest = own;
            }
            return highest;
        } __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
    };
    kja::galaxy_travel204::knownPrevious = kja_slamheld_vm::ready ?
        reinterpret_cast<kja::galaxy_travel204::Address>(&kja_slamheld_vm::lookup) : 0;
    const bool travel_attached = kja::galaxy_travel204::install(!kja::taris_return181::launchNonce.empty());
    log("CHAIN355 travel hook installed=%d chained=%d",int(travel_attached),int(kja::galaxy_travel204::chainGet!=kja::galaxy_travel204::stockGet));
    campaignScriptObserver = travel_attached
        ? &kja::galaxy_travel204::beforeVm : nullptr;
    campaignScriptObserverPending = true;
    log("TARIS215 mailbox installed=%d play_identity=%d authored_provider=%d",
        int(travel_attached && kja::galaxy_travel204::tarisEnabled),
        int(!kja::taris_return181::launchNonce.empty()),int(kja::taris_return181::authoredTaris));
    kja_handoff_hooks::sblive02_save_observer = +[](unsigned site,const std::uint32_t* args) {
        if (site == 3) {
            kja::taris_return181::invalidateDepartureLoad();
            kja::galaxy_travel204::pending = {};
            kja::galaxy_travel204::settled = {};
            kja::galaxy_travel204::turret = {};
        }
        sblive02::observeSaveLoad(site,args);
    };
    gui03_initialize(); // GUI03 native resource clone and LiveCombat preference
    kja_ads57::configure(ini,log); // [ads57] + [blasters] fire_shake* in kja_bridge.ini, code defaults
    duelcam13o_configure(ini); // [kja] duelcam13o (1), swkotor2.ini [Kotor Academy] CameraDistance, Gameplay options row
    // OPTMENU13P owns menu presentation only; existing writers/push remain authoritative.
    kja_optmenu13p::live_read=gui03_read;kja_optmenu13p::live_toggle=gui03_toggle;
    kja_optmenu13p::camera_read=duelcam13o.enabled?duelcam13o_get:nullptr;
    kja_optmenu13p::camera_set=duelcam13o.enabled?duelcam13o_set:nullptr;
    kja_optmenu13p::report=gui03_log;kja_optmenu13p::install_crt_handler();
    kja_optmenu13p::force_wheel_read=forcewheel50::read_option;
    kja_optmenu13p::force_wheel_toggle=forcewheel50::toggle_option;
    kja_optmenu13p::force_wheel_binding=forcewheel50::binding_name;
    kja_optmenu13p::clash_read=kja_clash57::moves;kja_optmenu13p::clash_toggle=kja_clash57::toggle;
    kja_clash57::natural_blocks=[]()->unsigned{ // Deltas of kja_npc_status.natural_blocks the enemy runtime copies per slot
        static uint32_t id[KJA_NPC_SLOTS]{},gen[KJA_NPC_SLOTS]{},last[KJA_NPC_SLOTS]{};unsigned d=0;
        for(unsigned i=0;i<KJA_NPC_SLOTS;++i){const auto& r=kja_enemy::runtime.slot[i];if(!r.active_echo)continue;const auto& st=r.status;
            if(st.object_id!=id[i]||st.generation!=gen[i]){id[i]=st.object_id;gen[i]=st.generation;last[i]=st.natural_blocks;continue;}
            if(st.natural_blocks>last[i])d+=st.natural_blocks-last[i];last[i]=st.natural_blocks;}
        return d;};
    kja_optmenu13p::blocking={&kja_guardruntime149::read,&kja_guardruntime149::write,&kja_guardruntime149::binding,&kja_guardruntime149::qualified};
    // Sample the selected combat mode, including F10, at admission.
    // Cutscenes and temporary handbacks may retire world ownership without changing this choice.
    sboption01::live_mode = +[] {
        return control.combat_mode == KJA_COMBAT_ACTION &&
            (gui03_enabled ? gui03_preference.live : control.requested);
    };
    sbcampaign01::rustModeEnabled = sboption01::live_mode;
    const bool optmenu13p=GetPrivateProfileIntW(L"kja",L"optmenu13p",1,ini)!=0;
    kja_optmenu13p::install(optmenu13p,"k1-hosted");
    kja_optmenu13p::trace_boot_settings();
    log("OPTMENU13P config enabled=%d hooks=%d camera=%d page=Gameplay/Kotor_Academy fallback=F10/kja_camdist; 0=13o.1",
        int(optmenu13p),int(kja_gui03::installed),int(duelcam13o.enabled));
    // Data-driven character creation (Species, Head set, Head, Hair, Eyes.
    // Markings, Skin, Outfit) on K2's own portrait panel: an option row and a value row (native clones) in the portrait box, the
    // vanilla head camera kept (full body only for Skin/Outfit), DEFAULT OFF. Needs [kja] chargen_v2=1 here
    // AND kja_chargen_recipes_CHARGEN05_v001.tsv beside kja_bridge.ini; the appended appearance/heads/portraits rows and kja assets
    // are installed separately from the staged receipt. Missing/refused catalog or hook bytes = untouched native portrait panel.
    // Replaces the CHARGEN02 hooks (same five sites); CHARGEN02 recipe rows already in a save stay valid native-looking rows.
    // Per-family hair styles via the KJA_HS1 creature var + C4 resolver/attach + chargen "Hairstyle" axis. DEFAULT OFF.
    kja_hairswap::enabled=GetPrivateProfileIntW(L"kja",L"hairswap01",0,ini)!=0;
    if(kja_hairswap::enabled)kja_headrow01_native::duplicate_subscriber=&kja_hairswap_native::copy;
    // (CCZABHAIR13M): creator GUI-creature record, new-game hand-off, attach diagnostics, resource filter (default 1 each).
    kja_hairswap::creator_enabled=GetPrivateProfileIntW(L"kja",L"hairswap01_creator",1,ini)!=0;
    kja_hairswap::handoff_enabled=GetPrivateProfileIntW(L"kja",L"hairswap01_handoff",1,ini)!=0;
    kja_hairswap::diag_enabled=GetPrivateProfileIntW(L"kja",L"hairswap01_diag",1,ini)!=0;
    kja_hairswap::resource_filter=GetPrivateProfileIntW(L"kja",L"hairswap01_resource_filter",1,ini)!=0;
    kja_hairswap::report=[](const char* s){log("%s",s);};
    kja_k1feat55::enabled=GetPrivateProfileIntW(L"kja",L"k1feat_repair",1,ini)!=0;
    kja_k1feat55::report=[](const char* s){log("%s",s);};
    log("K1FEAT55 v004 enabled=%d gate=world_ready vm_stack=kept (KOTOR I: Jedi class automatic feats, add only, player only; party members logged as would-grant)",int(kja_k1feat55::enabled));
    kja_hairswap_native::save_loaded=[]{return kja_form_native::save_load_flag();};
    log("HAIRSWAP01 v002 creator=%d handoff=%d diag=%d resource_filter=%d (creator preview = client-only GUI creature 0x7F000000: client-side record)",
        int(kja_hairswap::creator_enabled),int(kja_hairswap::handoff_enabled),int(kja_hairswap::diag_enabled),int(kja_hairswap::resource_filter));
    log("HAIRSWAP01 hairswap01=%d styles=%u gear_bodies=%u table=%.16s",int(kja_hairswap::enabled),unsigned(sizeof(kja_hairswap::styles)/sizeof(*kja_hairswap::styles)),
        unsigned(sizeof(kja_hairswap::gear_bodies)/sizeof(*kja_hairswap::gear_bodies)),kja_hairswap::table_sha);
    if(GetPrivateProfileIntW(L"kja",L"chargen_v2",0,ini)){wchar_t recipes[MAX_PATH];path(recipes,L"kja_chargen_recipes_CHARGEN05_v001.tsv");
        {wchar_t racial_file[MAX_PATH];path(racial_file,L"kja_rb_traits.tsv");
         kja_racial_native::configured=kja_chargen5::configure_racial_catalog(racial_file);
         // It was never
         // found, so the creator granted no race feat and kja_rb_pulse never ran.
         bool racial_parent=false;
         if(!kja_racial_native::configured){swprintf_s(racial_file,MAX_PATH,L"%s/../kja_rb_traits.tsv",directory);
             racial_parent=kja_racial_native::configured=kja_chargen5::configure_racial_catalog(racial_file);}
         log("RACEBUFF01 config v004 table=%s place=%s",kja_racial_native::configured?"ok":"missing_or_changed",racial_parent?"game_folder":"patches");
         kja_racial_native::retro_enabled=GetPrivateProfileIntW(L"kja",L"racebuff_retro_grant",1,ini)!=0;
         kja_racial_native::report=[](const char* s){log("%s",s);};
         log("RACEBUFF01 retro_guard v001 enabled=%d identity=saved_c4_row disguise=defer grant=finish_policy_native_server",int(kja_racial_native::retro_enabled));}
        kja_chargen5::report=[](const char* s){log("%s",s);};
        wchar_t chargen_folder[8]{};
        GetPrivateProfileStringW(L"kja",L"campaign_folder",L"",chargen_folder,8,ini);
        kja_chargen5::k1_human_portraits=std::wcscmp(chargen_folder,L"k1")==0;
        kja_chargen5::configure_race_ui(GetPrivateProfileIntW(L"kja",L"race_ui_enable",0,ini)!=0);
        kja_chargen5::configure_race_chargen_entry_invalidate(GetPrivateProfileIntW(L"kja",L"race_chargen_entry_invalidate",0,ini)!=0);
        kja_chargen5::configure_race_variants(GetPrivateProfileIntW(L"kja",L"race_variant_enable",0,ini)!=0);
        // initialize has already passed exact_exe; no new lifecycle hook.
        kja_chargen5::configure_race_handoff(GetPrivateProfileIntW(L"kja",L"race_handoff_enable",0,ini)!=0,true,module_rt.enabled,
            [](bool& saved,bool& idle)->bool {
                saved=kja_form_native::save_load_flag(); // existing owner, called under the native adapter's SEH
                namespace tn=kja_testkit_native;
                const auto vm=*reinterpret_cast<uintptr_t*>(tn::vm_global);
                const auto in=vm?tn::at<uintptr_t>(vm,tn::vm_internal):0;if(!in)return false;
                idle=tn::at<int>(in,tn::in_level)==-1&&tn::at<int>(in,tn::in_stack)==0;return true;}, [](uint32_t id)->bool {
                const auto server=kja_cb_native::server();
                const auto pc=server?kja_cb_native::creature(server,id):0;
                const auto stats=pc?*reinterpret_cast<uintptr_t*>(pc+0x1198):0;
                return stats&&*reinterpret_cast<uint32_t*>(stats+0x6c)!=0; // native GetIsPC 0x68BC60
            });
        kja_headrow01_native::install(GetPrivateProfileIntW(L"kja",L"kja_headrow_ext",0,ini)==1,game_thread,[](const char* msg){log("%s",msg);});
        log("CHARGEN05 chargen_v2=1 install=%d",int(kja_chargen5::install(game_thread,recipes)));
        if(kja_chargen5::on_thread())kja_chargen07_native::install();
        kja_c4_native::install(GetPrivateProfileIntW(L"kja",L"c4_cc_runtime",0,ini)==1,game_thread,[](const char* msg){log("%s",msg);});}
    else log("CHARGEN05 chargen_v2=0 (native portrait panel)");
    // Root admission remains false. This wires actual bounded capture/owner only; no site is read or written here.
    kja_s1_invocation::runtime.configure(game_thread,measured_exe_sha);
    // Native site preflight and preview-only qualification remain mandatory.
    kja_headtex_native::configure(game_thread,true,
        GetPrivateProfileIntW(L"kja",L"headtex01_enable",0,ini)!=0,
        GetPrivateProfileIntW(L"kja",L"headtex01_preview",1,ini)!=0,
        GetPrivateProfileIntW(L"kja",L"headtex01_log",1,ini)!=0,
        [](const char* text){log("%s",text);});
    kja_headtex_native::classify_path=[](uintptr_t who,kja_headtex::Path& path)->bool {
        if(!kja_chargen5::on_thread() || kja_chargen5::session.phase!=kja_chargen5::Phase::previewing)return false;
        const auto& original=kja_chargen5::session.original;
        if(original.identity.creature!=who)return false;
        kja_chargen5::NativeState now; kja_chargen5::NativeIO io{original.identity.panel};
        if(!io.snapshot(now) || !original.identity.same(now.identity))return false;
        path=kja_headtex::Path::preview;return true;
    };
    if(kja_headtex_native::requested){
        const bool registry_ok=kja_headreg::current_registry();
        log("HEADREG01 current_config=%d qualification=preview-only",int(registry_ok));
        kja_headtex_native::install(registry_ok,true);
        kja_headtex_native::status();
    }
    FILE* csv=append_file(L"kja_bridge_telemetry.csv",0);if(csv)fclose(csv); // new schema, new session
    output.player_owner=KJA_OWNER_K2;
    wchar_t k1sb_folder[8]{};GetPrivateProfileStringW(L"kja",L"campaign_folder",L"",k1sb_folder,8,ini);
    const bool k1sb_story=!std::wcscmp(k1sb_folder,L"k1")||kja_modb::campaign_session.campaign==kja_modb::Campaign::k1;
    // chargen step "5 Lightsaber" (screen A, kjasbr_cg_p.gui) and the workbench Customize button (kjasbr_wb_p.gui). DEFAULT OFF.
    // [kja] saber01_gui=0 installs nothing. Six exact-byte sites (all or none), every callee entry-predicated, SEH fail-open.
    // The two .gui files are generated player-local (tools make_saber_gui_v001.py) and installed into Override by the
    // integrator; a missing file only hides that entry.

    if(GetPrivateProfileIntW(L"kja",L"saber01_gui",0,ini)){kja_sabergui_native::Config sg{};
        sg.chargen=GetPrivateProfileIntW(L"kja",L"saber01_gui_chargen",1,ini)!=0;
        sg.workbench=GetPrivateProfileIntW(L"kja",L"saber01_gui_workbench",1,ini)!=0;
        sg.gate_name=GetPrivateProfileIntW(L"kja",L"saber01_gui_gate_name",1,ini)!=0;
        // signed keys are read as text: GetPrivateProfileInt is documented to return 0 for values below zero
        auto signed_key=[&](const wchar_t* k,int d,int lo,int hi){wchar_t b[16]{};GetPrivateProfileStringW(L"kja",k,L"",b,16,ini);
            return std::clamp(b[0]?int(std::wcstol(b,nullptr,10)):d,lo,hi);};
        sg.turn_deg_s=float(signed_key(L"saber01_gui_turn_deg_s",-50,-360,360)); // Negative = native workbench direction
        sg.pitch_deg=float(signed_key(L"saber01_gui_preview_pitch_deg",0,-180,180)); // Optional preview tilt
        sg.roll_deg=float(signed_key(L"saber01_gui_preview_roll_deg",0,-180,180));
        sg.dual_offset_m=float(std::clamp(int(GetPrivateProfileIntW(L"kja",L"saber01_gui_dual_offset_mm",45,ini)),0,200))/1000.f;
        for(int k=0;k<2;++k){wchar_t w[17]{};GetPrivateProfileStringW(L"kja",k?L"saber01_gui_layout_wb":L"saber01_gui_layout_cg",
                k?L"kjasbr_wb_p":L"kjasbr_cg_p",w,17,ini);char* out=k?sg.layout_wb:sg.layout_cg;
            for(int c=0;c<16;++c){out[c]=(w[c]>0&&w[c]<128)?char(w[c]):0;if(!w[c])break;}}
        // (R17 item 15): drag-rotate preview (degrees per full 3D-view width / height; signed; 0 = axis off).
        // square icons under non-uniform scaling, and what the chargen design does in the new game: globals = KJA_SBR_* save
        // globals (+003EBO_PC_*) once, with readback and the KJA_SBR_APPLIED marker.
        sg.drag_yaw_deg=float(signed_key(L"saber01_gui_drag_yaw_deg",360,-1080,1080));
        sg.drag_pitch_deg=float(signed_key(L"saber01_gui_drag_pitch_deg",120,-360,360));
        sg.max_pitch_deg=float(std::clamp(int(GetPrivateProfileIntW(L"kja",L"saber01_gui_max_pitch_deg",60,ini)),0,89));
        // roll=1 (default): each hilt spins continuously about its own long axis (roll_axis 0 x, 1 y, 2 z; the preview frame's long
        // turn_deg_s = speed and direction), and the mouse drag orbits the view
        // (yaw about Z, pitch about Y, start at display_yaw_deg, kept across hilt changes). Roll=0 = the SABERGUI02 turntable.

        sg.roll=GetPrivateProfileIntW(L"kja",L"saber01_gui_roll",1,ini)!=0;
        sg.roll_axis=std::clamp(int(GetPrivateProfileIntW(L"kja",L"saber01_gui_roll_axis",2,ini)),0,2); // Z = hilt axis
        sg.orbit_flip=GetPrivateProfileIntW(L"kja",L"saber01_gui_orbit_flip",0,ini)!=0;
        sg.display_yaw_deg=float(signed_key(L"saber01_gui_display_yaw_deg",0,-180,180));
        // The roll preview lays each saber
        // horizontal and centred and spins it only about its hilt axis. roll_deg_s = spin rate (+ = clockwise seen from the
        // pommel, negative reverses, 0 = still; turn_deg_s stays the roll=0 turntable rate); orbit_flip = view case B (use it if
        // the first live frame shows the saber VERTICAL); screen_roll_deg = extra rest turn about the line of sight.
        // view_dist_mm = camera-to-saber distance (0 = fit the whole saber to the view width, fit_margin_pct = 108 -> 92.6 %).
        sg.roll_deg_s=float(signed_key(L"saber01_gui_roll_deg_s",50,-360,360));
        sg.screen_roll_deg=float(signed_key(L"saber01_gui_screen_roll_deg",0,-180,180));
        sg.view_dist_m=float(std::clamp(int(GetPrivateProfileIntW(L"kja",L"saber01_gui_view_dist_mm",0,ini)),0,8000))/1000.f;
        sg.fit_margin=float(std::clamp(int(GetPrivateProfileIntW(L"kja",L"saber01_gui_fit_margin_pct",108,ini)),100,200))/100.f;
        sg.square_icons=GetPrivateProfileIntW(L"kja",L"saber01_gui_square_icons",1,ini)!=0;
        sg.apply_globals=GetPrivateProfileIntW(L"kja",L"saber01_gui_globals",1,ini)!=0;
        sg.apply_grant=GetPrivateProfileIntW(L"kja",L"saber01_gui_grant",0,ini)!=0;
        if(k1sb_story){sg.chargen=false;sg.apply_globals=false;sg.apply_grant=false;}
        kja_sabergui_native::report=[](const char* s){log("%s",s);};
        kja_sabergui_native::save_loaded=[]{return kja_form_native::save_load_flag();};
        log("SABERGUI02 saber01_gui=1 install=%d globals=%d grant=%d",int(kja_sabergui_native::install(game_thread,sg)),int(sg.apply_globals),int(sg.apply_grant));}
    else log("SABERGUI01 saber01_gui=0 (native chargen step list and workbench)");
    kja_flicker01::configure(GetPrivateProfileIntW(L"kja",L"saber01_gui_steady_blade",1,ini)!=0,game_thread,
        !std::strcmp(measured_exe_sha,EXPECTED_SHA),[](const char* s){log("%s",s);});
    if(!k1sb_story)kja_saber_gui_lifecycle_native::request(ini,game_thread,EXPECTED_SHA,[](const char* s){log("%s",s);});
    kja_outfit_lifecycle_native::request(ini,game_thread,true,[](const char* s){log("%s",s);});
    // The workbench's first screen gets a "Lightsaber" entry
    // that opens screen A in ANY save (old saves have no chargen design) and writes the design until the Atris scene begins.
    // The entry appears only after the write probe (distinct sentinels written and read back, originals restored and
    // confirmed) proved the global write route in this session.
    // DEFAULT OFF: [kja] saber01_gui_campaign=0 installs nothing. Needs SABERGUI02 installed (saber01_gui=1).
    if(k1sb_story||GetPrivateProfileIntW(L"kja",L"saber01_gui_campaign",0,ini))
        log("SABERGUI03 saber01_gui_campaign=1 install=%d",int(kja_sabergui_native::install_campaign()));
    else log("SABERGUI03 saber01_gui_campaign=0 (workbench selection stays native)");
    kja_sabergui_native::k1sb::enabled=k1sb_story;
    kja_sabergui_native::k1sb::scene_safe=[](uint32_t& pc,bool workshop)->bool {
        const auto s=kja_script::read();pc=polled_equipment.player_id;
        if(!kja_sabergui_native::g_sel.panel && _stricmp(output.module_name,"danm13"))return false;
        const unsigned reasons=(!native_enabled?1u:0u)|(!host.player_valid?2u:0u)|(s.fault?4u:0u)|
            (s.loading?8u:0u)|(s.no_world?16u:0u)|(s.server_dialogue?32u:0u)|(s.client_dialogue?64u:0u)|
            (s.cutscene?128u:0u)|(s.movie?256u:0u)|(s.stunt?512u:0u)|(s.approach?1024u:0u)|(s.party?2048u:0u)|
            (host.classic_round?4096u:0u)|(s.player_id!=pc?8192u:0u)|(kja_playdroid_native::controlled()?16384u:0u);
        static unsigned previousReasons=~0u;
        if(previousReasons!=reasons){
            previousReasons=reasons;
            log("ENCLAVESTORY168 scene reasons=%04x actor=%08x equipped=%08x",reasons,s.player_id,pc);
        }
        const auto effective=kja_sabergui_native::k1sb::workshop_reasons(reasons,workshop);
        static unsigned previousBypass=0;
        const unsigned bypass=reasons^effective;
        if(previousBypass!=bypass){
            previousBypass=bypass;
            log("SABERWORK184 workbench dialogue bypass=%04x remaining=%04x",bypass,effective);
        }
        return effective==0;
    };
    // Actual initialized game thread and retained measured EXE/site proof.
    // Qualify mode reads exact resources only. Neither switch waives publication.
    kja_sabergui_native::configure_rebuild_provider(game_thread,measured_exe_sha,
        GetPrivateProfileIntW(L"kja",L"saber_rebuild_enable",0,ini)!=0,
        GetPrivateProfileIntW(L"kja",L"saber_rebuild_qualify",0,ini)!=0);
    // Raw input races KOTOR's DirectInput registration (whoever registers last wins, the loser gets nothing).
    // Polling (GetAsyncKeyState + cursor re-centring) works in every launch, so raw input is opt-in.
    raw_input_requested=GetPrivateProfileIntW(L"kja",L"raw_input",0,ini)!=0;
    if(raw_input_requested){raw_thread=CreateThread(nullptr,0,input_thread,nullptr,0,nullptr);if(!raw_thread)log("raw input thread unavailable");}
    else log("input: polling (raw_input=0)");
    log("v004 exact EXE accepted; native=%d mask_keys=%d CombatMode=%u pose=%d schema=%08x crc=%08x",native_enabled,mask_keys,control.combat_mode,pose_stream.enabled,kja_pose::schema_id,kja_pose::asset_crc);
    log("FLOURISH03 native priority playback flags=0x4B motion-confirmed; v004z flourish=%d ignite=%d in=%.0fms out=%.0fms length=%.0fms gob_yaw_measured=%d",flourish_cfg.enabled,flourish_cfg.ignite,flourish_cfg.in_s*1000,flourish_cfg.out_s*1000,flourish_cfg.length_s*1000,gob_yaw_measured);
    // FLOURISH04 change 3; the FL segment detects the build with "FLOURISH04 custom=[12] ".
    log("FLOURISH04 custom=%d alt=%d audio=%d max=%.0fms; custom clip by loadout (single saber/short, one-handed blade, single pistol), stock row otherwise; body yaw latched while K2 shows",
        flourish_cfg.custom,int(flourish_cfg.custom_alt),int(flourish_cfg.custom_audio),flourish_cfg.max_s*1000);
}
}
extern "C" void __cdecl KjaConsole(const char* text) {
    if(!initialized||failed||!text)return;
    // The interpreter is also used by ASCII model loading. Accept only the
    // game-thread pending console line, never commands from resource parsing.
    // The pending flag is already cleared when the interpreter calls us; accept lines from the open console.
    if(GetCurrentThreadId()!=game_thread || !(*reinterpret_cast<uint32_t*>(0xa1b4e8)||*reinterpret_cast<uint32_t*>(0xa1b4f0)))return;
    size_t length=strnlen(text,256);if(length==256){log("command rejected: too long");return;}
    if(!strcmp(text,"hair observer status")){kja_s1_invocation::Status s;if(kja_s1_invocation::status(&s))log("JR01 S1 invocation-only enabled=%d faults=%llu observed=%llu actor_known=0 full_identity=0 model_resolver=0 recovery=0 hair_selection=0",int(s.enabled),static_cast<unsigned long long>(s.faults),static_cast<unsigned long long>(s.delivered));return;}
    if(!strcmp(text,"headtex status")){kja_headtex_native::status();return;}
    if(!strcmp(text,"stealth status")){kja_stealth_runtime::status();return;}
    if(!strcmp(text,"footstep status")){kja_footstep_native::status();return;}
    if(!strcmp(text,"keys")){const auto report=input01.report();log("%s",report.c_str());return;}
    if(!strcmp(text,"shield status")){kja_shield_native::status();return;}
    if(!strcmp(text,"testkit")){testkit_console=testkit_vk!=0;log("%s",testkit_vk?"TESTKIT01 queued from console":"TESTKIT01 disabled (testkit_vk=0)");return;}
    if(!strcmp(text,"baton status")){kja_baton_native::status(log);return;}
    if(!strcmp(text,"droidsnd status")){kja_droidsnd2_native::status();return;}
    if(!strcmp(text,"items status")){log("IT01 enabled=%d native=%d faulted=%d active=%d peer=%d token=%u pending=%d accepted=%u effects=%u cancelled=%u faults=%u",kja_item_runtime::enabled,kja_item_runtime::native,kja_item_runtime::faulted,kja_item_runtime::active,kja_item_runtime::peer,kja_item_runtime::pending.request.token,kja_item_runtime::pending.waiting,kja_item_runtime::accepted_count,kja_item_runtime::effects,kja_item_runtime::cancelled,kja_item_runtime::faults);grenade01_status();return;}
    if(!strcmp(text,"force on")){if(!force_gate.failed)force_gate.enabled=true;log("FP02 throw_gate enabled=%d failed=%d",force_gate.enabled,force_gate.failed);return;}
    if(!strcmp(text,"force off")){force_gate.enabled=false;log("FP02 throw_gate off (JA treats the request as stale after 250 ms: throw denied)");return;}
    if(!strcmp(text,"force status")){const kja_force::Shared* fs=force_gate.shared;
        log("FP02 throw_gate enabled=%d failed=%d mapped=%d k2_flags=%u epoch=%u actor=0x%08x known49=%d known4=%d item_mask=0x%x | ja frame=%u epoch=%u throw_rank=%u in_flight=%u",
            force_gate.enabled,force_gate.failed,fs!=nullptr,fs?fs->k2.flags:0u,fs?fs->k2.epoch:0u,fs?fs->k2.actor:0u,
            fs?int(kja_force::known(fs->k2,49)):0,fs?int(kja_force::known(fs->k2,4)):0,fs?fs->k2.item_mask:0u,
            fs?fs->ja.frame:0u,fs?fs->ja.epoch:0u,fs?fs->ja.ranks[0]:0u,fs?fs->ja.ranks[1]:0u);return;}
    if(!strcmp(text,"vfx on")){if(!vfx01.faulted)vfx01.enabled=true;log("VFX01 enabled=%d fault=%d",vfx01.enabled,vfx01.faulted);return;}
    if(!strcmp(text,"vfx off")){vfx01.enabled=false;log("VFX01 off");return;}
    if(!strcmp(text,"status"))fp19b_status(); // FP19B camera/mask counters, additive own line for C6 merge
    if(!strcmp(text,"status"))fphud02_status(); // Its own status line (own line: the shared status line is edited by other cards)
    if(!strcmp(text,"status"))kja_saberunlock::status(); // (R5): its status line (own line: the shared status line is edited by other cards)
    if(!strcmp(text,"status"))kja_bash03::status(); // Its own status line (same reason)
    if(!strcmp(text,"status"))kja_bashlive::status(); // Its own status line (same reason)
    if(!strcmp(text,"status"))kja_interact01::status(); // Its own status line (same reason)
    if(!strcmp(text,"status"))kja_mines01::status(); // Its own status line (same reason)
    if(!strcmp(text,"feedback status")){const auto& f=kja_fb::runtime;
        log("FX01 enabled=%d faults=%u played=%u skipped=%u effects=%u sounds=%u cooldown=%u parry_ms=%u",
            f.cfg.enabled,f.faults,f.played,f.skipped,f.effects,f.sounds,f.cfg.cooldown_ms,f.cfg.parry_ms);return;}
    if(!strcmp(text,"combat02 status")){log("COMBAT02 k2_deflection_only=%d body_impact_audio=%d",kja_blaster_native::combat01_k2_deflection_only,kja_fb::runtime.combat02_body_impact_audio);return;}
    if(!strcmp(text,"combat01 status")){log("COMBAT01 k2_deflection_only=%d impact_audio_owner=%d audio_deferred=%u",kja_blaster_native::combat01_k2_deflection_only,kja_fb::runtime.combat01_impact_audio_owner,kja_fb::runtime.combat01_audio_deferred);return;}
    if(!strcmp(text,"vfx status")){log("VFX01 enabled=%d fault=%d consumed=%u spawned=%u sounds=%u lost=%u rejected=%u epoch=%u",vfx01.enabled,vfx01.faulted,vfx01.consumed,vfx01.spawned,vfx01.sounds,vfx01.lost,vfx01.rejected,vfx01.epoch);return;}
    if(!strcmp(text,"peer stop")){peer05_console(2);return;}
    if(!strcmp(text,"peer restart")){peer05_console(4);return;}
    if(!strcmp(text,"status")){pose_status();peer05_status();module_rt.status();}
    if(mdcam13s1_console(text))return;
    if(!strncmp(text,"camdist",7)&&duelcam13o_console(text+7))return; // Kja camdist [metres|cm]
    if(!strcmp(text,"off")){gui03_set(false,"console");return;}
    if(!strcmp(text,"status")){cam03_status();fpv01_status();hud06_status();qs01_status();   fpv02_status();fpv06_status();fp1_status();fpweap02_status();droideye_status();fpvm01_status();heat01_status();  kja_hud02::status();kja_int03::status();kja_int03_hud::status();kja_int04_flow::status();kja_int04_hud::status();kja_doorbash::status();kja_bash02::status();
        log("INT04 authority leases=%u releases=%u release_forced=%u release_escalated=%u last_release_frames=%u resume_yaw=%u "
            "fallback_refused=%u retreat_commits=%u retreat_refusals=%u retreat_faults=%u heals=%u heal_syncs=%u toggles=%u "
            "handbacks=%u lease_draws=%u",control.leases,control.lease_releases,control.release_forced,control.release_escalated,
            control.last_release_frames,control.resume_yaw,control.fallback_refused,int04_retreat.commits,int04_retreat.refusals,
            kja_int04_retreat::faults,int04_stuck.heals,control.heal_syncs,int04_stuck.toggles,int04_stuck.handbacks,int04_lease_draws);log("status requested=%d active=%d native=%d header=%d owner=%u combat=%u raw_ready=%ld override=%d cam=(%.2f,%.2f,%.2f) camq=(%.4f,%.4f,%.4f,%.4f) fov=%.2f player=(%.2f,%.2f,%.2f)",control.requested,control.active,native_enabled,shared&&kja::header(*shared),output.player_owner,control.combat_mode,raw_ready,override_on,camera_observed.x,camera_observed.y,camera_observed.z,camera_q[0],camera_q[1],camera_q[2],camera_q[3],camera_fov,host.feet.x,host.feet.y,host.feet.z);return;}
    if(!strcmp(text,"on")){gui03_set(true,"console");return;}
    if(!strncmp(text,"combat ",7)){log("GUI03 Action/Classic option retired; use kja on|off (Live Combat)");return;}
    if(!shared||!kja::header(*shared)){log("command rejected: incompatible mapping");return;}
    kja_ja_block ack{};
    bool got_ack=kja::read(shared->ja,ack)&&kja::age_ms(ack.qpc,kja::now(),kja::frequency())<=KJA_STALE_MS;
    if(control.pending(output,got_ack?&ack:nullptr,kja::now(),kja::frequency())) {
        log("command rejected: prior JA command awaiting acknowledgement");return;
    }
    // Commands are JA console messages only, never native evaluation or shell execution.
    if(!strcmp(text,"tp")) {
        kja_vec3 p;float yaw;if(!player(p,yaw)){log("tp rejected: no player");return;}
        output.command=KJA_CMD_TELEPORT;output.command_pos_k2=p;output.command_yaw_k2=yaw;
    } else if(!strcmp(text,"reset")) output.command=KJA_CMD_RESET;
    else if(!strncmp(text,"exec ",5)&&length>5&&length-5<sizeof(output.command_text)) {
        output.command=KJA_CMD_EXEC;strcpy_s(output.command_text,text+5);
    } else {log("usage: kja on|off|status|tp|reset|exec <JA text up to 127 bytes>");return;}
    control.stamp_command(output,kja::now());control.external_pending=true;
    log("queued JA command=%u seq=%u",output.command,output.command_seq);
}
namespace {
// Fallback when raw input is unavailable (DirectInput already owns raw input in this process, error=2 on the first
// live run): poll the keyboard each frame and get mouse look by re-centring the OS cursor while kja is active.
bool mouse_primed=false,toggle_was=false;
void poll_input() {
    ua12_poll_completed_frame=0;
    if(devcon_capture()){clear_input();mouse_primed=false;toggle_was=false;pause_was=false;return;}
    if(InterlockedCompareExchange(&raw_ready,0,0))return;
    const bool fg=foreground();
    AcquireSRWLockExclusive(&input_lock);
    if(!fg){memset(keys,0,sizeof(keys));buttons=0;bind55::phys=0;mouse_primed=false;toggle_was=false;pause_was=false;}
    else {
        for(unsigned dik=1;dik<256;++dik) {
            UINT vk=MapVirtualKeyW((dik&0x7f)|((dik&0x80)?0xE000u:0u),MAPVK_VSC_TO_VK_EX);if(!vk)continue;
            const uint32_t mask=1u<<(dik&31);
            if(GetAsyncKeyState(int(vk))&0x8000)keys[dik>>5]|=mask;else keys[dik>>5]&=~mask;
        }
        const bool t=(GetAsyncKeyState(int(toggle_vk))&0x8000)!=0;
        if(t&&!toggle_was)InterlockedExchange(&toggle_pending,1);
        toggle_was=t;
        const bool pk=pause_vk&&(GetAsyncKeyState(int(pause_vk))&0x8000)!=0;
        if(pk&&!pause_was)InterlockedExchange(&pause_pending,1);
        pause_was=pk;
        bind55::phys=((GetAsyncKeyState(VK_LBUTTON)&0x8000)?1u:0u)|((GetAsyncKeyState(VK_RBUTTON)&0x8000)?2u:0u)|((GetAsyncKeyState(VK_MBUTTON)&0x8000)?4u:0u)|((GetAsyncKeyState(VK_XBUTTON1)&0x8000)?8u:0u)|((GetAsyncKeyState(VK_XBUTTON2)&0x8000)?16u:0u);
        buttons=bind55::logical();
        HWND w=static_cast<HWND>(InterlockedCompareExchangePointer(&game_window,nullptr,nullptr));RECT r{};
        if(fix13r_mouse_gate()&&(!fix13r_cursor_enabled||!InterlockedCompareExchange(&toggle_pending,0,0))&&control.active&&!classic_cursor&&!host.paused&&keymap.mouse_ja(input_context,5)&&w&&GetClientRect(w,&r)) { // FIX13R + INPUT01 + CM01
            POINT c{(r.right-r.left)/2,(r.bottom-r.top)/2},p{};ClientToScreen(w,&c);GetCursorPos(&p);
            if(mouse_primed){dx+=uint32_t(p.x-c.x);dy+=uint32_t(p.y-c.y);}
            SetCursorPos(c.x,c.y);mouse_primed=true;
        } else mouse_primed=false;
    }
    ReleaseSRWLockExclusive(&input_lock);
    if(GetCurrentThreadId()==game_thread){ua12_poll_foreground=fg;ua12_poll_completed_frame=frame;}
}
}
// (PARTIAL) Saber Throw acquisition gate ([kja] force_throw_gate, default 0; "kja force on|off|status"): publishes
// K2 acquisition of rows 49/4 (006BD9C0, affordability 0) + saber item mask to Local\KotorJABridge.Force.FP02.v2. Never sets
// NativeValidated/CostCommitted, never sends Begin: no K2 Force cast is authorized or paid. JA denies all Force without it.
// VFX01b weapon feedback ([kja] vfx01, default 0; "kja vfx on|off|status"): K2 ammunition-row bolts, muzzle
// flash, impact/deflect effects (visualeffects 4024/4023) and shot/impact sounds from JA fire/move/impact events.
// IT01 usable items (medpac/stim/shield self-use + JA-thrown grenades with K2 impact scripts); [kja] items_bridge.
// items_native (default 0, read once at startup); runtime detours 0x005B8000 + 0x0057B4C0; "kja items status".
// integrating): pose constraints (pose_runtime_v004.h constrain_throwanim): rotation-only finger joints, headhook rigid on
// torsoUpr_g (vanilla head socket); [kja] rigid_fingers, rigid_head, head_follow_pct, head_max_deg; "rig:" log 1/s.
// Action-mode HUD (vtable-swap hide of target actions/queue) + published-loadout revision fix.
// Saber gate on 0x007FE6C0 drops K2's own toggles of the player's sabers in Action mode.
// Saber powered-state resync vs K2's native saber toggles.
// Saber ring fix rewrites every entry recorded since the last fix (no stale trail fans).
// Middle-mouse pause injects K2's own Space press (server toggle reverted by the client).
// Lightsaber blade ring fix (PartLightsaber draws from a ring recorded before the JA pose).
// CB01 hostiles-only (native GetIsEnemy) + K2 d20 attack rolls; "combat: d20" log.
// Standalone hook calibration (DLG01 discards the pose cache on release). Finds rhand/LightsaberHook by Node name
// in the live body tree (FindPart semantics) and composes Part locals (Part+8, parent Part+0x3C) up to the root.

static uintptr_t find_part(uintptr_t part,const char* name,int depth){
    if(!part||depth>64)return 0;
    using GetName=const char*(__thiscall*)(void*);
    const uintptr_t node=*reinterpret_cast<uintptr_t*>(part+4);
    if(node){const char* n=reinterpret_cast<GetName>(0x44b350)(reinterpret_cast<void*>(node));if(n&&!_stricmp(n,name))return part;}
    const uint32_t kids=*reinterpret_cast<uint32_t*>(part+0x34);const uintptr_t arr=*reinterpret_cast<uintptr_t*>(part+0x30);
    if(kids>128||!arr)return 0;
    for(uint32_t i=0;i<kids;++i)if(uintptr_t r=find_part(*reinterpret_cast<uintptr_t*>(arr+i*4),name,depth+1))return r;
    return 0;
}
static kja_pose::T part_model(uintptr_t part){
    kja_pose::T m;int guard=0;
    while(part&&guard++<64){kja_pose::PartTRS l{};memcpy(&l,reinterpret_cast<void*>(part+8),sizeof(l));
        m=kja_pose::mul(kja_pose::from_native(l),m);part=*reinterpret_cast<uintptr_t*>(part+0x3c);}
    return m;
}
#include "fix13r_native_v004.inl" // Area-owned cursor and measured dancer bind repair
static bool hook_offset_live(kja_pose::T& off){
    const uintptr_t g=cal_gob;if(!g)return false;const uintptr_t root=*reinterpret_cast<uintptr_t*>(g+0x98); // last taken-over body
    const uintptr_t rh=find_part(root,"rhand",0),hk=find_part(root,"LightsaberHook",0);if(!rh||!hk)return false;
    off=kja_pose::mul(kja_pose::inverse(part_model(rh)),part_model(hk));return true;
}
// at once, with K2's ignite/retract animation, instead of waiting for the 15-frame resync.

static void flourish_saber_resync(){
    if(!player_saber_authority()||saber_power_state<0||!(polled_equipment.flags&KJA_EQUIP_VALID))return;
    auto saber_class=[](uint32_t c){return c==KJA_W_SABER||c==KJA_W_STAFF||c==KJA_W_SHORT;};
    __try{const uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);void* client=app?*reinterpret_cast<void**>(app+4):nullptr;
        using Client=uintptr_t(__thiscall*)(void*);const uintptr_t cc=client?reinterpret_cast<Client>(0x73f450)(client):0;
        if(!cc)return;const uintptr_t cl=reinterpret_cast<uintptr_t>(client);
        const int slots[2]={0x10,0x20};const uint32_t classes[2]={polled_equipment.right.weapon_class,polled_equipment.left.weapon_class};
        for(int k=0;k<2;++k){if(!saber_class(classes[k]))continue;
            const uint32_t id=reinterpret_cast<uint32_t(__thiscall*)(uintptr_t,int)>(0x76e610)(cc,slots[k]);
            const uintptr_t item=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(0x73f530)(cl,id);
            saber_owned_items[k]=item;
            if(item&&*reinterpret_cast<int*>(item+0x19c)!=saber_power_state){kja_saber_gate::call(item,saber_power_state,1);
                log("flourish: %s blade back to the JA state (%s)",k?"left":"right",saber_power_state?"on":"off");}}}
    __except(EXCEPTION_EXECUTE_HANDLER){log("flourish: saber resync fault");}
}
// FLOURISH04 change 7. Every reset outside step leaves one line ("X -> idle... by
// abort (why)"); logged only when a flourish was running, so the per-frame release_visuals callers cannot flood the log.
// const char* only: callers use __try.
static void flourish_stop_direct(){
    if(flourish_direct.active){const auto& d=flourish_direct.diagnostic;
        log("flourish: bones summary frames=%u moving=%u max_yaw_error=%.5f hold_yaw_span=%.5f",d.frames,d.moving_frames,d.max_yaw_error,d.have_hold?d.hold_max-d.hold_min:0.0);}
    kja_flourish::stop_direct(flourish_direct);
}
static void flourish_abort(const char* why){
    if(flourish.phase!=kja_flourish::idle||flourish_direct.active)
        log("flourish: %s -> idle w=%.2f by abort (%s) custom=%s direct=%d",kja_flourish::phase_name(flourish.phase),double(flourish.w),why,
            kja_flourish::custom_profile_name(flourish_direct.profile),int(flourish_direct.active));
    kja_flourish::reset(flourish);flourish_stop_direct();
}
#include "handoff_bridge_VERT02_v001.inl"
namespace {
#include "handoff_bridge_HANDOFF02_v001.inl" // Supersedes handoff_bridge_VERT05a_v001.inl (never include both): stall-aware ack window, reconnect backoff, honest fallback classes, auto-retry ([peer] handoff02, default 1)
#include "handoff_overlay_HANDOFF02_v001.inl" // Supersedes handoff_overlay_VERT05a_v001.inl (per-class message text)
#include "modcov_overlay_MODCOV01_v001.inl" // Coverage notice on the VERT05 overlay path + VERT05 waiting term
#include "livekeep_bridge_LIVEKEEP01_v001.inl" // LIVEKEEP01 lifecycle intent and existing overlay line
#include "jkaready13r_bridge_v003.inl"
#include "engine13s_bridge_v002.inl"
#include "jkaswitch13s1_bridge_v002.inl"
#include "party_bridge_PARTY02_v002.inl"
void peer05_console(int command){if(!peer05_worker.request(command))log("VERT05 peer command refused reason=busy");}
// One kit grant on the game thread at the KjaFrame boundary (VM idle). Every row and refusal is logged.
void testkit_run(){
    namespace tn=kja_testkit_native;
    kja_testkit::Context c{};
    c.enabled=testkit_vk!=0;c.native=native_enabled;c.game_thread=GetCurrentThreadId()==game_thread;c.foreground=host.foreground;
    c.player_valid=host.player_valid&&polled_equipment.player_id!=KJA_ITEM_NONE;
    // A MODRT01-held module is native K2 control, not a scene.
    // masked by that hold still refuses.
    c.dialogue=kja_testkit::dialogue_term(k2_scripted_scene,modrt_reason_injected,testkit_native_busy,host.scripted_reason);c.menu=host.gui;c.paused=host.paused;
    c.classic=control.combat_mode==KJA_COMBAT_CLASSIC||classic_gameplay||classic_cursor||host.classic_round;
    c.droid=kja_playdroid_native::controlled();
    tn::Vm vm{};const tn::Open open=c.player_valid?tn::open(vm):tn::Open::no_vm;
    c.vm_busy=open==tn::Open::busy;c.vm_ready=open==tn::Open::ok;
    const auto refusal=kja_testkit::gate(c);
    if(refusal!=kja_testkit::Refusal::ok){
        log("TESTKIT01 refused reason=%s vm=%d live=%d owner=%u module=%s",kja_testkit::name(refusal),int(open),
            int(control.active),output.player_owner,output.module_name);
        // Tell the player when they can act on it (VM idle and the handlers stock); otherwise log only.
        const auto why=kja_kit01::message_reason(refusal,k2_scripted_scene,host.paused,c.classic);
        if(kit01_cfg.messages&&kja_kit01::tell(why)&&open==tn::Open::ok&&kja_kit01_native::qualified(vm)){
            const auto text=kja_kit01::refusal_text(why,testkit_vk);
            log("KIT01 refusal message reason=%s sent=%d",kja_testkit::name(why),
                int(kja_kit01_native::message(vm,polled_equipment.player_id,text.c_str())));}
        return;}
    const uint32_t pc=polled_equipment.player_id;unsigned granted=0,present=0,missing=0,faults=0;
    log("TESTKIT01 begin player=%08x module=%s rows=%u live=%d owner=%u",pc,output.module_name,testkit_kit.count,
        int(control.active),output.player_owner);
    const bool kit01_native=kja_kit01_native::qualified(vm); // Messages + S1 need the stock handlers
    if(!kit01_native)log("KIT01 message/skill handlers not stock: no messages, no Stealth rank (grant unaffected)");
    {   tn::ItemInfo belt{},in_belt{};uint32_t belt_id=tn::invalid_object; // One-press semantics
        if(!tn::possessed(vm,pc,kja_kit01::belt_tag,belt)||!tn::in_slot(vm,tn::slot_belt,pc,belt_id)||!tn::item(belt_id,in_belt)){
            log("KIT01 fault op=already_given_check; kit stopped");return;}
        if(kja_kit01::already_given(belt.valid,in_belt.valid?in_belt.base:-1)){
            const bool sent=kit01_cfg.messages&&kit01_native&&kja_kit01_native::message(vm,pc,kja_kit01::already_text());
            log("KIT01 already given (possessed=%08x belt_slot=%08x base=%d) granted=0 message=%d",belt.valid?belt.id:0u,
                belt_id,in_belt.valid?in_belt.base:-1,int(sent));return;}}
    for(unsigned i=0;i<testkit_kit.count&&!faults;++i){const auto& row=testkit_kit.rows[i];
        tn::ItemInfo have{};
        if(!tn::possessed(vm,pc,row.tag,have)){++faults;log("TESTKIT01 fault op=possessed resref=%s tag=%s",row.resref,row.tag);break;}
        const int need=kja_testkit::top_up(row.target,have.valid?have.stack:0);
        if(!need){++present;log("TESTKIT01 present resref=%s why=\"%s\" item=%08x stack=%d charges=%d/%d base=%d target=%d",
            row.resref,row.why,have.id,have.stack,have.charges,have.max_charges,have.base,row.target);continue;}
        const int calls=row.per_unit?need:1,each=row.per_unit?1:need;
        for(int n=0;n<calls;++n){tn::ItemInfo got{};
            if(!tn::create(vm,row.resref,pc,each,testkit_hide,got)){++faults;
                log("TESTKIT01 fault op=create resref=%s stack=%d; kit stopped",row.resref,each);break;}
            if(!got.valid){++missing;log("TESTKIT01 grant MISSING resref=%s stack=%d (no such template or not acquired)",row.resref,each);break;}
            ++granted;log("TESTKIT01 grant resref=%s why=\"%s\" item=%08x requested=%d stack=%d charges=%d/%d base=%d",
                row.resref,row.why,got.id,each,got.stack,got.charges,got.max_charges,got.base);}
    }
    uint32_t slot[4]{tn::invalid_object,tn::invalid_object,tn::invalid_object,tn::invalid_object};
    static const int slots[4]={tn::slot_body,tn::slot_left_arm,tn::slot_right_arm,tn::slot_belt};
    for(int k=0;k<4&&!faults;++k)if(!tn::in_slot(vm,slots[k],pc,slot[k])){++faults;log("TESTKIT01 fault op=in_slot slot=%d",slots[k]);}
    log("TESTKIT01 done player=%08x granted=%u present=%u missing=%u faults=%u equipped body=%08x left_arm=%08x right_arm=%08x belt=%08x"
        " (equip through the native inventory; shields/stealth via pause + native quickbar)",
        pc,granted,present,missing,faults,slot[0],slot[1],slot[2],slot[3]);
    int rank=-1,added=0; // S1, +1 Stealth rank only from 0, only after a clean first grant
    if(!faults&&!missing&&kit01_native&&kit01_cfg.stealth_rank){
        if(!kja_kit01_native::rank_base(vm,kja_kit01::skill_stealth,pc,rank))log("KIT01 fault op=rank_base");
        else if((added=kja_kit01::stealth_ranks_to_add(true,rank))>0){int after=-1;
            if(kja_kit01_native::adjust_skill(vm,pc,kja_kit01::skill_stealth,added)
                &&kja_kit01_native::rank_base(vm,kja_kit01::skill_stealth,pc,after)&&after==rank+added)
                log("KIT01 stealth rank %d -> %d (S1, test character only)",rank,after);
            else{log("KIT01 stealth rank add FAILED before=%d after=%d",rank,after);added=0;}}
        else log("KIT01 stealth rank %d kept (S1 adds only from 0)",rank);}
    if(kit01_cfg.messages&&kit01_native){const auto text=kja_kit01::grant_text(granted,present,faults+missing,added);
        log("KIT01 grant message sent=%d",int(kja_kit01_native::message(vm,pc,text.c_str())));}
}
// (R17 item 15 "it needs to function"): the chargen lightsaber design, armed by the native Play wrapper, is
// applied ONCE in the new game at this KjaFrame boundary: KJA_SBR_* save globals first (any controlled creature), then
// [kja] saber01_gui_grant=1) the designed item(s) into the Exile's inventory through TESTKIT01's CreateItemOnObject route.
// Same gate as TESTKIT01 except: no foreground/key requirement, Classic mode allowed (only a Classic round in flight waits).
// and the droid term is passed separately (globals may run in the T3-M4 prologue; the grant waits for the Exile).
bool trabort_run(){
    // Full executable hash already passed at bridge initialization.
    kja_trabort::Input i;i.now=GetTickCount64();i.player=polled_equipment.player_id;i.area=combat_stream.state.area_id;
    i.enabled=trabort_enabled&&native_enabled;i.exact=true;i.thread=GetCurrentThreadId()==game_thread;
    i.module=_stricmp(output.module_name,"101per")==0;
    if(!i.enabled||!i.module)return kja_trabort_native::frame(game_thread,i,log);
    // Refresh after earlier native jobs; no menu/dialogue/load state is reused.
    const auto scene=kja_script::read();
    bool saved=true;__try{saved=kja_form_native::save_load_flag();}
    __except(EXCEPTION_EXECUTE_HANDLER){saved=true;}
    i.loading=scene.loading||scene.no_world||saved;
    i.player_valid=host.player_valid&&scene.player_id==i.player&&combat_stream.state.player_id==i.player;
    i.alive=combat_stream.state.player_hp>0;i.paused=host.paused||scene.pause;i.gui=host.gui||scene.gui||scene.party;
    i.scripted=scene.fault||scene.server_dialogue||scene.client_dialogue||scene.cutscene||scene.movie||scene.stunt||scene.approach||
        kja_testkit::dialogue_term(k2_scripted_scene,modrt_reason_injected,testkit_native_busy,host.scripted_reason);
    i.classic_round=host.classic_round;
    return kja_trabort_native::frame(game_thread,i,log);
}
#include "k1outfit_native_v004.inl"

#include "scene_guard352_native.inl"
// Inert (constant, not a setting). It kept JKA mode off on any level where one object had a queued action.
constexpr bool scene352_on=false;
bool scene352_passive() {
    if(!scene352_on) return false;
    return !initialized || failed || !native_enabled || GetCurrentThreadId()!=game_thread ||
        scene352_native::gate.held() || scene352_native::reading;
}

void scene352_focus_lost() {
    if(!scene352_on) return;
    if (initialized && native_enabled && GetCurrentThreadId()==game_thread)
        scene352_revoke(false);
}
bool scene352_input_hold() {
    if(!scene352_on) return false;
    if(scene352_passive()) return true;
    const auto now=GetTickCount64();
    const auto& g=scene352_native::gate;
    if (!g.observed || now<g.last || now-g.last>scene352::Guard::max_gap_ms) {
        scene352_revoke(false);
        return true;
    }
    scene352_native::Native n;
    const auto s=kja_script::read();
    n.facts.reason=scene352_native::inspect(s,n);
    if(n.facts.reason==scene352::Why::clear && !(n.facts.world!=scene352_native::gate.world)) return false;
    scene352_revoke(false);
    return true;
}
void scene352_publish() {
    // A fresh seqlock packet contains no previous input, commands, loadout or pose.
    kja_k2_block idle{};
    idle.frame=frame; idle.qpc=kja::now(); idle.combat_mode=control.combat_mode;
    idle.player_owner=KJA_OWNER_K2; idle.command=KJA_CMD_NONE; idle.flags=KJA_K2_RUNNING|KJA_K2_GUI_OPEN;
    strcpy_s(idle.module_name,scene352_native::last_module);
    kja_script_state state{KJA_SCRIPT_TAG,KJA_SCRIPT_BLOCKED|KJA_SCRIPT_OBSERVER352,
                           KJA_SCRIPT_RESUME,control.script_epoch};
    kja_put_script(&idle,&state);
    if(shared && kja::header(*shared)) kja::write(shared->k2,idle);
}
void scene352_begin_grant() {
    if(InterlockedCompareExchange(&scene352_granted,0,0)) return;
    AcquireSRWLockExclusive(&input_lock);
    memset(keys,0,sizeof(keys));
    buttons=0;
    mouse_totals.baseline=false;
    mouse_primed=false;
    toggle_was=(GetAsyncKeyState(int(toggle_vk))&0x8000)!=0;
    pause_was=pause_vk && (GetAsyncKeyState(int(pause_vk))&0x8000)!=0;
    InterlockedExchange(&toggle_pending,0);
    InterlockedExchange(&pause_pending,0);
    InterlockedExchange(&scene352_granted,1);
    ReleaseSRWLockExclusive(&input_lock);
}
void scene352_yield() {
    if(!InterlockedExchange(&scene352_granted,0)) return;
    mouse_primed=false;
    scene352_publish();
    kja_handoff_hooks::pause_pending=false;
    kja_handoff_hooks::event_pending=false;
    int04_toggle_phase=0;
    int04_heal_frames=0;
    if (scene_safe_npcs_owned()) scene_safe_release_npcs(KJA_NPC_R_SCRIPTED);
    if (handoff.managed || control.active || control.motion.active || party02.pending ||
        classic_gameplay || output.player_owner==KJA_OWNER_JA) {
        party02.pending=false;
        // Retire leases once, before the native original. Never negotiate an off-placement.
        k1intro_native_scene(HandoffReason::dialogue,host,output);
        classic_gameplay=classic_cursor=classic_hold_queue=false;
    }
    control.active=false; control.synced=false; control.need_sync=true;
    if(peer05_attempt.pending) peer05_result("cancelled","native-scene");
    handoff.tx.cancel(); handoff.cancel_resume();
    handoff.off_pending=false; handoff.managed=false;
    control.external_pending=false;
    handoff.tx.request.reserved=0;
    handoff.invalidate(); // retire the published sidecar token, including same-area scenes
    if(module_rt.enabled && module_rt.kind==kja_modrt::Kind::manifest && !module_rt.terminal) {
        module_rt.renew("native-scene",module_rt.clock_ms());
        module_rt.armed=false;
        module_rt.engaged_epoch=0;
        module_rt.have_stable=false;
    }
    input_context=kja::InputContext::gui;
    // Retire transport and pending edge requests. Native DirectInput buffers remain untouched.
    InterlockedExchange(&mouse_mask_live,0); InterlockedExchange(&pause02_fp,0);
    InterlockedExchange(&pause_pending,0); InterlockedExchange(&k2_space_inject,0);
    jkaready13r_cancel_pending("native-scene");
    scene352_publish();
}
void scene352_revoke(bool world) {
    if(!scene352_on) return;
    const bool granted=!scene352_native::gate.held();
    scene352_native::gate.interrupt(world);
    if(granted) scene352_yield();
}
bool scene352_consumer(unsigned site,const uint32_t* args) {
    if(!scene352_on) return false;
    if (!initialized || failed || GetCurrentThreadId()!=game_thread) return true;
    const bool world=site==1 || site==3 || site==11;
    const bool native=world || site<=5 || site==12 || (site==6 && args[0]==1) ||
        (site==9 && args[0]) || (site==7 && (args[1]&2)) || (site==8 && args[1]==1) ||
        (site==10 && args[1] && (args[0]==239 || kja_handoff_hooks::event_reason(args[0])!=HandoffReason::none));
    if (native) {
        scene352_revoke(world);
        return true;
    }
    return scene352_passive();
}
void scene352_native_frame() {
    if(forcewheel50::capturing||forcewheel50::resume_at)forcewheel50::stop("native_scene");
    using namespace scene352_native;
    static uint32_t retired=~0u, last_visit=~0u;
    if (!native_enabled) return;
    if(retired!=gate.scene) {
        retired=gate.scene;
        scene352_yield();
        if(last_visit!=gate.visit) { module_rt.boundary("native-scene"); last_visit=gate.visit; }
        kja_modrt::Frame f{}; f.frame=frame; f.qpc=kja::now();
        module_rt.publish_empty(f);
    }
    scene352_publish();
    // Preserve 331's accounting of the current native module while arming is suspended.
    // enter classifies a module locally. begin/tick/arm are not called here.
    if(gate.world.module && gate.world.area && !module_rt.module[0] && last_module[0]) {
        kja_modrt::Frame f{};
        const auto id=last_area;
        module_rt.enter(last_module,id,f);
    }
    host.foreground=foreground();
    host.player_valid=gate.world.area!=0;
}

void sabergui_apply_run(){
    kja_sabergui_native::campaign_poll(output.module_name); // Save-load drop + re-read on module change
    if(kja_sabergui_native::k1sb::enabled){kja_sabergui_native::k1sb::frame();return;}
    const bool chargen_pending=kja_sabergui_native::apply_pending(),campaign_pending=kja_sabergui_native::campaign_wants_vm();
    if(!chargen_pending&&!campaign_pending)return;
    namespace tn=kja_testkit_native;
    kja_testkit::Context c{};
    c.enabled=true;c.native=native_enabled;c.game_thread=GetCurrentThreadId()==game_thread;c.foreground=true;
    c.player_valid=host.player_valid&&polled_equipment.player_id!=KJA_ITEM_NONE;
    c.dialogue=kja_testkit::dialogue_term(k2_scripted_scene,modrt_reason_injected,testkit_native_busy,host.scripted_reason);c.menu=host.gui;c.paused=host.paused;
    c.classic=host.classic_round;c.droid=false;
    tn::Vm vm{};const tn::Open open=c.player_valid?tn::open(vm):tn::Open::no_vm;
    c.vm_busy=open==tn::Open::busy;c.vm_ready=open==tn::Open::ok;
    if(chargen_pending){kja_sabergui_native::apply_frame(kja_testkit::gate(c),vm,polled_equipment.player_id,!kja_playdroid_native::controlled(),output.module_name);return;}
    kja_sabergui_native::campaign_frame(kja_testkit::gate(c),vm,output.module_name,polled_equipment.player_id,!kja_playdroid_native::controlled()); // One VM job per frame
}
}
// PERF106 PERF01: the exported hook targets are thin wrappers so the breadcrumbs need no RAII inside the SEH bodies.
// One K2 cycle = KjaFrame (after the server tick) -> K2 native -> render hooks -> K2 native (render, swap, next tick).
namespace { void fp327_edge(); }
// the fight"). His log: 106 force points -> 1 after a held saber throw, one push (20) and one heal (31); K2's own regeneration in
// combat is about 1 point per 4 s, so every later cast was refused (INPUT02 reason=cost). While JA drives the player in action mode the
// points also come back in real time, as in Jedi Academy: [kja] forceregen41_pct_per_s
// of the native maximum (CalculateMaxForcePoints 0x57ECA0) per second, after forceregen41_delay_ms (default 500, JA's regeneration
// debounce) without spending. Only the current points (stats +0x130) are raised, never above the pool.
// just stay depleted"): his KOTOR I character (Soldier 2 / Jedi 1) has a native maximum of 9 and began with 600 from the prepared
// save, so the refill up to the native maximum gave nothing back. The pool that refills is max(native maximum.
// [kja] forceregen41_min_pool, default 100 = Jedi Academy's pool), only when the native maximum is above 0 (a Force user).


namespace kja_forceregen41 {
static int pct=-1,delay_ms=500,max_fp=0,last_total=-1,min_pool=100;static uint64_t last_qpc=0,hold_until=0,log_qpc=0;static double carry=0;
static uint32_t last_id=0xffffffffu;static unsigned given=0,max_age=0;
static void frame(bool live,uint32_t id){
    if(pct<0){wchar_t ini[MAX_PATH];path(ini,L"kja_bridge.ini");
        pct=std::clamp(int(GetPrivateProfileIntW(L"kja",L"forceregen41_pct_per_s",5,ini)),0,100);
        delay_ms=std::clamp(int(GetPrivateProfileIntW(L"kja",L"forceregen41_delay_ms",500,ini)),0,10000);
        min_pool=std::clamp(int(GetPrivateProfileIntW(L"kja",L"forceregen41_min_pool",100,ini)),0,2000);
        log("FORCEREGEN41 pct_per_s=%d delay_ms=%d min_pool=%d code_default=5 (FORCEREGEN56)",pct,delay_ms,min_pool);}
    const uint64_t now=kja::now(),hz=kja::frequency();
    const double dt=last_qpc&&now>last_qpc&&hz?double(now-last_qpc)/double(hz):0;last_qpc=now;
    if(!pct||!live){carry=0;last_total=-1;return;}
    __try{
        const uintptr_t srv=kja_cb_native::server();const uintptr_t pc=srv?kja_cb_native::creature(srv,id):0;
        const uintptr_t stats=pc&&kja_cb_native::hp(pc)>0?kja_cb_native::field<uintptr_t>(pc,0x1198):0;
        if(!stats){carry=0;last_total=-1;return;}
        if(id!=last_id){last_id=id;last_total=-1;carry=0;max_age=0;max_fp=0;}
        if(!max_fp||++max_age>=30){max_age=0;max_fp=int(reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x57eca0)(pc));}
        const int cur=kja_cb_native::field<int16_t>(stats,0x130),tmp=kja_cb_native::field<int16_t>(stats,0x132);
        if(cur<0||tmp<0||max_fp<=0||max_fp>30000){carry=0;last_total=-1;return;}
        if(last_total>=0&&cur+tmp<last_total){hold_until=now+uint64_t(delay_ms)*hz/1000;carry=0;} // spent: wait before regenerating
        const int pool=(std::max)(max_fp,min_pool);
        int next=cur;
        if(cur>=pool)carry=0;
        else if(now>=hold_until&&dt>0&&dt<.25){
            carry+=double(pool)*pct/100.0*dt;
            const int add=(std::min)(int(carry),pool-cur);
            if(add>0){carry-=add;next=cur+add;kja_cb_native::field<int16_t>(stats,0x130)=int16_t(next);given+=unsigned(add);}
        }
        last_total=next+tmp;
        if(given&&now-log_qpc>=hz*10){log_qpc=now;log("FORCEREGEN41 given=%u fp=%d/%d pool=%d temporary=%d",given,next,max_fp,pool,tmp);given=0;}
    }__except(EXCEPTION_EXECUTE_HANDLER){pct=0;log("FORCEREGEN41 fault; off");}
}
}
static void KjaFrameBody();
#include "packstall241_host_v001.inl"
static void perf01_frame_edge() {
    namespace pf=kja_perf106::perf01;const uint64_t t=pf::now();char line[768];
    char state[96];snprintf(state,sizeof(state),"live=%d req=%d paused=%d gui=%d owner=%u",int(control.active),int(control.requested),
        int(host.paused),int(host.gui),unsigned(output.player_owner));
    {char line61[640];if(perf61::add(t,control.active!=0,host.paused!=0,host.gui!=0,line61,sizeof(line61)))log("%s",line61);} // Before PERF01 resets the frame
    if(pf::finish(t,line,sizeof(line),state))log("%s",line);
    pf::begin(t,frame+1);
}
#include "ua_frame_bridge_UA12_v002.inl"
#include "devcon_runtime_DEVCON01_v001.inl"
#include "mdmove13s1_bridge_v002.inl"
#include "formstance_native_FORMSTANCE01_v006.inl"
static void scene352_on_script(uintptr_t vm,uintptr_t caller,const uintptr_t* args) {
    scene352_revoke(false);
    if(campaignScriptObserver) campaignScriptObserver(vm,caller,args);
}
static void scene352_register_vm() {
    if (!campaignScriptObserverPending) return;
    if (!devcon_configured) devcon_configure();
    // The console verifies the stock script service at its first safe frame.
    // Register campaign notifications after all first-frame console checks.
    if (!campaignScriptObserverPending || !initialized || failed ||
        GetCurrentThreadId() != game_thread || !devcon_configured) return;
    campaignScriptObserverPending = false;
    // The script waits inside the flight call, so nothing else presents frames: draw the loading art ourselves (10 per second).
    DisableProcessWindowsGhosting();
    kja::taris_return181::heldFrame = +[]() {
        MSG message{};
        constexpr UINT ranges[][2] = {{WM_INPUT,WM_INPUT},{WM_KEYFIRST,WM_KEYLAST},{WM_MOUSEFIRST,WM_MOUSELAST}};
        for (const auto& range : ranges)
            for (int n = 0; n < 128 && PeekMessageW(&message,nullptr,range[0],range[1],PM_REMOVE); ++n)
                if (message.message == WM_INPUT) DefWindowProcW(message.hwnd,message.message,message.wParam,message.lParam);
        const auto gameWindow = static_cast<HWND>(InterlockedCompareExchangePointer(&game_window, nullptr, nullptr));
        RECT area{};
        if (gameWindow && GetForegroundWindow() == gameWindow && GetClientRect(gameWindow,&area)) {
            MapWindowPoints(gameWindow,nullptr,reinterpret_cast<POINT*>(&area),2);
            ClipCursor(&area); // Windows drops it by itself when another window comes to the front
        }
        static ULONGLONG last = 0;
        const auto now = GetTickCount64();
        if (now - last < 100) return;
        last = now;
        if (!kja::space_window251::loadingPass()) return;
        spacewindow251_draw_loading();
        const auto dc = wglGetCurrentDC();
        if (dc) SwapBuffers(dc);
    };
    kja::space_hold355::frame = kja::taris_return181::heldFrame;
    wchar_t ini[MAX_PATH];
    path(ini, L"kja_bridge.ini");
    sblive02::configure(ini, measured_exe_sha, game_thread, true, log, scene352_on_script);
}
static void tick_console_and_campaign_services() {
    crash354::mark(frame,crash354::console);
    devcon_tick();
    if (initialized && !failed && GetCurrentThreadId() == game_thread)
        kja::taris_return181::tickDeparture();
    if (initialized && !failed && GetCurrentThreadId() == game_thread) spacewindow251_draw_loading();

}
extern "C" void __cdecl KjaFrame() {
    kill364::FrameScope killFrame;
    crash354::ReturnToRetail exit_stage(frame);
    if (!initialized) initialize();
    if (failed || GetCurrentThreadId()!=game_thread) return;
    if (!native_enabled) return;
    InterlockedExchangePointer(&game_window,*reinterpret_cast<PVOID*>(0xa1b484));
    const kja_hud::HudOne62Frame hudone62_frame{frame};
    scene352_register_vm();
    bool native_input_down=pause02_mouse.k2_held!=0;
    if(scene352_native::gate.held() && !native_input_down) {
        for(unsigned key=0;key<256;++key) {
            if(input01_filter.held[key]==int(key)) { native_input_down=true; break; }
        }
    }
    if(scene352_on) scene352_native::observe(native_input_down);
    if(!scene352_passive()) scene352_begin_grant();
    if (scene352_passive()) {
        ++frame;
        if(kja_hud::hudone62_enabled)kja_hud::hudone62_present(frame,false,"scene");
        scene352_native_frame();
        sbcampaign01::callbacks.tick(GetTickCount64());
        kja::taris_return181::tickDeparture();
        return;
    }
    if (kja_overlay::needs_bridge_log()) log("[KJA] overlay_guard declined Discord overlay DLL");
    const uint32_t ua_before=frame;
    const bool measure=initialized && !failed && GetCurrentThreadId()==game_thread;
    if(measure)packstall241::edge(frame+1);
    if(kja_perf106::perf01::on)perf01_frame_edge();
    if(measure)packstall241::boundary(packstall241::frame_start);
    KjaFrameBody();
    if(kja_perf106::perf01::on)kja_perf106::perf01::cur.end=kja_perf106::perf01::now();
    if(scene352_passive()) return;
    ua12_observe(ua_before);
    tick_console_and_campaign_services();kill364::mark("return_to_native");
    if(measure)packstall241::boundary(packstall241::native_gap);
}
static void KjaFrameBody() {
    if(!initialized)initialize();if(failed)return;++frame;
    iowarm47::tick(); // Once per frame
    crash354::mark(frame,crash354::start);
    if (fp327::owner_thread) fp327_edge();
    {kja_bink01::Record br;LONG bn=0; // Movie-end summaries guarded on K2's movie thread, logged here on the game thread
     while(kja_bink01::next(br,bn))log("BINK01 summary n=%ld action=%s bytes=%u io_ms=%u rate_mbps=%u frame=%u/%u code=%08x",bn,
         kja_bink01::action_name(br.action),br.bytes,br.io_ms,kja_bink01::read_speed_mbps(br.bytes,br.io_ms),br.frame_num,br.frames,br.code);}
    if(blaster02_telemetry){kja_blaster02::Sample s;
        if(blaster02_frames.step(double(kja::now())/double(kja::frequency()),s))
            log("BLASTER02 slow_frame side=k2 ms=%.2f phase=%s weapon=%u suppressed=%u over100=%u",s.ms,
                kja_blaster02::phase_name(s.phase),s.weapon,s.suppressed,s.over100);}

    packstall241::boundary(packstall241::input);
    dlgpose13s_finish(); // restore outgoing values before native Animate, including unkeyed channels
    peer05_overlay_restore();
    fpcont01_sample_render();
    release_camera(); // Render transaction ends before native camera/animation updates.
    const bool playdroid_previous_pose=pose_stream.ready&&pose_stream.cache.map;
    const uint32_t playdroid_previous_player=kja_playdroid_native::sample.player;
    // Release our unchanged bytes before native Animate, including unkeyed nodes.
    __try {pose_stream.finish(true);}
    __except(EXCEPTION_EXECUTE_HANDLER){pose_stream.ready=false;pose_stream.faulted=true;log("pose restore fault; pose disabled");}
    // This function executes only via the post-render game-thread detour.
    InterlockedExchangePointer(&game_window,*reinterpret_cast<PVOID*>(0xa1b484));
    mouse_filter_install(*reinterpret_cast<HWND*>(0xa1b484));
    pause02_live((fix13r_mouse_gate()&&control.active&&!classic_cursor&&!host.paused&&keymap.mouse_ja(input_context,5))?1:0); // FIX13R + PAUSE02: 0->1 edge releases a stranded RMB
    if(!registered_console && *reinterpret_cast<uint32_t*>(0xa30820)<16384) {
        // The game frees console entries at exit, so allocate with game new (0x00919723), not static storage.
        void* console_object=reinterpret_cast<void*(__cdecl*)(size_t)>(0x919723)(84);
        using Ctor=void*(__thiscall*)(void*,const char*,void(__cdecl*)(const char*));
        reinterpret_cast<Ctor>(0x475870)(console_object,"kja",KjaS1ConsoleGateV1);registered_console=true;log("console registered");
    }
    crash354::mark(frame,crash354::input);
    poll_input();
    sbcampaign01::callbacks.tick(GetTickCount64());
    md13s1_pad_poll(); // input adapter only; existing toggle owner follows
    packstall241::boundary(packstall241::player);
    kja_perf106::perf01::mark(1);
    if(!devcon_capture()&&InterlockedCompareExchange(&raw_ready,0,0)){
        const bool pk=foreground()&&pause_vk&&(GetAsyncKeyState(int(pause_vk))&0x8000)!=0;
        if(pk&&!pause_was)InterlockedExchange(&pause_pending,1);pause_was=pk;
    }
    if(InterlockedExchange(&toggle_pending,0)) {
        gui03_set(!gui03_read(),"F10");int04_toggle_phase=0;
    }

    if(int04_toggle_phase==1)int04_toggle_phase=gui03_read()&&gui03_set(false,"INT04 unstick")?2:0;
    else if(int04_toggle_phase==2){int04_toggle_phase=0;gui03_set(true,"INT04 unstick");}
    if(raw_thread && WaitForSingleObject(raw_thread,0)==WAIT_OBJECT_0) {
        DWORD code=0;GetExitCodeThread(raw_thread,&code);log("raw input stopped/unavailable error=%lu",code);
        CloseHandle(raw_thread);raw_thread=nullptr;
    }
    output.frame=frame;output.qpc=kja::now();
    win01_frame(*reinterpret_cast<HWND*>(0xa1b484)); // Frameless placement; returns at once when window_borderless=0
    hud06_frame(*reinterpret_cast<HWND*>(0xa1b484)); // Bottom HUD groups above the taskbar; returns at once when hud_fit_work_area=0
    const uint32_t party02_previous_area=handoff.actor.area;
    {wchar_t rules[MAX_PATH];path(rules,L"kja_jump_rules.ini");handoff.sample(rules);if(handoff.enabled)kja_handoff_hooks::pump(handoff.epoch);}
    host={};host.foreground=foreground();host.native_qualified=native_enabled;
    auto scripted=kja_script::read();
    scene_safe_sample(scripted);
    if (scene352_passive()) return;
    console01_god_frame(); // Reassert the native lease before any incoming combat this frame
    // Keys shared with a replaced K2 movement action must dispatch by logical action ID, not by synthetic DIK.
    // Otherwise A=Equip would also fire the old camera-left action. Sample every frame, including GUI/focus loss.
    const int native_context=control.combat_mode==KJA_COMBAT_CLASSIC?kja_input::Classic:kja_input::Action;
    for(unsigned k=1;k<256;++k){
        bool down=false;AcquireSRWLockShared(&input_lock);down=kja::bit(keys,k);ReleaseSRWLockShared(&input_lock);
        const int event=input01.native_action[native_context][k];
        const bool first=!input01_native_was[k];
        const bool repeat=input01_repeat_at[k]&&output.qpc>=input01_repeat_at[k];
        if(down&&(first||repeat)&&event>=0&&input01.owners[native_context][k]==kja_input::K2
            &&scene_safe_guard.decision.allows()&&control.active&&host.foreground&&!kja_script::reason(scripted,true)
            &&!holster13s1::claims_native(k,scripted)){
            if(!kja_interact::dispatch(unsigned(event))){handoff_off();log("INPUT01 native action dispatch fault; K2 retains control");}
            scripted=kja_script::read();
            const unsigned delay=input01.repeat_ms(event,first);
            input01_repeat_at[k]=delay?output.qpc+uint64_t(delay)*kja::frequency()/1000:0;
        }
        if(!down||!control.active||kja_script::reason(scripted,true))input01_repeat_at[k]=0;
        input01_native_was[k]=down;
    }
    kja_intfix03::tick_flourish(scripted);
    kja_intfix03::observe_use(scripted);
    talk355(scripted);
    if(kja_intfix01::enabled) {
        const bool entry_allows=kja_playfix_scene::repair_approach(
            module_rt.enabled&&module_rt.module[0],module_rt.settled);
        const bool watch=entry_allows&&native_enabled&&host.foreground&&!devcon_capture()&&!kja_int04_flow::held();
        const auto current=watch?kja_intfix01::inspect(scripted):kja_intfix01::NativeApproach{};
        kja_intfix01::Ages ages;
        if(kja_intfix01::watchdog.step(current.sample,GetTickCount64(),ages)) {
            kja_intfix01::watchdog.attempted=true;
            if(kja_intfix01::clear(current)) {
                log("INTFIX01 stale approach cleared actor=%08x area=%08x approach_ms=%llu empty_ms=%llu still_ms=%llu empty_frames=%u requested=%d",
                    current.sample.actor,current.sample.area,ages.approach_ms,ages.empty_ms,ages.still_ms,ages.empty_frames,int(control.requested));
                scripted=kja_script::read();
                kja_intfix03::retry_after_clear(scripted);
            } else {
                kja_intfix01::enabled=false;
                log("INTFIX01 stale approach clear refused; watchdog disabled");
            }
        }
    }
    k2_scripted_scene=scripted.server_dialogue||scripted.client_dialogue||scripted.cutscene||scripted.movie||scripted.stunt||scripted.approach;
    kja_self_attack_native::area_entry(scripted.loading||scripted.no_world||scripted.fault);
    host.gui=scripted.gui||scripted.pause||scripted.party||scripted.loading||devcon_capture();
    // K2's client pause mask, *(client+4)+0x1CC (readers 0x00784420/0x00784440; bit 1 = player pause, bit 2 = focus
    // pause set by 0x0040BC40). Any pause, including the menus that pause the game, is full KOTOR mode.
    {uint8_t mask=0;__try{const uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4),client=app?*reinterpret_cast<uintptr_t*>(app+4):0,
        internal=client?*reinterpret_cast<uintptr_t*>(client+4):0;if(internal)mask=*reinterpret_cast<uint8_t*>(internal+0x1cc);}
     __except(EXCEPTION_EXECUTE_HANDLER){mask=0;}
     host.paused=mask!=0;if(mask!=last_pause_mask){log("pause: mask %u -> %u",unsigned(last_pause_mask),unsigned(mask));last_pause_mask=mask;}}
    // Clear before any later early return; owner/context boundary
    // below still runs on the ordinary path. No deferred presentation on resume.
    if(host.paused||host.gui||!control.active||!control.requested||output.player_owner!=KJA_OWNER_JA)
        sabervfx03::clear(kja::now());
    if(InterlockedExchange(&pause_pending,0)&&control.requested&&host.foreground&&!scripted.gui&&!scripted.party&&!scripted.approach&&!scripted.client_dialogue&&!scripted.server_dialogue&&!scripted.cutscene&&!scripted.movie&&!scripted.loading) {
        InterlockedExchange(&k2_space_inject,1);log("pause key: K2 Space injected (pause mask %u)",unsigned(last_pause_mask));
    }
    float nan=std::numeric_limits<float>::quiet_NaN();host.feet={nan,nan,nan};host.yaw=nan;client_valid=false;
    crash354::mark(frame,crash354::equipment);
    kja_baton_native::reset(); // every frame, including failed native player resolution
    polled_equipment={};polled_equipment.tag=KJA_EQUIP_TAG;
    uint32_t sampled_player=KJA_ITEM_NONE;
    host.player_valid=player(host.feet,host.yaw,&polled_equipment,&sampled_player);
    scene_safe_sample(scripted);
    // Identity handoff precedes any JA->K2 position write this frame.
    {static uint32_t controlled=KJA_ITEM_NONE;
     if(host.player_valid&&controlled!=polled_equipment.player_id){
        if(controlled!=KJA_ITEM_NONE&&(!scene_safe_guard.decision.allows()||!party02_begin(controlled,polled_equipment.player_id,party02_previous_area))){
            if(party02.pending)party02_fallback("switch-ineligible");
            if(!scripted.loading&&!scripted.no_world&&party02_same_area(controlled,polled_equipment.player_id,party02_previous_area))
                kja_party02::party_only(kja_enemy::runtime,polled_equipment.player_id);
            else kja_enemy::runtime.release_all(KJA_NPC_R_LOAD);
            control.active=false;control.need_sync=true;control.synced=false;control.motion.off();
            // Resample after invalidating in plain mode too: invalidate
            // cleared actor={}, so the next frame's sample (:879) bumped the epoch a second time and VERT05 logged
            // "live-on result=cancelled reason=retry" plus a native-actor-unavailable step. Both bumps now land this frame.
            // before gui03_world, so peer05_on fires once. sample is the read-only getter :879 already calls each frame.
            {wchar_t rules[MAX_PATH];path(rules,L"kja_jump_rules.ini");handoff.invalidate();handoff.sample(rules);}
            pose_stream.owner(false);release_visuals();
            log("COMP01 switch old=%08x new=%08x resync=1",controlled,polled_equipment.player_id);
        }
        controlled=polled_equipment.player_id;
     }}
    const bool stun_player_held=kja_enemy::runtime.sample_player(polled_equipment.player_id,
        host.player_valid&&control.requested&&control.combat_mode==KJA_COMBAT_ACTION&&!scripted.loading&&!k2_scripted_scene);
    if(stun_player_held)flourish_abort("ENEMY01 stun"); // FLOURISH04 change 7, logged abort
    host.scripted_reason=kja_script::reason(scripted,host.player_valid);
    const bool enclave_first_spar=host.player_valid&&!scripted.loading&&!scripted.no_world&&!scripted.fault
        && kja_modb::campaign_session.campaign==kja_modb::Campaign::k1
        && _stricmp(output.module_name,"danm13")==0;
    const auto first_spar_now=GetTickCount64();
    kja_hy245::poll(enclave_first_spar,polled_equipment.player_id,party01_area,first_spar_now,&log);
    if (host.scripted_reason==KJA_SCRIPT_NONE && kja_hy245::seat.holds_native(first_spar_now))
        host.scripted_reason=KJA_SCRIPT_CUTSCENE; // one authored stage boundary across dialogue close
    if(!host.player_valid)polled_equipment.flags=0;
    forms_tick(scripted.loading||scripted.no_world||scripted.fault,host.player_valid,scripted.gui||scripted.party);
    packstall241::boundary(packstall241::world);
    kja_perf106::perf01::mark(2); // PERF01 s2: player/equipment/FORM02
    crash354::mark(frame,crash354::holster);
    holster13s1::prepare(scripted.loading||scripted.no_world||scripted.fault);
    party01_prepare(scripted.loading||scripted.no_world); // Seed before assigning the equipment revision
    if(!host.player_valid){polled_equipment.player_id=KJA_ITEM_NONE;kja_equip::publish(output,polled_equipment);}
    else if(!kja_actor_equipment::publish_player(output,polled_equipment,sampled_player)){
        polled_equipment.flags=0;polled_equipment.player_id=sampled_player;
        kja_actor_equipment::publish_player(output,polled_equipment,sampled_player);
    }
    // Read back the PUBLISHED loadout (with its revision). publish takes the loadout by value, so
    // polled_equipment.revision stayed 0 and a saber swapped while lit never re-powered.
    kja_get_loadout(&output,&polled_equipment);
    kja_playdroid_native::tick(polled_equipment,output.module_name,output.qpc,host.player_valid&&!scripted.loading);
    {static uint32_t actor=~0u,ep=~0u,fam=~0u;const auto& d=kja_playdroid_native::sample;
     if(kja_playdroid_native::enabled&&(actor!=d.player||ep!=d.epoch||fam!=d.family)){
        actor=d.player;ep=d.epoch;fam=d.family;
        log("PLAYDROID01 control id=%08x family=%s caps=%s valid=%d walk=%.3f run=%.3f turn=%.3f radius=%.3f",d.player,
            kja_playdroid::family_name(d.family),d.family?"nojump":"humanoid",(d.caps&kja_playdroid::valid_body)!=0,
            d.walk,d.run,d.turn,d.radius);}}
    bool h=shared&&kja::header(*shared);kja_ja_block j{};bool have=h&&kja::read(shared->ja,j);
    // Per-module Live gate, before any consumer of host.scripted_reason. A held module (no READY row, JA map
    // not READY for this epoch, loading) carries KJA_SCRIPT_LOADING: Authority, VERT05 and DLG01 resume stay K2 and
    // the saved LiveCombat preference is untouched. The REQUEST goes out while Live is wanted even during the 101PER
    // wake cutscene (prewarm). Manifest modules need JA's pose ack (no watchdog-plain, no resume_forced) only until the epoch
    // is READY with JA on that module's map; a READY epoch first waits for the wake-up arm (M4, MODRT01 ARM).
    {kja_modrt::Frame mf;mf.wanted=control.requested||(gui03_enabled&&(livekeep01.enabled?gui03_preference.live:gui03_read()))
         ||(livekeep01.enabled&&peer05_attempt.pending); // LIVEKEEP01 prewarm retains intent while transient ownership is native
     const bool ownership_wanted=mf.wanted;
     mf.wanted=mf.wanted||kja_switch13s1::prepare(jkaswitch13s1_enabled,native_enabled,module_rt.enabled);
     mf.loading=scripted.loading||scripted.no_world;
     mf.valid=host.player_valid;mf.feet=host.feet;mf.yaw=host.yaw;mf.frame=output.frame;mf.qpc=output.qpc;mf.reason=host.scripted_reason;
     const auto ja_clock=kja::now(),ja_frequency=kja::frequency();
     const bool ja_running=have&&j.qpc&&j.qpc<=ja_clock&&(j.flags&KJA_JA_RUNNING);
     const auto ja_age=kja::age_ms(j.qpc,ja_clock,ja_frequency);
     mf.ja_fresh=ja_running&&ja_age<=KJA_STALE_MS;
     if(ja_running&&memchr(j.map_name,0,sizeof(j.map_name))){
         if(mf.ja_fresh)mf.ja_map=j.map_name;
         else if(!(j.flags&KJA_JA_DEAD)&&kja::valid_pose(j)&&!peer05_snapshot.restarting
             &&(!peer05_snapshot.process.pid||peer05_snapshot.process.alive||peer05_snapshot.process.unknown)){
             mf.ja_stalled_map=j.map_name;
             mf.ja_stalled_qpc=j.qpc;
             mf.ja_stalled_until=j.qpc+ja_frequency*peer05_worker.cfg.dead_ms/1000;
         }
     }
     mf.peer_pid=peer05_snapshot.process.pid;mf.peer_created=peer05_snapshot.process.created;
     if(handoff.actor.valid&&memchr(handoff.actor.module,0,sizeof(handoff.actor.module)))mf.native_module=handoff.actor.module;
     if(scene352_passive()) return;
    module_rt.tick(mf);const auto reason_before=host.scripted_reason;module_rt.guard(host,ownership_wanted); // prepare while OFF; ownership intent remains real
     if(entryclk62_on)entryclk62_bind();
     modrt_reason_injected=!reason_before&&host.scripted_reason!=0;
     handoff.ack_required=module_rt.ack_required()&&!module_rt.engaged_ok(mf.ja_map); // (H1)
     {static int keysig57_gate=-1;const int g=int(handoff.ack_required)|(mf.ja_map?2:0)|(int(module_rt.phase)<<2); // Log only
      if(g!=keysig57_gate){keysig57_gate=g;log("KEYSIG57 hand-off gate ack_required=%d ja_map=%s row_map=%s phase=%d module=%s",
          int(handoff.ack_required),mf.ja_map?mf.ja_map:"none",module_rt.row.map.c_str(),int(module_rt.phase),module_rt.module);}}
     kja_sabergui_native::poll_engage(module_rt.engages,output.module_name); // First ENGAGE after a designed chargen (route B: logged; SABER01b sink when integrated)
     control.safe_handoff=handoff.enabled||handoff.ack_required;
     // (D2): JA may stand up to one JA unit above K2's feet (SP floor clearance, as VERT02 reverse_same), and its
     // echo is compared with the K2 pose published for the frame it followed (bounded by resume_lag_m).
     control.resume_floor_epsilon=shared&&shared->units_per_metre>0?1.f/shared->units_per_metre:0.f;control.resume_lag_m=kja_dlg02::lag_m_default;}
    const bool item_peer=have&&kja::age_ms(j.qpc,output.qpc,kja::frequency())<=KJA_STALE_MS
        &&(j.flags&KJA_JA_RUNNING)&&!(j.flags&KJA_JA_DEAD);
    const bool item_managed=control.requested&&control.combat_mode==KJA_COMBAT_ACTION&&native_enabled;
    const bool item_start=item_managed&&host.player_valid&&host.foreground&&item_peer
        &&(!host.scripted_reason||host.scripted_reason==KJA_SCRIPT_PAUSE);
    const bool item_holding=kja_item_runtime::animation_poll(item_managed,item_start,polled_equipment.player_id);
    if(GetCurrentThreadId()==game_thread)kja_item_present::tick(item_holding,kja_item_native::paused(),polled_equipment.player_id, // (R15)
        kja_item_runtime::animation.live()?kja_item_runtime::animation.key.action:0,kja_item_runtime::animation.live()&&kja_item_runtime::animation.key.count>=9);
    if(GetCurrentThreadId()==game_thread)kja_rageanim::tick( // Wookiee Rage (player body) + SION01 revival (released NPC body)
        control.requested&&control.active&&control.combat_mode==KJA_COMBAT_ACTION&&native_enabled&&output.player_owner==KJA_OWNER_JA&&have
            &&!host.gui&&!kja_script_blocked(&output)&&!kja_throw::yielding()&&!flourish_direct.active&&!item_holding,
        have&&(j.flags&KJA_JA_THIRD_PERSON)!=0,host.paused||kja_item_native::paused(),polled_equipment.player_id,
        native_enabled&&!scripted.loading&&!scripted.no_world);
    kja_wholebody_native::feedback();
    if(host.player_valid&&!scripted.loading)kja_shield_native::poll(polled_equipment.player_id);
    if(item_holding&&!host.scripted_reason)host.scripted_reason=KJA_SCRIPT_CLASSIC;
    if(item_holding&&host.scripted_reason==KJA_SCRIPT_CLASSIC){fpv04_item_anim_seen=true;fpv04_item_anim_frame=frame;} // M2
    kickkey01_droid=kja_playdroid_native::controlled(); // A droid body cannot kick; its holstered RMB stays masked
    md13s1_emote_tick(have?&j:nullptr,stun_player_held);
    input02_sample(have?&j:nullptr,native_enabled&&mask_keys&&!classic_cursor&&!k2_scripted_scene&&
        !scripted.loading&&!scripted.no_world&&!scripted.fault&&!stun_player_held&&!item_holding&&
        !control.lease_now()&&!devcon_capture()&&!ordnance_host::keyboard.picker()&&
        hud_enabled&&kja_hud02::runtime.overlay&&!flourish.withhold()&&fix13r_mouse_gate()&&
        keymap.mouse_ja(input_context,5)&&(!forcewheel50::use_radial()||!forcewheel50::save_load()));
    ranged_mode_sample(scripted.loading||k2_scripted_scene||control.lease_now());
    packstall241::boundary(packstall241::combat);
    kja_perf106::perf01::mark(3);
    // (c010): JA melee "bash contacts" -> K2's own Bash through the INT04 path. Runs BEFORE the INT03/INT04 frame
    // so a dispatched bash leases the body in this frame. Never a creature; never holstered, in a GUI/pause/scene, while busy, or
    // in combat on anything but the selected target.
    // BASH03 RC1 ([kja] bash_threat_rule): "in combat" for DOORBASH01/BASH02/SABERUNLOCK01 = K2 +0x520 AND a live CB01 hostile
    // within bash_threat_dm (K2's own Bash sets +0x520).
    const kja_bash03::Threat bash03_threat=kja_bash03::assess(host.in_combat,combat_stream.state,host.feet,polled_equipment.player_id);
    if(GetCurrentThreadId()==game_thread){kja_doorbash::Frame dbf;
     dbf.x.owner=control.requested&&control.active&&control.combat_mode==KJA_COMBAT_ACTION&&output.player_owner==KJA_OWNER_JA;
     dbf.x.scene=host.gui||host.paused||host.scripted_reason!=0;dbf.x.drawn=input02_drawn&&party01_valid;
     dbf.x.busy=kja_int04_flow::held();dbf.x.player_id=polled_equipment.player_id;dbf.x.right_class=polled_equipment.right.weapon_class;
     dbf.x.in_combat=bash03_threat.fight;dbf.x.selected=kja_target02::selection.id;
     // BASH03 RC3 + coalescing: kja_doorbash::frame itself while door_bash_pause_clock=0 and door_bash_coalesce=0.
     dbf.x.now_ms=GetTickCount64();dbf.qpc_now=kja::now();dbf.qpc_freq=kja::frequency();kja_bashlive::doorbash_frame(dbf,kja_bash03::take_clicks(bash03_click));} // bash_live=0 -> kja_bash03::doorbash_frame
    // Publish the hit proxies (4 Hz) while JKA owns the player with a melee weapon drawn; an empty set otherwise.
    // In combat (host.in_combat) only the selected target is published (BASH02 r1: no accidental bash mid-fight).
    if(GetCurrentThreadId()==game_thread){kja_bash02::Frame bpf;
     bpf.owner=control.requested&&control.active&&control.combat_mode==KJA_COMBAT_ACTION&&output.player_owner==KJA_OWNER_JA;
     bpf.scene=host.gui||host.paused||host.scripted_reason!=0;bpf.drawn=input02_drawn&&party01_valid;
     bpf.in_combat=bash03_threat.fight;bpf.selected=kja_target02::selection.id; // BASH03 RC1
     bpf.right_class=polled_equipment.right.weapon_class;bpf.now_ms=GetTickCount64();bpf.qpc=kja::now();kja_bash02::frame(bpf);}
    // INT03 (c008 A1 + INT03d, replaces INTERACT02): holstered interaction on any module, JKA 3P and FP. Eligibility is
    // the native focus list + As* casts (IsHostile only routes); edge-only click; click-time 20-degree aim with a facing
    // fallback (10 m); K2 approach capped at 4 m; pause adoption; timeout via 0x51cb10, never handoff_off. Every
    // refusal logs "INT03 refuse reason=..."; issue/adopt/done/timeout log their own lines (kja_int03::report = log).
    kja_int03::Frame int03_frame;
    kja_hy7input::Decision hy7_input{};
    if(GetCurrentThreadId()==game_thread){
        const bool lesson_eligible=native_enabled&&party01_valid&&control.combat_mode==KJA_COMBAT_ACTION&&
            kja_modb::campaign_session.campaign==kja_modb::Campaign::k1&&_stricmp(output.module_name,"danm13")==0;
        const bool input_eligible=input02_active&&kja_party01::saber(polled_equipment.right.weapon_class);
        auto& spar=kja_hy7input::state;
        const bool down=input02_attack_down[0];
        const bool press=spar.pressed(down);
        const auto old_opponent=spar.opponent;
        const auto lesson_tutor=kja_hy7input::opponent(lesson_eligible,polled_equipment.player_id,
            party01_area,input_eligible&&press,GetTickCount64());
        const auto tutor=input_eligible?lesson_tutor:0;
        const bool blocked=input02_toggle_down||input02_draw_down||kja_int04_flow::held()||flourish.withhold()||
            stun_player_held||kja_force02::yielding()||kja_throw::yielding();
        hy7_input=spar.step(tutor,down,input02_drawn,blocked);
        if(hy7_input.release_attack_mask)input02_attack_block[0]=false;
        if(old_opponent!=tutor)log("HY7INPUT01 opponent=%08x prior=%08x player=%08x area=%08x drawn=%d",
            tutor,old_opponent,polled_equipment.player_id,party01_area,int(input02_drawn));
        if(tutor&&(press||hy7_input.release_attack_mask))log(
            "HY7INPUT01 combat_click tutor=%08x selected=%08x drawn=%d draw_request=%d held_forward=%d blocked=%d",
            tutor,kja_target02::selection.id,int(input02_drawn),int(hy7_input.request_draw),int(hy7_input.release_attack_mask),int(blocked));
    }
    int03_frame.combat_click=hy7_input.combat_click;
    int03_frame.requested=control.requested;int03_frame.active=input02_active&&party01_valid;
    int03_frame.drawn=input02_drawn;int03_frame.toggling=input02_toggle_down||input02_draw_down;
    int03_frame.blocked=stun_player_held||kja_force02::yielding()||kja_throw::yielding();
    int03_frame.click=input02_click&&!kungfu01_interact_click_block;int03_frame.paused=host.paused;
    int03_frame.scene=host.gui||host.paused||(host.scripted_reason&&host.scripted_reason!=KJA_SCRIPT_APPROACH);
    int03_frame.player_valid=host.player_valid;
    // c009 G6 (X10): fpv01_render is only true inside the render hook, so INT03/INT04 logged mode=3p in FP. Use JA's camera state.
    const bool c009_fp_mode=fpv08_fp_on()||fpv01_render||(have&&control.active&&!(j.flags&KJA_JA_THIRD_PERSON));int03_frame.fp=c009_fp_mode; // + FPV08 keeps
    int03_frame.selected=kja_target02::selection.id;int03_frame.manual=kja_target02::selection.manual;
    int03_frame.j=have?&j:nullptr;int03_frame.now=GetTickCount64();
    int03_frame.fight=bash03_threat.fight||hy7_input.combat_click; // R is refused in a live fight unless interact_key_combat=1
    if(interact01_r_bound){AcquireSRWLockShared(&input_lock);int03_frame.key=input02_down("interact");ReleaseSRWLockShared(&input_lock);}
    // INT04: the same Frame through the INT04 driver (the wheel-chosen native action; drained/stall hold). The prompt's target
    // (kja_target02::shown, last HUD frame) feeds the action ring.
    kja_int04_flow::Shown int04_shown;int04_shown.id=kja_target02::shown.id;int04_shown.kind=kja_target02::shown.kind;
    int04_shown.hostile=kja_target02::shown.hostile;int04_shown.in_reach=kja_target02::shown.in_reach;
    // JA lit-saber contacts -> K2's own Use Lightsaber through the INT04 path, BEFORE the INT04 frame so
    // the hold leases the body in this frame. Never a creature/placeable/unlocked/plot door; never holstered or while busy.
    // in combat (K2 +0x520) only the selected door (R1: action 0x43 has no combat test of its own).
    if(GetCurrentThreadId()==game_thread){kja_saberunlock::Frame suf;
     suf.x.owner=control.requested&&control.active&&control.combat_mode==KJA_COMBAT_ACTION&&output.player_owner==KJA_OWNER_JA;
     suf.x.scene=host.gui||host.paused||host.scripted_reason!=0;suf.x.drawn=input02_drawn&&party01_valid;
     suf.x.busy=kja_int04_flow::held()||kja_doorbash::pending.active;suf.x.player_id=polled_equipment.player_id;
     suf.x.right_class=polled_equipment.right.weapon_class;
     suf.x.in_combat=bash03_threat.fight;suf.x.selected=kja_target02::selection.id; // BASH03 RC1
     suf.x.now_ms=GetTickCount64();suf.qpc_now=kja::now();suf.qpc_freq=kja::frequency();kja_saberunlock::frame(suf);}
    kja_int04_flow::cfg.key_bound=interact01_r_bound;
    const bool interacting=kja_int04_flow::frame(int03_frame,int04_shown);
    // BASH03 RC2: publish the world-click hold for the window filter (read until the next frame; edges logged).
    if(GetCurrentThreadId()==game_thread){kja_bash03::HoldInputs bh;bh.requested=control.requested;
     bh.action=control.combat_mode==KJA_COMBAT_ACTION;bh.lease=control.lease_now();bh.int04=kja_int04_flow::held();
     bh.doorbash=kja_doorbash::pending.active;bh.saber=kja_saberunlock::pending.active;bh.foreground=host.foreground;bh.gui=host.gui;
     bh.paused=host.paused;bh.scripted=host.scripted_reason;
     InterlockedExchange(&bash03_hold,kja_bash03::publish(bh,GetTickCount64(),bash03_click)?1:0);
     // While a hold/lease runs (Live inactive, so R is in K2's GUI context) a physical R never re-queues K2's
     // DefaultAction on the leased body; K2 GUIs, pauses and scenes keep their own R.
     InterlockedExchange(&interact01_swallow,interact01_r_bound&&kja_interact01::swallow_native_r(kja_interact01::cfg.enabled,
        control.requested,bh.action&&bh.foreground&&kja_bash03::held_action(bh)&&!kja_bash03::scene(bh))?1:0);}
    // KOTOR-mode (F10 off) observer + rescue, and the GUI edge line near any hold.
    if(GetCurrentThreadId()==game_thread&&kja_interact01::cfg.enabled){kja_interact01::KInput ki;ki.requested=control.requested;
     ki.player_valid=host.player_valid;ki.gui=host.gui;ki.paused=host.paused;ki.in_combat=host.in_combat;ki.now=GetTickCount64();
     // A K2 scripted scene skips the KOTOR rescue exactly like int03_frame.scene does for Live (APPROACH
     // is K2's own walk-up to the used object, so it is not a scene).
     ki.scripted=host.scripted_reason&&host.scripted_reason!=KJA_SCRIPT_APPROACH;
     AcquireSRWLockShared(&input_lock);ki.r=kja::bit(keys,0x13);ki.lmb=(buttons&1u)!=0;ReleaseSRWLockShared(&input_lock);
     kja_interact01::kotor_frame(ki);kja_interact01::gui_frame(host.gui,interacting||kja_interact01::khold.held,ki.now);}
    // INTERACT02 kept: holstered clicks are native use only, never an implicit weapon draw; X draws explicitly.
    const bool explicit_draw=kja_party01::explicit_draw(input02_active,party01_valid,input02_drawn,input02_draw_edge,interacting);
    if(explicit_draw)log("INTERACT02 explicit X draw id=%08x",polled_equipment.player_id);
    // INT04 C: a LEASE (K2 owns the body with JA following and NO script block: the JA world keeps running, no LIVEDROP, no
    // FPV01/K2 camera hand-off; the release is the follow-ack) instead of KJA_SCRIPT_APPROACH. [kja] interact_lease=0 = c008.
    // c008's APPROACH -> dialogue to_k2 is kept).
    const bool int04_lease=interacting&&kja_int04_flow::cfg.lease&&!handoff.enabled;
    brief50_interaction=interacting;
    if(interacting&&!int04_lease&&!host.scripted_reason)host.scripted_reason=KJA_SCRIPT_APPROACH;
    // A Use Lightsaber hold that began in first person is shown by the K2 camera (its 2 s insert/melt animation
    // plays on the body FP hides): the c008 approach hand-off for that hold only (DL13 script hold, FPV01 off, K2 3P camera.
    // the strict/yaw resume after; FPV08 is told it is no FP-kept interaction below). Latched per hold; 3P keeps the lease.
    if(GetCurrentThreadId()==game_thread&&kja_saberunlock::k2_camera(c009_fp_mode)&&!host.scripted_reason)
        host.scripted_reason=KJA_SCRIPT_APPROACH;
    testkit_native_busy=item_holding||interacting; // (L7)
    holster01_tick(have?&j:nullptr,item_holding,scripted.loading,scripted.no_world,scripted.gui||scripted.party); // Weapons not in hand carried on the body (3P); a player pause is not a GUI

    classic_sample=kja_classic_native::read();
    const bool classic=control.combat_mode==KJA_COMBAT_CLASSIC;
    const bool peer=have&&kja::age_ms(j.qpc,output.qpc,kja::frequency())<=(control.active?900.0:double(KJA_STALE_MS))  
        &&(j.flags&KJA_JA_RUNNING)&&!(j.flags&KJA_JA_DEAD)&&kja::valid_pose(j);
    if(classic&&control.requested&&(!classic_sample.valid||classic_sample.dead||classic_fault||!mask_keys)) {
        log("CM01 released to vanilla: valid=%d dead=%d fault=%d",classic_sample.valid,classic_sample.dead,classic_fault);handoff_off();
    }
    classic_gameplay=scene_safe_guard.decision.allows()&&classic&&control.requested&&native_enabled&&mask_keys&&host.player_valid
        &&host.foreground&&!host.gui&&!host.paused&&!host.scripted_reason&&peer&&!classic_fault;
    AcquireSRWLockShared(&input_lock);const bool moving=kja_classic::locomotion(keys,keymap);ReleaseSRWLockShared(&input_lock);
    // A FOLLOWING peer deliberately has no ground entity. That is not a JA jump.
    const bool airborne=peer&&!(j.flags&KJA_JA_FOLLOWING)&&(j.flags&KJA_JA_IN_AIR);
    const auto cd=classic_policy.step(classic_gameplay,moving,airborne,classic_sample.queued,classic_sample.started);
    classic_hold_queue=cd.hold_queue;
    if(cd.interrupt) {
        if(kja_classic_native::interrupt(classic_sample.player,classic_sample.area)){
            ++classic_interrupts;log("CM01 native movement interrupt #%u",classic_interrupts);
        }else{classic_fault=true;classic_gameplay=false;handoff_off();log("CM01 interrupt rejected; vanilla owns player");}
    }
    host.classic_round=(classic_gameplay&&cd.k2_round)
        ||(item_holding&&host.scripted_reason==KJA_SCRIPT_CLASSIC); // non-forced existing handback placement
    classic_cursor=classic_gameplay&&(host.in_combat||classic_sample.queued||classic_sample.started||control.classic_hold);
    host.in_combat=host.in_combat||classic_cursor;
    // INT04 D: the F10 workaround automated. JA owns, JA movement keys held for unstick_ms, the feet moved < 2 cm and nothing
    // explains it (stun, air, wall/acrobatic move, Force/throw yield, scene, JA paused/following/dead, JA knockdown/get-up/
    // pain/saber-lock/locked anim), within unstick_handback_ms of a K2->JA hand-back: log JA's state and run a
    // heal lease of 3 frames whose follow-ack release re-syncs JA with a TELEPORT (D2). Still stuck unstick_ms after it with
    // Once per cooldown.
    // Arm only on a REAL hand-back: a non-heal lease release, a DL13 resume accept (strict/yaw/forced)
    // or Live switched on (F10/VERT05/the toggle), taken at the next Live rising edge. A pause/unpause, a plain GUI, alt-tab
    // or a LIVEDROP blip also re-raise Live but are not hand-backs and no longer arm the window.
    {const uint32_t hb_sig=control.lease_releases-control.heal_syncs+control.resume_strict+control.resume_yaw+control.resume_forced;
     if(hb_sig!=int04_hb_sig||(control.requested&&!int04_requested_was))int04_hb_pending=true;
     int04_hb_sig=hb_sig;int04_requested_was=control.requested;if(!control.requested)int04_hb_pending=false;
     if(control.active&&!int04_active_was&&int04_hb_pending){int04_stuck.handback(GetTickCount64());int04_hb_pending=false;}
     int04_active_was=control.active;
     kja_int04::StuckInput si;si.owned=control.active&&output.player_owner==KJA_OWNER_JA&&control.combat_mode==KJA_COMBAT_ACTION;
     // W/A/S/D and the up/down arrows routed to JA in the Action context. Not Space (holding jump after landing never moves)
     // and not the left/right arrows (JA turn keys: turning in place never moves).
     bool kf=false,kb=false,kl=false,kr=false;
     AcquireSRWLockShared(&input_lock);
     {auto held=[&](unsigned key){return keymap.key_ja(kja::InputContext::action,key)&&kja::bit(keys,key);};
      kf=held(0x11u)||held(0xc8u);kb=held(0x1fu)||held(0xd0u);kl=held(0x1eu);kr=held(0x20u);}
     ReleaseSRWLockShared(&input_lock);
     si.keys=kf||kb||kl||kr;
     // Never in K2 combat or with a weapon drawn (fights, DOORBASH swings: attack anims are not exempt).
     si.excluded=stun_player_held||kja_force02::yielding()||kja_throw::yielding()||host.gui||host.paused||host.scripted_reason!=0||!peer
        ||host.in_combat||(input02_drawn&&party01_valid)
        ||(j.flags&(KJA_JA_IN_AIR|KJA_JA_WALL_MOVE|KJA_JA_ACROBATIC|KJA_JA_DEAD|KJA_JA_PAUSED|KJA_JA_FOLLOWING))!=0;
     if(peer){si.feet[0]=j.feet_k2.x;si.feet[1]=j.feet_k2.y;si.feet[2]=j.feet_k2.z;si.legs_anim=j.legs_anim;si.torso_anim=j.torso_anim;
        const float fx=float(kf)-float(kb),fy=float(kl)-float(kr);
        if((fx!=0.f||fy!=0.f)&&std::isfinite(j.view_yaw_k2))si.heading=j.view_yaw_k2+std::atan2(fy,fx);}
     const kja_int04::StuckAction act=int04_stuck.step(GetTickCount64(),si,int04_stuck_cfg);
     if(act!=kja_int04::StuckAction::none){
        const bool heal=act==kja_int04::StuckAction::heal;
        // D3: no lease under VERT02 safe_handoff; there the heal is skipped and only the F10 escalation can follow.
        if(heal&&!handoff.enabled)int04_heal_frames=3;
        if(!heal&&int04_toggle_phase==0)int04_toggle_phase=1;
        log("INT04 stuck %s=%u ms=%u moved_cm=%.1f spread_deg=%.0f flags=0x%x ground=%d legs=%d torso=%d pm_type=%d pm_flags=0x%x "
            "vel=(%.2f,%.2f,%.2f) feet=(%.3f,%.3f,%.3f) owner=%u since_handback_ms=%llu lease=%d",kja_int04::stuck_action_name(act),
            heal?int04_stuck.heals:int04_stuck.toggles,int04_stuck_cfg.window_ms,double(int04_stuck.moved)*100.0,
            double(int04_stuck.spread)*57.29578,j.flags,int((j.flags&KJA_JA_ON_GROUND)!=0),j.legs_anim,j.torso_anim,j.pm_type,
            unsigned(j.pm_flags),j.velocity_k2.x,j.velocity_k2.y,j.velocity_k2.z,j.feet_k2.x,j.feet_k2.y,j.feet_k2.z,
            unsigned(output.player_owner),int04_stuck.handback_at?GetTickCount64()-int04_stuck.handback_at:0ull,
            int(heal&&!handoff.enabled));}}
    if(scene352_passive()) return;
    control.heal=int04_heal_frames>0;
    control.lease=int04_lease||int04_heal_frames>0;if(int04_heal_frames)--int04_heal_frames;
    // (R16 freezes): after INT04 counted this frame's real hand-back. Watchdog without the IN_AIR/combat/drawn
    // vetoes, Space/drawn-LMB attempts, no one-shot disarm, no heading rule, a decline line per declined action; confirmed
    // immobility -> JA nudge, then Live off/on (F10) within ~0.7 s.
    crash354::mark(frame,crash354::handoff);
    kja_freeze02_bridge::step(have?&j:nullptr,peer,stun_player_held||kja_force02::yielding()||kja_throw::yielding(),
        input02_drawn&&party01_valid);
    party02_poll(have?&j:nullptr);
    packstall241::boundary(packstall241::pose);
    kja_perf106::perf01::mark(4);
    if(scene352_passive()) return;
    gui03_world(); // re-arm saved ON after native load/transition epoch invalidation
    if (scene352_passive()) return;
    crash354::mark(frame,crash354::authority);
    livekeep01_prepare(scripted.loading,scripted.no_world);
    if(sj53.pending){ // JA follows the game's own move of the player (party-switch re-sync -> TELEPORT onto K2's pose)
        const uint64_t sj_t=GetTickCount64();
        const char* drop=sj_t-sj53.pending_at>30000?"stale":!host.player_valid?"no_player":!control.requested?"jka_off":nullptr;
        const char* wait=host.gui||host.paused||host.scripted_reason?"scene":nullptr;
        if(drop){sj53.pending=false;log("SCRIPTJUMP53 re-sync %s why=%s","skipped",drop);
            if(sj56.hold){sj56.hold=false;log("SCRIPTJUMP56 resync dropped #%u why=%s",sj53.count,drop);}}
        else if(wait){if(!sj53.waiting_logged){sj53.waiting_logged=true;log("SCRIPTJUMP53 re-sync %s why=%s","waits",wait);}}
        else{
            sj53.pending=false;sj53.last_resync=sj_t;
            control.active=false;control.need_sync=true;control.synced=false;control.motion.off();
            log("SCRIPTJUMP53 re-sync #%u: JA moves to the game's position (%.2f,%.2f,%.2f) after %llu ms",sj53.count,
                double(sj53.to.x),double(sj53.to.y),double(sj53.to.z),sj_t-sj53.pending_at);
            if(sj56.enabled){ // Hold the game's position until JA acknowledges this TELEPORT
                if(!sj56.hold){sj56.hold=true;sj56.hold_at=sj_t;sj56.restarts=0;}
                sj56.req_at=sj_t;
                log("SCRIPTJUMP56 resync pending #%u to=(%.2f,%.2f,%.2f) restarts=%u",sj53.count,double(sj53.to.x),
                    double(sj53.to.y),double(sj53.to.z),sj56.restarts);
            }
        }
    }
    if(sj56.hold&&!sj53.pending){ // takeover acks / restarts / re-targets; JKA off or no player ends the hold
        const char* sj56_why=!host.player_valid?"no_player":!control.requested?"jka_off":nullptr;
        if(sj56_why){sj56.hold=false;log("SCRIPTJUMP56 resync dropped #%u why=%s",sj53.count,sj56_why);}
    }
    if(kja_hy245::seat.resync){
        const bool resync_fresh=kja_hy245::seat.may_resync(GetTickCount64());
        kja_hy245::seat.resync=false;
        if(resync_fresh && host.player_valid && control.requested
            && kja_hy245::seat.same(polled_equipment.player_id,party01_area)
            && !host.gui && !host.scripted_reason && !host.paused){
            control.active=false;control.synced=false;control.need_sync=true;control.motion.off();
            peer05_on();
        }
    }
    if(scene352_passive()) return;
    {static uint32_t sp62_grants=0;const uint32_t sp62_g=kja_enemy::runtime.owner.grants; // A new NPC lease = a JA spawn
     if(sp62_g!=sp62_grants){const uint32_t sp62_n=sp62_g-sp62_grants;sp62_grants=sp62_g;const uint64_t sp62_q=output.qpc?output.qpc:1;
        if(!control.sp62_spawn_at||sp62_q<control.sp62_spawn_at||
           kja::age_ms(control.sp62_spawn_at,sp62_q,kja::frequency())>=double(control.sp62_window_ms)){ // a grant in an open window joins it
            control.sp62_spawn_at=sp62_q;++control.sp62_batch;
            if(control.sp62_batch<=200||control.sp62_batch%50==0)log("SPAWNGRACE62 v002 batch #%u first_grants=%u",control.sp62_batch,sp62_n);}}}
    {static uint64_t sg61_prev=0;const uint64_t sg61_q=output.qpc; // K2's own frame time on the main tick
     if(sg61_prev&&sg61_q>sg61_prev){const double sg61_f=kja::age_ms(sg61_prev,sg61_q,kja::frequency());control.sg61_frame_ms=sg61_f;
        if(sg61_f>=double(control.sg61_slow_ms)){control.sg61_slow_at=sg61_q;control.sg61_slow_frame_ms=sg61_f;}}
     sg61_prev=sg61_q;}
    kja::Pose pose;peer05_step(host,h,have?&j:nullptr,output.qpc,kja::frequency(),output,pose);
    {static uint32_t sg61_lg=0,sg61_lh=0,sg61_ll=0; // One line per grace edge
     if(control.sg61_graces!=sg61_lg){sg61_lg=control.sg61_graces;if(sg61_lg<=200||sg61_lg%50==0)
        log("STALEGRACE61 v001 grace #%u age=%.1fms slow_frame_ago=%.0fms slow_frame_ms=%.1f grace_ms=%u window_ms=%u",sg61_lg,
            control.sg61_age,control.sg61_slow_ago,control.sg61_slow_frame_ms,control.sg61_ms,control.sg61_window_ms);}
     if(control.sg61_held!=sg61_lh){sg61_lh=control.sg61_held;if(sg61_lh<=200||sg61_lh%50==0)
        log("STALEGRACE61 v001 held #%u (heartbeat back inside the grace: no drop)",sg61_lh);}
     if(control.sg61_lost!=sg61_ll){sg61_ll=control.sg61_lost;if(sg61_ll<=200||sg61_ll%50==0)
        log("STALEGRACE61 v001 lost #%u age=%.1fms (grace ended without a fresh heartbeat)",sg61_ll,control.sg61_lost_age);}}
    {static uint32_t sp62_lg=0,sp62_le=0; // One line per extension start and end, with its batch id
     if(control.sp62_graces!=sp62_lg){sp62_lg=control.sp62_graces;if(sp62_lg<=200||sp62_lg%50==0)
        log("SPAWNGRACE62 v002 extend #%u batch=%u age=%.1fms spawn_ago=%.0fms limit_ms=%u window_ms=%u",sp62_lg,control.sp62_cur_batch,
            control.sp62_max_age,control.sp62_spawn_ago,control.sp62_ms,control.sp62_window_ms);}
     if(control.sp62_ends!=sp62_le){sp62_le=control.sp62_ends;if(sp62_le<=200||sp62_le%50==0)
        log("SPAWNGRACE62 v002 end #%u batch=%u result=%s max_stale=%.1fms",sp62_le,control.sp62_end_batch,
            control.sp62_end_held?"held":"lost",control.sp62_end_max);}}
    if(scene352_passive()) return;
    livekeep01_finish();
    jkaready13r_tick(scripted.loading||scripted.no_world); // after ordinary authority yields; never grants ownership
    b2z_frame(); // JA->K2 edge snap per creature, K2-owned anchors, honest end of an unresolved K2->JA hold
    // (D2): while the Authority waits for the DL13 final-pose ack (or the CM01 classic release), hold the VERT02
    // sidecar in mode=resume so JA applies its one-unit floor clearance and can prove RESUME_SAFE (never during a VERT05 probe).
    dlg02_sidecar.update(handoff,control.requested&&(control.resume_wait||control.classic_releasing)&&!peer05_attempt.pending,
        frame,host.feet,host.yaw,GetTickCount64());
    // INT04 A3/B: JA keeps refusing the hand-back spot (not RESUME_SAFE) while K2 still owns the body (DL13 resume or the lease
    // release): step the K2 body back from the interaction target on the walkmesh, one point per settle period, until JA
    // follows and reports clear. Never a forced resume over 0x10; if no point works K2 keeps the body (walk away or F10).
    {const bool want=control.requested&&host.player_valid&&(control.resume_wait||control.classic_releasing)
        &&control.retreat_wanted(output.qpc,kja::frequency());
     const float feet[3]={host.feet.x,host.feet.y,host.feet.z};
     const float away=kja_int04::away_yaw(feet,kja_int04_flow::state.target_pos,kja_int04_flow::state.have_target,host.yaw);
     const auto r=int04_retreat.step(GetTickCount64(),want,feet,away,int04_retreat_cfg,[&](const float* p,float* out){
        return kja_int04_retreat::try_point(p,int04_retreat.origin,int04_retreat_cfg.max_dz,out);});
     if(r==kja_int04::RetreatStep::committed)log("INT04 retreat step=%d to=(%.3f,%.3f,%.3f) from=(%.3f,%.3f,%.3f) resume_miss=0x%x release_miss=0x%x",
        int04_retreat.next,int04_retreat.last_point[0],int04_retreat.last_point[1],int04_retreat.last_point[2],int04_retreat.origin[0],
        int04_retreat.origin[1],int04_retreat.origin[2],control.resume_miss,control.release_miss);
     else if(r==kja_int04::RetreatStep::refused)log("INT04 retreat refused tried=%d from=(%.3f,%.3f,%.3f) queried=%u rejected=%u faults=%u: "
        "K2 keeps the body (walk away or F10)",int04_retreat.next,int04_retreat.origin[0],int04_retreat.origin[1],int04_retreat.origin[2],
        kja_int04_retreat::queried,kja_int04_retreat::rejected,kja_int04_retreat::faults);}
    const bool race_ready=host.player_valid&&!host.paused&&!host.gui&&!scripted.loading&&!scripted.no_world
        &&!k2_scripted_scene&&!testkit_native_busy;
    // A pending Live request can leave the native body and queue in K2 ownership.
    const bool race_travel=output.player_owner==KJA_OWNER_K2;
#ifdef KJA_CLASSIC_ROUND_WITNESS
    kja_self_attack_native::issuer::walk_round_actor=classic_hold_trace_on&&race_ready&&race_travel&&host.foreground&&classic_sample.valid
        ?classic_sample.player:kja_self_attack_native::issuer::invalid_object;
#endif
    const bool race_quiet=classic_passive_ready(race_ready,race_travel);
    kja_racial_native::tick(game_thread,race_quiet);
    kja_k1feat55::tick(game_thread,race_ready); // World-ready gate, idle VM stack kept (also Live Combat); Jedi class automatic feats, add only, player only
    const auto race_engages_before=module_rt.engages; // shared edge: PKG B-min must use this same pair
    module_rt.live(control.active,handoff.logged_detail); // MODRT01 ENGAGE (once per epoch) / VIOLATION diagnostics
    kja_chargen5::lifecycle_tick(race_engages_before,module_rt.engages,output.module_name,polled_equipment.player_id,
        host.player_valid&&!kja_playdroid_native::controlled(),
        host.player_valid&&!host.gui&&!host.paused&&!k2_scripted_scene&&!testkit_native_busy);
    kja_race_native::tick(game_thread,true,race_engages_before,module_rt.engages,module_rt.area,module_rt.epoch,module_rt.module,
        scripted.loading||scripted.no_world,[](const char* text){log("%s",text);}); // exact EXE passed in DllMain; bootstrap runs here only
    // INT04 C: one line per lease edge (a lease is not a LIVEDROP).
    {static bool lease_was=false;const bool lease_is=control.lease_now();
     if(lease_is&&!lease_was)log("INT04 lease begin #%u target=%08x heal=%d frame=%u",control.leases,kja_int04_flow::state.hold.target,
        int(!kja_int04_flow::state.hold.held),frame);
     static uint32_t escalated_was=0;
     if(!lease_is&&lease_was)log("INT04 lease end reason=%s release_frames=%u releases=%u forced=%u escalated=%u heal_syncs=%u "
        "release_miss=0x%x active=%d",control.release_escalated!=escalated_was?"no_follow":control.script_hold||control.resume_wait
        ?"scene":"released",control.last_release_frames,control.lease_releases,control.release_forced,control.release_escalated,
        control.heal_syncs,control.release_miss,int(control.active));
     escalated_was=control.release_escalated;lease_was=lease_is;}
    // Name the failing gate term on every drop (first 80).

    {static bool was=false;static uint32_t drops=0;
     static int ld61_on=-1; // Module-transition drops are relabelled (and still logged)
     if(ld61_on<0){wchar_t ld61_ini[MAX_PATH];path(ld61_ini,L"kja_bridge.ini");ld61_on=GetPrivateProfileIntW(L"kja",L"livedrop61_relabel",1,ld61_ini)!=0?1:0;
         log("LIVEDROP61 v001 config relabel=%d (a drop while K2 has no player / no world / is loading is logged as a transition)",ld61_on);}
     if(was&&!control.active&&control.requested&&!control.lease&&!control.lease_now()&&ld61_on==1
         &&(!host.player_valid||scripted.no_world||scripted.loading)){static uint32_t ld61=0;
         if(++ld61<=80||ld61%50==0)log("LIVEDROP transition #%u relabel=LIVEDROP61 player_valid=%d no_world=%d loading=%d (module transition: not counted as a dropout) "
             "gui=%d paused=%d fg=%d have=%d age=%.0fms owner=%u",ld61,int(host.player_valid),int(scripted.no_world),int(scripted.loading),
             int(host.gui),int(host.paused),int(host.foreground),int(have),have?double(kja::age_ms(j.qpc,output.qpc,kja::frequency())):-1.0,unsigned(output.player_owner));
     }else if(was&&!control.active&&control.requested&&!control.lease&&!control.lease_now()&&devcon_capture()
         &&!scripted.gui&&!scripted.pause&&!scripted.party&&!scripted.loading&&!host.paused&&kja_script::reason(scripted,true)==0){
         static uint32_t con62=0; // Dev console = KOTOR mode by design; logged, not counted as a dropout
         if(++con62<=80||con62%50==0)log("LIVEDROP console #%u relabel=CONSOLE62 (dev console open or its key quarantine: KOTOR mode by design, not counted as a dropout) fg=%d have=%d age=%.0fms owner=%u",
             con62,int(host.foreground),int(have),have?double(kja::age_ms(j.qpc,output.qpc,kja::frequency())):-1.0,unsigned(output.player_owner));
     }else if(was&&!control.active&&control.requested&&!control.lease&&!control.lease_now()&&drops<80){++drops; // INT04: a lease is no drop
        log("LIVEDROP #%u gui=%d(g%d p%d party%d load%d) paused=%d script=%d fg=%d have=%d age=%.0fms run=%d dead=%d pose=%d owner=%u",
            drops,int(host.gui),int(scripted.gui),int(scripted.pause),int(scripted.party),int(scripted.loading),int(host.paused),
            int(kja_script::reason(scripted,true)!=0),int(host.foreground),int(have),have?double(kja::age_ms(j.qpc,output.qpc,kja::frequency())):-1.0,
            have?int((j.flags&KJA_JA_RUNNING)!=0):-1,have?int((j.flags&KJA_JA_DEAD)!=0):-1,have?int(kja::valid_pose(j)):-1,unsigned(output.player_owner));
        if(have&&!kja::valid_pose(j))log("LIVEDROP pose fov=%.2f/%.2f |f|=%.3f |u|=%.3f |l|=%.3f f.u=%.3f f.l=%.3f feet=(%.2f,%.2f,%.2f) yaw=%.3f",j.fov_x_deg,j.fov_y_deg,
            kja::dot(j.cam_forward,j.cam_forward),kja::dot(j.cam_up,j.cam_up),kja::dot(j.cam_left,j.cam_left),kja::dot(j.cam_forward,j.cam_up),kja::dot(j.cam_forward,j.cam_left),
            j.feet_k2.x,j.feet_k2.y,j.feet_k2.z,j.body_yaw_k2);}
     was=control.active;}
    if(classic_gameplay&&output.player_owner==KJA_OWNER_K2)release_visuals();
    {static uint32_t last=~0u;const uint32_t now=(classic_cursor?1u:0u)|(host.classic_round?2u:0u)
        |(classic_hold_queue?4u:0u)|(output.player_owner<<3);
     if(now!=last){log("CM01 state=%u action=%u queued=%d round=%d owner=%u proxies=%u",now,classic_sample.action,
        classic_sample.queued,classic_sample.started,output.player_owner,output.entity_count);last=now;}}

    crash354::mark(frame,crash354::panel);
    if(kja_hud::hudone62_enabled) { // Current player authority owns the Classic controls.
        const char* why=nullptr;
        if(!hud_enabled||!control.requested)why="off";
        else if(!host.foreground)why="focus";
        else if(host.paused||scripted.pause)why="pause";
        else if(host.gui)why="menu";
        else if(kja_script_blocked(&output)||!scene_safe_guard.decision.allows())why="scene";
        else if(output.combat_mode!=KJA_COMBAT_ACTION)why="mode";
        else if(!host.player_valid||!control.active||output.player_owner!=KJA_OWNER_JA)why="release";
        kja_hud::hudone62_present(frame,why==nullptr,why?why:"admit");
    } else
    {
        // Classic/off/pause/GUI/scripts are immediate native handoffs.
        static unsigned hud_off_frames=4;
        const bool hard_off=!hud_enabled||!control.requested||!host.foreground||host.paused||host.gui
            ||output.combat_mode!=KJA_COMBAT_ACTION||kja_script_blocked(&output);
        const bool want=!hard_off&&(control.active||control.lease_now()); // INT04: the JKA HUD stays through a lease
        hud_off_frames=want?0:std::min(hud_off_frames+1,4u);
        kja_hud::kja_hud_apply(!hard_off&&(want||hud_off_frames<4));}
    if(party02.pending&&(output.player_owner!=KJA_OWNER_JA||kja_script_blocked(&output)))party02_fallback("published-handback");
    pose_stream.feedback_actor=polled_equipment.player_id;
    pose_stream.feedback_frame=frame;
    dlgpose13s_poll(); // body authority is independent of retained GUI cameras
    pose_stream.owner(!party02.pending&&output.player_owner==KJA_OWNER_JA&&!kja_script_blocked(&output)&&(!kja_dlgpose13s::enabled||!kja_dlgpose13s::native_control),
        kja_pose_resume::published_handback(party02.pending, output.player_owner!=KJA_OWNER_JA,
                                            kja_script_blocked(&output)!=0));
    if(h&&GetCurrentThreadId()==game_thread) {
        const bool fresh=have&&kja::age_ms(j.qpc,output.qpc,kja::frequency())<=KJA_STALE_MS;
        const bool keep=control.requested&&control.combat_mode==KJA_COMBAT_ACTION&&host.player_valid&&(fresh||host.paused)&&(!kja_script_blocked(&output)||host.paused);
        kja_item_runtime::tick(*shared,output,fresh?&j:nullptr,control.active&&output.player_owner==KJA_OWNER_JA&&control.combat_mode==KJA_COMBAT_ACTION,keep);
    }
    if (GetCurrentThreadId() == game_thread && // Leave JA control -> drop the inject blend
        (!control.active || output.player_owner != KJA_OWNER_JA || control.combat_mode != KJA_COMBAT_ACTION ||
         host.paused || host.gui || !host.foreground || kja_script_blocked(&output)))
        quickitem355_cancel();
    if(!control.active&&(kja_script_blocked(&output)||!control.requested))release_visuals();
    {static uint32_t last_reason=0xffffffffu,last_epoch=0xffffffffu;
     const auto s=kja_get_script(&output);
     if(last_reason!=s.reason||last_epoch!=s.epoch){
        log("DLG01 reason=%u epoch=%u flags=%u owner=%u mode=%u panels=%u player=%08x pos=(%.3f,%.3f,%.3f)",
            s.reason,s.epoch,s.flags,output.player_owner,scripted.mode,scripted.panel_count,scripted.player_id,
            host.feet.x,host.feet.y,host.feet.z);last_reason=s.reason;last_epoch=s.epoch;}
     static uint32_t last_forced=0;
     if(control.resume_forced!=last_forced){log("DLG01 resume fallback #%u (strict ack missed: mask=0x%02x)",control.resume_forced,control.resume_miss);last_forced=control.resume_forced;}
     // (D2): the strict path, with the JA floor lift and the frame lag of the echo it accepted.
     static uint32_t last_strict=0;
     if(control.resume_strict!=last_strict){log("DLG01 resume strict-ack #%u lift_mm=%.1f lag_frames=%u sidecar_holds=%u",control.resume_strict,
        double(control.resume_lift)*1000.0,control.resume_lag_frames,dlg02_sidecar.holds);last_strict=control.resume_strict;}
     // INT04 A1/A2: the third-person yaw-only fast accept, and every refused fallback (JA hull not clear: K2 keeps the body).
     static uint32_t last_yaw=0,last_refused=0;
     if(control.resume_yaw!=last_yaw){log("INT04 resume yaw-accept #%u frames=%u lift_mm=%.1f lag_frames=%u",control.resume_yaw,
        control.policy.yaw_frames,double(control.resume_lift)*1000.0,control.resume_lag_frames);last_yaw=control.resume_yaw;}
     if(control.fallback_refused!=last_refused){log("INT04 resume fallback refused #%u (JA hull not clear: mask=0x%02x): K2 keeps the body; "
        "retreat=%d after %ums",control.fallback_refused,control.resume_miss,int(int04_retreat_cfg.enabled),control.policy.retreat_ms);
        last_refused=control.fallback_refused;}}
    if(!control.active){ // Hook calibration while K2 animates the body (flourish, K2 combat)
        static uint64_t last_cal=0;const uint64_t nowc=kja::now();
        if(nowc-last_cal>kja::frequency()){last_cal=nowc;kja_pose::T off;
            __try{if(hook_offset_live(off)){float qq[4];kja_pose::to_quat(off,qq);
                log("hookcal: p=(%.4f,%.4f,%.4f) q_xyzw=(%.4f,%.4f,%.4f,%.4f)",off.p.x,off.p.y,off.p.z,qq[0],qq[1],qq[2],qq[3]);}}
            __except(EXCEPTION_EXECUTE_HANDLER){}}}
    const auto sync_saber_power=[&](bool defer_ignite){
        const auto saber_class=[](uint32_t c){return c==KJA_W_SABER||c==KJA_W_STAFF||c==KJA_W_SHORT;};
        const uint32_t classes[2]={polled_equipment.right.weapon_class,polled_equipment.left.weapon_class};
        const kja_equipped_weapon* hands[2]={&polled_equipment.right,&polled_equipment.left};
        const bool eligible=player_saber_authority()&&(polled_equipment.flags&KJA_EQUIP_VALID);
        const bool melee_power[2]={eligible&&kja_drawsnd01::powered_melee(*hands[0]),
                                   eligible&&kja_drawsnd01::powered_melee(*hands[1])};
        static unsigned mismatch[2]{};
        if(!eligible||!(saber_class(classes[0])||saber_class(classes[1])||melee_power[0]||melee_power[1])) {
            if(saber_power_state>=0&&output.player_owner==KJA_OWNER_K2)
                log("INTFIX01 saber owner=k2 bridge_writes=0");
            saber_power_state=saber_owned_state=-1;
            saber_owned_items[0]=saber_owned_items[1]=0;
            mismatch[0]=mismatch[1]=0;
            return;
        }

        bool drawn=input02_drawn;
        holster13s1::blade_control(drawn);
        const int want=drawn&&!defer_ignite?1:0;
        const bool acquire=saber_power_state<0;
        const bool update=want!=saber_power_state||polled_equipment.revision!=saber_power_rev;
        if(!update&&(frame%15!=0||flourish.phase!=kja_flourish::idle))return;
        __try{
            const uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);
            const uintptr_t client=app?*reinterpret_cast<uintptr_t*>(app+4):0;
            const uintptr_t cc=client?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(client):0;
            if(!cc)return;
            const int slots[2]={0x10,0x20};
            unsigned changes=0;
            for(int k=0;k<2;++k) {
                if(!saber_class(classes[k])&&!melee_power[k]){saber_owned_items[k]=0;mismatch[k]=0;continue;}
                const uint32_t id=reinterpret_cast<uint32_t(__thiscall*)(uintptr_t,int)>(0x76e610)(cc,slots[k]);
                const uintptr_t item=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(0x73f530)(client,id);
                if(melee_power[k]&&!kja_drawsnd01::same_item(item,*hands[k])) {
                    saber_owned_items[k]=0;mismatch[k]=0;continue;
                }
                const bool same=saber_owned_items[k]==item;
                saber_owned_items[k]=item;
                if(update||!item||*reinterpret_cast<const int*>(item+0x19c)==want)mismatch[k]=0;
                if(item&&*reinterpret_cast<const int*>(item+0x19c)!=want&&(update||++mismatch[k]>=2)) {
                    mismatch[k]=0;
                    const bool edge=update&&!acquire&&want!=saber_power_state;
                    if(melee_power[k]) {
                        if(kja_drawsnd01::set_power(item,want,edge&&!defer_ignite&&
                            kja_drawsnd01::audible_edge(same,saber_power_state,want)))
                            log("DRAWSND01 native power actor=%08x item=%08x base=%u draw=%d",
                                polled_equipment.player_id,id,hands[k]->base_item,want);
                    } else kja_saber_gate::call(item,want,int(edge));
                    ++changes;
                    if(!update)log("saber: K2 changed the %s blade natively; restored %s",k?"left":"right",want?"on":"off");
                }
            }
            if(acquire)log("INTFIX01 saber owner=ja power=%d quiet=1 changed_hands=%u",want,changes);
            if(update&&changes)log("saber: K2 blade %s%s",want?"on":"off",
                !acquire&&want!=saber_power_state?" (ignite animation)":"");
            saber_power_state=saber_owned_state=want;
            saber_power_rev=polled_equipment.revision;
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            kja_saber_gate::bridge_call=false;
            saber_power_state=saber_owned_state=-1;
            saber_owned_items[0]=saber_owned_items[1]=0;
            mismatch[0]=mismatch[1]=0;
            log("saber power fault");
        }
    };
    sync_saber_power(false);
    if(debug_form_vk){const bool k=(GetAsyncKeyState(int(debug_form_vk))&0x8000)!=0&&host.foreground&&!devcon_capture();
        if(k&&!debug_form_was){static const int forms[8]={0,258,259,260,261,262,263,264};debug_form_index=(debug_form_index+1)%8;
            __try{const uintptr_t srv=kja_cb_native::server();const uintptr_t pc=srv?kja_cb_native::creature(srv,combat_stream.state.player_id):0;
                if(pc){*reinterpret_cast<int*>(pc+0x1110)=forms[debug_form_index];log("debug form: CurrentForm = %d",forms[debug_form_index]);}}
            __except(EXCEPTION_EXECUTE_HANDLER){log("debug form fault");}}
        debug_form_was=k;}
    for(int n=0;n<2;++n)if(debug_script_vk[n]&&debug_script[n][0]){const bool k=(GetAsyncKeyState(int(debug_script_vk[n]))&0x8000)!=0&&host.foreground&&!devcon_capture();
        if(k&&!debug_script_was[n]){struct ExoStr{char* c;uint32_t len;};static char buf[17];
            {wchar_t inip[MAX_PATH];swprintf(inip,MAX_PATH,L"%ls\\kja_bridge.ini",directory);wchar_t w[17]{}; // re-read per press (test convenience)
             GetPrivateProfileStringW(L"kja",n?L"debug_script2":L"debug_script",L"",w,17,inip);memset(debug_script[n],0,17);
             for(int c=0;c<16&&w[c];++c)debug_script[n][c]=(w[c]<128)?char(w[c]):'_';}
            memcpy(buf,debug_script[n],17);ExoStr es{buf,uint32_t(strlen(buf))};
            __try{const uintptr_t vm=*reinterpret_cast<uintptr_t*>(0xa1b4a8);const uint32_t pid=combat_stream.state.player_id;
                if(vm&&pid!=KJA_ITEM_NONE){const int r=reinterpret_cast<int(__thiscall*)(uintptr_t,ExoStr*,uint32_t,int)>(0x6fd8d0)(vm,&es,pid,1);
                    log("debug script: RunScript(%s, player) -> %d",buf,r);}}
            __except(EXCEPTION_EXECUTE_HANDLER){log("debug script fault");}}
        debug_script_was[n]=k;}
    if(testkit_vk){const bool k=(GetAsyncKeyState(int(testkit_vk))&0x8000)!=0&&host.foreground&&!devcon_capture();
        if((k&&!testkit_was)||testkit_console){testkit_console=false;testkit_run();}
        testkit_was=k;}
    if(!trabort_run()){sabergui_apply_run();k1outfit01::tick();} // TRABORT01 and SABERGUI02 serialize their VM jobs; Chargen saber design -> KJA_SBR_* globals, once per new game
    {kja_keylog::Context log08c; // (c008 A6): physical press/release of the test-plan keys, with who owns them now
     log08c.requested=control.requested;log08c.active=control.active;log08c.paused=host.paused;log08c.gui=host.gui;
     log08c.fp=c009_fp_mode;log08c.drawn=input02_drawn;log08c.scripted=k2_scripted_scene;log08c.foreground=host.foreground; // c009 G6: fp= as INT03
     log08c.input_ctx=int(input_context);log08c.pause_mask=last_pause_mask==0xff?0u:unsigned(last_pause_mask);
     uint32_t log08k[8];uint32_t log08b=0;
     AcquireSRWLockShared(&input_lock);memcpy(log08k,keys,sizeof(log08k));log08b=buttons;ReleaseSRWLockShared(&input_lock);
     kja_keylog::logger.tick(log08k,log08b,log08c,GetTickCount64(),
         [](int code){return kja_keylog::owner_label(input01,int(input_context),code);},[](const char* line){log("%s",line);});}
    {   static uint32_t logged_drops=0;if(kja_saber_gate::dropped!=logged_drops&&frame%300==0){logged_drops=kja_saber_gate::dropped;
            log("saber gate: dropped %u native K2 saber toggles so far",logged_drops);}
        static uint32_t logged_refused=0;if(kja_attack_gate::refused!=logged_refused&&frame%60==0){logged_refused=kja_attack_gate::refused;
            log("attack gate: refused %u native player attack actions so far",logged_refused);}}
    {
        // key-down call 0x007408A0 once the JA player stands (flourish_FLOURISH_v001.h). JA keys/buttons are withheld while it plays.
        // a new JA key or mouse-button press cancels it, and the body crossfades JA -> K2 -> JA (pose_runtime blend).
        AcquireSRWLockShared(&input_lock);
        const bool x=(keys[0x2d>>5]>>(0x2d&31))&1u;
        uint32_t ja_now[8]{};
        for(unsigned k=1;k<256;++k)if(k!=0x2d&&(keymap.key_ja(kja::InputContext::action,k)||keymap.key_ja(kja::InputContext::classic,k))&&kja::bit(keys,k))kja::set_bit(ja_now,k,true);
        const uint32_t btn_now=buttons&3u;
        ReleaseSRWLockShared(&input_lock);
        bool press=(btn_now&~flourish_buttons_was)!=0,attack_press=press,move_held=false;
        for(unsigned k=1;k<256;++k){
            const auto& action=input01.action[kja_input::Action][k];
            const bool move=action=="forward"||action=="back"||action=="left"||action=="right";
            if(move&&kja::bit(ja_now,k))move_held=true;
            if(!move&&kja::bit(ja_now,k)&&!kja::bit(flourish_keys_was,k))attack_press=true;
        }
        for(int i=0;i<8;++i)if(ja_now[i]&~flourish_keys_was[i])press=true;
        memcpy(flourish_keys_was,ja_now,sizeof(ja_now));flourish_buttons_was=btn_now;
        const kja::InputContext ctx=control.combat_mode==KJA_COMBAT_CLASSIC&&host.in_combat?kja::InputContext::classic:kja::InputContext::action;
        kja_flourish::Input in{};in.t=double(kja::now())/double(kja::frequency());
        in.active=!stun_player_held&&control.active&&have&&!(j.flags&KJA_JA_DEAD)&&!kja_throw::yielding()&&!classic_cursor&&!host.paused&&!kja_script_blocked(&output)&&output.player_owner==KJA_OWNER_JA;
        const bool fppad53_fp=fppad53_actions&&control.combat_mode==KJA_COMBAT_ACTION&&fpv01_boundary();
        const bool raw_flourish=x&&!flourish_was&&control.active&&!classic_cursor&&!keymap.key_ja(ctx,0x2d)&&input02_drawn;
        in.x_edge=fppad53_fp?(fppad53_flourish_edge&&in.active&&input02_drawn&&!interacting&&!item_holding):raw_flourish;
        if(fppad53_fp&&in.x_edge){
            static uint64_t last_flourish=0;
            const auto wall=GetTickCount64();
            if(!last_flourish||wall-last_flourish>=200){
                last_flourish=wall;
                log("FPPAD53 flourish source=%s camera=fp right=%u left=%u",
                    fppad53_flourish_pad?"pad_down":"keyboard_x",polled_equipment.right.weapon_class,polled_equipment.left.weapon_class);
            }
        }
        in.cancel_edge=press;
        // A new loadout invalidates this request; no old native object is retained.
        if(flourish.phase!=kja_flourish::idle&&flourish_revision!=polled_equipment.revision){
            flourish_abort("loadout changed"); // FLOURISH04 change 7, logged abort
        }
        flourish_revision=polled_equipment.revision;
        in.grounded=have&&(j.flags&KJA_JA_ON_GROUND)!=0;
        in.speed=have?std::sqrt(j.velocity_k2.x*j.velocity_k2.x+j.velocity_k2.y*j.velocity_k2.y):99.f;
        const uint32_t right=polled_equipment.right.weapon_class,left=polled_equipment.left.weapon_class;
        const auto ja_action=kja_get_script_status(&j);
        in.run_ok=control.combat_mode==KJA_COMBAT_ACTION&&in.grounded&&flourish_cfg.custom==1
            &&ja_action.tag==KJA_SCRIPT_TAG
            &&!(j.flags&(KJA_JA_ACROBATIC|KJA_JA_WALL_MOVE|KJA_JA_FORCE_JUMP))
            &&(polled_equipment.flags&KJA_EQUIP_VALID)&&left==KJA_W_NONE
            &&(right==KJA_W_SABER||right==KJA_W_SHORT||right==KJA_W_MELEE||right==KJA_W_PISTOL);
        in.moving=move_held||(std::isfinite(in.speed)&&in.speed>.6f);
        in.attack_edge=attack_press||btn_now!=0||ja_action.weapon_time>0||kja_force02::yielding();
        // First person - an X press while firing is queued (fp_flourish_queue_ms) and moving no longer refuses it.
        static kja_fprifle01::XQueue fpr_xq;
        if(fpvm01_request_flourish(in)){fpr_xq.reset();in.x_edge=false;}
        else in.x_edge=fpr_xq.step(in.t,in.x_edge,in.active,in.attack_edge,fpv01_boundary(),kja_fprifle01::queue_s);
        // FPBODYANIM: first-person X is owned above or withheld. Never let a missing FP clip enter a full-body native flourish.
        if(fpv01_boundary()&&flourish_cfg.fp_block_stock){
            if(in.x_edge)log("FPBODYANIM2 flourish result=withheld right=%u left=%u reason=no_exported_first_person_route",right,left);
            if(flourish_direct.active)flourish_stop_direct();
            kja_flourish::reset(flourish);fpr_xq.reset();in.x_edge=false;
        }
        if(fpv01_boundary()&&!(right>=KJA_W_PISTOL&&right<=KJA_W_HEAVY)&&!kja_fp10::config.body_flourish)in.x_edge=false;
        in.playing=(flourish.phase==kja_flourish::blend_in||flourish.phase==kja_flourish::hold)?(flourish_direct.active?kja_flourish::confirmed_playing(flourish_direct):kja_flourish::anim_playing()):-1;
        const int before=flourish.phase,seen=flourish.seen_id;
        const uint32_t n_cancel=flourish.cancelled,n_refused=flourish.refused,n_early=flourish.early,n_skipped=flourish.skipped;
        const char* why=nullptr;
        // Finish our fade before the one-shot's native end/transition; use the
        // actual resolved resource length (mods may supply shorter clips).
        auto shot_cfg=flourish_cfg;
        if(flourish_direct.active&&flourish.anim_seen){
            const double remaining=flourish_direct.length-(flourish.t_seen-flourish_direct.start)-.04;
            // FLOURISH04 change 4. Stock row = min(flourish_ms, clip); a custom clip holds to
            // its own end (<= flourish_max_ms), otherwise the 6.0 s / 5.8 s clips blended back to JA at 1.25 s and
            // stop_direct removed them.
            shot_cfg.length_s=kja_flourish::shot_length(flourish_cfg,flourish_direct,remaining);
        }
        const int req=kja_flourish::step(flourish,shot_cfg,in);
        if(req&kja_flourish::req_native){
            const bool direct=control.combat_mode==KJA_COMBAT_ACTION;
            // PlayAnimation-pairing guess, which can read a companion or a nearby saber NPC).

            const auto combat_before=direct&&kja_intfix03::available()?kja_intfix03::read(true):kja_intfix03::Sample{};
            kja_intfix03::bridge_stock=!direct;
            const auto r=direct?kja_flourish::start_direct(flourish_direct,flourish_cfg,in.t,polled_equipment.revision,
                kja_flourish::Equip{(polled_equipment.flags&KJA_EQUIP_VALID)!=0,polled_equipment.right.weapon_class,polled_equipment.left.weapon_class,fpv01_boundary()&&kja_fp10::config.body_flourish},flourish.upper)
                :kja_flourish::call_native(flourish_cfg.ignite);
            kja_intfix03::bridge_stock=false;
            if(direct)kja_intfix03::start(combat_before,true,r.ok);
            if(direct)log("flourish: direct 0x27AE row=0x%X wield=%d current=0x%X looping=%d queue=%u result=%s upper=%d",
                flourish_direct.row,r.wield,flourish_direct.current,flourish_direct.looping,
                flourish_direct.queue,r.ok?"submitted":"refused",int(flourish.upper));
            // FLOURISH04 change 5, same prefix (existing greps match) plus the custom clip
            // evidence: profile, variant, why the stock row was used, and the K2 one-shot sound result.
            if(direct&&r.ok)log("flourish: native lease name=%s model=%s flags=0x%X length=%.3f repairs=0 custom=%s variant=%s fallback=[%s] audio=%s result=%d",
                flourish_direct.name,flourish_direct.model,kja_flourish::direct_flags,double(flourish_direct.length),
                kja_flourish::custom_profile_name(flourish_direct.profile),
                flourish_direct.profile?(flourish_direct.alternate?"alternate":"primary"):"-",
                *flourish_direct.why?flourish_direct.why:"-",flourish_direct.audio,flourish_direct.audio_result);
            if(direct&&kja_fphuman::body_clip_route&&fpv01_boundary()){
                const char* wanted=kja_fphuman::flourish_clip(right,left);
                log("FPHUMAN flourish wanted=%s result=%s actual=%s reason=%s",wanted?wanted:"<no_contract>",r.ok?"submitted":"refused",flourish_direct.name[0]?flourish_direct.name:"-",flourish_direct.why);
            }
            kja_flourish::started(flourish,in.t,r.ok);if(!r.ok)why="K2 refused (missing clip, unsupported model or busy)";
            if(!direct)log("flourish: native 0x007408A0 %s (cooldown %d -> %d, wield %d, K2 move axes %.2f,%.2f%s, JA speed %.2f m/s)%s",
                r.ok?"started":"refused",r.cooldown_before,r.cooldown_after,r.wield,double(r.axis_f),double(r.axis_s),
                r.axes_zeroed?" cleared":" unavailable",double(in.speed),r.fault?" FAULT":"");
        }
        if(flourish.seen_id&&flourish.seen_id!=seen)log("flourish: K2 plays 0x%X (%s)",unsigned(flourish.seen_id),
            flourish.seen_id==0x27ae?"standing g?w1":"overlay G?F1: K2 thinks the player is moving");
        if(flourish.phase!=before){
            // Name step's own inactive reset (was "hold -> idle w=1.00" with no reason).
            if(!why)why=!in.active?"inactive":flourish.cancelled!=n_cancel?"JA input":flourish.refused!=n_refused?"K2 animation never started"
                :flourish.early!=n_early?"K2 animation ended early":flourish.skipped!=n_skipped?"JA still moving or airborne":"";
            log("flourish: %s -> %s w=%.2f%s%s",kja_flourish::phase_name(before),kja_flourish::phase_name(flourish.phase),
                double(flourish.w),*why?" by ":"",why);
        }
        if(req&kja_flourish::req_resync)flourish_saber_resync();
        if(flourish.phase==kja_flourish::idle||flourish.phase==kja_flourish::pending)flourish_stop_direct();
        flourish_was=x;
    }
    kja_perf106::perf01::mark(5);
    input_context=kja_classic::context(control.active||classic_gameplay,control.combat_mode==KJA_COMBAT_CLASSIC,classic_cursor);
    fix13r_cursor_tick(); // after this frame's module gate, authority and input context
    grenade01_frame(scripted);
    uint32_t ordnanceX=0,ordnanceY=0,ordnanceWheel=0;
    AcquireSRWLockShared(&input_lock);
    ordnanceX=dx;ordnanceY=dy;ordnanceWheel=wheel+md13s1_pad_wheel;
    ReleaseSRWLockShared(&input_lock);
    grenade01_picker_input(ordnanceX,ordnanceY,ordnanceWheel);
    const bool ordnancePicker=ordnance_host::keyboard.picker();
    AcquireSRWLockShared(&input_lock);
    for(unsigned k=0;k<256;++k)input01_physical[k]=kja::bit(keys,k);
    for(unsigned b=0;b<5;++b)input01_physical[256+b]=(buttons&(1u<<b))!=0;
    md13s1_pad_merge(input01_physical);
    if(forcewheel50::frame_input){
        input01_physical[0x38]=input01_physical[0xb8]=false;
        if(forcewheel50::key>0)input01_physical[forcewheel50::key]=false;
    }
    if(mdmove13s1_bridge::manual_effective149()&&md13s1_pad_action("mdguard"))
        input01_physical[mdmove13s1_bridge::guardKey]=true;
    bind55::armed=mdmove13s1_bridge::manual_effective149(); // Block on a mouse button = the claimed block key
    { // Block key edges (keyboard key / right mouse / pad LT) while the Manual arm is evaluated
        static int last63=-2;static unsigned n63=0;const int gk63=mdmove13s1_bridge::guardKey;
        const int now63=!bind55::armed?-1:((gk63>0&&gk63<256&&input01_physical[gk63])?1:0)|(bind55::block_down()?2:0)|
            (md13s1_pad_action("mdguard")?4:0);
        if(now63!=last63&&n63<400){++n63;last63=now63;
            if(now63>=0)log("MDDUEL63a block_key held=%d caps_or_key=%d rmb=%d pad=%d",int(now63>0),now63&1,(now63>>1)&1,(now63>>2)&1);
            else log("MDDUEL63a block_key arm=off (Manual not effective)");}
    }
    if(bind55::armed&&bind55::block_down())input01_physical[mdmove13s1_bridge::guardKey]=true;
    if(kja_ads57::frame(bind55::armed&&(bind55::block_down()||md13s1_pad_action("mdguard")),bind55::ranged,bind55::armed, // Block button / pad LT with a ranged weapon = aim
        kja_ads57::down_of(kja_stunblock13o::effects_of,polled_equipment.player_id,kja_stunblock13o::GuardMask),
        kja_blaster::ranged(polled_equipment.right.weapon_class)?uint32_t(polled_equipment.right.weapon_class):uint32_t(polled_equipment.left.weapon_class),
        kja_blaster::ranged(polled_equipment.right.weapon_class)&&kja_blaster::ranged(polled_equipment.left.weapon_class))){
        const int gk=int(mdmove13s1_bridge::guardKey);if(gk>0&&gk<256)input01_physical[gk]=kja::bit(keys,unsigned(gk)); // aiming is not a block; the keyboard block key still blocks
        if(kja_ads57::cfg.walk){const int k=input01.special("walk");if(k>0&&k<256)input01_physical[k]=true;}
        if(kja_ads57::cfg.no_jump){const int k=input01.special("jump");if(k>0&&k<256)input01_physical[k]=false;}
    }
    if (ordnance_host::admitted && ordnance_host::keyboard.owned)
        input01_physical[grenade01_cfg.dik]=false;
    if (ordnance_host::keyboard.suppressAlt()) input01_physical[quick_ordnance::leftAlt]=false;
    if (ordnance_host::pointer.blocked(ordnancePicker)) input01_physical[256]=false;
    if (ordnance_host::rightPointer.blocked(ordnancePicker)) input01_physical[257]=false;
    input01_latch.sample(int(input_context),input01_physical,input01_effective);
    if (ordnance_host::admitted && ordnance_host::keyboard.owned)
        input01_effective[grenade01_cfg.dik]=false;
    if (ordnance_host::keyboard.suppressAlt()) input01_effective[quick_ordnance::leftAlt]=false;
    if (ordnance_host::pointer.blocked(ordnancePicker)) input01_effective[256]=false;
    if (ordnance_host::rightPointer.blocked(ordnancePicker)) input01_effective[257]=false;
    freelook02_input.pass_mouse=bind55::keyalt&&input01.special("freelook")==bind55::alt_key; // Free look on the alt key never eats Alt + LMB
    freelook02_input.sample(input01,int(input_context),input01_physical,input01_effective,
        control.active&&host.foreground&&!host.paused&&!host.gui&&!kja_script_blocked(&output));
    memset(output.keys_down,0,sizeof(output.keys_down));
    for(unsigned k=1;k<256;++k)if(input01_effective[k]&&keymap.key_ja(input_context,k))kja::set_bit(output.keys_down,k,true);
    mdcam13s1_keys(); // only F11 sideband, under input_lock
    output.mouse_buttons=0;
    for(unsigned b=0;b<5;++b)if(input01_effective[256+b]&&keymap.mouse_ja(input_context,b))output.mouse_buttons|=1u<<b;
    const bool fp18_draw_block=fpvm01_block_fire();
    fpvm01_recover_draw_input(fp18_draw_block,stun_player_held||flourish.withhold()||kja_force02::yielding()||kja_throw::yielding());
    input02_mask_attacks();
    if(fp18_draw_block)for(const char* action:{"attack","altattack"}){const int key=input01.special(action);
        if(key>0&&key<256)kja::set_bit(output.keys_down,unsigned(key),false);
        else if(key>=256&&key<=260)output.mouse_buttons&=~(1u<<(key-256));}
    input02_forward_draw(explicit_draw||(hy7_input.request_draw&&!interacting),
        flourish.withhold()||stun_player_held||kja_force02::yielding()||kja_throw::yielding());
    crash354::mark(frame,crash354::draw_input);
    holster13s1::publish_action_drawn();
    crash354::mark(frame,crash354::holster_trace);
    if (holster326::enabled) holster326::sample(peer ? &j : nullptr, scripted);
    crash354::mark(frame,crash354::baton);
    kja_baton_native::tick(polled_equipment,frame,output.qpc,output.player_owner,party01_valid?int(input02_drawn):-1,kja::frequency(),log);
    crash354::mark(frame,crash354::input_tail);
    if(flourish.withhold()||kja_rageanim::withhold()){memset(output.keys_down,0,sizeof(output.keys_down));output.mouse_buttons=0;}
    if(stun_player_held){memset(output.keys_down,0,sizeof(output.keys_down));output.mouse_buttons=0;}
    if(kja_force02::yielding())output.mouse_buttons=0; // No swing mid-cast
    if(forcewheel50::pointer_block()){
        output.mouse_buttons=0;
        for(const char* action:{"attack","altattack"}){const int key=input01.special(action);
            if(key>0&&key<256)kja::set_bit(output.keys_down,unsigned(key),false);}
    }
    mouse_totals.sample(dx,dy,wheel,!forcewheel50::frame_input&&!ordnancePicker&&keymap.mouse_ja(input_context,5),
        !forcewheel50::frame_input&&!ordnancePicker&&keymap.mouse_ja(input_context,6),routed_dx,routed_dy,routed_wheel);
    forcewheel50::route_pad(md13s1_pad_dx,md13s1_pad_dy);
    const uint32_t md13s1_dx=routed_dx+forcewheel50::pad_x,md13s1_dy=routed_dy+forcewheel50::pad_y,md13s1_wheel=routed_wheel;
    memcpy(&output.mouse_dx_total,&md13s1_dx,4);memcpy(&output.mouse_dy_total,&md13s1_dy,4);memcpy(&output.mouse_wheel_total,&md13s1_wheel,4);
    ReleaseSRWLockShared(&input_lock);
    {static uint64_t last_diag=0;static uint64_t last_writes=0,last_rejects=0;static uint32_t last_deps=0,last_cull_hits=0;const uint64_t now=kja::now();
     if(control.active&&now-last_diag>2*kja::frequency()){last_diag=now;
        float root_z=0.f;int root_f11=-1,att_f11=0;char att_names[96]{};
        __try{if(root_gob){root_z=*reinterpret_cast<float*>(root_gob+0xac);root_f11=*reinterpret_cast<uint8_t*>(root_gob+0x11);}
            for(int i=0;i<cull_count;++i){const uintptr_t a=cull_list[i].gob;att_f11+=*reinterpret_cast<uint8_t*>(a+0x11)?1:0;
                const uintptr_t am=*reinterpret_cast<uintptr_t*>(a+0x84);
                if(am&&strlen(att_names)<80){char nm[17]{};memcpy(nm,reinterpret_cast<const void*>(am+8),16);strcat_s(att_names,nm);strcat_s(att_names,",");}}}
        __except(EXCEPTION_EXECUTE_HANDLER){}
        log("pose: state=%s model=%.32s ready=%d writes=+%u rejects=+%u clamp=%.3f us=%.1f deps=+%u cullhook=+%u root_z=%.2f root_f11=%d att=%d[%s] att_f11=%d reject=%s",
            pose_stream.state?pose_stream.state:"?",pose_stream.cache.name,pose_stream.ready,
            unsigned(pose_stream.writes-last_writes),unsigned(pose_stream.rejects-last_rejects),double(pose_stream.max_clamp),double(pose_stream.retarget_us),
            unsigned(dependents_sent-last_deps),unsigned(cull_hook_hits-last_cull_hits),double(root_z),root_f11,cull_count,att_names,att_f11,
            kja_pose::reason(pose_stream.rejection)); // Epoch lockouts show in the bridge log, not only the CSV
        last_writes=pose_stream.writes;last_rejects=pose_stream.rejects;last_deps=dependents_sent;last_cull_hits=cull_hook_hits;}}
    crash354::mark(frame,crash354::player_droid);
    kja_playdroid_native::animate(j,control.active&&peer&&!host.paused&&!host.gui&&output.player_owner==KJA_OWNER_JA,
        playdroid_previous_pose&&playdroid_previous_player==polled_equipment.player_id,kja_force02::yielding()||kja_throw::yielding()||stun_player_held||flourish.withhold()
        ||(output.mouse_buttons&3)!=0);
    packstall241::boundary(packstall241::droid_sound);
    { // Same Live/JA-owner terms as animate above; the K2 hooks act on this in the next native update.
        // Gates (droidsnd_DROIDSND01_v002.h gate_of): pause, menus, dialogue/cutscene, JA dead/stale/paused/following, K2
        // stun-family and knockdown effects here; K2 dead/debilitated/dialogue or busy animation are sampled natively inside.
        static uint64_t droidsnd_last=0;const uint64_t droidsnd_now=kja::now();
        const double dt_ms=droidsnd_last?double(droidsnd_now-droidsnd_last)*1000.0/double(kja::frequency()):0.0;droidsnd_last=droidsnd_now;
        kja_droidsnd2_native::Input in;
        in.cc=droidsnd_client_player(); // always: a hand-back restore needs the current body
        in.live=control.active&&output.player_owner==KJA_OWNER_JA;
        in.peer=peer;in.paused=host.paused;in.menu=host.gui;in.scene=k2_scripted_scene;
        in.ja_dead=have&&(j.flags&KJA_JA_DEAD)!=0;in.ja_idle=have&&(j.flags&(KJA_JA_PAUSED|KJA_JA_FOLLOWING))!=0;
        in.ja_air=have&&(j.flags&(KJA_JA_IN_AIR|KJA_JA_FORCE_JUMP|KJA_JA_WALL_MOVE|KJA_JA_ACROBATIC))!=0;
        in.k2_held=stun_player_held;in.k2_knockdown=(kja_enemy::runtime.player_effects.mask&KJA_NPC_E_KNOCKDOWN)!=0;
        in.vx=j.velocity_k2.x;in.vy=j.velocity_k2.y;
        in.droid=kja_playdroid_native::controlled();
        in.pose_mapped=playdroid_previous_pose&&playdroid_previous_player==polled_equipment.player_id;
        in.fallback_run=kja_playdroid_native::sample.run;
        kja_droidsnd2_native::frame(in,dt_ms);
    }
    packstall241::boundary(packstall241::bridge_sound);
    // Pose rejection is cosmetic; JA transform/combat ownership remains intact.
    {static kja_party01::Memory logged;
     // An empty cache name means build bailed on a null root/model (gob still loading).
     // not a missing map; only a named model may claim no_pose_map (and burn the once-per-id memory).
     if(control.active&&pose_stream.state&&!strcmp(pose_stream.state,"unsupported_or_incomplete_model")&&pose_stream.cache.name[0]
        &&logged.get(polled_equipment.player_id)<0){
        logged.put(polled_equipment.player_id,true);
        log("PARTY01 pose fallback player=%08x model=%.32s transform_only=1 combat=JA reason=no_pose_map",
            polled_equipment.player_id,pose_stream.cache.name);}}
    // JA's sound follows Kotor Academy activity, so the saber hum and footsteps never play in K2 menus, with F10
    // off, or behind alt-tab. Sent through the existing EXEC command slot when it is free (never over a pending teleport).
    if(md13s1_volume)md13s1_audio_tick(h);
    else
    {static int audio_state=-1;const int want=control.active&&!classic_cursor?1:0;
     if(want!=audio_state&&h){kja_ja_block ackb{};const bool got=kja::read(shared->ja,ackb)&&kja::age_ms(ackb.qpc,kja::now(),kja::frequency())<=KJA_STALE_MS;
        if(got&&!control.pending(output,&ackb,kja::now(),kja::frequency())&&!control.motion.waiting){
            output.command=KJA_CMD_EXEC;strcpy_s(output.command_text,want?"s_volume 0.8":"s_volume 0");
            control.stamp_command(output,kja::now());control.external_pending=true;audio_state=want;}}}
    // JA's player vocal set is muted while
    // the K2 player body is bound to a WOOKIEE01 profile. Same free-slot rule as the s_volume command above (never over a pending one).
    {static int vocal_state=-1;const int want=(kja_wookiee::enabled&&pose_stream.cache.wk.prof)?0:1;
     if(want!=vocal_state&&h){kja_ja_block ackb{};const bool got=kja::read(shared->ja,ackb)&&kja::age_ms(ackb.qpc,kja::now(),kja::frequency())<=KJA_STALE_MS;
        if(got&&!control.pending(output,&ackb,kja::now(),kja::frequency())&&!control.motion.waiting){
            output.command=KJA_CMD_EXEC;strcpy_s(output.command_text,want?"set kja_player_vocal 1":"set kja_player_vocal 0");
            control.stamp_command(output,kja::now());control.external_pending=true;vocal_state=want;
            log("WOOKIEE01 player_vocal=%d map=%.32s",want,pose_stream.cache.name);}}}
    crash354::mark(frame,crash354::footstep);
    { // Per pose slot body + K2-state gates; the adapter plays K2's PlayFootstep for new JA foot contacts.
        namespace fs=kja_footstep_native;namespace fp=kja_footstep_policy;
        if(fs::cfg.enabled&&!fs::faulted){
            fs::FrameIn in;in.now_qpc=kja::now();in.freq=kja::frequency();
            const bool fresh_j=have&&kja::age_ms(j.qpc,in.now_qpc,in.freq)<=KJA_STALE_MS;
            uint32_t common=fp::G_NONE;
            if(host.paused||(fresh_j&&(j.flags&KJA_JA_PAUSED)))common|=fp::G_PAUSED;
            if(host.gui||classic_cursor)common|=fp::G_MENU;
            if(k2_scripted_scene)common|=fp::G_SCENE;
            if(host.scripted_reason||kja_script_blocked(&output))common|=fp::G_SCRIPT;
            if(!peer)common|=fp::G_PEER;
            fs::Body& pb=in.body[0];pb.player=true;
            pb.cc=control.active&&host.player_valid?fs::client_player():0;pb.live=pb.cc!=0;pb.gate=common;
            if(output.player_owner!=KJA_OWNER_JA||(fresh_j&&(j.flags&KJA_JA_FOLLOWING)))pb.gate|=fp::G_HANDBACK;
            if(fresh_j&&(j.flags&KJA_JA_DEAD))pb.gate|=fp::G_JA_DEAD;
            if(stun_player_held)pb.gate|=fp::G_STUN;
            if(kja_enemy::runtime.player_effects.mask&KJA_NPC_E_KNOCKDOWN)pb.gate|=fp::G_KNOCKDOWN;
            pb.airborne=fresh_j&&(j.flags&KJA_JA_IN_AIR)!=0;
            pb.speed_mps=fresh_j?std::hypot(j.velocity_k2.x,j.velocity_k2.y):0.f;
            auto& rt=kja_enemy::runtime;
            if(fs::cfg.npc&&control.active&&rt.live())for(int i=0;i<int(KJA_NPC_SLOTS)&&i+1<fs::Slots;++i){
                const auto& os=rt.owner.slot[i];const auto& r=rt.slot[i];fs::Body& b=in.body[i+1];
                if(os.state!=KJA_NPC_OWNED||!r.active_echo||!r.have_transform)continue; // ENEMY01 render resolves under the same terms
                const uintptr_t c=kja_enemy_native::creature(os.object_id);
                b.server=c;b.cc=c?kja_enemy_native::client_creature(c):0;b.object_id=os.object_id;b.live=b.cc!=0;b.gate=common;
                if(r.status.state!=KJA_NPC_JA_ACTIVE||r.status.object_id!=os.object_id)b.gate|=fp::G_HANDBACK;
                if(r.grant.hp<=0)b.gate|=fp::G_K2_DEAD;
                if(kja_stun::held(r.effects.mask)||(r.status.flags&KJA_NPC_S_HELD))b.gate|=fp::G_STUN;
                if((r.effects.mask&KJA_NPC_E_KNOCKDOWN)||(r.status.flags&KJA_NPC_S_KNOCKDOWN))b.gate|=fp::G_KNOCKDOWN;
                b.native_clip=r.native_clip.active;b.airborne=!(r.status.flags&KJA_NPC_S_GROUND);
                const float vx=kja_follow::bits_float(r.status.reserved[0]),vy=kja_follow::bits_float(r.status.reserved[1]);
                b.speed_mps=std::isfinite(vx)&&std::isfinite(vy)?std::hypot(vx,vy):0.f;
            }
            fs::frame(in);
        }
    }
    packstall241::boundary(packstall241::actions);
    bool held_throw_press = false;
    crash354::mark(frame,crash354::throw_input);
    { // Route the semantic attack actions before publishing either to JA.
        auto sc=[](uint32_t c){return c==KJA_W_SABER||c==KJA_W_STAFF||c==KJA_W_SHORT;};
        const bool saber=kja_valid_loadout(&polled_equipment)&&(sc(polled_equipment.right.weapon_class)||sc(polled_equipment.left.weapon_class));
        const auto now=kja::now(),freq=kja::frequency();
        const bool fresh=have&&kja::age_ms(j.qpc,now,freq)<=KJA_STALE_MS;
        const int attack_key=input01.special("attack"),alt_key=input01.special("altattack");
        auto command_down=[&](int key){
            return key>0&&key<256?kja::bit(output.keys_down,unsigned(key)):
                key>=256&&key<=260?(output.mouse_buttons&(1u<<(key-256)))!=0:false;};
        auto clear_command=[&](int key){
            if(key>0&&key<256)kja::set_bit(output.keys_down,unsigned(key),false);
            else if(key>=256&&key<=260)output.mouse_buttons&=~(1u<<(key-256));
        };
        const uint32_t native_attack_buttons=kja_kickkey::throw_buttons(kickkey01_enabled,
            (command_down(attack_key)?1u:0u)|(command_down(alt_key)?2u:0u),input02_drawn,saber);
        const bool native_mode=kja_throw::rt.mode==KJA_THROW_MODE_NATIVE;
        const bool managed_alt=native_mode&&input02_drawn&&saber&&
            output.combat_mode==KJA_COMBAT_ACTION&&output.player_owner==KJA_OWNER_JA;
        const bool eligible=input02_active&&party01_valid&&input02_drawn&&saber&&fresh&&peer&&
            (j.flags&KJA_JA_INPUT_LIVE)&&!(j.flags&(KJA_JA_DEAD|KJA_JA_PAUSED|KJA_JA_FOLLOWING))&&
            control.active&&output.combat_mode==KJA_COMBAT_ACTION&&output.player_owner==KJA_OWNER_JA&&
            host.player_valid&&host.foreground&&!host.paused&&!host.gui&&!classic_cursor&&
            !k2_scripted_scene&&!scripted.loading&&!kja_script_blocked(&output)&&!control.lease_now();
        const bool held_route=sc(polled_equipment.right.weapon_class)&&kja_throw::original;
        const bool manual_guard=mdmove13s1_bridge::manual_effective149();
        const int guard_key=mdmove13s1_bridge::guardKey;
        const kja_specialrc::Context context{polled_equipment.player_id,kja_target02::area,polled_equipment.revision,
            polled_equipment.right.object_id,polled_equipment.left.object_id,kja_get_script(&output).epoch};
        auto& sent=kja_specialrc::sent_seq;
        if(sent){
            if(sent!=output.command_seq||(fresh&&j.ack_command_seq==sent))sent=0;
            else if(!eligible||!native_mode||!kja_specialrc::sent_context.matches(context)){
                output.command=KJA_CMD_NONE;
                output.command_text[0]=0;
                control.stamp_command(output,now);
                control.external_pending=false;
                sent=0;
            }
        }
        const auto special=kja_specialrc::tick(output,j,context,managed_alt,eligible,held_route,
            kja_throwfix02_host::active()||kja_throw::yielding()||kja_force02::yielding(),
            (output.command==KJA_CMD_NONE||j.ack_command_seq==output.command_seq)&&!control.motion.waiting,
            input02_attack_down[1],input02_attack_down[0],(native_attack_buttons&2u)!=0,
            (native_attack_buttons&1u)!=0,manual_guard&&md13s1_pad_action("mdguard")&&command_down(guard_key),now);
        kja_throwfix02_host::right_button.claimed=special.held;
        held_throw_press=special.start_held;
        if(special.mask_alt)clear_command(alt_key);
        if(special.mask_attack)clear_command(attack_key);
        if(special.guard&&manual_guard){
            input01_effective[guard_key]=true;
            kja::set_bit(output.keys_down,unsigned(guard_key),true);
        }
        if(special.request){
            control.stamp_command(output,now);
            control.external_pending=true;
            sent=output.command_seq;
            kja_specialrc::sent_context=context;
        }
        kja_throw::keyalt57_on=bind55::keyalt&&bind55::throw_key>0;kja_throw::keyalt57_hold_ms=bind55::throw_hold_ms;
        kja_throw::keyalt57_held=bind55::key_down(bind55::throw_key);kja_throw::keyalt57_alt=bind55::key_down(0x38);
        kja_throw::keyalt57_pad_alt=md13s1_pad_live()&&md13s1_pad_action("altattack"); // Pad alt tap keeps throwing
        const uint32_t throw_buttons=native_mode&&!special.tap?native_attack_buttons&~2u:native_attack_buttons;
        const kja_throw::Inputs ti{control.active,output.combat_mode==KJA_COMBAT_ACTION,host.paused,
            k2_scripted_scene||kja_force02::yielding()||kja_script_blocked(&output)!=0,host.player_valid,output.player_owner==KJA_OWNER_JA,saber,throw_buttons,
            native_mode&&!special.tap&&!special.tap_release};
        // Keep the stock wound observer; this closure has no exact throw-cut route.
        const bool classic_observe=native_enabled&&output.combat_mode==KJA_COMBAT_CLASSIC&&
            output.player_owner!=KJA_OWNER_JA&&host.player_valid&&host.foreground&&!host.gui&&!host.paused&&
            !scripted.loading&&!scripted.no_world&&!scripted.fault&&!k2_scripted_scene&&!module_rt.held()&&
            !host.scripted_reason&&classic_impact::world_clear()&&kja_dism4_native::presentation_enabled;
        classic_impact::frame(classic_observe);
        kja_classic_throw02::observe(classic_observe&&classic_impact::world_clear(),polled_equipment.player_id,combat_stream.state.area_id);
        kja_classic_throw02::harvest();
        const bool action51=native_enabled&&fresh&&output.combat_mode==KJA_COMBAT_ACTION&&
            (output.flags&KJA_K2_PASSTHROUGH)&&output.player_owner==KJA_OWNER_JA&&
            host.player_valid&&host.foreground&&!host.gui&&!host.paused&&
            !scripted.loading&&!scripted.no_world&&!scripted.fault&&!k2_scripted_scene&&
            !module_rt.held()&&!kja_script_blocked(&output);
        kja_classic_throw02::action_frame51(action51);
        combat_stream.assist51_before_release(action51);
        kja_throw_trace::tick(output.combat_mode,host.paused,kja::now(),kja::frequency());
        kja_los::frame(control.requested&&output.combat_mode==KJA_COMBAT_ACTION&&output.player_owner==KJA_OWNER_JA&&!k2_scripted_scene,
            host.paused,fresh,j.feet_k2); // Arm deadline, Live gate, JA feet for the placeable test
        const uint32_t throw_sequence_before=kja_throw::rt.st.sequence;
        // Snapshot BEFORE the native dispatch; never authorize a pre-existing run.
        kja_cast_observer::Snapshot throw_before13k;
        if(throw_upper13k&&throw_move&&kja_throw::original&&!kja_throw::yielding()&&kja_throw::rt.button_was&&!((native_attack_buttons>>kja_throw::rt.button)&1u)){
            cast_pose_proof.reset();throw_before13k=cast_observer_snapshot();
        }
        kja_throw::tick(output,fresh?&j:nullptr,ti,kja::now(),kja::frequency());
        if(kja_throw::rt.st.sequence!=throw_sequence_before){
            kja_throw_trace::queued(kja_throw::rt.st.sequence,kja_throw::rt.st.spell,kja_throw::rt.st.target,kja_throw::rt.st.busy_ms);
            if(throw_upper13k&&throw_move&&kja_throw::original){
                kja_cast_observer::Settings cfg;cfg.blend_qualified=true;cfg.native_throw=true;
                // Native throw events own release/catch; no extra authored fade or JA gesture.
                cfg.blend_ms=1;cfg.fade_ms=1;cfg.pending_ms=kja_throw::rt.st.busy_ms;
                cast_observer.accepted(++cast_serial,kja_throw::rt.st.spell,true,cast_observer_context(),throw_before13k,
                    GetTickCount64(),kja_throw::rt.st.busy_ms,cfg);
                cast_application.begin(cast_serial);cast_trace_gate.accepted(cast_serial);
                log("THROWMOVE13K accepted cast=%llu seq=%u row=%u window=%u phase=%s reason=%s root_legs=JA hooks=K2",cast_serial,
                    kja_throw::rt.st.sequence,kja_throw::rt.st.spell,kja_throw::rt.st.busy_ms,
                    kja_cast_observer::name(cast_observer.phase),kja_cast_observer::name(cast_observer.reason));
            }
        }
    }
    uint32_t input02_total=0;AcquireSRWLockShared(&input_lock);input02_total=wheel+md13s1_pad_wheel;ReleaseSRWLockShared(&input_lock);
    // INT04: one fresh game-thread offer owns action scrolling. Detected mine previews include armed R outside
    // combat; normal armed/unrelated/combat wheel stays Force. Native dispatch reach and drawn LMB are unchanged.
    input02_total=grenade01_wheel_total(input02_total);
    input02_total=kja_int04_flow::wheel_total(input02_total,input02_active&&party01_valid,input02_drawn,
        input02_toggle_down||input02_draw_down,k2_scripted_scene||host.gui||host.paused||control.lease_now());
    // without a selection takes the nearest hostile inside a 60-degree cone of the camera forward and the Force range.

    crash354::mark(frame,crash354::force_target);
    const uint32_t force_selection=kja_target02::force_target();
    uint32_t force_target=force_selection; // INT03: a holstered door/container/NPC selection is no Force target
    // The native aim selection
    // can be an ally standing in front. Targeted Force powers are hostile-only (self/party powers route to self), so a
    // selection that is not one of CB01's hostile proxies falls through to the nearest-hostile cone below.
    // COMP01 party members (Atton, Kreia, the former PC after Tab) ride CB01 as ALIVE|Party and
    // pass kja_cb::valid, so a foe here also excludes Party and the player (same filter as JA kja_combat_impl_CB01:611).
    auto force_foe=[](const kja_cb_entity& e){return kja_cb::valid(e)&&!(e.flags&kja_companion::Party)
        &&e.object_id!=combat_stream.state.player_id&&e.object_id!=polled_equipment.player_id;};
    if(force_target!=kja_input02::none&&force_target!=0x7f000000u){bool hostile=false;const auto& cs0=combat_stream.state;
        for(uint32_t k=0;k<cs0.entity_count&&k<KJA_CB_ENTITIES;++k){const auto& e=cs0.entities[k];
            if(force_foe(e)&&e.object_id==force_target){hostile=true;break;}}
        if(!hostile){static uint32_t logged=0;if(logged!=force_target){logged=force_target;
            KJA_THROW_LOG("FTGT01 non-hostile selection %08x ignored for Force; cone auto-aim",force_target);}force_target=0x7f000000u;}}
    // The cone reads a fresh JA block only and no longer picks the nearest: every foe inside it
    // goes to kja_force02::cone_ids (best angle to the camera forward first, then distance) and tick casts at the first one
    // the selected power can affect (type mask + visibility). force_target stays 0x7f000000 so the pick follows the wheel.
    kja_force02::cone_n=0;
    if(force_target==kja_input02::none||force_target==0x7f000000u){kja_ja_block jb{};
        if(shared&&kja::read(shared->ja,jb)&&kja::age_ms(jb.qpc,kja::now(),kja::frequency())<=KJA_STALE_MS){const auto& cs=combat_stream.state;
            struct Cand{float off,d;uint32_t id;};Cand cand[KJA_CB_ENTITIES];uint32_t n=0;
            const kja_ja_block force_view=kja_cam03_pick::view(jb); // same rendered aim as interaction/reticle
            const float fx=force_view.cam_forward.x,fy=force_view.cam_forward.y,fl=std::sqrt(fx*fx+fy*fy);
            for(uint32_t k=0;fl>.01f&&k<cs.entity_count&&k<KJA_CB_ENTITIES;++k){const auto& e=cs.entities[k];if(!force_foe(e))continue;
                const float dx=e.feet.x-jb.feet_k2.x,dy=e.feet.y-jb.feet_k2.y,d=std::sqrt(dx*dx+dy*dy);
                if(d<.01f||d>kja_force02::fallback_range)continue;const float c=(dx*fx+dy*fy)/(d*fl);if(!(c>=.5f))continue;cand[n++]={1.f-c,d,e.object_id};}
            std::sort(cand,cand+n,[](const Cand& a,const Cand& b){return a.off!=b.off?a.off<b.off:a.d<b.d;});
            for(uint32_t i=0;i<n;++i)kja_force02::cone_ids[i]=cand[i].id;kja_force02::cone_n=n;}}
    kja_cast_armor::waive=input02_active&&kja_force02::ignore_armor;kja_cast_armor::player_id=polled_equipment.player_id;
    // a cast = the waived ticks after an F-cast window opens, or after a > 1.5 s quiet gap (Mouse2/native casts).

    {static uint32_t aw=0,casts=0;static uint64_t last_tick=0;static bool counted=false,win_was=false;const uint64_t now=GetTickCount64();
     if(force_cast_window&&!win_was)counted=false;win_was=force_cast_window;
     if(kja_cast_armor::waived!=aw){const uint32_t ticks=kja_cast_armor::waived-aw;aw=kja_cast_armor::waived;
        if(!counted||now-last_tick>1500){counted=true;++casts;
            KJA_THROW_LOG("FCAST01 armor waived count=%u mask=0x%x ticks=%u",casts,unsigned(kja_cast_armor::last_mask),ticks);}
        last_tick=now;}}
    kja_forcefx::tick(GetTickCount64()); // bounded per-cast no-draw diagnostics
    crash354::mark(frame,crash354::judgment);
    if (kja_judgment294::enabled) kja_judgment294::tick(GetTickCount64());
    {
        using kja_throwfix02::End;
        const bool throw_peer_fresh=have&&kja::age_ms(j.qpc,kja::now(),kja::frequency())<=KJA_STALE_MS;
        const bool knocked=(kja_enemy::runtime.player_effects.mask&KJA_NPC_E_KNOCKDOWN)!=0;
        const bool scripted_block=k2_scripted_scene||host.scripted_reason||kja_script_blocked(&output);
        const bool paused=host.paused||host.gui;
        const bool action=control.active&&host.foreground&&output.player_owner==KJA_OWNER_JA&&
            output.combat_mode==KJA_COMBAT_ACTION&&!classic_cursor;
        const auto& state=combat_stream.state;
        const bool companion_down=kja_throwfix02_host::companion_went_down(state);
        const bool throw_scope=!companion_down&&native_enabled&&held_throw_boundaries&&kja_throw::original&&
            !GetModuleHandleW(L"swkotor.exe")&&input02_active&&input02_drawn&&host.player_valid&&
            action&&!paused&&!scripted_block&&!knocked&&!stun_player_held&&
            !control.lease_now()&&!flourish.withhold()&&combat_stream.native_damage&&!combat_stream.faulted&&
            combat_stream.cursor.session&&(state.flags&KJA_CB_ENABLED)&&state.area_id==kja_target02::area&&
            state.player_id==polled_equipment.player_id&&state.player_hp>0&&
            kja_blade_class(polled_equipment.right.weapon_class)&&!scripted.loading;
        const bool ready=throw_scope&&peer&&throw_peer_fresh;
        const End reason=scripted.loading?End::load:companion_down?End::companion_down:knocked?End::knockdown:
            stun_player_held?End::stun:paused?End::pause:scripted_block?End::cutscene:
            !action?End::mode_switch:!peer||!throw_peer_fresh?End::peer_lost:End::module;
        kja_throwfix02_host::frame(ready,reason,polled_equipment.player_id,kja_target02::area,
            polled_equipment.right.object_id,throw_scope);
        saberthrow02::tick(ready);
        kja_forceregen41::frame(action&&!paused&&!scripted_block&&host.player_valid&&!scripted.loading,polled_equipment.player_id);
        if (held_throw_press) {
            kja_throwfix02_host::held_drain = {};
            const bool admitted = ready && kja_throwfix02_host::start_held();
            log("THROWFIX06 press admitted=%d", int(admitted));
        }
    }
    kja_enemy::runtime.grip_rank_candidate=[](uint32_t caster,uint32_t actor){
        int race=0,pc=0,plot=0,min_hp=0;
        // Existing public NWScript VM reads: GetRacialType, GetIsPC, GetPlotFlag, GetMinOneHP.
        if(!kja_cr02_bridge::actor_integer(actor,107,race) || race==5 ||
           !kja_cr02_bridge::actor_integer(actor,217,pc) || pc ||
           !kja_cr02_bridge::actor_integer(actor,455,plot) || plot ||
           !kja_cr02_bridge::actor_integer(actor,715,min_hp) || min_hp)return false;
        char tag[32]{};kja_companion_native::tag(actor,tag);_strlwr_s(tag);
        if(strstr(tag,"huyang") || kja_forcepwr13::offence01::dominion_marker(caster,actor))return false;
        const auto a=kja_enemy_native::creature(caster),b=kja_enemy_native::creature(actor);
        uint32_t blocker=0x7f000000u;bool waived=false;
        return a && b && kja_los::probe(a,caster,b,actor,blocker,waived) && !waived;
    };
    kja_force02::weapon_swap_in_grip_group=[](uint32_t spell,uint32_t target,uint32_t caster,uint32_t area,
                                              const kja_grip_equip::Probe* waiting){
        return kja_enemy::runtime.grip_equipment_probe(spell,target,caster,area,waiting);
    };
    const uint64_t grip_cast_before=kja_force02::hud_cast_at;
    // Snapshot BEFORE dispatch: an older casting run cannot authorize this episode.
    kja_cast_observer::Snapshot cast_before;kja_cast_trace::Trace cast_before_trace;
    const bool cast13n=kja_force02::hold_edge(input02_cast,input02_attack_down[0]||input02_attack_down[1]); // F press, or a freed busy hold
    if(cast13n||kja_force02::quick_due(polled_equipment.player_id,kja_target02::area)){ // Snapshot before a quick cast too
        if(kja_force02::wheel.selected==32)
            log("DOMINIONGROUND261 aim host=%u frame=%u player=%08x area=%08x selected=%08x explicit=%08x cone_count=%u",
                combat_stream.state.host_epoch,frame,polled_equipment.player_id,kja_target02::area,
                force_selection,force_target,kja_force02::cone_n);
        cast_pose_proof.reset();cast_before=cast_observer_snapshot(&cast_before_trace);
    }
    std::pair<kja_cast_observer::Snapshot*,kja_cast_trace::Trace*> cast_resume{&cast_before,&cast_before_trace};
    const bool forcefix02_down=input02_cast_sample.routed;
    crash354::mark(frame,crash354::force_cast);
    kja_force02::tick(input02_active&&!flourish.withhold()&&!stun_player_held,host.paused,polled_equipment.player_id,kja_target02::area,
        input02_total,cast13n,force_target,forcefix02_down,
        native_enabled&&host.player_valid&&!host.gui&&!k2_scripted_scene&&
        !scripted.loading&&!scripted.no_world&&!scripted.fault&&output.combat_mode==KJA_COMBAT_ACTION,
        [](void* context){
            const auto& snapshot=*static_cast<std::pair<kja_cast_observer::Snapshot*,kja_cast_trace::Trace*>*>(context);
            cast_pose_proof.reset();
            *snapshot.first=cast_observer_snapshot(snapshot.second);
        },&cast_resume);
    kja_forcefix03_k2::classic_admitted=native_enabled&&host.player_valid&&!host.paused&&!host.gui&&
        !scripted.loading&&!scripted.no_world&&!scripted.fault&&!k2_scripted_scene&&
        output.player_owner==KJA_OWNER_K2&&
        (!control.requested||output.combat_mode==KJA_COMBAT_CLASSIC);
    kja_forcefix03_k2::sustain();
    if(!host.paused&&!host.gui&&!scripted.loading&&!scripted.no_world&&!k2_scripted_scene)
        kja_forcefix03_k2::flush_placeholder();
    else kja_forcefix03_k2::pulse_count=0;
    uint32_t force_cast_id=0;
    {
        const bool down=input02_cast_sample.routed;
        const bool action=input02_active && output.combat_mode==KJA_COMBAT_ACTION &&
            !host.paused && !host.gui && !k2_scripted_scene && !flourish.withhold() && !stun_player_held;
        force_cast_id=kjfp::publish(action,kja_target02::area,polled_equipment.player_id,kja_force02::wheel.selected,
            down,kja_force02::hud_cast_at && kja_force02::hud_cast_at!=grip_cast_before,kja_force02::cast_spell);
    }
    if(force_cast_id){
        forcevisible139::remember_target(force_cast_id,kja_force02::cast_target,
            kja_target02::area,polled_equipment.player_id,combat_stream.state);
        kja_forcepwr13::destructair::remember(force_cast_id,kja_force02::cast_spell,forcevisible139::dispatch_target);
        kja_forcepwr13::offence01::remember_judgment(force_cast_id,kja_force02::cast_spell,combat_stream.state);
    }
    tame13n_frame(grip_cast_before); // Beast Tame result watch + notices
    // F3 bridge half. force_INPUT02b zeroes hud_cast_at on an actor/area change (Tab).
    // that is not a new cast, and dispatching the stale cast_spell/cast_target logged a false GRIP01 refused not_owned.
    if(kja_force02::shown.route!=kja_throwfix01::Route::live_throw&&
       kja_force02::hud_cast_at&&kja_force02::hud_cast_at!=grip_cast_before){
        kja_grip_native::dispatch(kja_force02::cast_spell,kja_force02::cast_target,force_cast_id,
                                  polled_equipment.player_id,kja_target02::area);
        if (kja_force02::cast_spell == kja_forcefix05::summon_spell)
            forcefix05_summon_look(kja_force02::player, kja_force02::area);
        kja_cast_observer::Settings cfg;cfg.blend_qualified=cast_blend_enabled;
        kja_cast_trace::Trace accepted_trace;const auto accepted_context=cast_observer_context(&accepted_trace);
        cast_observer.accepted(++cast_serial,kja_force02::cast_spell,true,accepted_context,cast_before,
            GetTickCount64(),kja_force02::busy_ms,cfg);
        const auto row=kja_force02::cast_spell;
        castcontrol241_until=(row==304||row==305||row==310||row==311||
            kja_forcepwr13::offence01::pull(row))?GetTickCount64()+2750:0;
        cast_application.begin(cast_serial);
        kja_forcefx::begin(root_gob,pose_stream.packet.entity_generation,polled_equipment.player_id,
            kja_force02::cast_spell,cast_serial,GetTickCount64(),kja_force02::busy_ms);
        if(kja_cast_observer::supported_spell(kja_force02::cast_spell)){
            cast_trace_gate.accepted(cast_serial);
            const bool same=cast_before.context==accepted_context;
            cast_context_log(cast_serial,kja_force02::cast_spell,"before_dispatch",cast_before_trace,cast_before_trace.captured?int(cast_before.valid):-1,same);
            cast_context_log(cast_serial,kja_force02::cast_spell,"accepted",accepted_trace,-1,same);
        }
        cast_observer_log(true);
    }
    force_cast_window=kja_force02::native_yielding();
    if(kja_force02::native_yielding()&&kja_force02::cast_spell!=32){
        // Existing native-cast hold consumed by JA; no extra main reserved word.
        // K2's native action still applies the power while JA keeps locomotion and plays a torso gesture.

        auto t=kja_get_throw(&output);t.flags=(t.flags&~KJA_THROW_FORCE_SPELL_MASK)|KJA_THROW_FORCE_CAST|(kja_force02::cast_self?KJA_THROW_FORCE_SELF:0u)
            |((kja_force02::cast_spell<<KJA_THROW_FORCE_SPELL_SHIFT)&KJA_THROW_FORCE_SPELL_MASK);
        t.target=kja_force02::cast_target; // Spell row + K2 target for JA's gesture during the cast window
        // Reuse the existing TN01 voluntary movement hold.
        kja_put_throw(&output,&t);output.mouse_buttons=0;
    }
    castcontrol241_trace(false,peer,have&&kja::valid_pose(j),
        have?kja::age_ms(j.qpc,output.qpc,kja::frequency()):-1.);
    // THROWNATIVE held JA for the whole native throw window (BUSY zeroed forward/right/jump
    // for conj+cast+catch+600 ms; Now like an F-cast: no BUSY hold, FORCE_CAST + the throw row
    // so JA plays its FCAST01 torso gesture and keeps locomotion, the JA body stays on (pose block below), no swing, alt or
    // saber toggle mid-throw. K2's native cast, flight visual and d20 damage are unchanged.
    if(throw_move&&kja_throw::yielding()){
        auto t=kja_get_throw(&output);t.flags&=~KJA_THROW_BUSY;
        if(!kja_force02::native_yielding())t.flags=(t.flags&~(KJA_THROW_FORCE_SPELL_MASK|KJA_THROW_FORCE_SELF))|KJA_THROW_FORCE_CAST
            |((t.spell<<KJA_THROW_FORCE_SPELL_SHIFT)&KJA_THROW_FORCE_SPELL_MASK);
        kja_put_throw(&output,&t);
        for(const char* a:{"attack","altattack","saber"}){const int key=input01.special(a);
            if(key>0&&key<256)kja::set_bit(output.keys_down,unsigned(key),false);}
        output.mouse_buttons=0;
    }
    { // K2 keeps effect
        // authority and JA moves the player, so publish the native movement factor and Force Speed tier every frame in TN01
        // flags bits 8..15/28..31 (after kja_throw::tick and FCAST01; THROWNATIVE republishes its own copy each frame).
        const kja_speed_native::Sample s=host.player_valid?kja_speed_native::read(speed01):kja_speed_native::Sample{};
        // Every failed term is observable; only a K2-owner gap can receive a bounded clock/visual lease.
        const uint32_t speed_terms=(!host.player_valid?1u:0u)|(!host.foreground?2u:0u)|(host.gui?4u:0u)
            |(host.paused?8u:0u)|(scripted.loading?16u:0u)|(scripted.no_world?32u:0u)|(k2_scripted_scene?64u:0u)
            |(module_rt.held()?128u:0u)|(!control.requested?256u:0u)|(control.combat_mode!=KJA_COMBAT_ACTION?512u:0u)
            |(output.player_owner!=KJA_OWNER_JA?1024u:0u)|(combat_stream.state.player_hp<=0?2048u:0u)
            |(output.player_owner!=KJA_OWNER_JA&&output.player_owner!=KJA_OWNER_K2?8192u:0u);
        const bool speed_cast=kja_force02::yielding()&&kja_force02::cast_self&&s.valid&&s.tier
            &&kja_force02::cast_spell==s.spell&&kja_force02::player==combat_stream.state.player_id
            &&kja_force02::area==combat_stream.state.area_id;
        kja_forcejka::frame(s,speed_terms,speed_cast,combat_stream.state.player_id,combat_stream.state.area_id,combat_stream.state.host_epoch);
        kja_mobfx::tick(have?&j:nullptr,speed_terms|(classic_cursor?uint32_t(kja_mobfx::G_CLASSIC):0u),combat_stream.state.player_id,combat_stream.state.area_id,combat_stream.state.host_epoch); // Same gate terms as SPEEDFX13J + classic cursor
        auto t=kja_get_throw(&output);
        if(t.tag==KJA_THROW_TAG){
            t.flags&=~KJA_SPEED_MASK;
            if(s.valid)t.flags|=kja_speed_pack(s.tier,s.factor);
            kja_put_throw(&output,&t);
            static uint32_t last=0xffffffffu;
            const uint32_t key=s.valid?(s.tier<<16)|uint32_t(s.factor*1000.f+.5f):0xfffffffeu;
            if(key!=last){last=key;
                if(s.valid)log("SPEED01 player factor=%.3f tier=%u spell=%u",double(s.factor),s.tier,s.spell);
                else log("SPEED01 player not published (speed01=%d player_valid=%d faulted=%d faults=%u)",int(speed01.enabled),
                    int(host.player_valid),int(kja_speed_native::faulted),kja_speed_native::faults);}
        }
    }
    // gameplay, otherwise CAM01's camera-only creature bounds.

    output.entity_count=0;
    if(classic_gameplay){if(!kja_classic_native::entities(output))log("CM01 entity sample rejected");}
    else camera_entities_CAM01();
    { // IN verdicts), then
        // deaths/effects/HP-drop accounting and the npc.v2 k2 publish.
        kja_enemy::FrameIn ein{};ein.requested=control.requested&&scene_safe_guard.decision.allows()&&control.active&&output.player_owner==KJA_OWNER_JA;ein.action=control.combat_mode==KJA_COMBAT_ACTION;
        ein.live_selected=control.requested&&!handoff.off_pending; // (GH22 brief regrant)
        ein.paused=host.paused;ein.gui=host.gui;ein.focus=host.foreground;ein.loading=scripted.loading;
        ein.scripted=k2_scripted_scene||scripted.fault||scripted.no_world||(peer&&kja_dlgpose13s::enabled&&kja_dlgpose13s::native_control);ein.pose=pose_stream.enabled;
        ein.brief=(brief50_interaction||scripted.approach)&&!scripted.server_dialogue&&!scripted.client_dialogue&&!scripted.cutscene&&
            !scripted.movie&&!scripted.stunt&&!scripted.fault&&!scripted.no_world&&!host.gui&&!host.paused;
        ein.equip_visit=module_rt.visit;
        ein.loading=ein.loading||module_rt.held(); // No NPC grants while the module is held (false when off/legacy)
        auto npc_context=combat_stream.state;
        if(host.player_valid){npc_context.player_id=polled_equipment.player_id;
            __try{const auto c=kja_enemy_native::creature(npc_context.player_id);if(c)npc_context.area_id=kja_cb_native::field<uint32_t>(c,0x90);}
            __except(EXCEPTION_EXECUTE_HANDLER){ein.loading=true;}}
        if(have&&j.qpc&&kja::age_ms(j.qpc,kja::now(),kja::frequency())<=100.0&&
            control.active&&output.player_owner==KJA_OWNER_JA&&host.player_valid&&
            (j.flags&(KJA_JA_RUNNING|KJA_JA_ON_GROUND))==(KJA_JA_RUNNING|KJA_JA_ON_GROUND)&&
            !(j.flags&(KJA_JA_DEAD|KJA_JA_PAUSED|KJA_JA_FOLLOWING))&&kja::valid_pose(j)){
            ein.follow_ground=true;ein.follow_ja_frame=j.frame;ein.follow_feet=j.feet_k2;
            const auto& c=compfollow_camera;
            if(c.expected_frame==frame&&c.player==npc_context.player_id&&c.area==npc_context.area_id&&
                kja::age_ms(c.qpc,kja::now(),kja::frequency())<=100.0&&
                std::fabs(std::remainder(j.view_yaw_k2-c.aim_yaw,6.2831853f))<=.16f&&
                std::fabs(j.view_pitch_deg-c.aim_pitch)<=9.f)ein.follow_view=c.view;
        }
        kja_mode_global::frame(npc_context.area_id,npc_context.host_epoch,scripted.loading||scripted.no_world||!host.player_valid,control.combat_mode,output.player_owner);
        const auto& cast_input=input02_cast_sample;
        const bool focused=host.foreground&&foreground();
        const bool captured=devcon_capture();
        const bool observed=cast_input.observed&&focused&&!captured;
        const uint32_t grip_stop=ein.loading?kja_grip::Save:
            !focused?kja_grip::Focus:host.paused?kja_grip::Pause:
            scripted.party?kja_grip::PartySwitch:ein.scripted?kja_grip::Dialogue:
            host.gui||captured?kja_grip::Menu:!control.requested||!ein.action?kja_grip::LiveOff:
            !peer?kja_grip::Stale:!ein.requested?kja_grip::LiveOff:
            stun_player_held?kja_grip::PlayerHeld:kja_grip::None;
        const auto prior_grip_stop=kja_grip_native::out.stop_reason;
        kja_grip_native::input(grip_stop,cast_input.routed,npc_context.player_id,npc_context.area_id,
            npc_context.host_epoch,observed,cast_input.binding==0x21&&cast_input.physical,
            cast_input.return_scope,cast_input.return_owner);
        const bool slamheld242_input=grip_stop==kja_grip::None&&observed&&
            kja_slamheld_vm::ready&&kja_slamheld_vm::live_selected();
        kja_forcepwr13::offence01::held_slam::input(force_cast_id,kja_force02::cast_spell,
            kja_force02::cast_target,npc_context,slamheld242_input,cast_input.physical,cast_input.routed,
            observed?kja_grip::reason_name(grip_stop):"input_unobserved");
        static CastInputSample previous_cast_input;
        if(cast_input.physical!=previous_cast_input.physical||cast_input.routed!=previous_cast_input.routed||
           observed!=previous_cast_input.observed||prior_grip_stop!=kja_grip_native::out.stop_reason){
            log("GRIPMODE146 input press=%u cast=%u player=%08x area=%08x epoch=%u peer=%d pc_owner=%u"
                " binding=%d provider=%s physical=%d routed=%d observed=%d focus=%d stop=%s",
                kja_grip_native::cast_press,force_cast_id,npc_context.player_id,npc_context.area_id,
                npc_context.host_epoch,int(peer),unsigned(output.player_owner),cast_input.binding,
                cast_input.raw?"raw":"poll",int(cast_input.physical),int(cast_input.routed),int(observed),
                int(focused),kja_grip::reason_name(kja_grip_native::out.stop_reason));
        }
        previous_cast_input=cast_input;
        previous_cast_input.observed=observed;
        // MODRT snapshot grace can still say READY on the first no-player frame.
        // Such a frame is native-owned waiting, not a failed movement qualification that may save OFF.
        crash354::mark(frame,crash354::stealth);
        kja_stealth_runtime::begin(npc_context,frame,ein.requested&&ein.action&&!ein.paused&&!ein.gui&&ein.focus&&!ein.loading&&!ein.scripted
            &&livekeep01.motion_context(host.player_valid,host.scripted_reason||host.dialogue||host.cutscene));
        trig01_npc_block=ein.paused||ein.gui||ein.loading||ein.scripted||!ein.requested||!ein.action;
        kja_tame_native::refresh(npc_context.player_id,npc_context.area_id,ein.loading,ein.paused||ein.gui||ein.scripted||!ein.focus,[](uint32_t id){
            auto& r=kja_enemy::runtime;const int i=r.owner.find_owning(id);
            return r.live()&&r.peer_fresh&&i>=0&&r.slot[i].active_echo;
        });
        // K2 mind-tricked enemies (kja_mt_cast, spells 181/200) join the tamed-ally path while K2 keeps them turned.
        // a side flip skips the 5 s regrant backoff once so the creature is re-granted on its new side at once.
        kja_mindtrick_native::refresh(npc_context.player_id,npc_context.area_id,ein.loading,ein.paused||ein.gui||ein.scripted||!ein.focus,
            [](uint32_t id){for(int i=0;i<3;++i)if(kja_companion_native::member_raw(i)==id)return true;return false;},
            [](uint32_t id){auto& r=kja_enemy::runtime;const uint64_t t=r.ms();if(!r.owner.backoff.active(id,t))return false;
                r.owner.backoff.arm(id,t);return true;});
        kja_sion13q_native::frame(ein,npc_context,output.module_name); // before any test Sion grant/floor sweep
        kja_e08b_native::frame(ein,npc_context,output.module_name); // before any owned queue sweep
        const auto& focus=kja_force02::shown;
        const bool protect=input02_cast_sample.routed && input02_active && !host.gui && !host.paused &&
            !focus.from_item && kja_grip_equip::steerable(focus.spell);
        kja_enemy::runtime.grip_equipment_focus(focus.spell,focus.target,protect);
        packstall241::boundary(packstall241::enemy);
        crash354::mark(frame,crash354::enemy);
        kja_enemy::runtime.tick(ein,npc_context);
        kja_e08b_native::frame(ein,npc_context,output.module_name); // fence a newly granted native floor before CB01
        kja_scaleall::frame(ein,npc_context,output.module_name); // Clamp a newly granted K2-scaled hostile once, before CB01
        kja_echani_native::runtime.tick(ein.loading); // Session/floors/rules for this frame, before CB01 vetoes
        kja_melee_native::tick(ein.loading,!ein.paused&&!ein.gui&&!ein.scripted&&ein.focus); // Tips wait for gameplay
        kja_cr02_bridge::souls_observe(j,have&&control.active&&output.player_owner==KJA_OWNER_JA&&kja::valid_pose(j)
            &&(j.flags&KJA_JA_RUNNING)&&!(j.flags&(KJA_JA_DEAD|KJA_JA_PAUSED|KJA_JA_FOLLOWING))
            &&kja::age_ms(j.qpc,kja::now(),kja::frequency())<=100&&!ein.paused&&!ein.gui&&!ein.loading&&!ein.scripted&&ein.focus);
        const bool epochkeep01=kja_cr02_bridge::epochkeep01;
        kja_cr02_bridge::r2::control_ok=ein.requested&&ein.action&&host.player_valid&&!ein.loading&&!ein.scripted&&
            (epochkeep01||(output.player_owner==KJA_OWNER_JA&&ein.focus&&!ein.gui));
        kja_cr02_bridge::frame(host.paused||host.gui||(epochkeep01&&(!control.active||!ein.focus||output.player_owner!=KJA_OWNER_JA)),ein.loading,kja_cr_win::now(),kja_cr_win::frequency(),npc_context.host_epoch,npc_context.area_id); // CRINT01 after ENEMY01, before combat routing
        kja_cr02_bridge::duel55_exit_tick(host.paused||host.gui,ein.loading);
        const bool dism_hold=kja_v104e::dismember_hold(scripted.loading,k2_scripted_scene,scripted.fault);
        kja_dism4_native::hold(dism_hold,scripted.no_world); // a loading frame can never accept a cut
        combat_stream.tempo.paused=host.paused||host.gui; // Tokens refill on unpaused time only
        packstall241::boundary(packstall241::combat_stream);
        kja_perf106::perf01::mark(6);
        kja_lethality_min1::set_module(output.module_name); // Min1HP guard skip list (scripted non-lethal modules)
        kja_mesh_native::suspended=scripted.loading||scripted.no_world||host.paused||host.gui;
        const bool classic_rag=native_enabled&&output.combat_mode==KJA_COMBAT_CLASSIC&&
            output.player_owner!=KJA_OWNER_JA&&host.player_valid&&kja_dism4_native::presentation_enabled;
        auto corpse_frame=ein;
        if(classic_rag)corpse_frame.scripted=k2_scripted_scene||scripted.fault||scripted.no_world||
            !classic_impact::world_clear()||host.scripted_reason||module_rt.held();
        crash354::mark(frame,crash354::ragdoll);
        rag01_visible::frame(corpse_frame,classic_rag?combat_stream.state.host_epoch:npc_context.host_epoch,
            classic_rag?combat_stream.state.area_id:npc_context.area_id,combat_stream.state,classic_rag);
        crash354::mark(frame,crash354::powers);
        kja_forcepwr13::frame(ein,npc_context);
        vibrosfx13r::frame(true);
        crash354::mark(frame,crash354::combat);
        combat_stream.tick(output); kill364::mark("combat_stream.tick");
        crash354::mark(frame,crash354::slam);
        classic_slam294::tick(); kill364::mark("classic_slam294::tick");
        vibrosfx13r::frame(true); kill364::mark("vibrosfx13r::frame");
        duelfx02_tick(); kill364::mark("duelfx02_tick"); // DUELFX02 after combat/ownership updates, before next native Animate
        packstall241::boundary(packstall241::presentation);
        kja_perf106::perf01::mark(7); // PERF01 s7: combat_stream.tick
        crash354::mark(frame,crash354::dism_droid);
        kja_dismdroid_native::tick(combat_stream,host.paused||host.gui,scripted.loading,scripted.no_world); kill364::mark("kja_dismdroid_native::tick"); // K2-origin receipts, debris
        crash354::mark(frame,crash354::dism_parts);
        kja_dism4_native::tick(combat_stream.state,classic_rag?kja_throwfix02::classic_session:combat_stream.cursor.session,host.paused||host.gui,dism_hold,scripted.no_world); kill364::mark("kja_dism4_native::tick");
        crash354::mark(frame,crash354::npc_post);
        kja_enemy::runtime.post_combat(combat_stream.state); kill364::mark("kja_enemy::runtime.post_combat");
        kja_mdrag13s1_native::frame(ein,npc_context.host_epoch,npc_context.area_id); kill364::mark("kja_mdrag13s1_native::frame");
        kja_stealth_runtime::publish(combat_stream.state,kja_enemy::runtime.out);
        if(kja_stealth_runtime::motion_fault){
            log("STEALTH01 native movement unavailable; requesting existing safe Live OFF hand-back");
            gui03_set(false,"STEALTH01 native movement unavailable");
        }
        if(frame%600==0&&kja_stealth_runtime::enabled)kja_stealth_runtime::status();
        kja_grip_native::tick(); kill364::mark("kja_grip_native::tick");
        // The accepted wheel cast, current physical F and exact live caster own
        // Dominion's tell. The peer sustains it from individual grants.
        const auto& dominion=kja_grip_native::cast_proof;
        if(dominion.spell==32&&ein.requested&&ein.action&&
           kja_enemy::runtime.live()&&kja_enemy::runtime.peer_fresh&&
           kja_grip_native::grip_cast_current(GetTickCount64())&&
           (kja_force02::native_yielding()||!dominion.landed)){
            auto t=kja_get_throw(&output);
            t.flags=(t.flags&~(KJA_THROW_FORCE_SPELL_MASK|KJA_THROW_FORCE_SELF))|
                KJA_THROW_FORCE_CAST|(32u<<KJA_THROW_FORCE_SPELL_SHIFT);
            t.target=dominion.target;
            kja_put_throw(&output,&t);
            output.mouse_buttons=0;
        }
        forcevisible139_host::frame_flame_shell();
    }
    forcevisible139_host::frame_impact(scripted.loading || scripted.no_world ||
        scripted.fault || k2_scripted_scene);
    // Hostile snapshot is current before selecting; selection has no cosmetic debounce.
    packstall241::boundary(packstall241::hud);
    kja_perf106::perf01::mark(8);
    mdcam13s1_tick(); // photo native-pause lifecycle and read-only K2 kill verdict observation
    crash354::mark(frame,crash354::hud);
    kja_hud02::tick(hud02_boundary(),combat_stream.state,have?&j:nullptr,polled_equipment.right.weapon_class); kill364::mark("kja_hud02::tick");
    kja_forcejka::keep_screen_hook(); // Qualified Render-only cosmetic lease; HUD/input/ownership gates stay authoritative
    sabervfx03c::pass_tick(); // restore any unpaired weapon-only draw visibility
    sabervfx01_boundary(); // discard old presentation at pause/menu/load/owner/equipment boundaries
    sabervfx03::boundary();
    hitfx01::boundary();
    if(!fpv01_render)fpsound1_tick(); // FPPOLISH1 B: third-person accepted-shot barrel audio
    pause02_tick(); // PAUSE01 edges, latch repair/FP clamp, Mouse Look guard, FP RMB mask (after polled_equipment)
    aim13n_tick(); // AIM13N K2 block / JA crosshair ray, VFX01 3P bolt convergence chain, CURSOR01 decision line
    // A stuck heal keeps FP through its lease/release and the TELEPORT re-sync wait until Live returns.
    if(control.active||!control.requested)int04_heal_syncs_seen=control.heal_syncs;
    const bool fpv08_heal=(control.lease_now()&&control.lease_heal)||(control.motion.waiting&&control.heal_syncs!=int04_heal_syncs_seen);
    fpv08_step(interacting&&!kja_saberunlock::fpcam.on,fpv08_heal||item_holding);/* The native item animation plays on the own body, seen in first person */ // No FP keep for a K2-camera Use Lightsaber hold. Keep/release edges ("FPV08 keep gui=... obj=...", "FPV08 release reason=..."), before fpv01_tick
    fpv01_tick();
    fpv07_report(); // One line per stale-blip hold edge (begin, recovered, expired, released)
    hud03_lifetime(); // Game-thread release on OFF, barriers, faults, load and equipment epochs
    quickitem355_tick(item_peer ? &j : nullptr, (output.mouse_buttons & 1u) != 0 || stun_player_held ||
        (kja_enemy::runtime.player_effects.mask & KJA_NPC_E_KNOCKDOWN) != 0 ||
        kja_force02::yielding() || kja_throw::yielding() || flourish.phase != kja_flourish::idle);
    qs01_frame(scripted); // Presses latched by KjaKeyboard -> K2's own click/cycle on that quick slot (fresh gate re-check)
    fphud02_frame(scripted); // H swap confirmation from the published loadout; latched F2/F3 -> K2's own portrait click (fresh gate re-check)
    // VERT01 rules/feat transport only. Safe-handoff runtime is NOT integrated.
    {wchar_t jump_file[MAX_PATH];path(jump_file,L"kja_jump_rules.ini");
     if(vertical.tick(jump_file,output,game_thread,scripted.loading))
        log("VERT01 rules module=%s epoch=%u cap=%u normal=%.3f safe=%u zones=%u status=%s",
            vertical.actor.module,vertical.epoch,std::min(vertical.rules.global_cap,vertical.rules.module_cap),
            double(vertical.rules.normal_scale),vertical.rules.safe_landing_only,vertical.rules.volume_count,
            vertical.diagnostic.empty()?"loaded":vertical.diagnostic.c_str());
     // Feat tier into the acrobatics level + the DODGE01 bits, before the WALLACRO01 log and the force gate below.
     kja_feats02_native::runtime.apply(vertical,game_thread,scripted.loading);
     {static uint32_t old_key=~0u,old_actor=~0u;const auto& fr=kja_feats02_native::runtime;const auto& ff=fr.feats;
      const uint32_t key=vertical.acro|(vertical.feats02_bits<<4)|(uint32_t(fr.src)<<20)|(kja_feats02::tier(ff)<<24);
      if(fr.enabled&&vertical.enabled&&(key!=old_key||vertical.actor.id!=old_actor)){old_key=key;old_actor=vertical.actor.id;
        log("FEATS02 acro actor=%08x feats=%d%d%d native_fj=%u force_user=%u base=%u tier=%u strikes=%d evasive=%d advanced=%d cap=%u acro=%u src=%s",
            vertical.actor.id,ff.acro,ff.advanced,ff.strikes,vertical.rank,unsigned(vertical.actor.force_user),vertical.force_user_acro_base,
            kja_feats02::tier(ff),(vertical.feats02_bits&kja_feats02::flag_strikes)!=0,(vertical.feats02_bits&kja_feats02::flag_evasive)!=0,
            (vertical.feats02_bits&kja_feats02::flag_advanced)!=0,kja_acro::cap(vertical.acro_caps),vertical.acro,kja_feats02::source_name(fr.src));}}
     {static uint64_t fh_at=0;static uint32_t fh_seen=0;const uint64_t fh_now=GetTickCount64(); // 30 s summary, only when it moved
      const auto& ms=kja_melee_feat_native::tier_hold.stats;const auto& fs=kja_feats02_native::runtime.hold.stats;
      const uint32_t fh_key=ms.held+fs.held+ms.expired+fs.expired+ms.cold+fs.cold;
      if(fh_key!=fh_seen&&fh_now-fh_at>=30000){fh_at=fh_now;fh_seen=fh_key;
        log("FEATHOLD01 status max_hold=%u melee_held=%u melee_bursts=%u melee_longest=%u melee_expired=%u melee_cold=%u feats_held=%u feats_bursts=%u feats_longest=%u feats_expired=%u feats_cold=%u",
            kja_feats02_native::runtime.hold.max_hold,ms.held,ms.bursts,ms.longest,ms.expired,ms.cold,fs.held,fs.bursts,fs.longest,fs.expired,fs.cold);}}
     if(vertical.enabled){strcpy_s(output.module_name,vertical.actor.module);
        static uint32_t old_rank=~0u,old_actor=~0u;
        if(vertical.rank!=old_rank||vertical.actor.id!=old_actor){old_rank=vertical.rank;old_actor=vertical.actor.id;
            log("VERT01 jump actor=%08x feats=%u/%u/%u jedi=%u base=%u rank=%u JUMPFEAT13P on=%u owned_advanced=%u",old_actor,vertical.actor.feat101,vertical.actor.feat102,vertical.actor.feat103,vertical.actor.force_user,vertical.force_user_base_rank,old_rank,unsigned(kja_feats02_native::runtime.jump_progression),unsigned(kja_feats02_native::runtime.feats.ok&&kja_feats02_native::runtime.feats.advanced));}
        // One line per change of the acrobatics level, actor or module cap (the visible gate).
        static uint32_t old_acro=~0u,old_acro_actor=~0u,old_acro_cap=~0u;const uint32_t acro_cap=kja_acro::cap(vertical.acro_caps);
        if(vertical.acro!=old_acro||vertical.actor.id!=old_acro_actor||acro_cap!=old_acro_cap){old_acro=vertical.acro;old_acro_actor=vertical.actor.id;old_acro_cap=acro_cap;
            log("WALLACRO01 acro actor=%08x module=%s jump=%u acro=%u base=%u cap=%u global=%u module_cap=%u",old_acro_actor,vertical.actor.module,vertical.rank,old_acro,
                vertical.force_user_acro_base,acro_cap,vertical.acro_caps.global_cap,vertical.acro_caps.module_cap);}}}
    force_gate.tick(output,combat_stream,game_thread,vertical); kill364::mark("force_gate.tick");
     packstall241::boundary(packstall241::mdjet_pack);
     mdjet13s1::frame(have?&j:nullptr,scripted.loading,scripted.no_world);
     packstall241::boundary(packstall241::companion);
     companionkit181::frame(native_enabled && !party02.pending && scene_safe_guard.decision.allows() &&
         !module_rt.held() && host.foreground && host.player_valid && !host.paused && !host.gui &&
         kja_script::reason(scripted,true)==KJA_SCRIPT_NONE && !control.lease_now(),
         output.player_owner==KJA_OWNER_K2 ? classic_sample.player : polled_equipment.player_id,
         output.player_owner==KJA_OWNER_K2 ? classic_sample.area : combat_stream.state.area_id); kill364::mark("companionkit181::frame");
     packstall241::boundary(packstall241::hunter_pack);
     kja_calo_host::frame(scripted.loading,scripted.no_world);
     packstall241::boundary(packstall241::classic_pack);
     kja_bhabil_classic::frame(classic_sample.player,classic_sample.area,scene_safe_module(),
         scripted.loading || scripted.no_world || scripted.fault || !classic_sample.valid,
         classic_sample.dead);
    packstall241::boundary(packstall241::effects);
    kja_perf106::perf01::mark(9); // PERF01 s9: hud02..force_gate
    if(GetCurrentThreadId()==game_thread)gunplay01_frame();
    if(GetCurrentThreadId()==game_thread)
        vfx01.tick(native_enabled&&control.active&&output.player_owner==KJA_OWNER_JA&&!kja_script_blocked(&output)&&control.combat_mode==KJA_COMBAT_ACTION,polled_equipment);
        if(vfx01.enabled&&vfx01.why!=vfx01.why_logged){vfx01.why_logged=vfx01.why;log("VFX01 active=%d why=0x%x cc_id=%08x player=%08x valid=%d",vfx01.why==0,vfx01.why,vfx01.cc_id,polled_equipment.player_id,kja_valid_loadout(&polled_equipment));}
        if(GetCurrentThreadId()==game_thread)blaster13n_tick(); // Held contacts + fly-past bolts, after VFX01
        {static uint32_t vfx_logged=0;if(vfx01.consumed>=vfx_logged+6){vfx_logged=vfx01.consumed;log("VFX01 consumed=%u spawned=%u sounds=%u lost=%u rejected=%u fault=%d",vfx01.consumed,vfx01.spawned,vfx01.sounds,vfx01.lost,vfx01.rejected,vfx01.faulted);}}
    // Qualify this frame's player bolt segments against detected mines and post K2's own fire request (game thread.
    // unpaused, no scene, VM idle, rate-limited, one request per mine per VFX01 epoch + area).
    if(GetCurrentThreadId()==game_thread){kja_mines01::Frame mf;mf.live=vfx01.enabled&&!vfx01.faulted&&vfx01.wasActive;
     mf.paused=host.paused;mf.scene=host.gui||host.scripted_reason!=0;mf.epoch=vfx01.epoch;mf.now=GetTickCount64();kja_mines01::frame(mf);}
    if(GetCurrentThreadId()==game_thread){
        gunsl01_sample(stun_player_held); // before any dual-ready tick/ownership handoff
        if(!md13s1_emote.active)tpaction01_tick(stun_player_held);else third_person_actions.stop(); // MDUI13S1 emote owns cosmetic body only
        // JA body moves (rolls, flips, dodges, knockdowns, get-ups) own the arms and the head.
        bool rollarms53_now=false;
        if(ra53.enabled&&have){const int la=j.legs_anim,ta=j.torso_anim;rollarms53_now=rollarms53_body_move(la)||rollarms53_body_move(ta);
            if(rollarms53_now!=ra53.down){ra53.down=rollarms53_now;
                if(rollarms53_now){++ra53.count;if(ra53.told<24){++ra53.told;log("ROLLARMS53 stand down legs_anim=%d torso_anim=%d n=%u drawn=%d right_class=%d",
                    la,ta,ra53.count,int(input02_drawn),int(polled_equipment.right.weapon_class));}}
                else if(ra53.told<24){++ra53.told;log("ROLLARMS53 resume n=%u",ra53.count);}}}
        const bool allowed=native_enabled&&control.active&&have&&!(j.flags&KJA_JA_DEAD)&&!kja_throw::yielding()&&!host.paused&&!stun_player_held&&
            output.player_owner==KJA_OWNER_JA&&!kja_script_blocked(&output)&&control.combat_mode==KJA_COMBAT_ACTION&&
            flourish.phase==kja_flourish::idle&&!kja_force02::yielding()&&vfx01.wasActive&&pose_stream.enabled&&input02_drawn&&!third_person_actions.holding_ready()&&!rollarms53_now;
        // Use the same native rig ownership/scene/Force/stun/flourish gates.
        // single ranged weapons do not depend on the dual-arm run being active.
        pose_stream.head_aim_frame.allowed=allowed&&!c009_fp_mode&&!fpvm01_exclusive();
        pose_stream.head_aim_frame.drawn=input02_drawn&&party01_valid;
        pose_stream.head_aim_frame.third_person=!c009_fp_mode;
        pose_stream.head_aim_frame.right_class=polled_equipment.right.weapon_class;
        pose_stream.head_aim_frame.left_class=polled_equipment.left.weapon_class;
        blaster02_arms.droid_body=kja_playdroid_native::controlled();
        blaster02_arms.tick(allowed,polled_equipment,vfx01.area,double(kja::now())/double(kja::frequency()));
        static bool fault_logged=false;if(blaster02_arms.faulted&&!fault_logged){fault_logged=true;log("BLASTER02 arms fault; keep_ja=1");}
    }
    packstall241::boundary(packstall241::publish);
    kja_perf106::perf01::mark(10); // PERF01 s10: vfx01+blaster02_arms
    if(combat_stream.dismember&&frame%120==0)log("DISM01 accepted=%u rejected=%u corpses=%u ledger=%u faulted=%u visuals=%s",
        combat_stream.cuts_accepted,combat_stream.cuts_rejected,combat_stream.corpses.count,combat_stream.cuts_ledger_failed,combat_stream.cuts_faulted,
        kja_dism4_native::runtime.config.enabled?"DISM04":"off");
    if(frame%600==0)kja_dism4_native::status();
    if(frame%600==0)kja_dismdroid_native::status();
    // Combat runtime logs every rolled contact, including multiple bolts in one frame.
    gui03_service(); // native checkbox mirror; preserve VERT02 neutral input
    duelcam13o_service(); // Push the camera distance to JA through a free EXEC slot
    mdcam13s1_service(); // height/shoulder, same free-slot rule
    party02_publish();
    {using namespace kja_jump13r;
     const int key=input01.special("jump");bool physical=false;
     AcquireSRWLockShared(&input_lock);
     physical=kja_keylog::Logger::physical(keys,buttons,key);
     ReleaseSRWLockShared(&input_lock);
     // JUMP13R owns
     // every jump and took its press from the keyboard / mouse state only, so the pad's A (merged onto the jump key for the
     // ordinary key path) never reached it.
     {const bool pad_jump=md13s1_pad_action("jump");static bool pad_jump_was=false;static unsigned pad_jump_told=0;
      if(pad_jump&&!pad_jump_was&&pad_jump_told<8){++pad_jump_told;log("PAD53 v012 jump by the pad");}
      pad_jump_was=pad_jump;physical=physical||pad_jump;}
     Reason gate=Ready;
     if(!native_enabled||!control.requested||control.combat_mode!=KJA_COMBAT_ACTION)gate=Disabled;
     else if(!host.foreground)gate=Focus;
     else if(devcon_capture()||host.gui||host.paused)gate=Ui;
     else if(scripted.server_dialogue||scripted.client_dialogue||scripted.cutscene||scripted.movie||scripted.stunt)gate=Scene;
     else if(scripted.loading||scripted.no_world||!host.player_valid)gate=Loading;
     else if(stun_player_held)gate=Helpless;
     else if(module_rt.kind==kja_modrt::Kind::held||module_rt.terminal)gate=ModuleHeld;
     else if(!have||kja::age_ms(j.qpc,kja::now(),kja::frequency())>KJA_STALE_MS||!(j.flags&KJA_JA_RUNNING))gate=PeerStale;
     else if(j.flags&KJA_JA_DEAD)gate=Dead;
     else if(control.lease_now()||scripted.approach)gate=Interaction;
     else if(!control.active||output.player_owner!=KJA_OWNER_JA||kja_script_blocked(&output))gate=ModuleWait;
     jump13r_bridge::tick(physical,gate,vertical.actor.id,vertical.epoch);
     mdmove13s1_bridge::tick(gate==Ready);}
    if(kja_engine13s_native::held){memset(output.keys_down,0,sizeof(output.keys_down));output.mouse_buttons=0;}
    md13s1_pad_publish();
    bool hunterAvPlayer = false;
    if (h) {
        if (GetCurrentThreadId() == game_thread) {
            const bool playerJetLive=native_enabled && control.active && have && host.player_valid &&
                scene_safe_guard.decision.allows() && !(j.flags&KJA_JA_DEAD) &&
                !stun_player_held && !control.lease_now() && !scripted.approach;
            if (!playerJetLive || scripted.loading || scripted.no_world ||
                host.gui || host.paused || !host.foreground ||
                output.player_owner!=KJA_OWNER_JA || output.combat_mode!=KJA_COMBAT_ACTION)
            {
                playerjet148_pose::stop(!scripted.loading && !scripted.no_world);
                kja_calo_host::playerWristStop(!scripted.loading && !scripted.no_world);
            }
            hunterAvPlayer = playerJetLive &&
                host.foreground && !host.gui && !host.paused && !scripted.loading && !scripted.no_world &&
                !kja_script_blocked(&output) && output.player_owner == KJA_OWNER_JA &&
                output.combat_mode == KJA_COMBAT_ACTION;
            crash354::mark(frame,crash354::gear);
            bhgear02_host::frame(hunterAvPlayer, polled_equipment.player_id, combat_stream.state.area_id, combat_stream.state.host_epoch,
                output.frame, output.qpc);
        }
        const auto saved_flags=output.flags;
        const auto& lease=pose_stream.lease;
        const bool request_epoch=lease.owned && lease.accepted && lease.epoch_due &&
            control.active && output.player_owner==KJA_OWNER_JA && !kja_script_blocked(&output);
        output.flags=(saved_flags & ~kja_pose_resume::request_mask) |
            kja_pose_resume::request(request_epoch, lease.epoch);
        crash354::mark(frame,crash354::publish);
        { if(!scene352_passive()) kja::write(shared->k2,output); }
        output.flags=saved_flags;
    }
    packstall241::boundary(packstall241::hunter_av);
    iowarm47::set_live(!scripted.loading && !scripted.no_world && !scripted.fault); // Only live play is remembered
    hunterav162_host::frame(!scripted.loading && !scripted.no_world && !scripted.fault,
        h && host.foreground && !host.gui && !host.paused && !scripted.pause &&
        !scripted.loading && !scripted.no_world && !scripted.fault &&
        output.combat_mode == KJA_COMBAT_ACTION && !kja_script_blocked(&output), hunterAvPlayer,
        polled_equipment.player_id, combat_stream.state.area_id, combat_stream.state.host_epoch, have?&j:nullptr);
    if(have && bhgear02_host::flameSpray355 && !host.paused && !host.gui) kja_calo_host::flameDraw355(j);
    packstall241::boundary(packstall241::telemetry);
    engine13s_service(have?&j:nullptr); // close only after the ordinary authority and matching JA view
    jkaswitch13s1_service(have?&j:nullptr);
    crash354::mark(frame,crash354::classic_hold);
    classic_hold_frame(race_ready,race_travel,race_quiet);
    crash354::mark(frame,crash354::telemetry);
    telemetry(have?&j:nullptr,h);
    if(kja::now()-pose_csv_clock>=kja::frequency()/10){
        pose_csv_clock=kja::now(); // Kept-open writer, same header/row/20 MB rotation
        csv_row(pose_csv,L"kja_pose_v004.csv",20ull*1024*1024,"k2_frame,pose_frame,epoch,generation,owner,state,reject,model,skin_calls,write_passes,reposed_parts,cache_builds,rejects,retarget_us,max_ik_clamp_m\n",
            "%u,%u,%u,%u,%u,%s,%s,%s,%llu,%llu,%llu,%llu,%llu,%.3f,%.9g\n",frame,pose_stream.packet.frame,pose_stream.packet.ownership_epoch,pose_stream.packet.entity_generation,output.player_owner,pose_stream.state,kja_pose::reason(pose_stream.rejection),pose_stream.cache.name,pose_stream.calls,pose_stream.writes,pose_stream.reposed,pose_stream.cache_builds,pose_stream.rejects,pose_stream.retarget_us,pose_stream.max_clamp);
        // THROWANIM: at most once per second, the largest finger/head corrections (cm/deg) when a JA clip needed them.
        static uint32_t rig_ticks=0;auto& rig=pose_stream.rig;
        // 1 step 4b, the shoulder/neck girdle socket correction
        // RigStats::girdle_m) also opens the line, so Kreia's 17 cm shoulder lever shows while it is being corrected.
        if(++rig_ticks>=10){rig_ticks=0;if(rig.finger_m>.02||rig.head_deg>25||rig.girdle_m>.02)
            log("rig: THROWANIM finger_fix=%.1fcm (torso_anim=%d legs_anim=%d) head_fix=%.1fcm head_tilt=%.0fdeg kept=%.0fdeg girdle=%.3f arms02_shift=%.3f",rig.finger_m*100,
                rig.torso_anim,rig.legs_anim,rig.head_m*100,rig.head_deg,rig.head_kept_deg,rig.girdle_m,rig.arm_shift_m);rig=kja_pose::RigStats{};
            // Once per second while a JA reverse grip turned a K2 hilt (player frames + NPC frames).
            auto& sg=kja_sabergrip::stats;
            if(sg.turned||sg.npc_turned)log("SABERGRIP01 turned player=%u/%u npc=%u max_theta=%.0fdeg w=%.2f (torso_anim=%d legs_anim=%d)",sg.turned,sg.frames,sg.npc_turned,sg.theta_deg,sg.w,sg.torso_anim,sg.legs_anim);
            sg=kja_sabergrip::Stats{};}}
    packstall241::boundary(packstall241::frame_tail);
    kja_perf106::perf01::mark(11); // PERF01 s11: party02_publish+write+telemetry/pose CSV
    crash354::mark(frame,crash354::overlays);
    peer05_overlay_tick();
    modcov_frame(); // Coverage notice (after the VERT05 overlay tick: its Render slot chains peer05_render)
    qs01_overlay_tick(); // Digit labels (Render slot chains modcov_render; arms the main copy only when kja_hud hides nothing)
    hk50_recovery_frame(); // Final script job, fresh guards and exact actor only.
    fp327::timed(fp327::frame_vm, [&]{ return fpvm01_frame(); }); // Observe load identity and retire hidden private scenes
    pre_render_hits=pre_render_other=keyboard_polls=0;camera_valid=false;
    crash354::mark(frame,crash354::body_end);
    ua12_completed_frame=frame; kill364::mark("frame_body_end"); // Reached actual body end, including K2 block publication.
}
namespace {
// All native pointer reads stay on this thread and inside SEH. Fault = vanilla.
bool quickitem355_context() { // JA owns the player in Action mode, no GUI / pause / script / lease
    if (scene352_input_hold()) return false;
    const auto scene = kja_script::read();
    return control.active && control.requested && control.combat_mode == KJA_COMBAT_ACTION &&
        output.player_owner == KJA_OWNER_JA && !kja_script_blocked(&output) && !control.lease_now() &&
        host.foreground && !host.gui && !host.paused &&
        scene.player_id == kja_item_runtime::actor && scene.mode == 0 &&
        !kja_script::reason(scene, host.player_valid);
}

bool item_animation_boundary(uintptr_t actor){
    if(scene352_input_hold()) return false;
    if(GetCurrentThreadId()!=game_thread||!shared||!kja::header(*shared)
        ||!control.requested||control.combat_mode!=KJA_COMBAT_ACTION)return false;
    __try {
        if(!kja_item_runtime::animation_context(actor)||kja_item_native::paused())return false;
        kja_loadout fresh{};uint32_t sampled=KJA_ITEM_NONE;
        if(!player(host.feet,host.yaw,&fresh,&sampled)||sampled!=kja_item_runtime::animation_actor
            ||fresh.player_id!=sampled)return false;
        const auto srv=kja_item_native::server();
        if(!srv||kja_item_native::resolve(srv,sampled)!=actor)return false;
        const auto script=kja_script::read();
        if(kja_script::reason(script,true))return false;
        if(handoff.enabled&&handoff.managed&&!handoff_boundary(kja_handoff::Reason::classic_round,false))return false;
        if(!kja_item_runtime::animation_context(actor))return false;
        host.scripted_reason=KJA_SCRIPT_CLASSIC;host.player_valid=true;
        output.frame=frame;output.qpc=kja::now();kja::Pose pose;
        handoff_step(host,true,nullptr,output.qpc,kja::frequency(),output,pose);
        // Existing visual release restores the camera/body/leaf transaction.
        // No paused camera restore is attempted here: paused dispatch returned above.
        release_visuals();input_context=kja::InputContext::gui;{ if(!scene352_passive()) kja::write(shared->k2,output); }
        return output.player_owner==KJA_OWNER_K2&&!control.active;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}

bool classic_gate(uintptr_t actor) {
    if(scene352_input_hold()) return false;
    // VERT02 covers a script's approach before the queue consumes the elevated
    // JA position, including Action mode (CM01's gate otherwise exits early).
    if(handoff.enabled&&handoff.managed&&GetCurrentThreadId()==game_thread){
        __try{
            if(kja_cb_native::field<uint32_t>(actor,4)==handoff.actor.id
                &&kja_cb_native::field<uint32_t>(actor,0x90)==handoff.actor.area){
                const auto s=kja_script::read();
                if(kja_script::reason(s,true)&&!handoff_boundary(kja_handoff::Reason::dialogue,true))return true;
            }
        }__except(EXCEPTION_EXECUTE_HANDLER){return true;}
    }
    if(GetCurrentThreadId()!=game_thread||!classic_gameplay||!control.requested
        ||control.combat_mode!=KJA_COMBAT_CLASSIC||!shared||classic_fault
        ||kja::age_ms(output.qpc,kja::now(),kja::frequency())>KJA_STALE_MS)return false;
    __try {
        if(kja_cb_native::field<uint32_t>(actor,4)!=classic_sample.player
            ||kja_cb_native::field<uint32_t>(actor,0x90)!=classic_sample.area)return false;
        const auto script=kja_script::read();if(kja_script::reason(script,true))return false;
        kja_ja_block j{};if(!kja::read(shared->ja,j)||kja::age_ms(j.qpc,kja::now(),kja::frequency())>KJA_STALE_MS)return false;
        if(classic_hold_queue)return true;
        if(handoff.enabled&&handoff.managed&&!handoff_boundary(kja_handoff::Reason::classic_round,false))return true;
        const auto sample=kja_classic_native::read();
        if(sample.valid&&(sample.queued||sample.started)) {
            host.classic_round=true;host.in_combat=true;classic_cursor=true;
            kja::Pose pose;handoff_step(host,true,&j,kja::now(),kja::frequency(),output,pose);
            release_visuals();input_context=kja::InputContext::classic;{ if(!scene352_passive()) kja::write(shared->k2,output); }
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {classic_fault=true;handoff_off();}
    return false;
}
void release_camera() {
    ++camera_override_version;
    if(scene352_passive()){override_on=false;camera_retire_native_scene350();return;}
    camera_restore_CAM01();
    if(!override_on)return;
    *reinterpret_cast<volatile uint32_t*>(0xa32a54)=0;override_on=false;
}
// Camera-to-world rotation R = [right | up | back] (OpenGL camera looks down local -Z), stored as (w,x,y,z).
void camera_quat(const kja_ja_block& j,float q[4]) {
    const kja_vec3 r{-j.cam_left.x,-j.cam_left.y,-j.cam_left.z},u=j.cam_up,b{-j.cam_forward.x,-j.cam_forward.y,-j.cam_forward.z};
    const float m00=r.x,m01=u.x,m02=b.x,m10=r.y,m11=u.y,m12=b.y,m20=r.z,m21=u.z,m22=b.z;
    const float t=m00+m11+m22;
    if(t>0){float s=std::sqrt(t+1.f)*2.f;q[0]=.25f*s;q[1]=(m21-m12)/s;q[2]=(m02-m20)/s;q[3]=(m10-m01)/s;}
    else if(m00>m11&&m00>m22){float s=std::sqrt(1.f+m00-m11-m22)*2.f;q[0]=(m21-m12)/s;q[1]=.25f*s;q[2]=(m01+m10)/s;q[3]=(m02+m20)/s;}
    else if(m11>m22){float s=std::sqrt(1.f+m11-m00-m22)*2.f;q[0]=(m02-m20)/s;q[1]=(m01+m10)/s;q[2]=.25f*s;q[3]=(m12+m21)/s;}
    else{float s=std::sqrt(1.f+m22-m00-m11)*2.f;q[0]=(m10-m01)/s;q[1]=(m02+m20)/s;q[2]=(m12+m21)/s;q[3]=.25f*s;}
}
// Render side: the server tick snaps the player's z to the walkmesh every frame and the
// model inherits it, so JA's height never reached the screen. Write JA's pose into the player model's Gob (local
// translation +0xA4, quaternion WXYZ +0xB0; Part::AccumulateWorldTransform) right before rendering. The Gob is found
// once per area by scanning the client creature for a pointer (one or two levels) whose +0xA4 equals the creature
// position and whose +0xB0 is a unit quaternion. The yaw offset between server facing and Gob rotation is measured then.
int gob_o1=-1,gob_o2=-1;float gob_yaw_offset=0.f;uintptr_t gob_cc=0;bool gob_searched=false;
uint64_t gob_retry_at=0;
bool rd(uintptr_t a,uintptr_t& v){__try{v=*reinterpret_cast<uintptr_t*>(a);return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
bool gob_match_tolerance(uintptr_t g,const kja_vec3& pos,float xy_tolerance){
    __try{
        const float* t=reinterpret_cast<const float*>(g+0xa4);const float* q=reinterpret_cast<const float*>(g+0xb0);
        if(!kja::finite(pos)||!std::isfinite(t[0])||!std::isfinite(t[1])||!std::isfinite(t[2])
            ||std::fabs(t[0]-pos.x)>xy_tolerance||std::fabs(t[1]-pos.y)>xy_tolerance||std::fabs(t[2]-pos.z)>100.f)return false;
        const float n=q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3];return std::fabs(n-1.f)<.02f;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool gob_match(uintptr_t g,const kja_vec3& pos){return gob_match_tolerance(g,pos,.05f);}
uintptr_t gob_from(uintptr_t cc){
    if(gob_o1<0||cc!=gob_cc)return 0;uintptr_t g=0;if(!rd(cc+gob_o1,g))return 0;
    if(gob_o2>=0&&!rd(g+gob_o2,g))return 0;return g;
}
kja_cast_observer::Context cast_observer_context(kja_cast_trace::Trace* trace){
    kja_cast_trace::Trace local;auto& d=trace?*trace:local;d.begin();
    using namespace kja_cast_trace;kja_cast_observer::Context c{};
    c.actor=polled_equipment.player_id;c.area=kja_target02::area;
    c.epoch=pose_stream.packet.ownership_epoch;c.generation=pose_stream.packet.entity_generation;
    // Keep the original order/short-circuit reads. Unevaluated predicates are not guessed.
    c.owned=d.check(NativeDisabled,native_enabled)&&d.check(ControlInactive,control.active)
        &&d.check(NotAction,control.combat_mode==KJA_COMBAT_ACTION)&&d.check(Paused,!host.paused)&&d.check(Gui,!host.gui)
        &&d.check(ClassicCursor,!classic_cursor)&&d.check(Held,!kja_stun::held(kja_enemy::runtime.player_effects.mask))
        &&d.check(Scripted,!kja_script_blocked(&output))&&d.check(NotJaOwner,output.player_owner==KJA_OWNER_JA)
        &&d.check(PoseDisabled,pose_stream.enabled)&&d.check(PoseFaulted,!pose_stream.faulted)&&d.check(NoLastPose,pose_stream.have_last)
        &&d.check(StalePose,(d.age=kja::age_ms(pose_stream.packet.qpc,kja::now(),kja::frequency()))<=KJA_STALE_MS);
    if(!c.owned){d.finish(c);return c;}
    __try{
        d.native_step=1;const auto app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);d.app_present=app!=0;
        d.native_step=2;const auto client=app?*reinterpret_cast<uintptr_t*>(app+4):0;d.client_present=client!=0;
        d.native_step=3;const auto cc=client?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(client):0;
        if(!cc){d.reason=NoCreature;c.owned=false;d.finish(c);return c;}
        if(c.actor==0x7f000000u){d.reason=InvalidActor;c.owned=false;d.finish(c);return c;}
        d.native_step=4;d.raw_id=*reinterpret_cast<uint32_t*>(cc+4);d.raw_read=true;
        if((d.raw_id&0x7fffffffu)!=c.actor){d.reason=ClientIdMismatch;c.owned=false;d.finish(c);return c;}
        d.native_step=5;c.gob=uint32_t(gob_from(cc));
    }__except(EXCEPTION_EXECUTE_HANDLER){d.reason=NativeSeh;c.owned=false;}
    d.finish(c);return c;
}
bool cast_source_key(kja_cast_source::Key& key){
    key={};const auto& cache=pose_stream.cache;
    if(!cache.map||!cache.identity())return false;
    key={cache.gob,cache.model,cache.root,cache.generation,frame,pose_stream.cache_builds+1};
    return key.valid();
}
kja_cast_observer::Snapshot cast_observer_snapshot(kja_cast_trace::Trace* trace,kja_cast_source::Key* observed_source){
    if(observed_source)*observed_source={};
    kja_cast_observer::Snapshot s;
    const auto c=cast_observer_context(trace);
    kja_cast_observer::snapshot(c,GetTickCount64(),[](uint32_t p,void* dst,size_t n){return kja_pose::copy_read(p,dst,n);},s);
    if(s.valid){
        s.pose_evaluated=cast_pose_proof.sample(pose_stream.cache,c,frame);
        kja_cast_source::Key key;const bool bound=cast_source_key(key)&&key.gob==c.gob&&key.generation==c.generation;
        for(unsigned i=0;i<s.count;++i)s.runs[i].evaluated=bound&&cast_receipts.matches(cast_observer.serial,c,frame,key,s.runs[i]);
        if(bound&&observed_source)*observed_source=key;
    }
    return s;
}
void cast_context_log(uint64_t serial,uint32_t spell,const char* stage,const kja_cast_trace::Trace& t,int snapshot_valid,bool baseline_same){
    const auto& c=t.context;
    log("CASTOBS01 event=context cast=%llu spell=%u stage=%s captured=%d first=%s evaluated=%08x age_ms=%.3f actor=%08x area=%08x epoch=%u generation=%u gob=%08x owned=%d context_valid=%d snapshot_valid=%d baseline_same=%d native_step=%u app=%d client=%d raw_read=%d raw_id=%08x retained_owned=%d retained_area=%08x retained_actor=%08x retained_epoch=%u retained_generation=%u retained_gob=%08x",
        serial,spell,stage,int(t.captured),kja_cast_trace::name(t.reason),t.evaluated,t.age,c.actor,c.area,c.epoch,c.generation,c.gob,int(c.owned),int(c.valid()),int(snapshot_valid),int(baseline_same),t.native_step,int(t.app_present),int(t.client_present),int(t.raw_read),t.raw_id,
        int(cast_observer.context.owned),cast_observer.context.area,cast_observer.context.actor,cast_observer.context.epoch,cast_observer.context.generation,cast_observer.context.gob);
}
void cast_application_sample(uint64_t writes_before){
    if(cast_application.record(cast_observer.serial,frame,pose_stream.cast_upper,kja_cast_application::committed(writes_before,pose_stream.writes,pose_stream.cache.cast_applied)))
        log("CASTOBS01 event=first_apply cast=%llu spell=%u actor=%08x area=%08x epoch=%u generation=%u gob=%08x clip=%s upper=%.6f native_weight=%.6f render_frame=%u ja_frame=%u",
            cast_observer.serial,cast_observer.spell,cast_observer.context.actor,cast_observer.context.area,cast_observer.context.epoch,
            cast_observer.context.generation,cast_observer.context.gob,cast_observer.current.name,
            double(pose_stream.cast_upper),double(cast_observer.current.weight),frame,pose_stream.packet.frame);
}
void cast_observer_log(bool force){
    const auto& s=cast_observer;const uint64_t now=GetTickCount64();
    const bool applied=pose_stream.cast_upper>0.f&&cast_application.serial==s.serial&&cast_application.last_applied;
    const bool changed=cast_log_revision!=s.revision||cast_logged_applied!=applied;
    if(s.settings.native_throw&&!force&&(!s.serial||!changed))return; // Change only
    if(!s.settings.native_throw&&!force&&(!s.serial||(!changed&&now-cast_log_at<1000)||(changed&&now-cast_log_at<250)))return;
    if(!force&&!changed&&(s.phase==kja_cast_observer::Phase::Idle||s.phase==kja_cast_observer::Phase::Ended))return;
    cast_log_revision=s.revision;cast_log_at=now;cast_logged_applied=applied;
    log("CASTOBS01 event=state cast=%llu spell=%u actor=%08x area=%08x epoch=%u generation=%u gob=%08x phase=%s reason=%s clip=%s cursor=%.4f length=%.4f native_weight=%.3f flags=%08x upper=%.3f applied=%d block_clip=%s block_weight=%.3f block_flags=%08x ja_frame=%u ja_torso=%d ja_legs=%d request_peak=%.6f applied_calls=%llu applied_frames=%llu applied_peak=%.6f applied_first_frame=%u applied_last_frame=%u",
        s.serial,s.spell,s.context.actor,s.context.area,s.context.epoch,s.context.generation,s.context.gob,
        kja_cast_observer::name(s.phase),kja_cast_observer::name(s.reason),s.current.name[0]?s.current.name:"none",
        double(s.current.cursor),double(s.current.length),double(s.current.weight),s.current.flags,double(pose_stream.cast_upper),int(applied),
        s.blocking.name[0]?s.blocking.name:"none",double(s.blocking.weight),s.blocking.flags,
        pose_stream.packet.frame,pose_stream.packet.torso_anim,pose_stream.packet.legs_anim,
        double(cast_application.requested_peak),cast_application.applied_calls,cast_application.applied_frames,double(cast_application.applied_peak),cast_application.first_frame,cast_application.last_frame);
}
void cast_observer_sample(){
    pose_stream.cast_upper=0.f;pose_stream.cast_source={};pose_stream.cache.cast_applied=false;
    if(cast_observer.phase==kja_cast_observer::Phase::Idle||cast_observer.phase==kja_cast_observer::Phase::Ended)return;
    kja_cast_trace::Reason gate_reason=kja_cast_trace::None;
    const bool throw_episode13k=cast_observer.settings.native_throw;
    const bool throw_live13k=throw_upper13k&&throw_move&&kja_throw::original&&kja_throw::yielding()
        &&cast_observer.spell==kja_throw::rt.st.spell;
    if(throw_episode13k?!throw_live13k:!kja_force02::yielding())gate_reason=kja_cast_trace::ForceWindowEnded;
    else if(!throw_episode13k&&kja_throw::yielding())gate_reason=kja_cast_trace::ThrowYield;
    else if(flourish.phase!=kja_flourish::idle)gate_reason=kja_cast_trace::Flourish;
    if(gate_reason!=kja_cast_trace::None){
        kja_cast_trace::Trace no_sample;no_sample.reason=gate_reason;
        if(cast_trace_gate.first_failure(cast_observer.serial,gate_reason))cast_context_log(cast_observer.serial,cast_observer.spell,"sample_gate",no_sample,-1,false);
        cast_observer.reset(kja_cast_observer::Reason::Context);cast_observer_log();return;
    }
    kja_cast_trace::Trace sample_trace;kja_cast_source::Key observed_source;const auto s=cast_observer_snapshot(&sample_trace,&observed_source);const auto revision=cast_observer.revision;
    cast_observer.observe(s,GetTickCount64(),s.context);
    if(sample_trace.reason==kja_cast_trace::None&&!(s.context==cast_observer.context))sample_trace.reason=kja_cast_trace::IdentityChanged;
    if(sample_trace.reason==kja_cast_trace::None&&!s.valid)sample_trace.reason=kja_cast_trace::SnapshotFault;
    if(cast_trace_gate.first_failure(cast_observer.serial,sample_trace.reason))
        cast_context_log(cast_observer.serial,cast_observer.spell,"sample",sample_trace,s.valid,s.context==cast_observer.context);
    // Re-resolve the same cache/tree after observation. A subsequent rebuild in
    // Runtime::skin changes incarnation and the actual transaction rejects it.
    if(cast_source_key(pose_stream.cast_source)&&pose_stream.cast_source.same(observed_source))
        pose_stream.cast_upper=cast_observer.upper_weight;
    // Capture bounded run details when the state changes, including unsupported
    // actual names. Each episode has a bounded deadline; no per-frame run flood.
    const uint64_t now=GetTickCount64();
    if(revision!=cast_observer.revision&&(cast_runs_serial!=cast_observer.serial||now-cast_runs_at>=250)){
        cast_runs_at=now;cast_runs_serial=cast_observer.serial;
        const unsigned limit=std::min(s.count,8u);
        for(unsigned i=0;i<limit;++i){const auto& r=s.runs[i];
            log("CASTOBS01 event=run cast=%llu spell=%u actor=%08x area=%08x epoch=%u index=%u count=%u clip=%s cursor=%.4f length=%.4f native_weight=%.3f flags=%08x pose_motion=%d controllers_applied=%d",
                cast_observer.serial,cast_observer.spell,s.context.actor,s.context.area,s.context.epoch,i,s.count,
                r.name[0]?r.name:"none",double(r.cursor),double(r.length),double(r.weight),r.flags,int(s.pose_evaluated),int(r.evaluated));
        }
    }
}
#include "first_person_weapon_native_FPWEAP02_v003.inl"
#include "fp_body_animation_native_FPBODYANIM2_v003.inl" // scoped readback samples on the existing body arm seam
#include "fp_super_native_FPSUPER_v001.inl"
#include "duelfx02_native_v002.inl"
#include "first_person_fov_native_FPV09_v001.inl"
#include "blastfeel02_camera_v003.h"
#include "camera_native_FPV01_v003.h"
bool fp53_droid_body(){return kja_playdroid_native::controlled();}
#include "camera_k2match_CAM03_v003.h" // KOTOR's own 3P camera rule + K2 collision on JA's feet/aim (JA-block aim)
#include "first_person_pause_FPV04_v001.inl" // Raw-mask FP pause (replaces first_person_pause_FPV03_v001.inl)
#include "first_person_gui_native_FPV08_v002.inl"
#include "holster_bridge_HOLSTER01_v002.inl" // Frame glue
#include "holster13s1_bridge_v001.inl" // HOLSTER13S1 original party sheath/placement adapter
#include "holster326_trace.inl"
#include "mdjet13s1_bridge_v003.inl" // MDJET13S1 shared Registry/IO jetpack extension
#include "hunterflight04_selection_v001.h"
#include "bhfxpull03_wrist_v001.inl"
#include "kja_calo_host_v001.inl"
#include "bhabilclass02_classic_v002.inl"
#include "playerjet148_wrist_pose.inl"
#include "first_person_continuity_native_FPCONT01_v001.inl" // GUI classification (panel vtables), keep step, FP camera while kept
#include "camera_interaction_native_CAM03_v006.inl"
#include "camera_stability_CAMINT13R_v005.inl" // GUI retention and native dialogue cuts; camint13r=0 is 13q

void castcontrol241_trace(bool render,bool peer,bool valid_pose,double age_ms){
    if(GetCurrentThreadId()!=game_thread||!castcontrol241_until||GetTickCount64()>castcontrol241_until)return;
    static uint64_t serial[2]{};
    static uint32_t previous[2]{};
    static bool peer_ready=false,peer_pose=false;
    static double peer_age=-1.;
    if(!render){peer_ready=peer;peer_pose=valid_pose;peer_age=age_ms;}
    const auto phase=unsigned(render);
    const uint32_t state=(control.active?1u:0u)|(control.lease_now()?2u:0u)|
        (control.lease?4u:0u)|(output.player_owner==KJA_OWNER_JA?8u:0u)|
        (override_on?16u:0u)|(pose_stream.ready?32u:0u)|(pose_stream.lease.owned?64u:0u)|
        (peer_ready?128u:0u)|(peer_pose?256u:0u)|(force_cast_window?512u:0u)|
        (host.foreground?1024u:0u)|(host.gui?2048u:0u)|(host.paused?4096u:0u)|
        (uint32_t(scene_safe_guard.signals)<<16);
    if(serial[phase]==cast_serial&&previous[phase]==state)return;
    serial[phase]=cast_serial;previous[phase]=state;
    const auto packet=kja_get_throw(&output);
    log("CASTCONTROL241 phase=%s cast=%llu row=%u player=%08x area=%08x active=%d owner=%u "
        "int04_lease=%d int04_request=%d scene_signals=%u script=%u focus=%d gui=%d paused=%d "
        "peer=%d peer_pose=%d age_ms=%.1f pose_lease=%d pose_ready=%d camera_override=%d "
        "native_window=%d peer_torso=%u peer_legs=%u cast_flags=%08x",
        render?"render":"authority",cast_serial,kja_force02::cast_spell,polled_equipment.player_id,
        kja_target02::area,int(control.active),unsigned(output.player_owner),int(control.lease_now()),
        int(control.lease),unsigned(scene_safe_guard.signals),host.scripted_reason,int(host.foreground),
        int(host.gui),int(host.paused),int(peer_ready),int(peer_pose),peer_age,
        int(pose_stream.lease.owned),int(pose_stream.ready),int(override_on),int(force_cast_window),
        unsigned(pose_stream.packet.torso_anim),unsigned(pose_stream.packet.legs_anim),packet.flags);
}
#include "mdcam13s1_bridge_v006.inl" // original camera adapters, no engine/mode-switch edits
#include "droid_optics_native_DROIDEYE01_v001.inl"
#include "aim13n_bridge_AIM13N_v002.inl" // 3P crosshair to the aim point, 3P bolt convergence, AIM13N wire, cursor line
#include "draw_event_bridge_GUNSL01_v001.inl"
#include "third_person_actions_bridge_TPACTION01_v001.inl"
#include "fp_viewmodel_bridge_FPVM01_v002.inl" // FPVM01 + X clip route, admission retry, stage log
#include "kja_charge_bridge_GUNPLAY01_v002.inl"
#include "hunterav162_host_v001.inl"
bool ordnance243_player_air_steering(uint32_t actor,uint32_t area,uint32_t epoch) {
    kja_ja_block peer{};
    return shared && kja::header(*shared) && kja::read(shared->ja,peer) &&
        hunterav162_host::playerAirSteering(true,actor,area,epoch,&peer);
}
#include "blaster13n_feel_BLASTER13N_v001.inl" // K2 verdicts that read on blaster contacts + JKA bolt / muzzle / impact layers
#include "orbit_bridge_ORBIT01_v001.inl"
#include "sabervfx_bridge_SABERVFX02_v001.inl"
#include "sabervfx_bridge_SABERVFX03D_v002.inl" // 13m SABERFX13M: clash-only sprite gain + K2 parry/deflect to CLASH13M
#include "sabervfx_bridge_SABERVFX01_v002.inl" // 13m SABERFX13M: route after the same-point merge, lock ticks, TP ribbon gain
#include "clash13m_bridge_v002.inl"
#include "sabervfx_bridge_SABERVFX03C_v001.inl"
#include "throwfix02_classic_v001.inl"
#include "classic_impact_RAGDISMPAR02_v001.inl"
#include "slamclassic294_native_v001.inl"
// Visual-only consumer in the existing host game-thread render owner.
namespace saberthrow02 {
namespace paid = kja_throwfix02_host;
namespace wire = kja_throwfix02;
wire::SaberImageLink channel;
struct Episode {
    uint64_t host = 0;
    uint32_t token = 0, actor = 0, area = 0, item = 0, entity = 0;
    uintptr_t body = 0, model = 0, run = 0;
    kja_droid_native::Clip clip{};
    bool catching = false, presented = false;
    unsigned frames = 0;
    uint32_t logged_frame = ~0u;
};
Episode ep;

uintptr_t player_body(uint32_t actor, uint32_t area) {
    if (!actor || actor != polled_equipment.player_id || area != kja_target02::area) return 0;
    const auto cc = kja_flourish::client_creature(kja_flourish::client_app());
    return cc && (kja_vfx_native::at<uint32_t>(cc, 4) & 0x7fffffffu) == (actor & 0x7fffffffu)
        ? gob_from(cc) : 0;
}

bool same_body() {
    return ep.body && player_body(ep.actor, ep.area) == ep.body &&
           kja_vfx_native::at<uintptr_t>(ep.body, 0x84) == ep.model;
}

void stop_clip() {
    if (ep.run && same_body() && kja_droid_native::owned_run(ep.body, ep.clip) == ep.run)
        kja_flourish::play_named(ep.body, ep.clip.name, 0x80, 0.f);
    ep.clip = {};
    ep.run = 0;
}

void play(const char* name, uint64_t now) {
    stop_clip();
    // Lookup verifies the actual resolved clip name and runs it at authored duration.
    if (!same_body() || kja_flourish::owned_run(ep.body, name)) return;
    if (kja_droid_native::play(ep.body, name, 0, now, ep.clip))
        ep.run = kja_droid_native::owned_run(ep.body, ep.clip);
    log("SABERTHROW02 pose token=%u clip=%s confirmed=%d", ep.token, name, int(ep.run != 0));
}

void release() {
    if (!ep.token) return;
    __try {
        if (GetCurrentThreadId() == game_thread && native_enabled && party02_writes_allowed() && same_body()) {
            stop_clip();
            if (ep.presented) update_dependents(ep.body);
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {}
    ep = {};
}

bool allowed() {
    return GetCurrentThreadId() == game_thread && native_enabled && paid::live && !paid::faulted &&
           control.active && control.combat_mode == KJA_COMBAT_ACTION && output.player_owner == KJA_OWNER_JA &&
           party02_writes_allowed() && !kja_script_blocked(&output) && !kja_dlgpose13s::native_control &&
           (polled_equipment.flags & KJA_EQUIP_VALID) && kja_blade_class(polled_equipment.right.weapon_class);
}

bool read_flight(wire::SaberImage& image, uint64_t now) {
    const auto& g = paid::grant;
    if (!paid::active() || paid::lease.token != g.token || g.player != polled_equipment.player_id ||
        g.area != kja_target02::area || g.item != polled_equipment.right.object_id ||
        !channel.open(g.host, false) || !channel.sample(image) || !wire::matching_image(image, g, now)) return false;
    const auto& p = image.origin;
    const auto& a = image.angles;
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
           std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}

bool same_paid_image(const wire::SaberImage& image) {
    __try {
        const auto& grant = paid::grant;
        return ep.token && !ep.catching && image.host == ep.host && image.token == ep.token &&
            image.player == ep.actor && image.area == ep.area && image.item == ep.item &&
            image.entity == ep.entity && wire::fresh(image.stamp, GetTickCount64()) &&
            allowed() && same_body() && paid::active() && grant.host == ep.host &&
            grant.token == ep.token && grant.player == ep.actor && grant.area == ep.area && grant.item == ep.item &&
            polled_equipment.right.object_id == ep.item;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void tick_raw(bool ready) {
    if (!ready || !allowed()) { release(); return; }
    const auto now = GetTickCount64();
    if (ep.token && (!same_body() || ep.item != polled_equipment.right.object_id ||
        ep.host != paid::grant.host || (paid::active() && ep.token != paid::grant.token))) release();
    if (ep.token && !paid::active()) {
        if (ep.catching) {
            if (!ep.run || now >= ep.clip.until) release();
            return;
        }
        const auto& e = paid::echo;
        const bool caught = e.host == ep.host && e.token == ep.token && e.player == ep.actor &&
            e.area == ep.area && e.item == ep.item && wire::fresh(e.stamp, now) &&
            (e.terminal == wire::End::hit || e.terminal == wire::End::miss ||
             e.terminal == wire::End::wall || e.terminal == wire::End::target_dead);
        if (caught) {
            update_dependents(ep.body);
            ep.catching = true;
            log("SABERTHROW02 catch token=%u actor=%08x item=%08x frames=%u reason=%s provider=rhand",
                ep.token, ep.actor, ep.item, ep.frames, wire::name(e.terminal));
            play("catchsab", now);
        } else release();
        return;
    }
    wire::SaberImage image{};
    if (!read_flight(image, now)) return; // a torn/stale frame uses the normal hand refresh
    if (ep.token && ep.entity != image.entity) return;
    if (!ep.token) {
        const auto body = player_body(image.player, image.area);
        if (!body) return;
        ep.host = image.host;
        ep.token = image.token;
        ep.actor = image.player;
        ep.area = image.area;
        ep.item = image.item;
        ep.entity = image.entity;
        ep.body = body;
        ep.model = kja_vfx_native::at<uintptr_t>(body, 0x84);
        play("throwsab", now);
    } else if (ep.run && now >= ep.clip.until) {
        play("throwsablp", now);
    }
}
void tick(bool ready) {
    __try { tick_raw(ready); }
    __except(EXCEPTION_EXECUTE_HANDLER) { release(); }
}

bool upper(uintptr_t body) {
    if (!ep.run || body != ep.body) return false;
    __try {
        wire::SaberImage current{};
        return allowed() && same_body() && (ep.catching ||
               (read_flight(current, GetTickCount64()) && current.token == ep.token && current.entity == ep.entity)) &&
               kja_droid_native::owned_run(body, ep.clip) == ep.run;
    }
    __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// Native UpdateDependentPosition has just placed the equipment from the actual hand.
// Apply the paid entity pose to that single equipped Gob before culling/skinning.
// A normal attachment refresh restores its hand position, even after a missed catch.
void position(uintptr_t body) {
    if (!ep.token || ep.catching || body != ep.body || !allowed() || !same_body()) return;
    wire::SaberImage image{};
    if (!read_flight(image, GetTickCount64()) || ep.entity != image.entity ||
        ep.token != image.token || ep.host != image.host) return;
    using namespace kja_vfx_native;
    const auto cc = kja_flourish::client_creature(kja_flourish::client_app());
    if (!cc) return;
    const auto equipped = reinterpret_cast<uint32_t(__thiscall*)(void*,int)>(0x76e610)(ptr(cc),0x10);
    if ((equipped & 0x7fffffffu) != (ep.item & 0x7fffffffu)) return;
    const auto it = item(client(), equipped);
    if (!it || (at<uint32_t>(it,0x14) & 0x7fffffffu) != (equipped & 0x7fffffffu) ||
        (at<uint32_t>(it,0x160) & 0x7fffffffu) != (ep.actor & 0x7fffffffu)) return;
    const auto anim = at<uintptr_t>(it,0x78);
    const auto weapon = anim ? vf<uintptr_t(__thiscall*)(uintptr_t,int)>(anim,8)(anim,0xff) : 0;
    kja_holster01_native::IO graph{};
    if (!weapon || weapon == body || !graph.listed(body,weapon)) return;
    const auto identity = kja_holster01_native::root(weapon);
    if (!identity.part || !identity.model) return;
    const auto& a = image.angles;
    const double rad = kja_pose::pi / 180.;
    const auto rot = kja_pose::mul(kja_pose::yaw(a.y * rad),
        kja_pose::mul(kja_pose::axis_angle({0,1,0}, a.x * rad),
                      kja_pose::axis_angle({1,0,0}, a.z * rad)));
    float xyzw[4];
    kja_pose::to_quat(rot, xyzw);
    const float world[7] = {image.origin.x, image.origin.y, image.origin.z,
                            xyzw[3], xyzw[0], xyzw[1], xyzw[2]};
    float hand[3]{};
    if (!kja_pose::copy_read(weapon + 0xa4, hand, sizeof(hand))) return;
    auto flight_world = rot;
    flight_world.p = {image.origin.x, image.origin.y, image.origin.z};
    const bool independent = sabervfx03c::arm_paid(image, weapon, flight_world);
    if (!independent) {
        if (!kja_pose::writable(weapon + 0xa4, sizeof(world)) ||
            !kja_pose::copy_write(weapon + 0xa4, world, sizeof(world))) return;
        update_dependents(weapon); // includes the active ref_hilt child
    }
    // The selected draw provider supplies the travelling blade. Drop only the held right-hand
    // procedural ribbon, including the second emitter of a staff.
    kja_sabervfx_pose::sample.mask &= ~3u;
    float observed[7]{};
    if (ep.logged_frame == frame || !kja_pose::copy_read(weapon + 0xa4, observed, sizeof(observed)) ||
        (!independent && std::memcmp(observed, world, sizeof(world)) != 0)) return;
    ep.logged_frame = frame;
    ++ep.frames;
    if (independent) {
        if (!ep.presented)
            log("SABERDRAW140 prepared token=%u item=%08x provider=world peer_entity=%u",
                ep.token, ep.item, ep.entity);
    } else if (!ep.presented || ep.frames == 2 || ep.frames % 12 == 0) {
        char model[33]{};
        kja_holster01_native::model_name(weapon, model);
        log("SABERTHROW02 %s token=%u actor=%08x item=%08x entity=%u frame=%u model=%s xyz=%.3f,%.3f,%.3f angles=%.1f,%.1f,%.1f hand_xyz=%.3f,%.3f,%.3f gob_xyz=%.3f,%.3f,%.3f sample_ms=%llu",
            ep.presented ? "flight" : "launch", ep.token, ep.actor, ep.item, ep.entity, frame, model,
            image.origin.x, image.origin.y, image.origin.z, a.x, a.y, a.z,
            hand[0], hand[1], hand[2], observed[0], observed[1], observed[2],
            static_cast<unsigned long long>(image.stamp));
    }
    ep.presented = true;
}
void attach(uintptr_t body) {
    update_dependents(body);
    if (!ep.token || ep.catching) return;
    alignas(16) unsigned char fp[512];
    _fxsave(fp);
    __try { position(body); }
    __except(EXCEPTION_EXECUTE_HANDLER) { release(); }
    _fxrstor(fp);
}
}

namespace saberthrow02 {
void skin(uintptr_t gob, bool owned, uintptr_t player) {
    const bool previous_throw = pose_stream.native_throw;
    const float previous_share = pose_stream.flourish_upper;
    if (owned && gob == player && upper(gob)) {
        pose_stream.native_throw = true;
        pose_stream.flourish_upper = 1.f;
    }
    __try {
        pose_stream.skin(gob, owned, player);
    } __finally {
        pose_stream.native_throw = previous_throw;
        pose_stream.flourish_upper = previous_share;
    }
}
}
#include "forcevisible139_host_v001.inl"
#include "wristvis233_host_v001.inl"
#include "dism_duel_contact_DISMLOC13P_v002.inl" // read-only native exchange blade samples, after SABERVFX03C
#include "sabervfx_cut_bridge_SABERVFX03_v003.inl" // CAPCOVER table (60/60 profiles), CAPFACE caps, 30 s life, 16 cuts, SPRAY draw, throw-cut colour
#include "gore62_present_GORE62_v002.inl"
#include "sabervfx_bridge_SABERVFX03_v001.inl"
#include "slice13n_bridge_SLICE13N_v001.inl" // Conformed, skinned slice lines from the MESHCOLL01 receipt + blade quad (presentation only)
#include "crsaber_feedback_CRSABER13N_v001.inl"
#include "hitfx_bridge_HITFX01_v002.inl" // 13m SABERFX13M: LOWHP13M amber low-health edge inside the HITFX01 overlay
#define KJA_FPV09_TORSO_VISIBLE() fpv09_torso_visible()
#define KJA_FPWEAP02_ARMS_SEEN(arms) fpweap02_arms_seen(arms)
#define KJA_DISM_PASS_BEGIN(gob,bp,shadow) kja_dism4_native::pass_begin(gob,bp,shadow)
#define KJA_DISM_PASS_END(bp,shadow) kja_dism4_native::pass_end(bp,shadow)
bool fpv03p_snapshot(kja_fpv02::Snapshot& s); // PERAGUS dispatcher, defined after the FPV02/FPV05 native include
#define KJA_FPV02_SNAPSHOT fpv03p_snapshot
bool fpv06_pass_begin(uintptr_t,uintptr_t,bool);
bool fp1_dispatch_begin(uintptr_t,uintptr_t,bool);
void fp1_dispatch_end(uintptr_t,bool);void fp1_dispatch_release();
void fpv06_pass_end(uintptr_t,bool);void fpv06_release();
#define KJA_FPV06_BEGIN(gob,bp,shadow) fp1_dispatch_begin(gob,bp,shadow)
#define KJA_FPV06_END(bp,shadow) fp1_dispatch_end(bp,shadow)
#define KJA_FPV06_RELEASE() fp1_dispatch_release()
#include "first_person_native_FPV05_v001.inl"
#include "first_person_race_native_FPV06_v001.inl"
#include "first_person_native_FP1_v002.inl"
#include "fp_perf327_bridge.inl"
#include "fp_sabers_native_FP19B_v001.inl"
#include "first_person_snapshot_FPV03-PERAGUS_v001.inl" // (integrated after FPV05; seam ported into the FPV05 .inl)
#include "dialogue_pose_native_DLGPOSE13S_v001.inl"
#include "player_cull_v002.inl"
#include "medpac_blend_native_v001.inl"
void release_visuals() {
    if(GetCurrentThreadId()==game_thread&&(forcewheel50::capturing||forcewheel50::resume_at))
        forcewheel50::stop("visual_release");
    saberthrow02::release();
    dlgpose13s_release_player(); // capture composed pose before retiring all owned layers
    if (GetCurrentThreadId() == game_thread) quickitem355_cancel();
    third_person_actions.stop();pose_stream.action_upper=0;
    pose_stream.head_aim_frame={};
    blaster02_arms.stop();pose_stream.blaster_mask={};pose_stream.flourish_upper=0.f;
    pose_stream.native_throw=false;pose_stream.cast_upper=0.f;cast_pose_proof.reset();cast_observer.reset(kja_cast_observer::Reason::Context);cast_observer_log();
    // FLOURISH04 change 7, invalidate on area/owner handoff and log it when a flourish ran.
    duelfx02_stop(); // Release only current owned runs, before invalidation
    fpsuper01_off(); // FPSUPER: named loops stop before old player handles are invalidated
    flourish_abort("visual release: party switch, script/dialog, Live off, classic K2 owner, stale JA or area");
    release_camera();
    __try {
        const uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);
        void* client=app?*reinterpret_cast<void**>(app+4):nullptr;
        using Client=uintptr_t(__thiscall*)(void*);
        const uintptr_t cc=client?reinterpret_cast<Client>(0x73f450)(client):0;
        const uintptr_t body=cc?gob_from(cc):0;
        if(crash354_player::same_root(body)) {
            pose_stream.finish(); // selective restore before K2 owns animation
            cull_refresh(body,false);cull_restore_all();
            *reinterpret_cast<volatile uint8_t*>(body+0x12)=cull_saved;
            update_dependents(body); // native head/hand sockets after restoration
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {}
    // A visual release is a hand-back only when JA can see it (published owner!=JA or
    // script-blocked). Otherwise :1013 retakes next frame at the same JA epoch, which the old lease rejected for the whole visit.
    pose_stream.owner(false,output.player_owner!=KJA_OWNER_JA||kja_script_blocked(&output)!=0);pose_stream.ready=false;
    trig01_reseed(); // K2 may move the body now; the next Live move is destination-only (no long segment)
    // Invalidate old-area handles without dereferencing them after a load.
    // Reset the state with the cache so a stale "unsupported_or_incomplete_model" from the
    // previous body never reaches the PARTY01 fallback log, dump_skeleton or the CSV (prepare uses the same value).
    pose_stream.state="disabled_or_K2_owner";pose_stream.cache={};cull_count=0;cull_gob=0;root_gob=0;
    root_frame=cull_hook_frame=0xffffffffu;gob_cc=0;gob_o1=gob_o2=-1;gob_searched=false;gob_retry_at=0;
}
bool scripted_barrier() {
    const auto s=kja_script::read();
    scene_safe_sample(s);
    if(!scene_safe_guard.decision.allows()&&scene_safe_guard.decision.cause!=kja_scene_safe::Cause::disabled&&scene_safe_guard.decision.cause!=kja_scene_safe::Cause::transition){
        input_context=kja::InputContext::gui;
        return true;
    }
    const uint32_t why=kja_script::reason(s,true);
    if(why) {
        host.player_valid=player(host.feet,host.yaw);
        host.scripted_reason=kja_script::reason(s,host.player_valid);
        host.gui=true;output.frame=frame;output.qpc=kja::now();
        kja::Pose p;handoff_step(host,shared&&kja::header(*shared),nullptr,output.qpc,kja::frequency(),output,p);
        if(handoff.enabled&&handoff.managed&&handoff.tx.pending){
            if(shared&&kja::header(*shared)){ if(!scene352_passive()) kja::write(shared->k2,output); }
            return false; // keep drawing the collision-driven safe-transfer move
        }
        input_context=kja::InputContext::gui;
        if(shared&&kja::header(*shared)){ if(!scene352_passive()) kja::write(shared->k2,output); }
    }
    if(why||kja_script_blocked(&output)){release_visuals();return true;}
    return false;
}
void discover_gob(uintptr_t cc,const kja_vec3& k2_facing){
    gob_searched=false;gob_cc=cc;gob_o1=gob_o2=-1;
    gob_retry_at=GetTickCount64()+150;
    const kja_vec3 pos=*reinterpret_cast<kja_vec3*>(cc+0x24);
    // The qualified client-body chain is stable across interpolation; re-resolve it each discovery.
    // Only this typed chain gets the wider tolerance. The generic scan remains at 5 cm.
    uintptr_t visual=0,body=0;
    if(rd(cc+0x68,visual)&&visual>=0x10000&&!(visual&3)&&rd(visual+0xb8,body)
        &&body>=0x10000&&!(body&3)&&gob_match_tolerance(body,pos,1.f)){gob_o1=0x68;gob_o2=0xb8;}
    for(int o1=0;o1<0x800&&gob_o1<0;o1+=4){
        uintptr_t g=0;if(!rd(cc+o1,g)||g<0x10000||(g&3))continue;
        if(gob_match(g,pos)){gob_o1=o1;break;}
        for(int o2=0;o2<0x400;o2+=4){uintptr_t h=0;if(!rd(g+o2,h)||h<0x10000||(h&3))continue;if(gob_match(h,pos)){gob_o1=o1;gob_o2=o2;break;}}
    }
    if(gob_o1<0){log("gob: not found near client creature (pos %.2f %.2f %.2f)",pos.x,pos.y,pos.z);return;}
    gob_searched=true;gob_retry_at=0;
    uintptr_t g=gob_from(cc);const float* q=reinterpret_cast<const float*>(g+0xb0);
    // (K2 facing at discovery - 90 deg - JA yaw) and changed on every rediscovery
    // 3.665, 1.936, 2.775, -0.524...). The JA pose hid it (its correction composes against the live Gob), but every frame
    // K2 animates the body itself (flourish, focus hold) faced that error. K2's Gob yaw is its facing - 90 deg (model +Y
    // forward, the yaw(-pi/2) the pose solver uses). The value measured against K2's own facing is logged as evidence.

    const float measured=std::remainder(2.f*std::atan2(q[3],q[0])-std::atan2(k2_facing.y,k2_facing.x),6.2831853f);
    gob_yaw_offset=gob_yaw_measured?measured:-1.5707963f;
    log("gob: cc+0x%X%s -> %p q=(%.3f,%.3f,%.3f,%.3f) yaw_offset=%.3f (measured vs K2 facing %.3f%s)",gob_o1,gob_o2>=0?" -> +offset":"",
        reinterpret_cast<void*>(g),q[0],q[1],q[2],q[3],gob_yaw_offset,measured,
        std::fabs(std::remainder(measured+1.5707963f,6.2831853f))>.2f?"; K2 Gob and facing disagree":"");
    if(gob_o2>=0)log("gob: second level offset 0x%X",gob_o2);
}
void handoff_visible(kja_vec3 point){
    // Server SetPosition has already committed this validated point and emitted
    // its native dirty/spatial notifications. Mirror that SAME point through
    // the old elevated XY snapped into a prop for one network-update frame.

    if(GetCurrentThreadId()!=game_thread||!kja::finite(point))return;
    __try{
        auto app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);auto cl=app?*reinterpret_cast<uintptr_t*>(app+4):0;
        auto cc=cl?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(cl):0;
        if(!cc)return;
        *reinterpret_cast<kja_vec3*>(cc+0x24)=point;
        const auto gob=(cc==gob_cc)?gob_from(cc):0;
        if(gob){*reinterpret_cast<kja_vec3*>(gob+0xa4)=point;update_dependents(gob);}
    }__except(EXCEPTION_EXECUTE_HANDLER){log("VERT handoff local visual mirror fault; native commit retained");}
}
// Mirror SetPosition 0x00543F50 -> UpdateObjectXOrder 0x00522E00 (call 0x00544120) after the
// raw +0x94 write, so GetFirstObjectInShape 0x00685960 / lower bound 0x00522AF0 over area+0x194/+0x198 see the JA-driven
// player. 0x00522E00 (thiscall(area,obj), ret 4) swaps through index -1 when FindIndex misses, so it runs only when listed.
void xorder_update(uintptr_t creature,uint32_t id){
    __try{const uintptr_t area=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(creature);if(!area)return;
        const int n=*reinterpret_cast<int*>(area+0x198);const auto ids=*reinterpret_cast<const uint32_t* const*>(area+0x194);
        if(!ids||n<=0||n>65536)return;bool listed=false;for(int i=0;i<n&&!listed;++i)listed=ids[i]==id;
        if(listed)reinterpret_cast<int(__thiscall*)(uintptr_t,uintptr_t)>(0x522e00)(area,creature);
    }__except(EXCEPTION_EXECUTE_HANDLER){}
}
#ifndef KJA_PLAYFIX57_DEFINED // Shared state; defined by whichever of its two users comes first
#define KJA_PLAYFIX57_DEFINED
namespace kja_playfix57{inline bool queue=true,zero_z=true,cast=true,loaded=false;inline unsigned queue_releases=0,zero_z_refused=0,cast_releases=0;
    inline kja_vec3 good{};inline uint32_t good_id=0,good_area=0;inline uint64_t good_at=0;}
#endif
static void playfix57_config(){ // Kill switches, read once (kja_bridge.ini [kja]; code defaults on)
    if(kja_playfix57::loaded)return;kja_playfix57::loaded=true;
    wchar_t ini[MAX_PATH];path(ini,L"kja_bridge.ini");
    kja_playfix57::queue=GetPrivateProfileIntW(L"kja",L"playfix57_queue",1,ini)!=0;
    kja_playfix57::zero_z=GetPrivateProfileIntW(L"kja",L"playfix57_zero_z",1,ini)!=0;
    kja_playfix57::cast=GetPrivateProfileIntW(L"kja",L"playfix57_cast",1,ini)!=0;
    log("PLAYFIX57 v002 config queue=%d zero_z=%d cast=%d (scripted-queue / knocked-down NPC goes back to K2 alone; K2 z=0 off-walkmesh drop restored)",
        int(kja_playfix57::queue),int(kja_playfix57::zero_z),int(kja_playfix57::cast));
}
void takeover(const kja_ja_block& live_j) {
    playfix57_config();
    crash354::mark(frame,crash354::player_takeover);
 kja_ja_block j=live_j;
 if(kja_duelfx02_pose::transform)kja_duelfx02_pose::transform(polled_equipment.player_id,j.feet_k2,j.body_yaw_k2);
    if(!party02_writes_allowed())return; // all server/client/Gob/camera writes
    if(!kja_forcepwr13::pushdist_transport(polled_equipment.player_id,j.feet_k2,(j.flags&KJA_JA_ON_GROUND)!=0,j.body_yaw_k2))return;
    if(handoff.enabled){if(!handoff.managed)return;handoff.last_feet=j.feet_k2;handoff.last_ground=(j.flags&KJA_JA_ON_GROUND)!=0;handoff.last_at=GetTickCount64();}
    uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);if(!app)return;
    void* server=*reinterpret_cast<void**>(app+8);if(!server)return;
    using Id=uint32_t(__thiscall*)(void*);using Creature=uintptr_t(__thiscall*)(void*,uint32_t);using Client=uintptr_t(__thiscall*)(void*);
    uint32_t id=reinterpret_cast<Id>(0x51c8f0)(server);if(id==0x7f000000)return;
    uintptr_t creature=reinterpret_cast<Creature>(0x51c100)(server,id);if(!creature)return;
    const auto pc_feet=*reinterpret_cast<const kja_vec3*>(creature+0x94);
    const auto lesson_now=GetTickCount64();
    const auto lesson_motion=kja_hy245::movement(kja_hy245::seat,id,party01_area,lesson_now,
        kja::age_ms(j.qpc,kja::now(),kja::frequency()),double(KJA_STALE_MS),
        j.feet_k2.x-pc_feet.x,j.feet_k2.y-pc_feet.y,j.feet_k2.z-pc_feet.z);
    if(lesson_motion==kja_hy245::Body::staging||lesson_motion==kja_hy245::Body::stale)return;
    if(lesson_motion==kja_hy245::Body::discontinuity){
        if(!kja_hy245::seat.resync){
            log("ENCLAVESPAR245 body sample refused actor=%08x area=%08x native=(%.2f,%.2f,%.2f) peer=(%.2f,%.2f,%.2f)",
                id,party01_area,pc_feet.x,pc_feet.y,pc_feet.z,j.feet_k2.x,j.feet_k2.y,j.feet_k2.z);
            kja_hy245::seat.resync=true;kja_hy245::seat.resync_at=lesson_now;
        }
        return;
    }
    if(sj53.enabled){ // A K2 position far from our own last write is the game's (a script jump): keep it
        if(sj53.pending)return;
        const kja_vec3 sj_k2=*reinterpret_cast<const kja_vec3*>(creature+0x94);const uint64_t sj_t=GetTickCount64();
        if(sj56.hold){ // The issued re-sync is unconfirmed: write nothing until JA stands at the game's position
            const auto sj56_d=[](const kja_vec3& a,const kja_vec3& b){const float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;return std::sqrt(x*x+y*y+z*z);};
            const float ack_m=float(sj56.ack_cm)*.01f,dja=sj56_d(j.feet_k2,sj53.to),djk=sj56_d(j.feet_k2,sj_k2),dk2=sj56_d(sj_k2,sj53.to);
            const char* drop=id!=sj53.id?"player":party01_area!=sj53.area?"area":sj_t-sj56.hold_at>sj56.hold_ms?"timeout":nullptr;
            if(drop){sj56.hold=false;log("SCRIPTJUMP56 resync dropped #%u why=%s ja_dist=%.1f restarts=%u",sj53.count,drop,double(dja),sj56.restarts);}
            else if(std::isfinite(dja)&&std::isfinite(djk)&&(dja<=ack_m||djk<=ack_m)){
                sj56.hold=false;
                log("SCRIPTJUMP56 resync acked #%u after %llu ms restarts=%u ja=(%.2f,%.2f,%.2f)",sj53.count,sj_t-sj56.hold_at,sj56.restarts,
                    double(j.feet_k2.x),double(j.feet_k2.y),double(j.feet_k2.z));
            }else{
                if(std::isfinite(dk2)&&dk2>sj53.min_m){ // a later game jump during the hold: follow the new position
                    sj53.to=sj_k2;sj53.pending=true;sj53.waiting_logged=false;sj53.pending_at=sj_t;++sj53.count;++sj56.restarts;sj56.hold_at=sj_t;
                    log("SCRIPTJUMP56 resync restarted #%u why=jump to=(%.2f,%.2f,%.2f) dist=%.1f",sj53.count,double(sj_k2.x),
                        double(sj_k2.y),double(sj_k2.z),double(dk2));
                }else if(sj_t-sj56.req_at>=sj56.restart_ms){ // JA owns the body again without the TELEPORT (a release cleared need_sync)
                    sj53.pending=true;sj53.waiting_logged=false;sj53.pending_at=sj_t;++sj56.restarts;
                    log("SCRIPTJUMP56 resync restarted #%u why=released ja_dist=%.1f",sj53.count,double(dja));
                }
                return; // keep the game's position
            }
        }
        if(sj53.valid&&sj53.id==id&&sj53.area==party01_area&&sj_t-sj53.at<=sj53.fresh_ms){
            const float sx=sj_k2.x-sj53.feet.x,sy=sj_k2.y-sj53.feet.y,sz=sj_k2.z-sj53.feet.z;
            const float sd=std::sqrt(sx*sx+sy*sy+sz*sz);
            if(std::isfinite(sd)&&sd<=0.05f&&std::fabs(sj_k2.z)>0.01f){ // K2 kept our last write = a point on its walkmesh
                kja_playfix57::good=sj_k2;kja_playfix57::good_id=id;kja_playfix57::good_area=party01_area;kja_playfix57::good_at=sj_t;}
            const float sh61=std::sqrt(sx*sx+sy*sy);
            if(sjz61.enabled&&std::isfinite(sd)&&sd>sj53.min_m&&sh61<0.25f&&std::fabs(sj_k2.z)<0.001f){ // Z=0 at our xy
                ++sjz61.count;if(sjz61.count<=20||sjz61.count%50==0)log("SCRIPTJUMP61 v001 ignore z0 id=%08x at=(%.2f,%.2f) from_z=%.2f dist=%.1f #%u",
                    id,double(sj_k2.x),double(sj_k2.y),double(sj53.feet.z),double(sd),sjz61.count);
            }else if(std::isfinite(sd)&&sd>sj53.min_m){
                sj53.valid=false;
                if(sj_t-sj53.last_resync>=sj53.cooldown_ms){
                    sj53.pending=true;sj53.waiting_logged=false;sj53.pending_at=sj_t;sj53.to=sj_k2;++sj53.count;
                    // K2 put him at z=0.00, 101 m under the floor, and this re-sync sent JA there too). A K2 move to exactly z=0 from more
                    // than 2 m up and under 1 m sideways is an off-walkmesh drop, not a script jump: both sides go back to the last point
                    // K2 accepted (<= 2 s old). Off switch: [kja] playfix57_zero_z=0 in kja_bridge.ini.

                    if(kja_playfix57::zero_z&&std::fabs(sj_k2.z)<0.01f&&sj53.feet.z-sj_k2.z>2.f&&std::sqrt(sx*sx+sy*sy)<1.f&&
                       kja_playfix57::good_id==id&&kja_playfix57::good_area==party01_area&&sj_t-kja_playfix57::good_at<=2000){
                        sj53.to=kja_playfix57::good;*reinterpret_cast<kja_vec3*>(creature+0x94)=sj53.to;xorder_update(creature,id);
                        ++kja_playfix57::zero_z_refused;
                        log("PLAYFIX57 zero_z refused id=%08x from=(%.2f,%.2f,%.2f) k2=(%.2f,%.2f,%.2f) restored=(%.2f,%.2f,%.2f) n=%u",id,
                            double(sj53.feet.x),double(sj53.feet.y),double(sj53.feet.z),double(sj_k2.x),double(sj_k2.y),double(sj_k2.z),
                            double(sj53.to.x),double(sj53.to.y),double(sj53.to.z),kja_playfix57::zero_z_refused);
                    }
                    log("SCRIPTJUMP53 game moved the player id=%08x area=%08x from=(%.2f,%.2f,%.2f) to=(%.2f,%.2f,%.2f) dist=%.1f #%u",
                        id,party01_area,double(sj53.feet.x),double(sj53.feet.y),double(sj53.feet.z),
                        double(sj_k2.x),double(sj_k2.y),double(sj_k2.z),double(sd),sj53.count);
                    return; // keep K2's new position; never write JA's old feet over it
                }
                log("SCRIPTJUMP53 skip why=cooldown dist=%.1f",double(sd));
            }
        }
    }
    if(kja_appear::active()&&!appear01_player(creature,kja_enemy_native::gob_of(kja_enemy_native::client_creature(creature))))return;
    const kja_vec3 k2_facing=*reinterpret_cast<kja_vec3*>(creature+0xa0);
    flourish_ja_yaw=j.body_yaw_k2;flourish_k2_yaw=std::atan2(k2_facing.y,k2_facing.x);
    // K2's own
    // keyboard order is UpdateSubareasOnMoveTo(old, new, click=0) THEN the position write (0x00775AA0). Same call, same
    // flags, from the committed server position to JA's feet, before the raw +0x94 write below.
    if(!console01_noclip_active())trig01_player(creature,id,j.feet_k2); // Flying through a module trigger must not travel/save
    {const float old_x=*reinterpret_cast<float*>(creature+0x94);*reinterpret_cast<kja_vec3*>(creature+0x94)=j.feet_k2;
     if(old_x!=j.feet_k2.x)xorder_update(creature,id);} // Keep the area X order valid
    if(!(kja_enemy::runtime.player_effects.mask&kja_forcepwr13_wire::Whirl))*reinterpret_cast<kja_vec3*>(creature+0xa0)=kja_vec3{std::cos(j.body_yaw_k2),std::sin(j.body_yaw_k2),0.f};
    void* client=*reinterpret_cast<void**>(app+4);
    uintptr_t cc=client?reinterpret_cast<Client>(0x73f450)(client):0;
    if(cc&&cc!=gob_cc){gob_searched=false;gob_retry_at=0;}
    sj53.valid=true;sj53.id=id;sj53.area=party01_area;sj53.feet=j.feet_k2;sj53.at=GetTickCount64(); // Our own write
    b2z_live(id,creature,j); // JA's last (grounded) feet of this creature + its K2-valid anchor, as written to +0x94 above
    // Discover against K2's own client position before publishing JA's newer/older feet.
    // A missed discovery is retried, so one moving handback cannot latch a bodyless camera.
    if(cc&&!gob_searched&&GetTickCount64()>=gob_retry_at)discover_gob(cc,k2_facing);
    if(cc&&!(kja_enemy::runtime.player_effects.mask&kja_forcepwr13_wire::Whirl))*reinterpret_cast<kja_vec3*>(cc+0x24)=j.feet_k2;
    if(uintptr_t g=cc?gob_from(cc):0;g&&!(kja_enemy::runtime.player_effects.mask&kja_forcepwr13_wire::Whirl)) {
        *reinterpret_cast<kja_vec3*>(g+0xa4)=j.feet_k2;
        const float a=((flourish_direct.active?kja_flourish::flourish_gob_yaw(j.body_yaw_k2):kja_rageanim::gob_yaw(j.body_yaw_k2,gob_yaw_offset)))*.5f;float* q=reinterpret_cast<float*>(g+0xb0);
        q[0]=std::cos(a);q[1]=0.f;q[2]=0.f;q[3]=std::sin(a);
        saberthrow02::attach(g);
    }
    written_feet=j.feet_k2;wrote_player=true;
    if(uintptr_t g=cc?gob_from(cc):0; g && crash354_player::adopt(id,creature,g)){
        *reinterpret_cast<volatile uint8_t*>(g+0x12)=1;
        if(frame-cull_scan_frame>=30||cull_count==0){cull_scan_frame=frame;cull_refresh(g,true);}
        root_gob=g;cal_gob=g;root_feet=j.feet_k2;const float a=((flourish_direct.active?kja_flourish::flourish_gob_yaw(j.body_yaw_k2):kja_rageanim::gob_yaw(j.body_yaw_k2,gob_yaw_offset)))*.5f;root_q[0]=std::cos(a);root_q[1]=0.f;root_q[2]=0.f;root_q[3]=std::sin(a);root_frame=frame;
        cull_hook_frame=frame;}
    // Final render path alone commits 3P view + culling pose; takeover only owns the body.
    if(cam03b::stability_on && (j.flags&KJA_JA_THIRD_PERSON))return;
    float q[4];camera_quat(j,q);
    ++camera_override_version;*reinterpret_cast<kja_vec3*>(0xa32a58)=j.cam_pos_k2;
    memcpy(reinterpret_cast<void*>(0xa32a70),q,sizeof(q));
    MemoryBarrier();*reinterpret_cast<volatile uint32_t*>(0xa32a54)=1;override_on=true;
}
}
namespace {
// APPEAR01 player/PLAYDROID body check: frame-local reads, value-only history.
bool appear01_player(uintptr_t creature,uintptr_t gob){
    if(!kja_appear::active())return true;
    const auto r=kja_appear::resolve(creature,gob,true);
    static std::string last;
    if(r.stamp!=last){last=r.stamp;kja_appear::diagnostic(r);fpsuper01_off();pose_stream.cache.map=nullptr;pose_stream.solved_frame=0xffffffffu;}
    if(!r.ok()||!r.map){pose_stream.ready=false;pose_stream.state=r.ok()?"appearance_transform":"appearance_policy_refusal";}
    return r.ok();
}
}
// Exact stolen-byte site is before Camera::Render. EBP is the retail frame, passed by KPM.
static void KjaBeforeRenderBody(uintptr_t bp);
// PERF106 PERF01: timing wrapper; FP/SSE state is saved around the breadcrumb code (the detour keeps integer registers only).
extern "C" void __cdecl KjaBeforeRender(uintptr_t bp) {
    crash354::ReturnToRetail exit_stage(frame);
    crash354::mark(frame,crash354::render);
    if (scene352_input_hold()) return;
    const bool on_game_thread=GetCurrentThreadId()==game_thread;
    const bool measure=on_game_thread && packstall241::cycle.phase==packstall241::native_gap;
    const bool legacy=on_game_thread && kja_perf106::perf01::on;
    if(!measure && !legacy){KjaBeforeRenderBody(bp);return;}
    alignas(16) unsigned char saved_fp[512];
    _fxsave(saved_fp);
    const auto legacy_start=legacy ? kja_perf106::perf01::hook_begin() : 0;
    if(measure)packstall241::boundary(packstall241::pre_render);
    _fxrstor(saved_fp);
    KjaBeforeRenderBody(bp);
    _fxsave(saved_fp);
    if(measure)packstall241::boundary(packstall241::native_gap);
    if(legacy)kja_perf106::perf01::hook_end(kja_perf106::perf01::cur.render,legacy_start);
    _fxrstor(saved_fp);
}
// K2's own pose is sampled before every writer, and one final third-person pose is committed
// after all of them (camera_stability_CAMSTAB13N_v001.inl). The body below is the unchanged pre-render camera/body pass.
static void KjaBeforeRenderBodyCS13N(uintptr_t bp);
static void KjaBeforeRenderBody(uintptr_t bp) {mdcam13s1_before(bp);camstab13n_pre(bp);KjaBeforeRenderBodyCS13N(bp);if(initialized&&!failed&&GetCurrentThreadId()==game_thread&&kja_pose::field<uintptr_t>(bp,4)==0x7a24ca)dlgpose13s_render();camstab13n_post(bp);mdcam13s1_after(bp);
    headguard355();
    if(GetCurrentThreadId()==game_thread&&camstab13n::post_frame==frame)castcontrol241_trace(true);
}
static void KjaBeforeRenderBodyCS13N(uintptr_t bp) {
    if(!initialized||failed||GetCurrentThreadId()!=game_thread)return;
    dlgpose13s_poll(); // fresh native state before camera early returns or cached pose writes
    __try {
        // Re-sample BEFORE all return-address/camera checks: a server script
        // may have started since the post-render frame hook.
        if(scripted_barrier()){if(!scene_safe_guard.decision.allows()&&scene_safe_guard.decision.cause!=kja_scene_safe::Cause::disabled)return;if(!cam03_interaction_scripted_render(bp)&&!fpv08_scripted_render(bp))fpv03_pause_render(bp);return;} // retain ordinary 3P interactions; native scenes keep their cameras
        if(*reinterpret_cast<uintptr_t*>(bp+4)!=0x7a24ca) {++pre_render_other;return;}
        ++pre_render_hits;
        if(pre_render_frame==frame+1)return;
        pre_render_frame=frame+1;
        uintptr_t mod=*reinterpret_cast<uintptr_t*>(bp-0x24);
        uintptr_t camera=mod?*reinterpret_cast<uintptr_t*>(mod+0x40):0;
        if(!camera||*reinterpret_cast<uintptr_t*>(camera)!=0x98c45c)return;
        camera_observed=*reinterpret_cast<kja_vec3*>(camera+0xa8);
        camera_fov=*reinterpret_cast<float*>(camera+0x204);
        camera_valid=kja::finite(camera_observed)&&std::isfinite(camera_fov);
        memcpy(camera_q,reinterpret_cast<void*>(camera+0xb4),sizeof(camera_q));
        cam03_begin_frame(mod,camera); // Area style, hook, K2's own pose -> CAM03 K2 block (before any write)
        // Owned NPC transforms (server/client/Gob), always-draw, pose pairing (Rule R inside).
        crash354::mark(frame,crash354::npc_render);
    __try{kja_enemy::runtime.render(frame,*reinterpret_cast<uintptr_t*>(camera+0x98),kja::now());}
        __except(EXCEPTION_EXECUTE_HANDLER){log("ENEMY01 render hook fault");}
        if(cam03_interaction_render(mod,camera))return; // ordinary 3P interaction / return continuity
        if(fpv08_live_render(mod,camera))return; // FP kept while K2 owns without a script block (lease, return window)
        // CAM01 publishes telemetry after the final pose/FOV write below.
        // Keep drawing the player at JA's pose while kja is on but momentarily inactive (focus/GUI), so the model never
        // drops to K2's snapped position; the camera is released in that case so menus look normal.
        if(classic_gameplay&&output.player_owner==KJA_OWNER_K2&&shared) {
            kja_ja_block j{};
            if(kja::read(shared->ja,j)&&kja::age_ms(j.qpc,kja::now(),kja::frequency())<=KJA_STALE_MS&&kja::valid_pose(j)) {
                if(cam03_frame(mod,camera,j,Cam03Mode::classic))return; // Classic shows the same K2-match camera
                if(cam03b::stability_on && cam03_ja_refused(j)){release_camera();return;}
                float q[4];camera_quat(j,q);++camera_override_version;*reinterpret_cast<kja_vec3*>(0xa32a58)=j.cam_pos_k2;
                memcpy(reinterpret_cast<void*>(0xa32a70),q,sizeof(q));
                *reinterpret_cast<kja_vec3*>(camera+0xa8)=j.cam_pos_k2;memcpy(reinterpret_cast<void*>(camera+0xb4),q,sizeof(q));
                MemoryBarrier();*reinterpret_cast<volatile uint32_t*>(0xa32a54)=1;override_on=true;return;
            }
        }
        if(!party02_writes_allowed()){release_camera();return;}
        // INT04 C: during an interaction lease K2 animates the body (approach, native use animation) while JA follows it, and
        // JA keeps the camera: its live view of the followed body through the same CAM01 path as the live frame (3P chase or
        // FP eye with the FPV01 body hide; first_person_bridge_FPV01_v004.inl keeps FP through a lease), the engine override
        // as takeover writes it, but NO takeover: the body stays K2-animated. Any CAM01 refusal = K2 camera, as live.
        // predicate), else the K2 camera. D6: fpv03_remember as the live path, so a FP pause in a lease holds a fresh camera.

        if(native_enabled&&shared&&control.lease_now()&&control.combat_mode==KJA_COMBAT_ACTION&&output.player_owner==KJA_OWNER_K2){
            kja_ja_block j{};
            if(fpc_lease_read(j)){
                if(!fpv01_lease_follows(j)){release_camera();return;}
                if(cam03_frame(mod,camera,j,Cam03Mode::lease)){fpv03_remember(mod,camera,j);++int04_lease_draws;publish_testcam(camera);return;} // CAM03 on the leased body
                if(cam03_ja_refused(j)){release_camera();return;} // JA kept a refused CAM01 camera for CAM03; never render it
                float q[4];camera_quat(j,q);++camera_override_version;*reinterpret_cast<kja_vec3*>(0xa32a58)=j.cam_pos_k2;
                memcpy(reinterpret_cast<void*>(0xa32a70),q,sizeof(q));
                MemoryBarrier();*reinterpret_cast<volatile uint32_t*>(0xa32a54)=1;override_on=true;
                if(!camera_begin_CAM01(mod,camera,j)){release_camera();return;}
                fpv03_remember(mod,camera,j);
                ++int04_lease_draws;publish_testcam(camera);return;
            }
        }
        const bool hold=native_enabled&&shared&&!control.active&&control.requested&&control.synced&&!host.gui&&!control.script_hold&&!control.resume_wait&&output.player_owner==KJA_OWNER_JA;
        if(native_enabled&&(control.active||hold)&&shared&&(!kja_dlgpose13s::enabled||!kja_dlgpose13s::native_control)) {
            kja_ja_block j{};
            const bool have=cam03_read_view(j);
            const bool usable=handoff.enabled&&handoff.managed
                ?handoff.render_sample(have,j,kja::now(),kja::frequency())
                :have&&kja::age_ms(j.qpc,kja::now(),kja::frequency())<=(hold?(host.paused?1e9:5000.0):double(KJA_STALE_MS))&&kja::valid_pose(j);
            if(usable) {
                // A coherent pair drives both transform and body; rejected v2
                // During a
                // native throw K2's own throw/catch animation owns the body and the body faces the target K2 throws at.

                const bool throw_window=!hold&&kja_throw::yielding(),throw_yield=throw_window&&!throw_move;
                pose_stream.native_throw=throw_window&&throw_move&&throw_upper13k&&kja_throw::original; // Force casts keep the JA body; Native throws too
                // Validate, never re-submit after native Animate.
                // The priority run survives ordinary base-channel updates.
                if(flourish_direct.active){
                    if(hold||throw_window||!control.active||host.paused||control.combat_mode!=KJA_COMBAT_ACTION){
                        // FLOURISH04 change 7, the takeover guard's abort leaves a "by abort" line.
                        flourish_abort(hold?"hold":throw_window?"native throw":!control.active?"Live inactive":host.paused?"paused":"combat mode not Action");
                    }else{
                        const int r=kja_flourish::maintain_direct(flourish_direct,double(kja::now())/double(kja::frequency()),polled_equipment.revision);
                        if(r<0){log("flourish: direct lease invalid; retain JA pose");kja_flourish::reset(flourish);flourish_stop_direct();}
                    }
                }
                const float fw_flourish=kja_flourish::weight(flourish,flourish_cfg,double(kja::now())/double(kja::frequency()));
                // JA share while K2's native forcerage owns the WHOLE body (1 = no rage); it overrides an upper-body flourish.
                const float rage_w=(std::min)(kja_rageanim::weight(),md13s1_emote_weight());const bool fl_upper=flourish.upper&&rage_w>=1.f;
                const float fw=rage_w<1.f?(flourish.upper?rage_w:(std::min)(fw_flourish,rage_w)):fw_flourish;
                pose_stream.flourish_upper=fl_upper?1.f-fw:0.f;pose_stream.cast_upper=0.f;
                pose_stream.wk_equip={(polled_equipment.flags&KJA_EQUIP_VALID)!=0,polled_equipment.right.weapon_class,polled_equipment.left.weapon_class};
                if(!hold&&!throw_yield){pose_stream.blend=fl_upper?1.f:fw;pose_stream.prepare(shared,j);if(fw<=0.f&&!fl_upper)pose_stream.ready=false;}
                else{pose_stream.blend=1.f;pose_stream.flourish_upper=0.f;pose_stream.ready=false;}
                if(kja_enemy::runtime.player_effects.mask&kja_forcepwr13_wire::Whirl){pose_stream.cache.restore();pose_stream.ready=false;}
                {kja_ja_block body=j;if(throw_yield)body.body_yaw_k2=kja_throw::rt.face_yaw;takeover(body);}
                pose_stream.arm(*reinterpret_cast<uintptr_t*>(camera+0x98),gob_from(gob_cc),frame);
                if(!kja_cam::owns(control.active,control.combat_mode==KJA_COMBAT_ACTION,output.player_owner==KJA_OWNER_JA,kja_script_blocked(&output))){
                    // (FIX_PLAN F2.2): a first-person pause (raw mask, incl. Mask 2) keeps the frozen FP
                    // camera after takeover, so the arms keep the JA pose; no release_camera, no FPV01 handoff.
                    if(hold&&fpv04_hold_render(mod,camera))return;
                    if(hold&&cam03_pause_frame(mod,camera,j)){publish_testcam(camera);return;} // A 3P pause holds the last pose
                    if(cam03_exit_frame(mod,camera,kja_script_blocked(&output)?nullptr:"not_owner")){publish_testcam(camera);return;} // 250 ms exit blend to K2's pose (scripted: cut)
                    release_camera();publish_testcam(camera);return;}
                // Camera::Render builds the six cull
                // planes from the camera object's own pose (cam+0xA8 pos, cam+0xB4 quat; 0x0047FF74..0x0048033B) and the
                // cell walk starts at cam+0xA8; only the view matrix honours the 0x00A32A54 override. Objects outside
                // K2's floored chase camera were culled out of JA's view. Give the camera object the same pose.
                if(cam03_frame(mod,camera,j,Cam03Mode::live)){compfollow_render_camera(camera,j);fpv03_remember(mod,camera,j);publish_testcam(camera);return;}
                if(cam03_ja_refused(j)){release_camera();fpv03_pause.clear();return;}
                if(!camera_begin_CAM01(mod,camera,j)){release_camera();fpv03_pause.clear();return;}
                compfollow_render_camera(camera,j);
                fpv03_remember(mod,camera,j);
                publish_testcam(camera);
                return;
            }
        }
        // too (normally it renders through the scripted_barrier path), as that path does: visuals released, FP camera on.

        if(fpv04_item){release_visuals();if(fpv04_hold_render(mod,camera))return;}
        if(!(host.paused&&fpv03_pause.holding))fpv03_pause.clear(); // Never drop a held FP pause here
        if(cam03_exit_frame(mod,camera,(kja_script_blocked(&output)||control.script_hold)?nullptr:"gameplay")){release_visuals();return;} // 250 ms exit blend (F10 off, Classic, owner change; scripted: cut)
        release_camera();
        release_visuals();
    } __except(EXCEPTION_EXECUTE_HANDLER) {camera_valid=false;release_camera();handoff_off();log("takeover fault; off");}
}
// Attached Gobs get "in view"
// (+0x11) only through "propagateviewvolume" from the body, and the body's sphere test 0x004943B0 runs inside the scene
// cull 0x00499610 against the body's +0xA4/+0xB0, which K2 has re-snapped to the walkmesh by then (the +0x12 always-draw
// flag kept the body itself, not its attachments). Re-apply JA's root transform at the cull entry so the sphere test, the
// propagation and every attachment see the real position.
#include "diagnostic_FLOURISH03_v001.inl"
// Passive observation AFTER ordinary native ApplyControllers has returned.
#include "native_cast_callback_CASTOBS02_v002.inl"

namespace {
#include "barrel_native_FPPOLISH1_v001.inl" // FPPOLISH1 A, existing hook only
}
static void KjaBeforeCullBody();
// PERF106 PERF01: timing wrapper; FP/SSE state is saved around the breadcrumb code (the detour keeps integer registers only).
extern "C" void __cdecl KjaBeforeCull() {
    crash354::ReturnToRetail exit_stage(frame);
    crash354::mark(frame,crash354::cull);
    if (scene352_passive()) return;
    const bool on_game_thread=GetCurrentThreadId()==game_thread;
    const bool measure=on_game_thread && packstall241::cycle.phase==packstall241::native_gap;
    const bool legacy=on_game_thread && kja_perf106::perf01::on;
    if(!measure && !legacy){KjaBeforeCullBody();return;}
    alignas(16) unsigned char saved_fp[512];
    _fxsave(saved_fp);
    const auto legacy_start=legacy ? kja_perf106::perf01::hook_begin() : 0;
    if(measure)packstall241::boundary(packstall241::pre_cull);
    _fxrstor(saved_fp);
    KjaBeforeCullBody();
    _fxsave(saved_fp);
    if(measure)packstall241::boundary(packstall241::native_gap);
    if(legacy)kja_perf106::perf01::hook_end(kja_perf106::perf01::cur.cull,legacy_start);
    _fxrstor(saved_fp);
}
static void KjaBeforeCullBody() {
    if(!initialized||failed||GetCurrentThreadId()!=game_thread)return;
    if(kja_dlgpose13s::enabled)dlgpose13s_poll(); // recheck after native controllers, before any cached cull pose
    if(kja_enemy::runtime.drawing(frame)){ // Re-apply owned NPC roots + pose before the sphere test
        alignas(16) unsigned char npc_fp[512];_fxsave(npc_fp);
        __try{kja_enemy::runtime.cull(frame);}__except(EXCEPTION_EXECUTE_HANDLER){log("ENEMY01 cull hook fault");}
        _fxrstor(npc_fp);
    }
    dlgpose13s_render();
    if(kja_dlgpose13s::enabled&&kja_dlgpose13s::native_control)return;
    if(!party02_writes_allowed())return; // cached root, attachment and pose writers
    if(kja_script_blocked(&output)||output.player_owner!=KJA_OWNER_JA)return;
    if(cull_hook_frame!=frame||!root_gob||root_frame!=frame)return;
    if(!crash354_player::current_draw(root_gob))return;
    cull_hook_frame=0xffffffffu;++cull_hook_hits;
    flourish_bones_FLOURISH03(root_gob,"cull_entry",false);
    __try{if(!(kja_enemy::runtime.player_effects.mask&kja_forcepwr13_wire::Whirl)){*reinterpret_cast<kja_vec3*>(root_gob+0xa4)=root_feet;memcpy(reinterpret_cast<void*>(root_gob+0xb0),root_q,sizeof(root_q));}}
    __except(EXCEPTION_EXECUTE_HANDLER){root_gob=0;return;}
    flourish_bones_FLOURISH03(root_gob,"native",true);
    // K2 re-animates the body between frames,
    // so the head was placed from K2's own pose until the body drew. Write this frame's JA pose first (the body's
    // render hook re-applies the same solve after K2's Animate), then re-place the head from it.
    if(pose_stream.ready){
        pose_stream.blaster_mask={};
        if(!fpvm01_exclusive()&&blaster02_arms.active&&flourish.phase==kja_flourish::idle){
            auto& mask=pose_stream.blaster_mask;mask.weight=blaster02_arms.sample(root_gob,double(kja::now())/double(kja::frequency()));
            mask.firing=blaster02_arms.firing;mask.hand=blaster02_arms.hand;mask.clip=blaster02_arms.clip_serial;
            mask.both=blaster02_arms.longgun_both&&blaster02_arms.both_hands(); // FPPOLISH1 D: long-gun support arm follows fire
            mask.transition=std::clamp(float((double(kja::now())/double(kja::frequency())-blaster02_arms.start)/blaster02_arms.fade),0.f,1.f);
            mask.yaw=std::remainder(pose_stream.paired.view_yaw_k2-pose_stream.paired.body_yaw_k2,float(2*kja_pose::pi));
            mask.pitch=std::clamp(pose_stream.paired.view_pitch_deg,-80.f,80.f)*float(kja_pose::pi/180);
            mask.model_aim=blaster02_arms.model_aim;mask.spine_split=blaster02_arms.spine_split;
        }
        alignas(16) unsigned char fp_state[512];_fxsave(fp_state);
        __try{cast_observer_sample();tpaction01_sample(root_gob);const uint64_t writes_before=pose_stream.writes;saberthrow02::skin(root_gob,control.active&&output.player_owner==KJA_OWNER_JA,root_gob);cast_application_sample(writes_before);cast_observer_log();if(pose_stream.writes>writes_before)dlgpose13s_restored();}
        __except(EXCEPTION_EXECUTE_HANDLER){pose_stream.cache.restore();pose_stream.ready=false;pose_stream.faulted=true;log("pose cull fault; pose disabled");}
        _fxrstor(fp_state);
    }
    saberthrow02::attach(root_gob);
    fp327::timed(fp327::weapon_axes,[]{fpweap02_measure();}); // Hand-local barrel axis once per weapon, against the attachments just updated (no-op when off)
}
void dump_skeleton(uintptr_t g){
    char name[33]{};uintptr_t root=0;
    __try{const uintptr_t model=*reinterpret_cast<uintptr_t*>(g+0x84);root=*reinterpret_cast<uintptr_t*>(g+0x98);
        if(!model||!root)return;memcpy(name,reinterpret_cast<const void*>(model+8),32);}
    __except(EXCEPTION_EXECUTE_HANDLER){return;}
    if(!strcmp(name,skeleton_dumped))return;memcpy(skeleton_dumped,name,sizeof(name));
    wchar_t path[MAX_PATH];swprintf(path,MAX_PATH,L"%ls\\kja_skeleton_%hs.txt",directory,name);
    FILE* f=_wfopen(path,L"w");if(!f)return;
    using GetName=const char*(__thiscall*)(void*);
    struct Item{uintptr_t part;int depth;};Item stack[256];int n=0,count=0;stack[n++]={root,0};
    __try{
        while(n&&count<400){const Item it=stack[--n];const uintptr_t part=it.part;if(!part)continue;++count;
            const uintptr_t table=*reinterpret_cast<uintptr_t*>(part);
            const bool owned=*reinterpret_cast<uintptr_t*>(part+0x40)==g;
            const uintptr_t node=*reinterpret_cast<uintptr_t*>(part+4);const char* raw=node?reinterpret_cast<GetName>(0x44b350)(reinterpret_cast<void*>(node)):nullptr;
            char nb[65]{};if(raw)strncpy_s(nb,raw,64);
            const uint32_t kids=*reinterpret_cast<uint32_t*>(part+0x34);const uintptr_t arr=*reinterpret_cast<uintptr_t*>(part+0x30);
            fprintf(f,"%*s%s owned=%d kids=%u vt=%p\n",it.depth*2,"",nb,int(owned),kids,reinterpret_cast<void*>(table));
            if(!owned||kids>128||!arr)continue;
            for(int i=int(kids)-1;i>=0&&n<256;--i)stack[n++]={*reinterpret_cast<uintptr_t*>(arr+i*4),it.depth+1};
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){fprintf(f,"(fault while walking)\n");}
    fclose(f);log("skeleton: wrote kja_skeleton_%s.txt (%d parts)",name,count);
}
// One log line per attached child the first time a body is taken over (which Gob is the head / a weapon).
// Draw 0x004A9EA0 = slot 25, recorder 0x004E01A0 = slot 26) does not
// draw from its live transform. The recorder pushes the Part's world pos/quat (vtbl+0xC = 0x00457510, composed from
// Part locals +8/+0x14 and the owning Gob) into a 20-entry ring during K2's update: positions at +0xFC (12 bytes each).
// quaternions WXYZ at +0x228 (16 bytes each), ages at +0x98, head short +0x3B8, tail +0x3BA, count +0x3BC. The draw
// uses the newest entry (head-1) for the blade and the older ones for the swing trail. Those were recorded from K2's
// own animated hand, so the lit blade stood in K2's ready pose while the hilt followed the JA hand. Right before the
// saber Gob's Parts draw (after UpdateDependentPosition), rewrite the newest entry from the posed transform.
// Ring diagnostics are keyed by Gob/model in kja_blade13k::ring_changes.
// K2 can record more than one ring entry between two of our fixes (several update ticks per rendered frame.
// or a draw where the fix did not run). Each leftover entry kept K2's own ready-stance transform and the swing trail
// stretched to it. Remember, per lightsaber Part, the head and transform of the
// last fix and rewrite every entry recorded since, interpolated between that transform and the current one.
struct SaberRing{uintptr_t part;short head,count;float pos[3],q[4];uint32_t frame;};
SaberRing saber_rings[24]{};
static void saber_write(uintptr_t part,int idx,const float* p,const float* q){
    memcpy(reinterpret_cast<void*>(part+0xfc+idx*12),p,12);memcpy(reinterpret_cast<void*>(part+0x228+idx*16),q,16);
}
static int saber_fix_tree(uintptr_t gob,uintptr_t part,int depth){
    if(!part||depth>32||*reinterpret_cast<uintptr_t*>(part+0x40)!=gob)return 0;
    int fixed=0;
    if(*reinterpret_cast<uintptr_t*>(part)==0x98af4c){
        const short head=*reinterpret_cast<short*>(part+0x3b8),count=*reinterpret_cast<short*>(part+0x3bc);
        if(count>0&&head>=0&&head<20){
            float pos[3]{},q[4]{1.f,0.f,0.f,0.f};
            using World=void(__thiscall*)(uintptr_t,float*,float*);
            reinterpret_cast<World>(*reinterpret_cast<uintptr_t*>(*reinterpret_cast<uintptr_t*>(part)+0xc))(part,pos,q);
            if(std::isfinite(pos[0])&&std::isfinite(pos[1])&&std::isfinite(pos[2])&&std::isfinite(q[0])){
                SaberRing* slot=nullptr;SaberRing* oldest=&saber_rings[0];
                for(auto& r:saber_rings){if(r.part==part){slot=&r;break;}if(r.frame<oldest->frame)oldest=&r;}
                const int newest=(head+19)%20;
                int pushed=0;
                if(slot&&frame-slot->frame<=30)pushed=(head-slot->head+20)%20;
                if(slot&&pushed>0&&pushed<=count){
                    float qa[4];memcpy(qa,slot->q,16);
                    const float dot=qa[0]*q[0]+qa[1]*q[1]+qa[2]*q[2]+qa[3]*q[3];if(dot<0)for(float& c:qa)c=-c;
                    for(int i=1;i<=pushed;++i){const float t=float(i)/float(pushed);float pi[3],qi[4];
                        for(int c=0;c<3;++c)pi[c]=slot->pos[c]+(pos[c]-slot->pos[c])*t;
                        float len=0;for(int c=0;c<4;++c){qi[c]=qa[c]+(q[c]-qa[c])*t;len+=qi[c]*qi[c];}
                        len=std::sqrt(len);if(len>1e-6f)for(float& c:qi)c/=len;
                        saber_write(part,(slot->head+i-1)%20,pi,qi);}
                } else saber_write(part,newest,pos,q);
                if(count==20)saber_write(part,head,pos,q);
                if(!slot){slot=oldest;slot->part=part;}
                slot->head=head;slot->count=count;memcpy(slot->pos,pos,12);memcpy(slot->q,q,16);slot->frame=frame;
                ++fixed;
            }
        }
    }
    const uint32_t kids=*reinterpret_cast<uint32_t*>(part+0x34);const uintptr_t arr=*reinterpret_cast<uintptr_t*>(part+0x30);
    if(kids<=128&&arr)for(uint32_t i=0;i<kids;++i)fixed+=saber_fix_tree(gob,*reinterpret_cast<uintptr_t*>(arr+i*4),depth+1);
    return fixed;
}
bool blade13k_player_part(uintptr_t part){
    if(!initialized||failed||GetCurrentThreadId()!=game_thread||!party02_writes_allowed())return false;
    if(kja_script_blocked(&output)||output.player_owner!=KJA_OWNER_JA||saber_owned_state!=1)return false;
    if(!root_gob||root_frame!=frame||!part)return false;
    const uintptr_t gob=*reinterpret_cast<uintptr_t*>(part+0x40);
    return gob&&gob!=root_gob&&cull_has(gob); // only this player's current owned attachment set, never NPCs/GUI
}
void saber_ring_fix(uintptr_t gob){
    int fixed=0;uintptr_t model=0;
    __try{model=*reinterpret_cast<uintptr_t*>(gob+0x84);fixed=saber_fix_tree(gob,*reinterpret_cast<uintptr_t*>(gob+0x98),0);}
    __except(EXCEPTION_EXECUTE_HANDLER){fixed=-2;}
    if(kja_blade13k::ring_changes.changed(gob,model,fixed,frame))
        log("saber: ring fix on gob %p, %d lightsaber parts",reinterpret_cast<void*>(gob),fixed);
}
uintptr_t attach_logged_body=0;
void log_attachments(uintptr_t body){
    static int logged_n=-1;
    uintptr_t kids[24]{};const int n=collect_attachments(body,kids,0,24,0);
    if(body==attach_logged_body&&n==logged_n)return;attach_logged_body=body;logged_n=n; // Re-log on (un)equip
    log("attach: body %p has %d attached gobs",reinterpret_cast<void*>(body),n);
    for(int i=0;i<n;++i){char nm[33]{};float z=0.f;uint8_t f11=0,f12=0;
        __try{const uintptr_t m=*reinterpret_cast<uintptr_t*>(kids[i]+0x84);if(m)memcpy(nm,reinterpret_cast<const void*>(m+8),32);
            z=*reinterpret_cast<float*>(kids[i]+0xac);f11=*reinterpret_cast<uint8_t*>(kids[i]+0x11);f12=*reinterpret_cast<uint8_t*>(kids[i]+0x12);}
        __except(EXCEPTION_EXECUTE_HANDLER){}
        log("attach: [%d] gob %p model=%s z=%.2f f11=%u f12=%u",i,reinterpret_cast<void*>(kids[i]),nm,double(z),unsigned(f11),unsigned(f12));}
    // parent with ctx = behaviour; behaviour +0x10 child Gob, +0x14 parent Gob, +0x18 attach point (vtbl+0xC writes the
    // child's +0xA4/+0xB0). Name each attach point (as a Part: +4 Node -> GetName).

    uintptr_t parents[25]{body};for(int i=0;i<n&&i<24;++i)parents[i+1]=kids[i];
    using GetName=const char*(__thiscall*)(void*);
    auto model_name=[](uintptr_t g,char* out){__try{const uintptr_t m=*reinterpret_cast<uintptr_t*>(g+0x84);if(m)memcpy(out,reinterpret_cast<const void*>(m+8),32);}__except(EXCEPTION_EXECUTE_HANDLER){}};
    for(int pi=0;pi<=n&&pi<25;++pi){const uintptr_t g=parents[pi];
        __try{const uintptr_t entries=*reinterpret_cast<uintptr_t*>(g+0x1bc);const int count=*reinterpret_cast<int*>(g+0x1c0);
            if(!entries||count<0||count>512)continue;
            for(int i=0;i<count;++i){const uintptr_t e=*reinterpret_cast<uintptr_t*>(entries+i*4);
                if(!e||*reinterpret_cast<uintptr_t*>(e+0x20)!=0x5045e0)continue;
                const uintptr_t beh=*reinterpret_cast<uintptr_t*>(e+0x24);if(!beh)continue;
                const uintptr_t child=*reinterpret_cast<uintptr_t*>(beh+0x10),parent=*reinterpret_cast<uintptr_t*>(beh+0x14),ap=*reinterpret_cast<uintptr_t*>(beh+0x18);
                char pn[33]{},cn[33]{},an[65]{};model_name(parent,pn);model_name(child,cn);
                uintptr_t apvt=0;__try{apvt=*reinterpret_cast<uintptr_t*>(ap);const uintptr_t node=*reinterpret_cast<uintptr_t*>(ap+4);
                    if(node){const char* raw=reinterpret_cast<GetName>(0x44b350)(reinterpret_cast<void*>(node));if(raw)strncpy_s(an,raw,64);}}
                __except(EXCEPTION_EXECUTE_HANDLER){}
                double rx=0,ry=0,rz=0,mz=0;int owner=0;
                __try{const uintptr_t root=*reinterpret_cast<uintptr_t*>(parent+0x98);const uintptr_t rh=root?find_part(root,"rhand",0):0;
                    owner=*reinterpret_cast<uintptr_t*>(ap+0x40)==parent;
                    if(rh&&owner){const auto am=part_model(ap);const auto rel=kja_pose::mul(kja_pose::inverse(part_model(rh)),am);rx=rel.p.x;ry=rel.p.y;rz=rel.p.z;mz=am.p.z;}}
                __except(EXCEPTION_EXECUTE_HANDLER){}
                log("attachpt: parent=%s child=%s beh=%p ap=%p vt=%p node=%s owned=%d model_z=%.2f rel_rhand=(%.2f,%.2f,%.2f)",pn,cn,reinterpret_cast<void*>(beh),reinterpret_cast<void*>(ap),reinterpret_cast<void*>(apvt),an,owner,mz,rx,ry,rz);}
        }__except(EXCEPTION_EXECUTE_HANDLER){}}
}
// Common player pose/dependent transaction. Early attachments use
// the same cached solve and native-layer validation as the root draw, without
// repeating FP visibility, dismemberment, NPC, flourish or cast diagnostics.
// HEADSYNC01 measured the head's socket 2-35 cm away from the JA pose
// when the head is drawn: the head Gob was placed from the game's own animation, and UpdateDependentPosition after the re-pose did not
// move it. Each draw of a Gob attached at the player's headhook takes body world x posed headhook (the attach copies that socket's world
// transform exactly); its own attachments (hair, masks) follow through the head's UpdateDependentPosition.
// A Gob attached at the player's headhook, found from the body's own
// attach behaviours (CAurBehaviorAttach 0x5045e0: +0x10 child, +0x14 parent Gob, +0x18 socket Part).
static uintptr_t headsync40_head=0;static uint32_t headsync40_drawn=0xffffffffu,headsync40_fixed=0xffffffffu,headsync40_frame=0;
static unsigned headsync40_draws=0,headsync40_missed=0,headsync40_logs=0;static const char* headsync40_why="-";
static bool headsync40_is_head(uintptr_t child){
    __try{
        const int head=pose_stream.cache.head;
        if(head<0||!root_gob||!child||child==root_gob||!pose_stream.cache.map||head>=pose_stream.cache.map->count)return false;
        const uintptr_t socket=pose_stream.cache.h[head].part;if(!socket)return false;
        const uintptr_t entries=*reinterpret_cast<uintptr_t*>(root_gob+0x1bc);const int count=*reinterpret_cast<int*>(root_gob+0x1c0);
        if(!entries||count<0||count>512)return false;
        for(int i=0;i<count;++i){const uintptr_t e=*reinterpret_cast<uintptr_t*>(entries+i*4);
            if(!e||*reinterpret_cast<uintptr_t*>(e+0x20)!=0x5045e0)continue;
            const uintptr_t b=*reinterpret_cast<uintptr_t*>(e+0x24);
            if(b&&*reinterpret_cast<uintptr_t*>(b+0x14)==root_gob&&*reinterpret_cast<uintptr_t*>(b+0x18)==socket&&*reinterpret_cast<uintptr_t*>(b+0x10)==child)return true;}
    }__except(EXCEPTION_EXECUTE_HANDLER){}
    return false;
}
// Called at the top of every player-side draw: closes the previous head draw (corrected or not) and opens a new one.
static void headsync40_open(uintptr_t gob,const char* why){
    if(headsync40_drawn!=0xffffffffu&&headsync40_drawn!=frame){
        ++headsync40_draws;
        if(headsync40_fixed!=headsync40_drawn){++headsync40_missed;
            if(headsync40_logs<200&&uint32_t(frame-headsync40_frame)>=10){headsync40_frame=frame;++headsync40_logs;
                log("HEADSYNC40 uncorrected head draw frame=%u why=%s root_frame=%u",headsync40_drawn,headsync40_why,root_frame);}}
        headsync40_drawn=0xffffffffu;
        if(headsync40_draws>=300){log("HEADSYNC40 summary draws=%u uncorrected=%u",headsync40_draws,headsync40_missed);headsync40_draws=headsync40_missed=0;}
    }
    if(gob&&why){headsync40_head=gob;headsync40_drawn=frame;headsync40_why=why;}
}
static uint32_t headsync364_fixed=0,headsync364_frame=0;static float headsync364_worst=0,headsync364_last=0;
static void headsync364(uintptr_t child){
    const int head=pose_stream.cache.head;
    if(head<0||!root_gob||!child||child==root_gob||!pose_stream.cache.map||head>=pose_stream.cache.map->count)return;
    const uintptr_t socket=pose_stream.cache.h[head].part;if(!socket)return;
    const uintptr_t entries=*reinterpret_cast<uintptr_t*>(root_gob+0x1bc);const int count=*reinterpret_cast<int*>(root_gob+0x1c0);
    if(!entries||count<0||count>512)return;
    bool attached=false;
    for(int i=0;i<count&&!attached;++i){const uintptr_t e=*reinterpret_cast<uintptr_t*>(entries+i*4);
        if(!e||*reinterpret_cast<uintptr_t*>(e+0x20)!=0x5045e0)continue;
        const uintptr_t b=*reinterpret_cast<uintptr_t*>(e+0x24);
        attached=b&&*reinterpret_cast<uintptr_t*>(b+0x14)==root_gob&&*reinterpret_cast<uintptr_t*>(b+0x18)==socket&&*reinterpret_cast<uintptr_t*>(b+0x10)==child;}
    if(!attached)return;
    kja_pose::T hook{};if(!pose_stream.live_model(head,hook))return;
    float q[4];kja_vec3 p{};std::memcpy(q,reinterpret_cast<const void*>(root_gob+0xb0),sizeof q);std::memcpy(&p,reinterpret_cast<const void*>(root_gob+0xa4),sizeof p);
    double n=0;for(float v:q)n+=double(v)*v;if(!std::isfinite(n)||std::abs(n-1)>.02)return;
    kja_pose::T body=kja_pose::quaternion(q[1],q[2],q[3],q[0]);body.p={p.x,p.y,p.z};
    const kja_pose::T w=kja_pose::mul(body,hook);if(!kja_pose::finite(w.p))return;
    float wq[4];kja_pose::to_quat(w,wq);
    kja_vec3 cur{};std::memcpy(&cur,reinterpret_cast<const void*>(child+0xa4),sizeof cur);
    const float dx=cur.x-float(w.p.x),dy=cur.y-float(w.p.y),dz=cur.z-float(w.p.z);const float miss=std::sqrt(dx*dx+dy*dy+dz*dz);
    const kja_vec3 np{float(w.p.x),float(w.p.y),float(w.p.z)};const float nq[4]{wq[3],wq[0],wq[1],wq[2]};
    *reinterpret_cast<kja_vec3*>(child+0xa4)=np;std::memcpy(reinterpret_cast<void*>(child+0xb0),nq,sizeof nq);
    update_dependents(child);
    if(child==headsync40_head)headsync40_fixed=frame;
    headsync364_last=miss;if(miss>.005f){++headsync364_fixed;if(miss>headsync364_worst)headsync364_worst=miss;}
    if(uint32_t(frame-headsync364_frame)>=300){headsync364_frame=frame;
        log("HEADSYNC364 head=%p body=%p moved_cm=%.2f fixed=%u worst_cm=%.2f",reinterpret_cast<void*>(child),reinterpret_cast<void*>(root_gob),
            double(miss)*100,headsync364_fixed,double(headsync364_worst)*100);
        headsync364_fixed=0;headsync364_worst=0;}
}
// The Gob render functions
// (0x4B3FE0, 0x4B3C90) do glPushMatrix + the Gob's own +0xA4/+0xB0 (+ glScalef of +0x1E0) BEFORE they call 0x4B3D80, where this hook
// sits, so a write into the Gob that is being drawn arrives one draw late. A head (or saber) drawn before its body was drawn at the
// socket of K2's own animation (11-38 cm off in his fight) although HEADSYNC364 had corrected the Gob: its counters could not see it.
// read: the transform this draw latched, taken at the top of the hook. after: when the hook has moved the Gob since, the same move
// goes onto the current GL matrix (old^-1 x new; translation divided by the Gob scale applied after it). Body: measured only.
namespace headgl41 {
struct Latch{kja_vec3 p{};float q[4]{};bool ok=false;};
using MultMatrixf=void(__stdcall*)(const float*);using GetIntegerv=void(__stdcall*)(unsigned,int*);
static int on=-1;static MultMatrixf mult=nullptr;static GetIntegerv geti=nullptr;
static unsigned child_fixed=0,head_fixed=0,skipped=0,root_moved=0;static float worst=0,root_worst=0;static uint32_t log_frame=0;
static bool read(uintptr_t gob,Latch& l){
    __try{l.p=*reinterpret_cast<kja_vec3*>(gob+0xa4);std::memcpy(l.q,reinterpret_cast<const void*>(gob+0xb0),sizeof l.q);l.ok=gob!=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){l.ok=false;}
    return l.ok;
}
static bool pose(const Latch& l,kja_pose::T& t){
    double n=0;for(float v:l.q)n+=double(v)*v;if(!std::isfinite(n)||std::abs(n-1)>.02)return false;
    t=kja_pose::quaternion(l.q[1],l.q[2],l.q[3],l.q[0]);t.p={l.p.x,l.p.y,l.p.z};return kja_pose::finite(t.p);
}
static void after(uintptr_t gob,const Latch& before,bool apply,bool head){
    if(on<0){wchar_t ini[MAX_PATH];path(ini,L"kja_bridge.ini");on=GetPrivateProfileIntW(L"kja",L"headgl41",1,ini)?1:0;
        const HMODULE gl=GetModuleHandleW(L"opengl32.dll");
        mult=gl?reinterpret_cast<MultMatrixf>(GetProcAddress(gl,"glMultMatrixf")):nullptr;
        geti=gl?reinterpret_cast<GetIntegerv>(GetProcAddress(gl,"glGetIntegerv")):nullptr;
        log("HEADGL41 on=%d gl=%d",on,int(mult&&geti));}
    if(on<=0||!before.ok||!mult||!geti)return;
    Latch now{};if(!read(gob,now))return;
    if(!std::memcmp(&before.p,&now.p,sizeof now.p)&&!std::memcmp(before.q,now.q,sizeof now.q))return; // not moved: no floating point used
    alignas(16) unsigned char fp[512];_fxsave(fp);
    kja_pose::T a,b;float s=1.f;bool have=pose(before,a)&&pose(now,b);
    if(have){__try{s=*reinterpret_cast<float*>(gob+0x1e0);}__except(EXCEPTION_EXECUTE_HANDLER){have=false;}}
    if(have){
        const kja_pose::T d=kja_pose::mul(kja_pose::inverse(a),b);const double move=kja_pose::length(b.p-a.p);
        const bool turned=d.r[0]+d.r[4]+d.r[8]<2.99999;
        if(move>=.0005||turned){
            if(!apply){++root_moved;if(float(move)>root_worst)root_worst=float(move);}
            else{
                int mode=0;geti(0x0BA0,&mode); // GL_MATRIX_MODE; the draw pushed GL_MODELVIEW (0x1700)
                if(mode!=0x1700||move>3.0||!std::isfinite(s)||s<.05f||s>20.f)++skipped;
                else{const float m[16]={float(d.r[0]),float(d.r[3]),float(d.r[6]),0.f,float(d.r[1]),float(d.r[4]),float(d.r[7]),0.f,
                        float(d.r[2]),float(d.r[5]),float(d.r[8]),0.f,float(d.p.x/s),float(d.p.y/s),float(d.p.z/s),1.f};
                    mult(m);++child_fixed;if(head)++head_fixed;if(float(move)>worst)worst=float(move);}
            }
        }
    }
    if(uint32_t(frame-log_frame)>=600){log_frame=frame;
        if(child_fixed||skipped||root_moved)log("HEADGL41 summary frames=600 corrected=%u head=%u worst_cm=%.1f skipped=%u body_moved=%u body_worst_cm=%.1f",
            child_fixed,head_fixed,double(worst)*100,skipped,root_moved,double(root_worst)*100);
        child_fixed=head_fixed=skipped=root_moved=0;worst=root_worst=0;}
    _fxrstor(fp);
}
}
static void apply_player_pose_dependents_HEADSYNC01(uintptr_t gob,bool observe) {
    if(kja_dlgpose13s::enabled&&kja_dlgpose13s::native_control)return;
    const bool is_root=gob&&gob==root_gob&&root_frame==frame;
    if(!pose_stream.ready){if(is_root&&root_gob)saberthrow02::attach(gob);return;}
    // KPM's preserve_registers covers integer registers; retain native x87/SSE
    // state around the double-precision solver as well.
    alignas(16) unsigned char fp_state[512];_fxsave(fp_state);
    __try {
        uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);
        void* client=app?*reinterpret_cast<void**>(app+4):nullptr;
        using Client=uintptr_t(__thiscall*)(void*);
        uintptr_t cc=client?reinterpret_cast<Client>(0x73f450)(client):0;
        if(is_root&&observe)cast_observer_sample();
        if(is_root)tpaction01_sample(gob);
        const uint64_t writes_before=pose_stream.writes;
        const float priorUpper=pose_stream.flourish_upper;
        if (is_root && priorUpper<=0.f && pose_stream.cast_upper<=0.f &&
            !pose_stream.native_throw && playerjet148_pose::upper(gob))
            pose_stream.flourish_upper=1.f;
        saberthrow02::skin(gob,control.active&&output.player_owner==KJA_OWNER_JA,cc?gob_from(cc):0);
        pose_stream.flourish_upper=priorUpper;
        if(is_root && pose_stream.writes!=writes_before)
            kja_calo_host::playerWristCapture(gob,pose_stream.render_frame);
        if(is_root&&observe){cast_application_sample(writes_before);cast_observer_log();}
        if(is_root&&observe&&pose_stream.state&&!strcmp(pose_stream.state,"unsupported_or_incomplete_model"))dump_skeleton(gob);
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        pose_stream.cache.restore();pose_stream.ready=false;pose_stream.faulted=true;log("pose hook fault; pose disabled");
    }
    _fxrstor(fp_state);
    // The head and other attachments follow the JA-posed sockets.
    if(is_root&&root_gob)saberthrow02::attach(gob);
}
static void KjaPoseBeforeSkinBody(uintptr_t gob);
namespace {
#include "handling_sound_FPPOLISH1_v001.inl" // FPPOLISH1 B
}
static void MeshCaptureMESHCOLL01(uintptr_t gob){
    alignas(16) unsigned char saved[512];_fxsave(saved);
    kja_ms_native::capture(gob);_fxrstor(saved);
}
// PERF106 PERF01: timing wrapper; FP/SSE state is saved around the breadcrumb code (the detour keeps integer registers only).
extern "C" void __cdecl KjaPoseBeforeSkin(uintptr_t gob) {
    crash354::ReturnToRetail exit_stage(frame);
    crash354::mark(frame,crash354::skin);
    if (scene352_passive()) return;
    if(!kja_perf106::perf01::on||GetCurrentThreadId()!=game_thread){
        KjaPoseBeforeSkinBody(gob);
        crash354::mark(frame,crash354::skin_judgment); kja_judgment294::draw(gob,frame);
        crash354::mark(frame,crash354::skin_mesh); MeshCaptureMESHCOLL01(gob);
        return;
    }
    alignas(16) unsigned char perf01_fp[512];_fxsave(perf01_fp);const uint64_t perf01_t=kja_perf106::perf01::hook_begin();_fxrstor(perf01_fp);
    KjaPoseBeforeSkinBody(gob);
    crash354::mark(frame,crash354::skin_judgment); kja_judgment294::draw(gob,frame);
    crash354::mark(frame,crash354::skin_mesh); MeshCaptureMESHCOLL01(gob);
    _fxsave(perf01_fp);kja_perf106::perf01::hook_end(kja_perf106::perf01::cur.skin,perf01_t);_fxrstor(perf01_fp);
}
static void KjaPoseBeforeSkinBody(uintptr_t gob) {
    if(!initialized||failed||GetCurrentThreadId()!=game_thread)return;
    headgl41::Latch latch41{};headgl41::read(gob,latch41); // What this draw already put into the GL matrix
    if(kja_duelfx02_pose::animated)kja_duelfx02_pose::animated(gob,frame);
    // The detour preserves integer registers only; FPV01's fresh-peer guard uses floating point.
    alignas(16) unsigned char fpv_fp[512];_fxsave(fpv_fp);
    barrel1_skin(gob); // FPPOLISH1 A: after native Animate, before weapon Parts draw
    kja_flicker01::before_parts(gob); // GUI preview before JA world/menu gates; existing FP state preservation
    fp327::timed(fp327::pre_skin_mask, [&]{ return fpv01_before_skin(gob); }); // after native Animate, preserve pose/socket processing below
    crash354::mark(frame,crash354::skin_holster);
    if (holster326::enabled) holster326::before_skin(gob);
    else holster01_before_skin(gob);
    mdjet13s1::before_skin(gob); // Third-person hand hide + holster root TRS + duplicate guard after native Animate
    kja_calo_host::before_skin(gob);
    hunterav162_host::before_skin(gob);
    crash354::mark(frame,crash354::skin_ragdoll);
    kja_mdrag13s1_native::pose(gob); // corpse-only final articulated pose
    const bool corpse_pose=kja_mdrag13s1::rag01_enabled&&rag01_visible::pose(gob);
    crash354::mark(frame,crash354::skin_dism);
    kja_dism4_native::skin(gob,latch41.ok?&latch41.p:nullptr,latch41.ok?latch41.q:nullptr); // Reuse the latched color transform
    _fxrstor(fpv_fp);
    if(corpse_pose)return;
    if(kja_enemy::runtime.drawing(frame)){ // An owned NPC body or attachment (never the player's Gobs)
        bool handled=false;alignas(16) unsigned char npc_fp[512];_fxsave(npc_fp);
        crash354::mark(frame,crash354::skin_npc);
    __try{handled=kja_enemy::runtime.skin(gob,frame);}__except(EXCEPTION_EXECUTE_HANDLER){log("ENEMY01 skin hook fault");}
        _fxrstor(npc_fp);if(handled)return;
    }
    crash354::mark(frame,crash354::skin_player);
    // Is this draw the player's head? Note it so an uncorrected head draw is reported with its reason.
    const bool head40=gob&&root_gob&&gob!=root_gob&&headsync40_is_head(gob);
    headsync40_open(head40?gob:0,head40?(root_frame!=frame?"stale_root":(!party02_writes_allowed()||kja_script_blocked(&output)||output.player_owner!=KJA_OWNER_JA)?"not_ja_owner":!crash354_player::current_draw(gob)?"not_current_draw":"corrected_path"):nullptr);
    fix13r_dancer_skin(gob); // before the player ownership return; held/off native dancers need the same repair
    // K2 re-snaps the player's root z to the walkmesh during rendering on some
    // frames (logged: gob z=0 while JA z=7-12 m), so the model flickered into the pillars. Re-apply JA's root here, after
    // Animate and immediately before the Parts are drawn.
    if(!party02_writes_allowed()||kja_script_blocked(&output)||output.player_owner!=KJA_OWNER_JA){
        return;
    }
    const bool is_root=gob&&gob==root_gob&&root_frame==frame;
    const bool cached_child=gob&&root_gob&&root_frame==frame&&(cull_has(gob)||head40); // The head always counts
    if((is_root||cached_child)&&!crash354_player::current_draw(gob))return;
    if(is_root){log_attachments(gob);flourish_bones_FLOURISH03(gob,"skin",false);}
    if(is_root) {
        __try{if(!(kja_enemy::runtime.player_effects.mask&kja_forcepwr13_wire::Whirl)){*reinterpret_cast<kja_vec3*>(gob+0xa4)=root_feet;memcpy(reinterpret_cast<void*>(gob+0xb0),root_q,sizeof(root_q));}}
        __except(EXCEPTION_EXECUTE_HANDLER){root_gob=0;}
    }
    // An attachment drawn before the body this frame is re-derived from the (re-applied) body right before its
    // own Parts draw.
    else if(cached_child) {
        bool ok=true;
        __try{if(!(kja_enemy::runtime.player_effects.mask&kja_forcepwr13_wire::Whirl)){*reinterpret_cast<kja_vec3*>(root_gob+0xa4)=root_feet;memcpy(reinterpret_cast<void*>(root_gob+0xb0),root_q,sizeof(root_q));}}
        __except(EXCEPTION_EXECUTE_HANDLER){root_gob=0;ok=false;}
        if(ok){
            // Native Animate can overwrite body Parts after the
            // cull solve. Reapply the owned body pose before the attachment
            // consumes its socket, without rerunning the root render hook.
            alignas(16) unsigned char attach_fp[512];_fxsave(attach_fp);
            __try{
                kja_pose::T before_head{},after_head{};
                const int head=pose_stream.cache.head;
                const bool measured=pose_stream.ready&&pose_stream.live_model(head,before_head);
                const uint64_t writes_before=pose_stream.writes;
                apply_player_pose_dependents_HEADSYNC01(root_gob,false);
                static uint32_t headsync_logged_frame=0;
                if(measured&&pose_stream.live_model(head,after_head)){
                    const double delta=kja_pose::length(after_head.p-before_head.p);
                    if(delta>.001&&uint32_t(frame-headsync_logged_frame)>=120){
                        headsync_logged_frame=frame;
                        log("HEADSYNC01 early attachment=%p body=%p stale_socket_cm=%.3f reapply=%d",
                            reinterpret_cast<void*>(gob),reinterpret_cast<void*>(root_gob),delta*100,
                            pose_stream.writes>writes_before?1:0);
                    }
                }
                // A Gob that hangs on the head (mask, helmet) is re-derived from the corrected head first.
                __try{if(!head40&&headsync40_head&&headsync40_is_head(headsync40_head))headsync364(headsync40_head);}__except(EXCEPTION_EXECUTE_HANDLER){}
                __try{headsync364(gob);}__except(EXCEPTION_EXECUTE_HANDLER){}
                saber_ring_fix(gob);
                __try{headgl41::after(gob,latch41,true,head40);}__except(EXCEPTION_EXECUTE_HANDLER){headgl41::on=0;}
            }__except(EXCEPTION_EXECUTE_HANDLER){
                pose_stream.cache.restore();pose_stream.ready=false;pose_stream.faulted=true;
                log("HEADSYNC01 attachment pose fault; pose disabled");
            }
            _fxrstor(attach_fp);
        }
        return;
    }
    apply_player_pose_dependents_HEADSYNC01(gob,is_root);
    // The head follows the body's own final pose too, whichever of the two draws first.
    if(is_root&&headsync40_head&&headsync40_is_head(headsync40_head)){__try{headsync364(headsync40_head);}__except(EXCEPTION_EXECUTE_HANDLER){}}
    if(is_root){__try{headgl41::after(gob,latch41,false,false);}__except(EXCEPTION_EXECUTE_HANDLER){headgl41::on=0;}} // Body = measured only
}
// JA-owned mouse buttons, wheel and look also reached K2's DirectInput mouse, so a
// left-click attack started a conversation with the droid. K2 polls the mouse with GetDeviceState(DIMOUSESTATE, 0x10) in
// 0x00732E00; its success path 0x00732EE6 (mov eax,1) sees the filled state at [ebp+8]. While kja drives the player.
// clear what the keymap gives JA (Mouse1/2, look, wheel). Middle mouse (pause key) and unmapped buttons stay with K2.
uint32_t mouse_masked=0;
// A reverse resume after Tab is pending (K2 owns the body for up to the
// 1000 ms watchdog): K2 must not move the new leader, or every move re-anchors the resume. Bounded by handoff.resuming
// (cleared by done, cancel_resume, resume_gate and fallback), not by the 31 s attempt bound.
static bool resume_hold_PT6(){
    return control.requested&&handoff.resuming&&peer05_attempt.pending
        &&peer05_state==kja_peer05::State::healthy&&control.combat_mode==KJA_COMBAT_ACTION
        &&host.player_valid&&host.foreground&&!host.gui&&!host.paused&&!host.scripted_reason;
}
extern "C" void __cdecl KjaMouse(uintptr_t bp) {
    if (scene352_input_hold()) return;
    if(kja::space_window251::inputHeld()){__try{auto st=*reinterpret_cast<uint8_t**>(bp+8);if(st)memset(st,0,16);}__except(EXCEPTION_EXECUTE_HANDLER){}return;}
    if(mdcam13s1_photo_capture()){__try{auto st=*reinterpret_cast<uint8_t**>(bp+8);if(st)memset(st,0,16);}__except(EXCEPTION_EXECUTE_HANDLER){}return;}
    if(devcon_capture()&&fix13r_mouse_gate()){__try{auto st=*reinterpret_cast<uint8_t**>(bp+8);if(st)memset(st,0,16);}__except(EXCEPTION_EXECUTE_HANDLER){}return;}
    if(!initialized||failed||GetCurrentThreadId()!=game_thread)return;
    __try{auto cg07st=*reinterpret_cast<uint8_t**>(bp+8);if(cg07st)kja_chargen07_native::poll(cg07st,foreground());}__except(EXCEPTION_EXECUTE_HANDLER){kja_chargen07_native::disable();}
    if(!mask_keys||!fix13r_mouse_gate())return;
    __try{
        uint8_t* st=*reinterpret_cast<uint8_t**>(bp+8);if(!st)return;
        if(forcewheel50::pointer_block()){memset(st,0,16);return;}
        // Polling mode has no WM_INPUT wheel deltas; sample the native read once, before masking it.
        if(!InterlockedCompareExchange(&raw_ready,0,0)){
            AcquireSRWLockExclusive(&input_lock);wheel+=uint32_t(*reinterpret_cast<int32_t*>(st+8));ReleaseSRWLockExclusive(&input_lock);
        }
        if(control.active&&keymap.mouse_ja(input_context,5)){*reinterpret_cast<int32_t*>(st)=0;*reinterpret_cast<int32_t*>(st+4)=0;}
        if(control.active&&input01.owners[int(input_context)][kja_input::wheel]!=kja_input::K2)*reinterpret_cast<int32_t*>(st+8)=0;
        const auto input01_scene=kja_script::read();
        const bool input01_unpause=input01_scene.pause&&!input01_scene.gui&&!input01_scene.party&&!input01_scene.approach&&!k2_scripted_scene;
        // During a pending resume the Action-context JA buttons are also kept
        // from K2, so a click right after Tab cannot start K2 click-to-move/attack on the new leader.
        // Also during an INT04/DOORBASH lease (K2 owns the body, Live inactive): a click then reached K2
        // as a world click (click-to-move cancels the queued Bash; "Open" on a locked door starts its fail-to-open dialogue).
        // The keyboard path stays unmasked, so walking away in K2 still ends a refused hand-back.
        const bool resume_hold=!control.active&&(resume_hold_PT6()||(control.requested&&control.lease_now()
            &&control.combat_mode==KJA_COMBAT_ACTION&&host.foreground&&!host.gui&&!host.paused&&!host.scripted_reason));
        for(unsigned i=0;i<4;++i){
            const bool consumed=(control.active&&input01.owners[int(input_context)][256+i]!=kja_input::K2)
                ||(resume_hold&&input01.owners[kja_input::Action][256+i]!=kja_input::K2);
            const bool pause_button=control.requested&&(control.active||input01_unpause)&&int(256+i)==input01.special("pause");
            if(consumed||pause_button)st[12+i]=0;
        }
        if (ordnance_host::pointer.blocked(ordnance_host::keyboard.picker())) st[12]=0;
        if (ordnance_host::keyboard.picker()) {
            *reinterpret_cast<int32_t*>(st+8)=0;
        }
        if (ordnance_host::rightPointer.blocked(ordnance_host::keyboard.picker())) st[13]=0;
        if(pause02_mask_di_rmb())st[13]=0; // First-person pause, RMB never reaches K2 (no rotation/cursor lock)
        ++mouse_masked;
    }__except(EXCEPTION_EXECUTE_HANDLER){}
}
static void KjaKeyboardBody(uintptr_t bp) {
    if(!initialized||failed||GetCurrentThreadId()!=game_thread)return;
    ++keyboard_polls;
    __try {
        auto pack=*reinterpret_cast<kja::KeyEvent***>(bp+8);
        auto count=reinterpret_cast<uint32_t*>(bp-4);
        // JA-owned key pressed there and released in Action mode (where its release is masked) stayed held in K2's input.
        // so K2's camera-relative move axes stayed non-zero: K2 kept a run cycle under the JA pose and chose the overlay
        // flourish 0x27AD over it. With the state tracked, the filter releases such keys to K2 on the first masked poll.

        const auto input01_scene=kja_script::read();
        holster13s1::keyboard(pack,count,input01_scene); // Resolved 1 only in gameplay; GUI/native H retained
        mdcam13s1_filter_keys(pack,count); // photo: swallow presses, preserve releases and native pause
        sf01_keyboard(pack,count,input01_scene); // Free brackets only, fresh scene gate
        qs01_keyboard(pack,count,input01_scene); // The one 2-7 decision: gate open -> swallowed + latched; closed -> K2 untouched
        if (grenade01_cfg.on && (!ordnance_host::admitted || !grenade01_gate(input01_scene))) {
            ordnance_host::contextAt(false,GetTickCount64());
        } else if (ordnance_host::keyboard.picker()) {
            uint32_t x=0,y=0,z=0;
            AcquireSRWLockShared(&input_lock);
            x=dx;y=dy;z=wheel+md13s1_pad_wheel;
            ReleaseSRWLockShared(&input_lock);
            grenade01_picker_input(x,y,z);
        }
        if(forcewheel50::wheel_mode&&pack&&*pack&&*count<=256){
            auto ev=reinterpret_cast<kja::KeyEvent*>(*pack);uint32_t n=0;
            for(uint32_t i=0;i<*count;++i){
                const bool pressed=(ev[i].data&0x80)!=0;
                if(ev[i].offset==1){
                    if(pressed&&forcewheel50::capturing)forcewheel50::cancel_escape();
                    if(forcewheel50::drain_escape){if(!pressed)forcewheel50::drain_escape=false;continue;}
                }
                if(pressed&&forcewheel50::cast_block()&&ev[i].offset==unsigned(forcewheel50::key))continue;
                ev[n++]=ev[i];
            }
            *count=n;
        }
        grenade01_keyboard(pack,count,input01_scene); // The one G decision (gate open -> press swallowed; Ctrl+G and closed gate -> K2)
        fphud02_keyboard(pack,count,input01_scene); // Observes H/TAB (always passed to K2); the one F2/F3 decision: gate open -> swallowed + latched
        const bool input01_unpause=input01_scene.pause&&!input01_scene.gui&&!input01_scene.party&&!input01_scene.approach&&!k2_scripted_scene;
        auto observe=[&]{if(native_enabled&&mask_keys&&pack&&*pack&&*count<=256)*count=input01_filter.filter(*pack,*count,input01,kja_input::GUI,false,input01_unpause);};
        // Drop R PRESSES (never releases) while a hold/lease is published; counted, logged by the frame.
        auto interact01_swallow_r=[&]{
            if(!InterlockedCompareExchange(&interact01_swallow,0,0)||!pack||!*pack||*count>256)return;
            auto ev=reinterpret_cast<kja::KeyEvent*>(*pack);uint32_t m=0;
            for(uint32_t i=0;i<*count;++i){if(ev[i].offset==0x13&&(ev[i].data&0x80)){InterlockedIncrement(&kja_interact01::swallowed_raw);continue;}ev[m++]=ev[i];}
            *count=m;};
        if(jump13r_bridge::enabled&&native_enabled&&mask_keys&&control.requested&&!control.active
            &&control.combat_mode==KJA_COMBAT_ACTION&&host.foreground&&!devcon_capture()&&host.player_valid
            &&module_rt.kind==kja_modrt::Kind::manifest&&!module_rt.terminal
            &&!input01_scene.pause&&!input01_scene.gui&&!input01_scene.party&&!input01_scene.loading&&!input01_scene.no_world
            &&!input01_scene.client_dialogue&&!input01_scene.server_dialogue&&!input01_scene.cutscene&&!input01_scene.movie&&!input01_scene.stunt
            &&pack&&*pack&&*count<=256){
            const int jumpkey=input01.special("jump");
            if(jumpkey>0&&jumpkey<256&&input01.owners[kja_input::Action][jumpkey]==kja_input::JA){
                auto ev=reinterpret_cast<kja::KeyEvent*>(*pack);uint32_t n=0;
                for(uint32_t i=0;i<*count;++i){
                    if(ev[i].offset==unsigned(jumpkey)&&(ev[i].data&0x80)){
                        log("JUMP13R native_pause withheld key=%u reason=module_handover",unsigned(jumpkey));continue;}
                    ev[n++]=ev[i];}
                *count=n;}}
        const bool input01_barrier=scripted_barrier();
        // K2 pause through its own Space handling, appended AFTER the Action-mode filter (which gives Space to JA).
        // The caller's buffer holds 256 events (GetDeviceData count 0x100, cbObjectData 0x14 at 0x00732D02), so two
        // appended events always fit when count <= 254.
        auto inject=[&]{
            const bool mdCameraPause=!k2_space_inject&&mdcam13s1_pause_pending();
            if((!k2_space_inject&&!mdCameraPause)||!pack||!*pack||*count>254)return;
            auto ev=reinterpret_cast<kja::KeyEvent*>(*pack);const uint32_t n=*count;
            const uint32_t ts=n?ev[n-1].timestamp:GetTickCount(),sq=n?ev[n-1].sequence+1:0;
            const int code=GetPrivateProfileIntW(L"Keymapping",L"Action241",87,game_ini);
            if(code<0||code>=110||!kja_input::native_dik[code]){InterlockedExchange(&k2_space_inject,0);return;}
            const unsigned pause_scan=kja_input::native_dik[code];
            ev[n]={pause_scan,0x80,ts,sq,0};ev[n+1]={pause_scan,0x00,ts,sq+1,0};*count=n+2;if(mdCameraPause)mdcam13s1_pause_delivered();else InterlockedExchange(&k2_space_inject,0);
        };
        if(input01_barrier){
            observe();
            // A player pause is itself a scripted barrier. Allow only its explicit unpause key through it.
            const auto s=kja_script::read();
            if(s.pause&&!s.gui&&!s.party&&!s.approach&&!s.client_dialogue&&!s.server_dialogue&&!s.cutscene&&!s.movie&&!s.loading)inject();
            else InterlockedExchange(&k2_space_inject,0);
            return;
        }
        // Keep this no-op when unqualified; the identical event policy is tested offline.
        // resume after Tab (K2 owns the body, !control.active). Freeze native movement while that resume is pending.


        const bool resume_hold=resume_hold_PT6();
        if(!native_enabled||!mask_keys||(!control.active&&!classic_gameplay&&!resume_hold)){observe();interact01_swallow_r();inject();return;}
        if(!pack||!*pack||*count>256)return;
        auto events=reinterpret_cast<kja::KeyEvent*>(*pack);
        // While !control.active input_context is gui (:1158), which passes WASD; the Action context masks it. The
        // filter's held tracking sends K2 a synthetic release for a W held across Tab, so no run key sticks.
        *count=input01_filter.filter(events,*count,input01,(resume_hold&&!control.active)?int(kja_input::Action):int(input_context),true,host.paused);
        inject();
    } __except(EXCEPTION_EXECUTE_HANDLER) {handoff_off();input_context=kja::InputContext::gui;}
}

static void scene352_observe_keys(uintptr_t bp) {
    if(!initialized || failed || GetCurrentThreadId()!=game_thread) return;
    __try {
        const auto pack=*reinterpret_cast<kja::KeyEvent***>(bp+8);
        const auto count=*reinterpret_cast<const uint32_t*>(bp-4);
        if (!pack || !*pack || count>256) return;
        for(uint32_t i=0;i<count;++i) {
            const auto& event=(*pack)[i];
            if(event.offset>=256) continue;
            const bool down=(event.data&0x80)!=0;
            auto& held=input01_filter.held[event.offset];
            if(held<0 || held==int(event.offset)) {
                held=down?int(event.offset):-1;
                input01_filter.release_pending[event.offset]=false;
            } else {
                // A remapped down needs its matched release on the next ordinary filter poll.
                input01_filter.release_pending[event.offset]=true;
            }
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {}
}
extern "C" void __cdecl KjaKeyboard(uintptr_t bp) {
    if (scene352_input_hold()) {scene352_observe_keys(bp); return;}
    if(kja::space_window251::inputHeld()){__try{*reinterpret_cast<uint32_t*>(bp-4)=0;}__except(EXCEPTION_EXECUTE_HANDLER){}return;}
    if(!initialized||failed||GetCurrentThreadId()!=game_thread)return;
    __try{
        auto pack=*reinterpret_cast<kja::KeyEvent***>(bp+8);auto count=reinterpret_cast<uint32_t*>(bp-4);
        if(!classic_hold_trace_on){
            if(devcon_keyboard_before(pack,count))return;
            KjaKeyboardBody(bp);devcon_keyboard_after(pack,count);
            return;
        }
        const unsigned n=*count;
        const auto before=kja_classic_hold::forward_events(pack?*pack:nullptr,n);
        if(!devcon_keyboard_before(pack,count)){
            KjaKeyboardBody(bp);devcon_keyboard_after(pack,count);
        }
        classic_hold_keyboard.poll(n,before,kja_classic_hold::forward_events(pack?*pack:nullptr,*count));
    }__except(EXCEPTION_EXECUTE_HANDLER){handoff_off();}
}
#include "reportupd_bridge_v001.inl"


// MENUHOST02 native hosts (default off; qualified providers still required).
// Included at file scope after reportupd_bridge_v001.inl.
// No independent DLL, VM opcode, shared renderer detour or capability promotion.
#include <memory>
#include <new>
#include <limits>
namespace kja_menuhost02 {
namespace menu=kja_menuimpl03;
namespace policy=kja_menuimpl01;
namespace creator=kja_k1cc;
using kja_gui03::field;
using kja_gui03::ExoString;
constexpr const char* exe_pin="306f3cf9c45b8d9a086afe10964a3512fc202477d7f8398511b297550990ae51";
inline bool menu_requested=false,creator_requested=false,startup_read=false,exact=false;
inline DWORD ui_thread=0;
inline void (*report)(const char*)=nullptr;
inline void note(const char* s) {
    if(report)report(s);else {OutputDebugStringA("[KJA] ");OutputDebugStringA(s);OutputDebugStringA("\n");}
}
inline bool on_ui(){return ui_thread&&GetCurrentThreadId()==ui_thread;}
inline bool capture_ui(){
    if(!ui_thread)ui_thread=GetCurrentThreadId();
    return on_ui();
}
inline bool strict_flag(const wchar_t* ini,const wchar_t* key) {
    wchar_t b[16]{};const DWORD n=GetPrivateProfileStringW(L"kja",key,L"0",b,16,ini);
    return n<15&&menu::galaxy_bool_value(b,false);
}
struct Site {
    uintptr_t address;unsigned char original[5];uintptr_t replacement;
    unsigned char written[5]{};bool installed=false;const char* name;DWORD original_protection=0;
};
// All entries in a feature are checked before the first VirtualProtect/write.
// No generic prologue trampoline: replace exact CALL rel32 operands only.
inline bool readable_sites(Site* sites,size_t count,bool installed) {
    __try {
        for(size_t i=0;i<count;++i)
            if(memcmp(reinterpret_cast<const void*>(sites[i].address),
                      installed?sites[i].written:sites[i].original,5))return false;
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool write_site(Site& s,const unsigned char* expected,const unsigned char* bytes) {
    auto p=reinterpret_cast<void*>(s.address);DWORD old=0;
    if(memcmp(p,expected,5)||!VirtualProtect(p,5,PAGE_EXECUTE_READWRITE,&old))return false;
    if(!s.original_protection)s.original_protection=old;
    // Protection and actual preimage are both checked again before mutation.
    if(memcmp(p,expected,5)){DWORD ignore;VirtualProtect(p,5,old,&ignore);return false;}
    memcpy(p,bytes,5);
    const BOOL flushed=FlushInstructionCache(GetCurrentProcess(),p,5);
    DWORD ignore=0;const BOOL restored=VirtualProtect(p,5,s.original_protection,&ignore);
    return flushed&&restored&&memcmp(p,bytes,5)==0;
}
inline bool install_sites(Site* sites,size_t count) {
    if(!exact||!readable_sites(sites,count,false))return false;
    for(size_t i=0;i<count;++i) {
        auto& s=sites[i];s.original_protection=0;s.written[0]=0xe8;
        const uint32_t displacement=uint32_t(s.replacement-s.address-5);
        memcpy(s.written+1,&displacement,4);
    }
    for(size_t i=0;i<count;++i) {
        auto& s=sites[i];
        if(!write_site(s,s.original,s.written)) {
            // Include the current entry: a protection/flush failure may follow
            // a completed store. Never replace somebody else's later patch.
            bool rollback=true;
            for(size_t j=i+1;j>0;--j) {
                auto& r=sites[j-1];
                if(!memcmp(reinterpret_cast<void*>(r.address),r.written,5))
                    rollback=write_site(r,r.written,r.original)&&rollback;
                else if(memcmp(reinterpret_cast<void*>(r.address),r.original,5))rollback=false;
                r.installed=false;
            }
            note(rollback?"MENUHOST02 hook transaction refused rollback=complete fallback=retail":
                "MENUHOST02 hook transaction fault rollback=incomplete HOLD do-not-unload");
            return false;
        }
        s.installed=true;
    }
    return true;
}
inline bool remove_sites(Site* sites,size_t count) {
    if(!readable_sites(sites,count,true))return false;
    for(size_t i=count;i>0;--i) {
        auto& s=sites[i-1];
        if(!write_site(s,s.written,s.original)) {
            bool rollback=true;
            for(size_t j=i-1;j<count;++j) {
                auto& r=sites[j];
                if(!memcmp(reinterpret_cast<void*>(r.address),r.original,5))
                    rollback=write_site(r,r.original,r.written)&&rollback;
                else if(memcmp(reinterpret_cast<void*>(r.address),r.written,5))rollback=false;
                r.installed=true;
            }
            note(rollback?"MENUHOST02 uninstall refused rollback=installed":
                "MENUHOST02 uninstall fault HOLD do-not-unload");return false;
        }
        s.installed=false;
    }
    return true;
}
inline std::atomic<bool> menu_installed{false};
inline bool creator_installed=false;
inline unsigned active_menus=0,active_creators=0;
void set_reporter(void(*sink)(const char*)){report=sink;}
} // namespace kja_menuhost02

namespace kja_menuhost02 {
// Compiled-in owners must supply these operations. No owner is fabricated by
// MENUHOST02 and no export accepts arbitrary pointers from an IPC/wire packet.
// bind_menu is intentionally NOT called by the current unqualified bridge.
struct MenuServices {
    policy::Controller* controller=nullptr;
    bool (*prepare)(uintptr_t,menu::MenuGeneration,std::string&,menu::Qualification&)=nullptr;
    bool (*revalidate)(uintptr_t,menu::MenuGeneration)=nullptr;
    bool (*k1_verified)(uintptr_t,menu::MenuGeneration)=nullptr;
    bool (*clear_input)(uintptr_t)=nullptr;
    // Whole ordered pass owner: retains targets and restores ALL GL state.
    // backdrop, galaxy, transparent model+emitters, gradient, focus, controls.
    // A false return MUST have produced no visible output (atomic fallback).
    bool (*compose)(uintptr_t,int,menu::MenuGeneration,const menu::GalaxyDraw&,double)=nullptr;
};
inline MenuServices menu_services{};
inline bool bind_menu(const MenuServices& s) {
    if(active_menus||!on_ui()||!exact||!menu_installed||
       kja_egprofile_native::QualifiedAdapterMask!=kja_egprofile_native::RequiredAdapterMask||
       !s.controller||s.controller->phase()!=policy::Phase::menu||!s.prepare||!s.revalidate||
       !s.k1_verified||!s.clear_input||!s.compose)return false;
    menu_services=s;return true;
}
inline void menu_note(const char* event,uintptr_t p,uint64_t generation) {
    char text[512];sprintf_s(text,"%s panel=0x%08lx generation=%llu",event,
        static_cast<unsigned long>(p),static_cast<unsigned long long>(generation));note(text);
}
struct Handler {uintptr_t owner=0,callback=0;};
inline Handler handler(uintptr_t c,int event) {
    Handler h;
    reinterpret_cast<int(__thiscall*)(uintptr_t,int,uintptr_t*,uintptr_t*)>(0x418bb0)
        (c,event,&h.owner,&h.callback);return h;
}
inline void reg_handler(uintptr_t c,int event,Handler h){kja_gui03::reg(c,event,h.owner,h.callback);}
inline bool same(Handler a,Handler b){return a.owner==b.owner&&a.callback==b.callback;}
struct ButtonState {
    menu::MenuButton binding{};uintptr_t pointer=0;
    Handler saved[3]{};menu::MenuCallback callback=nullptr;void* owner=nullptr;
    unsigned flags=0;int enabled=0;bool claimed=false;
    char normal[16]{},highlight[16]{};
};
class NativeMainMenuHost;
struct PanelSlot;
inline PanelSlot* panel_slot(uintptr_t);
inline void __fastcall native_clicked(uintptr_t,uintptr_t,uintptr_t);
inline void __fastcall native_focused(uintptr_t,uintptr_t,uintptr_t);
inline constexpr int events[3]={0,0x27,0x2d}; // Native GUI event IDs, NOT NCS opcodes.
class NativeMainMenuHost final:public menu::MainMenuHost {
public:
    uintptr_t panel=0;menu::MenuGeneration generation=0;
    menu::Qualification proof{};std::string resource;
    std::array<ButtonState,8> buttons{};
    uintptr_t made[8]{};unsigned allocated=0;int original_count=0;
    bool constructed=false,after_registrations=false,attached=false,retiring=false,composing=false,galaxy_called=false;
    int draw_argument=0;std::uint64_t serial=0;ULONGLONG last_activate=0;
    bool composed_logged=false;bool duplicate_window=false;bool before_detached=false;bool waiting_report=false;uint64_t report_ticket=0;
    NativeMainMenuHost(uintptr_t p,menu::MenuGeneration g):panel(p),generation(g){}
    menu::Qualification qualification(menu::MenuGeneration g) const override {
        auto q=proof;
        const bool live=g==generation&&on_ui()&&!retiring&&menu_installed&&exact&&
            menu_services.revalidate&&menu_services.revalidate(panel,g);
        q.exact_exe_and_hook_bytes=q.exact_exe_and_hook_bytes&&live;
        q.ui_lifetime=q.ui_lifetime&&live;
        return q;
    }
    uintptr_t resolve(menu::MenuGeneration g,const menu::MenuButton& b) const {
        if(g!=generation||!on_ui()||retiring||!constructed||field<uintptr_t>(panel,0)!=0x9a597c)return 0;
        const int n=field<int>(panel,0x28);const uintptr_t list=field<uintptr_t>(panel,0x24);
        if(!list||n<1||n>128||b.id>=unsigned(n))return 0;
        const uintptr_t c=field<uintptr_t>(list,b.id*4);
        for(const auto& s:buttons)if(s.binding.item==b.item&&s.binding.id==b.id&&
            !strcmp(s.binding.tag,b.tag)&&s.pointer==c&&c&&kja_gui03::member(panel,c)&&
            field<uintptr_t>(c,0)==field<uintptr_t>(panel+0x40c,0))return c;
        return 0;
    }
    ButtonState* state(menu::Item i){for(auto& b:buttons)if(b.binding.item==i)return &b;return nullptr;}
    bool live(menu::MenuGeneration g,const menu::MenuButton& b) const override{return resolve(g,b)!=0;}
    bool visible(menu::MenuGeneration g) const override {
        return g==generation&&on_ui()&&!retiring&&(field<unsigned>(panel,0x48)&0x40)&&
            field<int>(panel,0x368)==1&&!field<int>(panel,0x1ca4);
    }
    bool k1_profile_verified(menu::MenuGeneration g) const override {
        return g==generation&&menu_services.k1_verified&&menu_services.k1_verified(panel,g);
    }
    bool claim(menu::MenuGeneration g,const menu::MenuButton& b,menu::MenuCallback cb,void* owner) override {
        auto c=resolve(g,b);auto s=state(b.item);if(!c||!s||s->claimed||!cb||!owner)return false;
        for(unsigned i=0;i<3;++i)s->saved[i]=handler(c,events[i]);
        s->flags=field<unsigned>(c,0x48);s->enabled=(field<unsigned>(c,0x48)&8u)?1:0;
        memcpy(s->normal,reinterpret_cast<void*>(c+0x84+0x44),16);
        memcpy(s->highlight,reinterpret_cast<void*>(c+0xfc+0x44),16);
        s->callback=cb;s->owner=owner;s->claimed=true;
        const Handler focus{panel,reinterpret_cast<uintptr_t>(&native_focused)};
        const Handler click{panel,reinterpret_cast<uintptr_t>(&native_clicked)};
        for(unsigned i=0;i<3;++i) {
            reg_handler(c,events[i],i?click:focus);
            if(!same(handler(c,events[i]),i?click:focus)){release(g,b,cb,owner);return false;}
        }
        return true;
    }
    void release(menu::MenuGeneration g,const menu::MenuButton& b,menu::MenuCallback cb,void* owner) override {
        auto s=state(b.item);if(g!=generation||!s||!s->claimed||s->callback!=cb||s->owner!=owner)return;
        const auto c=s->pointer;
        // This runs BEFORE embedded destruction; restore only our own handlers.
        bool all_owned=true;
        for(unsigned i=0;i<3;++i) {
            Handler ours{panel,reinterpret_cast<uintptr_t>(i?&native_clicked:&native_focused)};
            if(same(handler(c,events[i]),ours))reg_handler(c,events[i],s->saved[i]);else all_owned=false;
        }
        if(all_owned){
        field<unsigned>(c,0x48)=(field<unsigned>(c,0x48)&~2u)|(s->flags&2u);
        reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(0x41a210)(c,s->enabled);
        reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,int)>(0x414840)(c+0x84,s->normal,1);
        reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,int)>(0x414840)(c+0xfc,s->highlight,1);
        }
        s->claimed=false;s->callback=nullptr;s->owner=nullptr;
    }
    void visual(menu::MenuGeneration g,const menu::MenuButton& b,const char* texture,bool enabled,bool) override {
        auto c=resolve(g,b);if(!c||!texture||strlen(texture)>16)return;
        char resref[16]{};memcpy(resref,texture,std::min(size_t(16),strlen(texture)));
        reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,int)>(0x414840)(c+0x84,resref,0);
        reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,int)>(0x414840)(c+0xfc,resref,0);
        reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(0x41a210)(c,enabled?1:0);
        // Disabled controls also lose their hit/focus visibility in this host.
        auto& f=field<unsigned>(c,0x48);f=(f&~2u)|(enabled?2u:0u);
        if(b.item==menu::Item::k1)f|=2u; // coming-soon is visible but native disabled
    }
    void story_visual(menu::MenuGeneration g,bool k1,bool locked) override {
        if(g!=generation||retiring)return;
        auto& coming=field<unsigned>(made[3],0x48);coming=(coming&~2u)|(locked?2u:0u);
        const auto chosen=kja_gui03::rect(made[k1?1:2]);
        auto underline=kja_gui03::rect(made[7]);
        underline.x=chosen.x;underline.w=chosen.w;
        kja_gui03::place(made[7],underline);
    }
    void focus(menu::MenuGeneration g,const menu::MenuButton& b) override {
        auto c=resolve(g,b);if(c&&(field<unsigned>(c,0x48)&8u))
            reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,int)>(0x40ec00)(panel,c,0);
    }
    void clear_input(menu::MenuGeneration g) override {
        if(g==generation&&menu_services.clear_input)menu_services.clear_input(panel);
    }
    bool galaxy(menu::MenuGeneration g,const menu::GalaxyDraw& draw,double angle) override {
        if(g!=generation||!composing||!menu::admitted(qualification(g))||!menu_services.compose)return false;
        galaxy_called=menu_services.compose(panel,draw_argument,g,draw,angle);return galaxy_called;
    }
    bool construct();
    void restore_table() {
        // No EndLoad yet on load-time failure. Added IDs may fill sparse slots.
        if(!allocated)return;
        const uintptr_t list=field<uintptr_t>(panel,0x24);
        for(unsigned i=0;i<allocated;++i)if(made[i]) {
            const int id=field<int>(made[i],0x54);
            if(id>=0&&id<field<int>(panel,0x28)&&field<uintptr_t>(list,id*4)==made[i])field<uintptr_t>(list,id*4)=0;
        }
        field<int>(panel,0x28)=original_count;
    }
    void free_owned() {
        // Only after base focus removal (or before EndLoad on failed binding).
        for(unsigned i=allocated;i>0;--i)if(made[i-1])kja_gui03::destroy_control(made[i-1]);
        allocated=0;constructed=false;
    }
};
struct NativeActions final:menu::NativeActions {
    NativeMainMenuHost& host;explicit NativeActions(NativeMainMenuHost& h):host(h){}
    bool original(menu::Item item) {
        auto b=host.state(item);if(!b||!b->saved[1].callback||!host.visible(host.generation))return false;
        auto h=b->saved[1];
        reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(h.callback)(h.owner,b->pointer);return true;
    }
    bool open_options() override{return original(menu::Item::options);}
    bool open_movies() override{return original(menu::Item::movies);}
    bool request_quit() override{return original(menu::Item::quit);}
    bool open_bug_report() override {
        if(!on_ui()||KJA_REPORTUPD01_OpenBugReport(0)!=ERROR_SUCCESS)return false;
        host.waiting_report=true;host.report_ticket=kja_reportupd01::closed_serial;return true;
    }
};
struct PanelSlot {
    std::unique_ptr<NativeMainMenuHost> host;
    std::unique_ptr<NativeActions> actions;
    std::unique_ptr<menu::MainMenuRegistrar> registrar;
};
inline PanelSlot panels[4]{};inline menu::MenuGeneration next_generation=0;
inline PanelSlot* panel_slot(uintptr_t p){for(auto& s:panels)if(s.host&&s.host->panel==p)return &s;return nullptr;}
inline bool NativeMainMenuHost::construct() {
    if(!on_ui()||!menu::admitted(proof)||!field<uintptr_t>(panel,0x30)||
       field<uintptr_t>(panel,0)!=0x9a597c)return false;
    std::array<menu::MenuButton,8> bindings{};if(!menu::menu_buttons(resource,bindings))return false;
    original_count=field<int>(panel,0x28);
    if(original_count<1||original_count>120||!field<uintptr_t>(panel,0x24))return false;
    for(size_t i=0;i<bindings.size();++i)buttons[i].binding=bindings[i];
    const char* tags[8]={"BTN_EG_REPORT","BTN_EG_K1","BTN_EG_K2","LBL_E3_COMING",
        "LBL_E3_SEP","LBL_E3_RULE1","LBL_E3_RULE2","LBL_E3_UNDER"};
    const unsigned first=resource=="mainmenu8x6_p.gui"?15:14;
    for(unsigned i=0;i<8;++i) {
        const unsigned id=first+i;const uintptr_t list=field<uintptr_t>(panel,0x24);
        if(id<unsigned(original_count)&&field<uintptr_t>(list,id*4))return false;
        const bool button=i<3;
        auto c=reinterpret_cast<uintptr_t(__cdecl*)(size_t)>(0x919723)(button?0x1d0:0x148);
        if(!c)return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t)>(button?0x41a510:0x419740)(c);
        made[allocated++]=c;
        // Same deep native GFF load as OPTMENU, but these are actual NEW tags.
        // appended kind6/kind4 records, not a shallow copy of a live C++ object.
        ExoString tag{tags[i],uint32_t(strlen(tags[i])+1)};
        reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,const ExoString*,int,int)>(0x40f620)
            (panel,c,&tag,1,1);
        if(field<int>(c,0x54)!=int(id)||!kja_gui03::member(panel,c)||!kja_gui03::valid(kja_gui03::rect(c)))return false;
        const auto donor=panel+(button?0x40c:0x1034);
        if(field<uintptr_t>(c,0)!=field<uintptr_t>(donor,0))return false;
    }
    const unsigned native_offsets[8]={0,0,0x40c,0x5dc,0xb4c,0x7ac,0,0x1554};
    for(size_t i=0;i<buttons.size();++i) {
        auto& b=buttons[i];
        b.pointer=b.binding.item==menu::Item::k1?made[1]:b.binding.item==menu::Item::k2?made[2]:
            b.binding.item==menu::Item::bug_report?made[0]:panel+native_offsets[i];
    }
    constructed=true;
    for(const auto& b:buttons)if(!resolve(generation,b.binding))return false;
    menu_note("MENUHOST02 controls constructed buttons=3 labels=5 layout_gff=alive",panel,generation);return true;
}
inline bool safe_construct(NativeMainMenuHost* host) {
    __try{return host->construct();}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool prepare_controls(uintptr_t p) {
    if(!menu_requested)return false; // MENUSWITCH02 can own the CALLs alone.
    if(!menu_installed||!capture_ui()||panel_slot(p))return false;
    if(!menu_services.controller||!menu_services.prepare||!menu_services.revalidate||!menu_services.compose||
       kja_egprofile_native::QualifiedAdapterMask!=kja_egprofile_native::RequiredAdapterMask) {
        note("MENUHOST02 fallback reason=profile-or-compositor-owner-unavailable path=retail");return false;
    }
    PanelSlot* slot=nullptr;for(auto& s:panels)if(!s.host){slot=&s;break;}
    if(!slot||next_generation==UINT64_MAX)return false;
    auto h=std::make_unique<NativeMainMenuHost>(p,++next_generation);
    if(!menu_services.prepare(p,h->generation,h->resource,h->proof)||!menu::admitted(h->proof)) {
        note("MENUHOST02 fallback reason=qualification path=retail");return false;
    }
    if(!safe_construct(h.get())){h->restore_table();h->free_owned();note("MENUHOST02 fallback reason=control-transaction path=retail");return false;}
    slot->host=std::move(h);++active_menus;return true;
}
inline void attach_registrar(uintptr_t p) {
    auto s=panel_slot(p);if(!s||!s->host->after_registrations||s->registrar||s->host->retiring)return;
    s->actions=std::make_unique<NativeActions>(*s->host);
    s->registrar=std::make_unique<menu::MainMenuRegistrar>(*menu_services.controller,*s->actions,*s->host);
    s->host->attached=s->registrar->attach(s->host->generation,s->host->resource);
    if(s->host->attached)menu_note("MENUHOST02 attach registrar=MainMenuRegistrar original_register_calls=33 controls=8",p,s->host->generation);
    else {s->registrar.reset();s->actions.reset();for(unsigned i=0;i<s->host->allocated;++i)field<unsigned>(s->host->made[i],0x48)&=~2u;
        note("MENUHOST02 fallback reason=registrar-refused path=retail");}
}
inline void dispatch(uintptr_t p,uintptr_t c,bool activate) {
    auto slot=panel_slot(p);if(!slot||!slot->host->attached)return;
    auto& h=*slot->host;if(!h.visible(h.generation)||!menu::admitted(h.qualification(h.generation)))return;
    for(auto& b:h.buttons)if(b.pointer==c&&b.claimed&&h.resolve(h.generation,b.binding)) {
        if(!(field<unsigned>(c,0x48)&8u)||!(field<unsigned>(c,0x48)&2))return;
        if(activate) {
            const int e=field<int>(c,0x4c);if(e!=0x27&&e!=0x2d)return;
            const ULONGLONG now=GetTickCount64();
            // Native mouse/controller duplicate routes share one activation.
            // Qualified clear_input also drains held edges and repeat timers.
            if(h.duplicate_window&&now-h.last_activate<200)return;
            h.duplicate_window=true;h.last_activate=now;if(h.serial==UINT64_MAX)return;++h.serial;
        } else if(field<int>(c,0x4c)!=0)return;
        b.callback(b.owner,h.generation,b.binding.item,activate?menu::MenuEvent::activate:menu::MenuEvent::focus,h.serial);return;
    }
}
inline void __fastcall native_clicked(uintptr_t p,uintptr_t,uintptr_t c) {
    if(!on_ui())return;
    __try{dispatch(p,c,true);}__except(EXCEPTION_EXECUTE_HANDLER){note("MENUHOST02 callback fault action=quarantine");}
}
inline void __fastcall native_focused(uintptr_t p,uintptr_t,uintptr_t c) {
    if(!on_ui())return;
    __try{dispatch(p,c,false);}__except(EXCEPTION_EXECUTE_HANDLER){note("MENUHOST02 focus fault action=quarantine");}
}
inline void before_destroy(uintptr_t p) {
    auto s=panel_slot(p);if(!s)return;
    // Clear callbacks while all embedded controls still exist. New allocations
    // remain alive until the base destructor has removed focus references.
    if(s->registrar&&s->host->attached)s->registrar->detach(s->host->generation);
    s->host->attached=false;s->host->retiring=true;s->host->before_detached=true;
    for(unsigned i=0;i<s->host->allocated;++i)field<unsigned>(s->host->made[i],0x48)&=~2u;
    menu_note("MENUHOST02 detach before_embedded_destructors=1 allocations_retained=8",p,s->host->generation);
}
inline void after_destroy(uintptr_t p) {
    auto s=panel_slot(p);if(!s)return;
    if(!s->host->before_detached){note("MENUHOST02 destruction-order fault HOLD allocations retained");return;}
    const auto generation=s->host->generation;
    s->host->free_owned();s->registrar.reset();s->actions.reset();s->host.reset();--active_menus;
    menu_note("MENUHOST02 destroy base_focus_removed=1 owned_controls_released=8",p,generation);
}
inline void draw_menu(uintptr_t p,int argument) {
    kja_reportupd01::poll_exit();
    auto s=panel_slot(p);bool composed=false;
    if(s&&s->host->after_registrations&&!s->registrar&&!s->host->retiring)attach_registrar(p);
    if(s&&s->registrar&&s->host->waiting_report&&kja_reportupd01::closed_serial!=s->host->report_ticket&&
       s->host->visible(s->host->generation)&&GetForegroundWindow()==*reinterpret_cast<HWND*>(0xa1b484)) {
        if(s->registrar->native_returned(s->host->generation))s->host->waiting_report=false;
    }
    if(s&&s->host->attached&&on_ui()) {
        auto& h=*s->host;
        // Options/movies/quit return must be explicitly acknowledged below.
        h.composing=true;h.galaxy_called=false;h.draw_argument=argument;
        const auto r=kja_gui03::rect(p);
        extern menu::Settings galaxy_settings;
        LARGE_INTEGER ticks{},frequency{};QueryPerformanceCounter(&ticks);QueryPerformanceFrequency(&frequency);
        if(frequency.QuadPart>0)composed=s->registrar->frame(double(ticks.QuadPart)/double(frequency.QuadPart),r.w,r.h,galaxy_settings);
        // With galaxy disabled the complete compositor still owns the other passes.
        if(composed&&!h.galaxy_called&&h.visible(h.generation)&&menu::admitted(h.qualification(h.generation)))
            composed=menu_services.compose(p,argument,h.generation,menu::GalaxyDraw{},0);
        h.composing=false;
        if(composed&&!h.composed_logged){h.composed_logged=true;
            menu_note("MENUHOST02 draw compositor=qualified galaxy=owned-pass gl_restore=owner",p,h.generation);}
    }
    if(!composed)reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(0x40ec90)(p,argument);
}
// Called only by the qualified subpage/report lifecycle owner, after close.
inline bool native_returned(uintptr_t p) {
    auto s=panel_slot(p);return on_ui()&&s&&s->registrar&&s->registrar->native_returned(s->host->generation);
}
} // namespace kja_menuhost02

namespace kja_menuhost02 {
// Native class/dependent-state, persistent identity and award ABIs are not
// established by MENUHOST01. These services belong to their qualified owners.
// In particular, SetClass at 0x844ec0 writes ONE BYTE, not a class transaction.
struct CreatorServices {
    bool (*seed_auth)(const kja_egprofile::Profile&,const creator::Context&,uintptr_t)=nullptr;
    bool (*seed_prepare)(uintptr_t,creator::BaseClass)=nullptr;
    bool (*seed_dependents)(uintptr_t,creator::BaseClass)=nullptr;
    bool (*seed_read)(uintptr_t,std::vector<creator::ClassEntry>&,bool&)=nullptr;
    bool (*seed_rollback)(uintptr_t)=nullptr;
    void (*seed_quarantine)(uintptr_t)=nullptr;
    bool (*reveal_auth)(const kja_egprofile::Profile&,const creator::Context&,const creator::RevealSite&)=nullptr;
    bool (*reveal_prepare)(const creator::RevealSite&,const creator::RevealIdentity&)=nullptr;
    bool (*reveal_write)(const creator::RevealSite&,const creator::RevealIdentity&)=nullptr;
    bool (*reveal_read)(const creator::RevealSite&,creator::RevealIdentity&)=nullptr;
    bool (*reveal_commit)(const creator::RevealSite&)=nullptr;
    void (*reveal_abort)(const creator::RevealSite&)=nullptr;
    bool (*training_auth)(const creator::TrainingKey&,const creator::Context&)=nullptr;
    creator::TrainingRecovery (*training_recover)(const creator::TrainingKey&,unsigned)=nullptr;
    // Sole K1FIX01 writer must create+flush its pending durable record BEFORE
    // dispatch and reconcile/commit native readback; absence of a file is not
    // proof that an award was never dispatched. Never dispatch twice on unknown.
    bool (*training_pending_flush)(const creator::TrainingKey&,const creator::TrainingIntent&)=nullptr;
    bool (*training_dispatch_k1fix)(const creator::TrainingKey&,const char*)=nullptr;
    bool (*training_reconcile_commit)(const creator::TrainingKey&,const creator::TrainingIntent&)=nullptr;
};
inline CreatorServices creator_services{};
inline bool creator_owner_bound=false;
inline bool bind_creator(const CreatorServices& s) {
    if(!on_ui()||!exact||!creator_installed||active_creators||
       kja_egprofile_native::QualifiedAdapterMask!=kja_egprofile_native::RequiredAdapterMask||
       !s.seed_auth||!s.seed_prepare||!s.seed_dependents||!s.seed_read||!s.seed_rollback||!s.seed_quarantine||
       !s.reveal_auth||!s.reveal_prepare||!s.reveal_write||!s.reveal_read||!s.reveal_commit||!s.reveal_abort||
       !s.training_auth||!s.training_recover||!s.training_pending_flush||!s.training_dispatch_k1fix||!s.training_reconcile_commit)return false;
    creator_services=s;creator_owner_bound=true;return true;
}
inline bool creator_ready(){return on_ui()&&exact&&creator_requested&&creator_installed&&creator_owner_bound&&
    kja_egprofile_native::QualifiedAdapterMask==kja_egprofile_native::RequiredAdapterMask;}
class NativeSeedHost final:public creator::SeedHost {
    uintptr_t stats_;bool prepared_=false,changed_=false,seeded_=false;
public:
    explicit NativeSeedHost(uintptr_t stats):stats_(stats){}
    bool pre_calculation(const kja_egprofile::Profile& p,const creator::Context& c) override {
        return creator_ready()&&stats_&&creator_services.seed_auth(p,c,stats_);
    }
    bool seed_atomic(creator::BaseClass value) override {
        if(!creator_ready()||unsigned(value)>2||seeded_||prepared_)return false;
        // Owner snapshots ALL dependencies and verifies effective K1 rules.
        // level-one state and no calculation before the known native byte write.
        if(!creator_services.seed_prepare(stats_,value))return false;
        prepared_=true;
        reinterpret_cast<void(__thiscall*)(uintptr_t,unsigned,unsigned)>(0x844ec0)(stats_,0,unsigned(value));
        changed_=true;
        if(field<unsigned char>(stats_,0xf8)!=unsigned(value)||!creator_services.seed_dependents(stats_,value))return false;
        seeded_=true;return true;
    }
    bool readback(std::vector<creator::ClassEntry>& result,bool& started) override {
        return creator_ready()&&seeded_&&creator_services.seed_read(stats_,result,started)&&
            result.size()==1&&result[0].level==1&&result[0].id==field<unsigned char>(stats_,0xf8);
    }
    void quarantine() override {
        const bool restored=!changed_||creator_services.seed_rollback(stats_);
        seeded_=false;
        creator_services.seed_quarantine(stats_);
        note(restored?"MENUHOST02 seed quarantined rollback=complete creator_must_abort=1":
            "MENUHOST02 seed quarantined rollback=failed creator_must_abort=1 HOLD");
    }
};
class NativeRevealHost final:public creator::RevealHost {
    creator::RevealSite bound_{};creator::RevealIdentity expected_{};bool authenticated_=false,pending_=false;
    bool same_site(const creator::RevealSite& s) const {
        return authenticated_&&s.target==bound_.target&&s.source==bound_.source&&s.tag==bound_.tag&&
            s.spawn_template==bound_.spawn_template&&s.spawn_generation==bound_.spawn_generation;
    }
public:
    bool authenticate(const kja_egprofile::Profile& p,const creator::Context& c,const creator::RevealSite& s) override {
        if(!creator_ready()||authenticated_||!creator_services.reveal_auth(p,c,s))return false;
        bound_=s;authenticated_=true;return true;
    }
    bool apply_atomic(const creator::RevealSite& s,const creator::RevealIdentity& identity) override {
        if(!creator_ready()||!same_site(s)||pending_||!creator_services.reveal_prepare(s,identity))return false;
        pending_=true;expected_=identity;
        // Qualified owner updates logical recipe, fullbody, body/head/hair/C4.
        // portrait, sex, eight choices and outfit in ONE persistent transaction.
        // DuplicateHeadAppearance alone is deliberately not used as this writer.
        return creator_services.reveal_write(s,identity);
    }
    bool readback(const creator::RevealSite& s,creator::RevealIdentity& identity) override {
        if(!creator_ready()||!same_site(s)||!pending_||!creator_services.reveal_read(s,identity)||
           !creator::same_reveal_identity(expected_,identity))return false;
        if(!creator_services.reveal_commit(s))return false;pending_=false;return true;
    }
    void quarantine(const creator::RevealSite& s) override {
        if(same_site(s)){creator_services.reveal_abort(s);pending_=false;authenticated_=false;}
        note("MENUHOST02 reveal quarantined conversation_must_not_start=1");
    }
};
class NativeTrainingHost final:public creator::TrainingHost {
    creator::TrainingKey key_{};bool authenticated_=false,recovery_checked_=false,pending_=false,fresh_=false;
    bool same_key(const creator::TrainingKey& k) const {
        return authenticated_&&key_.campaign==k.campaign&&key_.profile==k.profile&&key_.save==k.save&&
            key_.protagonist==k.protagonist&&key_.operation==k.operation&&key_.path==k.path;
    }
public:
    bool authenticate(const creator::TrainingKey& k,const creator::Context& c) override {
        if(!creator_ready()||authenticated_||!creator_services.training_auth(k,c))return false;
        key_=k;authenticated_=true;return true;
    }
    creator::TrainingRecovery recover(const creator::TrainingKey& k,unsigned jedi) override {
        if(!creator_ready()||!same_key(k)||recovery_checked_)return creator::TrainingRecovery::refused;
        recovery_checked_=true;
        const auto result=creator_services.training_recover(k,jedi);fresh_=result==creator::TrainingRecovery::absent;return result;
    }
    bool dispatch_journaled(const creator::TrainingKey& k,const creator::TrainingIntent& intent,const char* script) override {
        const unsigned jedi=k.path==1?3u:k.path==2?5u:4u;
        if(!creator_ready()||!same_key(k)||!recovery_checked_||!fresh_||pending_||!script||strcmp(script,"k_pdan_makejedi")||
           intent.owner!="K1FIX01_v002"||intent.operation!=k.operation||intent.jedi!=jedi||intent.xp_target<intent.xp_before)return false;
        if(!creator_services.training_pending_flush(k,intent))return false;
        pending_=true; // remains consumed on failure; recovery is the ONLY next path
        note("MENUHOST02 training pending=durable owner=K1FIX01_v002 writer=k_pdan_makejedi");
        if(!creator_services.training_dispatch_k1fix(k,script))return false;
        if(!creator_services.training_reconcile_commit(k,intent))return false;
        note("MENUHOST02 training complete=readback-and-committed owner=K1FIX01_v002");return true;
    }
};
// These entries are actual concrete instances. The seed entry MUST be called
// by a qualified creator boundary which can abort before any calculation when
// quarantined. MENUHOST02 cannot invent that boundary's unwind/cleanup ABI.
inline creator::SeedResult seed_before_calculation(const kja_egprofile::Profile& p,const creator::Context& c,
        unsigned choice,uintptr_t stats) {
    if(!creator_ready())return creator::SeedResult::refused;
    NativeSeedHost host(stats);++active_creators;
    struct Done{~Done(){--active_creators;}} done;
    const auto result=creator::seed_native_class(p,c,choice,host);
    if(result==creator::SeedResult::ready)note("MENUHOST02 seed ready class_readback=level1 calculations_started=0");
    return result;
}
inline bool reveal_captured_spawn(const kja_egprofile::Profile& p,const creator::Context& c,const std::string& catalog,
        const creator::RevealSite& site,const creator::RevealIdentity& identity) {
    if(!creator_ready())return false;NativeRevealHost host;
    const bool ok=creator::reveal_native_identity(p,c,catalog,site,identity,host);
    if(ok)note("MENUHOST02 reveal complete=identity-readback-and-committed captured_spawn=1");return ok;
}
inline bool train_bound_once(const kja_egprofile::Profile& p,const creator::Context& c,const creator::TrainingKey& key,
        const std::vector<creator::ClassEntry>& classes,unsigned path,uint64_t xp,uint64_t threshold) {
    if(!creator_ready())return false;NativeTrainingHost host;
    return creator::train_native_once(p,c,key,classes,path,xp,threshold,host);
}
} // namespace kja_menuhost02

// Included after menu_switch_core_MENUSWITCH02_v001.h, at file scope.
// Also included verbatim by the Windows request fixture. No game-memory access.
namespace kja_menuswitch02 {
inline std::uint64_t ticks(FILETIME t) {return (std::uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime;}
inline bool discard(HANDLE h) {
    FILE_DISPOSITION_INFO d{};d.DeleteFile=TRUE;
    if(SetFileInformationByHandle(h,FileDispositionInfo,&d,sizeof(d)))return true;
    // A complete but unflushed request must not remain actionable after failure.
    LARGE_INTEGER zero{};
    return SetFilePointerEx(h,zero,nullptr,FILE_BEGIN)&&SetEndOfFile(h)&&FlushFileBuffers(h);
}
struct RequestFile {
    HANDLE h=INVALID_HANDLE_VALUE;
    const char* reason="io";
    // The caller closes only after PostQuitMessage, or discards before any refusal.
    bool write(const wchar_t* directory,Campaign source,Campaign target,DWORD pid,Action action=Action::none) {
        wchar_t file[MAX_PATH]{};
        if(source==Campaign::invalid||target==Campaign::invalid||source==target||!pid||
           !directory||wcslen(directory)+48>=MAX_PATH){reason="request-path";return false;}
        // Do not follow a redirected patches directory or request-file reparse point.
        HANDLE dir=CreateFileW(directory,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
            nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(dir==INVALID_HANDLE_VALUE){reason="patches-directory";return false;}
        BY_HANDLE_FILE_INFORMATION di{};
        const bool directory_ok=GetFileInformationByHandle(dir,&di)&&
            (di.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&!(di.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT);
        if(!directory_ok){CloseHandle(dir);reason="patches-directory-type";return false;}
        swprintf_s(file,MAX_PATH,L"%s\\kja_campaign_switch_v001.request",directory);
        h=CreateFileW(file,GENERIC_WRITE|DELETE,FILE_SHARE_READ,nullptr,CREATE_NEW,
            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(h==INVALID_HANDLE_VALUE) {
            const DWORD error=GetLastError();
            if(error!=ERROR_FILE_EXISTS&&error!=ERROR_ALREADY_EXISTS){CloseHandle(dir);reason="create-new";return false;}
            // Hold the exact old file without writer/delete sharing; remove by HANDLE.
            // never by a pathname sampled before a race. No unbounded retry loop.
            HANDLE old=CreateFileW(file,FILE_READ_ATTRIBUTES|DELETE,FILE_SHARE_READ,nullptr,
                OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
            if(old==INVALID_HANDLE_VALUE){CloseHandle(dir);reason="request-busy";return false;}
            BY_HANDLE_FILE_INFORMATION info{};FILETIME now{};GetSystemTimeAsFileTime(&now);
            const bool stale=GetFileInformationByHandle(old,&info)&&
                !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&info.nNumberOfLinks==1&&
                replaceable(ticks(now),ticks(info.ftLastWriteTime));
            if(!stale){CloseHandle(old);CloseHandle(dir);reason="request-fresh-or-invalid";return false;}
            FILE_DISPOSITION_INFO d{};d.DeleteFile=TRUE;
            const bool removed=SetFileInformationByHandle(old,FileDispositionInfo,&d,sizeof(d))!=FALSE;
            CloseHandle(old);
            if(!removed){CloseHandle(dir);reason="stale-remove";return false;}
            h=CreateFileW(file,GENERIC_WRITE|DELETE,FILE_SHARE_READ,nullptr,CREATE_NEW,
                FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
            if(h==INVALID_HANDLE_VALUE){CloseHandle(dir);reason="stale-create-race";return false;}
        }
        // dir's no-delete share holds its identity throughout create/write/flush.
        SYSTEMTIME utc{};GetSystemTime(&utc);char text[192]{},stamp[32]{};
        sprintf_s(stamp,"%04u-%02u-%02uT%02u:%02u:%02uZ",unsigned(utc.wYear),unsigned(utc.wMonth),
            unsigned(utc.wDay),unsigned(utc.wHour),unsigned(utc.wMinute),unsigned(utc.wSecond));
        const int count=request_bytes03(text,sizeof(text),source,target,pid,stamp,action);
        DWORD written=0;
        const bool ok=count>0&&WriteFile(h,text,DWORD(count),&written,nullptr)&&written==DWORD(count)&&FlushFileBuffers(h);
        if(!ok){const bool cleaned=discard(h);CloseHandle(h);h=INVALID_HANDLE_VALUE;
            CloseHandle(dir);reason=cleaned?"write-or-flush":"write-or-flush-cleanup-HOLD";return false;}
        CloseHandle(dir);reason="written";return true;
    }
    void close() {if(h!=INVALID_HANDLE_VALUE){CloseHandle(h);h=INVALID_HANDLE_VALUE;}}
};
} // namespace kja_menuswitch02

// Injected at file scope immediately before MENUHOST02's shared call wrappers.
// MENUHOST02 owns all five CALL sites and its original install/rollback logic.
namespace kja_menuswitch02 {
using kja_gui03::field;
using kja_gui03::ExoString;
inline bool requested=false,other_ready=false;
inline Campaign source=Campaign::invalid;
inline wchar_t request_directory[MAX_PATH]{};
inline char early_log[16][256]{};inline unsigned early_count=0;
inline void flush_log() {
    if(!kja_menuhost02::report)return;
    for(unsigned i=0;i<early_count;++i)kja_menuhost02::note(early_log[i]);
    early_count=0;
}
inline void note(const char* text) {
    if(kja_menuhost02::report){flush_log();kja_menuhost02::note(text);}
    else if(early_count<16)strcpy_s(early_log[early_count++],text);
    else kja_menuhost02::note(text);
}
inline void refused(const char* why) {
    char line[256];sprintf_s(line,"MENUSWITCH02 click refused reason=%s",why);note(line);
}
// Called during immutable configuration, never from a worker UI call.
inline SwitchMode mode03=SwitchMode::select;
inline Session03 session03{};
inline Campaign ini_source=Campaign::invalid;
inline bool ini_ready=false,action_consumed03=false;
inline Pending03 pending03{};
inline unsigned other_slot03=1;
inline bool same_session348(const Session03& a,const Session03& b) {
    return a.extended && b.extended && a.running==b.running && a.launch==b.launch &&
        a.launcher_start==b.launcher_start && std::strcmp(a.nonce,b.nonce)==0;
}
inline bool session_clock348(uint64_t now,uint64_t born,uint64_t written,const Session03& candidate,const Session03& bound) {
    return now>=born && written<=now && written>=candidate.launcher_start &&
        fresh03(born,candidate.launch,candidate.launcher_start) &&
        (written<=born || fresh03(now,candidate.launch,candidate.launcher_start) || same_session348(candidate,bound));
}
inline bool launcher_session(Campaign& campaign,bool& ready,Session03* observed=nullptr) {
    wchar_t exe[MAX_PATH]{};const DWORD n=GetModuleFileNameW(nullptr,exe,MAX_PATH);
    wchar_t* slash=wcsrchr(exe,L'\\');if(!n||n>=MAX_PATH||!slash)return false;*slash=0;
    wchar_t directory[MAX_PATH]{},file[MAX_PATH]{};
    if(swprintf_s(directory,MAX_PATH,L"%s\\patches",exe)<0||
       swprintf_s(file,MAX_PATH,L"%s\\kja_campaign_session_v001.ini",directory)<0)return false;
    HANDLE dir=CreateFileW(directory,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,
        OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(dir==INVALID_HANDLE_VALUE)return false;
    BY_HANDLE_FILE_INFORMATION di{};
    const bool directory_ok=GetFileInformationByHandle(dir,&di)&&(di.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&
        !(di.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT);
    if(!directory_ok){CloseHandle(dir);return false;}
    HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE){const DWORD e=GetLastError();CloseHandle(dir);return e==ERROR_FILE_NOT_FOUND;}
    BY_HANDLE_FILE_INFORMATION info{};char raw[513]{};DWORD got=0;Session03 parsed;
    bool ok=GetFileInformationByHandle(h,&info)&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
        info.nNumberOfLinks==1&&!info.nFileSizeHigh&&info.nFileSizeLow<=512&&
        ReadFile(h,raw,512,&got,nullptr)&&got==info.nFileSizeLow&&parse_session03(raw,got,parsed);
    if(ok&&parsed.extended) {
        FILETIME now{},born{},exit{},kernel{},user{};GetSystemTimeAsFileTime(&now);
        ok=GetProcessTimes(GetCurrentProcess(),&born,&exit,&kernel,&user)&&
            session_clock348(ticks(now),ticks(born),ticks(info.ftLastWriteTime),parsed,session03);
    }
    CloseHandle(h);CloseHandle(dir);if(!ok)return false;
    if (session03.extended && !same_session348(parsed,session03)) return false;
    if (observed) *observed=parsed;
    else {session03=parsed;other_slot03=parsed.other_slot;}
    campaign=parsed.running;ready=parsed.ready;return true;
}
} // namespace kja_menuswitch02

bool kja::taris_return181::readPlayIdentity(flight::fs::path& root, std::string& nonce)
{
    auto campaign = kja_menuswitch02::Campaign::invalid;
    bool ready = false;
    kja_menuswitch02::Session03 session;
    if (!kja_menuswitch02::launcher_session(campaign, ready, &session) || !session.extended ||
        campaign != kja_menuswitch02::Campaign::k1) return false;
    wchar_t exe[MAX_PATH]{};
    const auto length = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (!length || length >= MAX_PATH) return false;
    root = flight::fs::path(exe).parent_path();
    nonce = session.nonce;
    return flight::hexPin(nonce, 32);
}

namespace kja_menuswitch02 {
inline void read_action03() {
    if(mode03!=SwitchMode::select||!session03.extended||action_consumed03)return;
    wchar_t file[MAX_PATH]{};
    if(swprintf_s(file,MAX_PATH,L"%s\\kja_campaign_action_v002.request",request_directory)<0)return;
    HANDLE dir=CreateFileW(request_directory,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,
        OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(dir==INVALID_HANDLE_VALUE){refused("action-directory");return;}
    BY_HANDLE_FILE_INFORMATION di{};
    if(!GetFileInformationByHandle(dir,&di)||!(di.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||
       (di.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)){CloseHandle(dir);refused("action-directory-type");return;}
    HANDLE h=CreateFileW(file,GENERIC_READ|DELETE,0,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE){const DWORD e=GetLastError();CloseHandle(dir);
        if(e!=ERROR_FILE_NOT_FOUND)refused("action-open");return;}
    BY_HANDLE_FILE_INFORMATION info{};char raw[257]{};DWORD got=0;Action action=Action::none;
    const bool regular=GetFileInformationByHandle(h,&info)&&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&info.nNumberOfLinks==1;
    FILETIME now{};GetSystemTimeAsFileTime(&now);
    const bool valid=regular&&!info.nFileSizeHigh&&info.nFileSizeLow<=256&&ReadFile(h,raw,256,&got,nullptr)&&
        got==info.nFileSizeLow&&parse_action03(raw,got,session03,ticks(now),ticks(info.ftLastWriteTime),action);
    FILE_DISPOSITION_INFO d{};d.DeleteFile=TRUE;
    // Delete this exact regular file BEFORE arming. Even malformed regular bytes
    // are consumed once. Unsafe types/links are preserved and never executed.
    const bool consumed=regular&&SetFileInformationByHandle(h,FileDispositionInfo,&d,sizeof(d));
    CloseHandle(h);CloseHandle(dir);
    if(consumed) action_consumed03=true;
    if(!valid||!consumed){refused(valid?"action-consume":"action-format-identity-age-or-type");return;}
    pending03.action=action;pending03.issued=session03.launch;pending03.start=session03.launcher_start;
    note("MENUSWITCH03 action armed file_consumed=1 waiting_for_idle=1");
}

inline void configure(const wchar_t* ini) {
    wchar_t flag[8]{};
    const DWORD n=GetPrivateProfileStringW(L"kja",L"menu_campaign_switch",L"0",flag,8,ini);
    if(n!=1||flag[0]!=L'1')return; // Default zero: no hooks, controls or I/O added.
    wchar_t mode_text[16]{};
    const DWORD mode_n=GetPrivateProfileStringW(L"kja",L"menu_campaign_switch_mode",L"select",mode_text,16,ini);
    mode03=mode_n==6&&!wcscmp(mode_text,L"select")?SwitchMode::select:
        mode_n==7&&!wcscmp(mode_text,L"restart")?SwitchMode::restart:SwitchMode::invalid;
    if(mode03==SwitchMode::invalid){refused("switch-mode");return;}
    // Side-file values override these legacy defaults when present and valid.
    wchar_t folder[8]{},ready[8]{};
    DWORD f=GetPrivateProfileStringW(L"kja",L"campaign_folder",L"",folder,8,ini);
    if(!f)f=GetPrivateProfileStringW(L"kja",L"campaign",L"",folder,8,ini);
    source=f==2&&!wcscmp(folder,L"k1")?Campaign::k1:f==2&&!wcscmp(folder,L"k2")?Campaign::k2:Campaign::invalid;
    const DWORD r=GetPrivateProfileStringW(L"kja",L"campaign_other_ready",L"0",ready,8,ini);
    other_ready=r==1&&ready[0]==L'1';
    ini_source=source; ini_ready=other_ready;
    if(!launcher_session(source,other_ready) ||
       (ini_source!=Campaign::invalid && source!=ini_source)) {
        source=ini_source;other_ready=false;session03=Session03{};
        note("MENUSWITCH02 waiting for matching launcher session");
    }
    // The request is ALWAYS relative to swkotor2.exe, never the working directory.
    wchar_t exe[MAX_PATH]{};const DWORD e=GetModuleFileNameW(nullptr,exe,MAX_PATH);
    wchar_t* slash=wcsrchr(exe,L'\\');
    if(!e||e>=MAX_PATH||!slash){note("MENUSWITCH02 attach refused reason=exe-path hooks=unchanged");return;}
    *slash=0;
    if(wcslen(exe)+10>=MAX_PATH){note("MENUSWITCH02 attach refused reason=exe-path-length hooks=unchanged");return;}
    swprintf_s(request_directory,MAX_PATH,L"%s\\patches",exe);
    requested=true;read_action03();
}
struct Slot {
    uintptr_t panel=0,control[2]{};
    kja_menuhost02::Handler saved[2][3]{};
    int original_count=0;unsigned allocated=0;
    uint64_t next_layout_probe=0;
    bool registrations=false,attached=false,retiring=false,quit=false,fault=false;
    bool campaign_title_drawn=false;
    unsigned switch13_pending=0;Campaign switch13_target=Campaign::invalid;Action switch350_action=Action::none;
    ULONGLONG switch13_until=0,switch13_poll=0,switch350_limit=0;
    int hover=-1;ULONGLONG last_click=0;bool clicked_once=false;
    Campaign selected03=source;
    uintptr_t original03=0,alternate03=0;bool pending_wait03=false;
    kja_menuhost02::Handler action_saved03[2][2]{};
};
inline Slot slots[4]{};
inline Slot* slot(uintptr_t p){for(auto& s:slots)if(s.panel==p)return &s;return nullptr;}
inline void __fastcall clicked(uintptr_t,uintptr_t,uintptr_t);
inline void __fastcall focused(uintptr_t,uintptr_t,uintptr_t);
inline void __fastcall blurred(uintptr_t,uintptr_t,uintptr_t);
inline constexpr int switch_events[3]={0,0x27,0x2d}; // GUI IDs, never VM opcodes.
inline uintptr_t callback(unsigned e) {return e?reinterpret_cast<uintptr_t>(&clicked):reinterpret_cast<uintptr_t>(&focused);}
inline bool live_control(const Slot& s,unsigned i) {
    return i<2&&s.control[i]&&field<uintptr_t>(s.panel,0)==0x9a597c&&
        kja_gui03::member(s.panel,s.control[i])&&
        field<uintptr_t>(s.control[i],0)==field<uintptr_t>(s.panel+0x40c,0);
}
// Exact engine field evidence is in HOOK_EVIDENCE_v001.json. Unknown/fault => false.
inline Safety sample(const Slot& s,bool campaign_button=false) {
    Safety q{};q.enabled=requested;q.exact=kja_menuhost02::exact&&kja_menuhost02::menu_installed;
    q.ui=kja_menuhost02::on_ui();q.attached=s.attached&&!s.fault;
    q.retiring=s.retiring;q.quit_posted=s.quit;
    if(!q.ui||!q.exact||!s.panel)return q;
    const uintptr_t p=s.panel;
    const unsigned flags=field<unsigned>(p,0x48);
    // Stock New/Load keep native readiness. Campaign tabs may use a completed title draw.
    q.main_menu=field<uintptr_t>(p,0)==0x9a597c&&(flags&0x40)&&!(flags&0x300)&&
        (field<int>(p,0x1c98)!=0||(campaign_button&&s.campaign_title_drawn));
    const HWND window=*reinterpret_cast<HWND*>(0xa1b484);
    q.foreground=window&&GetForegroundWindow()==window&&GetWindowThreadProcessId(window,nullptr)==GetCurrentThreadId();
    const uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);
    const uintptr_t client=app?field<uintptr_t>(app,4):0;
    const uintptr_t ci=client?field<uintptr_t>(client,4):0;
    if(!ci)return q;
    // The client keeps its module object (CSWCModule, client internal+0x18) from start-up on; a module is
    // loaded only while that object holds an area (+0x48). Client internal+0x288 is 1 while no world runs (set by the
    // main loop before a world exists and by the client's unload, cleared when an area is entered).
    const uintptr_t module=field<uintptr_t>(ci,0x18);
    q.module_absent=(!module||field<uintptr_t>(module,0x48)==0)&&field<unsigned>(ci,0x288)==1;
    const uintptr_t manager=field<uintptr_t>(ci,0x274);
    if(!manager||manager!=field<uintptr_t>(p,0x1c))return q;
    const uintptr_t list=field<uintptr_t>(manager,0x88),focus=field<uintptr_t>(manager,0x94);
    q.sole_panel=field<int>(manager,0x8c)==1&&list&&field<uintptr_t>(list,0)==p;
    // The main menu sits in the panel list only; the modal stack (+0x94 / +0x98) is empty at an idle menu.
    const int modal=field<int>(manager,0x98);
    q.top_focus=modal==0||(modal==1&&focus&&field<uintptr_t>(focus,0)==p);
    const uintptr_t movie_wrapper=field<uintptr_t>(ci,0x130);
    const uintptr_t movie=movie_wrapper?field<uintptr_t>(movie_wrapper,0):0;
    const uintptr_t ig=field<uintptr_t>(ci,0x40);
    q.transition_idle=!(field<unsigned>(ci,0x3d8)&8u)&&
        (!movie||field<unsigned>(movie,0x30)==0)&&(!ig||
        (!field<unsigned>(ig,0xcc)&&!field<unsigned>(ig,0xc8)&&!field<unsigned>(ig,0xf0)));
    // No module, no load, sole main menu, and this synchronous UI callback.
    // a module save cannot be in progress. No save thread/provider is invented.
    q.save_idle=q.module_absent&&q.transition_idle&&q.sole_panel&&q.top_focus;
    return q;
}
inline void rollback_layout(Slot& s) {
    const uintptr_t list=field<uintptr_t>(s.panel,0x24);
    const int count=field<int>(s.panel,0x28);
    for(unsigned i=0;i<s.allocated;++i)if(s.control[i]) {
        const int id=field<int>(s.control[i],0x54);
        if(list&&id>=0&&id<count&&count<=128&&field<uintptr_t>(list,unsigned(id)*4)==s.control[i])
            field<uintptr_t>(list,unsigned(id)*4)=0;
    }
    field<int>(s.panel,0x28)=s.original_count;
    for(unsigned i=s.allocated;i>0;--i)if(s.control[i-1])kja_gui03::destroy_control(s.control[i-1]);
    s=Slot{};--kja_menuhost02::active_menus;
}
inline void prepare(uintptr_t p) {
    if(!kja_menuhost02::menu_installed||!requested||source==Campaign::invalid||!kja_menuhost02::capture_ui()||slot(p))return;
    // If a future real MenuServices owner constructed its controls, it owns them.
    if(kja_menuhost02::panel_slot(p)){note("MENUSWITCH02 attach refused reason=existing-menu-host controls=0");return;}
    if(field<uintptr_t>(p,0)!=0x9a597c||!field<uintptr_t>(p,0x30))return;
    Slot* found=nullptr;for(auto& s:slots)if(!s.panel){found=&s;break;}
    if(!found){note("MENUSWITCH02 attach refused reason=slot-capacity");return;}
    auto& s=*found;s.panel=p;s.selected03=source;s.original_count=field<int>(p,0x28);
    if(s.original_count<1||s.original_count>120||!field<uintptr_t>(p,0x24)){s=Slot{};return;}
    ++kja_menuhost02::active_menus; // Also excludes late MenuServices bind/uninstall.
    const unsigned first=(field<unsigned>(p,0x48)&1u)?15u:14u;
    const char* tags[2]={"BTN_EG_K1","BTN_EG_K2"};
    for(unsigned i=0;i<2;++i) {
        const int id=int(first+1+i);const uintptr_t list=field<uintptr_t>(p,0x24);
        if(id<s.original_count&&field<uintptr_t>(list,unsigned(id)*4)){rollback_layout(s);note("MENUSWITCH02 attach refused reason=occupied-id");return;}
        auto c=reinterpret_cast<uintptr_t(__cdecl*)(size_t)>(0x919723)(0x1d0);
        if(!c){rollback_layout(s);note("MENUSWITCH02 attach refused reason=allocation");return;}
        reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x41a510)(c);
        s.control[s.allocated++]=c;
        ExoString tag{tags[i],uint32_t(strlen(tags[i])+1)};
        reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,const ExoString*,int,int)>(0x40f620)(p,c,&tag,1,1);
        if(!live_control(s,i)||field<int>(c,0x54)!=id||!kja_gui03::valid(kja_gui03::rect(c))) {
            rollback_layout(s);note("MENUSWITCH02 attach refused reason=gff-control-readback");return;
        }
    }
    note("MENUSWITCH02 control created buttons=2 source=folder native_gff=1 providers=0");
}
inline void registrations_done(uintptr_t p) {auto s=slot(p);if(s)s->registrations=true;}
inline bool native_calls03() {
    static const unsigned char b00418360[]={0x55,0x8b,0xec,0x83,0xec,0x8,0x89,0x4d,0xf8,0x6a,0x0,0x6a,0x0,0x68,0x25,0x69};
    if(std::memcmp(reinterpret_cast<const void*>(0x00418360),b00418360,sizeof(b00418360)))return false;
    static const unsigned char b004183b0[]={0x55,0x8b,0xec,0x83,0xec,0x8,0x89,0x4d,0xf8,0x83,0x7d,0x8,0x0,0x75,0x4,0x33};
    if(std::memcmp(reinterpret_cast<const void*>(0x004183b0),b004183b0,sizeof(b004183b0)))return false;
    static const unsigned char b00461aa0[]={0x55,0x8b,0xec,0x51,0x89,0x4d,0xfc,0x8b,0x45,0xfc,0x8b,0x88,0x94,0x0,0x0,0x0};
    if(std::memcmp(reinterpret_cast<const void*>(0x00461aa0),b00461aa0,sizeof(b00461aa0)))return false;
    static const unsigned char b0077d840[]={0x55,0x8b,0xec,0x83,0xec,0x8,0x89,0x4d,0xf8,0x8b,0x45,0xf8,0x83,0xb8,0xbc,0x3};
    if(std::memcmp(reinterpret_cast<const void*>(0x0077d840),b0077d840,sizeof(b0077d840)))return false;
    static const unsigned char b00882230[]={0x55,0x8b,0xec,0x6a,0xff,0x68,0x8b,0x4a,0x97,0x0,0x64,0xa1,0x0,0x0,0x0,0x0};
    if(std::memcmp(reinterpret_cast<const void*>(0x00882230),b00882230,sizeof(b00882230)))return false;
    static const unsigned char b008827a0[]={0x55,0x8b,0xec,0x6a,0xff,0x68,0xf3,0x4a,0x97,0x0,0x64,0xa1,0x0,0x0,0x0,0x0};
    if(std::memcmp(reinterpret_cast<const void*>(0x008827a0),b008827a0,sizeof(b008827a0)))return false;
    return true;
}
// No new detour. These helpers run only from captured UI callbacks.
inline uintptr_t action_control03(const Slot& s,unsigned i){return s.panel+(i?0x5dc:0x40c);}
inline uintptr_t action_callback03(unsigned i){return i?0x8827a0:0x882230;}
inline void __fastcall action_clicked03(uintptr_t,uintptr_t,uintptr_t);
inline bool scene_members03(const Slot& s) {
    const uintptr_t scene=s.panel+0x3d8,list=field<uintptr_t>(scene,0x1c);
    const int count=field<int>(scene,0x20);
    return list&&count==(s.alternate03?2:1)&&field<uintptr_t>(list,0)==s.original03&&
        (!s.alternate03||field<uintptr_t>(list,4)==s.alternate03)&&s.original03&&
        field<uintptr_t>(s.original03,0)==0x98b5cc&&
        (!s.alternate03||field<uintptr_t>(s.alternate03,0)==0x98b5cc)&&
        field<uintptr_t>(scene,0x14)&&field<uintptr_t>(scene,0x18)&&
        (!field<uintptr_t>(s.panel,0x1ca0)||field<uintptr_t>(field<uintptr_t>(s.panel,0x1ca0),0)==0x99ee14);
}
inline void attach_model03(uintptr_t model,uintptr_t scene) {
    // Gob::SetScene -> old scene Remove(model), new scene Add(model).
    reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(0x461aa0)(model,scene);
}
inline void attach_player03(uintptr_t player,uintptr_t scene) {
    if(player)reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(0x77d840)(player,scene);
}
inline void camera03(uintptr_t panel,uintptr_t model) {
    const uintptr_t camera=field<uintptr_t>(panel+0x3d8,0x18),vt=field<uintptr_t>(camera,0);
    reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,const char*,int)>(field<uintptr_t>(vt,0x74))
        (camera,model,"camerahook",0);
    // Exact same FOV as the constructor (bits 0x41b5ced9).
    const uint32_t bits=0x41b5ced9;float fov=0;std::memcpy(&fov,&bits,sizeof(fov));
    reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(field<uintptr_t>(vt,0x44))(camera,fov);
}
inline void labels03(Slot& s) {
    for(unsigned i=0;i<2;++i) {
        const auto side=i?Campaign::k2:Campaign::k1;
        const bool ready=side==source||other_ready;const auto c=s.control[i];
        reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,int)>(0x414840)(c+0x84,texture(s.selected03,side,ready,false),0);
        reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,int)>(0x414840)(c+0xfc,texture(s.selected03,side,ready,true),0);
    }
}
inline bool select_scene03(Slot& s,Campaign selected) {
    if(!safe(sample(s)))return false;
    const uintptr_t scene=s.panel+0x3d8,scene_node=field<uintptr_t>(scene,0x14);
    if(!s.original03) {
        const uintptr_t list=field<uintptr_t>(scene,0x1c);
        if(!list||field<int>(scene,0x20)!=1)return false;
        s.original03=field<uintptr_t>(list,0);
    }
    if(!scene_members03(s))return false;
    const uintptr_t player=field<uintptr_t>(s.panel,0x1ca0);
    if(selected!=source&&!s.alternate03) {
        const unsigned slot=selected==Campaign::k1?1:remote_slot(other_slot03);
        char resref[17]{};sprintf_s(resref,"egk%d_mm%02u",selected==Campaign::k1?1:2,slot);
        ExoString name03{resref,uint32_t(std::strlen(resref)+1)};
        // Native loader appends and owns the model. Do not hand-write MDL or
        // mutate the scene vector; native destructor frees both models once.
        const uintptr_t model=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const ExoString*,int)>(0x418360)(scene,&name03,-1);
        if(!model)return false;
        s.alternate03=model;
        if(!scene_members03(s)){
            if(field<uintptr_t>(model,0)==0x98b5cc)attach_model03(model,0);
            s.fault=true;return false;
        }
        const uintptr_t vt=field<uintptr_t>(model,0);
        reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,float,int,float)>(field<uintptr_t>(vt,0x18))(model,"default",1.0f,0,0.0f);
        reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(field<uintptr_t>(vt,0x14))(model,1.0f);
        if(selected==Campaign::k2&&other_slot03==5)note("MENUSWITCH03 remote slot05 preview=Sion appearance_not_transferred=1");
    }
    const uintptr_t wanted=selected==source?s.original03:s.alternate03;
    const uintptr_t hidden=selected==source?s.alternate03:s.original03;
    if(!wanted)return false;
    if(hidden)attach_model03(hidden,0);
    attach_model03(wanted,scene_node);
    attach_player03(player,selected==source?scene_node:0);
    camera03(s.panel,wanted);
    if(field<uintptr_t>(wanted,0x94)!=scene_node||(hidden&&field<uintptr_t>(hidden,0x94))) {
        // Best-effort synchronous restoration using the same proven calls.
        if(s.alternate03)attach_model03(s.alternate03,0);
        attach_model03(s.original03,scene_node);attach_player03(player,scene_node);camera03(s.panel,s.original03);
        s.fault=true;return false;
    }
    s.selected03=selected;labels03(s);
    note("MENUSWITCH03 selection changed menu_kept=1 request=0 quit=0");return true;
}
inline void restore_actions03(Slot& s) {
    for(unsigned i=0;i<2;++i)for(unsigned e=0;e<2;++e) {
        const auto c=action_control03(s,i);const int event=e?0x2d:0x27;
        const kja_menuhost02::Handler ours{s.panel,reinterpret_cast<uintptr_t>(&action_clicked03)};
        if(s.action_saved03[i][e].callback&&kja_menuhost02::same(kja_menuhost02::handler(c,event),ours))
            kja_menuhost02::reg_handler(c,event,s.action_saved03[i][e]);
    }
}
inline bool attach_actions03(Slot& s) {
    if(mode03!=SwitchMode::select)return true;
    for(unsigned i=0;i<2;++i)for(unsigned e=0;e<2;++e) {
        const auto c=action_control03(s,i);const int event=e?0x2d:0x27;
        const auto old=kja_menuhost02::handler(c,event);
        if(!kja_gui03::member(s.panel,c)||old.owner!=s.panel||old.callback!=action_callback03(i)) {
            restore_actions03(s);return false;
        }
        s.action_saved03[i][e]=old;
        const kja_menuhost02::Handler ours{s.panel,reinterpret_cast<uintptr_t>(&action_clicked03)};
        kja_menuhost02::reg_handler(c,event,ours);
        if(!kja_menuhost02::same(kja_menuhost02::handler(c,event),ours)){restore_actions03(s);return false;}
    }
    return true;
}
inline void native_action03(Slot& s,unsigned i) {
    const auto c=action_control03(s,i);const auto h=s.action_saved03[i][0];
    if(h.owner!=s.panel||h.callback!=action_callback03(i)||!kja_gui03::member(s.panel,c)) {
        refused("native-action-readback");return;
    }
    // Same native callback, same this pointer, same original control argument.
    reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(h.callback)(h.owner,c);
}
inline bool switch13_begin(Slot&,Campaign,Action);
inline void restart03(Slot& s,Action action) {
    if(s.selected03!=source)switch13_begin(s,s.selected03,action);
}
inline void dispatch_action03(uintptr_t p,uintptr_t c) {
    auto s=slot(p);if(!s||!kja_menuhost02::on_ui())return;
    unsigned i=c==p+0x40c?0:c==p+0x5dc?1:2;if(i==2)return;
    const int event=field<int>(c,0x4c);if(event!=0x27&&event!=0x2d)return;
    if(s->selected03==source){native_action03(*s,i);return;}
    if(navigate(source,s->selected03,mode03,other_ready,safe(sample(*s)))!=Navigation::restart||
       !(field<unsigned>(c,0x48)&2u)||!field<int>(c,0x50)){refused("navigation-not-idle-ready-enabled");return;}
    restart03(*s,i?Action::load_game:Action::new_game);
}
inline void __fastcall action_clicked03(uintptr_t p,uintptr_t,uintptr_t c) {
    if(!kja_menuhost02::on_ui())return;
    __try{dispatch_action03(p,c);}__except(EXCEPTION_EXECUTE_HANDLER){auto s=slot(p);if(s)s->fault=true;refused("navigation-callback-fault");}
}
inline void pending_tick03(Slot& s) {
    if(mode03!=SwitchMode::select||pending03.action==Action::none)return;
    FILETIME now{};GetSystemTimeAsFileTime(&now);
    if(!fresh03(ticks(now),pending03.issued,pending03.start)) {
        pending03.action=Action::none;refused("one-shot-expired-waiting-for-idle");return;
    }
    // Foreground and all corrected idle terms remain required on every attempt.
    if(!safe(sample(s))){
        if(!s.pending_wait03){s.pending_wait03=true;refused("one-shot-waiting-not-idle");}
        return;
    }
    const Action a=pending03.take(true,ticks(now));if(a==Action::none)return;
    const unsigned i=a==Action::load_game?1:0;const auto c=action_control03(s,i);
    if(s.selected03!=source||!(field<unsigned>(c,0x48)&2u)||!field<int>(c,0x50)) {
        refused("one-shot-control-or-selection");return;
    }
    note("MENUSWITCH03 one-shot native callback invoking consumed_before_call=1");native_action03(s,i);
}

// The UI thread requests admission and polls a bounded, nonce-scoped reply.
// This is inserted inside the existing menu namespace, after sample and RequestFile.
#include "switch350_files.inl"
#include "switch350_menu.inl"
#include "switch350_notice.inl"
inline HWND title_window348() { return *reinterpret_cast<HWND*>(0xa1b484); }
#include "menu_late_attach_PORTABLE348_v001.inl"
inline void frame(uintptr_t p) {
    if (!kja_menuhost02::menu_installed) return;
    flush_log();
    poll_launcher(p);
    recover_title(p);
    auto s=slot(p);
    if(s&&s->attached){switch13_tick(*s);if(!s->quit)pending_tick03(*s);return;}
    if(!s||s->attached||s->fault||s->retiring||!s->registrations||!kja_menuhost02::on_ui())return;
    for(unsigned i=0;i<2;++i) {
        if(!live_control(*s,i)){s->fault=true;note("MENUSWITCH02 attach refused reason=first-draw-readback");return;}
        const auto c=s->control[i];const auto side=i?Campaign::k2:Campaign::k1;
        // Keep unavailable target enabled so its click can explain/refuse.
        reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,int)>(0x414840)(c+0x84,texture(source,side,other_ready,false),0);
        reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,int)>(0x414840)(c+0xfc,texture(source,side,other_ready,true),0);
        reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(0x41a210)(c,1);
        field<unsigned>(c,0x48)|=2u;
        for(unsigned e=0;e<3;++e) {
            s->saved[i][e]=kja_menuhost02::handler(c,switch_events[e]);
            const kja_menuhost02::Handler ours{p,callback(e)};
            kja_menuhost02::reg_handler(c,switch_events[e],ours);
            if(!kja_menuhost02::same(kja_menuhost02::handler(c,switch_events[e]),ours)) {
                s->fault=true;note("MENUSWITCH02 attach refused reason=handler-readback");return;
            }
        }
    }
    if(mode03==SwitchMode::select&&(!native_calls03()||!attach_actions03(*s))) {
        s->fault=true;refused("select-native-bytes-or-action-registration");return;
    }
    s->attached=true;note("MENUSWITCH02 controls attached ui_thread=1 native_hover=1");
}
inline void dispatch(uintptr_t p,uintptr_t c,bool activate) {
    auto s=slot(p);if(!s)return;
    unsigned i=0;while(i<2&&s->control[i]!=c)++i;
    if(i==2||!live_control(*s,i))return;
    const int event=field<int>(c,0x4c);
    if(activate?(event!=0x27&&event!=0x2d):(event!=0))return;
    const auto side=i?Campaign::k2:Campaign::k1;
    if(activate&&side==source&&s->selected03==source){
        Session03 observed{};Campaign running=Campaign::invalid;bool ready=false;
        if(!launcher_session(running,ready,&observed)||!observed.extended||running!=source){switch13_status(switch350_launcher);return;}
        switch13_status("This campaign is already open. Press the other campaign to switch.");return;}
    {const Safety q=sample(*s,side!=source||!activate);if(!safe(q)){if(activate){ // On a refused click, log once which idle condition failed
        char w[640];const uintptr_t pp=s->panel;
        const uintptr_t app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);const uintptr_t client=app?field<uintptr_t>(app,4):0;
        const uintptr_t ci=client?field<uintptr_t>(client,4):0;const uintptr_t manager=ci?field<uintptr_t>(ci,0x274):0;
        const uintptr_t mw=ci?field<uintptr_t>(ci,0x130):0;const uintptr_t movie=mw?field<uintptr_t>(mw,0):0;const uintptr_t ig=ci?field<uintptr_t>(ci,0x40):0;
        sprintf_s(w,"MENUSWITCH02 idle-check en=%d exact=%d ui=%d att=%d main=%d sole=%d top=%d fg=%d nomod=%d trans=%d save=%d ret=%d quit=%d | vt=%08x flags=%08x f1c98=%d mgr=%08x pmgr=%08x n8c=%d n98=%d ci288=%u ci3d8=%08x movie=%08x m30=%u ig=%08x cc=%u c8=%u f0=%u mod=%08x",
            int(q.enabled),int(q.exact),int(q.ui),int(q.attached),int(q.main_menu),int(q.sole_panel),int(q.top_focus),int(q.foreground),int(q.module_absent),int(q.transition_idle),int(q.save_idle),int(q.retiring),int(q.quit_posted),
            unsigned(pp?field<uintptr_t>(pp,0):0),pp?field<unsigned>(pp,0x48):0u,pp?field<int>(pp,0x1c98):0,unsigned(manager),unsigned(pp?field<uintptr_t>(pp,0x1c):0),
            manager?field<int>(manager,0x8c):-1,manager?field<int>(manager,0x98):-1,ci?field<unsigned>(ci,0x288):0u,ci?field<unsigned>(ci,0x3d8):0u,unsigned(movie),movie?field<unsigned>(movie,0x30):0u,
            unsigned(ig),ig?field<unsigned>(ig,0xcc):0u,ig?field<unsigned>(ig,0xc8):0u,ig?field<unsigned>(ig,0xf0):0u,unsigned(ci?field<uintptr_t>(ci,0x18):0));
        {const uintptr_t m=ci?field<uintptr_t>(ci,0x18):0;char a[48];sprintf_s(a," area=%08x",unsigned(m?field<uintptr_t>(m,0x48):0));strcat_s(w,a);}
        note(w);switch13_status(switch350_idle_message(q));}return;}}
    if(!(field<unsigned>(c,0x48)&2u)||!field<int>(c,0x50)){if(activate)switch13_status("This button is unavailable. Return to the main menu and try again.");return;}
    if(!activate) {
        if(s->hover!=int(i)){s->hover=int(i);char line[128];sprintf_s(line,"MENUSWITCH02 hover side=%s",name(side));note(line);}
        return;
    }
    if(side!=source) {
        switch13_begin(*s,side);
        return;
    }
    const ULONGLONG now=GetTickCount64();
    if(s->clicked_once&&now-s->last_click<200){refused("duplicate-event");return;}
    s->clicked_once=true;s->last_click=now;
    if(mode03==SwitchMode::select) {
        const auto choice=choose(s->selected03,source,side,other_ready);
        if(choice==Selection::active){refused("selected-side-no-op");return;}
        if(choice!=Selection::target){refused("selection-unavailable");return;}
        if(!select_scene03(*s,side))refused("selection-scene-loader-or-readback");
        return;
    }
    refused("active-side-no-op");
}
inline void __fastcall clicked(uintptr_t p,uintptr_t,uintptr_t c) {
    if(!kja_menuhost02::on_ui())return;
    __try{dispatch(p,c,true);}__except(EXCEPTION_EXECUTE_HANDLER){auto s=slot(p);if(s)s->fault=true;switch13_status("The menu could not handle the click. Restart from the launcher and try again.");}
}
inline void __fastcall focused(uintptr_t p,uintptr_t,uintptr_t c) {
    if(!kja_menuhost02::on_ui())return;
    __try{dispatch(p,c,false);}__except(EXCEPTION_EXECUTE_HANDLER){auto s=slot(p);if(s)s->fault=true;}
}
inline void before_destroy(uintptr_t p) {
    auto s=slot(p);if(!s)return;s->retiring=true;
    if(s->switch13_pending){s->switch13_pending=0;switch13_status("Campaign switch cancelled. Return to the main menu and try again.");}
    else if(s->quit)switch13_clear_caption();
    restore_actions03(*s);
    for(unsigned i=0;i<s->allocated;++i)if(live_control(*s,i)) {
        const auto c=s->control[i];field<unsigned>(c,0x48)&=~2u;
        for(unsigned e=0;e<3;++e) {
            const kja_menuhost02::Handler ours{p,callback(e)};
            if(kja_menuhost02::same(kja_menuhost02::handler(c,switch_events[e]),ours))
                kja_menuhost02::reg_handler(c,switch_events[e],s->saved[i][e]);
        }
    }
    s->attached=false;
}
inline void after_destroy(uintptr_t p) {
    auto s=slot(p);if(!s)return;
    if(!s->retiring){s->fault=true;note("MENUSWITCH02 destruction fault HOLD allocations=retained");return;}
    // Base destructor has already removed native focus references and its table.
    for(unsigned i=s->allocated;i>0;--i)if(s->control[i-1])kja_gui03::destroy_control(s->control[i-1]);
    *s=Slot{};--kja_menuhost02::active_menus;
}
} // namespace kja_menuswitch02

namespace kja_menuswitch02 {
inline void prepare_guarded(uintptr_t p) {
    __try{prepare(p);}__except(EXCEPTION_EXECUTE_HANDLER){
        auto s=slot(p);if(s){s->fault=true;
            __try{rollback_layout(*s);}__except(EXCEPTION_EXECUTE_HANDLER){note("MENUSWITCH02 layout rollback fault HOLD allocations=retained");}}
        note("MENUSWITCH02 attach refused reason=layout-fault");
    }
}
inline void frame_guarded(uintptr_t p) {
    __try{frame(p);}__except(EXCEPTION_EXECUTE_HANDLER){
        auto s=slot(p);if(s)s->fault=true;
        note("MENUSWITCH02 attach refused reason=frame-fault");
    }
}
}

namespace kja_menuhost02 {
inline menu::Settings galaxy_settings{};
inline void __fastcall end_layout(uintptr_t p,uintptr_t) {
    __try{prepare_controls(p);}__except(EXCEPTION_EXECUTE_HANDLER){note("MENUHOST02 layout fault fallback=retail HOLD");}
    kja_menuswitch02::prepare_guarded(p);
    __try{kja_menuswitch02::restore_layout_ids348(p);}
    __except(EXCEPTION_EXECUTE_HANDLER){note("MENUSWITCH02 navigation readback refused");}
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x40f5a0)(p);
}
inline void __fastcall after_registrations(uintptr_t p,uintptr_t,uintptr_t control,int argument) {
    reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,int)>(0x40ec00)(p,control,argument);
    // This CALL follows all 33 registrations, but the constructor still has a tail.
    // Mark only; first Draw attaches after the native constructor returned.
    kja_menuswitch02::registrations_done(p);
    __try{auto s=panel_slot(p);if(s)s->host->after_registrations=true;}
    __except(EXCEPTION_EXECUTE_HANDLER){note("MENUHOST02 constructor marker fault HOLD");}
}
inline void __fastcall early_destroy(uintptr_t p,uintptr_t) {
    __try{kja_menuswitch02::before_destroy(p);}__except(EXCEPTION_EXECUTE_HANDLER){note("MENUSWITCH02 detach fault HOLD");}
    __try{before_destroy(p);}__except(EXCEPTION_EXECUTE_HANDLER){note("MENUHOST02 early detach fault HOLD");}
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x883c20)(p);
}
inline void __fastcall base_destroy(uintptr_t p,uintptr_t) {
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x40e860)(p);
    __try{after_destroy(p);}__except(EXCEPTION_EXECUTE_HANDLER){note("MENUHOST02 release fault HOLD allocations retained");}
    __try{kja_menuswitch02::after_destroy(p);}__except(EXCEPTION_EXECUTE_HANDLER){note("MENUSWITCH02 release fault HOLD allocations=retained");}
}
inline void __fastcall panel_draw(uintptr_t p,uintptr_t,int argument) {
    kja_menuswitch02::frame_guarded(p);
    __try{
        draw_menu(p,argument);
        kja_menuswitch02::switch350_draw_notice();
        if(auto s=kja_menuswitch02::slot(p);s&&s->attached&&!s->fault&&!s->retiring)
            s->campaign_title_drawn=true;
    }__except(EXCEPTION_EXECUTE_HANDLER){
        if(auto s=kja_menuswitch02::slot(p))s->campaign_title_drawn=false;
        note("MENUHOST02 draw fault frame_aborted=1 owner_recovery_required=1 HOLD");
    }
}
inline Site menu_sites[]={
    {0x881da3,{0xe8,0xf8,0xd7,0xb8,0xff},reinterpret_cast<uintptr_t>(&end_layout),{},false,"mainmenu-end-layout"},
    {0x881464,{0xe8,0x97,0xd7,0xb8,0xff},reinterpret_cast<uintptr_t>(&after_registrations),{},false,"mainmenu-after-33-registrations"},
    {0x8816f6,{0xe8,0x25,0x25,0x00,0x00},reinterpret_cast<uintptr_t>(&early_destroy),{},false,"mainmenu-before-embedded-destruction"},
    {0x881953,{0xe8,0x08,0xcf,0xb8,0xff},reinterpret_cast<uintptr_t>(&base_destroy),{},false,"mainmenu-base-focus-removal"},
    {0x8820b2,{0xe8,0xd9,0xcb,0xb8,0xff},reinterpret_cast<uintptr_t>(&panel_draw),{},false,"mainmenu-whole-panel-draw"}
};
// K1 PRE-calculation boundary remains UNQUALIFIED. These two observer wrappers
// preserve the exact native arguments/return and never mutate a class. They
// provide an honest self-test trace before a qualified abort-capable owner can
// invoke seed_before_calculation. Do not mistake observation for seed success.
inline void __fastcall observe_seed(uintptr_t stats,uintptr_t,unsigned slot,unsigned value) {
    note("MENUHOST02 creator observed site=0x008f9b0d mutation=retail seed_host=unattached");
    reinterpret_cast<void(__thiscall*)(uintptr_t,unsigned,unsigned)>(0x844ec0)(stats,slot,value);
}
inline uintptr_t __fastcall observe_creator(uintptr_t p,uintptr_t,uintptr_t manager,uintptr_t layout) {
    if(capture_ui()&&creator_ready())kja_chargen5::chargen_entry_observed();
    // Native CSWGuiClassSelection has RET 8, not the decompiler's zero-arg prototype.
    return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uintptr_t,uintptr_t)>(0x8f92b0)(p,manager,layout);
}
inline Site creator_sites[]={
    {0x8823eb,{0xe8,0xc0,0x6e,0x07,0x00},reinterpret_cast<uintptr_t>(&observe_creator),{},false,"creator-before-constructor"},
    {0x8f9b0d,{0xe8,0xae,0xb3,0xf4,0xff},reinterpret_cast<uintptr_t>(&observe_seed),{},false,"creator-native-setclass"}
};
inline void startup(const wchar_t* ini,const char* measured_sha) {
    if(startup_read)return;startup_read=true;
    menu_requested=strict_flag(ini,L"menu_native_host");
    kja_menuswitch02::configure(ini);
    const bool menu_calls_requested=menu_requested||kja_menuswitch02::requested;
    creator_requested=strict_flag(ini,L"k1_creator_native_host");
    galaxy_settings=menu::read_galaxy_settings(ini);
    kja_reportupd01::track_exit=menu_requested;
    exact=measured_sha&&!strcmp(measured_sha,exe_pin)&&GetModuleHandleW(nullptr)==reinterpret_cast<HMODULE>(0x400000);
    if(!menu_calls_requested&&!creator_requested){note("MENUHOST02 config menu_native_host=0 k1_creator_native_host=0 hooks=0 fallback=retail");return;}
    if(!exact){note("MENUHOST02 fallback reason=exe-pin hooks=0 path=retail");return;}
    if((menu_calls_requested&&!readable_sites(menu_sites,5,false))||
       (creator_requested&&!readable_sites(creator_sites,2,false))) {
        if(kja_menuswitch02::requested)kja_menuswitch02::note("MENUSWITCH02 attach refused reason=target-bytes hooks=0 fallback=v092");
        note("MENUHOST02 fallback reason=whole-request-site-preflight hooks=0 path=retail");return;
    }
    // Pin this DLL while any CALL can target it. No FreeLibrary lifecycle race.
    HMODULE pin=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&startup),&pin)){note("MENUHOST02 fallback reason=dll-pin hooks=0 path=retail");return;}
    if(menu_calls_requested) {
        menu_installed=install_sites(menu_sites,sizeof(menu_sites)/sizeof(menu_sites[0]));
        note(menu_installed?"MENUHOST02 hooks installed feature=menu sites=5 exact_exe=1 preflight=all registrar=not-yet-attached":
            "MENUHOST02 fallback reason=menu-site-preflight-or-write path=retail registrar=unattached");
        if(kja_menuswitch02::requested)kja_menuswitch02::note(menu_installed?
            "MENUSWITCH02 hook attach sites=5 owner=MENUHOST02 providers=0":
            "MENUSWITCH02 attach refused reason=hook-write rollback=MENUHOST02 fallback=v092");
    }
    if(creator_requested) {
        creator_installed=install_sites(creator_sites,sizeof(creator_sites)/sizeof(creator_sites[0]));
        if(!creator_installed&&menu_installed) {
            if(remove_sites(menu_sites,5))menu_installed=false;
            else note("MENUHOST02 rollback fault HOLD do-not-unload");
        }
        note(creator_installed?"MENUHOST02 hooks installed feature=creator-observation sites=2 exact_exe=1 mutation=retail":
            "MENUHOST02 fallback reason=creator-site-preflight-or-write path=retail");
    }
}
inline bool uninstall() {
    // Only at a UI-thread safe point, no constructors/panels/callbacks in flight.
    if(!on_ui()||active_menus||active_creators||kja_reportupd01::owned_process)return false;
    if(menu_installed&&!readable_sites(menu_sites,5,true))return false;
    if(creator_installed&&!readable_sites(creator_sites,2,true))return false;
    if(creator_installed&&!remove_sites(creator_sites,2))return false;
    creator_installed=false;
    if(menu_installed&&!remove_sites(menu_sites,5))return false;
    menu_installed=false;creator_owner_bound=false;menu_services=MenuServices{};creator_services=CreatorServices{};
    note("MENUHOST02 uninstalled no_live_hosts=1 bytes_restored=1");return true;
}
} // namespace kja_menuhost02

BOOL WINAPI DllMain(HINSTANCE m,DWORD reason,LPVOID reserved) {
    if(reason==DLL_PROCESS_DETACH&&reserved)peer05_worker.exit_owned();
    if(reason==DLL_PROCESS_DETACH&&!reserved)body_sound349::uninstall();
    if(reason==DLL_PROCESS_DETACH&&!reserved)kja_bink01::uninstall(); // FreeLibrary only (process exit keeps the slot)
    if(reason==DLL_PROCESS_ATTACH) {
        module_handle=m;DisableThreadLibraryCalls(m);
        if(!exact_exe()){OutputDebugStringA("[KJA] exact-EXE/site gate rejected; no KJA hook authorized\n");return FALSE;}
        const DWORD path_length=GetModuleFileNameW(m,directory,MAX_PATH);
        if(!path_length || path_length>=MAX_PATH)return FALSE;
        wchar_t* slash=wcsrchr(directory,L'\\');if(!slash)return FALSE;*slash=0;
        if(!kja_egprofile_native::pre_attach(directory))return FALSE;
        crash354::arm(directory);
        kja_dlgnull::install();
        // VARLIMIT355 off in this build: kja_varlimit::install; //: before the server reads globalcat.2da
        kja_areafix355::install();
        {wchar_t host_ini[MAX_PATH];path(host_ini,L"kja_bridge.ini");kja_k1class::startup(host_ini);kja_menuhost02::startup(host_ini,measured_exe_sha);}
        wchar_t ini[MAX_PATH], overlay_log[MAX_PATH];
        path(ini, L"kja_bridge.ini");
        workshop54::install_test(ini); // Test only, absent key = nothing
        workshop54::install_off(); // Workshop mods never load; logged by workshop54::report
        kja_bink01::install(ini);
        path(overlay_log, L"kja_guard.log");
        kja_overlay::startup_status = kja_overlay::install(ini, overlay_log);
    }
    return TRUE;
}
