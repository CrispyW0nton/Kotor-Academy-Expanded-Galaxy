#pragma once
#include "klork2_identity_v001.h"
#include "../../protocol/kja_stasis_STASIS13K_v001.h"
#include "../../protocol/kja_module_core_MOD01b_v001.h"
#include "../../protocol/kja_bosses_K1BOSS01_v001.h"
#include "../../protocol/kja_comp_abilities_COMPPOWER01_v001.h"
#include "../../protocol/kja_enemy02_ENEMY02_v001.h"
#include "sion_arena_native_SION01_v001.h"
#include "lethality_DAMAGE01_v001.h" // Hostile ranged aim floor
// (implementer K): kja_enemy::Runtime. The KIT02 Sith (any profile-matching hostile) is owned by the JA
// fork: JA drives position, yaw, body pose, saber, blocking and Force decisions; K2 keeps existence, HP, the d20.
// damage, effects, XP and loot. Included by bridge_v004.cpp after the CB01/THROWNATIVE/VERT01 headers.
// Game thread only (every entry point checks the thread). Frame order (design 4.2 rule 4).
// KjaFrame: tick -> combat_stream.tick (CB01 incl. IN verdicts via the hooks) -> post_combat publishes k2.
// KjaBeforeRender: render KjaBeforeCull: cull KjaPoseBeforeSkin: skin
// Logs: every line starts with "ENEMY01 ". Faults: any SEH in a native wrapper latches ENEMY01 off (release_all(FAULT).
// owned set empty, L5 restored, render writes stop); The player takeover and the other gates keep their latches.
#include "bhabilclass02_policy_v002.h"
#include "enemy_native_ENEMY01_v002.h"
#include "slam270b_native_v001.h"
#include "slam270a_scene_policy_v001.h"
#include "controller_trace_K1COMBAT01_v001.h"
#include "../../protocol/k1newgame_policy_v002.h"
#include "../../protocol/kja_module_core_MOD01b_v001.h"
#include "mdrag13s1_policy_v001.h"
#include "groundclip_native_GROUNDCLIP13Q_v001.h"
#include "../../protocol/kja_unarmed13r_v004.h"
#include "testkit_native_TESTKIT01_v001.h"
namespace { namespace kja_calo_host { bool martial294Reserved(const char*,const char*,unsigned,const char*); } }
namespace { bool boba162Equipped(uint32_t actor,uint32_t area); }
#include "close_range_policy.h"
#include "stealth_runtime_STEALTH01_v003.h"
#include "cast_gate_ENEMY01_v002.h"
#include "endround_guard_ENEMY01_v002.h"
#include "enemy_ownership_policy_ENEMYAIFIX02_v001.h"
#include "item_hooks_ENEMY01_v002.h"
#include "npc_pose_ENEMY01_v002.h"
#include "saber_gate_v004u.h"
#include "../../protocol/kja_npc_win_ENEMY01_v002.h"
#include "../../protocol/kja_enemy_config_ENEMY01_v002.h"
#include "../../protocol/npc_saber_form_v001.h"
#include "enemy_tactics_AIDROID02_v001.h"
#include "droidai_DROIDAI13S_v001.h"
#include "../../protocol/hktactics147_policy_v001.h"
#include "../../protocol/kja_droid_policy_DROIDAI02_v002.h"
#include "enemy_brain_ENEMYAI05_v003.h" // JKA brains for droids/creatures, label-first selection, brain contacts (player + party), clip channel, perf
#include <cstdio>
#include "enemy_devices_native_ENEMYAI08_v001.h"
#include "droid_combat_DROIDABIL53_v001.h"
#include "droidlive53_wire_v001.h"
#include "droidai53_wire_v001.h"
#include "droidgear53_data_v001.h"
#include "blaster13n_hook_BLASTER13N_v001.h"
#include "vfx_native_VFX01_v003.h"
#include "../../protocol/regular_droid_close.h"
#include "droid_native_DROID01_v001.h"
#include "npc_arms_NPCARMS01_v001.h"
#include "locomotion_native_LOCO01_v001.h"
#include "config_LOCO01_v001.h"
#include "../../protocol/kja_droid_DROID01_v001.h"
#include "companion_native_COMP01a_v001.h"
#include "../../protocol/kja_actor_equipment_COMP01c_v001.h"
#include "companion_move_gate_COMP01a_v001.h"
#include "companion_brief_resume_GH22_v001.h" // (GH22 brief regrant)
#include "../../protocol/kja_companion_COMP01a_v001.h"
#include "mdcomp13s1_state_v003.h"
#include "companion_rejoin_COMP13N_v001.h" // Party companions rejoin the player
#include "../../protocol/kja_follow_FOLLOW02_v001.h" // Party nibbles in npc.k2.reserved[3]

#include "enemy_native_round_ENEMYAI09_v001.h"
#include "kja_enemykit01_policy_v001.h"
#include "enemykit04_policy_v001.h"
#include "testkit_native_TESTKIT01_v001.h"
#include "hk47tactic181_adapter_v001.h"
#include "holster_native_HOLSTER01_v002.h"
#include "dominion_lease258_v001.h"
#include "huyang_spar_native_HY7INPUT01_v001.h"
namespace kja_forcepwr13 { inline bool knock(uint32_t,uint32_t,bool); } // Existing native knockdown owner
namespace kja_enemy {
inline bool testfix12l_diagnostics=true;
inline bool duelnpc13p=false; // Configured by duelfx13m_npc_pairs, default set by configure
inline bool unarmed13r=true; // Hostile humanoid martial arts; 0 = 13q
inline bool ride02=true; // Tamed beast body admission / physical generation refresh (default on)
inline bool ride02BeastBody(const kja_npc_grant& g){return ride02&&kja_eai05::tagged(g)&&kja_eai05::beast_brain(kja_eai05::brain(g));}
// Optional external native-clip/contact owner. Default null preserves published behavior.
inline bool (*external_clip_owner)(uint32_t)=nullptr;
using namespace kja_npc_core;
// The ally config's unparsed slot is distinct from the hostile cfg's brain profile.
constexpr int summon50_profile=kja_enemy_cfg::ParsedProfileCap;
constexpr char summon50_type[]="RebornFencer";
inline bool summon50_loadout(const kja_loadout& load){
    return kja_enemy03::saber_class(load.right.weapon_class)&&kja_enemy03::empty(load.left);
}
namespace nat=kja_enemy_native;
constexpr uint32_t NONE=0x7f000000u;

struct Settings {
    bool helpless_freeze=true; // [kja] npc_helpless_freeze
    bool malak48=true; // [kja] malak_hold_effects
    unsigned npc_arms=0;bool npc_spine=false,npc_single_arms=true;uint32_t npc_fade_ms=150,npc_fire_ms=220;
    bool takeover=false,force=false,endround_guard=true,cast_direct=false,player_levels=true;
    bool require_pose_map=true,allow_transform_only=false,slot_pressure=true,debug=false;
    bool malak_ai=false;
    char modules[128]="plcaa";uint32_t max_owned=1;float grant_range=30.f,engage_range=15.f,cast_range=8.f;Timing t;
    uint32_t follow_step_cm=100,follow_min_cm=280; // kja_bridge.ini ally_follow_step_cm/_min_cm
};
struct FrameIn {
    bool requested=false,action=false,paused=false,gui=false,focus=true,scripted=false,loading=false,pose=false,brief=false; // Brief
    bool follow_ground=false,live_selected=false; // live_selected (GH22 brief regrant)
    uint32_t follow_ja_frame=0,equip_visit=0;
    kja_vec3 follow_feet{};
    kja_comp13n::View follow_view;
};
// Decision context travels with the existing release call, never on the wire.
struct DroidChurnDetail {
    const char* fields = "none";
    int64_t a = 0, b = 0, c = 0, d = 0;
};
struct DroidChurnSite {
    const char* file;
    unsigned line;
    static constexpr DroidChurnSite here(const char* file = __builtin_FILE(),
                                         unsigned line = __builtin_LINE()) {
        return {file, line};
    }
};

struct SlotRt {uint32_t jump_logs=0,missing=0;
    kja_loco_native::Loco loco;
    kja_npc_arms::Arms arms;bool arms_fault_logged=false;bool arms_away_logged=false; // COMPAIM53 edge log
    kja_combat_controller::State combat_controller{};
    kja_npc_grant grant{}; // the published record (static fields at grant, dynamic every frame)
    kja_npc_form::Style default_saber_style{};
    unsigned native_saber_form=UINT32_MAX;
    bool use_native_saber_form=false;
    kja_malak::Fight malak_fight=kja_malak::Fight::none;
    uintptr_t gob=0;uint32_t gob_frame=0xffffffffu;bool gob_checked=false;
    kja_npc_pose::Slot pose;DrawSave draw;uintptr_t attach[24]{};int nattach=0;
    kja_stun::Track effects;HpTrack hp;int explained=0;Pending cast;uint64_t uncmd_since=0,refresh_ms=0;
    kja_npc_status status{};bool active_echo=false;kja_vec3 feet{};float yaw=0.f;bool have_transform=false;
    uint32_t droid53_last_status=0;
    uint64_t droid53_log_at[kja_droid53::Count]{};
    unsigned droidlive53_family=0, droidlive53_status=0, droidlive53_cosmetic=0;
    bool droidlive53_announced=false;
    uint64_t droidlive53_log_at[kja_droidlive::ActCount]{}, droidlive53_fx_at=0, droidlive53_diag_at=0;
    struct DroidAnim53 {
        uintptr_t gob=0;
        uint64_t sample=0,pivotUntil=0,flinchAt=0,flinchUntil=0,poseLog=0;
        uint32_t hitStamp=0;
        float yaw=0.f,speed=0.f,walk=0.f,run=0.f;
        int role=-1,pivot=0;
    } droidanim53;
    struct LiveTell {
        uint64_t at=0, expiry=0;
        uint32_t target=NONE, generation=0;
        int hp=0;
        kja_e08::Item item{};
    } droidlive53_tell;
    uintptr_t item[2]{};int item_state[2]{-1,-1};bool transform_only=false;int profile=0;float distance=1e9f;
    uint32_t loadout_rev=0;
    std::string appear_stamp;
    uint32_t hkMissingClips=0,hkClipSerial=0;
    kja_droid_native::Clip native_clip;bool native_firing=false,native_anim_failed=false;
    struct DroidSlam50 {
        enum Phase { Pending, Down, GetUp } phase=Pending;
        uint32_t cast=0,playing=0;
        uintptr_t gob=0;
        bool forward=false;
    } droidslam50;
    char appearance_label[128]{};kja_vec3 native_last_feet{};uint64_t native_moved_until=0;bool t62_pin=false;kja_vec3 t62_feet{};  
    uint32_t slot_cm=0;uint8_t party_bits=0;
    uint64_t follow_log_ms=0;uint32_t follow_log_suppressed=0,follow_logged_cm=0;bool follow_pending=false;
    uint64_t k1_presented_qpc=0;
    int pose_trace_key=-3;uint32_t pose_trace_lines=0; // Last logged NPC pose edge + lines this grant
    kill364::Body renderBody364{};
    uintptr_t identity02=0;
    kja_gh22::ApproachScope brief_release_scope; // (GH22 brief regrant)
    void clear(){ default_saber_style={};native_saber_form=UINT32_MAX;use_native_saber_form=false;renderBody364={};identity02=0;combat_controller={};k1_presented_qpc=0;jump_logs=0;missing=0;slot_cm=0;party_bits=0;pose_trace_key=-3;pose_trace_lines=0; // field by field: no large temporaries (the pose Cache is ~50 KB)
        follow_log_ms=0;follow_log_suppressed=0;follow_logged_cm=0;follow_pending=false;
        brief_release_scope={};
        arms={};arms_fault_logged=false;arms_away_logged=false;loco={};pose.blend=1.f;pose.arms={};pose.arms_on=false;
        hkMissingClips=hkClipSerial=0;
        appear_stamp.clear();grant=kja_npc_grant{};gob=0;gob_frame=0xffffffffu;gob_checked=false;pose.drop();draw.drop();nattach=0;
        effects.reset();hp.reset();explained=0;cast=Pending{};uncmd_since=0;refresh_ms=0;status=kja_npc_status{};
        active_echo=false;feet=kja_vec3{};yaw=0.f;have_transform=false;item[0]=item[1]=0;item_state[0]=item_state[1]=-1;
        droid53_last_status=0;for(auto& at:droid53_log_at)at=0;
        droidlive53_family=droidlive53_status=droidlive53_cosmetic=0;
        droidlive53_announced=false;droidlive53_fx_at=droidlive53_diag_at=0;droidlive53_tell={};
        for(auto& at:droidlive53_log_at)at=0;
        droidanim53={};
        droidslam50={};
        transform_only=false;profile=0;distance=1e9f;native_clip={};native_firing=native_anim_failed=false;appearance_label[0]=0;native_last_feet={};native_moved_until=0;
    }
};
struct MapProbe { uint32_t id=NONE;uintptr_t gob=0;bool ok=false;uint64_t until=0; };

bool runtime_move_owned(uintptr_t c);
bool runtime_grenade_refused(uintptr_t c,uint32_t item);
inline void (*corpse_settle357)(uint32_t)=nullptr; // A dead body went back to K2
struct Runtime {
    uint32_t(*forcepwr_mask)(uint32_t,uint32_t)=nullptr;
    bool(*pushdist_transport)(uint32_t,kja_vec3&,bool,float)=nullptr;
    kja_loco::Settings locomotion;uint32_t loco_entries=0,loco_refused=0,loco_faults=0;
    kja_cb_k2 combat_context{}; // STEALTH01 bounded native-awareness context
    Settings s;kja_enemy_cfg::Config cfg,ally_cfg;bool allies=false;Owner owner;SlotRt slot[KJA_NPC_SLOTS];
    kja_comp13n::Recovery compfollow_recovery;
    uint32_t compfollow_session=0,compfollow_host=0;
    kja_npc::Mapping mapping;kja_npc_k2 out{};kja_npc_ja peer{};bool peer_fresh=false;kja_npc::CastCursor casts;
    HANDLE pose_handle=nullptr;const kja_pose_shared_v2* pose_shared=nullptr;uint64_t pose_next_open=0;
    kja_pose::Cache probe{};MapProbe probes[8]{};
    DWORD thread=0;bool enabled=false,faulted=false,frame_ok=false;uint64_t freq=1,now_qpc=0,now_ms=0;
    uint32_t quarantine_frame141=0,quarantine_session141=0;
    uint32_t area=NONE,player=NONE,frame=0;char module[17]{};uint64_t module_ms=0;FrameIn in{};
    uint32_t flushes=0,sweep_clear=0,sweep_release=0,attack_refused=0,round_suppressed=0,rolls_in=0,rolls_out=0,kicks=0;
    bool (*epochkeep01_queue)(int,uint32_t)=nullptr; // exact owned Souls route work only
    uint32_t casts_queued=0,casts_refused=0,torn=0;uint32_t player_rev_epoch=0;
    bool droid_churn_log = true;
    WhyMemo droid_churn_memo;
    WhyMemo why_memo;uint32_t why_area=NONE; // Per-id refusal memo, replaces global last_ineligible
    uint32_t comp_solo=0xffffffffu,comp_follow_cm=0xffffffffu; // Last logged COMP01 solo/follow
    kja_stun::Track player_effects;uint8_t player_def=1,player_off=1;uint32_t player_level=1;bool player_profile=false;
    uint32_t player_sample_id=NONE; uint64_t player_held_since=0;
    uint32_t pressure_releases=0,native_item_handoffs=0,native_fire_events=0,native_anim_plays=0;
    uint64_t enemysweep09_status_at=0; // Bounded native-candidate gate snapshot, npc_debug only
    kja_e07::Rotation rotation07;
    struct Handover07 {uint32_t old=NONE,requested=NONE,area=NONE;const char* reason="none";};
    Handover07 handover07[KJA_NPC_SLOTS]{};
    float gob_yaw_offset=-1.5707963f;
    void (*log)(const char*,...)=nullptr;
    void (*hunter_skinned)(int,uintptr_t,uint32_t)=nullptr;
    void (*dual_shot)(int,const kja_vfx_event&)=nullptr;
    bool (*dual_pose_owns)(int)=nullptr;
    bool (*weapon_away)(uint32_t)=nullptr; // (v0.2.6): holster13s1 has put this companion's weapon away
    void (*update_dependents)(uintptr_t)=nullptr;
    int (*collect)(uintptr_t,uintptr_t*,int,int,int)=nullptr;
    void (*saber_fix)(uintptr_t)=nullptr;
    bool (*gob_match)(uintptr_t,const kja_vec3&)=nullptr;
    void (*grant_filter)(int,kja_npc_grant&)=nullptr; // Per-frame melee grant bits 24-27, before the publish
    bool (*calo_busy)(unsigned,const kja_npc_grant&)=nullptr;
    void (*trig01_move)(uint32_t,uintptr_t,const kja_vec3&,bool)=nullptr; // (c010 r19): owned-NPC subarea update before write_server
    bool (*scene_admit)(const char*,const char*)=nullptr;
    // The a124 build exposes the module/tag scene owner. Recheck native facts
    // and the existing scene decision at the Hunter item commit boundary.
    // Davik and Calo in Davik's hangar (KOTOR I) are kept at 1 HP by their own scene.
    static bool hangar355(uint32_t id){
        char tag[32]{};kja_companion_native::tag(id,tag);
        return !_stricmp(tag,"calo082")||!_stricmp(tag,"davik082");
    }
    static bool scene_actor_native02(uint32_t id,const nat::Facts& f,uint32_t area,uint32_t player){
        if(!f.valid||f.hp<=0||f.area!=area||
           f.scripted_queue||f.dialog_owner!=DIALOG_NONE||f.commandable!=1)return false;
        const auto c=nat::creature(id);
        if(!c)return false;
        __try{
            if(nat::field<uint32_t>(c,0xfc)||(nat::field<uint32_t>(c,0x22c)&&!hangar355(id))||
               nat::queued(c,0x18)||nat::faulted)return false;
            auto target=nat::field<uint32_t>(c,0x548);
            if(target==KJA_ITEM_NONE)target=nat::field<uint32_t>(c,0x550);
            if(target!=KJA_ITEM_NONE&&target!=id&&target!=player&&id!=player&&
               (f.combat_state||nat::queued(c,0x3f))&&!kja_companion_native::member(id)&&
               !kja_companion_native::member(target)&&nat::creature(target))return false;
            return !nat::faulted;
        }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
    bool scene_actor_allowed02(uint32_t id,const nat::Facts& f)const{
        if(!scene_admit||!scene_actor_native02(id,f,area,player))return false;
        // Player characters commonly serialize an empty Tag. Keep the native fact
        // checks above and consult the same scene policy used by the player lookup.
        if(id==player)return scene_admit(module,nullptr);
        char tag[32]{};
        kja_companion_native::tag(id,tag);
        return tag[0]&&scene_admit(module,tag);
    }
    bool scene_actor_allowed02(uint32_t id)const{
        if(id==player)return scene_admit&&scene_admit(module,nullptr);
        nat::Facts facts{};
        return nat::facts(id,facts,false)&&scene_actor_allowed02(id,facts);
    }
    bool (*module_ready)(const char*)=nullptr; // Also own NPCs in a MODRT01-READY module (bridge sets it iff npc_takeover_ready=1)

    bool live()const{return enabled&&!faulted&&GetCurrentThreadId()==thread;}
    uint64_t ms()const{return now_ms;}
    void flush_follow(int i,bool urgent=false){
        auto& r=slot[i];if(!log||!r.follow_pending)return;
        if(!urgent&&r.follow_log_ms&&ms()>=r.follow_log_ms&&ms()-r.follow_log_ms<500)return;
        log("COMP01 follow slot=%d id=%08x slot_cm=%u->%u party=%u mirror=%d suppressed=%u",i,owner.slot[i].object_id,
            r.follow_logged_cm,r.slot_cm,unsigned(r.party_bits&kja_follow::PARTY_INDEX_MASK),int((r.party_bits&kja_follow::PARTY_MIRROR)!=0),r.follow_log_suppressed);
        r.follow_logged_cm=r.slot_cm;r.follow_log_ms=ms();r.follow_log_suppressed=0;r.follow_pending=false;
    }
    void stamp(){now_qpc=kja_npc::now();now_ms=freq?now_qpc*1000/freq:0;}
    // predicates used by the hooks (L1, L2, L3, L5, L7) ----
    #include "enemy_ownership_runtime_ENEMYAIFIX02_v001.inl"
    bool owns(uint32_t id)const{return live_slot02(id)>=0;}
    // Does this OWNED attacker show JKA strikes? Pose-mapped body (not transform-only)
    // with a humanoid K2 appearance label (ENEMYAI05 label globs, its loaded or default config). CB01 game thread.
    bool humanoid_body(uint32_t id){
        if(!live())return false;const int i=owner.find_owning(id);if(i<0)return false;
        const auto& r=slot[i];if(r.transform_only||!r.appearance_label[0])return false;
        kja_eai05_cfg::Facts f{};strncpy_s(f.label,r.appearance_label,_TRUNCATE);
        return !kja_eai05_cfg::nonhumanoid(kja_eai05_k2::rt.cfg,f);
    }
    // native AI (only while neither ENEMYAI05 enemy_behaviour nor DROIDMELEE01 capability is configured). One line per id.

    uint32_t kept_k2_ids[16]{};unsigned kept_k2_next=0;
    bool keep_k2_melee(uint32_t id,const char* label,const kja_enemy_cfg::Profile& p){
        kja_eai05_cfg::Facts f{};strncpy_s(f.label,label?label:"",_TRUNCATE);
        if(!kja_lethality::keep_k2_melee(kja_lethality::melee.k2_fallback,kja_eai05_k2::rt.enabled,false,p.melee,p.ranged,
            kja_eai05_cfg::nonhumanoid(kja_eai05_k2::rt.cfg,f)))return false;
        for(uint32_t k:kept_k2_ids)if(k==id)return true;
        kept_k2_ids[kept_k2_next++%16]=id;++kja_lethality::melee.kept_k2;
        if(log)log("DAMAGE01 melee_k2 id=%08x label=%s profile=%s -> K2 native AI (non-humanoid body; no ENEMYAI05 behaviour / DROIDMELEE01 capability)",
            id,f.label,p.name);
        return true;
    }
    static uint32_t id_of(uintptr_t c){__try{return c?*reinterpret_cast<uint32_t*>(c+4):NONE;}__except(EXCEPTION_EXECUTE_HANDLER){return NONE;}}
    // Only an exact current census identity with a refused empty-hand route.
    const kja_e09::Row* native09_row(uintptr_t c)const{
        if(GetCurrentThreadId()!=thread||!live()||!kja_e09_k2::cfg.enabled||!kja_e09_k2::cfg.native||!c||!module_ok())return nullptr;
        const uint32_t id=id_of(c);if(id==player||id==NONE||kja_companion_native::member(id)||kja_tame_native::member(id))return nullptr;
        const auto* current09=kja_npc_core::snapshot_entity(combat_context,id);
        if(!current09||!kja_cb::valid(*current09)||current09->hp<=0)return nullptr;
        __try{if(nat::field<uint32_t>(c,0x90)!=area)return nullptr;}__except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
        const int owned09=owner.find_owning(id);if(owned09>=0&&owner.slot[owned09].generation!=current09->generation)return nullptr;
        if(!nat::is_enemy(id,player)&&!nat::is_enemy(player,id))return nullptr;
        kja_loadout load{};if(!nat::loadout(id,load)||load.right.weapon_class!=KJA_W_NONE||load.left.weapon_class!=KJA_W_NONE)return nullptr;
        char label[128]{},model[33]{},tag[32]{};kja_droid_native::appearance_label(c,label);
        const auto v=kja_dm01_k2::rt.verdict(c,label,load,model);if(!v.gate||!v.nonhumanoid||v.live)return nullptr;
        kja_companion_native::tag(id,tag);_strlwr_s(model);
        if(const auto* row=kja_e09::match(kja_e09_k2::cfg,module,unsigned(kja_dm01_k2::appearance_row(c)),model,tag))return row;
        return kja_consolefix3_bind::match(kja_e09_k2::cfg.rows,id,area,c,false,unsigned(kja_dm01_k2::appearance_row(c)),model,tag);
    }
    bool native09_owned(uint32_t id)const{
        if(!live())return false;const int i=owner.find_owning(id);
        return i>=0&&kja_e09::native_round(slot[i].grant)&&native09_row(nat::creature(id));
    }
    bool native09_allowed(uintptr_t c)const{
        if(!native09_row(c))return false;
        const int i=owner.find(id_of(c));
        // A granting/releasing/held or stale slot never lends its exception to a different owner.
        return i<0||(owner.slot[i].state==KJA_NPC_OWNED&&slot[i].active_echo&&kja_e09::native_round(slot[i].grant)&&
            !in.paused&&!in.gui&&in.focus&&!in.loading&&!in.scripted);
    }
    void native09_observe(uintptr_t c){
        if(!native09_allowed(c))return;const uint32_t id=id_of(c);const int slot09=owner.find_owning(id);
        if(slot09<0)return; // unowned K2 actors retain K2 AI; no false per-grant telemetry
        __try{
            const uintptr_t round=nat::field<uintptr_t>(c,0x10dc);if(!round)return;
            const unsigned ix=nat::field<uint8_t>(round,0xabc);if(ix>=7)return;
            const uintptr_t rec=round+4+ix*0x17c;
            const unsigned serial=nat::field<uint8_t>(rec,0),target=nat::field<uint32_t>(rec,0xc);
            auto* p=&kja_e09_k2::pending[kja_e09_k2::next++%64];
            for(auto& prior:kja_e09_k2::pending)if(prior.active&&prior.id==id&&prior.index==ix&&prior.serial==serial){p=&prior;break;}
            *p={id,area,combat_context.host_epoch,owner.slot[slot09].generation,ix,serial,target,true};
        }__except(EXCEPTION_EXECUTE_HANDLER){if(log)log("ENEMYAI09 round_observer refused id=%08x reason=read_fault",id);}
    }
    void native09_poll(){
        if(!live()||in.loading||in.paused||in.gui||!in.focus||in.scripted){kja_e09_k2::reset();return;}
        for(auto& p:kja_e09_k2::pending){if(!p.active)continue;p.active=false;
            const int i=owner.find_owning(p.id);if(p.area!=area||p.host!=combat_context.host_epoch||i<0||owner.slot[i].generation!=p.generation||!native09_owned(p.id))continue;
            __try{
                const uintptr_t c=nat::creature(p.id),r=c?nat::field<uintptr_t>(c,0x10dc):0;if(!r)continue;
                const uintptr_t rec=r+4+p.index*0x17c;
                if(nat::field<uint8_t>(rec,0)!=p.serial||nat::field<uint32_t>(rec,0xc)!=p.target){if(log)log("ENEMYAI09 round_observer refused id=%08x reason=record_reused",p.id);continue;}
                const unsigned result=nat::field<uint8_t>(rec,0x5c);const bool hit=result>=1&&result<=3;
                const int damage=hit?std::max(0,int(nat::field<int16_t>(rec,0x38))):0;
                if(log)log("ENEMYAI09 round id=%08x result=%s damage=%d native_result=%u record=%u serial=%u target=%08x source=native_attack_record",p.id,hit?"hit":"miss",damage,result,p.index,p.serial,p.target);
            }__except(EXCEPTION_EXECUTE_HANDLER){if(log)log("ENEMYAI09 round_observer refused id=%08x reason=read_fault",p.id);}
        }
    }
    bool owns_creature(uintptr_t c)const{return c&&live_slot02(id_of(c),c)>=0;}
    bool cast_refused(uintptr_t c,uint32_t spell){
        const uint32_t id=id_of(c);const int i=suppression_slot02(id,c);if(i<0)return false;
        const Pending& p=slot[i].cast;
        return !(p.active&&p.caster==id&&p.spell==spell)&&audit_suppression02(i,id,"cast");
    }
    // Device requests use the original K2 item-property path, with JA fully released first.
    // The original selector validates ownership, usability, target, charges and executes native scripts.
    bool droidfx50_enabled=true;
    int droidfx50_seat(uintptr_t c) const {
        if(!droidfx50_enabled||!c)return -1;
        const auto id=id_of(c);
        const int i=suppression_slot02(id,c);
        if(i<0||!kja_e07::machine(slot[i].grant)||(slot[i].grant.flags&KJA_NPC_G_BOSS)||
           kja_stun::held(slot[i].effects.mask)||slot[i].cast.active)return -1;
        nat::Facts f{};
        return nat::facts(id,f,false)&&f.commandable==1?i:-1;
    }
    static unsigned droidfx50_family(const char* label,const char* model){
        using namespace kja_enemy02;
        if(!_stricmp(label,"Droid_War_05")||!_stricmp(label,"Droid_Mark_Four")||
           !_stricmp(model,"c_drdmkfour"))return Heavy;
        if(!_strnicmp(label,"Droid_Spyder",12)||!_stricmp(model,"c_drdspyder"))return Spyder;
        if(!_strnicmp(label,"Droid_War_",10)||!_stricmp(model,"c_drdwar"))return War;
        if(!_strnicmp(label,"Droid_Assault",13)||!_strnicmp(label,"Droid_Mark_One",14)||
           !_stricmp(label,"Droid_Telos_Military")||!_stricmp(model,"c_drdmkone"))return Assault;
        if(!_strnicmp(label,"Droid_Mining_Mark_One",21)||!_stricmp(model,"c_mk1_drd")||
           !_stricmp(model,"c_drdminesm"))return MiningOne;
        if(!_strnicmp(label,"Droid_Mining_Mark_Two",21)||!_stricmp(model,"c_mk2_drd")||
           !_stricmp(model,"c_drdminelg"))return MiningTwo;
        if(!_strnicmp(label,"Droid_Sentry",12)||!_stricmp(label,"Droid_Telos_Sentry")||
           !_stricmp(model,"c_drdsentry"))return Sentry;
        if(!_strnicmp(label,"Droid_Probe",11)||!_stricmp(label,"Droid_SensorBall")||
           !_stricmp(model,"c_drdprobe")||!_stricmp(model,"c_senball"))return Probe;
        return Stock;
    }
    bool item_refused(uintptr_t c){
        const uint32_t actor=id_of(c);const int i=suppression_slot02(actor,c);if(i<0)return false;
        const auto& p=(kja_companion::ally(slot[i].grant)?ally_cfg:cfg).profiles[slot[i].profile];
        if(!p.native_items&&!kja_e07::machine(slot[i].grant))return audit_suppression02(i,actor,"item");
        const uint32_t id=owner.slot[i].object_id;release(i,KJA_NPC_R_SCRIPTED);++native_item_handoffs;
        if(log)log("DROID01 native item handoff id=%08x profile=%s; KOTOR validates cast/charges",id,p.name);
        return false;
    }
    void stop_native_clip(int i,uintptr_t gob){
        kja_eai05_k2::rt.motion.suspend(i); // action/held/release invalidates every unpublished native contact witness
        if(!kja_droid_native::stop(gob,slot[i].native_clip))slot[i].native_anim_failed=true;
        slot[i].native_firing=false;
    }
    bool npc_retail_arms(int i,int family,bool ready) const {
        const auto& r=slot[i];
        const bool ordinary=kja_npc_arms::gate(s.npc_arms,kja_companion::ally(r.grant),r.grant,r.status,
            owner.slot[i].state==KJA_NPC_OWNED,r.active_echo,r.transform_only,ready,family);
        return ordinary&&in.requested&&in.action&&in.focus&&!in.paused&&!in.gui&&!in.loading&&!in.scripted&&
            !r.arms.arms_failed&&peer_fresh&&
            !(family==kja_retail_blaster::Dual&&dual_pose_owns&&dual_pose_owns(i))&&
            !(weapon_away&&weapon_away(r.grant.object_id)); // Never aim with the weapon put away
    }
    bool npc_arms_interrupted(const SlotRt& r,int family) const {
        return r.cast.active||kja_stun::held(r.effects.mask)||!(r.status.flags&KJA_NPC_S_GROUND)||
            ((r.status.flags&KJA_NPC_S_TORSO_BUSY)&&!(r.status.flags&KJA_NPC_S_ATTACKING))||
            (r.effects.mask&(KJA_NPC_E_KNOCKDOWN|kja_forcepwr13_wire::Whirl))||
            ((r.status.flags&KJA_NPC_S_FOLLOW)&&family<kja_retail_blaster::Rifle)||
            (r.status.flags&(KJA_NPC_S_FORCE_ANIM|KJA_NPC_S_HELD|KJA_NPC_S_KNOCKDOWN|
                             KJA_NPC_S_KICKING|KJA_NPC_S_BLOCKING));
    }
    // Called only by VFX01's already-deduplicated FIRE event, on the game thread.
    void fire(const kja_vfx_event& e){
        if(!live()||e.kind!=KJA_VFX_FIRE)return;
        const int i=owner.find_owning(e.owner);if(i<0)return;auto& r=slot[i];
        if(dual_shot)dual_shot(i,e);
        const int family=kja_npc_arms::family(r.grant,s.npc_single_arms);
        if(npc_retail_arms(i,family,true)&&!npc_arms_interrupted(r,family)){
            kja_loadout current{};uintptr_t cc=0;
            const bool left=(e.flags&KJA_VFX_LEFT)!=0;
            const auto& weapon=left?r.grant.left:r.grant.right;
            if((!left||family==kja_retail_blaster::Dual)&&
                e.revision==owner.slot[i].owner_epoch&&e.item_id==weapon.object_id&&e.base_item==weapon.base_item&&
                e.weapon_class==weapon.weapon_class&&visual_source(e.owner,e.revision,current,cc))r.arms.shot(left?1u:0u);
            return;
        }
        if(!kja_npcmodes::vfx_valid(e.reserved2))return; // Existing device/body clip route.
        const auto& p=actor_config(r.grant.object_id,kja_companion::ally(r.grant)).profiles[r.profile];
        if(!p.body_mode||r.native_anim_failed||!kja_droid::fire_weapon_identity(owner.slot[i].state,r.transform_only,
            kja_stun::held(r.effects.mask)||(r.effects.mask&KJA_NPC_E_KNOCKDOWN)||r.cast.active,
            r.grant,(e.flags&KJA_VFX_LEFT)!=0,e.revision,e.item_id,e.base_item,e.weapon_class))return;
        kja_loadout current{};uintptr_t cc=0;if(!visual_source(e.owner,e.revision,current,cc))return;
        const uintptr_t gob=nat::gob_of(cc);if(!gob||gob!=r.gob)return;
        if(slam270b_bound(i)||r.droidslam50.cast)return;
        ++native_fire_events;
        if(hkai01_owned(unsigned(i))) {
            if (r.native_clip.active && ms()<r.native_clip.until &&
                (!strcmp(r.native_clip.name,"kja_hk_wrist") || !strcmp(r.native_clip.name,"kja_hk_flmin"))) return;
            hkai01_bark(unsigned(i));
        }
        if(hkai01_play(i,gob,kja_hkai01::Clip::fire)){
            r.native_firing=true;
            return;
        }
        const char* fire50=droidclip50_pick(i,gob,3,p.native_fire);
        if(fire50&&kja_droid_native::play(gob,fire50,p.native_fire_ms,ms(),r.native_clip)){
            r.native_firing=true;++native_anim_plays;
            if(s.debug&&log)log("DROID01 native fire id=%08x profile=%s clip=%s",e.owner,p.name,p.native_fire);
        }
    }
    // First clip of a role chain the body's model has (configured name first; run prefers crun/run), cached per
    // slot and body. Roles 0–3 are locomotion/fire, 4 is slam down, and 5–6 are back/front recovery.
    const char* droidclip50_pick(int i,uintptr_t gob,int role,const char* configured){
        static const char* const idle[]={"cpause1","pause1","creadyr","cready","cpause2",nullptr};
        static const char* const walk[]={"cwalk","walk","crun","run",nullptr};
        static const char* const run[]={"crun","run","cwalk","walk",nullptr};
        static const char* const fire[]={"b0a1","b5a1","b6a1","b8a1","b1a1","b0a2",nullptr};
        static const char* const down[]={"ckdbck","kdbck","ckdfwd","kdfwd","cdamages","cspasm","spasm","g0d1","m0d1","damages",nullptr};
        static const char* const back[]={"cgustandb","gustandb","cgustandf","gustandf",nullptr};
        static const char* const front[]={"cgustandf","gustandf","cgustandb","gustandb",nullptr};
        // Verified model roles. Native lookup must resolve the exact name.
        static const char* const turnL[]={"cturnl","chturnl","hturnl","turnleft",nullptr};
        static const char* const turnR[]={"cturnr","chturnr","hturnr","turnright",nullptr};
        static const char* const flinch[]={"cdamages","damages","g5d1",nullptr};
        static const char* const reverse[]={"kja_walkbk","walkback",nullptr}; // The back-pedal of the reworked mining droids
        static const char* const ready53[]={"creadyr","cready",nullptr}; // Combat stance
        static const char* const turnStep[]={"cwalk","walk",nullptr};
        static const char* const* const roles[]={idle,walk,run,fire,down,back,front,turnL,turnR,flinch,reverse,turnStep,ready53};
        static const char* const names[]={"idle","walk","run","fire","slam_down","slam_getup_back","slam_getup_front",
            "turn_left","turn_right","flinch","backpedal","turn_step","ready"};
        static struct Pick{uintptr_t gob;uint32_t id,generation,owner;const char* pick[13];bool done[13];} cache[KJA_NPC_SLOTS]{};
        if(i<0||i>=int(KJA_NPC_SLOTS)||role<0||role>=13||!gob)return configured&&*configured?configured:nullptr;
        auto& c=cache[i];const auto& g=owner.slot[i];
        if(c.gob!=gob||c.id!=g.object_id||c.generation!=g.generation||c.owner!=g.owner_epoch){
            c=Pick{};c.gob=gob;c.id=g.object_id;c.generation=g.generation;c.owner=g.owner_epoch;
        }
        if(c.done[role])return c.pick[role];
        c.done[role]=true;
        const auto list=roles[role];
        const bool own=configured&&*configured&&kja_eai05_k2::has_clip(gob,configured);
        if(own&&role!=2)c.pick[role]=configured;
        for(auto n=list;!c.pick[role]&&*n;++n)if(kja_eai05_k2::has_clip(gob,*n))c.pick[role]=*n;
        if(!c.pick[role]&&own)c.pick[role]=configured;
        if(log)log("DROIDCLIP50 slot=%d id=%08x role=%s configured=%s pick=%s",i,owner.slot[i].object_id,
            names[role],configured&&*configured?configured:"-",c.pick[role]?c.pick[role]:"none");
        return c.pick[role];
    }
    // The host arms this only after readback of a new native EffectKnockdown.
    // SlotRt is cleared on grant retirement. K2 continues to own the effect.
    void droidslam50_impact(int i,const kja_slam270a::Victim& key,uint32_t cast){
        auto& r=slot[i];
        if(!r.transform_only||owner.slot[i].state!=KJA_NPC_OWNED||!r.active_echo||
           r.grant.object_id!=key.target||r.grant.generation!=key.generation||
           r.grant.owner_epoch!=key.owner||area!=key.area||out.host_epoch!=key.host||r.identity02!=key.actor)return;
        r.droidslam50.cast=cast;
    }
    bool droidslam50_render(int i,uintptr_t c,uintptr_t gob,bool blocked){
        auto& r=slot[i];auto& slam=r.droidslam50;
        if(!slam.cast)return false;
        const bool external=external_clip_owner&&external_clip_owner(r.grant.object_id);
        const auto finish=[&]{
            if(!external&&slam.gob==gob&&r.native_clip.active)stop_native_clip(i,gob);
            slam={};
        };
        if(blocked||external||!peer_fresh||!r.transform_only||r.grant.hp<=0||
           (slam.gob&&slam.gob!=gob)||r.native_anim_failed){finish();return false;}
        // Read live state because landing can follow this frame's sample_slot.
        const auto effects=read_effects(c);
        const bool down=(effects&KJA_NPC_E_KNOCKDOWN)!=0;
        if(down){
            if(slam.phase==SlotRt::DroidSlam50::Down&&slam.playing==slam.cast)return true;
            stop_native_clip(i,gob);
            slam.gob=gob;
            slam.phase=SlotRt::DroidSlam50::Down;
            slam.playing=slam.cast;
            const char* name=droidclip50_pick(i,gob,4,nullptr);
            slam.forward=name&&(!strcmp(name,"ckdfwd")||!strcmp(name,"kdfwd"));
            const bool played=!r.native_anim_failed&&name&&kja_droid_native::play(gob,name,2000,ms(),r.native_clip);
            if(played)++native_anim_plays;
            if(log)log("DROIDSLAM50 body cast=%u target=%08x gen=%u phase=down clip=%s played=%d",
                slam.cast,r.grant.object_id,r.grant.generation,name?name:"none",int(played));
            return true;
        }
        if(kja_stun::held(effects)){finish();return false;}
        if(slam.phase==SlotRt::DroidSlam50::Down){
            stop_native_clip(i,gob);
            slam.phase=SlotRt::DroidSlam50::GetUp;
            const char* name=droidclip50_pick(i,gob,slam.forward?6:5,nullptr);
            const bool played=!r.native_anim_failed&&name&&kja_droid_native::play(gob,name,0,ms(),r.native_clip);
            if(played)++native_anim_plays;
            if(log)log("DROIDSLAM50 body cast=%u target=%08x gen=%u phase=getup clip=%s played=%d",
                slam.cast,r.grant.object_id,r.grant.generation,name?name:"none",int(played));
        }
        if(slam.phase==SlotRt::DroidSlam50::GetUp&&r.native_clip.active&&ms()<r.native_clip.until)return true;
        finish();
        return false;
    }
    // Clip names of the reworked mining droid models (back-pedal kja_walkbk.
    // combat stance creadyr, planted shot b0a2). The cue sets droidclip53_tell_at; the presenter plays the clip on the live body.
    bool droidclip53_on=true;
    uint64_t droidclip53_tell_at[KJA_NPC_SLOTS]{};
    unsigned droidclip53_misses=0;
    // The host presents the peer's pose and measured ground speed.
    bool droidanim53_present(int i,uintptr_t gob,const kja_enemy_cfg::Profile& p){
        auto& r=slot[i];
        if(!droidanim53_on || !droidai53_on || !droidtac53_peer(r))return false;
        const auto now=ms();
        auto& a=r.droidanim53;
        if(a.gob!=gob){
            a={};
            a.gob=gob;
            const auto creature=nat::creature(r.grant.object_id);
            a.walk=kja_eai05_k2::rt.cellf(creature,"walkdist");
            a.run=kja_eai05_k2::rt.cellf(creature,"rundist");
        }
        const auto stamp=r.grant.hp_drop_sequence;
        const auto pulse=r.status.force_requests&((1u<<kja_droidlive::Flinch)|(1u<<kja_droidlive::Stagger));
        if(pulse && (!a.flinchAt || stamp!=a.hitStamp) && now>=a.flinchAt){
            a.hitStamp=stamp;
            a.flinchAt=now+450;
            a.flinchUntil=now+(pulse&(1u<<kja_droidlive::Stagger)?260:180);
        }
        const float vx=kja_follow::bits_float(r.status.reserved[0]),vy=kja_follow::bits_float(r.status.reserved[1]);
        const float ground=(r.status.flags&KJA_NPC_S_GROUND) && std::isfinite(vx) && std::isfinite(vy)?
            std::min(10.f,std::hypot(vx,vy)):0.f;
        if(a.sample!=r.status.qpc){
            a.speed=ground>.12f?a.speed*.45f+ground*.55f:0.f;
            if(a.sample && std::isfinite(r.yaw)){
                const float delta=std::remainder(r.yaw-a.yaw,6.2831853f);
                if(std::fabs(delta)>.016f){a.pivot=delta>0?7:8;a.pivotUntil=now+110;}
            }
            a.sample=r.status.qpc;
            a.yaw=r.yaw;
        }
        if(droidclip53_tell_at[i]){ // The planted-shot clip starts with the cue
            const bool fresh=droidclip53_on && now<droidclip53_tell_at[i]+250 && now>=a.flinchUntil;
            droidclip53_tell_at[i]=0;
            if(fresh){
                const bool played=kja_droid_native::play(gob,"b0a2",0,now,r.native_clip);
                if(played){
                    r.native_firing=true;a.role=13;++native_anim_plays;
                    if(r.native_clip.until>now+1300)r.native_clip.until=now+1300; // braced + shot; then gait or stance again
                }
                if(log && (played || droidclip53_misses++<12))
                    log("DROIDCLIP53 tell id=%08x clip=b0a2 played=%d",r.grant.object_id,int(played));
            }
        }
        if(r.native_firing && r.native_clip.active && now<r.native_clip.until && now>=a.flinchUntil)return true;
        r.native_firing=false;
        int role=0;
        const char* name=nullptr;
        if(now<a.flinchUntil){
            role=9;
            name=droidclip50_pick(i,gob,role,nullptr);
        }
        if(!name && a.speed>.18f && now>=a.flinchUntil){
            const float along=vx*std::cos(r.yaw)+vy*std::sin(r.yaw);
            if(along<-.16f){role=10;name=droidclip50_pick(i,gob,role,nullptr);}
            if(!name){
                role=a.run>a.walk+.1f ? (a.speed>(a.run+a.walk)*.5f?2:1) : (a.speed>2.4f?2:1);
                name=droidclip50_pick(i,gob,role,p.native_move);
            }
        } else if(!name && now<a.pivotUntil && now>=a.flinchUntil){
            role=a.pivot;
            name=droidclip50_pick(i,gob,role,nullptr);
            if(!name){role=11;name=droidclip50_pick(i,gob,role,nullptr);}
        }
        if(!name && droidclip53_on && (r.status.force_requests&kja_droidlive::Visible)){role=12;name=droidclip50_pick(i,gob,role,nullptr);} // Combat stance
        if(!name){role=0;name=droidclip50_pick(i,gob,role,p.native_idle);}
        if(!name)return true;
        if(r.native_clip.active && now<r.native_clip.until && !strcmp(r.native_clip.name,name) &&
            (a.role==role || ((role==1||role==2) && (a.role==1||a.role==2))))return true;
        // A run-role fallback can resolve a walk clip, and vice versa.
        const bool run=!strcmp(name,"crun") || !strcmp(name,"run");
        const float authored=run?a.run:a.walk;
        const float rate=role==11?.40f:(role==1||role==2||role==10) && authored>.05f?
            std::clamp(a.speed/authored,.15f,5.f):1.f;
        const unsigned duration=role==9?unsigned(a.flinchUntil-now):0u;
        if(kja_droid_native::play(gob,name,duration,now,r.native_clip,rate)){
            ++native_anim_plays;
            if(role!=a.role && (role!=0 || a.role>=0) && log && now>=a.poseLog){
                log("DROIDANIM53 pose id=%08x role=%d clip=%s speed=%.2f authored=%.2f rate=%.2f",
                    r.grant.object_id,role,name,double(a.speed),double(authored),double(rate));
                a.poseLog=now+200;
            }
            a.role=role;
        }
        return true;
    }
    void native_idle(int i,uintptr_t gob){
        if(slot[i].effects.mask&kja_forcepwr13_wire::Whirl){stop_native_clip(i,gob);return;} // native K2 whirlwind owns its animation
        if(kja_e09::native_round(slot[i].grant))return; // K2 alone owns its attack animation
        auto& r=slot[i];const auto& p=actor_config(r.grant.object_id,kja_companion::ally(r.grant)).profiles[r.profile];
        if(nm_clip(i,gob))return;
        if(!r.transform_only||!p.body_mode||r.native_anim_failed)return;
        if(external_clip_owner&&external_clip_owner(owner.slot[i].object_id)){
            r.native_firing=false;return; // CR02 stopped the prior native lease before acquiring its own; never stop the new lease here
        }
        if(owner.slot[i].state!=KJA_NPC_OWNED||!r.active_echo||r.cast.active||
           (r.effects.mask&(KJA_NPC_E_KNOCKDOWN|kja_stun::hold_bits))){stop_native_clip(i,gob);return;}
        if(hkai01_owned(unsigned(i))){
            if(r.native_firing&&r.native_clip.active&&ms()<r.native_clip.until)return;
            const auto requested=kja_hkai01::clip(r.status.flags);
            if(requested!=kja_hkai01::Clip::fire&&
               hkai01_play(i,gob,requested))return;
        }
        if(droidanim53_present(i,gob,p))return; // DROIDANIM53 owns visual locomotion for paired live droids.
        // A brain grant plays the clip of its JA brain state (tell / strike / stagger / backstep / walk), once per strike.
        if(kja_eai05::tagged(r.grant)&&kja_eai05_k2::rt.clip(i,gob,r.status,ms(),r.native_clip,r.native_anim_failed,native_anim_plays))return;
        // An ENEMYAI05 ranged grant holds the aim clip during JA's aim settle / spin-up / laser lock.
        if(kja_enemy02::ranged(r.grant)&&kja_eai05_k2::rt.ranged_clip(i,gob,r.status,ms(),r.native_clip,native_anim_plays))return;
        const float dx=r.feet.x-r.native_last_feet.x,dy=r.feet.y-r.native_last_feet.y;
        if(dx*dx+dy*dy>1e-6f)r.native_moved_until=ms()+p.native_fire_ms;
        float speed=0.f; // Smoothed ground speed of the body (m/s)
        {static uint64_t at[KJA_NPC_SLOTS]{};static float v[KJA_NPC_SLOTS]{};const uint64_t now=ms();
         if(i>=0&&i<int(KJA_NPC_SLOTS)){const uint64_t dt=now>at[i]?now-at[i]:0;
             if(dt>0&&dt<500){v[i]=v[i]*.7f+.3f*std::sqrt(dx*dx+dy*dy)*1000.f/float(dt);}else if(dt>=500)v[i]=0.f;
             at[i]=now;speed=v[i];}}
        r.native_last_feet=r.feet;
        if(r.native_firing&&r.native_clip.active&&ms()<r.native_clip.until)return;
        r.native_firing=false;
        const bool moving=ms()<r.native_moved_until;
        const char* name=droidclip50_pick(i,gob,moving?(speed>2.4f?2:1):0,moving?p.native_move:p.native_idle);
        if(!name)return; // No clip of this role on the model
        if(r.native_clip.active&&ms()<r.native_clip.until&&!strcmp(r.native_clip.name,name))return;
        // Animation remains native: no height offset, skeletal retarget, or JA leg bob.
        if(kja_droid_native::play(gob,name,0,ms(),r.native_clip))++native_anim_plays;
    }
    int saber_state(uintptr_t item)const{
        if(!live()||!item)return -1;
        for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(owning(owner.slot[i].state))for(int k=0;k<2;++k)
            if(slot[i].item[k]==item&&slot[i].item_state[k]>=0)return slot[i].item_state[k];
        return -1;
    }
    uint32_t read_effects(uintptr_t c) {
        const uint32_t mask=c?nat::effects(c,cfg.knockdown_types,cfg.nknock,cfg.slowed_types,cfg.nslow,cfg.hasted_types,cfg.nhaste,
            cfg.helpless_sub,cfg.nhelpless,cfg.feared_sub,cfg.nfeared):0;
        return c&&forcepwr_mask?forcepwr_mask(id_of(c),mask):mask;
    }
    // Also runs with npc_takeover=0; same native detector for both sides, game thread only.
    bool sample_player(uint32_t id,bool context) {
        if(GetCurrentThreadId()!=thread)return false;
        if(id!=player_sample_id){player_sample_id=id;player_effects.reset();player_held_since=0;}
        const uint32_t before=player_effects.mask;
        const uintptr_t pc=context&&!faulted&&!nat::faulted&&id!=NONE?nat::creature(id):0;
        uint32_t mask=pc?read_effects(pc):0;
        // K2 Force Crush (status 15) on the player was published as plain
        // HELPLESS, so JA froze the player in BOTH_STAND1 for the 2.0 s native effect. Add CHOKED|CRUSHED: JA (any build)
        // lifts the player and plays the choke victim loop; K2 keeps duration, damage, death, VFX and sound.
        uint16_t pst=0;if(pc&&cfg.player_crush_status&&kja_stun_native::status(pc,pst))mask=kja_stun::player_mask(mask,pst,cfg.player_crush_status);
        player_effects.update(mask);
        if(((before^mask)&kja_forcepwr13_wire::Whirl)&&log)log("FORCEPWR13J whirlwind target=%08x phase=%s pose_owner=K2 native_status=10",id,(mask&kja_forcepwr13_wire::Whirl)?"begin":"end");
        const uint64_t t=GetTickCount64();
        if(kja_stun::held(mask)&&(!kja_stun::held(before)||mask!=before)) {
            if(!kja_stun::held(before))player_held_since=t;
            if(log)log("STUN01 player held effect=%s ms=%llu mask=0x%x",kja_stun::name(mask),
                static_cast<unsigned long long>(t-player_held_since),mask);
        } else if(!kja_stun::held(mask)&&kja_stun::held(before)) {
            if(log)log("STUN01 player released effect=%s ms=%llu",kja_stun::name(before),
                static_cast<unsigned long long>(t-player_held_since));
            player_held_since=0;
        }
        return kja_stun::held(mask);
    }
    void sample_slot(int i,uintptr_t c) {
        SlotRt& r=slot[i];const uint32_t before=r.effects.mask;
        uint32_t sampled=read_effects(c);
        if(kja_enemy02::ranged(r.grant)||kja_enemy03::tagged(r.grant)){
            const float factor=nat::movement_factor(r.grant.object_id);
            r.grant.reserved[2]=kja_d13::respeed(r.grant.reserved[2],uint32_t(factor*1000.f+.5f)); // Preserve tagged machine metadata
            const uint32_t movement=factor<.999f?KJA_NPC_E_SLOWED:factor>1.001f?KJA_NPC_E_HASTED:0;
            sampled=(sampled&~uint32_t(KJA_NPC_E_SLOWED|KJA_NPC_E_HASTED))|movement;
        }
        r.effects.update(sampled);
        if(((before^r.effects.mask)&kja_forcepwr13_wire::Whirl)&&log)log("FORCEPWR13J whirlwind target=%08x phase=%s pose_owner=K2 native_status=10",r.grant.object_id,(r.effects.mask&kja_forcepwr13_wire::Whirl)?"begin":"end");
        r.grant.effects=r.effects.mask;r.grant.effects_revision=r.effects.revision;
        if(before!=r.effects.mask&&log)log("STUN01 npc slot=%d helpless=%d effect=%s mask=0x%x rev=%u",i,
            int((r.effects.mask&KJA_NPC_E_HELPLESS)!=0),kja_stun::name(r.effects.mask),r.effects.mask,r.effects.revision);
    }
    // configuration ----
    #include "regular_droid_close_host.inl"
    #include "npc_modes_runtime_NPCMODES01_v001.inl"
    #include "npc_close_range_NPCRANGE01_v001.inl"
    void configure(const wchar_t* ini,const wchar_t* dir,DWORD gt,void(*logger)(const char*,...)){
        locomotion={};
        kja_groundclip13q::configure(ini,logger);
        thread=gt;log=logger;freq=kja_npc::frequency();if(!freq)freq=1;nm_configure(dir);npcr_configure(dir);
        auto I=[&](const wchar_t* k,int d,int lo,int hi){int v=int(GetPrivateProfileIntW(L"kja",k,d,ini));return v<lo?lo:v>hi?hi:v;};
        droidfx50_enabled=I(L"droidfx50",1,0,1)!=0;
        droid_churn_log = I(L"droid_churn_log",1,0,1)!=0;
        droid_churn_memo.clear();
        const int retail_arms=I(L"blaster02_arms",0,0,1);
        s.npc_arms=unsigned(I(L"blaster02_npc_arms",retail_arms?2:0,0,2));
        s.npc_spine=I(L"blaster02_npc_spine",I(L"blaster02_model_aim",1,0,1),0,1)!=0;
        s.npc_single_arms=I(L"blaster02_single_arms",1,0,1)!=0;
        if(log)log("BLASTAIM230 scope=%u single=%d spine=%d",s.npc_arms,int(s.npc_single_arms),int(s.npc_spine));
        s.npc_fade_ms=uint32_t(I(L"blaster02_blend_ms",150,20,1000));s.npc_fire_ms=uint32_t(I(L"blaster02_fire_ms",220,50,1500));
        s.helpless_freeze=I(L"npc_helpless_freeze",1,0,1)!=0;s.malak48=I(L"malak_hold_effects",1,0,1)!=0;
        s.takeover=I(L"npc_takeover",0,0,1)!=0;
        s.malak_ai=I(L"malakai01",0,0,1)!=0;
        {wchar_t w[128]{};GetPrivateProfileStringW(L"kja",L"npc_takeover_modules",L"plcaa",w,128,ini);
         int n=0;for(;n<127&&w[n];++n)s.modules[n]=w[n]<128?char(std::tolower(int(w[n]))):'_';s.modules[n]=0;}
        s.max_owned=uint32_t(I(L"npc_max_owned",1,1,7));s.force=I(L"npc_force",0,0,1)!=0;
        s.endround_guard=I(L"npc_endround_guard",1,0,1)!=0;
        s.cast_direct=I(L"npc_cast_direct",0,0,1)!=0;s.player_levels=I(L"npc_player_levels",1,0,1)!=0;
        s.require_pose_map=I(L"npc_require_pose_map",1,0,1)!=0;s.allow_transform_only=I(L"npc_allow_transform_only",0,0,1)!=0;
        s.grant_range=float(I(L"npc_grant_range_m",30,1,40));s.engage_range=float(I(L"npc_engage_range_m",15,1,40));
        s.cast_range=float(I(L"npc_cast_range_m",8,1,40));
        s.t.grant_timeout_ms=uint32_t(I(L"npc_grant_timeout_ms",1500,200,10000));s.t.release_ack_ms=uint32_t(I(L"npc_release_ack_ms",500,100,5000));
        s.t.regrant_backoff_ms=uint32_t(I(L"npc_regrant_backoff_ms",5000,0,60000));s.t.ja_stale_release_ms=uint32_t(I(L"npc_ja_stale_release_ms",1000,250,10000));
        s.t.uncommandable_grace_ms=uint32_t(I(L"npc_uncommandable_grace_ms",250,0,5000));s.t.max_timeouts=uint32_t(I(L"npc_max_timeouts",3,1,100));
        s.t.cast_started_timeout_ms=uint32_t(I(L"cast_started_timeout_ms",1500,200,10000));s.t.cast_hard_timeout_ms=uint32_t(I(L"cast_hard_timeout_ms",6000,500,30000));
        s.slot_pressure=I(L"npc_slot_pressure",1,0,1)!=0;s.debug=I(L"npc_debug",0,0,1)!=0;
        // 1 = an owned NPC's JA pose resumes after a stale JA frame (LIVEDROP).
        kja_npc_pose::stale_resume=I(L"npc_pose_stale_resume",1,0,1)!=0;
        if(log&&s.takeover)log("ENEMY01 FORCEANIM01 npc_pose_stale_resume=%d",int(kja_npc_pose::stale_resume));
        // Tunable ally follow radius without a rebuild (FOLLOW_PLAN stage 1).
        s.follow_step_cm=uint32_t(I(L"ally_follow_step_cm",100,0,1000));s.follow_min_cm=uint32_t(I(L"ally_follow_min_cm",280,0,2000));
        {auto& c13=kja_comp13n::cfg;c13.enabled=I(L"comp13n_rejoin",1,0,1)!=0;
         c13.stuck_min_m=float(I(L"compfollow_stuck_min_m",4,3,25));c13.far_m=float(I(L"compfollow_far_m",12,8,38)); /* Was 18 */
         c13.stuck_ms=uint32_t(I(L"compfollow_stuck_confirm_ms",200,0,10000));c13.far_ms=uint32_t(I(L"compfollow_far_ms",800,500,30000)); /* Was 1200 */
         c13.cooldown_ms=uint32_t(I(L"comp13n_cooldown_ms",3000,1000,60000)); /* Was 6000 */ c13.follow59=I(L"follow59_stall_override",1,0,1)!=0;c13.follow59_ms=uint32_t(I(L"follow59_stall_ms",3000,1000,30000)); if(log)log("FOLLOW59 v001 config stall_override=%d stall_ms=%u",int(c13.follow59),c13.follow59_ms); c13.follow61=I(L"follow61_visible_handback",1,0,1)!=0;c13.follow61_ms=uint32_t(I(L"follow61_visible_ms",4000,1000,30000));c13.follow61_hold_ms=uint32_t(I(L"follow61_hold_ms",10000,2000,60000));c13.follow61_regrant_m=float(I(L"follow61_regrant_dm",35,20,80))/10.f; if(log)log("FOLLOW61 v001 config handback=%d visible_ms=%u hold_ms=%u regrant_m=%.1f",int(c13.follow61),c13.follow61_ms,c13.follow61_hold_ms,double(c13.follow61_regrant_m));  
         if(log)log("COMPFOLLOW01 recovery rejoin=%d stuck_min_m=%.0f far_m=%.0f stuck_ms=%u far_ms=%u cooldown_ms=%u grant_range_m=%.0f",int(c13.enabled),
             double(c13.stuck_min_m),double(c13.far_m),c13.stuck_ms,c13.far_ms,c13.cooldown_ms,double(s.grant_range));}
        {wchar_t m[16]{};GetPrivateProfileStringW(L"kja",L"npc_death_mode",L"k2",m,16,ini);
         if(wcscmp(m,L"k2")&&log)log("ENEMY01 npc_death_mode=%ls not supported in v002; using k2",m);}
        owner.t=s.t;
        // patches/kja_enemy_ai.ini, deployed next to the bridge as kja_enemy_ai.ini. Missing file = built-in defaults.
        kja_enemy_cfg::defaults(cfg);
        wchar_t data[MAX_PATH];swprintf_s(data,MAX_PATH,L"%s\\kja_enemy_ai.ini",dir);
        FILE* f=_wfopen(data,L"rb");
        if(f){static char text[32768];const size_t n=fread(text,1,sizeof(text)-1,f);fclose(f);text[n]=0;
            const bool ok=kja_enemy_cfg::parse(text,cfg);
            if(log)log("ENEMY01 data kja_enemy_ai.ini bytes=%u ok=%d profiles=%d unknown=%u bad=%u%s%s",unsigned(n),int(ok),
                cfg.nprofiles,cfg.unknown_keys,cfg.bad_values,cfg.diag[0]?" diag: ":"",cfg.diag);}
        else if(log&&s.takeover)log("ENEMY01 data kja_enemy_ai.ini absent; built-in defaults (= shipped data)");
        cfg.lists.clear.add(0x3d);cfg.lists.clear.add(0x40);cfg.lists.clear.add(0x46);
        kja_eai05_k2::rt.configure(ini,dir,cfg,log); // [kja] enemy_behaviour (absent = off); appends the internal brain profile
        kja_dm01_k2::rt.configure(ini,dir,log); // [kja] capability
        kja_e09_k2::configure(ini,dir,log,kja_eai05_k2::rt.motion.enabled);kja_e09_k2::reset();
        kja_d13_bridge::configure(ini,log); // DROIDAI13S default 0
        droid53_abilities=GetPrivateProfileIntW(L"kja",L"droidabil53",1,ini)!=0;
        keep_brief53=GetPrivateProfileIntW(L"kja",L"enemy_keep_brief",1,ini)!=0;
        droidlive53_on=I(L"droid_live",1,0,1)!=0;
        droidlive53_devices=I(L"droid_live_abilities",1,0,1)!=0;
        droidtac53_configure(ini);
        droidai53_on=I(L"droidai53",1,0,1)!=0;
        droidanim53_on=I(L"droidanim53",1,0,1)!=0;
        droidclip53_on=I(L"droidclip53",1,0,1)!=0;
        droidgear53_configure(ini);
        droidlive53_control=droidlive53_on?(kja_droidlive::On |
            (I(L"droid_live_move",1,0,1)?kja_droidlive::Move:0u) |
            (I(L"droid_live_react",1,0,1)?kja_droidlive::React:0u) |
            (I(L"droid_live_fire",1,0,1)?kja_droidlive::Fire:0u) |
            (uint32_t(I(L"droid_live_roll_pct",100,0,200))<<24)):0u;
        droid53_behavior=0;
        const wchar_t* keys[]={L"droidbeh53_burst",L"droidbeh53_hunt",L"droidbeh53_stagger"};
        for(unsigned n=0;n<kja_droid53::Count;++n)
            if(GetPrivateProfileIntW(L"kja",keys[n],1,ini))droid53_behavior|=kja_droid53::host_bit(n);
        kja_mdbh13s1::configure(ini,log); // Independent switches, all default 0
        enabled=s.takeover;
        allies=I(L"ally_takeover",0,0,1)!=0;
        k1ally50_takeover=I(L"k1_party_takeover",1,0,1)!=0;
        duel55_jka_end=I(L"duel55_jka_endround",1,0,1)!=0;duel55_broad=I(L"duel55_broad",0,0,1)!=0;
        if(log)log("DUEL55 v003 config jka_endround=%d broad=%d rings=tar_m02ae,korr_m35aa script=kja_duel55_er",int(duel55_jka_end),int(duel55_broad));
        ally_cfg=cfg;ally_cfg.nprofiles=0;ally_cfg.unknown_keys=ally_cfg.bad_values=0;ally_cfg.diag[0]=0;
        swprintf_s(data,MAX_PATH,L"%s\\kja_ally_ai.ini",dir);f=_wfopen(data,L"rb");
        if(f){static char text[16384];const size_t n=fread(text,1,sizeof(text)-1,f);fclose(f);text[n]=0;
            const bool loco_ok=kja_loco::consume(text,locomotion);
            if(!kja_enemy_cfg::parse(text,ally_cfg,false)||ally_cfg.unknown_keys)allies=false;
            if(!loco_ok&&log)log("LOCO01 invalid config; disabled");
        }else allies=false;
        comp55_build(); // Code-default ally profiles in the free slots (after the ally ini, before saber50)
        auto& saber50=ally_cfg.profiles[summon50_profile];
        saber50=kja_enemy_cfg::Profile{};
        strcpy_s(saber50.name,"summoned_saber");
        saber50.force_auto=saber50.kicks=false;
        allies=allies||kja_tame_native::enabled; // TAME01 uses enemy creature profiles with the existing ally transport.
        if(log)log("COMP01 configured allies=%d profiles=%d follow_step_cm=%u follow_min_cm=%u (requires JA capability)",allies,
            ally_cfg.nprofiles,s.follow_step_cm,s.follow_min_cm); // Show the follow tuning
    }
    // Every party
    // member gets a JA grant, so FOLLOW02 (follow + settle) drives it instead of the COMPFOLLOW01 leash alone. Code defaults sit in
    // ally_cfg's FREE parsed slots [nprofiles, ParsedProfileCap): select_profile never walks them; comp55_default picks one only
    // after the ally ini (and the ally ini with the off-hand ignored) found nothing for a party member.
    int comp55_idx[5]{-1,-1,-1,-1,-1};int comp55_n=0;uint32_t comp55_seen[32]{};unsigned comp55_seen_n=0;
    void comp55_build(){
        comp55_n=0;for(int& x:comp55_idx)x=-1;comp55_seen_n=0;
        if(!allies){if(log)log("COMP55 v002 code defaults off: ally takeover is off (kja_ally_ai.ini missing / refused or ally_takeover=0)");return;}
        const uint32_t kind[5]={KJA_W_MELEE,KJA_W_MELEE_STAFF,KJA_W_NONE,KJA_W_RIFLE,KJA_W_SABER};
        for(int k=0;k<5;++k){
            const int at=ally_cfg.nprofiles+comp55_n;
            if(at>=kja_enemy_cfg::ParsedProfileCap){
                if(log)log("COMP55 v002 code default kind=%u skipped: no free profile slot (ally ini has %d)",kind[k],ally_cfg.nprofiles);continue;}
            const kja_enemy_cfg::Config* from=&cfg;
            int src=kja_enemy_cfg::select_profile(cfg,kind[k],KJA_W_NONE,nullptr,nullptr,0,nullptr);
            if(src<0){from=&ally_cfg;src=kja_enemy_cfg::select_profile(ally_cfg,kind[k],KJA_W_NONE,nullptr,nullptr,0,nullptr);}
            if(src<0){if(log)log("COMP55 v002 code default kind=%u skipped: no generic profile in the enemy or ally file",kind[k]);continue;}
            kja_enemy_cfg::Profile q=from->profiles[src];
            char nm[sizeof(q.name)]{};_snprintf_s(nm,sizeof(nm),_TRUNCATE,"code_%s",from->profiles[src].name);strcpy_s(q.name,nm);
            strcpy_s(q.tag,"*");q.nclasses=0;q.appearance[0]=0;
            if(kind[k]==KJA_W_MELEE)q.dual_melee=true;
            ally_cfg.profiles[at]=q;comp55_idx[k]=at;++comp55_n;
            if(log)log("COMP55 v002 code default profile=%s kind=%u slot=%d from=%s:%s",q.name,kind[k],at,from==&cfg?"enemy":"ally",from->profiles[src].name);
        }
        if(log)log("COMP55 v002 config code_defaults=%d ini_profiles=%d cap=%d",comp55_n,ally_cfg.nprofiles,kja_enemy_cfg::ParsedProfileCap);
    }
    int comp55_default(uint32_t id,uint32_t right,uint32_t left,const char* tag,const uint32_t* cls,int ncls,const char* label){
        if(!kja_companion_native::member(id))return -1; // party members only; TAME01 / summons keep their own rules
        const char* why="ini_offhand";
        int p=left!=KJA_W_NONE?kja_enemy_cfg::select_profile(ally_cfg,right,KJA_W_NONE,tag,cls,ncls,label):-1;
        if(p<0){why="code_default";
            for(int k=0;k<5&&p<0;++k){const int x=comp55_idx[k];
                if(x>=0&&kja_enemy_cfg::profile_matches(ally_cfg.profiles[x],right,KJA_W_NONE,tag))p=x;}}
        if(p<0)why="none";
        bool seen=false;for(unsigned i=0;i<comp55_seen_n&&i<32;++i)if(comp55_seen[i]==id)seen=true;
        if(!seen){comp55_seen[comp55_seen_n%32]=id;++comp55_seen_n;
            if(log)log("COMP55 default id=%08x tag=%s right=%u left=%u profile=%s source=%s",id,tag?tag:"",right,left,
                p>=0?ally_cfg.profiles[p].name:"-",why);}
        return p;
    }
    void comp55_source(uint32_t id,const char* tag,int profile,const char* name){
        if(log)log("COMP55 table id=%08x tag=%s profile=%s source=%s",id,tag?tag:"",name?name:"-",
            profile>=0&&profile<ally_cfg.nprofiles?"ini":profile>=0&&profile<kja_enemy_cfg::ParsedProfileCap?"code_default":"internal");
    }
    // Called once after CB01/L1/L2 are installed. Installs L3, L5 (opt), L7; any byte mismatch disables ENEMY01.
    bool install(bool cb_ready,bool attack_gate,bool pose_ready,bool (*cast_pred)(uintptr_t,uint32_t),
        bool (*end_pred)(uint32_t),bool (*item_pred)(uintptr_t)){
        if(!enabled)return false;
        if(allies&&(!s.endround_guard||!kja_companion_move::install())){
            allies=false;if(log)log("COMP01 disabled: needs exact movement gate and endround guard");
        }
        kja_companion_native::enabled=allies;
        kja_companion_move::owned=[](uintptr_t c){return runtime_move_owned(c);};
        const char* why=nullptr;
        if(!cb_ready)why="needs combat_bridge=1, combat_native=1 and the CB01 round gate";
        else if(!attack_gate)why="needs attack_gate=1 (L1)";
        else if(!pose_ready&&!s.allow_transform_only&&!kja_appear::active())why="needs pose=1 (Tier B) or npc_allow_transform_only=1";
        if(!why){kja_cast_gate::refuse=cast_pred;if(!kja_cast_gate::install())why="L3 cast gate bytes differ at 0x00565310";}
        if(!why&&s.endround_guard){kja_endround_guard::owned=end_pred;if(!kja_endround_guard::install())why="L5 end-round call sites differ";}
        if(!why&&!kja_item_hooks::install(item_pred,runtime_grenade_refused))why="L7 item hook bytes differ at 0x0057B4C0/0x005B8000";
        if(why){enabled=false;kja_companion_native::enabled=false;kja_cast_gate::refuse=nullptr;kja_endround_guard::owned=nullptr;kja_item_hooks::disarm();
            if(log)log("ENEMY01 disabled at install: %s",why);return false;}
        if(log)log("ENEMY01 installed: L1 attack gate, L2 round gate, L3 cast gate, L5 endround guard=%d, L7 item hooks; "
            "modules=%s max_owned=%u force=%d pose_map=%d transform_only=%d grant=%.0fm engage=%.0fm",
            int(kja_endround_guard::installed()),s.modules,s.max_owned,int(s.force),int(s.require_pose_map),
            int(s.allow_transform_only),double(s.grant_range),double(s.engage_range));
        return true;
    }
    bool module_ok()const{
        if(scene_admit&&!scene_admit(module,nullptr))return false;
        if(!module[0])return false;if(!strcmp(s.modules,"*"))return true;
        const char* p=s.modules;const size_t n=strlen(module);
        while(*p){while(*p==' '||*p==',')++p;size_t k=0;while(p[k]&&p[k]!=','&&p[k]!=' ')++k;
            if((k==n&&!strncmp(p,module,n))||(k==strlen(kja_modb::policy_module(module))&&!strncmp(p,kja_modb::policy_module(module),k)))return true;p+=k;}
        return module_ready&&module_ready(module); // List miss -> MODRT01 READY/ENGAGED module
    }
    // release (design 3.1 release; no pointer from an earlier frame is used) ----
    void reply(const Pending& p,uint16_t status,int fp,uint8_t save=0xff){
        kja_npc_cast_reply r{};r.sequence=p.sequence;r.owner_epoch=p.epoch;r.caster=p.caster;r.target=p.target;
        r.k2_spell=p.spell;r.status=status;r.save=save;r.slot=uint8_t(p.slot);r.fp_after=int16_t(fp);r.ja_power=uint16_t(p.ja_power);
        r.qpc=now_qpc;kja_npc::push_reply(out,r);
        if(log)log("ENEMY01 cast %s slot=%u seq=%u spell=%d power=%u fp=%d",cast_name(status),p.slot,p.sequence,
            p.spell==NO_SPELL?-1:int(p.spell),p.ja_power,fp);
    }
    void drop_handles(int i){if(slam270b_body.slot==i){kja_slam270b::lease.retired=true;slam270b_finish(false);}if(crush_forget)crush_forget(i);SlotRt& r=slot[i];r.arms.forget();r.pose.arms_on=false;r.pose.arms={};r.loco={};r.pose.blend=1.f;r.pose.drop();r.draw.drop();r.gob=0;r.gob_checked=false;r.nattach=0;
        r.renderBody364={};r.native_clip={};r.native_firing=false;
        kja_eai05_k2::rt.motion.suspend(i);
        r.item[0]=r.item[1]=0;r.item_state[0]=r.item_state[1]=-1;r.have_transform=false;}
    void (*crush_prepare)(int,uintptr_t)=nullptr;
    void (*crush_stop)(int,uintptr_t)=nullptr;
    void (*crush_forget)(int)=nullptr;
    bool (*grip_defer_death)(int)=nullptr;
    bool (*gripctrl_transform_required)(int)=nullptr;
    bool (*dominion_render_owner)(int)=nullptr;
    void (*gripctrl_pose)(int,const kja_npc_status&,uintptr_t,uintptr_t,uintptr_t,const kja_vec3&,bool)=nullptr;
    bool (*grip_transform_ok)(int,const kja_npc_status&)=nullptr; // Exact keyed physics echo only
    using LoadoutOffer=kja_dominion_lease258::Offer;
    bool (*dominion_lease_retire)(int,uintptr_t)=nullptr;
    LoadoutOffer (*dominion_lease_offer)(uint32_t,uint32_t,const nat::Facts&)=nullptr;
    void (*dominion_lease_offered)(uint32_t,uint32_t,uint32_t)=nullptr;

    void release_loadout(int i,const char* branch,uintptr_t actor,DroidChurnSite site=DroidChurnSite::here()){
        const auto& g=slot[i].grant;
        const bool reoffer=actor&&actor==slot[i].identity02&&dominion_lease_retire&&dominion_lease_retire(i,actor);
        if(log)log("DOMINIONLEASE258 loadout host=%u area=%08x slot=%d id=%08x gen=%u owner=%u branch=%s reoffer=%d",
            seat_host02,area,i,g.object_id,g.generation,g.owner_epoch,branch,int(reoffer));
        if(reoffer)drop_handles(i);
        release(i,KJA_NPC_R_LOADOUT,false,{},site,branch);
    }

    void droid_churn_release(int i, uint32_t reason, uint32_t prior_state, uint32_t prior_epoch,
                             DroidChurnDetail detail, DroidChurnSite site, const char* branch) {
        if (!droid_churn_log || !log) return;
        const auto& r = slot[i];
        const auto& key = owner.slot[i];
        if (kja_companion::ally(r.grant) || !kja_e07::machine(r.grant)) return;
        // One line per transition. Suppress repeat decisions for the same id and source line within 200 ms.
        const uint32_t memo_reason = (reason << 24) | site.line;
        if (!droid_churn_memo.note(key.object_id,memo_reason,ms(),200)) return;
        const char* leaf = strrchr(site.file,'\\');
        if (!leaf) leaf = strrchr(site.file,'/');
        log("DROIDCHURN53 release id=%08x reason=%s site=%s:%u branch=%s fields=%s values=%lld,%lld,%lld,%lld "
            "slot=%d gen=%u epoch=%u release_epoch=%u state=%s host=%u area=%08x frame=%u ms=%llu "
            "grant_hp=%d cached_dist_m=%.2f missing=%u requested=%d action=%d scripted=%d "
            "brief=%d loading=%d paused=%d gui=%d focus=%d peer_fresh=%d native_round=%d",
            key.object_id,reason_name(reason),leaf?leaf+1:site.file,site.line,branch,detail.fields,
            static_cast<long long>(detail.a),static_cast<long long>(detail.b),
            static_cast<long long>(detail.c),static_cast<long long>(detail.d),
            i,key.generation,prior_epoch,key.owner_epoch,state_name(prior_state),
            combat_context.host_epoch,area,frame,static_cast<unsigned long long>(ms()),
            int(r.grant.hp),double(r.distance),r.missing,int(in.requested),int(in.action),int(in.scripted),
            int(in.brief),int(in.loading),int(in.paused),int(in.gui),int(in.focus),int(peer_fresh),
            int(kja_e09::native_round(r.grant)));
    }

    void release(int i,uint32_t reason,bool nativeOnly364=false,DroidChurnDetail detail={},
                 DroidChurnSite site=DroidChurnSite::here(),const char* branch="release"){
        const bool dying=reason==KJA_NPC_R_DEATH;
        const auto id=owner.slot[i].object_id, gen=owner.slot[i].generation, epoch=owner.slot[i].owner_epoch;
        // A cold grant may have no render cache yet. Keep a value copy across callbacks.
        auto deathBody=slot[i].renderBody364;
        if(dying && !deathBody.actor)
            deathBody=kill364::inContact && kill364::contact.id==id ? kill364::contact : kill364::resolve(id);
        auto sameGrant=[&]{
            return owner.slot[i].object_id==id && owner.slot[i].generation==gen && slot[i].grant.generation==gen;
        };
        auto deathBodyCurrent=[&]{
            if(nativeOnly364)return false;
            if(sameGrant() && deathBody.id==id && deathBody.area==area && deathBody.generation==gen &&
               deathBody.actor==slot[i].identity02 && kill364::current(deathBody))return true;
            kill364::refused("death_handoff",deathBody,"presentation_changed");
            nativeOnly364=true;
            return false;
        };
        if(dying)deathBodyCurrent();
        const bool ragDeathCandidate=!nativeOnly364&&reason==KJA_NPC_R_DEATH&&kja_mdrag13s1::death;
        const bool coldRag=ragDeathCandidate&&owner.slot[i].state==KJA_NPC_GRANTING&&!slot[i].pose.cache.map;
        const bool rag13s1=ragDeathCandidate&&!coldRag&&kja_mdrag13s1::death(i,owner.slot[i].object_id,slot[i].grant.generation);
        if(dying&&!rag13s1&&grip_defer_death&&deathBodyCurrent()&&grip_defer_death(i))return;
        // An unposed offer gains no authority over an existing native Grip handback.
        if(coldRag && deathBodyCurrent())kja_mdrag13s1::death(i,owner.slot[i].object_id,slot[i].grant.generation);
        const auto corpse_id=owner.slot[i].object_id;
        const auto corpse_gen=slot[i].grant.generation;
        if(dying && (!sameGrant() || owner.slot[i].owner_epoch!=epoch))return;
        const uint32_t prior_state = owner.slot[i].state;
        if(owner.release(i,reason,ms())){
            droid_churn_release(i,reason,prior_state,epoch,detail,site,branch);
            if(summon50_slot(slot[i])&&log)log("SABERSUMMON50 release id=%08x gen=%u epoch=%u slot=%d reason=%s",
                owner.slot[i].object_id,slot[i].grant.generation,owner.slot[i].owner_epoch,i,reason_name(reason));
            const auto releasingEpoch=owner.slot[i].owner_epoch;
            if(kja_eai06::cfg.enabled&&kja_eai06::cfg.enemyai07.enabled&&
               (reason==KJA_NPC_R_DEATH||reason==KJA_NPC_R_DESTROYED)){
                handover07[i]={owner.slot[i].object_id,NONE,area,"death_or_destroyed"};
                if(log)log("ENEMYAI07 slot handover slot=%d old=%08x new=pending reason=%s stage=release",i,handover07[i].old,handover07[i].reason);
            }
            if(dying && (!sameGrant() || owner.slot[i].owner_epoch!=releasingEpoch))return;
            if(dying)deathBodyCurrent();
            release_native(i,reason,nativeOnly364);
            if(dying)kill364::mark("release_native_returned");
            if(dying && kja_mdrag13s1::rag01_enabled && owner.slot[i].owner_epoch==releasingEpoch && deathBodyCurrent()){
                kill364::mark("before_rag_death");
                kja_mdrag13s1::rag01_death(corpse_id,corpse_gen);
                kill364::mark("rag_death_returned");
            }
        }
    }
    // Native half of release; the state machine has already moved the slot to RELEASING with a new epoch.
    void controller_transition(int i,kja_combat_controller::State next,const char* reason){
        auto& r=slot[i];
        if(kja_companion::ally(r.grant)||kja_e09::native_round(r.grant))return;
        const auto previous=r.combat_controller;
        if(!kja_combat_controller::change(r.combat_controller,next)||!log)return;
        log("K1COMBAT01 controller module=%s area=%08x host=%u slot=%d id=%08x generation=%u owner=%u from=%s to=%s reason=%s",
            module,area,combat_context.host_epoch,i,owner.slot[i].object_id,r.grant.generation,owner.slot[i].owner_epoch,
            kja_combat_controller::name(previous),kja_combat_controller::name(next),reason);
    }
    void release_native(int i,uint32_t reason,bool nativeOnly364=false){
        SlotRt& r=slot[i];const uint32_t id=owner.slot[i].object_id;
        const uint32_t initialGeneration=r.grant.generation, releasingEpoch=owner.slot[i].owner_epoch;
        auto stillReleasing=[&]{
            const auto& ownerSlot=owner.slot[i];
            return ownerSlot.object_id==id && ownerSlot.generation==initialGeneration &&
                   ownerSlot.owner_epoch==releasingEpoch && ownerSlot.state==KJA_NPC_RELEASING;
        };
        flush_follow(i,true); // retain the final state even when a release falls inside the sample interval
        const bool had_cast=r.cast.active;
        if(r.cast.active){r.cast.active=false;reply(r.cast,KJA_NPC_C_CANCELLED,0);}
        if(!stillReleasing())return;
        if(!nativeOnly364&&kja_dlgpose13s::enabled&&kja_dlgpose13s::capture&&reason!=KJA_NPC_R_AREA&&reason!=KJA_NPC_R_LOAD&&reason!=KJA_NPC_R_DESTROYED&&reason!=KJA_NPC_R_FAULT&&!faulted)
            if(r.pose.cache.map)kill364::on_body(r.renderBody364,"dialogue_capture",[&]{
                if(r.pose.cache.gob==r.renderBody364.gob)kja_dlgpose13s::capture(r.pose.cache,id,r.grant.right.weapon_class,"companion_native_handoff");
            });
        if(!stillReleasing())return;
        r.pose.owner(false,now_qpc);
        if(!stillReleasing())return;
        kja_vec3 placed{NAN,NAN,NAN};
        if(nativeOnly364||reason==KJA_NPC_R_AREA||reason==KJA_NPC_R_LOAD||reason==KJA_NPC_R_DESTROYED||reason==KJA_NPC_R_FAULT||faulted){drop_handles(i);}
        else{
            const uintptr_t c=nat::creature(id);
            if(!c||c!=r.identity02){drop_handles(i);reason=KJA_NPC_R_DESTROYED;owner.slot[i].reason=reason;}
            else{
                if(r.gob){
                    const auto saved=r.renderBody364;
                    const auto gob=saved.gob;
                    bool valid=true;
                    auto restore=[&](const char* name,auto operation){
                        if(valid)valid=stillReleasing() && kill364::on_body(saved,name,operation);
                    };
                    if(r.arms.lease.active || r.loco.state.have){
                        restore("release_arms",[&]{
                            if(r.pose.cache.gob!=gob || !r.pose.cache.identity())return;
                            kja_npc_arms::Native arms{gob,&r.pose.cache};
                            r.arms.release(arms);
                        });
                        if(reason!=KJA_NPC_R_DEATH && locomotion.config.enabled && !had_cast && !kja_stun::held(r.effects.mask))
                            restore("release_locomotion",[&]{kja_loco_native::release(id,thread,kja_cb_native::hp(c)>0,r.loco);});
                    }
                    if(slam270b_body.slot==i){
                        kja_slam270b::lease.retired=true;
                        restore("release_slam",[&]{slam270b_finish(true);});
                    }
                    if(crush_stop)restore("release_crush",[&]{crush_stop(i,gob);});
                    if(reason!=KJA_NPC_R_DEATH && !kja_e09::native_round(r.grant))
                        restore("release_clip",[&]{stop_native_clip(i,gob);});
                    if(r.pose.cache.map && r.pose.cache.gob==gob)restore("release_pose",[&]{r.pose.restore();});
                    if(reason==KJA_NPC_R_DEATH&&corpse_settle357)corpse_settle357(id);
                    restore("release_draw",[&]{
                        uintptr_t cur[25]{gob};int n=1;
                        if(collect)n+=collect(gob,cur+1,0,24,0);
                        if(n<1 || n>25 || !kill364::current(saved))return;
                        if(!stillReleasing())return;
                        r.draw.restore(cur,n,[](uintptr_t p,uint8_t v){nat::write_byte(p,0x12,v);});
                    });
                    if(update_dependents)restore("release_dependents",[&]{update_dependents(gob);});
                }
                if(!stillReleasing())return;
                drop_handles(i);
                nat::Facts f{};
                if(reason!=KJA_NPC_R_DEATH && nat::creature(id)==c)nat::facts(id,f,false);
                const bool alive=f.valid && f.hp>0 && f.area==area;
                if(alive && !scene_release_preserves_transform && stillReleasing() && nat::creature(id)==c){
                    kja_vec3 feet=f.feet;
                    const bool corrected=kja_groundclip13q::clamp(id,feet,"release");
                    float wz=0.f;
                    const bool walk=kja_cb::finite(feet)&&nat::walk_height(id,feet,wz);
                    const bool ground=(r.status.flags&KJA_NPC_S_GROUND)!=0;
                    const Place pl=place_policy(true,ground,walk,wz,feet.z);
                    if(stillReleasing() && nat::creature(id)==c){
                        if(pl==PL_FIND){
                            if(!nat::place(id,feet,f.yaw,true,placed)&&log)log("ENEMY01 release slot=%d placement failed (kept)",i);
                        }else if(walk&&(corrected||std::fabs(wz-feet.z)>1e-3f)){
                            kja_vec3 p{feet.x,feet.y,wz};nat::place(id,p,f.yaw,false,placed);
                        }
                    }
                }
                // A scene must not begin with the NPC still lifted (Nihilus held by Dominion stayed above the cutscene's frame).
                // keep x / y / facing, feet back on the walkmesh when they are more than 0.3 m above it.
                if(alive && scene_release_preserves_transform && stillReleasing() && nat::creature(id)==c){
                    kja_vec3 feet=f.feet;float wz=0.f;
                    if(kja_cb::finite(feet)&&nat::walk_height(id,feet,wz)&&feet.z-wz>.3f){
                        kja_vec3 p{feet.x,feet.y,wz};nat::place(id,p,f.yaw,false,placed);
                        if(log)log("ENEMY01 scene release grounded id=%08x lift_m=%.2f",id,double(feet.z-wz));}
                }
                if(alive && stillReleasing() && nat::creature(id)==c)nat::hold_endround_timer(c,0); // ScriptEndRound runs next tick
            }
        }
        if(!stillReleasing())return;
        controller_transition(i,kja_combat_controller::after_release(reason==KJA_NPC_R_DEATH||
            reason==KJA_NPC_R_DESTROYED||reason==KJA_NPC_R_AREA||reason==KJA_NPC_R_LOAD),reason_name(reason));
        r.grant.state=owner.slot[i].state;r.grant.owner_epoch=owner.slot[i].owner_epoch;r.grant.release_reason=reason;
        if(log){if(kja_cb::finite(placed))log("ENEMY01 release slot=%d id=%08x reason=%s epoch=%u placed=(%.2f,%.2f,%.2f)",i,id,
                reason_name(reason),owner.slot[i].owner_epoch,double(placed.x),double(placed.y),double(placed.z));
            else log("ENEMY01 release slot=%d id=%08x reason=%s epoch=%u placed=none",i,id,reason_name(reason),owner.slot[i].owner_epoch);}
    }
    bool scene_release_preserves_transform=false;
    void release_all_scene_safe(uint32_t reason,DroidChurnDetail detail={},
                                DroidChurnSite site=DroidChurnSite::here(),const char* branch="scene"){
        if(scene_release_preserves_transform)return;
        struct Reset { bool& value; ~Reset(){value=false;} } reset{scene_release_preserves_transform};
        scene_release_preserves_transform=true;
        release_all(reason,detail,site,branch);
    }
    void release_all(uint32_t reason,DroidChurnDetail detail={},DroidChurnSite site=DroidChurnSite::here(),
                     const char* branch="release_all"){
        for(int i=0;i<int(KJA_NPC_SLOTS);++i)
            if(owning(owner.slot[i].state))release(i,reason,false,detail,site,branch);
    }
    // Enemies keep their live controller through a brief door / use interaction, as allies do.
    static inline bool keep_brief53=true,brief_told53=false;static inline unsigned kept_brief53=0;
    void release_enemies50(uint32_t reason,DroidChurnSite site=DroidChurnSite::here()){ // release_all_scene_safe for every non-ally slot
        if(scene_release_preserves_transform)return;
        struct Reset { bool& value; ~Reset(){value=false;} } reset{scene_release_preserves_transform};
        scene_release_preserves_transform=true;
        for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(owning(owner.slot[i].state)&&!kja_companion::ally(slot[i].grant))release(i,reason,false,{},site,"enemy_scene");
    }
    void fault_check(const char* where){
        if(!nat::faulted||faulted)return;
        faulted=true;if(log)log("ENEMY01 FAULT in %s (%s); ENEMY01 latched off, releasing every slot",where,nat::fault_site);
        release_all(KJA_NPC_R_FAULT);kja_endround_guard::restore();
        for(int i=0;i<int(KJA_NPC_SLOTS);++i)drop_handles(i);
    }
    bool summon50_slot(const SlotRt& r) const {
        return r.profile==summon50_profile&&kja_companion::ally(r.grant)&&
            !_stricmp(r.grant.npc_type,summon50_type);
    }
    bool ally_member(uint32_t id,const SlotRt& r) const {
        return summon50_slot(r)?kja_companion_native::summon_saber_ally(id,player):
            kja_companion_native::member(id);
    }
    const kja_enemy_cfg::Config& actor_config(uint32_t id,bool ally) const {
        return ally&&!kja_tame_native::member(id)?ally_cfg:cfg;
    }
    void publish_hostile_form(SlotRt& r,const kja_enemy_cfg::LevelMap& forms,unsigned raw) {
        if(!r.use_native_saber_form)return;
        auto& g=r.grant;
        const auto next=kja_npc_form::select(r.default_saber_style,forms,raw);
        if(log&&(raw!=r.native_saber_form||g.saber_style!=next.level||g.styles_known!=next.known))
            log("NPCFORM222 publish id=%08x gen=%u epoch=%u native_form=%u style=%u known=0x%x",
                g.object_id,g.generation,g.owner_epoch,raw,unsigned(next.level),unsigned(next.known));
        r.native_saber_form=raw;
        g.saber_style=next.level;
        g.styles_known=next.known;
    }
    // grant (design 5.1, 6.1, 7.3) ----
    bool probe_map(uint32_t id,uintptr_t& gob_out){
        gob_out=0;const uintptr_t c=nat::creature(id),cc=nat::client_creature(c),gob=nat::gob_of(cc);
        if(!gob||!gob_match||!gob_match(gob,nat::client_pos(cc)))return false;gob_out=gob;
        for(auto& p:probes)if(p.id==id&&p.gob==gob&&ms()<p.until)return p.ok;
        MapProbe* use=&probes[0];for(auto& p:probes)if(p.until<use->until)use=&p;
        use->id=id;use->gob=gob;use->ok=in.pose&&kja_npc_pose::map_supported(gob,probe);use->until=ms()+1000;
        return use->ok;
    }
    bool foundry_bendak(uint32_t id,uintptr_t c){
        if(!k1_campaign()||!kja_modb::campaign_session.bound||_stricmp(module,"kja_foundry")||
           !c||kja_dm01_k2::appearance_row(c)!=352)return false;
        char tag[32]{},model[33]{};kja_companion_native::tag(id,tag);
        return !_stricmp(tag,"br02_bendak")&&kja_dm01_k2::model_of(c,model)&&!_stricmp(model,"n_mandalorian");
    }
    kja_appear::Resolution appearance(uint32_t id,const kja_enemy_cfg::Profile& p,const kja_enemy_cfg::Config& policy,const char* selected_template=nullptr){
        const uintptr_t c=nat::creature(id),cc=nat::client_creature(c),g=nat::gob_of(cc);
        if(!g||!gob_match||!gob_match(g,nat::client_pos(cc)))return {};
        // Native-body DROID01 profiles intentionally keep K2 animation.
        // The final Calo fight carrier uses a stock Stormtrooper skeleton in the peer.
        // Keep the exception inside the hosted final-fight route, including owned pose rechecks.
        char hunterTag[32]{};
        const bool hunterCarrier=selected_template&&!_stricmp(selected_template,kja_k1boss::CaloCarrier)&&
            k1_campaign()&&kja_modb::campaign_session.bound;
        if(hunterCarrier)kja_companion_native::tag(id,hunterTag);
        const bool namedHunter=hunterCarrier&&
            (kja_k1boss::match(module,hunterTag,unsigned(kja_dm01_k2::appearance_row(c)))==kja_k1boss::Fight::calo_final||
             kja_k1boss::match(module,hunterTag,unsigned(kja_dm01_k2::appearance_row(c)))==kja_k1boss::Fight::calo_hangar);
        const bool bendakCarrier=selected_template&&!_stricmp(selected_template,"br02_bendak")&&foundry_bendak(id,c);
        const bool canonical=p.body_mode!=1&&(namedHunter||bendakCarrier||kja_appear::canonical_template(
            selected_template?selected_template:policy.archetype[p.arch_default]));
        auto r=kja_appear::resolve(c,g,canonical&&in.pose);
        if(!selected_template&&!p.appearance[0]&&!p.nclasses&&r.family.compare(0,6,"droid_")==0){
            const std::string wanted=(&policy==&ally_cfg)?r.ally:r.enemy;const char* type=wanted.c_str();
            if(!wanted.empty()&&wanted[0]=='@')for(int a=0;a<kja_enemy_cfg::A_COUNT;++a)
                if(wanted.substr(1)==kja_enemy_cfg::arch_name(a))type=policy.archetype[a];
            if(r.map&&kja_enemy_cfg::whitelisted(type)&&!kja_appear::canonical_template(type))r=kja_appear::resolve(c,g,false);
        }
        return r;
    }
    static inline bool k1ally50_takeover=true; // [kja] k1_party_takeover (default 1)
    // (patch_duel55_v003): [kja] duel55_jka_endround (1), duel55_broad (0)
    static inline bool duel55_jka_end=true,duel55_broad=false;static inline unsigned duel55_events=0;static inline uint64_t duel55_log_at=0;
    static inline unsigned k1ally51_lines=0; // (patch_v028): bounded log of K1 party members passing the K1 gate
    static bool k1_campaign(){
        return kja_modb::campaign_session.campaign==kja_modb::Campaign::k1;
    }
    uintptr_t k1_body(uintptr_t creature,uintptr_t known=0){
        const auto cc=nat::client_creature(creature),gob=nat::gob_of(cc);
        return gob&&(gob==known||(gob_match&&gob_match(gob,nat::client_pos(cc))))?gob:0;
    }
    bool k1_incoming(uint32_t id,uint32_t target){
        const int i=owner.find_owning(id);
        if(i<0||!peer_fresh)return false;
        const auto& r=slot[i];
        const bool active=owner.slot[i].state==KJA_NPC_OWNED&&r.active_echo&&r.have_transform;
        const bool presented=r.k1_presented_qpc&&now_qpc>=r.k1_presented_qpc
            &&now_qpc-r.k1_presented_qpc<=freq/2;
        if(!active||!presented)return false;
        nat::Facts f{};
        if(!nat::facts(id,f,false)||!f.valid||f.area!=area||f.hp<=0||f.scripted_queue
            ||f.dialog_owner!=DIALOG_NONE)return false;
        const auto body=k1_body(nat::creature(id),r.gob);
        return kja_k1newgame::incoming_allowed(kja_companion::ally(r.grant)||kja_companion_native::member(id),
            nat::is_enemy(id,target),body&&body==r.gob,active,presented);
    }
    kja_malak::Fight malak_scope(uint32_t id,const nat::Facts& f,bool ally,const char* tag) {
        if(!s.malak_ai||ally||f.area!=area||kja_modb::campaign_session.campaign!=kja_modb::Campaign::k1)
            return kja_malak::Fight::none;
        const unsigned appearance=unsigned(kja_dm01_k2::appearance_row(nat::creature(id)));
        const auto match=kja_malak::match(kja_modb::campaign_session,module,tag,appearance);
        if(match==kja_malak::Fight::none)return match;
        const auto actor=kja_vert_native::read(thread);
        return actor.valid&&actor.area==f.area?kja_malak::match(kja_modb::campaign_session,actor.module,tag,appearance)
                                           :kja_malak::Fight::none;
    }
    // Once per creature, when the fight starts: the original game's 307 HP pool, a defense the player can reach
    // (12 + the player's level), 400 Force points and a Sith Lord's powers. Everything written is the creature's own saved
    // data (base HP +0xE4, stats: natural armour +0xF9, Force points +0x12E/+0x130, known powers of the first class).
    // Returns true when something changed: the caller reads the creature again on the next frame.
    int malak_turn357=0;
    bool malak_fix357(uint32_t id){
        bool changed=false;int hp0=0,hp1=0,ac0=0,ac1=0,def0=0,learned=0,fp0=0;
        __try{
            const uintptr_t c=nat::creature(id);const uintptr_t st=c?nat::field<uintptr_t>(c,0x1198):0;
            if(!c||!st)return false;
            const uintptr_t vt=nat::field<uintptr_t>(c,0);
            if(nat::field<uintptr_t>(vt,0x98)!=0x57e8c0||nat::field<uintptr_t>(vt,0x9c)!=0x5413c0)return false;
            hp0=kja_cb_native::hp(c,true);hp1=hp0;ac0=nat::field<uint8_t>(st,0xf9);ac1=ac0;fp0=nat::field<int16_t>(st,0x12e);
            if(hp0>0&&hp0<250){
                const int cur=nat::field<int>(c,0xe0);
                nat::field<int>(c,0xe4)+=307-hp0;hp1=kja_cb_native::hp(c,true);
                reinterpret_cast<void(__thiscall*)(uintptr_t,int)>(0x54a610)(c,cur>=hp0?hp1:(cur*hp1/hp0>1?cur*hp1/hp0:1));
                def0=nat::defense_vs(id,player);
                const int want=12+int(nat::level_of(player)),over=def0-want;
                if(over>0&&ac0>0){ac1=over>=ac0?0:ac0-over;nat::field<uint8_t>(st,0xf9)=uint8_t(ac1);}
                changed=true;
            }
            if(fp0<400){nat::field<int16_t>(st,0x12e)=400;nat::field<int16_t>(st,0x130)=400;changed=true;}
            if(nat::field<uint8_t>(st,0x8d)>=1)for(uint32_t sp:kja_malak::Powers357)
                if(!reinterpret_cast<int(__thiscall*)(uintptr_t,uint32_t,uint32_t)>(0x6a41c0)(st+0x90,0,sp)){
                    reinterpret_cast<void(__thiscall*)(uintptr_t,uint32_t)>(0x83ea60)(st+0x90,sp);++learned;changed=true;}
        }__except(EXCEPTION_EXECUTE_HANDLER){if(log)log("MALAK357 fault id=%08x",id);return false;}
        if(changed&&log)log("MALAK357 fix id=%08x hp_max=%d->%d natural_armour=%d->%d defense=%d->%d fp_base=%d->400 powers_added=%d",
            id,hp0,hp1,ac0,ac1,def0,def0?nat::defense_vs(id,player):0,fp0,learned);
        return changed;
    }
    kja_k1boss::Fight k1boss_scope(uint32_t id,const nat::Facts& f,bool ally,const char* tag) {
        using kja_k1boss::Fight;
        if(ally||f.area!=area||!kja_modb::campaign_session.bound||!k1_campaign())return Fight::none;
        const auto appearance=unsigned(kja_dm01_k2::appearance_row(nat::creature(id)));
        const auto match=kja_k1boss::match(module,tag,appearance);
        if(match==Fight::none)return match;
        if(kja_k1boss::foundry_calo(module,tag,appearance)&&!boba162Equipped(id,area))return Fight::none;
        const auto actor=kja_vert_native::read(thread);
        return actor.valid&&actor.area==f.area?kja_k1boss::match(actor.module,tag,appearance):Fight::none;
    }
    // Min1HP set = a scripted fight that ends at 1 HP. Read only, same field and containment as k1boss_killable.
    static bool duel55_min1(uintptr_t creature) {
        __try { return creature&&nat::field<uint32_t>(creature,0x22c)!=0; }
        __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
    static bool duel55_ring(const char* m){return m&&(!_stricmp(m,"tar_m02ae")||!_stricmp(m,"korr_m35aa"));}
    static bool k1boss_killable(uintptr_t creature,bool scripted_end=false) {
        // Same Steam/Aspyr fields as DISM04. Read only, with native fault containment.
        __try {
            return creature&&nat::field<uint32_t>(creature,0xfc)==0
                &&(scripted_end||nat::field<uint32_t>(creature,0x22c)==0);
        }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
    void grant(int i,uint32_t id,uint32_t generation,int profile,bool transform_only,float distance,bool ally=false,bool loadout_reoffer=false){
        if(!enabled)return;
        nat::Facts f{};if(!nat::facts(id,f,true))return;
        if(f.scripted_queue)return; // recheck immediately before any ownership/queue mutation
        const bool saberCandidate50=ally&&profile==summon50_profile&&!kja_tame_native::member(id);
        // K1ALLY50 offered the K1 party "as in KOTOR II" but this gate still refused
        // every party member (enemy_allowed(party) is false), so JA never owned one and the native follow lagged / stalled.
        const bool k1party51=k1ally50_takeover&&!saberCandidate50&&(ally||kja_companion_native::member(id));
        if(k1_campaign()&&(f.hp<=0||f.area!=area||f.dialog_owner!=DIALOG_NONE||
           ((saberCandidate50||k1party51)?!k1_body(nat::creature(id)):
            !kja_k1newgame::enemy_allowed(ally||kja_companion_native::member(id),
                nat::is_enemy(id,player),k1_body(nat::creature(id))!=0)))){
            testfix12l_candidate(id,"candidate:k1_ownership_recheck");return;
        }
        if(k1party51&&k1_campaign()&&log&&k1ally51_lines<64){
            ++k1ally51_lines;
            log("K1ALLY51 party admit id=%08x gen=%u dist=%.1f profile=%d",id,generation,double(distance),profile);
        }
        kja_loadout load{};if(!nat::loadout(id,load))return;
        const auto& policy=actor_config(id,ally);kja_enemy_cfg::Profile p=policy.profiles[profile];
        const bool summon50=(&policy==&ally_cfg)&&profile==summon50_profile;
        if(summon50&&(!summon50_loadout(load)||!kja_companion_native::summon_saber_ally(id,player)))return;
        const auto row02=unsigned(kja_dm01_k2::appearance_row(nat::creature(id)));
        const auto kind07=kja_eai06::kind(row02);
        char machineLabel07[128]{};kja_droid_native::appearance_label(nat::creature(id),machineLabel07);
        const auto* legacyD13=kja_d13_bridge::enabled?kja_d13::select(row02,machineLabel07):nullptr;
        char model02[33]{};
        const kja_d13::Profile* checked02=nullptr;
        if(kja_d13_bridge::droid02_enabled&&!ally&&p.ranged){
            kja_dm01_k2::model_of(nat::creature(id),model02);
            checked02=kja_d13_bridge::candidate(row02,machineLabel07,model02);
        }
        const bool machine07=!ally&&kja_eai06::cfg.enabled&&kja_eai06::cfg.enemyai07.enabled&&p.ranged&&
            (kind07==kja_eai06::Droid||kind07==kja_eai06::Floating||kind07==kja_eai06::Turret||kja_e07::hk_body(machineLabel07)||legacyD13||checked02);
        if(machine07){p.native_items=true;p.regular_jumps=false;p.kicks=false;}
        char actor_tag[32]{};
        if(!ally&&k1_campaign())kja_companion_native::tag(id,actor_tag);
        const auto malak=malak_scope(id,f,ally,actor_tag);
        const bool malak_duel=malak!=kja_malak::Fight::none;
        if(malak_duel){
            if(kja_malak::native_hp_window(malak,f.hp,f.max_hp)||!f.commandable
                ||f.dialog_owner!=DIALOG_NONE||(!nat::is_enemy(id,player)&&!nat::is_enemy(player,id))
                ||p.ranged||p.melee||(load.right.weapon_class!=KJA_W_SABER&&load.right.weapon_class!=KJA_W_SHORT)
                ||load.left.weapon_class!=KJA_W_NONE)return;
            kja_malak::tune(p);
        }
        const auto boss=k1boss_scope(id,f,ally,actor_tag);
        const bool boss_fight=boss!=kja_k1boss::Fight::none;
        const bool bandon=boss==kja_k1boss::Fight::bandon;
        if(boss_fight){
            // The hangar scene keeps both bosses at 1 HP and ends the fight itself (surrender, explosion).
            if(!f.commandable||!nat::is_enemy(id,player)
               ||!kja_k1boss::hands(boss,load)||!k1boss_killable(nat::creature(id),boss==kja_k1boss::Fight::calo_hangar)
               ||p.melee||p.ranged==bandon)return;
            kja_k1boss::tune(boss,p);
        }
        // Exact enrolled test Sion, own body/WOOKIEE01 bind retained.
        const bool sion13q=kja_sion13q::saber(id)&&!ally&&
            (load.right.weapon_class==KJA_W_SABER||load.right.weapon_class==KJA_W_SHORT)&&load.left.weapon_class==KJA_W_NONE;
        if(sion13q){p.kicks=true;p.force_auto=true;p.default_style=SS_DESANN;
            p.force_allow|=(1u<<FP_SPEED)|(1u<<FP_DRAIN)|(1u<<FP_GRIP);}
        if(p.solid_blades&&kja_enemy03::melee_class(load.right.weapon_class))p.melee=true;
        kja_enemy_cfg::NpcFacts nf{};nf.ncls=nat::classes(id,nf.cls,8);nf.level=f.level;nf.player_level=uint32_t(nat::level_of(player));
        uint16_t wanted[96]{};int nw=0;
        auto want=[&](const kja_enemy_cfg::LevelMap& m){for(int k=0;k<m.n&&nw<37;++k)wanted[nw++]=uint16_t(m.key[k]);};
        want(cfg.def_feats);want(cfg.off_feats);wanted[nw++]=101;wanted[nw++]=102;wanted[nw++]=103;
        if(p.melee){for(int k=0;k<p.nflurry;++k)wanted[nw++]=p.flurry_feats[k];
            for(int k=0;k<p.npower;++k)wanted[nw++]=p.power_feats[k];
            if(!nat::melee_damage_flags(load.right,nf.damage_flags))return;}
        if(unarmed13r&&!ally&&p.melee&&kja_enemy03::empty(load.right)&&kja_enemy03::empty(load.left))
            for(uint16_t feat:kja_unarmed13r::Feats)if(nw<96)wanted[nw++]=feat;
        nf.nfeats=nat::feats(id,wanted,nw,nf.feats,96);
        for(int k=0;k<nf.nfeats;++k)if(nf.feats[k]>=101&&nf.feats[k]<=103&&uint8_t(nf.feats[k]-100)>nf.vert_rank)nf.vert_rank=uint8_t(nf.feats[k]-100);
        known_levels([&](uint32_t sp){return nat::knows_spell(id,sp);},nf.known_level);
        for(int g=0;g<p.ngest;++g)nf.known_gesture[g]=nat::knows_spell(id,p.gestures[g].spell);
        kja_enemy_cfg::Plan plan=kja_enemy_cfg::plan(policy,p,nf,s.force,ally);
        if(summon50){
            strcpy_s(plan.npc_type,summon50_type);
            plan.boss=false;
            plan.style=nf.player_level>=15?SS_STRONG:nf.player_level>=9?SS_MEDIUM:SS_FAST;
            plan.styles_known=uint8_t(1u<<plan.style);
        }
        if(!ally&&kja_eai06::cfg.enabled&&kja_eai06::pair(load.right.weapon_class,load.left.weapon_class)&&
           !kja_enemy_cfg::profile_matches(p,load.right.weapon_class,load.left.weapon_class,nullptr)&&
           kja_one_hand_blade(load.right.weapon_class)&&kja_one_hand_blade(load.left.weapon_class)){
            plan.style=kja_npc_core::SS_DUAL;plan.styles_known=uint8_t(1u<<kja_npc_core::SS_DUAL);
        } // Both items remain native; single-weapon profile values are unchanged
        if(sion13q){plan.style=SS_DESANN;plan.styles_known=uint8_t(1u<<SS_DESANN);plan.kicks=true;}
        if(malak_duel)kja_malak::apply(plan);
        if(boss_fight)kja_k1boss::apply(boss,plan);
        const bool brain=(!ally||kja_tame_native::member(id))&&kja_eai05_k2::rt.is_brain(profile); // Hidden generic JA body (never assassin_droid)
        if(brain)strcpy_s(plan.npc_type,kja_eai05_k2::rt.cfg.npc_type);
        if(!brain&&!ally&&!malak_duel&&!boss_fight)kja_console_spawn::apply(id,generation,f.area,nat::creature(id),plan.npc_type,sizeof(plan.npc_type)); // Only our identity-bound spawn
        if(!ally&&!brain&&p.ranged&&load.right.weapon_class==KJA_W_PISTOL&&load.left.weapon_class==KJA_W_PISTOL&&
            foundry_bendak(id,nat::creature(id))&&boba162Equipped(id,f.area))
            strcpy_s(plan.npc_type,"br02_bendak");
        kja_appear::Resolution appearance_result;
        if(kja_appear::active()){
            appearance_result=appearance(id,p,policy);if(!appearance_result.ok()){kja_appear::diagnostic(appearance_result);return;}
            transform_only=appearance_result.tier==kja_appear::Tier::transform;
            // Only an unqualified generic profile receives a droid family default.
            // Class/weapon-selected companion and DROID01 LABEL profiles retain their plan.
            if(!summon50&&!p.appearance[0]&&!p.nclasses&&appearance_result.family.compare(0,6,"droid_")==0){
                const std::string wanted=ally?appearance_result.ally:appearance_result.enemy;
                const char* type=wanted.c_str();
                if(!wanted.empty()&&wanted[0]=='@')for(int a=0;a<kja_enemy_cfg::A_COUNT;++a)
                    if(wanted.substr(1)==kja_enemy_cfg::arch_name(a))type=policy.archetype[a];
                if(kja_enemy_cfg::whitelisted(type))strcpy_s(plan.npc_type,type);
            }
            appearance_result=appearance(id,p,policy,plan.npc_type);
            if(!appearance_result.ok()){kja_appear::diagnostic(appearance_result);return;}
            transform_only=appearance_result.tier==kja_appear::Tier::transform;
        }
        if(malak_duel&&(!kja_appear::active()||appearance_result.tier!=kja_appear::Tier::exact
            ||appearance_result.model!="n_darthmalak"||brain))return;
        if(boss_fight&&(!kja_appear::active()||appearance_result.tier!=kja_appear::Tier::exact
           ||appearance_result.model!=(bandon?"n_darthband":"n_calonord")||brain)){
            if(!bandon)testfix12l_candidate(id,"HUNTERNATIVE146:calo_final_pose_or_model");
            return;
        }
        if(p.ranged&&(!kja_blaster_native::enabled||kja_blaster_native::faulted))return;
        // A ranged profile on an empty right hand exists only for an ENEMYAI05 left-armed droid (legacy
        // select_profile never returns one); its blaster family comes from the left item, as the JA shot (hand=1) does.
        const auto& armed=load.right.weapon_class==KJA_W_NONE?load.left:load.right;
        const auto ranged_profile=p.ranged?kja_blaster_native::profile(armed):kja_blaster::Profile{};
        const bool deflectable=p.ranged&&kja_blaster_native::source_deflectable(armed);
        const auto* enrolled02=machine07&&!plan.boss&&deflectable?checked02:nullptr;
        const auto* d13=machine07?(enrolled02?enrolled02:legacyD13):nullptr;
        const auto* profile02=enrolled02?kja_droid02::find(enrolled02->code):nullptr;
        const int difficulty02=kja_mdcomp13s1::difficulty&&kja_mdcomp13s1::difficulty_raw>=0
            ?kja_mdcomp13s1::difficulty_raw:1;
        const unsigned tier13=profile02?kja_droid02::tier(*profile02,difficulty02,nf.player_level)
            :kja_d13::tier(plan.accuracy);
        if(p.ranged&&kja_blaster_native::faulted)return; // never suppress a source whose native policy read failed
        const uint32_t pre_lesson_force_mask=plan.force_mask;
        if(!ally&&k1_campaign()&&_stricmp(module,"danm13")==0&&
            _stricmp(actor_tag,"hy_huyang_dan")==0&&kja_hy7input::active_tutor_for_grant(id,player,area)){
            plan.lev=0;
            plan.force_level[FP_LEVITATION]=0;
            plan.force_mask&=~(1u<<FP_LEVITATION);
        }
        // Row 317 requires a paid cast and an acknowledged native attack fence.
        // An ordinary NPC profile can select a Reborn name without supplying either.
        if (_strnicmp(plan.npc_type, "reborn_aj271", sizeof("reborn_aj271")) == 0) return;
        if(loadout_reoffer&&dominion_lease_offer(id,generation,f)==LoadoutOffer::ordinary)return;
        if(nat::faulted||!owner.grant(i,id,generation,ms(),loadout_reoffer))return;
        if(loadout_reoffer)dominion_lease_offered(id,generation,owner.slot[i].owner_epoch);
        SlotRt& r=slot[i];r.clear();if(++r.loadout_rev==0)r.loadout_rev=1;
        r.profile=profile;r.transform_only=transform_only;r.distance=distance;r.malak_fight=malak;
        if(kja_appear::active()){r.appear_stamp=appearance_result.stamp;kja_appear::diagnostic(appearance_result);}
        kja_droid_native::appearance_label(nat::creature(id),r.appearance_label);
        kja_npc_grant& g=r.grant;g={};owner.publish(i,g);
        memcpy(g.npc_type,plan.npc_type,KJA_NPC_TYPE_LEN);g.loadout_revision=r.loadout_rev;
        if(!kja_actor_equipment::publish_slot(g,load,player)){release_loadout(i,"publish_equipment",0);return;}
        r.loadout_rev=g.loadout_revision;
        g.rank=plan.rank;g.saber_style=plan.style;g.styles_known=plan.styles_known;g.aggression=plan.stats[0];
        if(sion13q&&log)log("SIONBOSS13Q saber_grant id=%08x style=%u known=0x%x kicks=%d force=0x%x route=JA_saber_to_exact_Sion_map K2_rolls=1 form_overlay=idle_only",id,g.saber_style,g.styles_known,int(plan.kicks),plan.force_mask);
        g.evasion=plan.stats[1];g.intelligence=plan.stats[2];g.reactions=plan.stats[3];g.move=plan.stats[4];
        memcpy(g.force_level,plan.force_level,KJA_NPC_FORCE_POWERS);g.force_mask=plan.force_mask;
        g.hp=f.hp;g.max_hp=f.max_hp;g.fp=f.fp;g.max_fp=f.max_fp;g.k2_level=f.level;g.k2_defense=uint32_t(nat::defense_vs(id,player));
        // A stationary ranged non-humanoid (turret) keeps the ENEMY02 path but never strafes or relocates.
        // Every ENEMYAI05-selected ranged grant also carries its ranged brain in the extension word (profile_id).
        bool stationary=false;unsigned ranged5=kja_eai05::RB_NONE;
        if(!ally&&p.ranged&&kja_eai05_k2::rt.enabled){char tag5[32]{};kja_companion_native::tag(id,tag5);
            const auto d5=kja_eai05_k2::rt.decide(id,r.appearance_label,tag5,load,combat_context,cfg,profile,f.feet.x,f.feet.y,f.feet.z,0,true);
            if(d5.kind==kja_eai05_cfg::D_RANGED)ranged5=d5.ranged;
            stationary=d5.kind==kja_eai05_cfg::D_RANGED&&d5.pick.stationary;if(stationary){p.strafe_ms=0;plan.cover=0;p.regular_jumps=false;}}
        // [kja] lethality_cooldown_pct / lethality_burst_add shorten the burst cooldown and lengthen the burst of HOSTILE
        // tactics grants; allies and flags 0 unchanged.
        uint32_t eai04=stationary?0u:kja_lethality::fire_flags(kja_enemyai04::apply(ally,p,plan.cover),kja_lethality::cfg,ally); // Tactics overrides before the ENEMY02 pack
        // [kja] lethality_aim_floor raises the JA aim (stats.aim) of HOSTILE ranged grants; allies keep the profile.
        if(d13&&!stationary)eai04=kja_d13_bridge::tactics(*d13,tier13,p,plan); // overrides only opted-in legal ranged machine grants
        if(p.ranged)kja_enemy02::pack(g,kja_lethality::aim(plan.accuracy,kja_lethality::cfg,ally),plan.cover,p.regular_jumps,
            ranged_profile,deflectable,
            p.tactics_ms,p.strafe_ms,p.cover_radius_cm);
        if(p.ranged&&!ally)nm_grant(g,nf,r.appearance_label);
        if(p.melee)kja_enemy03::pack(g,plan.technique,plan.cadence,plan.delay,nf.damage_flags);
        g.feet=f.feet;g.yaw=f.yaw;g.hp_drop_source=NONE;g.profile_id=uint32_t(profile);
        g.flags=(transform_only?KJA_NPC_G_TRANSFORM_ONLY:KJA_NPC_G_POSE_MAP)|(s.force&&plan.force_mask?KJA_NPC_G_FORCE:0)
            |(plan.kicks?KJA_NPC_G_KICKS:0)|(plan.boss?KJA_NPC_G_BOSS:0)|eai04|(stationary?kja_eai05::Stationary:0u); // ENEMYAI04 bits (hostile ranged only)
        // Only an existing Force-capable blade actor with its own acquired K2 power may request a throw.
        if(kja_throw::original&&s.force&&pre_lesson_force_mask&&kja_blade_class(g.right.weapon_class)
            &&g.right.weapon_class!=KJA_W_MELEE&&g.right.weapon_class!=KJA_W_MELEE_STAFF){
            const bool adv=nat::knows_spell(id,4u),basic=nat::knows_spell(id,49u);
            if(adv||basic){g.force_level[FP_SABERTHROW]=adv?3:1;g.force_mask|=1u<<FP_SABERTHROW;g.flags|=KJA_NPC_G_FORCE;}}
        if(brain){char tag5[32]{};kja_companion_native::tag(id,tag5); // Brain pack (reserved[0..3] + flags 8-23 + ext word), npc_type
            kja_eai05_k2::rt.grant(i,id,g,r.appearance_label,tag5,load,combat_context,cfg,player,uint32_t(nat::level_of(player)),f);}
        else if(ranged5!=kja_eai05::RB_NONE)kja_eai05_k2::rt.ranged_grant(i,id,g,unsigned(profile),ranged5);
        else kja_eai05_k2::rt.release(i);
        if(!ally){const auto v=kja_dm01_k2::rt.tag(i,g,id,r.appearance_label,load,player,brain?"brain":p.ranged?"ranged":p.melee?"melee":"other",
            brain?int(kja_eai05_k2::rt.slot[i].params.brain):-1);if(brain)kja_eai05_k2::rt.slot[i].cap=v;} // Capability bits + grant line
        // UNARMED13R never admits an otherwise refused actor: this runs after the existing grant/body/plot checks.
        if(unarmed13r&&!ally&&!brain&&!transform_only&&kind07==kja_eai06::Humanoid&&kja_enemy03::valid(g)
            &&kja_enemy03::empty(g.right)&&kja_enemy03::empty(g.left)){
            kja_eai05_cfg::Facts body13r{};strncpy_s(body13r.label,r.appearance_label,_TRUNCATE);
            if(!kja_eai05_cfg::nonhumanoid(kja_eai05_k2::rt.cfg,body13r)){
                char tag13r[32]{};kja_companion_native::tag(id,tag13r);
                kja_unarmed13r::Facts facts13r{nf.feats,nf.nfeats,nf.cls,nf.ncls,tag13r,f.level};
                const bool ordinary = tag13r[0] && !(g.flags & KJA_NPC_G_BOSS) &&
                    !kja_e07::hk_body(machineLabel07) && !boba162Equipped(id,f.area) &&
                    !kja_calo_host::martial294Reserved(module,tag13r,row02,g.npc_type);
                const auto& rule13r = ordinary ? kja_unarmed13r::trainedRule294(facts13r) :
                    kja_unarmed13r::select(facts13r);
                kja_unarmed13r::stamp(g,rule13r.tier);
                if (ordinary) g.profile_id = (g.profile_id & ~kja_unarmed13r::MarkerMask) | kja_unarmed13r::Trained294;
                if(rule13r.tier)g.flags|=KJA_NPC_G_KICKS;else g.flags&=~KJA_NPC_G_KICKS;
                if(log)log("UNARMED13R grant id=%08x tier=%u reason=%s tag=%s npc=%s K2_rolls=1",id,rule13r.tier,rule13r.reason,tag13r,g.npc_type);
            }
        }
        if(!ally&&brain&&kja_e09_k2::cfg.enabled&&kja_e09_k2::cfg.flyers){
            char model09[33]{},tag09[32]{};kja_dm01_k2::model_of(nat::creature(id),model09);_strlwr_s(model09);kja_companion_native::tag(id,tag09);
            const auto* flyer09=kja_e09::flyer_match(kja_e09_k2::cfg,module,unsigned(kja_dm01_k2::appearance_row(nat::creature(id))),model09,tag09);
            if(!flyer09)flyer09=kja_consolefix3_bind::match(kja_e09_k2::cfg.flyer_rows,id,area,nat::creature(id),true,unsigned(kja_dm01_k2::appearance_row(nat::creature(id))),model09,tag09);
            if(flyer09){
                auto x09=kja_eai05::ext_unpack(g.profile_id);x09.profile=kja_e09::FlyerProfile;g.profile_id=kja_eai05::ext_pack(x09);
                if(log)log("ENEMYAI09 flyer id=%08x model=%s template=%s clip=g0a1,g0a2,m0a1,m0a2 hit=0.50 leash_m=12 floor=existing_trace home=first_grant",id,model09,flyer09->templ.c_str());
            }
        }
        const auto* route09=!ally&&brain&&kja_companion_move::original?native09_row(nat::creature(id)):nullptr;
        if(route09&&kja_eai05::brain(g)==kja_eai05::B_STANDOFF){
            g.reserved[1]=kja_e09::NativeWord;g.force_mask=0;g.flags&=~KJA_NPC_G_KICKS;
            p.native_items=true;
            if(log)log("ENEMYAI09 native_round id=%08x model=%s template=%s template_source=census_identity slot=%d epoch=%u candidate=1 certified=0 attack_seeded=0",id,route09->model.c_str(),route09->templ.c_str(),i,g.owner_epoch);
        }
        if(machine07){
            auto x07=kja_eai05::ext_unpack(g.profile_id);if(!kja_eai05::ext_tagged(g.profile_id))x07.profile=unsigned(profile)&255u;
            if(x07.ranged==kja_eai05::RB_NONE)x07.ranged=kind07==kja_eai06::Turret?kja_eai05::RB_TURRET:
                kind07==kja_eai06::Floating?kja_eai05::RB_HOVER:kja_eai05::RB_GUNNER;
            x07.guard=true;g.profile_id=kja_eai05::ext_pack(x07);g.flags&=~KJA_NPC_G_KICKS;
            if(droidfx50_enabled&&!route09&&!stationary&&kind07!=kja_eai06::Turret&&!(g.flags&KJA_NPC_G_BOSS)){
                char model50[33]{};kja_dm01_k2::model_of(nat::creature(id),model50);
                const auto family=droidfx50_family(r.appearance_label,model50);
                g.reserved[0]|=family<<12;
                if(family&&log)log("DROIDFX50 grant id=%08x epoch=%u label=%s model=%s family=%u rolls=kotor",
                    id,g.owner_epoch,r.appearance_label,model50,family);
            }
            if(kind07==kja_eai06::Turret){g.flags=(g.flags&~kja_eai05::TacticsBit)|kja_eai05::Stationary;}
            if(log)log("ENEMYAI07 droid grant slot=%d id=%08x appearance=%u profile=%s ranged=%s native_items=1 melee=0 rolls=0 light_flinch=0",
                i,id,unsigned(kja_dm01_k2::appearance_row(nat::creature(id))),p.name,kja_eai05::ranged_name(x07.ranged));
        }
        if(d13&&!stationary){kja_d13_bridge::grant(g,*d13,tier13);
            if(profile02&&kja_enemy02::valid(g)&&!(g.flags&KJA_NPC_G_BOSS)){
                g.reserved[2]=kja_d13::droid02_stamp(g.reserved[2]);
                if(log&&kja_d13::droid02(g.reserved[2]))
                    log("DROIDAI02 grant id=%08x epoch=%u module=%s row=%u model=%s profile=%s tier=%u difficulty=%d party_level=%u rolls=kotor",
                        id,g.owner_epoch,module,row02,model02,profile02->name,tier13,difficulty02,nf.player_level);
            }
            const bool tagged=kja_d13_bridge::hk50ai_enabled && p.ranged && !ally &&
                kja_d13::same(r.appearance_label,"Droid_NPC_hk50") &&
                kja_dm01_k2::model_of(nat::creature(id),model02) && kja_d13::same(model02,"p_hk47") &&
                scene_actor_allowed02(id,f) && !kja_companion_native::member(id) && !kja_tame_native::member(id) &&
                nat::is_enemy(id,player);
            if ((!transform_only || tagged) && kja_enemy02::valid(g)) {
                auto stage=kja_d13_bridge::hk_stage(module);
                g.reserved[2]=tagged?kja_hkai01::stamp(g.reserved[2],unsigned(kja_d13::HkStage::veteran)):
                    kja_d13::hk_stamp(g.reserved[2],stage);
                const auto hkStage=kja_d13::hk_stage(g.reserved[2]);
                if(hkStage!=kja_d13::HkStage::none&&log)
                    log("HK50AI01 grant id=%08x stage=%u module=%s epoch=%u",id,unsigned(hkStage),module,g.owner_epoch);
            }
            if(log)log("DROIDAI13S npc=%08x profile=%s tier=%u reason=k2_level_class_plan row=%u level=%u aim_plan=%u right=%u left=%u rolls=k2 saves=k2 devices=ENEMYAI08",
                id,d13->name,tier13,unsigned(kja_dm01_k2::appearance_row(nat::creature(id))),f.level,unsigned(plan.accuracy),load.right.weapon_class,load.left.weapon_class);}
        r.droidlive53_family=droidlive53_family(r);
        if(kja_eai06::cfg.enabled&&kja_eai06::cfg.enemyai07.enabled&&handover07[i].area==area&&handover07[i].old!=NONE){
            if(log)log("ENEMYAI07 slot handover slot=%d old=%08x new=%08x requested=%08x reason=%s stage=grant",i,
                handover07[i].old,id,handover07[i].requested,handover07[i].reason);
            handover07[i]=Handover07{};
        }
        if(stationary&&log)log("ENEMYAI05 stationary id=%08x label=%s profile=%s (turret: no strafe/legs)",id,r.appearance_label,p.name);
        if(ally){
            // JA followDist = per-member slot radius (300/400 cm), not the ~166/170 cm
            // formation length that sat inside JKA's 65-u Evade ring (circling). formation_cm is kept for the log only.
            // Party index + mirror nibble, published in npc.k2.reserved[3] (post_combat).
            const uint32_t formation=kja_companion_native::formation_cm(id);
            r.slot_cm=kja_tame_native::member(id)?400u:kja_companion_native::follow_slot_cm(id,s.follow_step_cm,s.follow_min_cm)&0xffffu;
            r.party_bits=uint8_t(kja_follow::party_bits(kja_companion_native::party_index(id),kja_companion_native::mirrored()));
            // Brain flags 16..23 contain run speed, not companion formation spacing.
            const bool beast_body=ride02BeastBody(g);
            g.flags|=kja_companion::Ally|(beast_body?0u:(r.slot_cm<<16));
            // Current K2 form, not template style. Staff retains its stock stance.
            if(g.right.weapon_class==KJA_W_STAFF)g.saber_style=uint8_t(SS_STAFF);
            // K2 forms need a lightsaber (005763e0); melee/unarmed/ranged keep plan.style.
            else if(g.right.weapon_class==KJA_W_SABER||g.right.weapon_class==KJA_W_SHORT)
                for(int z=0;z<p.form_styles.n;++z)if(p.form_styles.key[z]==f.form)g.saber_style=p.form_styles.val[z];
            g.styles_known=uint8_t(1u<<g.saber_style);
            char tag[32]{};kja_companion_native::tag(id,tag);
            if(log)log("COMP01 grant ally id=%08x tag=%s profile=%s slot=%d formation_cm=%u slot_cm=%u party=%u mirror=%d",id,tag,p.name,i,
                formation,r.slot_cm,unsigned(r.party_bits&kja_follow::PARTY_INDEX_MASK),int((r.party_bits&kja_follow::PARTY_MIRROR)!=0));comp55_source(id,tag,profile,p.name);}
        r.use_native_saber_form=!ally&&!brain&&!transform_only&&!sion13q&&!malak_duel&&!boss_fight
            &&p.form_styles.n>0&&kja_npc_form::single(g);
        r.default_saber_style={g.saber_style,g.styles_known};
        publish_hostile_form(r,p.form_styles,f.form);
        if(summon50&&log)log("SABERSUMMON50 offer id=%08x gen=%u epoch=%u slot=%d npc=%s style=%u leader_level=%u",
            id,g.generation,g.owner_epoch,i,g.npc_type,g.saber_style,nf.player_level);
        r.native_last_feet=f.feet;r.feet=f.feet;r.yaw=f.yaw;r.hp.update(f.hp,0,f.last_damager);r.t62_pin=kind07==kja_eai06::Turret;r.t62_feet=f.feet; /* Kind Turret keeps its grant feet, JA gives yaw only */
        // This is an offer. Native actions run until the exact JA actor replies ACTIVE.
        const uintptr_t c=nat::creature(id);
        r.identity02=c;
        if(!kja_e09::native_round(g))
            controller_transition(i,kja_combat_controller::State::handoff,"grant_validated");
        sample_slot(i,c);r.refresh_ms=ms();
        if(boss_fight&&log)log("K1BOSS01 grant module=%s id=%08x gen=%u epoch=%u type=%s hp=%d/%d",
            module,id,generation,g.owner_epoch,g.npc_type,g.hp,g.max_hp);
        if(malak_duel&&log)log("MALAKAI01 grant module=%s id=%08x gen=%u epoch=%u type=%s hp=%d/%d force=0x%x",
            module,id,generation,g.owner_epoch,g.npc_type,f.hp,f.max_hp,g.force_mask);
        if(p.melee&&log)log("ENEMY03 grant id=%08x profile=%s npc=%s class=%u damage=0x%x style=%u technique=%u cadence=%u delay=%u force=0x%x bolt_deflect=0",
            id,p.name,g.npc_type,g.right.weapon_class,nf.damage_flags,g.saber_style,plan.technique,plan.cadence,plan.delay,g.force_mask); // Was a literal force=0
        if(p.body_mode&&log)log("DROID01 body id=%08x label=%s profile=%s mode=%s",id,r.appearance_label,p.name,transform_only?"transform_only":"pose_map");
        if(p.ranged&&log)log("ENEMY02 grant id=%08x profile=%s npc=%s simulation=%u accuracy=%u aggression=%u cover=%u regular_jump=%d force=0",
            id,p.name,g.npc_type,kja_enemy02::profile(g).simulation,kja_enemy02::accuracy(g),g.aggression,plan.cover,int(p.regular_jumps)); // Packed value
        if(eai04&&log){char d[200];kja_enemyai04::describe(d,sizeof d,eai04,p,plan.cover);log("ENEMYAI04 grant id=%08x profile=%s %s",id,p.name,d);}
        if(log)log("NPCLEASE141 grant host=%u session=%08x area=%08x slot=%d id=%08x gen=%u epoch=%u brain=%u",
            seat_host02,seat_session02,area,i,id,g.generation,g.owner_epoch,kja_eai05::brain(g));
        if(log)log("ENEMY01 grant slot=%d id=%08x epoch=%u archetype=%s npc_type=%s rank=%s npc_def=%u npc_off=%u lev=%u "
            "k2_def=%u k2_off=%u player_def=%u player_off=%u spskill=%u force=0x%x kicks=%d map=%s dist=%.1f level=%u hp=%d/%d",
            i,id,g.owner_epoch,kja_enemy_cfg::arch_name(plan.arch),plan.npc_type,
            kja_enemy_cfg::rank_name(plan.rank),plan.def,plan.off,plan.lev,plan.k2_def,
            plan.k2_off,player_def,player_off,cfg.spskill,g.force_mask,int(plan.kicks),transform_only?"transform_only":"tier_b",
            double(distance),f.level,f.hp,f.max_hp);
    }
    #include "enemy_devices_runtime_ENEMYAI08_v001.inl"
    #include "hk47tactic181_host_v001.inl"
    #include "mdbh13s1_runtime_MDBH13S1_v002.inl"
    // per frame, before CB01 ----
    void tick(const FrameIn& frame_in,const kja_cb_k2& cb){
        if(GetCurrentThreadId()!=thread)return; // STUN01 player publication is independent of NPC takeover
        in=frame_in;combat_context=cb;++frame;stamp();
        npcr_world(cb.area_id,cb.player_id,in.equip_visit,in.loading);
        if (!hk47tactic_scope() || cb.area_id!=area || cb.player_id!=player ||
            cb.host_epoch!=hk47tactic.actor.host) { hk47tactic_stop(); hk47tactic={}; }
        kja_mdbh13s1::player=cb.player_id; // Concussion safety also with NPC takeover off
        // Retire test-module authority BEFORE any native-round poll or grant on a load/scope change.
        if(in.loading||cb.area_id!=area||cb.player_id!=player)kja_consolefix3_bind::clear();
        hk47_poll_grant(cb.area_id,cb.host_epoch);
        hklock57_party_poll(cb.area_id); // HK-47's built-in utility in Classic and JKA
        wristbolt57_poll(cb.area_id); // One-time kja_bhrocket upgrade (bolt 324 / stun 116), Classic and JKA
        native09_poll();
        devices08.begin(cb.area_id,cb.host_epoch,enabled&&!faulted&&(droid53_abilities||legacy_device_policy08())&&
            in.requested&&in.action&&!in.loading&&!in.paused&&!in.gui&&in.focus&&!in.scripted);
        if(!mapping.open()){
            frame_ok=false;peer_fresh=false;
            release_all_scene_safe(in.loading?KJA_NPC_R_LOAD:KJA_NPC_R_JA_STALE);
            return;
        }
        frame_ok=true;
        kja_npc_ja j{};peer_fresh=false;
        if(kja_npc::read(mapping.data->ja,j)){stamp();peer=j;peer_fresh=kja_npc::fresh(peer.qpc,now_qpc,freq);}else ++torn;
        if(seat_host02 && seat_host02!=cb.host_epoch)release_all_scene_safe(KJA_NPC_R_LOAD);
        const bool scope_changed02=cb.area_id!=area||cb.player_id!=player;
        if(!in.brief)brief_told53=false; // One log line per interaction
        if(in.loading||scope_changed02)
            release_all_scene_safe(in.loading||cb.area_id==area?KJA_NPC_R_LOAD:KJA_NPC_R_AREA);
        else if(!in.requested||!in.action||in.scripted){
            if(in.brief&&in.action){ // Allies stay through a door / use; Enemies too
                if(!keep_brief53)release_enemies50(in.scripted?KJA_NPC_R_SCRIPTED:KJA_NPC_R_LIVE_OFF);
                else if(!brief_told53){brief_told53=true;int n=0;
                    for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(owning(owner.slot[i].state)&&!kja_companion::ally(slot[i].grant))++n;
                    if(n&&log&&kept_brief53++<24)log("ENEMYKEEP53 enemies kept through a door / use n=%d",n);}}
            else release_all_scene_safe(in.scripted?KJA_NPC_R_SCRIPTED:KJA_NPC_R_LIVE_OFF);}
        else if(!peer_fresh||(seat_session02&&seat_session02!=peer.producer_session)
                ||!kja_enemy_ownership::peer_live(peer,peer.producer_session,cb.host_epoch,now_qpc,freq))
            release_all_scene_safe(KJA_NPC_R_JA_STALE);
        seat_session02=peer_fresh?peer.producer_session:0;
        seat_host02=cb.host_epoch;
        kja_eai05_k2::rt.motion.begin(cb.host_epoch,peer.producer_session,frame,now_qpc,freq,in.paused,
            enabled&&!faulted&&!in.loading&&in.requested&&in.action&&!in.gui&&in.focus&&!in.scripted);
        kja_companion_native::snapshot_ready=enabled&&allies&&peer_fresh&&peer.reserved[0]==kja_companion::Capability;
        // leaves enabled=false. Track area/player for the STUN01 player profile only; no NPC grant/upkeep/cast/native work.

        if(!enabled){area=cb.area_id;player=cb.player_id;return;}
        // Retire the old area before reading the current actor; never admit on the prior module key.
        if(in.loading){release_all(KJA_NPC_R_LOAD);module[0]=0;}
        else{
            if(kja_combat_controller::scope_changed(area,player,cb.area_id,cb.player_id)){
                if(area!=NONE)release_all(cb.area_id!=area?KJA_NPC_R_AREA:KJA_NPC_R_LOAD);
                area=cb.area_id;player=cb.player_id;player_profile=false;module[0]=0;
            }
            if(ms()-module_ms>1000||!module[0]){
                module_ms=ms();const auto a=kja_vert_native::read(thread);
                const bool current=kja_combat_controller::current(a.valid,a.area,a.id,area,player);
                if(current&&a.module[0]){
                    if(log&&strcmp(module,a.module))log("K1COMBAT01 scope module=%s area=%08x player=%08x host=%u current=1",
                        a.module,area,player,cb.host_epoch);
                    memcpy(module,a.module,sizeof(module));
                }else module[0]=0;
            }
        }
        if(!comp13n_live()||compfollow_session!=peer.producer_session||compfollow_host!=cb.host_epoch||
            compfollow_recovery.trail.area!=area||compfollow_recovery.trail.actor!=player) {
            compfollow_recovery.reset();
            compfollow_session=peer.producer_session;
            compfollow_host=cb.host_epoch;
        }
        mdbh_begin(cb); // Invalidate pending item requests on load/host/area/gate changes
        const bool peer_ok02=peer_fresh&&kja_enemy_ownership::peer_live(peer,seat_session02,seat_host02,now_qpc,freq);
        const kja_gh22::ApproachScope approach_scope{cb.host_epoch,cb.area_id,cb.player_id,seat_session02};
        for(int i=0;i<int(KJA_NPC_SLOTS);++i){
            if(!owner.busy(i))continue;
            const uint32_t before=owner.slot[i].state;
            const kja_npc_status* st=peer_ok02?&peer.status[i]:nullptr;
            if(st&&before==KJA_NPC_GRANTING&&
               (!kja_npc::fresh(st->qpc,now_qpc,freq)||(st->state==KJA_NPC_JA_ACTIVE&&!st->entity)))st=nullptr;
            if(st&&(before==KJA_NPC_OWNED||before==KJA_NPC_HOLD)){
                kja_npc_grant key02{};
                owner.publish(i,key02);
                key02.state=KJA_NPC_OWNED; // a paused allocation still needs an exact peer echo
                if(!kja_enemy_ownership::seat_live(key02,*st,key02.object_id,key02.generation,now_qpc,freq)
                   && (st->state==KJA_NPC_JA_ACTIVE||!kja_npc::echoes(*st,key02)
                       ||st->state==KJA_NPC_JA_NONE||st->state==KJA_NPC_JA_SPAWNING)){
                    // Revoke an exact seat if the peer releases, recycles or stops updating it.
                    release(i,KJA_NPC_R_JA_STALE);
                    continue;
                }
            }
            kja_npc_grant prior_key{};owner.publish(i,prior_key);
            const bool was_disabled=owner.disabled;
            const bool spawn_echo=owner.slot[i].spawn_echo;
            const uint64_t seat_since = owner.slot[i].since_ms;
            const uint64_t stale_since = owner.slot[i].stale_since_ms;
            const Step e=owner.step(i,st,ms(),in.gui||in.paused||!in.focus); // Same condition as owner.hold
            SlotRt& r=slot[i];
            kja_npc_grant key{};owner.publish(i,key);
            r.active_echo=st&&kja_npc::echoes(*st,key)&&st->state==KJA_NPC_JA_ACTIVE;
            if(r.active_echo){r.status=*st;
                if(owner.slot[i].state==KJA_NPC_OWNED&&kja_npc::fresh(st->qpc,now_qpc,freq))
                    droidlive53_status(i,*st);
                if(owner.slot[i].state==KJA_NPC_OWNED&&log&&kja_npc::fresh(st->qpc,now_qpc,freq)){
                    const uint32_t edges=st->flags&~r.droid53_last_status;
                    r.droid53_last_status=st->flags;
                    const uint64_t now=ms();
                    for(unsigned n=0;n<kja_droid53::Count;++n){
                        if(!(edges&kja_droid53::status_bit(n))||
                           !(droid53_behavior&kja_droid53::host_bit(n))||now<r.droid53_log_at[n])continue;
                        r.droid53_log_at[n]=now+750;
                        log("DROIDBEH53 %s id=%08x",kja_droid53::event_name[n],key.object_id);
                    }
                }
                // writing it moved the Sith ~45 m and CB01 dropped him (release reason=range). Accept only plausible steps.

                const bool fin=kja_cb::finite(st->feet)&&std::isfinite(st->yaw);
                const float jx=st->feet.x-r.feet.x,jy=st->feet.y-r.feet.y,jz=st->feet.z-r.feet.z;
                const bool grip_required=gripctrl_transform_required&&gripctrl_transform_required(i);
                const bool grip_proof=fin&&(grip_required||jx*jx+jy*jy+jz*jz>9.f)&&grip_transform_ok&&grip_transform_ok(i,*st);
                if(fin&&(grip_proof||(!grip_required&&jx*jx+jy*jy+jz*jz<=9.f))){
                    if(locomotion.config.enabled&&st->frame!=r.loco.sampled_frame){
                        auto& l=r.loco;const double dt=l.sampled_ms&&ms()>l.sampled_ms?double(ms()-l.sampled_ms)*.001:0;
                        l.vx=kja_follow::bits_float(st->reserved[0]);l.vy=kja_follow::bits_float(st->reserved[1]);
                        if(!st->reserved[0]&&!st->reserved[1]){l.vx=dt>0&&dt<=.25?float(jx/dt):0;l.vy=dt>0&&dt<=.25?float(jy/dt):0;}
                        l.sampled_frame=st->frame;l.sampled_ms=ms();
                    }
                    kja_vec3 nf=st->feet;
                    // The exact active peer receipt above proves the linked body supplied these feet.
                    // Legacy peers and actors keep the DROIDMELEE01 endpoint guard.
                    if(!(st->flags&KJA_NPC_S_CREATUREHULL50))
                        kja_dm01_k2::rt.clamp(i,owner.slot[i].object_id,owner.slot[i].owner_epoch,r.appearance_label,kja_companion::ally(r.grant),r.feet,nf,combat_context,player);
                    if(r.t62_pin)nf=r.t62_feet;   kja_groundclip13q::clamp(owner.slot[i].object_id,nf,"status_pose_switch");
                    if(!pushdist_transport||pushdist_transport(owner.slot[i].object_id,nf,(st->flags&KJA_NPC_S_GROUND)!=0,st->yaw)){r.feet=nf;r.yaw=st->yaw;r.have_transform=true;}}
                else if(fin&&log&&r.jump_logs<8){++r.jump_logs;log("ENEMY01 slot=%d ja transform rejected jump=%.2fm ja=(%.2f,%.2f,%.2f) k2=(%.2f,%.2f,%.2f)",i,
                    std::sqrt(jx*jx+jy*jy+jz*jz),st->feet.x,st->feet.y,st->feet.z,r.feet.x,r.feet.y,r.feet.z);}}
            if(log&&e==ST_ACTIVE)log("NPCLEASE141 active host=%u session=%08x slot=%d id=%08x gen=%u epoch=%u ja_frame=%u ja_qpc=%llu entity=%u",
                seat_host02,seat_session02,i,key.object_id,key.generation,key.owner_epoch,st->frame,
                static_cast<unsigned long long>(st->qpc),st->entity);
            if(log&&!spawn_echo&&owner.slot[i].spawn_echo)log("NPCLEASE141 spawn_echo host=%u session=%08x slot=%d id=%08x gen=%u epoch=%u ja_frame=%u ja_qpc=%llu",
                seat_host02,seat_session02,i,prior_key.object_id,prior_key.generation,prior_key.owner_epoch,st->frame,
                static_cast<unsigned long long>(st->qpc));
            if(e==ST_ACTIVE)controller_transition(i,kja_combat_controller::State::jka,"peer_active");
            if(e==ST_ACTIVE&&log)log("ENEMY01 owned slot=%d id=%08x epoch=%u map=%s ja_entity=%u applied rank=%u def=%u off=%u lev=%u",i,
                owner.slot[i].object_id,owner.slot[i].owner_epoch,r.transform_only?"transform_only":"tier_b",st?st->entity:0u,
                st?st->rank_applied:0u,st?st->defense_applied:0u,st?st->offense_applied:0u,st?st->levitation_applied:0u);
            if(owning(before)&&owner.slot[i].state==KJA_NPC_RELEASING){ // released by the JA handshake (timeout/refused/fault/stale)
                if(log)log("COMP01 peer release slot=%d id=%08x step=%d fresh=%d echo=%d ja_state=%u ja_reason=%u",i,
                    owner.slot[i].object_id,int(e),peer_fresh,st&&kja_npc::echoes(*st,prior_key),st?st->state:0,st?st->reason:0);
                const uint64_t since = e==ST_STALE?stale_since:seat_since;
                droid_churn_release(i,owner.slot[i].reason,before,prior_key.owner_epoch,
                    {"step,ja_state,ja_reason,elapsed_ms",int(e),st?st->state:0u,st?st->reason:0u,
                     since?int64_t(ms()-since):-1},DroidChurnSite::here(),"peer_step");
                release_native(i,owner.slot[i].reason);
                if(e==ST_TIMEOUT){
                    const bool answered=owner.slot[i].spawn_echo;
                    if(log)log("NPCLEASE141 timeout host=%u session=%08x area=%08x slot=%d id=%08x gen=%u grant_epoch=%u release_epoch=%u answered=%d ja_state=%u ja_frame=%u ja_qpc=%llu strikes=%u",
                        seat_host02,seat_session02,area,i,prior_key.object_id,prior_key.generation,prior_key.owner_epoch,key.owner_epoch,
                        int(answered),st?st->state:0u,st?st->frame:0u,
                        static_cast<unsigned long long>(st?st->qpc:0),owner.consecutive_timeouts);
                    if(!was_disabled&&owner.disabled){
                        quarantine_frame141=frame;quarantine_session141=seat_session02;
                        if(log)log("NPCLEASE141 quarantine host=%u session=%08x host_frame=%u strikes=%u",
                            seat_host02,seat_session02,frame,owner.consecutive_timeouts);
                    }
                }
            }
            if(e==ST_FREED){
                npcr_note_release(prior_key,st);
                if(log&&s.debug)log("ENEMY01 slot=%d free (reason=%s)",i,reason_name(owner.slot[i].reason));
                kja_eai05_k2::rt.freed(i,slot[i].grant.object_id,owner.slot[i].reason,owner,ms()); // 1.5 s regrant backoff
                // (GH22 brief regrant): a clean native approach already returned the old seat. Normal grant checks still run.
                if(kja_gh22::same_approach(r.brief_release_scope,approach_scope)){
                    const bool ack=st&&st->state==KJA_NPC_JA_RELEASED&&kja_npc::echoes(*st,prior_key)&&
                        kja_npc::fresh(st->qpc,now_qpc,freq);
                    const auto* actor=snapshot_entity(cb,prior_key.object_id);
                    const bool same_actor=actor&&actor->generation==prior_key.generation&&
                        nat::creature(prior_key.object_id)==r.identity02&&kja_companion_native::member(prior_key.object_id);
                    if(kja_gh22::waive_approach_backoff(r.brief_release_scope,approach_scope,
                                                     in.live_selected&&in.action&&!in.loading,ack,same_actor)){
                        owner.backoff.clear(prior_key.object_id);
                        if(log)log("GH22 approach ack ally=%08x gen=%u area=%08x release_epoch=%u",
                                   prior_key.object_id,prior_key.generation,cb.area_id,prior_key.owner_epoch);
                    }
                }
                r.brief_release_scope={};
                drop_handles(i);slot[i].grant.state=KJA_NPC_FREE;
            }
        }
        const bool held02=in.gui||in.paused||!in.focus;
        for(int i=0;!faulted&&i<int(KJA_NPC_SLOTS);++i){
            owner.hold(i,held02);
            if(owner.slot[i].state!=KJA_NPC_OWNED)continue;
            const uint32_t id=owner.slot[i].object_id;
            DroidChurnDetail failed_seat{};
            if(live_slot02(id,0,droid_churn_log?&failed_seat:nullptr)<0){
                auto& r=slot[i];
                const bool same_body=nat::creature(id)==r.identity02;
                if(same_body&&k1_campaign()&&in.live_selected&&in.action&&in.brief&&
                   (!in.requested||in.scripted)&&!in.loading&&peer_ok02&&r.active_echo&&
                   kja_companion::ally(r.grant)&&kja_companion_native::member(id)){
                    r.brief_release_scope=approach_scope; // (GH22 brief regrant)
                }
                release(i,same_body?KJA_NPC_R_SCRIPTED:KJA_NPC_R_DESTROYED,
                        false,failed_seat,DroidChurnSite::here(),"live_slot");
                continue;
            }
            upkeep(i);
        }
        fault_check("tick");
        if(!faulted)process_casts();
        fault_check("casts");
        drain_device08();
        regular_droid_observe();
        hk47tactic_tick();
        drain_mdbh(); // fresh release acknowledgements only
        if(owner.disabled&&peer_ok02&&!faulted&&!nat::faulted&&!scope_changed02&&
           in.requested&&in.action&&!in.loading&&!in.scripted&&!in.gui&&!in.paused&&in.focus&&
           kja_npclease141::echoed(peer,quarantine_frame141,frame)){
            if(log)log("NPCLEASE141 recovered host=%u old_session=%08x session=%08x quarantine_frame=%u echo_frame=%u ja_frame=%u ja_qpc=%llu",
                seat_host02,quarantine_session141,seat_session02,quarantine_frame141,
                peer.reserved[kja_npclease141::EchoFrame],peer.ja_frame,static_cast<unsigned long long>(peer.qpc));
            owner.recover_peer();
        }
        if(!faulted&&peer_ok02&&suppression_scope02&&suppression_scope02())consider(cb);
        fault_check("grant");
        for(int i=0;i<int(KJA_NPC_SLOTS);++i){owner.publish(i,slot[i].grant);out.grants[i]=slot[i].grant;}
    }
    bool malak_native_window(int i,const nat::Facts& f){
        auto& r=slot[i];
        if(r.malak_fight==kja_malak::Fight::none||f.hp<=0)return false;
        // A knockdown
        // or hold effect we can see on him (our push, wave, stasis, kick) reads "not commandable" too; that is not his script
        // taking over, so he keeps his JA body like every other enemy. The HP windows, dialogue and script queue still yield.
        const bool held48=s.malak48&&!f.commandable&&f.dialog_owner==DIALOG_NONE&&!f.scripted_queue&&
            (read_effects(nat::creature(r.grant.object_id))&(KJA_NPC_E_KNOCKDOWN|kja_stun::hold_bits))!=0;
        if(held48&&log){static uint64_t at=0;const uint64_t t=GetTickCount64();
            if(t-at>1000){at=t;log("MALAKAI01 MALAK48 hold id=%08x hp=%d/%d reason=knockdown_or_hold_effect head=0x%X",r.grant.object_id,f.hp,f.max_hp,f.head);}}
        if(!kja_malak::native_hp_window(r.malak_fight,f.hp,f.max_hp)&&(f.commandable||held48)
            &&f.dialog_owner==DIALOG_NONE&&!f.scripted_queue&&(f.head!=0x0F||r.cast.active||held48))return false;
        r.grant.hp=f.hp;r.grant.max_hp=f.max_hp;
        if(log)log("MALAKAI01 yield id=%08x hp=%d/%d head=0x%X",r.grant.object_id,f.hp,f.max_hp,f.head);
        release(i,KJA_NPC_R_SCRIPTED);
        return true;
    }
    // Release only this arena Sion, leaving JA player ownership unchanged. Native K2
    // owns the retail animation queue; ENEMY01 must not sweep or pose over it.
    bool sion_floor(int i,const nat::Facts& f){
        const uint32_t id=owner.slot[i].object_id;
        const auto decision=kja_sion01_native::inspect(id,f.hp,module);
        if(decision==kja_sion01::Floor::none)return false;
        slot[i].grant.hp=f.hp;slot[i].grant.max_hp=f.max_hp;
        return kja_sion01::handoff(decision,
            [&]{release(i,KJA_NPC_R_SCRIPTED);},
            [&]{if(!kja_sion01_native::revive(id)&&log)log("SION01 native revival dispatch failed id=%08x (Min1HP retained)",id);});
    }
    #include "testfix12l_enemy_diagnostics_v001.inl"
    static kja_comp13n::P follow_point(const kja_vec3& v){return {v.x,v.y,v.z};}
    bool comp13n_live()const{
        return kja_comp13n::cfg.enabled&&allies&&!faulted&&!owner.disabled&&in.requested&&in.action&&
            !in.loading&&!in.paused&&!in.gui&&in.focus&&!in.scripted&&peer_fresh&&
            peer.reserved[0]==kja_companion::Capability&&peer.reserved[1]==kja_compfollow_wire::Capability&&
            (combat_context.flags&KJA_CB_ENABLED)&&(combat_context.flags&KJA_CB_NATIVE_DAMAGE)&&
            combat_context.player_hp>0&&!kja_companion_native::solo();
    }
    bool comp13n_destination(uint32_t id,const nat::Facts& pf,kja_vec3& target){
        const auto leader=follow_point(pf.feet);
        const uint64_t now=ms();
        unsigned checked=0;
        for(unsigned age=0;age<compfollow_recovery.trail.count&&checked<4;++age){
            kja_comp13n::P spot;
            if(!compfollow_recovery.candidate(age,leader,in.follow_view,now,spot))continue;
            ++checked;
            const kja_vec3 hint{spot.x,spot.y,spot.z};
            kja_vec3 projected{};
            if(!nat::find_placement(id,hint,.35f,projected))continue;
            const auto p=follow_point(projected);
            if(kja_comp13n::dist(p,spot)>.35f||kja_comp13n::dist(p,leader)<2.5f||
                !in.follow_view.hides(p))continue;
            float floor=0.f;
            if(!nat::walk_height(id,projected,floor)||std::fabs(projected.z-floor)>.15f)continue;
            bool occupied=false;
            for(uint32_t k=0;k<combat_context.entity_count&&k<KJA_CB_ENTITIES;++k){
                const auto& e=combat_context.entities[k];
                if(e.object_id!=id&&e.object_id!=player&&kja_cb::valid(e)&&
                    kja_comp13n::dist(p,follow_point(e.feet))<1.55f){occupied=true;break;}
            }
            if(occupied)continue;
            if(compfollow_recovery.last_spot_ms&&now-compfollow_recovery.last_spot_ms<3000&&
                kja_comp13n::dist(p,compfollow_recovery.last_spot)<1.55f)continue;
            target=projected;return true;
        }
        return false;
    }
    bool comp13n_recover(uint32_t id,int slot_index,const nat::Facts& f){
        if(!comp13n_live()||!module_ok()||!kja_companion_native::member(id)||kja_tame_native::member(id))return false;
        const auto order=kja_mdcomp13s1::mode(id);
        const unsigned index=unsigned(kja_companion_native::party_index(id));
        if(index<1||index>2)return false;
        const bool ordered=order==kja_mdcomp13s1_policy::Hold||order==kja_mdcomp13s1_policy::Attack;
        bool available=in.follow_ground&&f.valid&&f.area==area&&f.hp>0&&f.commandable>=1&&
            !f.scripted_queue&&f.dialog_owner==DIALOG_NONE&&!ordered;
        const bool owned=slot_index>=0;
        const SlotRt* r=owned?&slot[slot_index]:nullptr;
        if(owned)available=available&&owner.slot[slot_index].state==KJA_NPC_OWNED&&r->active_echo&&
            !r->cast.active&&!kja_stun::held(r->effects.mask)&&
            classify_head(f.head,false,false,cfg.lists,f.scripted_queue)!=H_RELEASE&&
            !cfg.lists.native_defer.has(f.head)&&
            (r->status.flags&(KJA_NPC_S_FOLLOW|KJA_NPC_S_GROUND))==(KJA_NPC_S_FOLLOW|KJA_NPC_S_GROUND)&&
            !(r->status.flags&KJA_NPC_S_ATTACKING)&&kja_follow::status_enemy_m(r->status.reserved[2])<0.f;
        else available=available&&!f.combat_state&&
            (f.head==HEAD_EMPTY||f.head==0x37||f.head==0x3d||f.head==0x40);
        // Owned companion Stalled (GH29 231tel Bao-Dur NAV|Stalled): log refused gates; stall override.
        static uint32_t f59_id[3]{}; static uint64_t f59_since[3]{}, f59_log[3]{}, f59_wlog[3]{}, f59_olog[3]{};
        bool f59_track=false; float f59_gap=-1.f;
        if(owned&&r&&(kja_follow::status_branch(r->status.reserved[2])&kja_compfollow_wire::Stalled)){
            nat::Facts f59p{};
            if(nat::facts(player,f59p,false)&&f59p.area==area&&kja_cb::finite(f59p.feet)&&kja_cb::finite(f.feet))
                f59_gap=kja_comp13n::dist(follow_point(f59p.feet),follow_point(f.feet));
            f59_track=f59_gap>=kja_comp13n::cfg.stuck_min_m;
        }
        if(!f59_track)f59_id[index]=0u; else if(f59_id[index]!=id){f59_id[index]=id;f59_since[index]=ms();}
        if(f59_track&&!available){
            const bool f59_safe=in.follow_ground&&f.valid&&f.area==area&&f.hp>0&&f.commandable>=1&&!f.scripted_queue&&
                f.dialog_owner==DIALOG_NONE&&!ordered&&owner.slot[slot_index].state==KJA_NPC_OWNED&&!r->cast.active&&
                !kja_stun::held(r->effects.mask)&&!(r->status.flags&KJA_NPC_S_ATTACKING)&&
                kja_follow::status_enemy_m(r->status.reserved[2])<0.f;
            const bool f59_due=ms()-f59_since[index]>=kja_comp13n::cfg.follow59_ms;
            if(log&&ms()-f59_log[index]>=5000){f59_log[index]=ms();
                log("FOLLOW59 v001 stalled_refused id=%08x gap_m=%.2f br=%u gnd=%d valid=%d area=%d hp=%d cmd=%d sq=%d dlg=%d ord=%d st=%d echo=%d cast=%d stun=%d head=%x rel=%d defer=%d flags=%08x enemy_m=%.1f safe=%d due=%d ovr=%d",
                    id,double(f59_gap),kja_follow::status_branch(r->status.reserved[2]),int(in.follow_ground),int(f.valid),int(f.area==area),
                    int(f.hp>0),int(f.commandable),int(f.scripted_queue!=0),int(f.dialog_owner!=DIALOG_NONE),int(ordered),
                    int(owner.slot[slot_index].state),int(r->active_echo),int(r->cast.active),int(kja_stun::held(r->effects.mask)),
                    unsigned(f.head),int(classify_head(f.head,false,false,cfg.lists,f.scripted_queue)==H_RELEASE),
                    int(cfg.lists.native_defer.has(f.head)),unsigned(r->status.flags),double(kja_follow::status_enemy_m(r->status.reserved[2])),
                    int(f59_safe),int(f59_due),int(kja_comp13n::cfg.follow59));}
            if(kja_comp13n::cfg.follow59&&f59_safe&&f59_due){available=true;
                if(log&&ms()-f59_olog[index]>=2000){f59_olog[index]=ms();log("FOLLOW59 v001 stalled_override id=%08x gap_m=%.2f",id,double(f59_gap));}}
        }
        nat::Facts pf{};
        if(available)available=nat::facts(player,pf,false)&&pf.area==area&&
            kja_cb::finite(pf.feet)&&kja_cb::finite(f.feet)&&std::isfinite(pf.yaw)&&
            kja_comp13n::dist(follow_point(pf.feet),follow_point(in.follow_feet))<=.85f;
        const float gap=available?kja_comp13n::dist(follow_point(pf.feet),follow_point(f.feet)):0.f;
        const auto& c13=kja_comp13n::cfg;
        const bool floor_gap=available&&gap>2.5f&&std::fabs(pf.feet.z-f.feet.z)>1.1f;
        const bool stuck=available&&owned&&(gap>c13.stuck_min_m||floor_gap)&&
            (kja_follow::status_branch(r->status.reserved[2])&kja_compfollow_wire::Stalled);
        const bool over_leash=available&&gap>=c13.far_m;
        const uint8_t why=stuck?1u:over_leash?2u:0u;
        const bool f59_t=compfollow_recovery.time_to_recover(index,id,why,ms(),stuck?c13.stuck_ms:c13.far_ms); /* Same order */
            const bool f59_h=f59_t&&in.follow_view.hides(follow_point(f.feet));const bool f59_c=f59_h&&kja_stealth_runtime::can_own(combat_context,id,true);if(f59_track&&why&&f59_t&&!f59_c&&log&&ms()-f59_wlog[index]>=5000){f59_wlog[index]=ms(); /* Evaluation frames only */log("FOLLOW59 v001 recover_wait id=%08x why=%u gap_m=%.2f ttr=%d hides=%d can_own=%d",id,unsigned(why),double(f59_gap),int(f59_t),int(f59_h),int(f59_c));}if(f59_t&&!f59_c){ /* Name the refusing gate; hand a stalled companion in view back to K2 native follow */static uint64_t f61_glog[3]{};if(log&&ms()-f61_glog[index]>=5000){f61_glog[index]=ms();log("FOLLOW61 v001 recover_refused id=%08x why=%u gap_m=%.2f gate=%s",id,unsigned(why),double(gap),!f59_h?"in_view":"can_own");}if(kja_comp13n::cfg.follow61&&owned&&why==1u&&!f59_h&&!in.scripted&&!f.scripted_queue&&f.dialog_owner==DIALOG_NONE&&pf.dialog_owner==DIALOG_NONE&&f59_id[index]==id&&ms()-f59_since[index]>=kja_comp13n::cfg.follow61_ms){const uint64_t f61_ms=ms()-f59_since[index];release(slot_index,KJA_NPC_R_RANGE);kja_follow61::put(id,ms(),gap);f59_id[index]=0u;if(log)log("FOLLOW61 v001 handback id=%08x gap_m=%.2f stalled_ms=%llu",id,double(gap),(unsigned long long)f61_ms);return true;}}if(!f59_c)return false;
        kja_vec3 target{},placed{};
        if(!comp13n_destination(id,pf,target)||nat::faulted){  if(f59_track&&log&&ms()-f59_wlog[index]>=5000){f59_wlog[index]=ms();log("FOLLOW59 v001 no_destination id=%08x gap_m=%.2f faulted=%d",id,double(f59_gap),int(nat::faulted));}return false;}
        // The ordinary exact-owner release retires JA first. Native placement is a separate checked step.
        if(owned)release(slot_index,KJA_NPC_R_RANGE);
        const bool ok=!nat::faulted&&nat::place(id,target,pf.yaw,false,placed);
        if(ok)compfollow_recovery.placed(index,follow_point(placed),ms());
        if(log)log("COMPFOLLOW01 rejoin id=%08x index=%u reason=%s owned=%d from_m=%.2f to_m=%.2f ok=%d",
            id,index,stuck?"stalled":"leash",int(owned),double(gap),
            double(kja_comp13n::dist(follow_point(pf.feet),follow_point(target))),int(ok));
        return owned||ok;
    }
    // A lookup by object ID may return a different creature during native callbacks.
    // Release through the existing destroyed path, which forgets render handles.
    bool same_grant_body(int i,uintptr_t current){
        const auto& r=slot[i];
        if(current && current==r.identity02)return true;
        if(log)log("CRASH354 grant_body_changed slot=%d id=%08x gen=%u epoch=%u expected=%p current=%p",
            i,r.grant.object_id,r.grant.generation,r.grant.owner_epoch,(void*)r.identity02,(void*)current);
        release(i,KJA_NPC_R_DESTROYED);
        return false;
    }
    void upkeep(int i){
        SlotRt& r=slot[i];const uint32_t id=owner.slot[i].object_id;
        // (kja_stealth_runtime::evaluable). Paused/menu/unfocused frames and a stale/handshake ack keep the slot, so the
        // B6 HOLD below and a GRIP02 suspension survive a pause.

        if(kja_stealth_runtime::upkeep_release(combat_context,unsigned(i),r.grant,
            [&]{return kja_stealth_runtime::can_own(combat_context,id,kja_companion::ally(r.grant));})){
            ++kja_stealth_runtime::releases;
            if(log)log("STEALTH01 release observer=%08x area=%08x owner=%u reason=native_unknown_or_lost",id,area,owner.slot[i].owner_epoch);
            testfix12l_candidate(id,"release:stealth_knowledge",true);
            release(i,KJA_NPC_R_SCRIPTED,false,{"pending,loss_id,loss_gen,loss_epoch",
                    kja_stealth_runtime::loss[i].pending,kja_stealth_runtime::loss[i].id,
                    kja_stealth_runtime::loss[i].gen,kja_stealth_runtime::loss[i].owner},
                    DroidChurnSite::here(),"stealth_knowledge");return;
        }
        if(hk47tactic_scope() && kja_companion::ally(r.grant) && hk47_party(nat::creature(id),id)){
            release(i,KJA_NPC_R_SCRIPTED);return;
        }
        if(stealth_handback02(i))return; // queued native investigation may run while JA drains flights
        if(kja_enemy02::ranged(r.grant)&&(!kja_blaster_native::enabled||kja_blaster_native::faulted)){
            release(i,KJA_NPC_R_DISABLED);return;
        }
        const uintptr_t c=nat::creature(id);if(!same_grant_body(i,c))return;
        nat::Facts f{};if(!nat::facts(id,f,true))return;
        if(k1_campaign()){
            const bool party50=kja_companion::ally(r.grant)||kja_companion_native::member(id);
            if((party50&&!k1ally50_takeover&&!summon50_slot(r))||(!party50&&!nat::is_enemy(id,player))){
                testfix12l_candidate(id,"release:k1_standing",true);release(i,KJA_NPC_R_HOSTILITY);return;
            }
            if(!k1_body(c,r.gob)){
                testfix12l_candidate(id,"release:k1_no_body",true);release(i,KJA_NPC_R_NO_MAP);return;
            }
        }
        if(malak_native_window(i,f)||sion_floor(i,f))return; // before the ordinary queue sweep
        if(f.scripted_queue){
            if(log)log("ENEMY01 native script handoff id=%08x head=0x%X queued=0x25",id,f.head);
            testfix12l_candidate(id,"release:native_script_queue",true);
            release(i,KJA_NPC_R_SCRIPTED,false,{"head,hp,script_queue,combat",f.head,f.hp,f.scripted_queue,f.combat_state},
                    DroidChurnSite::here(),"native_script_queue");return; // preserve entire queue, including waits/barks before its script
        }
        if(kja_companion::ally(r.grant)){
            // Per-member follow radius (was formation_cm) and the party nibble.
            // one line when the radius or the member index changes (Tab, roster change). Mirror flips log at npc_debug only.
            {const uint32_t slot_cm=kja_tame_native::member(id)?400u:kja_companion_native::follow_slot_cm(id,s.follow_step_cm,s.follow_min_cm)&0xffffu;
             const uint8_t bits=uint8_t(kja_follow::party_bits(kja_companion_native::party_index(id),kja_companion_native::mirrored()));
             if(log&&(slot_cm!=r.slot_cm||((bits^r.party_bits)&kja_follow::PARTY_INDEX_MASK)||(s.debug&&bits!=r.party_bits))){
                 if(r.follow_pending)++r.follow_log_suppressed;r.follow_pending=true;
             }
             r.slot_cm=slot_cm;r.party_bits=bits;if(!ride02BeastBody(r.grant))r.grant.flags=(r.grant.flags&0xffffu)|(slot_cm<<16);flush_follow(i);}
            const uint32_t why=kja_companion::release_reason((in.requested||in.brief)&&in.action,
                (in.scripted&&!in.brief)||f.dialog_owner!=DIALOG_NONE,f.area!=area,
                allies&&ally_member(id,r),id==player,f.hp>0,r.distance<=s.grant_range);
            if(why){release(i,why);return;}
            if(peer_fresh&&peer.reserved[0]!=kja_companion::Capability){release(i,KJA_NPC_R_DISABLED);return;}
            if(comp13n_recover(id,i,f))return;
        }
        if(f.hp<=0){r.grant.hp=f.hp;release(i,KJA_NPC_R_DEATH,false,{"hp,last_damager",f.hp,f.last_damager},
                DroidChurnSite::here(),"upkeep_hp");return;}
        if(kja_appear::active()){
            const auto& config=kja_companion::ally(r.grant)?ally_cfg:cfg;
            const auto resolved=appearance(id,config.profiles[r.profile],config,r.grant.npc_type);
            if(!resolved.ok()||resolved.stamp!=r.appear_stamp){
                r.pose.drop();r.draw.drop();r.nattach=0;
                release_loadout(i,resolved.ok()?"upkeep_appearance_stamp":"upkeep_appearance_unresolved",c);return;
            }
        }
        const bool keep50=in.brief&&(keep_brief53||kja_companion::ally(r.grant));
        if((!in.requested&&!keep50)||!in.action){release(i,KJA_NPC_R_LIVE_OFF);return;}
        if(in.scripted&&!keep50){testfix12l_candidate(id,"release:scene",true);release(i,KJA_NPC_R_SCRIPTED);return;}
        if(f.dialog_owner!=DIALOG_NONE){testfix12l_candidate(id,"release:dialog_owner",true);
            release(i,KJA_NPC_R_SCRIPTED,false,{"dialog_owner,head,hp",f.dialog_owner,f.head,f.hp},
                    DroidChurnSite::here(),"dialog_owner");return;}
        char current_label[128]{};
        if(kja_droid_native::appearance_label(c,current_label)&&strcmp(current_label,r.appearance_label)){
            release_loadout(i,"upkeep_appearance_label",c);return;
        }
        kja_loadout load{};
        if(nat::loadout(id,load)&&(load.right.object_id!=r.grant.right.object_id||load.left.object_id!=r.grant.left.object_id
            ||load.right.weapon_class!=r.grant.right.weapon_class||load.left.weapon_class!=r.grant.left.weapon_class)){release_loadout(i,"upkeep_hands",c);return;}
        owner.hold(i,in.gui||in.paused||!in.focus);
        sample_slot(i,c); // Sample BEFORE uncommandable/queue handling, not last frame's mask.
        droidgear53_upkeep(i,c,f);
        if(try_mdbh(i,c,f))return; // Finite native inventory, party and enemies
        if(regular_droid_try_stun(i,c,f)||(!droidlive53_ability(i)&&try_device08(i,c,f)))return;
        // Do not erase a native device queued between frames. Yield before RunActions executes it.
        const auto& policy=actor_config(r.grant.object_id,kja_companion::ally(r.grant)).profiles[r.profile];
        const bool shield50=kja_droid::item_head(f.head)&&kja_item_runtime::droidfx50_pending(c);
        if(!shield50&&policy.native_items&&kja_droid::item_head(f.head)){item_refused(c);return;}
        // L4 queue sweep (GRANTING/OWNED/HOLD).
        const bool effect=(r.effects.mask&(KJA_NPC_E_KNOCKDOWN|kja_stun::hold_bits))!=0;
        const Uncmd u=uncommandable_step(f.commandable,effect,r.uncmd_since,ms(),s.t.uncommandable_grace_ms);
        if(u==U_RELEASE){++sweep_release;testfix12l_candidate(id,"release:uncommandable_grace",true);
            release(i,KJA_NPC_R_SCRIPTED,false,{"commandable,effect_mask,elapsed_ms,grace_ms",
                    f.commandable,r.effects.mask,int64_t(ms()-r.uncmd_since),s.t.uncommandable_grace_ms},
                    DroidChurnSite::here(),"uncommandable_grace");return;}
        const bool native09=kja_e09::native_round(r.grant);
        if(u==U_OK&&!shield50){
            switch(classify_head(f.head,r.cast.active,effect,cfg.lists,f.scripted_queue)){
            case H_RELEASE:if(epochkeep01_queue&&epochkeep01_queue(i,f.head))break;
                ++sweep_release;testfix12l_candidate(id,"release:queue_head",true);if(log)log("ENEMY01 sweep slot=%d head=0x%X -> release",i,f.head);
                release(i,KJA_NPC_R_SCRIPTED,false,{"head,cast,effect_mask,combat",
                        f.head,r.cast.active,r.effects.mask,f.combat_state},DroidChurnSite::here(),"queue_head");return;
            case H_CLEAR:if(native09||suppression_slot02(id,c)!=i||!audit_suppression02(i,id,"queue"))break;++sweep_clear;nat::clear_actions(c);if(s.debug&&log)log("ENEMY01 sweep slot=%d head=0x%X -> clear",i,f.head);break;
            case H_CLEAR_CANCEL:if(native09||suppression_slot02(id,c)!=i||!audit_suppression02(i,id,"queue_cancel"))break;++sweep_clear;nat::clear_actions(c);r.cast.active=false;reply(r.cast,KJA_NPC_C_CANCELLED,f.fp);
                if(nat::flush_round(c))++flushes;break;
            default:break;
            }
        }
        if(u==U_OK&&droidlive53_ability(i)) {
            nat::Facts deviceFacts{};
            if(f.head==HEAD_EMPTY)deviceFacts=f;
            else if(!nat::facts(id,deviceFacts,true))return;
            if(try_device08(i,c,deviceFacts))return;
        }
        // ScriptEndRound ownership is evaluated at the retail call sites. No timer embargo survives a lease.
        if(!native09&&!kja_companion::ally(r.grant)&&!effect&&ms()-r.refresh_ms>=2000){r.refresh_ms=ms();nat::set_combat(c,1);} // keeps +0x524 from timing out
        if(owner.slot[i].state==KJA_NPC_OWNED&&r.active_echo&&r.have_transform){
            if(trig01_move)trig01_move(id,c,r.feet,kja_companion::ally(r.grant)); // K2 subarea update, then the commit
            nat::write_server(c,r.feet,r.yaw);}
        if(kja_companion::ally(r.grant)&&(r.grant.right.weapon_class==KJA_W_SABER||r.grant.right.weapon_class==KJA_W_SHORT)){ // Was !=STAFF
            const auto& forms=ally_cfg.profiles[r.profile].form_styles;
            for(int z=0;z<forms.n;++z)if(forms.key[z]==f.form){r.grant.saber_style=forms.val[z];r.grant.styles_known=uint8_t(1u<<forms.val[z]);}
        }
        if(owner.slot[i].state==KJA_NPC_OWNED)publish_hostile_form(r,policy.form_styles,f.form);
        r.grant.hp=f.hp;r.grant.max_hp=f.max_hp;r.grant.fp=f.fp;r.grant.max_fp=f.max_fp;
        if(kja_companion::ally(r.grant)&&(r.grant.flags&KJA_NPC_G_FORCE)){
            const uint32_t active=kja_comp_ability::active_buffs([&](uint32_t sp){return nat::has_spell_effect(id,sp);});
            r.grant.force_mask=kja_comp_ability::publish(r.grant.force_mask,active,peer.flags,peer_fresh);
        }
        if(r.cast.active)cast_upkeep(i,c,f);
    }
    void cast_upkeep(int i,uintptr_t c,const nat::Facts& f){
        SlotRt& r=slot[i];Pending& p=r.cast;
        const kja_force::Spell* sp=kja_force::lookup(p.spell);const uint32_t who=sp&&sp->self_target?p.caster:p.target;
        CastObs o{};o.fp=f.fp;o.f_at_head=f.head==0x0F;o.f_queued=nat::queued(c,0x0F);o.combat_queued=nat::queued(c,0x3F);
        o.has_effect=p.started&&nat::has_spell_effect(who,p.spell);
        for(int guard=0;guard<4;++guard){
            const CastEvent e=cast_step(p,o,ms(),s.t);
            if(e==CE_NONE)break;
            if(e==CE_STARTED)reply(p,KJA_NPC_C_STARTED,p.fp_after,0xff);
            else if(e==CE_EFFECT)reply(p,KJA_NPC_C_EFFECT,f.fp,0);
            else if(e==CE_RESISTED)reply(p,KJA_NPC_C_RESISTED,f.fp,1);
            else if(e==CE_DONE){if(suppression_slot02(p.caster,c)==i&&audit_suppression02(i,p.caster,"cast_end")&&nat::flush_round(c))++flushes;reply(p,KJA_NPC_C_DONE,f.fp);break;}
            else if(e==CE_TIMEOUT){if(suppression_slot02(p.caster,c)==i&&audit_suppression02(i,p.caster,"cast_timeout")){nat::clear_actions(c);if(nat::flush_round(c))++flushes;}reply(p,KJA_NPC_C_TIMEOUT,f.fp);break;}
        }
    }
    Pick original_throw_pick(uint32_t caster){
        Pick p{};bool known=false;
        for(uint32_t spell:{4u,49u})if(nat::knows_spell(caster,spell)){
            known=true;const int cls=nat::castable_class(caster,spell);
            if(cls>=0){p.spell=spell;p.cls=cls;p.status=PK_OK;return p;}}
        p.status=known?PK_FP:PK_UNKNOWN;return p;
    }
    bool original_throw_window(int i)const{
        const auto& p=slot[i].cast;
        return kja_throw::original&&p.active&&(p.spell==4u||p.spell==49u);
    }
    void process_casts(){
        if(!peer_fresh)return;
        kja_npc_cast c{};
        for(int n=0;n<int(KJA_NPC_CASTS)&&casts.next(peer,c);++n){ // cursor advances BEFORE any native call
            Pending p{};p.sequence=c.sequence;p.epoch=c.owner_epoch;p.caster=c.caster;p.target=c.target;p.ja_power=c.ja_power;
            p.slot=c.slot;p.spell=NO_SPELL;
            if(log)log("ENEMY01 cast req slot=%u power=%u seq=%u target=%08x",c.slot,c.ja_power,c.sequence,c.target);
            const int i=int(c.slot);
            if(!s.force||i<0||i>=int(KJA_NPC_SLOTS)||owner.slot[i].state!=KJA_NPC_OWNED||owner.slot[i].owner_epoch!=c.owner_epoch
                ||suppression_slot02(c.caster)!=i||slot[i].cast.active||kja_stun::held(slot[i].effects.mask)||!kja_companion::cast_target(c.ja_power,c.caster,c.target,nat::is_enemy(c.target,c.caster),kja_companion_native::member(c.caster)&&kja_companion_native::member(c.target))||c.ja_power>=NUM_FP||(!requestable(c.ja_power)&&!(kja_throw::original&&c.ja_power==FP_SABERTHROW))){
                ++casts_refused;reply(p,KJA_NPC_C_REFUSED_STATE,0);continue;}
            if(!kja_stealth_runtime::may_cast(c.caster,c.target,area)){
                ++casts_refused;reply(p,KJA_NPC_C_REFUSED_STATE,0);continue;}
            const auto& cast_cfg=kja_companion::ally(slot[i].grant)?ally_cfg:cfg;
            const kja_enemy_cfg::Profile& prof=cast_cfg.profiles[slot[i].profile];
            const auto& r=slot[i];
            const bool malak_duel=r.malak_fight!=kja_malak::Fight::none;
            const bool bandon=!_stricmp(r.grant.npc_type,kja_k1boss::BandonCarrier);
            if((malak_duel||bandon)&&!(r.grant.force_mask&(1u<<c.ja_power))){
                ++casts_refused;reply(p,KJA_NPC_C_REFUSED_STATE,0);continue;}
            const auto* gestures=(malak_duel||bandon)?&kja_malak::Choke:prof.gestures;
            const int gesture_count=(malak_duel||bandon)?1:prof.ngest;
            Pick pk=kja_throw::original&&c.ja_power==FP_SABERTHROW?original_throw_pick(c.caster):pick_spell(c.ja_power,gestures,gesture_count,[&](uint32_t sp){return nat::knows_spell(c.caster,sp);},
                [&](uint32_t sp){return nat::castable_class(c.caster,sp);});
            if(malak_duel){ // His own rows first (crush / choke, destruction / wave, storm, death field / drain)
                nat::Facts a357{},b357{};float d357=99.f;
                if(nat::facts(c.caster,a357,false)&&nat::facts(c.target,b357,false)){
                    const float x357=a357.feet.x-b357.feet.x,y357=a357.feet.y-b357.feet.y;d357=std::sqrt(x357*x357+y357*y357);}
                int n357=0;const uint32_t* row357=kja_malak::row357(c.ja_power,n357);
                for(int k=0;k<n357;++k){
                    const uint32_t sp357=row357[(malak_turn357+k)%n357];
                    if(sp357==kja_malak::Destruction357&&d357>7.5f)continue; // the blast reaches 9 m
                    const int cls357=nat::castable_class(c.caster,sp357);if(cls357<0)continue;
                    pk.spell=sp357;pk.cls=cls357;pk.status=PK_OK;pk.gesture=false;++malak_turn357;
                    if(log)log("MALAK357 cast power=%u spell=%u dist=%.1f",c.ja_power,sp357,double(d357));
                    break;
                }
            }
            if(pk.status!=PK_OK){++casts_refused;reply(p,uint16_t(pk.status==PK_FP?KJA_NPC_C_REFUSED_FP:KJA_NPC_C_REFUSED_UNKNOWN),0);continue;}
            p.spell=pk.spell;p.cls=pk.cls;
            nat::Facts fc{},ft{};
            if(!nat::facts(c.caster,fc,true)||!nat::facts(c.target,ft,false)||fc.area!=ft.area||fc.commandable!=1){++casts_refused;reply(p,KJA_NPC_C_REFUSED_STATE,fc.fp);continue;}
            if(fc.scripted_queue){testfix12l_candidate(owner.slot[i].object_id,"release:cast_script_queue",true);release(i,KJA_NPC_R_SCRIPTED);++casts_refused;reply(p,KJA_NPC_C_REFUSED_STATE,fc.fp);continue;}
            if(malak_duel&&malak_native_window(i,fc)){
                ++casts_refused;reply(p,KJA_NPC_C_REFUSED_STATE,fc.fp);continue;}
            const kja_force::Spell* sp=kja_force::lookup(pk.spell);
            const float ox=fc.feet.x-ft.feet.x,oy=fc.feet.y-ft.feet.y,oz=fc.feet.z-ft.feet.z;
            if(!(sp&&sp->self_target)&&!in_range(std::sqrt(ox*ox+oy*oy+oz*oz),s.cast_range,fc.personal,ft.personal)){
                ++casts_refused;reply(p,KJA_NPC_C_REFUSED_RANGE,fc.fp);continue;}
            // Recheck native buff family at dispatch, even if the JA publication was one frame behind.
            if(kja_companion::ally(slot[i].grant)&&kja_comp_ability::buff(c.ja_power)){
                const uint32_t active=kja_comp_ability::active_buffs([&](uint32_t spell){return nat::has_spell_effect(c.caster,spell);});
                if(nat::faulted||(active&(1u<<c.ja_power))){++casts_refused;reply(p,KJA_NPC_C_REFUSED_STATE,fc.fp);continue;}
            }
            if(nat::faulted){++casts_refused;reply(p,KJA_NPC_C_FAULT,fc.fp);continue;}
            const uintptr_t cr=nat::creature(c.caster);
            if(suppression_slot02(c.caster,cr)!=i||!audit_suppression02(i,c.caster,"cast_flush")){
                ++casts_refused;reply(p,KJA_NPC_C_REFUSED_STATE,fc.fp);continue;}
            if(nat::flush_round(cr))++flushes;
            p.active=true;p.t_queued=ms();p.fp_at_queue=fc.fp;p.window_ms=nat::window_ms(pk.spell)+500;
            slot[i].cast=p; // pending BEFORE the native call: L3 must pass this (caster, spell), incl. Case 9 re-entry
            const int result=nat::add_cast(c.caster,pk.spell,pk.cls,malak_duel&&pk.spell==kja_malak::Destruction357?c.caster:c.target,s.cast_direct);
            if(result<=0){slot[i].cast.active=false;++casts_refused;reply(p,uint16_t(result<0?KJA_NPC_C_FAULT:KJA_NPC_C_REFUSED_STATE),fc.fp);
                if(suppression_slot02(c.caster,cr)==i&&audit_suppression02(i,c.caster,"cast_failed")&&nat::flush_round(cr))++flushes;continue;}
            kja_forcefx::begin(slot[i].gob,slot[i].grant.generation,c.caster,pk.spell,p.sequence,ms(),p.window_ms);
            ++casts_queued;reply(slot[i].cast,KJA_NPC_C_QUEUED,fc.fp);
            if(original_throw_window(i)&&log)log("SABERTHROW01 original NPC v002 actor=%08x target=%08x row=%u seq=%u body=K2 flight=K2 in_flight=1 hits=K2_native",c.caster,c.target,pk.spell,c.sequence);
        }
        out.ack_session=casts.session;out.ack_cast=casts.sequence;
    }
    // (patch_duel55_v003): kja_endround_guard::replace. A JA-owned KOTOR I hostile with Min1HP set, in a duel ring
    // (tar_m02ae, korr_m35aa) or anywhere with [kja] duel55_broad=1, gets its user event 1003 (kja_duel55_er) where the stock
    // end-of-round script is skipped. Called from the three ScriptEndRound call sites (server thread), owned creatures only.
    bool duel55_endround(uint32_t oid){
        if(!duel55_jka_end||!k1_campaign()||!(duel55_broad||duel55_ring(module)))return false;
        if(kja_companion_native::member(oid)||!duel55_min1(nat::creature(oid)))return false;
        ++duel55_events;const uint64_t now=ms();
        if(log&&now>=duel55_log_at){duel55_log_at=now+2000;
            log("DUEL55 v003 endround_event=1003 id=%08x module=%s min1hp=1 events=%u",oid,module,duel55_events);}
        return true;
    }
    // One refusal line per creature per reason change (same reason re-logged after relog_ms.
    // 0 = only on change), npc_debug only. Same text as before so the plan_UA "not granted: <name>" counters keep working.
    bool refusal(uint32_t id,uint32_t why,float dist,int cmd,uint32_t head,int combat,uint32_t relog_ms=10000){
        testfix12l_candidate(id,skip_name(why));
        if(!s.debug||!log||!why_memo.note(id,why,ms(),relog_ms))return false;
        log("ENEMY01 candidate id=%08x not granted: %s (dist=%.1f cmd=%d head=0x%X combat=%d)",id,skip_name(why),double(dist),cmd,head,combat);
        return true;
    }
    // me around"). His log: Carth 28 to 39 m away all session with commandable=0 and an empty action queue; the save he started from
    // already has Commandable=0 on Carth (1 on Bastila). KOTOR I party members stay K2-driven, and the companion heartbeat only orders
    // "follow the leader" for a commandable member. A scene that locks a companion queues its own unlock; a locked member with
    // nothing queued cannot unlock itself. consider only reaches the candidates in live action play (no scene, dialogue, menu.
    // pause or load), so after 4 s of that state further than 5 m from the leader the lock is lifted; K2's own scripts do the rest.

    struct PartyCmd50{uint32_t id=nat::OBJECT_INVALID;uint64_t since=0,done=0;}partycmd50[4];unsigned partycmd50_count=0;
    void partycmd50_watch(uint32_t id,float dist){
        PartyCmd50* w=nullptr;for(auto& x:partycmd50)if(x.id==id){w=&x;break;}
        if(!w){for(auto& x:partycmd50)if(!x.since){w=&x;break;}if(!w)return;*w=PartyCmd50{};w->id=id;}
        nat::Facts f{};
        const bool stuck=std::isfinite(dist)&&dist>5.f&&nat::facts(id,f,false)&&f.hp>0&&f.area==area&&!f.commandable&&
            f.head==kja_npc_core::HEAD_EMPTY&&f.dialog_owner==nat::OBJECT_INVALID;
        if(!stuck){w->since=0;return;}
        if(!w->since){w->since=ms();return;}
        if(ms()-w->since<4000||(w->done&&ms()-w->done<10000))return;
        const bool ok=nat::set_commandable(id);w->done=ms();w->since=0;++partycmd50_count;
        if(log)log("PARTYCMD50 unlock id=%08x ok=%d dist=%.1f count=%u (party member not commandable, nothing queued, no scene)",id,int(ok),double(dist),partycmd50_count);
    }
    void consider(const kja_cb_k2& cb){
        Gates g{};g.takeover=enabled&&s.takeover;if(!g.takeover)return;
        g.module=module_ok();g.requested=in.requested;g.action=in.action;
        g.cb_active=(cb.flags&KJA_CB_ENABLED)&&(cb.flags&KJA_CB_NATIVE_DAMAGE);g.faulted=faulted;g.disabled=owner.disabled;
        g.scripted=in.scripted||in.loading||in.gui||in.paused||!in.focus;
        if(!g.module||!g.requested||!g.action||!g.cb_active||g.faulted||g.disabled||g.scripted){
            if(testfix12l_diagnostics)for(uint32_t k=0;k<cb.entity_count&&k<KJA_CB_ENTITIES;++k)
                testfix12l_candidate(cb.entities[k].object_id,!g.module?"candidate:module":!g.requested||!g.action?"candidate:live_off":!g.cb_active?"candidate:combat_inactive":g.faulted||g.disabled?"candidate:fault_or_disabled":"candidate:scene_pause_focus");
            return;
        }
        nat::Facts pf{};if(!nat::facts(player,pf,false))return;
        const int32_t follow_lag=int32_t(in.follow_ja_frame-peer.ja_frame);
        if(comp13n_live()&&in.follow_ground&&follow_lag>=-1&&follow_lag<=1&&
            (peer.reserved[2]&kja_compfollow_wire::TrailClear)&&
            kja_comp13n::dist(follow_point(pf.feet),follow_point(in.follow_feet))<=.85f)
            compfollow_recovery.observe(area,player,follow_point(in.follow_feet),ms());
        if(area!=why_area){why_area=area;why_memo.clear();} // Ids are per area
        // Sort snapshots by allies, distance, then stable ID. Snapshot enumeration is not priority.
        uint32_t order[KJA_CB_ENTITIES]{};uint32_t count=std::min(cb.entity_count,uint32_t(KJA_CB_ENTITIES));
        auto priority=[&](const kja_cb_entity& e){const float x=e.feet.x-pf.feet.x,y=e.feet.y-pf.feet.y,z=e.feet.z-pf.feet.z;
            return kja_droid::Priority{e.object_id,std::isfinite(x*x+y*y+z*z)?std::sqrt(x*x+y*y+z*z):1e9f,(e.flags&kja_companion::Party)!=0};};
        const bool enabled07=kja_eai06::cfg.enabled&&kja_eai06::cfg.enemyai07.enabled;
        if(rotation07.area!=area||rotation07.host!=cb.host_epoch){rotation07.reset(area,cb.host_epoch);for(auto& h:handover07)h=Handover07{};}
        for(uint32_t k=0;k<count;++k)order[k]=k;
        std::sort(order,order+count,[&](uint32_t a,uint32_t b){return kja_droid::before(priority(cb.entities[a]),priority(cb.entities[b]));});
        for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(owning(owner.slot[i].state)){nat::Facts f{};
            if(nat::facts(owner.slot[i].object_id,f,false)){const float x=f.feet.x-pf.feet.x,y=f.feet.y-pf.feet.y,z=f.feet.z-pf.feet.z;
                slot[i].distance=std::sqrt(x*x+y*y+z*z);}}
        if(enabled07){
            std::sort(order,order+count,[&](uint32_t a,uint32_t b){
                auto rank=[&](const kja_cb_entity& e){const auto p=priority(e);return kja_e07::Rank{p.id,p.distance,p.ally,p.distance<=s.engage_range,
                    kja_e07::danger(e.weapon_class)};};return kja_e07::before(rank(cb.entities[a]),rank(cb.entities[b]));});
            for(int i=0;i<int(KJA_NPC_SLOTS);++i)rotation07.observe(i,owner.slot[i].object_id,owner.slot[i].owner_epoch,
                owning(owner.slot[i].state)&&kja_stun::held(slot[i].effects.mask),ms());
        }
        for(uint32_t k=0;k<count;++k){
            const kja_cb_entity& e=cb.entities[order[k]];
            if(!kja_cb::valid(e)||e.object_id==player||owner.find(e.object_id)>=0)continue;
            if(hk47tactic_scope() && (e.flags&kja_companion::Party) &&
               hk47_party(nat::creature(e.object_id),e.object_id))continue;
            if((droid53_abilities||kja_eai06::cfg.enemyai08.enabled)&&devices08.blocks(e.object_id,e.generation,ms()))continue;
            if(hk47_blocks(e.object_id,e.generation))continue; // Preserve the native item action after release.
            if(mdbh_blocks(e.object_id,e.generation))continue; // native item/pull lease
            const float ex=e.feet.x-pf.feet.x,ey=e.feet.y-pf.feet.y,ez=e.feet.z-pf.feet.z,d2=ex*ex+ey*ey+ez*ez; // cheap pre-filter, no native reads
            const bool ally=(e.flags&kja_companion::Party)!=0;
            const bool summon50=ally&&kja_companion_native::summon_saber_tag(nat::creature(e.object_id));
            const bool k1=k1_campaign();
            if(k1&&!summon50&&(ally||kja_companion_native::member(e.object_id))){
                partycmd50_watch(e.object_id,std::sqrt(d2));
                // The K1 party stays native,
                // but the COMPFOLLOW01 rejoin (out-of-view placement on the leader's trail) now runs for it as it does in KOTOR II.
                if(!k1ally50_takeover){ // Only with [kja] k1_party_takeover=0 does the K1 party stay native
                {nat::Facts joinf{};if(comp13n_live()&&nat::facts(e.object_id,joinf,false))(void)comp13n_recover(e.object_id,-1,joinf);}
                testfix12l_candidate(e.object_id,"candidate:k1_native_party");continue;}
            }
            // Every early skip below is named through refusal (was a silent continue).
            if((e.flags&kja_companion::Party)&&comp13n_live()){
                nat::Facts candidate{};
                if(nat::facts(e.object_id,candidate,false)&&comp13n_recover(e.object_id,-1,candidate))continue;
            }
            if((e.flags&kja_companion::Party)&&kja_follow61::find(e.object_id)){ // Handed back to K2 follow; wait until close
                auto* f61h=kja_follow61::find(e.object_id);const float f61_d=std::sqrt(d2);const uint64_t f61_age=ms()-f61h->since;
                if(f61_d<=kja_comp13n::cfg.follow61_regrant_m||f61_age>=kja_comp13n::cfg.follow61_hold_ms){
                    if(log)log("FOLLOW61 v001 regrant id=%08x gap_m=%.2f after_ms=%llu why=%s from_m=%.2f",e.object_id,double(f61_d),
                        (unsigned long long)f61_age,f61_d<=kja_comp13n::cfg.follow61_regrant_m?"close":"timeout",double(f61h->from));
                    f61h->id=0u;
                }else{if(log&&ms()-f61h->log>=2000){f61h->log=ms();log("FOLLOW61 v001 hold id=%08x gap_m=%.2f",e.object_id,double(f61_d));}continue;}
            }
            if(d2>s.grant_range*s.grant_range){refusal(e.object_id,W_OUT_OF_RANGE,std::sqrt(d2),-1,HEAD_EMPTY,-1,0);continue;}
            if(!kja_stealth_runtime::can_own(cb,e.object_id,ally)){++kja_stealth_runtime::refused;testfix12l_candidate(e.object_id,"candidate:stealth_knowledge");continue;}
            if(ally&&(!allies||!peer_fresh||peer.reserved[0]!=kja_companion::Capability||
               !(summon50?kja_companion_native::summon_saber_ally(e.object_id,player):kja_companion_native::member(e.object_id)))){
                refusal(e.object_id,W_ALLY_GATE,std::sqrt(d2),-1,HEAD_EMPTY,1);continue;}
            Candidate c{};c.id=e.object_id;c.in_snapshot=true;c.alive=e.hp>0;
            c.hostile=!k1||summon50||(k1ally50_takeover&&ally)||nat::is_enemy(e.object_id,player); // Allies as in KOTOR II
            if(!c.hostile){testfix12l_candidate(e.object_id,"candidate:k1_nonhostile");continue;}
            if(k1&&!k1_body(nat::creature(e.object_id))){
                testfix12l_candidate(e.object_id,"candidate:k1_no_body");continue;
            }
            nat::Facts f{};if(!nat::facts(e.object_id,f,false)){refusal(e.object_id,W_NO_FACTS,std::sqrt(d2),-1,HEAD_EMPTY,-1);continue;}
            if(f.hp<=0){refusal(e.object_id,W_DEAD,std::sqrt(d2),f.commandable,f.head,f.combat_state,0);continue;}
            const auto sion_decision=kja_sion01_native::inspect(e.object_id,f.hp,module);
            if(sion_decision!=kja_sion01::Floor::none){
                if(sion_decision==kja_sion01::Floor::start)kja_sion01_native::revive(e.object_id);
                continue; // no regrant during the native revival, including after its heal
            }
            const auto reoffer=!ally&&dominion_lease_offer?
                dominion_lease_offer(e.object_id,e.generation,f):LoadoutOffer::ordinary;
            const bool loadout_reoffer=reoffer!=LoadoutOffer::ordinary;
            c.commandable=reoffer==LoadoutOffer::choked?1:f.commandable;c.dialog_owner=f.dialog_owner;c.head=f.head;c.combat_state=ally?1:f.combat_state;
            c.scripted_queue=f.scripted_queue;
            const float ox=f.feet.x-pf.feet.x,oy=f.feet.y-pf.feet.y,oz=f.feet.z-pf.feet.z;c.distance=std::sqrt(ox*ox+oy*oy+oz*oz);
            kja_loadout load{};int profile=-1;
            uint32_t classes[8]{};const int nclasses=nat::classes(e.object_id,classes,8);
            char tag[32]{};kja_companion_native::tag(e.object_id,tag);
            if(scene_admit&&!scene_admit(module,tag))continue;
            const auto malak=malak_scope(e.object_id,f,ally,tag);
            const bool malak_duel=malak!=kja_malak::Fight::none;
            if(malak_duel&&f.hp>0&&malak_fix357(e.object_id))continue; // The numbers changed; look again next frame
            const auto boss=k1boss_scope(e.object_id,f,ally,tag);
            // The hangar fight is JKA too; its own scene ends it.
            if(boss!=kja_k1boss::Fight::none&&(!k1boss_killable(nat::creature(e.object_id),boss==kja_k1boss::Fight::calo_hangar)
               ||!nat::is_enemy(e.object_id,player)||f.head==0x0F))continue;
            if(malak_duel&&(kja_malak::native_hp_window(malak,f.hp,f.max_hp)||f.head==0x0F))continue;
            char label[128]{};kja_droid_native::appearance_label(nat::creature(e.object_id),label);
            // These exact new identities fight using stock K2 AI until pack contact is qualified.
            {char klorModel[33]{};const uintptr_t klorBody=nat::creature(e.object_id);
             if(kja_dm01_k2::model_of(klorBody,klorModel)&&kja_klork2::native_identity(unsigned(kja_dm01_k2::appearance_row(klorBody)),label,klorModel,tag,k1_campaign())){
                if(refusal(e.object_id,E_PROFILE,c.distance,c.commandable,c.head,c.combat_state)&&log)
                    log("KLORK2 native_ai_retained=1 id=%08x appearance=%d model=%s tag=%s pack_brain=0",e.object_id,kja_dm01_k2::appearance_row(klorBody),klorModel,tag);
                continue;
             }}
            // Exact current unqualified Souls body stays with native K2.
            // No JA grant/clear/flush/suppression or humanoid brawler fallback.
            if(!_stricmp(label,"KJA_Creature_Borhek_S2_Current")&&!_stricmp(tag,"KJA_S2_OWNED")){
                char nativeModel[33]{};const bool identity=kja_dm01_k2::model_of(nat::creature(e.object_id),nativeModel)&&!_stricmp(nativeModel,"c_borhek");
                if(refusal(e.object_id,E_PROFILE,c.distance,c.commandable,c.head,c.combat_state)&&log)
                    log("BORHEK_NATIVE01 id=%08x label=%s model=%s identity=%d native_ai_retained=1 showcase_ready=0",e.object_id,label,nativeModel,int(identity));
                continue; // missing/wrong model also never falls through to a humanoid grant; remains a held test entry
            }
            bool loaded57=nat::loadout(e.object_id,load);
            // A generic bounty hunter is fitted with the NPC wrist devices first (HEAVY57 then sees the wrist gear).
            if(loaded57&&!ally&&boba57_arm(e.object_id,label,tag,"jka"))loaded57=nat::loadout(e.object_id,load);
            // A hostile blaster trooper may take a heavy repeater before its profile is chosen (rolled once per area).
            if(loaded57&&!ally&&heavy57_arm(e.object_id,label,tag,load,"jka"))loaded57=nat::loadout(e.object_id,load);
            if(loaded57){
                if(!ally&&npcr_wait_for_item(e.object_id,e.generation,load))continue;
                profile=summon50?(summon50_loadout(load)?summon50_profile:-1):
                    kja_enemy_cfg::select_profile(actor_config(e.object_id,ally),load.right.weapon_class,load.left.weapon_class,tag,classes,nclasses,label);
                if(ally&&profile<0&&!summon50)profile=comp55_default(e.object_id,load.right.weapon_class,load.left.weapon_class,tag,classes,nclasses,label);
                if(!ally)profile=kja_eai06::select_profile(cfg,kja_eai05_k2::rt.cfg,
                    unsigned(kja_dm01_k2::appearance_row(nat::creature(e.object_id))),load.right.weapon_class,load.left.weapon_class,tag,classes,nclasses,label);
                if(!ally&&!kja_eai05_k2::rt.enabled&&profile>=0&&kja_dm01_k2::rt.legacy_refused(e.object_id,label,cfg.profiles[profile],load))profile=-1; // DROIDMELEE01 legacy G0
                // Non-humanoids never take a humanoid melee profile (brawler/melee_*); label first, then live loadout.
                if((!ally||kja_tame_native::member(e.object_id))&&kja_eai05_k2::rt.enabled){bool defer5=false; // Per-frame budget of uncached decisions (perf)
                    const auto d5=kja_eai05_k2::rt.decide(e.object_id,label,tag,load,cb,cfg,profile,f.feet.x,f.feet.y,f.feet.z,ms(),false,&defer5);
                    if(defer5)continue;
                    if(!ally&&(nat::is_enemy(e.object_id,player)||nat::is_enemy(player,e.object_id))){
                        kja_eai05_cfg::Facts f06;strncpy_s(f06.label,label,_TRUNCATE);kja_eai05_cfg::set_hands(f06,load.right.weapon_class,load.left.weapon_class);
                        kja_eai06::audit(area,e.object_id,unsigned(kja_dm01_k2::appearance_row(nat::creature(e.object_id))),module,tag,f06,d5,log);
                    }
                    if(d5.kind==kja_eai05_cfg::D_KEEP_K2)profile=-1;else if(d5.kind==kja_eai05_cfg::D_BRAIN)profile=kja_eai05_k2::rt.brain_profile;
                    else if(d5.kind==kja_eai05_cfg::D_RANGED)profile=d5.profile;}}
            if(!ally&&profile>=0&&kja_lethality::melee.k2_fallback&&keep_k2_melee(e.object_id,label,cfg.profiles[profile]))profile=-1;
            c.profile=profile>=0;
            if(enabled07&&!ally&&c.profile&&reoffer!=LoadoutOffer::choked&&kja_stun::held(read_effects(nat::creature(e.object_id))))continue;
            const auto& p=(actor_config(e.object_id,ally)).profiles[profile>=0?profile:0];
            if(malak_duel&&(!c.profile||p.ranged||p.melee||!kja_appear::active()
                ||(load.right.weapon_class!=KJA_W_SABER&&load.right.weapon_class!=KJA_W_SHORT)
                ||load.left.weapon_class!=KJA_W_NONE))continue;
            if(boss!=kja_k1boss::Fight::none&&(!c.profile||!kja_k1boss::hands(boss,load)
               ||p.melee||p.ranged==(boss==kja_k1boss::Fight::bandon)||!kja_appear::active()))continue;
            // Defer only while a native item/cast action is at the head (native_defer_actions.
            // 0x2E/0x0F). cast_keep (0x3F combat, move/facing heads) silently vetoed every mining droid/HK in combat.
            const auto candidateKind07=kja_eai06::kind(unsigned(kja_dm01_k2::appearance_row(nat::creature(e.object_id))));
            const bool nativeMachine07=enabled07&&!ally&&p.ranged&&(candidateKind07==kja_eai06::Droid||
                candidateKind07==kja_eai06::Floating||candidateKind07==kja_eai06::Turret||kja_e07::hk_body(label)||(kja_d13_bridge::enabled&&kja_d13::select(unsigned(kja_dm01_k2::appearance_row(nat::creature(e.object_id))),label)));
            if(c.profile&&(p.native_items||nativeMachine07)&&(kja_droid::item_head(f.head)||cfg.lists.native_defer.has(f.head))){
                refusal(e.object_id,W_NATIVE_DEFER,c.distance,c.commandable,c.head,c.combat_state);continue;}
            // Never evict for a gun whose BLASTER01 backend cannot actually grant.
            if(c.profile&&p.ranged&&(!kja_blaster_native::enabled||kja_blaster_native::faulted)){
                refusal(e.object_id,W_RANGED_BACKEND,c.distance,c.commandable,c.head,c.combat_state);continue;}
            uintptr_t gob=0;const bool mapped=c.profile&&!kja_appear::active()&&probe_map(e.object_id,gob);
            kja_droid::body_policy(c.profile?p.body_mode:0,mapped,s.require_pose_map,s.allow_transform_only,c.pose_map,c.allow_transform_only);
            c.require_pose_map=s.require_pose_map;
            if(kja_appear::active()&&c.profile){
                const auto resolved=appearance(e.object_id,p,actor_config(e.object_id,ally),summon50?summon50_type:nullptr);
                if((malak_duel&&(resolved.tier!=kja_appear::Tier::exact||resolved.model!="n_darthmalak"))
                    ||(boss!=kja_k1boss::Fight::none&&(resolved.tier!=kja_appear::Tier::exact
                       ||resolved.model!=(boss==kja_k1boss::Fight::bandon?"n_darthband":"n_calonord")))
                    ||!kja_appear::qualify(c,resolved)){ // Memoised (was an APPEAR01 refuse line every frame under debug)
                    if(refusal(e.object_id,W_APPEAR,c.distance,c.commandable,c.head,c.combat_state))kja_appear::diagnostic(resolved);continue;}
                kja_appear::candidate_diagnostic(resolved);
            }
            // npc_max_owned is now the TOTAL shared budget (1..7). No unused ally reservation.
            const int cap=int(s.max_owned);int free_slot=owner.free_slot(s.max_owned);
            c.slot_free=true;c.backoff=!loadout_reoffer&&owner.backoff.active(e.object_id,ms());
            bool qualified_transform=false;
            const bool would_grant=eligible(g,c,cfg.lists.release,s.grant_range,s.engage_range,qualified_transform)==E_OK;
            if(free_slot<0&&s.slot_pressure&&would_grant&&!loadout_reoffer){
                kja_droid::Priority priorities[KJA_NPC_SLOTS]{};bool casting[KJA_NPC_SLOTS]{};
                for(int j=0;j<cap;++j){priorities[j]={owner.slot[j].object_id,slot[j].distance,kja_companion::ally(slot[j].grant)};
                    casting[j]=slot[j].cast.active||(slot[j].effects.mask&(KJA_NPC_E_KNOCKDOWN|kja_stun::hold_bits));}
                int victim=-1;const char* why07="priority";
                if(enabled07){
                    kja_e07::Member members07[KJA_NPC_SLOTS]{};
                    for(int j=0;j<cap;++j){auto& m=members07[j];nat::Facts of{};
                        const bool have=nat::facts(owner.slot[j].object_id,of,false);
                        m.rank={priorities[j].id,priorities[j].distance,priorities[j].ally,have&&of.combat_state!=0,
                            kja_e07::danger(slot[j].grant.right.weapon_class,(slot[j].grant.flags&KJA_NPC_G_BOSS)!=0)};
                        m.alive=have&&of.hp>0;m.held=kja_stun::held(slot[j].effects.mask);m.held_since=rotation07.held_since[j];
                        m.casting=!have||slot[j].cast.active||nm_windup(j)||of.scripted_queue||
                            (slot[j].effects.mask&KJA_NPC_E_KNOCKDOWN)!=0;
                    }
                    const kja_e07::Rank incoming07{e.object_id,c.distance,ally,f.combat_state!=0,
                        kja_e07::danger(load.right.weapon_class,(p.arch_default==kja_enemy_cfg::A_BOSS))};
                    if(ally||nat::is_enemy(e.object_id,player)||nat::is_enemy(player,e.object_id))
                        victim=kja_e07::victim(owner,members07,cap,incoming07,ms(),kja_eai06::cfg.enemyai07);
                    if(victim>=0)why07=!members07[victim].alive?"dead":members07[victim].held?"long_stun":"priority";
                }else victim=kja_droid::victim(owner,priorities,casting,cap,{e.object_id,c.distance,ally},ms(),cfg.slot_min_owned_ms,cfg.slot_distance_margin_m);
                if(victim>=0){
                    if(enabled07){handover07[victim]={owner.slot[victim].object_id,e.object_id,area,why07};
                        if(log)log("ENEMYAI07 slot handover slot=%d old=%08x new=%08x reason=%s stage=release",victim,
                            owner.slot[victim].object_id,e.object_id,why07);}
                    release(victim,KJA_NPC_R_PRESSURE);++pressure_releases;
                }
            }
            c.slot_free=free_slot>=0;
            bool transform_only=false;
            const Ineligible why=eligible(g,c,cfg.lists.release,s.grant_range,s.engage_range,transform_only);
            if(why!=E_OK){ // Per-id memo (was one global last_ineligible)
                if(c.distance<=s.grant_range)refusal(e.object_id,uint32_t(why),c.distance,c.commandable,c.head,c.combat_state);
                continue;
            }
            why_memo.forget(e.object_id); // A refusal after this grant/release logs again
            grant(free_slot,e.object_id,e.generation,profile,transform_only,c.distance,ally,loadout_reoffer);
            if(nat::faulted)return;
        }
    }
    // after CB01: range/hostility, effects, HP drops, player profile, publish ----
    void post_combat(const kja_cb_k2& cb){
        if(GetCurrentThreadId()!=thread||!frame_ok)return;
        stamp();
        testfix12l_watch(); // read-only bounded follow-up, including actors absent from the CB01 snapshot
        for(int i=0;enabled&&i<int(KJA_NPC_SLOTS);++i){ // Player + empty grants still publish
            if(!owning(owner.slot[i].state)||faulted)continue;
            SlotRt& r=slot[i];const uint32_t id=owner.slot[i].object_id;
            const uintptr_t c=nat::creature(id);if(!same_grant_body(i,c))continue;
            nat::Facts f{};if(!nat::facts(id,f,true))continue;
            if(malak_native_window(i,f)||sion_floor(i,f))continue; // immediately after CB01 damage, before death/hostility/pose
            if(f.hp<=0){r.grant.hp=f.hp;release(i,KJA_NPC_R_DEATH,false,{"hp,last_damager",f.hp,f.last_damager},
                DroidChurnSite::here(),"post_combat_hp");continue;}
            if(owner.slot[i].state==KJA_NPC_OWNED&&(cb.flags&KJA_CB_ENABLED)){
                if(!snapshot_entity(cb,id)){
                    if(++r.missing>=15){if(log)log("ENEMY01 slot=%d id=%08x absent from CB01 list %u frames feet=(%.2f,%.2f,%.2f)",i,id,r.missing,f.feet.x,f.feet.y,f.feet.z);
                        release(i,KJA_NPC_R_RANGE);continue;}
                }else r.missing=0;
                if(kja_companion::ally(r.grant)){
                    if(!ally_member(id,r)||id==cb.player_id){release(i,KJA_NPC_R_HOSTILITY);continue;}
                }else if(!nat::is_enemy(id,player)&&!nat::is_enemy(player,id)){release(i,KJA_NPC_R_HOSTILITY);continue;}
            }
            sample_slot(i,c);
            if(r.droidlive53_family&&f.hp<r.grant.hp)r.grant.hp_drop_source=f.last_damager;
            if(r.hp.update(f.hp,r.explained,f.last_damager)){r.grant.hp_drop_sequence=r.hp.sequence;r.grant.hp_drop_amount=r.hp.amount;
                r.grant.hp_drop_source=r.hp.source;if(s.debug&&log)log("ENEMY01 hp_drop slot=%d amount=%d source=%08x seq=%u",i,r.hp.amount,r.hp.source,r.hp.sequence);}
            r.explained=0;r.grant.hp=f.hp;r.grant.max_hp=f.max_hp;r.grant.fp=f.fp;r.grant.max_fp=f.max_fp;
        }
        fault_check("post_combat");
        // Player profile (design 6.2): the same saber_skill as the NPCs.
        if(cb.host_epoch!=player_rev_epoch){player_rev_epoch=cb.host_epoch;player_effects.revision=0;}
        if(player!=NONE&&!faulted&&(frame%30==0||!player_profile)){player_profile=true;
            uint16_t wanted[96]{};int nw=0;for(int k=0;k<cfg.def_feats.n&&nw<38;++k)wanted[nw++]=uint16_t(cfg.def_feats.key[k]);
            for(int k=0;k<cfg.off_feats.n&&nw<38;++k)wanted[nw++]=uint16_t(cfg.off_feats.key[k]);
            uint16_t owned[40]{};const int no=nat::feats(player,wanted,nw,owned,40);player_level=uint32_t(nat::level_of(player));
            player_def=kja_enemy_cfg::saber_skill(cfg.def_feats,cfg.def_levels,player_level,owned,no);
            player_off=kja_enemy_cfg::saber_skill(cfg.off_feats,cfg.off_levels,player_level,owned,no);
        }
        sample_player(cb.player_id,in.requested&&in.action&&!in.loading&&!in.scripted);
        if(faulted||nat::faulted)player_effects.update(0);
        fault_check("player");
        out.reserved[0]=allies?kja_companion::Capability:0;
        out.reserved[1]=allies&&kja_companion_native::solo();out.reserved[2]=allies?kja_companion_native::follow_cm():0;
        // Reserved[3] = per-slot party nibbles (kja_follow::slot_bits: bits 0-1 member
        // index, bit 2 mirrored) for the JA trail controller; 0 = unknown (JA nearest-slot fallback).
        {uint32_t w=0;for(int i=0;allies&&i<int(KJA_NPC_SLOTS);++i)if(owning(owner.slot[i].state)&&kja_companion::ally(slot[i].grant))
            w=kja_follow::with_slot_bits(w,unsigned(i),slot[i].party_bits);out.reserved[3]=w;}
        // Text follow_cm -> range_cm (it is the party range, not the ally radius; nothing greps it).
        if(allies&&(out.reserved[1]!=comp_solo||out.reserved[2]!=comp_follow_cm)){comp_solo=out.reserved[1];comp_follow_cm=out.reserved[2];
            if(log)log("COMP01 solo=%d range_cm=%u",int(comp_solo),comp_follow_cm);} // Telemetry on change only
        out.host_epoch=cb.host_epoch;out.qpc=now_qpc;out.area_id=area;out.player_id=player;out.k2_frame=frame;
        out.flags=KJA_NPC_K_ACTIVE_BUFFS|(enabled&&!faulted&&!owner.disabled?KJA_NPC_K_ENABLED:0)|(s.force?KJA_NPC_K_FORCE:0)
            |(s.player_levels?KJA_NPC_K_PLAYER_LEVELS:0)|(faulted?KJA_NPC_K_FAULTED:0)
            |(owner.disabled?kja_npclease141::Quarantine:0);
        out.flags|=droid53_behavior;
        out.flags|=droidlive53_control;
        if(droidclose53_on && droidai53_on)out.flags|=0x8000u;
        if(droidai53_on)out.flags|=kja_droidai53::Enabled;
        out.player.level=player_level;out.player.saber_defense=player_def;out.player.saber_offense=player_off;
        out.player.spskill=cfg.spskill;out.player.effects=player_effects.mask;out.player.effects_revision=player_effects.revision;
        // JA lethality levers (K2 parry, exact aim, lead) in the frozen profile's spare byte 7.
        out.player.reserved8=kja_lethality::ja_bits(kja_lethality::cfg);
        npcr_frame(); // May release an old weapon grant before publication.
        out.grant_count=owner.count();out.ack_session=casts.session;out.ack_cast=casts.sequence;
        for(int i=0;enabled&&!faulted&&i<int(KJA_NPC_SLOTS);++i)if(owning(owner.slot[i].state)&&kja_eai05::tagged(slot[i].grant)){
            kja_eai05_k2::rt.refresh(i,slot[i].grant,ms(),player,player_level);}
        for(int i=0;enabled&&!faulted&&i<int(KJA_NPC_SLOTS);++i)kja_eai05_k2::rt.status(i,ms()); // per-slot status + the k2 perf line
        if(grant_filter)for(int i=0;i<int(KJA_NPC_SLOTS);++i)grant_filter(i,slot[i].grant); // Duel bits (melee grants only)
        for(int i=0;i<int(KJA_NPC_SLOTS);++i){owner.publish(i,slot[i].grant);out.grants[i]=slot[i].grant;
            auto& r=slot[i];
            if(owning(owner.slot[i].state)&&r.droidlive53_family) {
                out.grants[i].k2_defense=kja_droidlive::stamp(r.grant.k2_defense,r.droidlive53_family);
                if (const auto word=droidtac53_word(r)) {
                    const auto anim=droidanim53_word(i);
                    out.grants[i].k2_defense=(out.grants[i].k2_defense&(anim?0xf0000000u:0xf000ffffu))|
                        word|anim|droidai53_ack(i);
                }
                if(r.droidlive53_tell.at)out.flags|=kja_droidlive::Tell(unsigned(i));
            }
            out.grants[i].effects=kja_stasis13k::publish(out.grants[i].effects,s.helpless_freeze); }
        nm_frame();
        kja_mdcomp13s1::publish(out); // after current grants, before seqlock publication
        kja_npc::write(mapping.data->k2,out);
        kja_eai05_k2::rt.motion_publish(out.grants);
        // (c008 A6): with grants the status line is unchanged (every 120 frames). With none (npc_debug only) it
        // prints when the grant count drops to 0 and then once per 30 s.
        static uint32_t log08_count=~0u;static uint64_t log08_idle_ms=0;
        const bool log08_print=frame%120==0&&log&&(out.grant_count||(s.debug&&(out.grant_count!=log08_count||now_ms-log08_idle_ms>=30000)));
        if(log08_print){log08_count=out.grant_count;if(!out.grant_count)log08_idle_ms=now_ms;}
        if(log08_print)kja_dm01_k2::rt.status(); // (only with [kja] capability)
        if(log08_print&&s.debug&&now_ms-enemysweep09_status_at>=5000){
            enemysweep09_status_at=now_ms;
            for(int i=0;i<int(KJA_NPC_SLOTS);++i){
                if(!owner.owns(owner.slot[i].object_id)||!kja_e09::native_round(slot[i].grant))continue;
                const uint32_t id=owner.slot[i].object_id;const uintptr_t c=nat::creature(id);nat::Facts f{};
                const bool facts=nat::facts(id,f,false)&&f.valid&&f.area==area;
                log("ENEMYAI09 native_state id=%08x slot=%d allowed_now=%d owner_state=%u echo=%d facts=%d hp=%d head=0x%X combat=%d commandable=%d paused=%d gui=%d focus=%d loading=%d scripted=%d source=gate_snapshot not_round_result=1",id,i,int(native09_allowed(c)),unsigned(owner.slot[i].state),int(slot[i].active_echo),int(facts),facts?f.hp:-1,facts?unsigned(f.head):~0u,facts?int(f.combat_state):-1,facts?int(f.commandable):-1,int(in.paused),int(in.gui),int(in.focus),int(in.loading),int(in.scripted));
            }
        }
        if(log08_print){
            log("ENEMYAIFIX02 status orphan=%llu total=%llu",
                static_cast<unsigned long long>(suppression_audit02.orphan),
                static_cast<unsigned long long>(suppression_audit02.total));
            log("ENEMY01 status slots=%u endround_skipped=%u flushes=%u attack_refused=%u round_suppressed=%u cast_refused=%u "
                "item_refused=%u sweep_clear=%u sweep_release=%u rolls_in=%u rolls_out=%u kicks=%u casts=%u/%u torn=%u faults=%u grants=%u releases=%u pressure=%u native_items=%u native_fire=%u native_clips=%u",
                out.grant_count,kja_endround_guard::skipped,flushes,attack_refused,round_suppressed,kja_cast_gate::refused,
                kja_item_hooks::refused(),sweep_clear,sweep_release,rolls_in,rolls_out,kicks,casts_queued,casts_refused,torn,nat::faults,owner.grants,owner.releases,pressure_releases,native_item_handoffs,native_fire_events,native_anim_plays);
        }
    }
    static constexpr bool slam270b_k1 = true;
    #include "slam270b_enemy_v001.inl"
    // render path (Rule R in every entry) ----
    bool resolve(int i,uintptr_t& c,uintptr_t& cc,uintptr_t& gob){
        c=nat::creature(owner.slot[i].object_id);cc=0;gob=0;
        if(!same_grant_body(i,c))return false;
        cc=nat::client_creature(c);const uintptr_t g=nat::gob_of(cc);SlotRt& r=slot[i];
        const Resolve rr=rule_r(c,g,g&&(g==r.gob||(gob_match&&gob_match(g,nat::client_pos(cc)))),r.gob);
        if(rr==RR_WAIT)return false;
        const auto liveBody=kill364::lookup?kill364::lookup(owner.slot[i].object_id):kill364::Body{};
        if(!liveBody.actor || liveBody.actor!=r.identity02 || liveBody.actor!=c || liveBody.client!=cc ||
           liveBody.area!=area || liveBody.gob!=g || !g || !liveBody.root || !liveBody.model || liveBody.generation!=r.grant.generation){
            if(r.gob)kill364::refused("render_resolve",r.renderBody364,"body_changed");
            drop_handles(i);return false;
        }
        if(rr==RR_REBUILD || !kill364::same_body(r.renderBody364,liveBody)){
            if(r.gob)drop_handles(i); // A first bind has no retired body or receiver to discard.
            r.gob=g;r.renderBody364=liveBody;
        }
        if(kja_appear::active()){
            const auto& policy=kja_companion::ally(r.grant)?ally_cfg:cfg;
            auto resolved=appearance(owner.slot[i].object_id,policy.profiles[r.profile],policy,r.grant.npc_type);
            if(!resolved.ok()||resolved.stamp!=r.appear_stamp||((resolved.map==nullptr)!=r.transform_only)){
                // Forget stale handles before release; never restore an old equipment/area tree.
                r.arms.forget();r.pose.arms_on=false;r.loco={};r.pose.blend=1.f;r.pose.drop();r.draw.drop();r.nattach=0;
                release_loadout(i,!resolved.ok()?"render_appearance_unresolved":
                    resolved.stamp!=r.appear_stamp?"render_appearance_stamp":"render_map_tier",c);
                return false;
            }
        }
        gob=g;return true;
    }
    void gob_quat(float yaw,float q[4])const{const float a=(yaw+gob_yaw_offset)*.5f;q[0]=std::cos(a);q[1]=0.f;q[2]=0.f;q[3]=std::sin(a);}

    void arms_render(int i,uintptr_t gob,bool hold,bool pose_allowed){
        auto& r=slot[i];auto& a=r.arms;
        if(!s.npc_arms&&!a.lease.active)return;
        kja_npc_arms::Native native{gob,&r.pose.cache};
        if(hold){a.tick(native,false,true,ms());return;}
        a.fade_ms=s.npc_fade_ms;a.fire_ms=s.npc_fire_ms;
        if(!peer_fresh||in.loading||in.scripted||r.status.object_id!=r.grant.object_id||
           r.status.generation!=r.grant.generation||r.status.owner_epoch!=r.grant.owner_epoch||
           owner.slot[i].object_id!=r.grant.object_id||owner.slot[i].owner_epoch!=r.grant.owner_epoch){
            a.forget();r.pose.arms_on=false;return;
        }
        const int family=kja_npc_arms::family(r.grant,s.npc_single_arms);
        // A rebuilt body can have a current Gob but an old pose tree. No native run reads or writes
        // until the pose cache matches this frame. A disconnected one-shot expires in the engine.
        if(!native.ready()){a.forget();r.pose.arms_on=false;return;}
        a.set_family(native,family);
        // t355fi K1, Canderous held the rifle aim with empty hands while holster13s1
        // had his weapon away (npc_retail_arms now refuses then; the arms fade out through the tick below).
        {const bool away=weapon_away&&weapon_away(r.grant.object_id);
         if(away!=r.arms_away_logged){r.arms_away_logged=away;
             if(log)log("COMPAIM53 arms %s id=%08x family=%d",away?"off_weapon_away":"allowed",r.grant.object_id,family);}}
        const bool advanced=family==kja_retail_blaster::Dual&&dual_pose_owns&&dual_pose_owns(i);
        if(!pose_allowed||advanced||npc_arms_interrupted(r,family)){
            a.release(native);
        }else{
            const bool on=npc_retail_arms(i,family,r.pose.ready);
            a.tick(native,on,false,ms());
        }
        r.pose.arms=a.mask(s.npc_spine);
        r.pose.arms_on=pose_allowed&&!advanced&&a.lease.active&&!a.arms_failed&&a.weight>0.f;
        if(a.arms_failed&&!r.arms_fault_logged){r.arms_fault_logged=true;
            if(log)log("BLASTAIM230 npc arms fault slot=%u id=%08x gen=%u epoch=%u step=%s keep_ja=1",
                unsigned(i),r.grant.object_id,r.grant.generation,r.grant.owner_epoch,
                kja_npc_arms::fault_step(a.fault));}
        if(a.lease.active&&a.diagnostic(ms())&&log)
            log("BLASTAIM230 npc id=%08x gen=%u epoch=%u family=%d clip=%s hand=%u confirmed=%d weight=%.3f",
                r.grant.object_id,r.grant.generation,r.grant.owner_epoch,family,a.lease.name,a.hand,int(a.confirmed),double(a.weight));
    }
    // LOCO01 is called only after resolve; native helpers independently re-resolve under SEH.
    float loco_render(int i,bool hold){
        auto& r=slot[i];auto& l=r.loco;const auto& cfg_l=locomotion.config;
        if(!cfg_l.enabled){r.pose.blend=1.f;l.policy={};l.proof={};return r.yaw;} // no native calls, including after config reload
        kja_loco::Input input;input.t=double(now_qpc)/double(freq);
        if(hold){
            if(!l.policy.have_time){l.policy.render_yaw=r.yaw;r.pose.blend=1.f;}
            if(!l.holding){l.holding=true;l.held_at=input.t;}
            return l.policy.render_yaw; // freeze weight/yaw/proof/cadence, as with the held JA pair
        }
        if(l.holding){const double dt=std::max(0.,input.t-l.held_at);
            l.policy.start+=dt;l.policy.eligible_since+=dt;l.policy.last+=dt;l.proof.advanced+=dt;l.holding=false;}
        input.allowed=in.pose&&r.pose.ready&&!in.loading&&!in.scripted&&!in.paused&&!in.gui&&
            owner.slot[i].state==KJA_NPC_OWNED&&r.status.state==KJA_NPC_JA_ACTIVE&&
            r.status.object_id==r.grant.object_id&&r.status.owner_epoch==r.grant.owner_epoch&&
            owner.slot[i].object_id==r.grant.object_id&&owner.slot[i].owner_epoch==r.grant.owner_epoch&&r.grant.hp>0&&kja_companion::ally(r.grant)&&r.active_echo&&peer_fresh&&
            locomotion.enabled(ally_cfg.profiles[r.profile].name)&&!l.fault;
        const auto flags=r.status.flags;
        input.follow=(flags&KJA_NPC_S_FOLLOW)!=0;input.torso_busy=(flags&KJA_NPC_S_TORSO_BUSY)!=0;
        input.ground=(flags&KJA_NPC_S_GROUND)!=0;input.attacking=(flags&KJA_NPC_S_ATTACKING)!=0;
        input.blocking=(flags&KJA_NPC_S_BLOCKING)!=0;input.force_anim=(flags&KJA_NPC_S_FORCE_ANIM)!=0;
        input.kicking=(flags&KJA_NPC_S_KICKING)!=0;input.knockdown=(flags&KJA_NPC_S_KNOCKDOWN)!=0;
        input.held=(flags&KJA_NPC_S_HELD)!=0;input.cast=r.cast.active;
        input.stun=kja_stun::held(r.effects.mask)||(r.effects.mask&KJA_NPC_E_KNOCKDOWN)!=0;
        input.transform_only=r.transform_only;
        const unsigned cls=kja_follow::status_loco(r.status.reserved[2]);
        input.loco=cls<=kja_follow::LOCO_OTHER?static_cast<kja_follow::LocoClass>(cls):kja_follow::LOCO_OTHER;
        input.vx=l.vx;input.vy=l.vy;input.walk_rate=l.walk_rate;input.ja_yaw=r.yaw;
        const auto old=l.policy.mode;const bool had_fault=l.fault;
        const auto gait=kja_loco::band(l.policy.gait,kja_loco::speed(input),input.walk_rate,cfg_l);
        const bool warm=kja_loco::warming(l.policy,cfg_l,input);
        if(warm&&!r.arms.lease.active)kja_loco_native::set_state(r.grant.object_id,thread,gait,l);
        // Arms are retired first. Never inspect/submit native locomotion on a hard blocker.
        if(input.allowed&&kja_loco::eligible(input)&&!r.arms.lease.active&&(warm||l.policy.w<1))
            input.confirmed=kja_loco_native::cadence_and_proof(r.grant.object_id,thread,gait,
                kja_loco::speed(input),r.pose.reposed,input.t,cfg_l,l,warm);
        kja_loco::step(l.policy,cfg_l,input);r.pose.blend=l.policy.w;
        if(l.fault&&!had_fault){++loco_faults;if(log)log("LOCO01 slot=%d native_fault; latched to JA",i);}
        if(warm&&!input.confirmed&&ms()>=l.log_ms){l.log_ms=ms()+2000;++loco_refused;
            if(log)log("LOCO01 slot=%d native_not_evaluating",i);}
        if(old!=l.policy.mode){if(l.policy.mode==kja_loco::K2)++loco_entries;
            if(log)log("LOCO01 slot=%d id=%08x mode=%s w=%.3f v=%.3f req=%u cur=%u speed=%.3f",
                i,r.grant.object_id,kja_loco::name(l.policy.mode),l.policy.w,kja_loco::speed(input),
                l.state.requested,l.cur,l.play_speed);}
        return l.policy.render_yaw;
    }
    void render(uint32_t render_frame,uintptr_t scene,uint64_t pose_now){
        if(!live()||(kja_dlgpose13s::enabled&&kja_dlgpose13s::native_control))return;stamp();
        for(int i=0;i<int(KJA_NPC_SLOTS);++i){
            SlotRt& r=slot[i];const uint32_t st=owner.slot[i].state;
            if(st!=KJA_NPC_OWNED&&st!=KJA_NPC_HOLD)continue;
            const bool hold=st==KJA_NPC_HOLD;
            if(!r.have_transform||(!hold&&!r.active_echo)){
                r.arms.forget();r.pose.arms_on=false;r.loco={};r.pose.blend=1.f;
                r.pose.owner(false,pose_now);continue;} // K2 animation shows
            uintptr_t c,cc,gob;if(!resolve(i,c,cc,gob))continue;
            const bool native_throw=original_throw_window(i);
            const bool native_whirl=(r.effects.mask&kja_forcepwr13_wire::Whirl)!=0;
            if(native_whirl)r.pose.cache.restore(); // retire only identity-qualified JA writes before native animation
            const bool held_slam_pose=slam270b_enabled&&slam270b_render(i,gob,render_frame,
                hold||native_whirl||native_throw||nm_windup(i)||r.cast.active);
            const bool droid_slam=droidslam50_render(i,c,gob,hold||native_whirl||native_throw||held_slam_pose||
                nm_windup(i)||r.cast.active||kja_e09::native_round(r.grant)||
                (dominion_render_owner&&dominion_render_owner(i))||in.loading||in.scripted||!in.requested||!in.action||!in.focus);
            const bool ranged_windup=!droid_slam&&!held_slam_pose&&!hold&&!native_whirl&&!native_throw&&!nm_windup(i)&&
                !kja_e09::native_round(r.grant)&&ranged_pose(i,gob);
            const bool grenade_windup=droid_slam||held_slam_pose||native_whirl||native_throw||nm_windup(i)||ranged_windup||kja_e09::native_round(r.grant); // native throw owns all body locals, including LightsaberHook
            const bool mix_slam=held_slam_pose && slam270b_body.peerShare>0.f;
            const bool use_peer=(!grenade_windup||mix_slam)&&!r.transform_only&&in.pose;
            r.pose.owner(use_peer,pose_now);
            if(use_peer)prepare_pose(i,hold);
            arms_render(i,gob,hold,!grenade_windup);
            float render_yaw=loco_render(i,hold);
            if(held_slam_pose){
                r.pose.blend=slam270b_body.peerShare;
                // Legacy CHOKE1START.. CHOKE3 packets may still be buffered on the ownership edge.
                const auto choke=[](int anim){return anim>=1318&&anim<=1322;};
                if(!mix_slam||choke(r.pose.packet.torso_anim)||choke(r.pose.packet.legs_anim))r.pose.ready=false;
            }
            float server_yaw=r.yaw;
            if((!dominion_render_owner||!dominion_render_owner(i))&&kja_duelfx02_pose::transform&&kja_duelfx02_pose::transform(r.grant.object_id,r.feet,render_yaw))server_yaw=render_yaw;
            kja_groundclip13q::clamp(r.grant.object_id,r.feet,"render_duel_or_ja");
            if(!native_whirl){
            const bool server_ok=nat::write_server_raw(c,r.feet,server_yaw);
            const bool client_ok=nat::write_client(cc,r.feet,render_yaw);
            float q[4];gob_quat(render_yaw,q);const bool gob_ok=nat::write_gob(gob,slam270b_gob_feet(i,gob,render_frame),q);
            if(gripctrl_pose)gripctrl_pose(i,r.status,c,cc,gob,r.feet,server_ok&&client_ok&&gob_ok);
            }
            // Always-draw +0x12 on this frame's Gob + attachments (originals remembered per pointer).
            r.attach[0]=gob;r.nattach=1+(collect?collect(gob,r.attach+1,0,23,0):0);
            for(int k=0;k<r.nattach;++k){uint8_t v=0;if(r.draw.find(r.attach[k])<0&&nat::read_byte(r.attach[k],0x12,v))r.draw.remember(r.attach[k],v);
                nat::write_byte(r.attach[k],0x12,1);}
            if(update_dependents)update_dependents(gob);
            // Pairing was done before authority selection, including at native weight zero.
            if(locomotion.config.enabled&&r.pose.blend<=0)r.pose.ready=false;
            r.pose.arm(scene,gob,render_frame);r.gob_frame=render_frame;
            if(k1_campaign())r.k1_presented_qpc=pose_now;
            if(!droid_slam&&!held_slam_pose&&crush_prepare)crush_prepare(i,gob);
            if(!native_throw){if(!droid_slam&&!held_slam_pose)native_idle(i,gob);saber_mirror(i,cc);} // retain K2 throw/catch animation and native item power timing
        }
        fault_check("render");
    }
    bool open_pose(){
        if(pose_shared)return true;if(now_qpc<pose_next_open)return false;pose_next_open=now_qpc+freq;
        pose_handle=OpenFileMappingA(FILE_MAP_READ,FALSE,KJA_POSE_SHM_NAME);if(!pose_handle)return false;
        pose_shared=static_cast<const kja_pose_shared_v2*>(MapViewOfFile(pose_handle,FILE_MAP_READ,0,0,sizeof(kja_pose_shared_v2)));
        if(!pose_shared){CloseHandle(pose_handle);pose_handle=nullptr;return false;}return true;
    }
    // Change-only NPC pose trace under npc_debug=1, after every prepare.
    // logged a refused prepare, which hid the post-LIVEDROP Reject::epoch lock. One line per edge of (ready / reject
    // reason), at most 64 per grant; paired, paired_cached and hold all count as ready and never log. render is left
    // byte-identical (the COMPANIM02 harness compiles an extracted copy of it against stubs).
    void pose_trace(int i){
        SlotRt& r=slot[i];const kja_npc_pose::Slot& p=r.pose;
        const int key=p.ready?-1:!p.lease.owned?-2:int(p.rejection);
        if(key==r.pose_trace_key)return;r.pose_trace_key=key;
        if(!s.debug||!log||r.pose_trace_lines>=64)return;
        log("ENEMY01 pose slot=%d id=%08x state=%s reject=%s lease_owned=%d epoch_due=%d lease_epoch=%u grant_epoch=%u rejects=%llu stale_resume=%d%s",
            i,r.grant.object_id,p.state,p.ready?"ok":kja_pose::reason(p.rejection),int(p.lease.owned),
            int(p.lease.epoch_due),p.lease.epoch,r.grant.owner_epoch,(unsigned long long)p.rejects,int(kja_npc_pose::stale_resume),
            ++r.pose_trace_lines==64?" (trace capped for this grant)":"");
    }
    void prepare_pose(int i,bool hold){prepare_pose_once(i,hold);pose_trace(i);}
    void prepare_pose_once(int i,bool hold){
        SlotRt& r=slot[i];
        if(!open_pose()||!kja_pose::header(*pose_shared)||pose_shared->entity_count<uint32_t(i+2)){
            if(hold){kja_pose_block_v2 none{};r.pose.prepare(none,r.status,r.grant,true,now_qpc,freq);}return;}
        for(int tries=0;tries<3;++tries){
            kja_npc_ja a{};kja_pose_block_v2 p{};
            if(!kja_npc::read(mapping.data->ja,a)||!kja::read(pose_shared->entities[i+1],p))continue;
            const kja_npc_status& st=a.status[i];
            if(p.frame!=st.frame&&!hold)continue;
            // The peer can publish during this render pass. Sample the clock after both reads.
            const auto sampled_qpc=kja_npc::now();
            r.pose.prepare(p,st,r.grant,hold,sampled_qpc,freq);return;
        }
        kja_pose_block_v2 none{};r.pose.prepare(none,r.status,r.grant,hold,kja_npc::now(),freq); // cached pair or reject
    }
    void saber_mirror(int i,uintptr_t cc){
        SlotRt& r=slot[i];
        const int want[2]={(r.status.flags&KJA_NPC_S_SABER_R)?1:0,(r.status.flags&KJA_NPC_S_SABER_L)?1:0};
        const kja_equipped_weapon* hands[2]={&r.grant.right,&r.grant.left};
        for(int k=0;k<2;++k){
            const auto& hand=*hands[k];
            const auto cls=hand.weapon_class;
            const bool real_saber=cls==KJA_W_SABER||cls==KJA_W_STAFF||cls==KJA_W_SHORT;
            const bool retail_power=kja_drawsnd01::powered_melee(hand);
            if(!real_saber&&!retail_power){r.item[k]=0;r.item_state[k]=-1;continue;}
            const uintptr_t item=nat::client_item(cc,k?0x20:0x10);
            if(retail_power&&!kja_drawsnd01::same_item(item,hand)){r.item[k]=0;r.item_state[k]=-1;continue;}
            const int target=retail_power&&k==1&&r.grant.right.weapon_class==KJA_W_NONE?want[0]:want[k];
            const bool edge=kja_drawsnd01::audible_edge(r.item[k]==item,r.item_state[k],target);
            r.item[k]=item;r.item_state[k]=target;
            if(!item)continue;const int now_state=nat::item_powered(item);
            if(now_state>=0&&now_state!=target){
                if(retail_power) {
                    if(kja_drawsnd01::set_power(item,target,edge)&&log)
                        log("DRAWSND01 native power actor=%08x item=%08x base=%u draw=%d",
                            r.grant.object_id,hand.object_id,hand.base_item,target);
                } else {
                    __try{kja_saber_gate::call(item,want[k],1);}__except(EXCEPTION_EXECUTE_HANDLER){nat::fail("saber_power");}
                }
                if(s.debug&&log)log("ENEMY01 saber slot=%d hand=%d %s",i,k,want[k]?"on":"off");
            }
        }
    }
    bool drawing(uint32_t render_frame)const{
        if(!live()||(kja_dlgpose13s::enabled&&kja_dlgpose13s::native_control))return false;for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(slot[i].gob_frame==render_frame&&slot[i].gob)return true;return false;
    }
    uint32_t culled_frame=0xffffffffu;
    void cull(uint32_t render_frame){
        if(!live()||(kja_dlgpose13s::enabled&&kja_dlgpose13s::native_control)||culled_frame==render_frame)return;culled_frame=render_frame; // first (world) scene cull only
        for(int i=0;i<int(KJA_NPC_SLOTS);++i){SlotRt& r=slot[i];
            if(r.gob_frame!=render_frame||!r.gob)continue;
            uintptr_t c,cc,gob;if(!resolve(i,c,cc,gob)||gob!=r.pose.gob)continue;
            if(r.effects.mask&kja_forcepwr13_wire::Whirl){if(update_dependents)update_dependents(gob);continue;}
            float duel_yaw=locomotion.config.enabled?r.loco.policy.render_yaw:r.yaw;
            if((!dominion_render_owner||!dominion_render_owner(i))&&kja_duelfx02_pose::transform)kja_duelfx02_pose::transform(r.grant.object_id,r.feet,duel_yaw);
            kja_groundclip13q::clamp(r.grant.object_id,r.feet,"cull_duel_or_ja");
            float q[4];gob_quat(duel_yaw,q);nat::write_gob(gob,slam270b_gob_feet(i,gob,render_frame),q);
            if(r.pose.ready){const char* e=r.pose.skin(gob,r.pose.reposed);if(e&&s.debug&&log&&frame%120==0)log("ENEMY01 pose slot=%d %s",i,e);}
            if(update_dependents)update_dependents(gob);
        }
        fault_check("cull");
    }
    // Returns true when gob belongs to an owned slot this frame (body or attachment) and was handled.
    // Native Animate may replace a body or detach a child after render.
    bool skin_body_current(int i,uintptr_t draw){
        auto& r=slot[i];
        const auto state=owner.slot[i].state;
        const bool owned=state==KJA_NPC_OWNED || state==KJA_NPC_HOLD;
        const uintptr_t actor=nat::creature(r.grant.object_id);
        const uintptr_t body=owned && actor && actor==r.identity02 ?
            nat::gob_of(nat::client_creature(actor)):0;
        if(body && body==r.gob && r.grant.hp>0){
            if(draw==body)return true;
            uintptr_t children[23]{};
            const int n=collect?collect(body,children,0,23,0):0;
            for(int k=0;k<n && k<23;++k)if(children[k]==draw)return true;
            for(int k=1;k<r.nattach;++k)if(r.attach[k]==draw){r.attach[k]=r.attach[--r.nattach];break;}
        }else r.gob_frame=~0u;
        if(log)log("CRASH354 skin_refused slot=%d id=%08x gen=%u epoch=%u state=%u saved_body=%p body=%p draw=%p",
            i,r.grant.object_id,r.grant.generation,r.grant.owner_epoch,state,(void*)r.gob,(void*)body,(void*)draw);
        return false;
    }
    bool skin(uintptr_t gob,uint32_t render_frame){
        if(kja_dlgpose13s::enabled&&kja_dlgpose13s::native_control)return false;
        if(!live()||!gob)return false;
        for(int i=0;i<int(KJA_NPC_SLOTS);++i){SlotRt& r=slot[i];
            if(r.gob_frame!=render_frame||!r.gob)continue;
            if(gob==r.gob){
                if(!skin_body_current(i,gob))continue;
                if(!(r.effects.mask&kja_forcepwr13_wire::Whirl)){float duel_yaw=locomotion.config.enabled?r.loco.policy.render_yaw:r.yaw;
            if((!dominion_render_owner||!dominion_render_owner(i))&&kja_duelfx02_pose::transform)kja_duelfx02_pose::transform(r.grant.object_id,r.feet,duel_yaw);
            kja_groundclip13q::clamp(r.grant.object_id,r.feet,"skin_duel_or_ja");
            float q[4];gob_quat(duel_yaw,q);nat::write_gob(gob,slam270b_gob_feet(i,gob,render_frame),q);}
                const bool committed=r.pose.ready&&!r.pose.skin(gob,r.pose.reposed);
                if(update_dependents)update_dependents(gob);
                if(committed&&hunter_skinned)hunter_skinned(i,gob,render_frame);
                return true;}
            for(int k=1;k<r.nattach;++k)if(r.attach[k]==gob){
                if(!skin_body_current(i,gob))break;
                if(!(r.effects.mask&kja_forcepwr13_wire::Whirl)){float duel_yaw=locomotion.config.enabled?r.loco.policy.render_yaw:r.yaw;
            if((!dominion_render_owner||!dominion_render_owner(i))&&kja_duelfx02_pose::transform)kja_duelfx02_pose::transform(r.grant.object_id,r.feet,duel_yaw);
            kja_groundclip13q::clamp(r.grant.object_id,r.feet,"attachment_duel_or_ja");
            float q[4];gob_quat(duel_yaw,q);nat::write_gob(r.gob,slam270b_gob_feet(i,r.gob,render_frame),q);}
                if(update_dependents)update_dependents(r.gob);if(saber_fix)saber_fix(gob);return true;}
        }
        return false;
    }
    // CB01 hooks ----
    int route(const kja_cb_event& e,const kja_cb_k2& hb,const kja_loadout& gear,uint64_t now,uint64_t f,kja_cb::DamageRequest& req){
        for(int i=0;i<int(KJA_NPC_SLOTS);++i)if(original_throw_window(i)&&slot[i].grant.object_id==e.attacker)return 0; // K2 throw is the sole hit source
        if(external_clip_owner&&external_clip_owner(e.attacker))return 0; // discard generic/stale contacts; CR02 owns qualification and dry gate
        if(!live())return 0;
        if(native09_owned(e.attacker))return 0; // native rounds are the sole damage owner
        // Recheck both identities after any earlier native damage callback in this batch.
        for(uint32_t id:{e.attacker,e.target}){const int i=owner.find_owning(id);
            if(i>=0&&summon50_slot(slot[i])&&(!same_grant_body(i,nat::creature(id))||
               (kja_companion::party(hb,e.attacker)&&kja_companion::party(hb,e.target))))return 0;
            if(i>=0&&kja_companion::ally(slot[i].grant)&&!ally_member(id,slot[i])){
                release(i,KJA_NPC_R_HOSTILITY);return 0;
            }}
        // Recheck native membership and hostility at dispatch, not only in the published snapshot.
        if(kja_companion_native::member(e.attacker)&&kja_companion_native::member(e.target))return 0;
        if(kja_companion::tagged(e)){
            kja_npc_grant current[KJA_NPC_SLOTS]{};
            for(unsigned i=0;i<KJA_NPC_SLOTS;++i){current[i]=slot[i].grant;owner.publish(i,current[i]);}
            const int ai=owner.find_owning(e.attacker),ti=owner.find_owning(e.target);
            const bool npc_pair=duelnpc13p&&ai>=0&&ti>=0&&ai!=ti&&current[ti].state==KJA_NPC_OWNED&&current[ti].generation==e.target_generation&&!native09_owned(e.target)&&
                !kja_companion::party(hb,e.attacker)&&!kja_companion::party(hb,e.target);
            if(!nat::is_enemy(e.target,e.attacker)||!kja_companion::request(e,hb,current,now,f,req,npc_pair))return 0;
            const int dir=kja_companion::direction(hb,e.attacker,e.target);
            return dir?dir:npc_pair?1:0; // ordinary, fully validated NPC contact; never wait for the duel slot
        }
        if(kja_enemy02::tagged(e.reserved)){
            kja_npc_grant current[KJA_NPC_SLOTS]{};
            // SlotRt state is authoritative even after a same-batch death/release. Out can be one frame old.
            for(unsigned i=0;i<KJA_NPC_SLOTS;++i){current[i]=slot[i].grant;owner.publish(i,current[i]);}
            if(!kja_companion::direction(hb,e.attacker,e.target)||!nat::is_enemy(e.target,e.attacker))return 0;
            return kja_enemy02::request(e,hb,current,now,f,req)?kja_companion::direction(hb,e.attacker,e.target):0;
        }
        if(e.reserved==kja_ranged02::BashTag)return ranged_bash_route(e,hb,now,f,req);
        if(kja_eai05::contact(e)){ // One committed brain strike -> at most one K2 roll (TEMPO01 still charges it)
            kja_npc_grant current[KJA_NPC_SLOTS]{};
            for(unsigned i=0;i<KJA_NPC_SLOTS;++i){current[i]=slot[i].grant;owner.publish(i,current[i]);}
            if(!nat::is_enemy(e.target,e.attacker)&&!nat::is_enemy(e.attacker,e.target))return 0;
            return kja_eai05_k2::rt.route(e,hb,current,now,f,req);
        }
        if(e.attacker!=hb.player_id){
            kja_npc_grant current[KJA_NPC_SLOTS]{};
            for(unsigned i=0;i<KJA_NPC_SLOTS;++i){current[i]=slot[i].grant;owner.publish(i,current[i]);}
            if(kja_enemy03::contact(e))return kja_enemy03::request(e,hb,current,now,f,req)?2:0;
            // Melee grants require the full-epoch ENEMY03 contact; no legacy bypass.
            for(const auto& g:current)if(g.object_id==e.attacker&&kja_enemy03::tagged(g))return 0;
            for(const auto& g:current)if(g.object_id==e.attacker&&kja_eai05::tagged(g))return 0; // Brain contacts only
            return request_incoming(e,hb,current,KJA_NPC_SLOTS,now,f,req)?2:0;
        }
        if(e.hand==KJA_NPC_HAND_KICK)return request_kick(e,hb,gear,now,f,req)?1:0;
        return 0;
    }
    bool visual_source(uint32_t id,uint32_t epoch,kja_loadout& load,uintptr_t& cc){
        if(!live()||GetCurrentThreadId()!=thread)return false;
        const int i=owner.find_owning(id);if(i<0||owner.slot[i].owner_epoch!=epoch||!kja_enemy02::valid(slot[i].grant))return false;
        if(!nat::loadout(id,load)||memcmp(&load.right,&slot[i].grant.right,sizeof(load.right))
            ||memcmp(&load.left,&slot[i].grant.left,sizeof(load.left)))return false;
        load.revision=epoch;cc=nat::client_creature(nat::creature(id));return cc!=0;
    }
    uint32_t generation(uint32_t id)const{const int i=owner.find(id);return i>=0?owner.slot[i].generation:0;}
    uint32_t base_item(uint32_t attacker,uint32_t hand)const{
        const int i=owner.find(attacker);if(i<0)return KJA_BASE_NONE;return hand?slot[i].grant.left.base_item:slot[i].grant.right.base_item;
    }
    void on_verdict(const kja_cb_verdict& v){
        if(!live())return;
        droidclose53_verdict(v);
        if(v.flags&KJA_CB_VF_INCOMING){if(v.status==KJA_CB_VS_ROLLED)++rolls_in;}else if(v.status==KJA_CB_VS_ROLLED)++rolls_out;
        if(v.hand==KJA_NPC_HAND_KICK&&v.status==KJA_CB_VS_ROLLED)++kicks;
        const int i=owner.find_owning(v.target);
        if(i<0){
            if(kja_mdrag13s1::world&&kja_mdrag13s1::death&&v.status==KJA_CB_VS_ROLLED&&
               (v.flags&KJA_CB_VF_KILLED)&&v.damage>0&&v.target_hp<=0)
                kja_mdrag13s1::death(-1,v.target,v.target_generation); // refusal receipt only
            return;
        }
        if(v.target_generation!=slot[i].grant.generation || owner.slot[i].generation!=v.target_generation){
            kill364::refused("verdict_grant",kill364::contact,"generation_changed");
            return;
        }
        if(nat::creature(v.target)!=slot[i].identity02){
            kill364::refused("verdict_actor",kill364::contact,"actor_changed");
            release(i,KJA_NPC_R_DESTROYED);return;
        }
        if(v.status==KJA_CB_VS_ROLLED&&v.result>=1&&v.result<=3&&v.damage>0)slot[i].explained+=v.damage;
        if(v.flags&KJA_CB_VF_KILLED)release(i,KJA_NPC_R_DEATH,kill364::changedContact(v.target),
            {"target_hp,damage,flags,target_gen",v.target_hp,v.damage,v.flags,v.target_generation},
            DroidChurnSite::here(),"killed_verdict"); // same frame, before render: native death/XP/loot
    }
};
inline Runtime runtime;
inline bool droidclose53_routed(const kja_cb_event& event){return runtime.droidclose53_routed(event);}
inline bool runtime_move_owned(uintptr_t c){const uint32_t id=Runtime::id_of(c);
    const int i=runtime.live_slot02(id,c);
    return i>=0&&!runtime.stealth_handback02(i)&&(runtime.allies||runtime.native09_owned(id)||kja_mdcomp13s1::hold(c))&&
        runtime.audit_suppression02(i,id,"movement");}
inline bool runtime_grenade_refused(uintptr_t c,uint32_t item){return runtime.nm_native_grenade_refused(c,item);}
// free-function adapters for the hooks (no captures) ----
inline bool hook_cast_refuse(uintptr_t c,uint32_t spell){return runtime.cast_refused(c,spell);}
inline bool hook_endround_owned(uint32_t oid){return runtime.veto_npc02(nat::creature(oid),"endround_script");}
inline bool hook_endround_duel(uint32_t oid){return runtime.duel55_endround(oid);} // (wired in bridge_root_registration)
inline bool hook_item_owned(uintptr_t c){return runtime.item_refused(c);}
inline int hook_route(const kja_cb_event& e,const kja_cb_k2& h,const kja_loadout& g,uint64_t n,uint64_t f,kja_cb::DamageRequest& r){return runtime.route(e,h,g,n,f,r);}
inline bool hook_owns_id(uint32_t id){return runtime.owns(id);}
inline bool hook_humanoid_body(uint32_t id){return runtime.humanoid_body(id);}
inline uint32_t hook_generation(uint32_t id){return runtime.live()?runtime.generation(id):0;}
inline uint32_t hook_base_item(uint32_t a,uint32_t h){return runtime.base_item(a,h);}
inline bool hook_kick_damage(){return false;} // K-RE3 open: kick_damage=none (the d20 decides the knockdown, no HP)
inline void hook_verdict(const kja_cb_verdict& v){runtime.on_verdict(v);}
inline void wire_cb01(){
    kja_item_runtime::droidfx50_seat = [](uintptr_t c){return runtime.droidfx50_seat(c);};
    kja_item_runtime::droidfx50_shield_up = [](uint32_t id){return runtime.shield_up08(id);};
    kja_item_runtime::hk47kit01_select = [](uintptr_t c, uint32_t item, unsigned property) {
        return runtime.hk47_gate(c, item, property);
    };
    kja_item_runtime::hk47kit01_dispatch = [](uintptr_t c, uintptr_t action) {
        const int claimed=runtime.hk47tactic_dispatch(c,action);
        return claimed>=0 ? claimed : runtime.hk47_cast(c, action);
    };
    kja_mdbh13s1::target_ready=[](uint32_t target){return runtime.mdbh_target_ready(target);};
    auto& h=kja_cb_native::enemy;h.route=hook_route;h.owns_id=hook_owns_id;h.generation=hook_generation;
    h.k1_incoming=[](uint32_t actor,uint32_t target){return runtime.k1_incoming(actor,target);};
    h.base_item=hook_base_item;h.kick_damage=hook_kick_damage;h.verdict=hook_verdict;
    kja_tempo_native::droidgear53_mode=[](uint32_t actor,unsigned mode,bool receipt){
        const int i=runtime.owner.find_owning(actor);
        if(i<0||mode<kja_blaster::Rapid||mode>kja_blaster::Power||!runtime.droidgear53_marked(i)||
           !(runtime.droidgear53_modes(actor,runtime.slot[i].grant)&(1u<<mode)))return false;
        if(!receipt)return true;
        auto& seat=runtime.droidgear53_seat[i];
        if(runtime.ms()>=seat.log_again){seat.log_again=runtime.ms()+600;seat.logged_rolls=0;}
        if(seat.logged_rolls>=2)return false;
        ++seat.logged_rolls;return true;
    };
    kja_cb_native::enemykit01_landed=[](uint32_t a,uint32_t b,uint32_t area,unsigned mask){
        runtime.enemykit01_hit(a,b,area,mask);
    };
    kja_lethality::humanoid_body=hook_humanoid_body; // ENEMY03 humanoid-only rolls without [kja] capability
}
} // namespace kja_enemy
