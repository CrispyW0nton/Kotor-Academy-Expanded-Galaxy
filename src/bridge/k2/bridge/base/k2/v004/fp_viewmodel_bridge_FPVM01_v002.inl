#include "fp_world_hands_FPHANDS02_v001.h"
#include "fp_live_policy_FP4_v001.h"
#include "fp_species_native_FPSKIN01_v001.h"
// Inside the bridge namespace after camera/FPCONT01/droid optics helpers.
// Dedicated arm scene; no new hook or renderer write. PMBAM pilot only.
kja_fpvis::Visibility fpvm01_visibility;uint64_t fpvm01_pass_serial=0;
int fpvm01_width=0,fpvm01_height=0;float fpvm01_hfov=96.f;
bool fpvm01_enabled=false,fpvm01_admitted=false,fpvm01_actions_enabled=false;
const kja_fpintake::Row* fpvm01_admitted_row=nullptr;
kja_fpactions::Quiet fpvm01_action_quiet;
#include "fp_hand_shot_FPACTION03_v001.h"
kja_fpauthored::HandShotLatch<kja_fpweapon::Snapshot> fpvm01_shots;uint64_t fpvm01_shot_serial=0;unsigned fpvm01_shot_hand=0;
using FpvmOps=kja_fpweapon_native::EquippedOps<kja_fpvm_native::NativeOps>;
FpvmOps fpvm01_ops;
kja_fpweapon::Owner<FpvmOps> fpvm01_owner(fpvm01_ops);
uint64_t fpcut01_rebuilt_pass=0,fpcut01_failed_frame=0;
// FP18: state-event sound owner; does not create shots or duplicate native fire audio.
bool fp18_sound(kja_fp18::Cue cue,kja_fprun::Family family){
 const auto* ref=kja_fp18::sound(cue,family);bool ok=false;
 __try{ok=kja_vfx_native::sound(ref,host.feet);}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
 log("FP18 foley cue=%u family=%u resref=%s result=%d",unsigned(cue),unsigned(family),ref,int(ok));return ok;
}
unsigned fpvm01_draws=0,fpvm01_creates=0,fpvm01_refusals=0;
kja_fp7::Flashes fp7_flashes;kja_muzzle2::Flashes muzzle2_flashes;bool fp7_flash_enabled=false;unsigned fp7_flash_draws=0,muzzle2_draws=0;
kja_fp7::Observation fp7_last_input{};
unsigned fpvm01_fire_hands[2]{},fpvm01_muzzle_hands[2]{};
uint64_t fpvm01_generation=0,fpvm01_admitted_load=0,fpvm01_resources_epoch=0,fpvm01_poll=0;
// FPRIFLE01 v002: why the dedicated viewmodel does not present (one line per change) + admission refusals logged and retried
// on the next load/row/revision change (h26e disabled FPVM01 for the whole session on the first refusal, without a log line).
int fpr_vm_fp4_view=-1,fpr_vm_fp4_reason=-1,fpr_vm_skin=-1;bool fpr_vm_intake=false;uint64_t fpr_fail_load=0,fpr_fail_rev=0;const void* fpr_fail_row=nullptr;const char* fpr_resource_failure=nullptr;
// The ordinary frame snapshot observes gear/skin changes even during a camera refusal.
const kja_fpintake::Row* fp356_intake=nullptr;uint64_t fp356_asset_revision=0;
bool fp356_waiting=false; // retained private storage has no action or draw authority
kja_fp356::Retry fp356_late_failure;
kja_fp356::Key fp356_pass_key{};
void fp356_late_refusal(const char* why){
 const bool changed=!fp356_late_failure.reason||
    fp356_late_failure.key.fields()!=fp356_pass_key.fields()||
    std::strcmp(fp356_late_failure.reason,why)!=0;
 fp356_late_failure.refuse(fp356_pass_key,GetTickCount64(),frame,why,250,30000);
 if(changed)log("FPLAPTOP356 private_pass_refused reason=%s gear=%u",why,fp356_pass_key.equipment);
}
char fpr_vm_stage_last[48]{};
void fpr_vm_stage(const char* stage){if(!strcmp(stage,fpr_vm_stage_last))return;strcpy_s(fpr_vm_stage_last,stage);
 log("FPVM01 stage=%s fp4_view=%d fp4_reason=%d skin_refusal=%d intake=%d admitted=%d enabled=%d refusals=%u (FPRIFLE01 v002 diagnostic)",stage,fpr_vm_fp4_view,fpr_vm_fp4_reason,fpr_vm_skin,int(fpr_vm_intake),int(fpvm01_admitted),int(fpvm01_enabled),fpvm01_refusals);}
uint32_t fpvm01_actor=0,fpvm01_area=0,fpvm01_epoch=0;
uint32_t fp9_equipment_revision=0;bool fp9_outgoing_pass=false;
uintptr_t fpvm01_module=0;bool fpvm01_loading=true;
kja_fpweapon::Result fpvm01_last=kja_fpweapon::Result::hidden;

namespace fpvm01_resources {
namespace tn=kja_testkit_native;
inline bool faulted=false;
inline bool& resource_fault(){return faulted;}
#include "resource_lease_native_RESLEASE01_v001.inl"
struct Resource{const char* name;uint16_t type;uint32_t size;const char* sha;};
constexpr Resource resources[]={
 {"kja_fparms01",2002,1754545,"f0b325a01b93aad67741b8c42d7cae25eb38deba895efc64d2d9f2d0be1286fb"},
 {"kja_fparms01",3008,505664,"813744e3ab79e12d6aacb02c4e6f103d0e3e33642c263f343e5b1c0ec40b3a92"},
 {"kq_hqnail_l",3,1130540,"4fde299b9be2140d80fdbd63f22c2cb207b62794d2a11c0af05b3ae00f06bae6"},
 {"kq_hqnail_r",3,1124100,"871faeddfbaecd8d66f14e96b0a8454b7274711942486cf96be72db7ccaf8b33"},
 {"w_blstrrfl_001",2002,9290,"c88f745a1fe397784e179dc8e47fd49ca1a7eddb3e1a795bcf193e18acd8cbf7"},
 {"w_blstrrfl_001",3008,6528,"2e39d4659a1c9213748520b7497c46aa0ff3630d9280fec66a3cd6f66e4a9501"},
 {"w_blstrrfl_001",3007,5644,"d1a32009ca957a6ae2faac81b1fd7c26836ffa3de6e96977dbf1e7e7b0151958"},
 {"w_blstrpstl_001",2002,30898,"09474b0c3fd33fc9d705f597495f08dd6cd32fac92fbec4cfd208133ef0725c8"},
 {"w_blstrpstl_001",3008,13888,"ed4eada58fe69c5f086d7e91468b772c6f5322a42d2aa98dfda30674aa71b47f"},
 {"w_blstrpstl_001",3007,5644,"7a3161101b5c5fd356e1e611e7130e61ccdbf5561c3f32fa35c4e7e42994d44c"},
};
constexpr uint32_t largest_pinned_resource=1754545;
bool read(Lease& l,void* bytes,uint32_t size){
 __try{reinterpret_cast<void(__thiscall*)(uintptr_t,uint32_t,void*)>(0x711200)(l.resource,size,bytes);return true;}
 __except(EXCEPTION_EXECUTE_HANDLER){faulted=true;return false;}
}
// Same byte-qualified native resource-existence API as SABER01 TableApi.
// Reject either texture-type shadow: exact TGA/TPC source must be unambiguous.
bool texture_kind_unique(const Resource&r){
 if(r.type!=3&&r.type!=3007)return true;
 __try{
  if(std::memcmp(reinterpret_cast<void*>(0x711ed0),"\x55\x8b\xec\x83\xec\x10\x89\x4d\xf0",9)){faulted=true;return false;}
  const auto manager=*reinterpret_cast<uintptr_t*>(0xa1b490);if(!manager){faulted=true;return false;}
  char ref[16]{};const auto n=strnlen(r.name,17);if(!n||n>16)return false;std::memcpy(ref,r.name,n);
  return reinterpret_cast<int(__thiscall*)(uintptr_t,const void*,uint32_t,int*)>(0x711ed0)(manager,ref,r.type==3?3007:3,nullptr)==0;
 }__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;return false;}
}
bool matches(const Resource& r,uint32_t ceiling=largest_pinned_resource){
 if(faulted||!r.size||r.size>ceiling||!texture_kind_unique(r))return false;
 Lease l;bool ok=acquire(l,r);
 if(ok)try{std::vector<unsigned char> bytes(r.size);ok=read(l,bytes.data(),r.size)&&
  kja_sbr2_resources::sha256_hex(bytes.data(),bytes.size())==r.sha;}catch(...){ok=false;}
 const bool closed=close(l);return ok&&closed&&!faulted;
}
template<class R>bool bank_present(const R* bank,unsigned count){
 if(const R* missing=kja_fpload::first_absent(bank,count,kja_fpload_native::resource_presence)){
  log("FPFAMILY01 effective resource absent name=%s type=%u",missing->name,unsigned(missing->type));
  return false;
 }
 return true;
}
bool admit(const kja_fpintake::Row* intake=nullptr){
 if(intake){if(!kja_fpintake::valid(*intake)||!bank_present(intake->resources,intake->resource_count))return false;for(unsigned i=0;i<intake->resource_count;++i){const auto&p=intake->resources[i];const Resource r{p.name,p.type,p.size,p.sha};if(!matches(r,kja_fpintake::resource_byte_limit)){log("FPFAMILY01 refused sealed effective resource=%s type=%u",r.name,unsigned(r.type));return false;}}return true;}
 const auto* pilot=kja_fpload::find("kja_fparms01",kja_fpload::Role::arms);
 if(pilot&&kja_fpload::missing_model_pair(pilot->alias,kja_fpload_native::resource_presence)){
  log("FPVM01 private model pair absent alias=%s",pilot->alias);return false;
 }
 if(!bank_present(resources,unsigned(sizeof(resources)/sizeof(resources[0]))))return false;
 for(const auto& r:resources)if(!matches(r)){log("FPVM01 refused effective resource=%s type=%u; no scene",r.name,unsigned(r.type));return false;}return true;}
}

uint64_t fpvm01_observe(bool loading,uint32_t actor,uint32_t area,uint32_t epoch,uintptr_t module){
 if(!fpvm01_generation||loading!=fpvm01_loading||actor!=fpvm01_actor||area!=fpvm01_area||epoch!=fpvm01_epoch||module!=fpvm01_module){
  ++fpvm01_generation;fpvm01_admitted=false;fpvm01_admitted_row=nullptr;fpvm01_admitted_load=0;
 }
 fpvm01_loading=loading;fpvm01_actor=actor;fpvm01_area=area;fpvm01_epoch=epoch;fpvm01_module=module;
 return fpvm01_generation;
}
kja_fpvm::Frame fpvm01_snapshot(kja_fpweapon_native::Capture* captured=nullptr,const kja_fpintake::Row** intake=nullptr){
 if(intake)*intake=nullptr;
 uintptr_t skin_body=0,skin_model=0;char skin_name[33]{};
 if(captured)*captured={};
 kja_fpweapon_native::Capture c{};c.poll=++fpvm01_poll;
 kja_fpvm::Frame f{};f.enabled=fpvm01_enabled&&native_enabled&&control.requested;
 // Simulation FIRE runs after release_camera(), before camera_begin. Its
 // authority must not depend on the previous render transaction's booleans.
 f.first_person=fpv01_boundary();f.dt=0;
 // Dedicated rifle-only clips yield to authoritative cast/item action owners.
 if(kja_force02::yielding()||kja_item_runtime::animation.live())f.enabled=false;
 if(!game_thread||GetCurrentThreadId()!=game_thread){f.enabled=false;return f;}
 const auto sc=kja_script::read();
 f.loading=sc.loading||sc.no_world||sc.fault;
 f.dialogue=sc.server_dialogue||sc.client_dialogue||sc.cutscene||sc.movie||sc.stunt;
 f.paused=host.paused||sc.pause||fpv03_paused();
 f.menu=(host.gui&&!f.paused)||sc.party;
 f.enabled=f.enabled&&kja_fpvis::presentation_authority(f.first_person,
  control.combat_mode==KJA_COMBAT_ACTION,output.player_owner==KJA_OWNER_JA,control.active,f.paused);
 uint32_t actor=0,area=0;uintptr_t module=0;
 __try{
  f.loading=f.loading||kja_form_native::save_load_flag();
  module=cam_module();uintptr_t pc=0;
  if(!f.loading&&kja_race_native::controlled({game_thread,true,true},actor,pc)&&actor==sc.player_id){
   area=kja_testkit_native::at<uint32_t>(pc,0x90);f.actor_alive=kja_cb_native::hp(pc)>0;
   if(!fpvm01_idmap::qualify()||!kja_fpweapon_native::qualify()){f.enabled=false;f.loading=true;}
   else{
    const auto app=kja_testkit_native::at<uintptr_t>(0xa1b4a4,0);
    c.client=app?kja_testkit_native::at<uintptr_t>(app,4):0;
    if(c.client){
     const auto convert=reinterpret_cast<uint32_t(__thiscall*)(uintptr_t,uint32_t)>(0x73fec0);
     c.actor=convert(c.client,actor);c.area=convert(c.client,area);
     c.creature=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(c.client);
     if(!c.creature||reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(0x73f550)(c.client,c.actor)!=c.creature)f.enabled=false;
     f.id.actor=c.actor;f.id.area=c.area;
     f.id.main_item=kja_fpweapon::present(polled_equipment.right.object_id)?convert(c.client,polled_equipment.right.object_id):0;
     f.id.off_item=kja_fpweapon::present(polled_equipment.left.object_id)?convert(c.client,polled_equipment.left.object_id):0;
    }else f.enabled=false;
   }
   const auto gob=cam_player_body(),model=gob?kja_testkit_native::at<uintptr_t>(gob,0x84):0;
   const auto root=gob?kja_testkit_native::at<uintptr_t>(gob,0x98):0;
   const auto node=root?kja_testkit_native::at<uintptr_t>(root,4):0;
   const char* name=node?fpv01_name(node):nullptr;
    // No body-prefix fallback: the exact recipe/skin/outfit intake below must match.
    // With the default empty registry, all unapproved species/assets remain refused.
    if(!model||!name||!name[0])f.enabled=false;
   skin_body=gob;skin_model=model;
   if(name){size_t k=0;for(;k<32&&name[k];++k)skin_name[k]=name[k];if(k==32)skin_name[0]=0;}
   if(polled_equipment.player_id!=actor||!(polled_equipment.flags&KJA_EQUIP_VALID))f.enabled=false;
  }
 }__except(EXCEPTION_EXECUTE_HANDLER){f.loading=true;f.enabled=false;}
 // FP4: only the dedicated replacement yields. FP1 world-body posing and
 // native action owners retain their existing lifecycle and visibility rules.
 kja_fp4::State policy{};policy.enabled=fpvm01_enabled;policy.actions=fpvm01_actions_enabled;
 policy.first_person=f.first_person;policy.action_mode=control.combat_mode==KJA_COMBAT_ACTION;
 policy.alive=f.actor_alive;policy.loading=f.loading;policy.dialogue=f.dialogue;
 policy.menu=host.gui||sc.party; // pause-only freezes; a GUI still hides the replacement
 policy.held=kja_stun::held(kja_enemy::runtime.player_effects.mask);
 policy.knockdown=(kja_enemy::runtime.player_effects.mask&KJA_NPC_E_KNOCKDOWN)!=0;
 policy.force=kja_force02::yielding()||kja_throw::yielding();policy.item=kja_item_runtime::animation.live();
 policy.interaction=control.lease_now()||kja_int04_flow::held()||control.script_hold||control.resume_wait;
 policy.right_class=polled_equipment.right.weapon_class;
 policy.left_class=kja_fpweapon::present(polled_equipment.left.object_id)?polled_equipment.left.weapon_class:KJA_W_NONE;
 kja_ja_block animation{};const auto fp4_now=kja::now(),fp4_freq=kja::frequency();
 policy.animation_fresh=shared&&kja::read(shared->ja,animation)&&fp4_freq>0&&animation.qpc&&animation.qpc<=fp4_now&&
  fp4_now-animation.qpc<=fp4_freq*150/1000&&animation.ack_command_seq==output.command_seq&&
  (animation.flags&KJA_JA_RUNNING)&&!(animation.flags&(KJA_JA_DEAD|KJA_JA_FOLLOWING));
 policy.torso_anim=animation.torso_anim;policy.legs_anim=animation.legs_anim;
 const auto fp4_decision=kja_fp4::select(policy);fpr_vm_fp4_view=int(fp4_decision.view);fpr_vm_fp4_reason=int(fp4_decision.reason);
 f.enabled=f.enabled&&fp4_decision.view==kja_fp4::View::viewmodel;
 if(fp4_decision.view!=kja_fp4::View::viewmodel)fpvm01_shots.clear();
 f.id.load=fpvm01_observe(f.loading,actor,area,module_rt.epoch,module);
 f.id.asset_revision=0xf0b325a01b93aad6ull;
 c.load=f.id.load;c.resources=fpvm01_resources_epoch;
 const bool skin_requested=f.enabled&&!f.loading;
 const auto skin=fp327::timed(fp327::skin_select, [&]{ return kja_fpskin_native::select(c,skin_body,skin_model,skin_name,game_thread,skin_requested); });fpr_vm_skin=int(skin.why);fpr_vm_intake=skin.intake!=nullptr;
 f.id.appearance=skin.revision;c.appearance=skin.revision;f.enabled=f.enabled&&skin.admitted&&kja_fp3::private_arm_scene(skin.policy); // Native-row admission retains live body skin, sleeves and gloves.
 if(kja_fpfix01::enabled&&f.enabled&&fpfix01_body_owner(skin_body,skin_name)){
  f.enabled=false;static uint64_t last_load=0,last_poll=0;static uintptr_t last_body=0;
  if(last_load!=f.id.load||last_poll!=polled_equipment.revision||last_body!=skin_body){
   last_load=f.id.load;last_poll=polled_equipment.revision;last_body=skin_body;
   log("FPFIX01 owner=body model=%s saved=%u drawn=%u proof=FP1_live_record private=out",skin_name,unsigned(skin.saved_row),unsigned(skin.drawn_row));
  }
 }
  if(skin.admitted){fp356_intake=skin.intake;fp356_asset_revision=skin.intake?skin.intake->asset_revision:0;}
  if(skin.admitted&&skin.intake){f.id.asset_revision=skin.intake->asset_revision;if(intake)*intake=skin.intake;}
 static kja_fp3::AdmissionLog native_row_log;
 if(native_row_log.emit(skin.revision,skin.admitted,skin.policy)){
  log("FPSKIN01 admitted=1 policy=%s saved=%u drawn=%u donor=%d",kja_fp3::policy_name(skin.policy),unsigned(skin.saved_row),unsigned(skin.drawn_row),skin.donor);
 }
 static auto last_skin=kja_fpskin::Refusal::none;static uint16_t last_saved=0xffff,last_drawn=0xffff;
 if(skin.why!=last_skin||skin.saved_row!=last_saved||skin.drawn_row!=last_drawn){
  if(kja_blaster13j::trace&&!skin_requested)log("FPSKIN01 skipped reason=presentation_gate body=%s first_person=%d loading=%d fp4_view=%d; identity_not_sampled=1",skin_name,int(f.first_person),int(f.loading),int(fp4_decision.view));
  else log("FPSKIN01 refusal=%s actor=%08x revision=%llu saved_row=%u drawn_row=%u body=%s admitted=%d; no human fallback",kja_fpskin::name(skin.why),c.actor,skin.revision,unsigned(skin.saved_row),unsigned(skin.drawn_row),skin_name,int(skin.admitted));
  last_skin=skin.why;last_saved=skin.saved_row;last_drawn=skin.drawn_row;}
 if(!skin.admitted)fpvm01_shots.clear();
 if(captured)*captured=c;
 if(actor==0x7f000000u||area==0x7f000000u)f.enabled=false;
 return f;
}
// VFX01 has already validated coherent ring epoch/session, sequence and freshness.
// Tighten player/equipment identity before recording presentation only; no native
// animation calls here, no queue of recoil to replay after pause/scene recreation.
void fpvm01_fire(const kja_vfx_event& e,const kja_loadout& gear){
 if(fp356_waiting||!fpvm01_enabled||GetCurrentThreadId()!=game_thread||!fpvm01_admitted||fpvm01_owner.faulted()||!input02_drawn)return;
 const auto match=kja_fpauthored::match_fire(e,gear,vfx01.epoch);if(!match.ok())return;
 const kja_fpintake::Row* row=nullptr;kja_fpweapon_native::Capture c{};auto f=fpvm01_snapshot(&c,&row);f.width=f.height=1;
 kja_fpweapon::Snapshot s{};
 if(!f.visible()||f.paused||!kja_fpweapon_native::capture(c,s)||!kja_fpweapon::grip_resource(s,row)||row!=fpvm01_admitted_row||
    (row&&row->weapon_class[match.hand]!=(match.hand?gear.left.weapon_class:gear.right.weapon_class)))return;
 if(fpvm01_shots.submit(s,vfx01.session,e.epoch,e.sequence,GetTickCount64(),match.hand))++fpvm01_fire_hands[match.hand];
}
void fpvm01_result(kja_fpweapon::Result result){
 if(result==fpvm01_last)return;fpvm01_last=result;
 log("FPVM01 lifecycle=%u actor=%08x area=%08x load=%llu held=%d quarantined=%d draws=%u creates=%u refusals=%u",
  unsigned(result),fpvm01_actor,fpvm01_area,fpvm01_generation,int(fpvm01_owner.owns_storage()),int(fpvm01_ops.quarantined()),fpvm01_draws,fpvm01_creates,fpvm01_refusals);
 if(result==kja_fpweapon::Result::fault){ // FPBRINGUP01 v001: name the refusing source lines of each native layer
  const auto&a=kja_fpvm_native::diag();const auto&b=kja_fpweapon_native::diag();const auto&c=kja_fppose_native::diag();
  log("FPVM01 fault detail vm first=%u count=%u recent=%u,%u,%u,%u weapon first=%u count=%u recent=%u,%u,%u,%u,%u,%u pose first=%u count=%u recent=%u,%u,%u,%u (source lines, newest first; FPBRINGUP01 v001)",
   a.first,a.count,a.recent[0],a.recent[1],a.recent[2],a.recent[3],b.first,b.count,b.recent[0],b.recent[1],b.recent[2],b.recent[3],b.recent[4],b.recent[5],c.first,c.count,c.recent[0],c.recent[1],c.recent[2],c.recent[3]);
 }
}
// Current native items and current admitted asset revision; dimensions are from
// this camera/HUD pass, never evidence that a prior frame rendered successfully.
// Identity-only owner snapshot; does not sample/advance handling or consume
// action facts early. Shared by retained admission and the completed action pass.
kja_fpaction::Owner fpvm01_action_owner(const kja_fpweapon::Frame& f){
 const auto producer=combat_stream.cursor.session;
 if(!producer||!f.equipment.load||f.equipment.load>UINT32_MAX)return {};
 return {uint64_t(producer)<<32|f.equipment.load,module_rt.epoch,fpvm01_actor,
  polled_equipment.revision,polled_equipment.right.object_id,0,kja_fpweapon::normalized(polled_equipment.left.object_id)};
}
kja_fpweapon::Frame fpvm01_equipped(int w,int h,float dt,bool admit){
 const kja_fpintake::Row* row=nullptr;kja_fpweapon_native::Capture captured{};auto f=fpvm01_snapshot(&captured,&row);
 f.width=w;f.height=h;f.dt=dt;
 if(admit&&f.visible()&&(!fpvm01_admitted||fpvm01_admitted_load!=f.id.load||fpvm01_admitted_row!=row)&&
    !(fpr_fail_row==row&&fpr_fail_load==f.id.load&&fpr_fail_rev==f.id.asset_revision)){
  fpr_resource_failure=nullptr;
  fpvm01_admitted=fp327::timed(fp327::admit_resources, [&]{ return fpvm01_resources::admit(row); });fpvm01_admitted_load=f.id.load;
  if(!fpvm01_admitted)fpr_resource_failure="resource_refused";
  if(fpvm01_admitted){kja_fpvm_native::Asset a{};
    a.intake=row;strcpy_s(a.model,row?row->arms_model:"kja_fparms01");strcpy_s(a.camera_hook,"fp_camera");
    strcpy_s(a.clip,row?kja_fpauthored::name(row->family,kja_fpauthored::Action::idle):"fp_idle");
    a.camera_fov_degrees=row?row->fov_v:58.715507f;a.revision=f.id.asset_revision;
   fpvm01_admitted=fpvm01_ops.configure(a);
    if(!fpvm01_admitted)fpr_resource_failure="configure_refused";
  }
  if(fpvm01_admitted){fpvm01_admitted_row=row;++fpvm01_resources_epoch;
    fpr_fail_row=nullptr;fpr_fail_load=fpr_fail_rev=0;}
  else{fpvm01_admitted_row=nullptr;++fpvm01_refusals;f.enabled=false;fpr_fail_row=row;fpr_fail_load=f.id.load;fpr_fail_rev=f.id.asset_revision;
   log("FPVM01 admit refused arms=%s family=%d revision=%016llx load=%llu refusals=%u (FPRIFLE01 v002: retried on the next load/row change)",
    row?row->arms_model:"kja_fparms01",row?int(row->family):-1,static_cast<unsigned long long>(f.id.asset_revision),static_cast<unsigned long long>(f.id.load),fpvm01_refusals);
   // PINHOOK01 v001 (Claude 2026-11-09): name the refusing gate (showcase 8 refused silently on a detoured code pin).
   log("FPVM01 admit detail row_valid=%d code=%d weapon_code=%d (PINHOOK01 v001)",int(!row||kja_fpintake::valid(*row)),
    int(kja_fpvm_native::qualify_code()),int(kja_fpweapon_native::qualify()));
   }
 }
 f.enabled=f.enabled&&fpvm01_admitted&&fpvm01_admitted_load==f.id.load&&fpvm01_admitted_row==row;
 kja_fpweapon::Frame equipped{};equipped.arms=f;equipped.poll=captured.poll;equipped.resources=fpvm01_resources_epoch;
 equipped.drawn=input02_drawn;captured.resources=equipped.resources;
 if(f.visible()&&!kja_fpweapon_native::capture(captured,equipped.equipment))equipped.arms.enabled=false;
 equipped.action.owner=fpvm01_action_owner(equipped);
  equipped.intake=row;
  equipped.weapon_class[0]=polled_equipment.right.weapon_class;
  equipped.weapon_class[1]=kja_fpweapon::present(equipped.equipment.hands[1].id)?polled_equipment.left.weapon_class:0;
  if(row&&row==fpvm01_admitted_row&&fpvm01_admitted){equipped.intake_resources=fpvm01_resources_epoch;equipped.intake_appearance=f.id.appearance;}
 if(!equipped.drawn)equipped.holstered_presentation=fpvm01_ops.retains_holstered(equipped);
 return equipped;
}
// World geometry precedes the private HUD draw. Keep a native/FP1 projection
// available until this camera pass actually receives private pixels.
uint64_t fp350_drawn_serial=0;
bool fpvm01_private_admitted350();
void fpvm01_release_pass(){fp350_drawn_serial=0;fpvm01_visibility.clear();fpvm01_width=fpvm01_height=0;}
bool fpvm01_mask_pending(){return fpvm01_visibility.active();}
void fpvm01_masks_committed(bool dedicated){
 // commit_masks also arms the private renderer. A prepared HUD overlay may
 // proceed over a visible native fallback without taking ownership of its root.
 if(dedicated||fpvm01_private_admitted350())fpvm01_visibility.commit_masks();else fpvm01_release_pass();
}
// Resolve each exact resource on its own direct world hand attachment. Other
// effects, children and sockets are not masking targets. No admission widened.
bool fpvm01_world_binding(uintptr_t body,const kja_fpweapon::Snapshot& equipment,kja_fpvis::Pass& found,const kja_fpintake::Row* row=nullptr){
 found.weapon=found.weapon_model=found.weapon_root=found.weapon_node=0;
 found.left_weapon=found.left_weapon_model=found.left_weapon_root=found.left_weapon_node=0;
 if(!kja_fpweapon::grip_resource(equipment,row)||!kja_fpweapon_native::still_current(equipment))return false;
 FpvGraph graph{};if(!fpv01_graph(body,graph))return false;kja_fphands::Root roots[2]{};
 const bool ok=kja_fphands::resolve(equipment,graph,
  [](uintptr_t gob){const auto r=fpv01_root(gob);return kja_fphands::Root{r.gob,r.model,r.part,r.node};},
  [](uintptr_t node){return node?fpv01_name(node):nullptr;},roots);
 if(!ok)return false;
 found.weapon=roots[0].gob;found.weapon_model=roots[0].model;found.weapon_root=roots[0].part;found.weapon_node=roots[0].node;
 found.left_weapon=roots[1].gob;found.left_weapon_model=roots[1].model;found.left_weapon_root=roots[1].part;found.left_weapon_node=roots[1].node;return true;
}
// The retained path uses real private arms/camera ownership. A world weapon
// is neither resolved nor fabricated; all equipment identity remains current.
bool fpvm01_private_binding(kja_fpvis::Pass& p,const kja_fpweapon::Frame& f){
 if(f.drawn||!f.holstered_presentation||!fpvm01_ops.retains_holstered(f))return false;
 kja_fppose_native::Binding b{};if(!fpvm01_ops.camera_binding(f,b))return false;
 p.owned_only=true;p.pose_owner=b.owner;p.private_view=b.view;p.private_scene=b.scene;p.private_arms=b.arms;p.private_camera=b.camera;p.private_weapons=b.weapons;
 p.weapon=p.weapon_model=p.weapon_root=p.weapon_node=0;
 p.left_weapon=p.left_weapon_model=p.left_weapon_root=p.left_weapon_node=0;return p.valid();
}
bool fpvm01_current_pass(kja_fpvis::Pass& p,const kja_fpweapon::Frame& f){
 if(!fpvm01_visibility.active()||GetCurrentThreadId()!=game_thread)return false;
 __try{
  p=fpvm01_visibility.pass();p.frame=frame;p.module=cam_module();
  p.camera=p.module?kja_testkit_native::at<uintptr_t>(p.module,0x40):0;p.body=cam_player_body();
  if(p.owned_only)return fpvm01_private_binding(p,f);
  if(!f.drawn||f.holstered_presentation)return false;
  if(!fpvm01_world_binding(p.body,f.equipment,p,f.intake))return false;return p.valid();
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
bool fpvm01_private_admitted350(){
 if(!fpvm01_visibility.active()||!fpvm01_enabled||fpvm01_owner.faulted())return false;
 const auto equipped=fpvm01_equipped(fpvm01_width,fpvm01_height,0,false);kja_fpvis::Pass p{};
 return fpvm01_current_pass(p,equipped)&&fpvm01_visibility.matches(p,equipped)&&fpvm01_owner.matches(equipped);
}
bool fpvm01_exclusive(){
 return fp350_drawn_serial&&fpvm01_visibility.active()&&
        fp350_drawn_serial==fpvm01_visibility.pass().serial&&fpvm01_private_admitted350();
}
bool fpvm01_world_weapon(uintptr_t gob){return gob&&fpvm01_visibility.active()&&!fpvm01_visibility.pass().owned_only&&(gob==fpvm01_visibility.pass().weapon||gob==fpvm01_visibility.pass().left_weapon);}
void fpvm01_prepare_camera(uintptr_t mod,uintptr_t camera,bool first,int w,int h){
 static kja_fp356::Retry scene_failure, policy_failure;
 fpvm01_release_pass();fp9_outgoing_pass=false;
  if(mdcam13s1_neck_hide())return; // Alt hides the local viewmodel until recentered
 if(!fpvm01_enabled||GetCurrentThreadId()!=game_thread)return;
 uintptr_t body=0;
 __try{if(first)body=cam_player_body();}__except(EXCEPTION_EXECUTE_HANDLER){body=0;}
 if(!first||!mod||!camera||!body||!wglGetCurrentContext()){
  fpr_vm_stage(!first?"third_person":!mod?"no_module":!camera?"no_camera":!body?"no_body":"no_gl_context");
  {fp7_flashes.clear();muzzle2_flashes.clear();}fpvm01_shots.clear();fpvm01_result(fpvm01_owner.hide());return;
 }
 uintptr_t model_token=0,root_token=0;
 __try{model_token=kja_testkit_native::at<uintptr_t>(body,0x84);root_token=kja_testkit_native::at<uintptr_t>(body,0x98);}
 __except(EXCEPTION_EXECUTE_HANDLER){fpr_vm_stage("no_body_identity");fpvm01_shots.clear();fpvm01_result(fpvm01_owner.hide());return;}
 kja_fp356::Key key{mod,camera,body,model_token,root_token,reinterpret_cast<uintptr_t>(wglGetCurrentContext()),
  fpvm01_generation,module_rt.epoch,polled_equipment.player_id,polled_equipment.revision,
  polled_equipment.right.object_id,polled_equipment.left.object_id,w,h,input02_drawn,
  reinterpret_cast<uintptr_t>(fp356_intake),fp356_asset_revision};
 const auto now=GetTickCount64();
 // A cached refusal grants no ownership. Preserve cleanup of a deferred destroy
 // and let an outgoing animation finish through its ordinary retiring branch.
 if(!fpvm01_ops.retiring()&&(!fpvm01_owner.owns_storage()||(fp356_waiting&&!fpvm01_ops.quarantined()&&scene_failure.reason&&!std::strcmp(scene_failure.reason,"not_ready")))&&
    (scene_failure.blocked(key,now,frame)||policy_failure.blocked(key,now,frame)))return;
 if(!fpvm01_ops.retiring()&&fp356_late_failure.blocked(key,now,frame)){
  fpvm01_result(fpvm01_owner.hide());return;
 }
 if(!fpvm01_owner.owns_storage())fp356_waiting=false;
 if(kja_fpsuper::enabled&&kja_fpsuper::resources&&fpsuper01_scope()){fpr_vm_stage("FPSUPER_body_owner");fpvm01_shots.clear();fpvm01_result(fpvm01_owner.hide());return;}
 if(kja_fpfix01::enabled&&body){
  char name[33]{};uintptr_t model=0;
  __try{model=kja_testkit_native::at<uintptr_t>(body,0x84);if(model)std::memcpy(name,reinterpret_cast<const void*>(model+8),32);}
  __except(EXCEPTION_EXECUTE_HANDLER){name[0]=0;}
  if(fpfix01_body_owner(body,name)){fpr_vm_stage("body_owner");fpvm01_shots.clear();fpvm01_result(fpvm01_owner.hide());return;}
 }
 if(fpvm01_ops.retiring()&&input02_drawn&&fp9_equipment_revision==polled_equipment.revision){
  // The same loadout is active again. Complete the outgoing owner's cleanup
  // before preparing today's camera pass from fresh client hand slots.
  const auto retired=fpvm01_owner.hide();fpvm01_result(retired);
  if(retired!=kja_fpweapon::Result::hidden)return;
 }
 if(fpvm01_ops.retiring()){
  const auto serial=++fpvm01_pass_serial;
  if(!fpvm01_ops.projection(fpvm01_hfov,w,h)||!fpvm01_ops.prepare_retiring(frame,serial,w,h,host.paused)){fpvm01_result(fpvm01_owner.hide());return;}
  if(fpvm01_ops.retire_complete()){fpvm01_result(fpvm01_owner.hide());return;}
  fp9_outgoing_pass=true;return; // outgoing private scene never masks the new world equipment
 }
 if(!native_enabled || !kja_fpvm_native::render_slot_available()){
  fpr_vm_stage("native_render_slot");fp7_flashes.clear();muzzle2_flashes.clear();
  fpvm01_shots.clear();fpvm01_result(fpvm01_owner.hide());return;
 }
 auto equipped=fpvm01_equipped(w,h,0,true);kja_fpvis::Pass weapon{};
 const bool retained=!equipped.drawn&&equipped.holstered_presentation;
 key.load=fpvm01_generation; // snapshot may have observed a new generation or skin
 key.intake=reinterpret_cast<uintptr_t>(fp356_intake);key.asset_revision=fp356_asset_revision;
 const char* reason=nullptr;
 if(!equipped.arms.enabled)reason=fpr_fail_load==equipped.arms.id.load&&
    fpr_fail_rev==equipped.arms.id.asset_revision&&fpr_fail_row==equipped.intake&&fpr_resource_failure?
    fpr_resource_failure:"arms_disabled";
 else if(!equipped.arms.visible())reason="arms_not_visible";
 else if(!equipped.visible())reason="equipment_not_current";
 else if(!kja_fpweapon::qualified_grip(equipped))reason="qualified_grip";
 else {
  bool bound=false;
  __try{bound=mod==cam_module()&&body==cam_player_body()&&
   camera==kja_testkit_native::at<uintptr_t>(mod,0x40)&&(retained||fpvm01_world_binding(body,equipped.equipment,weapon,equipped.intake));}
  __except(EXCEPTION_EXECUTE_HANDLER){bound=false;}
  if(!bound)reason="world_binding";
 }
 if(reason){
  policy_failure.refuse(key,now,frame,reason,32,125);
  fpr_vm_stage(reason);fp7_flashes.clear();muzzle2_flashes.clear();fpvm01_shots.clear();
  fpvm01_result(fpvm01_owner.hide());return;
 }
 policy_failure={};
 const bool time_attempt=fp327::active();
 const auto attempt_start=time_attempt?kja::now():0;
 const auto result=fpvm01_owner.prepare(equipped,frame);
 if(result==kja_fpweapon::Result::created)++fpvm01_creates;
 fp9_equipment_revision=polled_equipment.revision;
 const bool prepared=(result==kja_fpweapon::Result::created||result==kja_fpweapon::Result::prepared)&&fpvm01_ops.ready(equipped);
 if(!prepared||!fpvm01_ops.projection(fpvm01_hfov,w,h)){
  const char* why=prepared?"projection":result==kja_fpweapon::Result::created||
   result==kja_fpweapon::Result::prepared?"not_ready":"prepare_refused";
  // A clean empty-scene refusal gets the existing next-frame cutscene recovery
  // once. Further failures for this identity share an elapsed-time back-off.
  if(time_attempt){
   static uint64_t next_cost_report=0;
   if(now>=next_cost_report){
    next_cost_report=now+1000;
    log("FPRETRY356 reason=%s result=%u prepare_ready_ms=%.3f appearance_revision=%llu load=%llu gear=%u",
        why,unsigned(result),kja::age_ms(attempt_start,kja::now(),kja::frequency()),
        equipped.arms.id.appearance,fpvm01_generation,polled_equipment.revision);
   }
  }
  const bool clean=result==kja_fpweapon::Result::deferred&&fpvm01_ops.retryable_create();
  if(clean && fpvm01_ops.source_rejected()){
   why="loaded_asset_refused";
   scene_failure.until_change(key,frame,why);
  }else if(!prepared&&(result==kja_fpweapon::Result::created||result==kja_fpweapon::Result::prepared)&&!fpvm01_ops.quarantined())
   scene_failure.refuse(key,GetTickCount64(),frame,why,32,125);
  else scene_failure.refuse(key,GetTickCount64(),frame,why,250,30000,clean);
  fpr_vm_stage(why);
  fp7_flashes.clear();muzzle2_flashes.clear();fpvm01_shots.clear();
  if(!prepared&&(result==kja_fpweapon::Result::created||result==kja_fpweapon::Result::prepared)&&
     !fpvm01_ops.quarantined()&&fpvm01_owner.matches(equipped)){fp356_waiting=true;return;}
  fpvm01_result(fpvm01_owner.hide());return;}
 kja_fpvis::Pass pass=weapon;pass.serial=++fpvm01_pass_serial;pass.frame=frame;pass.module=mod;pass.camera=camera;pass.body=body;
 if(retained&&!fpvm01_private_binding(pass,equipped)){scene_failure.refuse(key,now,frame,"private_binding",250,30000);fpr_vm_stage("private_binding");{fp7_flashes.clear();muzzle2_flashes.clear();}fpvm01_shots.clear();fpvm01_result(fpvm01_owner.hide());return;}
 if(!fpvm01_visibility.begin(pass,equipped,true)){
  scene_failure.refuse(key,now,frame,"visibility",250,30000);fpr_vm_stage("visibility");
  fpvm01_shots.clear();fpvm01_result(fpvm01_owner.hide());return;
 }
 {fp356_pass_key=key;scene_failure={};fp356_waiting=false;fpr_vm_stage("presenting");
  if(const auto failed=fpvm01_owner.recovered_create_frame()){
   fpcut01_rebuilt_pass=pass.serial;fpcut01_failed_frame=failed;
  }
  fpvm01_width=w;fpvm01_height=h;
  // This pass has a prepared replacement, so the world presenter cannot add a
  // second camera kick, arm pose, convergence solution or recoil layer.
  fpweap02_off();pose_stream.blaster_mask={};
 }
 if(result==kja_fpweapon::Result::created)fpvm01_result(result);
}
// Existing camera owner lends only its override flag for the private pass.
// All compiled KJA writers increment camera_override_version, including CAM03,
// FPV08 and release. The pose bytes/pass/native camera must still match as well.
struct FpvmOverrideApi {
 bool read(kja_fplease::Stamp& s,uint32_t& flag){
  if(GetCurrentThreadId()!=game_thread||!override_on||!fpvm01_visibility.active())return false;
  __try{const auto&p=fpvm01_visibility.pass();
   if(p.frame!=frame||p.module!=cam_module()||p.module!=cam_saved.module||p.camera!=cam_saved.camera||
      !p.camera||kja_testkit_native::at<uintptr_t>(p.module,0x40)!=p.camera)return false;
   if(std::memcmp(reinterpret_cast<void*>(p.camera+0xa8),cam_saved.written_pose,28)||
      std::memcmp(reinterpret_cast<void*>(0xa32a58),cam_saved.written_pose,12)||
      std::memcmp(reinterpret_cast<void*>(0xa32a70),cam_saved.written_pose+3,16))return false;
   s.version=camera_override_version;s.pass=p.serial;s.frame=frame;s.module=p.module;s.camera=p.camera;
   std::memcpy(s.pose,cam_saved.written_pose,28);flag=*reinterpret_cast<volatile uint32_t*>(0xa32a54);return true;
  }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
 }
 bool exchange(const kja_fplease::Stamp& expected,uint32_t old,uint32_t value){
  kja_fplease::Stamp now{};uint32_t flag=0;if(!read(now,flag)||!(now==expected)||flag!=old)return false;
  __try{*reinterpret_cast<volatile uint32_t*>(0xa32a54)=value;MemoryBarrier();return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
 }
};
// Current world projection is captured separately, before suspending the override.
// The equality checks above prove that the world camera pose equals the override.
bool fpvm01_world_camera(kja_fpmuzzle::Camera& out){
 FpvmOverrideApi api;kja_fplease::Stamp s{};uint32_t flag=0;if(!api.read(s,flag)||flag!=1)return false;
 return kja_fppose_native::Native::snapshot_camera(s.camera,fpvm01_width,fpvm01_height,out,true);
}
kja_fpmuzzle::Context fpvm01_muzzle_context(const kja_fpweapon::Frame& f){
 kja_fpmuzzle::Context c{};c.session=vfx01.session;c.epoch=vfx01.epoch;c.frame=frame;
 c.load=f.equipment.load;c.resources=f.equipment.resources;c.appearance=f.equipment.appearance;
 c.actor=fpvm01_actor;c.area=fpvm01_area;c.revision=polled_equipment.revision;
 c.item[0]=polled_equipment.right.object_id;c.item[1]=polled_equipment.left.object_id;
 c.active=f.visible()&&f.drawn&&fpvm01_admitted;c.paused=f.arms.paused;return c;
}
bool fpvm01_accept(const kja_vfx_event& e,const kja_loadout& gear,kja_fpmuzzle::Context& out){
 out={};
 if(fp356_waiting||!fpvm01_enabled||!fpvm01_admitted||!input02_drawn||GetCurrentThreadId()!=game_thread||!fpvm01_owner.owns_storage()||
    fpvm01_owner.faulted()||fpvm01_ops.quarantined()||!kja_fpmuzzle_native::qualify_trace())return false;
 const auto match=kja_fpauthored::match_fire(e,gear,vfx01.epoch);if(!match.ok())return false;
 const auto f=fpvm01_equipped(1,1,0,false);
 if(!f.visible()||!f.drawn||f.arms.paused||!kja_fpweapon::qualified_grip(f)||!fpvm01_owner.matches(f))return false;
 out=fpvm01_muzzle_context(f);
 if(!out.valid()){out={};return false;}
 ++fpvm01_muzzle_hands[match.hand];return true;
}
unsigned fpvm01_muzzle_shifted=0,fpvm01_muzzle_fallback=0;
kja_fpintake::PresentationSample fpvm01_last_sample{};
kja_fpmuzzle::Obstruction fpvm01_obstruction(const kja_fpmuzzle::Context& expected,kja_fpmuzzle::V from,kja_fpmuzzle::V to){
 if(GetCurrentThreadId()!=game_thread||expected.frame!=frame||expected.load!=fpvm01_generation||
    expected.actor!=fpvm01_actor||expected.area!=fpvm01_area)return {};
 __try{const auto server=kja_cb_native::server(),pc=server?kja_cb_native::creature(server,expected.actor):0;
  if(!pc||kja_cb_native::field<uint32_t>(pc,0x90)!=expected.area||kja_cb_native::hp(pc)<=0)return {};
  const auto area=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(pc);
  return kja_fpmuzzle_native::trace(area,expected.actor,from,to);
 }__except(EXCEPTION_EXECUTE_HANDLER){return {};}
}
void fpvm01_flush_muzzle(const kja_fpweapon::Frame& equipped,const kja_fpvis::Pass& pass,const kja_fpmuzzle::Camera& world){
 const auto context=fpvm01_muzzle_context(equipped);fpvm01_last_sample={};
 vfx01.fp_flush(context,pass.serial,[&](const kja_fpmuzzle::Pending&p,uint64_t serial,kja_fpmuzzle::Emission&out){
  kja_fpmuzzle::Camera preview{};kja_fpmuzzle::V muzzle{};
  if(!fpvm01_ops.current_pose(frame,serial,preview,(p.fire.flags&KJA_VFX_LEFT)?1:0,muzzle))return kja_fpmuzzle::Resolve::refused;
  bool shifted=false;const auto result=kja_fpmuzzle::obstructed_plan(p,muzzle,preview,world,fpweap02.cfg.converge_m,
   [&](kja_fpmuzzle::V a,kja_fpmuzzle::V b){return fpvm01_obstruction(context,a,b);},out,shifted);
  kja_fppose_native::Binding binding{};
  if(result==kja_fpmuzzle::Resolve::ready&&fpvm01_ops.camera_binding(equipped,binding)){
   const unsigned hand=(p.fire.flags&KJA_VFX_LEFT)?1u:0u;
   fpvm01_last_sample=kja_fpintake::presentation_sample(context,p,serial,binding.owner,frame,
    equipped.equipment.hands[hand].model,muzzle,preview,world,out,shifted);
   if(fp7_flash_enabled){
    if(kja_muzzle2::enabled){kja_vfx_ammo ammo{};if(vfx01.warmed_ammo(p.fire,ammo))
     muzzle2_flashes.submit(p,muzzle,shifted,kja_muzzle2::select(p.fire.base_item,p.fire.weapon_class,ammo.model,
      equipped.weapon_class[0]==KJA_W_PISTOL&&equipped.weapon_class[1]==KJA_W_PISTOL));
    }else fp7_flashes.submit(p,muzzle,shifted);
   }
  }
  if(shifted)++fpvm01_muzzle_shifted;else ++fpvm01_muzzle_fallback;return result;
 });
 gunplay01_prepare(context,pass.serial,world);
}
// Owned action facts are sampled at the same completed camera boundary as the
// fresh shot latch. No native event or cooldown is invented from wall time.
kja_fpaction::Input fpvm01_action_input(const kja_fpweapon::Frame& f){
 kja_fpaction::Input a{};a.available=f.visible();a.armed=f.drawn;a.paused=f.arms.paused;
 a.busy=!fpvm01_actions_enabled||f.arms.loading||f.arms.dialogue||f.arms.menu||
  kja_force02::yielding()||kja_item_runtime::animation.live()||control.lease_now()||
  (!a.paused&&(host.gui||control.script_hold||control.resume_wait));
 const auto producer=combat_stream.cursor.session;
 // Module epoch stays stable through pause; CB host epoch intentionally changes
 // when combat suspends. It belongs in the heat proof, not the held-pose key.
 a.owner=fpvm01_action_owner(f);
 if(!fpvm01_actions_enabled||!a.owner.valid())return a;
 const auto now=kja::now(),freq=kja::frequency();kja_cb_ja peer{};kja_ja_block j{};
 const auto& state=combat_stream.state;
 const bool peer_ok=combat_stream.mapping.data&&kja_cb::read(combat_stream.mapping.data->ja,peer)&&
  peer.producer_session==producer&&kja_cb::fresh(peer.qpc,now,freq);
 const bool state_ok=state.host_epoch&&state.player_id==fpvm01_actor&&state.player_hp>0&&
  state.area_id==fpvm01_area&&(state.flags&KJA_CB_ENABLED)&&kja_cb::fresh(state.qpc,now,freq);
 const kja_heat_identity::Owner heat{state.host_epoch,fpvm01_actor,polled_equipment.revision,
  polled_equipment.right.object_id,0,polled_equipment.right.weapon_class,producer};
 if(!a.busy&&peer_ok&&state_ok&&kja_heat_native::rt.have_status){
  a.heat_verified=kja_heat_identity::matches(kja_heat_native::rt.status,heat,now,freq);
  a.overheated=a.heat_verified&&kja_heat_identity::overheated(kja_heat_native::rt.status);
 }
 // Pause freezes the displayed action; do not consume stale heat as cooldown,
 // erase the last quiet derivative, or accumulate inspection time during pause.
 if(a.paused)return a;
 bool threatened=state.entity_count>KJA_CB_ENTITIES;
 for(uint32_t n=0;!threatened&&n<state.entity_count;++n)
  if((state.entities[n].flags&KJA_CB_ALIVE)&&!(state.entities[n].flags&kja_companion::Party)&&state.entities[n].hp>0)threatened=true;
 bool keys=output.mouse_buttons!=0;for(auto k:output.keys_down)keys=keys||k!=0;
 const bool ja_ok=shared&&kja::read(shared->ja,j)&&j.qpc&&j.qpc<=now&&now-j.qpc<=freq*150/1000&&
  j.ack_command_seq==output.command_seq&&(j.flags&(KJA_JA_RUNNING|KJA_JA_ON_GROUND))==(KJA_JA_RUNNING|KJA_JA_ON_GROUND)&&
  !(j.flags&(KJA_JA_DEAD|KJA_JA_PAUSED|KJA_JA_FOLLOWING|KJA_JA_IN_AIR|KJA_JA_FORCE_JUMP|KJA_JA_WALL_MOVE|KJA_JA_ACROBATIC));
 const double speed2=double(j.velocity_k2.x)*j.velocity_k2.x+double(j.velocity_k2.y)*j.velocity_k2.y+double(j.velocity_k2.z)*j.velocity_k2.z;
 a.quiet_verified=fpvm01_action_quiet.sample(a.owner.session,j.frame,ja_ok,
  a.available&&!a.busy&&peer_ok&&state_ok&&host.player_valid&&host.native_qualified&&host.foreground&&!host.in_combat&&!threatened&&!keys,
  j.view_yaw_k2,j.view_pitch_deg,j.feet_k2.x,j.feet_k2.y,j.feet_k2.z,speed2);
 return a;
}
kja_fprun::Movement fpvm01_movement_input(const kja_fpweapon::Frame& f){
 const auto now=kja::now(),freq=kja::frequency();kja_ja_block j{};kja_cb_ja peer{};
 const auto producer=combat_stream.cursor.session;const auto& state=combat_stream.state;
 const bool sampled=shared&&kja::read(shared->ja,j);
 const bool fresh=sampled&&freq>0&&j.qpc&&j.qpc<=now&&now-j.qpc<=freq*150/1000;
 const bool peer_ok=combat_stream.mapping.data&&kja_cb::read(combat_stream.mapping.data->ja,peer)&&
  peer.producer_session==producer&&kja_cb::fresh(peer.qpc,now,freq);
 const bool state_ok=state.host_epoch&&state.player_id==fpvm01_actor&&state.player_hp>0&&
  state.area_id==fpvm01_area&&(state.flags&KJA_CB_ENABLED)&&kja_cb::fresh(state.qpc,now,freq);
 const bool owned=f.visible()&&!f.action.busy&&host.player_valid&&host.native_qualified&&host.foreground&&peer_ok&&state_ok;
 return kja_fprun::observe(f.action.owner,j,fresh,j.ack_command_seq==output.command_seq,owned);
}
void fpvm01_finish_camera(uintptr_t mod,uintptr_t camera,bool first,int w,int h){
 if(!fpvm01_visibility.active())return;
 auto equipped=fpvm01_equipped(w,h,0,false);kja_fpvis::Pass p{};
 bool ready=first&&fpvm01_current_pass(p,equipped)&&p.module==mod&&p.camera==camera&&
  fpvm01_visibility.matches(p,equipped)&&fpvm01_owner.matches(equipped);
 if(ready){
  const auto previous=fpvm01_shot_serial;
  const auto shot=fpvm01_shots.take(equipped.equipment,vfx01.session,vfx01.epoch,
   equipped.visible(),equipped.arms.paused,{fpvm01_shot_serial,fpvm01_shot_hand},GetTickCount64());
  fpvm01_shot_serial=shot.serial;fpvm01_shot_hand=shot.hand;equipped.motion_hand=shot.hand;
  equipped.motion_shot=fpvm01_shot_serial;equipped.motion_fresh_shot=previous!=fpvm01_shot_serial;
  equipped.motion_aim=kja_fprifle::Aim::unavailable;
  equipped.action=fpvm01_action_input(equipped);
  // Only this frame's already accepted GUNSL01 event may start a draw. A load,
  // swap, initial drawn state or old shared-memory event cannot synthesize one.
  const auto& draw=gunsl01_event;
  if(gunsl01_frame==frame&&draw.serial&&draw.owner.producer==combat_stream.cursor.session&&
     draw.owner.epoch==combat_stream.state.host_epoch&&draw.owner.actor==equipped.action.owner.actor&&
     draw.owner.revision==equipped.action.owner.equip_revision&&draw.owner.right==equipped.action.owner.weapon&&
     draw.owner.left==equipped.action.owner.left_weapon)
   equipped.authored_draw={equipped.action.owner,draw.serial,0,true};
  equipped.movement=fpvm01_movement_input(equipped);equipped.flourish_request=fp10_flourish_request;
  // Reuse the already qualified producer/ack/motion ownership. Angles are
  // protocol-defined radians yaw / degrees pitch; derivative uses sample time.
  kja_ja_block feel_sample{};const auto feel_freq=kja::frequency();
  auto& observation=equipped.feel_observation;
  if(equipped.movement.fresh&&feel_freq>0&&shared&&kja::read(shared->ja,feel_sample)&&
     feel_sample.frame==equipped.movement.sample){
   const double fp10_speed2=double(feel_sample.velocity_k2.x)*feel_sample.velocity_k2.x+double(feel_sample.velocity_k2.y)*feel_sample.velocity_k2.y+double(feel_sample.velocity_k2.z)*feel_sample.velocity_k2.z;
   equipped.flourish_stationary=equipped.movement.grounded&&std::isfinite(fp10_speed2)&&fp10_speed2<.0001;
   observation.sample=feel_sample.frame;observation.seconds=double(feel_sample.qpc)/feel_freq;
   observation.yaw_rad=feel_sample.view_yaw_k2;observation.pitch_deg=feel_sample.view_pitch_deg;
   observation.grounded=equipped.movement.grounded;observation.running=equipped.movement.running;
   const auto locomotion=kja_anim_class::kind(feel_sample.legs_anim);
   const double horizontal_speed2=double(feel_sample.velocity_k2.x)*feel_sample.velocity_k2.x+double(feel_sample.velocity_k2.y)*feel_sample.velocity_k2.y;
   observation.moving=observation.grounded&&horizontal_speed2>0&&(locomotion==kja_anim_class::walk||locomotion==kja_anim_class::run);
   observation.valid=feel_sample.ack_command_seq==output.command_seq;
   auto& next=equipped.next_observation;
   next.sample=feel_sample.frame;next.seconds=observation.seconds;next.vz=feel_sample.velocity_k2.z;
   const unsigned required=KJA_JA_RUNNING|KJA_JA_INPUT_LIVE;
   const unsigned refused=KJA_JA_DEAD|KJA_JA_PAUSED|KJA_JA_FOLLOWING|KJA_JA_WALL_MOVE|KJA_JA_ACROBATIC;
   next.valid=observation.valid&&(feel_sample.flags&required)==required&&!(feel_sample.flags&refused);
   next.grounded=next.valid&&(feel_sample.flags&KJA_JA_ON_GROUND)&&!(feel_sample.flags&KJA_JA_IN_AIR);
   next.moving=observation.moving;
   next.airborne=next.valid&&(feel_sample.flags&KJA_JA_IN_AIR)&&!(feel_sample.flags&KJA_JA_ON_GROUND);
   // Existing read-only contact transport, not an inferred render oscillator.
   const auto contact=kja_footstep_native::view();kja_pose_block_v2 header{};
   if(contact&&kja_footstep_native::mapping_ok(*contact)&&kja_footstep_native::read_header(contact->entities[0],header)&&
      contact->entity_count>0&&header.frame==feel_sample.frame&&header.k2_object_id==0&&
      (header.flags&(KJA_POSE_VALID|KJA_POSE_JA_OWNED))==(KJA_POSE_VALID|KJA_POSE_JA_OWNED)&&header.qpc&&header.qpc<=feel_sample.qpc&&
      feel_sample.qpc-header.qpc<=uint64_t(feel_freq/10)){
    next.contact_valid=kja_fp7::contact_producer_qualified;next.contact_word=header.reserved[0];next.generation=header.entity_generation;next.epoch=header.ownership_epoch;
   }
  }
  fp7_last_input=equipped.next_observation;
  kja_fpmuzzle::Camera world{};
  ready=fpvm01_world_camera(world)&&fpvm01_ops.prepare_pose(equipped,frame,p.serial);
  // Pair removal/rebind is permitted only inside the runtime's single pose
  // preparation. Refresh its changed generation/count before downstream masks
  // and HUD revalidate. Surviving view/scene/arms/camera tokens cannot change.
  if(ready&&p.owned_only){
   kja_fpvis::Pass completed=p;
   ready=fpvm01_private_binding(completed,equipped)&&fpvm01_visibility.refresh_owned(completed,equipped,true);
  }
  if(ready&&equipped.drawn){
   float flash_dt=0;
   if(kja_fppose_native::Native::delta(flash_dt)){
    if(kja_muzzle2::enabled)muzzle2_flashes.prepare(fpvm01_muzzle_context(equipped),p.serial,flash_dt,equipped.arms.paused);
    else fp7_flashes.prepare(fpvm01_muzzle_context(equipped),p.serial,flash_dt,equipped.arms.paused);
   }
   else {fp7_flashes.clear();muzzle2_flashes.clear();}
   fpvm01_flush_muzzle(equipped,p,world);
  }else {fp7_flashes.clear();muzzle2_flashes.clear();}
  if(!equipped.drawn){fpvm01_shots.clear();vfx01.fp_pending.clear();} // creates only already-accepted visual IDs before traversal
 }
 if(!ready){
  fp356_late_refusal("camera_finish");
  fp7_flashes.clear();muzzle2_flashes.clear();fpvm01_shots.clear();
  if(first)fp356_restore_native_body();else fpv01_restore_body();
  fpvm01_result(fpvm01_owner.hide());
 }
}
void fpvm01_underlay(uintptr_t,float dt){
 if(fp9_outgoing_pass&&fpvm01_enabled&&GetCurrentThreadId()==game_thread){
  fp9_outgoing_pass=false;FpvmOverrideApi api;kja_fplease::Lease<FpvmOverrideApi> lease(api);bool restored=false;
  if(lease.acquire()){__try{if(!fpvm01_ops.draw_retiring(frame))fpvm01_ops.quarantine();}__finally{restored=lease.release();}}
  if(!restored)fpvm01_ops.quarantine();return;
 }
 if(!fpvm01_enabled||GetCurrentThreadId()!=game_thread||!fpvm01_visibility.active())return;
 // Repeated native HUD calls in one camera pass do not advance or draw twice.
 if(fpvm01_visibility.consumed())return;
 GLint vp[4]{};if(wglGetCurrentContext())glGetIntegerv(GL_VIEWPORT,vp);
 auto equipped=fpvm01_equipped(vp[2],vp[3],dt,false);kja_fpvis::Pass pass{};
 if(!fpv01_render||!fpvm01_current_pass(pass,equipped)||!fpvm01_visibility.consume(pass,equipped)||!fpvm01_owner.matches(equipped)){
  fp356_late_refusal("hud_pass");
  {fp7_flashes.clear();muzzle2_flashes.clear();}fpvm01_shots.clear();fpv01_restore_body();fpvm01_result(fpvm01_owner.hide());return;
 }
 // Render-only: no motion clock or fresh-shot consumption in the HUD callback.
 FpvmOverrideApi override_api;kja_fplease::Lease<FpvmOverrideApi> lease(override_api);
 auto result=kja_fpweapon::Result::fault;bool restored=false;
 if(lease.acquire()){
  __try{
    if (!fp327::active()) result=fpvm01_owner.draw_prepared(equipped);
    else {
        fp327_gpu::begin(fp327_gpu::vm,1,frame,polled_equipment.player_id,polled_equipment.revision);
        __try { result=fpvm01_owner.draw_prepared(equipped); }
        __finally { fp327_gpu::end(fp327_gpu::vm,1); }
    }
   if(result==kja_fpweapon::Result::drawn)gunplay01_draw(fpvm01_muzzle_context(equipped),pass.serial);
   if(result==kja_fpweapon::Result::drawn&&fp7_flash_enabled&&kja_muzzle2::enabled&&muzzle2_flashes.live()){
    kja_fpmuzzle::Camera camera{};kja_fpmuzzle::V unused{};
    if(fpvm01_ops.current_pose(frame,pass.serial,camera,0,unused))
     kja_muzzle2::render_flashes_v2([&](auto draw){muzzle2_draws+=muzzle2_flashes.draw(frame,pass.serial,vp[2],vp[3],camera,
      [&](unsigned hand,kja_fpmuzzle::V& muzzle){kja_fpmuzzle::Camera c{};return fpvm01_ops.current_pose(frame,pass.serial,c,hand,muzzle);},draw);});
   }
   if(result==kja_fpweapon::Result::drawn&&fp7_flash_enabled&&!kja_muzzle2::enabled&&fp7_flashes.live()){
    kja_fpmuzzle::Camera flash_camera{};kja_fpmuzzle::V unused{};
    if(fpvm01_ops.current_pose(frame,pass.serial,flash_camera,0,unused))
     kja_fp7::render_flashes([&](auto draw){fp7_flash_draws+=fp7_flashes.draw(frame,pass.serial,vp[2],vp[3],flash_camera,
      [&](unsigned hand,kja_fpmuzzle::V& muzzle){kja_fpmuzzle::Camera c{};return fpvm01_ops.current_pose(frame,pass.serial,c,hand,muzzle);},draw);});
   }
  }
  __finally{restored=lease.release();}
 }
 if(!restored){fpvm01_ops.quarantine();result=kja_fpweapon::Result::fault;}
 if(result==kja_fpweapon::Result::drawn){
  fp350_drawn_serial=pass.serial;fp356_late_failure={};++fpvm01_draws;
  if (fp327::active()) ++fp327::window.private_draws;
  if(pass.serial==fpcut01_rebuilt_pass&&equipped.drawn&&fpvm01_ops.owned_weapons_visible()){
   fpcut01_rebuilt_pass=0;
   log("FPCUT01 recovered reason=clean_create failed_frame=%llu frame=%u actor=%08x area=%08x rev=%u right=%08x left=%08x class=%u drawn=1",
       static_cast<unsigned long long>(fpcut01_failed_frame),frame,fpvm01_actor,fpvm01_area,polled_equipment.revision,
       polled_equipment.right.object_id,polled_equipment.left.object_id,equipped.weapon_class[0]);
  }
 }
 else{
  fp356_late_refusal("private_draw");
  // The earlier native world pass kept its arms. Release only owned attachments.
  fpvm01_shots.clear();fpv01_restore_body();
 }
 fpvm01_result(result);
}
// Single existing HUD seam. Scene first, then existing optics, then HUD controls.
void fpvm01_composed_underlay(uintptr_t self,float dt){
  if(mdcam13s1_neck_hide())return;
 fp327::timed(fp327::private_draw, [&]{ return fpvm01_underlay(self,dt); });droideye_underlay(self,dt);
}
void fpvm01_frame(){
 if(!fpvm01_enabled||GetCurrentThreadId()!=game_thread)return;
 const auto equipped=fpvm01_equipped(1,1,0,false);const auto& f=equipped.arms;
 // Hidden/third-person/loading cleanup also runs when native HUD is absent.
 // NativeOps defers shared-RIM cleanup and quarantines uncertain failures.
 if(f.paused)fpvm01_shots.clear();
 const auto effects=kja_enemy::runtime.player_effects.mask;
 const bool hard=!f.first_person||!f.actor_alive||f.loading||f.dialogue||
     kja_stun::held(effects)||(effects&KJA_NPC_E_KNOCKDOWN)||fpvm01_ops.quarantined();
 const bool exit=f.menu||(!input02_drawn&&(!fpvm01_ops.uses_authored_clock()||!equipped.holstered_presentation))||fp9_equipment_revision!=polled_equipment.revision;
 if(!fp356_waiting&&!hard&&exit&&fpvm01_owner.owns_storage()&&fpvm01_ops.begin_retiring()){{fp7_flashes.clear();muzzle2_flashes.clear();}fpvm01_shots.clear();vfx01.fp_pending.clear();return;}
 if(hard||(fp356_waiting&&exit)||(!fpvm01_ops.retiring()&&(!f.enabled||(!input02_drawn&&!equipped.holstered_presentation)))){{fp7_flashes.clear();muzzle2_flashes.clear();}fpvm01_shots.clear();fp9_outgoing_pass=false;fpvm01_result(fpvm01_owner.hide());}
}
// FPDISPATCH01 BEGIN: identity wrapper over the existing bounded XQueue.
// This is an input queue, not another action/animation clock. The existing
// authored scheduler still owns accepted shots, clips, pause and native idle.
struct FpvmFlourishIdentity {
 kja_fpaction::Owner owner{};uint64_t load=0,resources=0;const void* row=nullptr;
 uintptr_t module=0;uint32_t area=0;unsigned mode=0;bool private_scene=false;
 bool same(const FpvmFlourishIdentity& b)const{
  return owner.same(b.owner)&&load==b.load&&resources==b.resources&&row==b.row&&
   module==b.module&&area==b.area&&mode==b.mode&&private_scene==b.private_scene;
 }
};
struct FpvmFlourishQueue {
 kja_fprifle01::XQueue queue;FpvmFlourishIdentity identity{};
 bool step(const FpvmFlourishIdentity& current,const kja_flourish::Input& in,
           bool active,bool ready,bool busy,double limit){
  if(!identity.same(current)){queue.reset();identity=current;}
  if(!active||!current.owner.valid()||!std::isfinite(in.t)||
     !std::isfinite(limit)||limit<0||limit>10){queue.reset();return false;}
  // Drawing/raising and actual authored fire/heat defer only this physical X
  // edge. A holster/menu/pause/owner change cancels rather than defers.
  return queue.step(in.t,in.x_edge,true,busy||!ready,true,limit);
 }
 void reset(){queue.reset();identity={};}
};
bool fpvm01_flourish_clip_busy(){
 if(!fpvm01_ops.uses_authored_clock()||!fpvm01_admitted_row)return false;
 const auto* clip=fpvm01_ops.motion_clip_for_diagnostics();
 using A=kja_fpauthored::Action;
 for(auto a:{A::fire,A::fire_right,A::fire_left,A::draw,A::overheat,A::heat_in,A::heat_hold,A::heat_out})
  if(kja_fprun::eq(clip,kja_fpauthored::name(fpvm01_admitted_row->family,a)))return true;
 return false;
}
bool fpvm01_request_flourish(const kja_flourish::Input& in){
 static FpvmFlourishQueue pending;
 const bool first=fpv01_boundary();
 const bool owns=!fpsuper01_scope()&&kja_fp18::blaster_dispatch(first,
  (polled_equipment.flags&KJA_EQUIP_VALID)&&kja_fp4::ranged(polled_equipment.right.weapon_class),
  fpvm01_enabled&&fpvm01_actions_enabled,input02_drawn,!fp356_waiting&&fpvm01_owner.owns_storage()&&!fpvm01_ops.quarantined()&&fpvm01_admitted_row);
 // Keep native FLOURISH04 fallback for real body-arm clips; do not broaden
 // focused bank admission or replace it with a procedural wiggle.
 const bool body_super=fpsuper01_scope()&&fpweap02_live()&&input02_drawn;
 const bool body_samples=body_super||(!owns&&fpweap02_live()&&input02_drawn&&fpbodyanim01_scope());
 const bool body_owns=body_samples||(!owns&&fpweap02_live()&&input02_drawn&&kja_fpweap02::ranged(fpweap02.family)&&kja_fp10::config.body_flourish&&
  !kja_fprifle01::clip_route(kja_fprifle01::route_enabled,unsigned(fpweap02.family)));
 if(!owns&&!body_owns){pending.reset();return false;}
 const auto phase=fpvm01_ops.handling_phase();
 FpvmFlourishIdentity current{};
 current.owner={combat_stream.cursor.session,module_rt.epoch,polled_equipment.player_id,
  polled_equipment.revision,polled_equipment.right.object_id,0,kja_fpweapon::normalized(polled_equipment.left.object_id)};
 current.load=fpvm01_generation;current.resources=fpvm01_resources_epoch;current.row=fpvm01_admitted_row;
 current.module=fpvm01_module;current.area=fpvm01_area;current.mode=unsigned(control.combat_mode);current.private_scene=owns;
 // Mirror the action-input busy authority; in.active also contains current
 // JA ownership, stun/death, native scripted/paused and classic-cursor gates.
 const bool active=first&&in.active&&input02_drawn&&kja_fp10::config.flourish&&
  !host.paused&&!host.gui&&(!owns||!fpvm01_loading)&&!control.script_hold&&!control.resume_wait&&
  !kja_force02::yielding()&&!kja_item_runtime::animation.live()&&!control.lease_now()&&
  (polled_equipment.flags&KJA_EQUIP_VALID)&&
  (body_super?(kja_fpsuper::x_moving||!in.moving):body_samples?!in.moving:(!in.moving||kja_fprifle01::moving_ok))&&(!owns||phase!=kja_fp9::Phase::holster); // CLAUDEFIX16: FPSUPER takes X while moving
 const bool ready=owns?phase==kja_fp9::Phase::ready:fpweap02.pres.state()==kja_fpweap02::State::ready;
 const bool busy=in.attack_edge||(owns&&fpvm01_flourish_clip_busy());
 const bool deliver=pending.step(current,in,active,ready,busy,kja_fprifle01::queue_s);
 if(deliver)++fp10_flourish_request;
 if(in.x_edge||deliver)log("FP18 X route=%s admitted=%d phase=%u active=%d busy=%d queued=%d delivered=%d",
  body_super?"body_supermodel":owns?"private_authored":body_samples?"body_native_samples":"body_procedural",int(fpvm01_admitted_row!=nullptr),unsigned(phase),int(active),int(busy),int(pending.queue.pending>=0),int(deliver));
 // Ownership consumes X even while cancelled/deferred: never silently invoke
 // the third-person fallback over the private scene.
 return true;
}
// FPDISPATCH01 END
bool fpvm01_block_fire(){
 if(!kja_fp9::config.enabled||!kja_fp9::config.block_fire||!fpvm01_enabled||!fpvm01_actions_enabled||!fpv01_boundary()||!control.active||host.paused||host.gui||!(polled_equipment.flags&KJA_EQUIP_VALID)||!kja_fp4::ranged(polled_equipment.right.weapon_class))return false;
 static kja_fp18::DrawGate gate;static bool previous=false;
 const auto family=fpvm01_admitted_row?fpvm01_admitted_row->family:kja_fprun::Family::rifle;
 const auto phase=fpvm01_ops.handling_phase();
 const auto id=(uint64_t(polled_equipment.player_id)<<32)^polled_equipment.revision^(fpvm01_generation*0x9e3779b97f4a7c15ull);
 const bool block=gate.step(id?id:1,GetTickCount64(),input02_drawn,
  !fp356_waiting&&fpvm01_owner.owns_storage()&&fp9_equipment_revision==polled_equipment.revision&&phase==kja_fp9::Phase::draw,!fp356_waiting&&fpvm01_owner.owns_storage()&&fp9_equipment_revision==polled_equipment.revision&&phase==kja_fp9::Phase::ready,fpvm01_ops.draw_milliseconds());
 if(block!=previous){log("FP18 fire_block=%d phase=%u family=%u watchdog_ms=%u",int(block),unsigned(phase),unsigned(family),fpvm01_ops.draw_milliseconds()+200);previous=block;}
 return block;
}
void fpvm01_recover_draw_input(bool draw_block,bool busy){
 static kja_fp18::DrawLatch latch[2];
 const bool active=fpvm01_enabled&&fpvm01_actions_enabled&&fpv01_boundary()&&input02_active&&party01_valid&&
  (polled_equipment.flags&KJA_EQUIP_VALID)&&kja_fp4::ranged(polled_equipment.right.weapon_class);
 const auto id=(uint64_t(polled_equipment.player_id)<<32)^polled_equipment.revision;
 for(unsigned hand=0;hand<2;++hand)if(latch[hand].step(id,input02_drawn,input02_attack_down[hand],input02_toggle_down,
  input02_attack_block[hand],draw_block,active,busy)){
  input02_attack_block[hand]=false;log("FP18 draw latch released hand=%u drawn=%d draw_block=%d",hand,int(input02_drawn),int(draw_block));
 }
}
bool fp19_heat_sound(bool ready,kja_fprun::Family family){
 const unsigned index=family==kja_fprun::Family::single||family==kja_fprun::Family::dual?0:family==kja_fprun::Family::heavy?2:1;
 static const char* vent[]={"k19_pvent","k19_rvent","k19_hvent"};
 const char* ref=ready?"k18_click":vent[index];
 bool ok=false; __try{ok=kja_vfx_native::sound(ref,host.feet);}__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
 log("FP19A heat_foley ready=%d family=%u resref=%s result=%d",int(ready),unsigned(family),ref,int(ok));return ok;
}
void fpvm01_configure(const wchar_t* ini){
 kja_fp3::appearance_index.bind_immutable(kja_fp3_generated::appearances,kja_fp3_generated::appearance_count);
 // FPREADY01: canonical new switch in root patch_config.toml, [kja], integer 0/1.
 // Existing FP switches retain their established kja_bridge.ini owner.
 wchar_t fpready_config[MAX_PATH]{};
 const DWORD fpready_n=GetModuleFileNameW(nullptr,fpready_config,MAX_PATH);
 auto fpready_slash=fpready_n&&fpready_n<MAX_PATH?wcsrchr(fpready_config,L'\\'):nullptr;
 kja_fpready01::hitch_safe_clock=true;
 if(fpready_slash&&size_t(fpready_slash-fpready_config)+19<MAX_PATH){
  wcscpy_s(fpready_slash+1,MAX_PATH-size_t(fpready_slash+1-fpready_config),L"patch_config.toml");
  kja_fpready01::hitch_safe_clock=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_hitch_safe_clock",1,fpready_config)!=0;
 }
 log("FPREADY01 hitch_safe_clock=%d scope=private_pose_feel_handling_flash cap_ms=100",int(kja_fpready01::hitch_safe_clock));
 kja_fp19::trace=log;kja_fp19::heat_sink=fp19_heat_sound;
 kja_fp18::sink=fp18_sound;kja_fp18::foley=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_foley",1,ini)!=0;
 kja_fp9::config.draw=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_draw",1,ini)!=0;
 kja_fp9::config.holster=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_holster",1,ini)!=0;
 kja_fp10::config.body_flourish=GetPrivateProfileIntW(L"kja",L"first_person_body_flourish",1,ini)!=0;
 kja_fp10::config.idle=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_idle",1,ini)!=0;
 kja_fp10::config.flourish=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_flourish",1,ini)!=0;
 kja_fp10::config.automatic=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_flourish_auto",1,ini)!=0;
 kja_fp10::config.timeout=std::clamp(int(GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_flourish_idle_ms",18000,ini)),1000,120000)/1000.;
 kja_fpauthored::quiet_timeout=std::clamp(kja_fp10::config.timeout,15.,20.);kja_fpauthored::idle_fidgets=kja_fp10::config.automatic&&kja_fp10::config.idle;
 const wchar_t* fp10_families[]={L"rifle",L"pistol",L"dual",L"heavy"};
 for(unsigned n=0;n<4;++n){wchar_t key[96]{};swprintf_s(key,L"first_person_viewmodel_%s_flourish_ms",fp10_families[n]);kja_fp10::config.seconds[n]=std::clamp(int(GetPrivateProfileIntW(L"kja",key,int(kja_fp10::config.seconds[n]*1000),ini)),250,1500)/1000.;}
 fp10_flourish_request=0;
 kja_fp9::config.enabled=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_handling",1,ini)!=0;
 kja_fp9::config.block_fire=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_draw_blocks_fire",1,ini)!=0;
 const wchar_t* families[]={L"rifle",L"pistol",L"dual",L"heavy"};
 for(unsigned i=0;i<4;++i){auto&p=kja_fp9::config.family[i];
  auto key=[&](const wchar_t*s,int value,int low,int high){wchar_t name[96]{};swprintf_s(name,L"first_person_viewmodel_%s_%s",families[i],s);return std::clamp(int(GetPrivateProfileIntW(L"kja",name,value,ini)),low,high);};
  p.draw=key(L"draw_ms",int(p.draw*1000),150,1500)/1000.;p.holster=key(L"holster_ms",int(p.holster*1000),150,1000)/1000.;
  p.drop=key(L"drop_mm",int(p.drop*1000),200,1500)/1000.;p.back=key(L"back_mm",int(p.back*1000),0,300)/1000.;p.side=key(L"side_mm",int(p.side*1000),-150,150)/1000.;
  p.pitch=key(L"pitch_deg",int(p.pitch),-45,45);p.roll=key(L"roll_deg",int(p.roll),-45,45);p.settle=key(L"settle_percent",int(p.settle*100),0,5)/100.;
  p.forward=key(L"ready_forward_mm",int(p.forward*1000),0,450)/1000.;
 }

 kja_muzzle2::enabled=GetPrivateProfileIntW(L"kja",L"muzzle_flash_v2",1,ini)!=0;
 fp7_flash_enabled=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_flash",0,ini)!=0;
 auto gain=[&](const wchar_t*key){const int n=GetPrivateProfileIntW(L"kja",key,0,ini);return n>=0&&n<=100?double(n)/100.:0.;};
 kja_fp7::requested_gains={gain(L"first_person_viewmodel_bob_gain"),gain(L"first_person_viewmodel_landing_gain"),gain(L"first_person_viewmodel_recoil_gain")};
 kja_fp7::gains=kja_fp7::qualified_gains(kja_fp7::requested_gains);
 // Recoil key reserved but forcibly zero until per-hand authored residual is measured.
 {fp7_flashes.clear();muzzle2_flashes.clear();}
 fpvm01_enabled=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel",1,ini)!=0;
 fpvm01_actions_enabled=GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_actions",1,ini)!=0;
 fpvm01_hfov=float(GetPrivateProfileIntW(L"kja",L"first_person_viewmodel_hfov",96,ini));
 if(fpvm01_hfov<80||fpvm01_hfov>110)fpvm01_hfov=96;
 fpvm01_action_quiet.reset();fpvm01_admitted=false;fpvm01_admitted_row=nullptr;
 if(fpvm01_enabled)kja_hud02::runtime.underlay=fpvm01_composed_underlay;
 log("FP3 production appearances=%u arms=%u weapons=%u hfov=%.1f; director visual/native test pending",unsigned(kja_fp3_generated::appearance_count),unsigned(kja_fp3_generated::arm_count),unsigned(kja_fp3_generated::weapon_count),fpvm01_hfov);
 log("FPVM01 config enabled=%d sealed family registry entries=%u; default assets held; legacy pilot fov_v=58.7155; native/art/live pending",int(fpvm01_enabled),unsigned(kja_fpintake::sealed_count));
}
void fpvm01_status(){
 log("FP9 handling=%d block_fire=%d phase=%u weight=%.4f retiring=%d equipment_revision=%u visibility=qualified_family native_visual_pending=1",int(kja_fp9::config.enabled),int(kja_fp9::config.block_fire),unsigned(fpvm01_ops.handling_phase()),fpvm01_ops.handling_for_diagnostics().weight(),int(fpvm01_ops.retiring()),fp9_equipment_revision);
 log("FP7 input sample=%u valid=%d ground=%d air=%d vz_mps=%.3f contact_word=%08x generation=%u epoch=%u qualification=0/0/0 requested_gains=%.2f/%.2f/%.2f",fp7_last_input.sample,int(fp7_last_input.valid),int(fp7_last_input.grounded),int(fp7_last_input.airborne),fp7_last_input.vz,fp7_last_input.contact_word,fp7_last_input.generation,fp7_last_input.epoch,kja_fp7::requested_gains.bob,kja_fp7::requested_gains.landing,kja_fp7::requested_gains.recoil);
 log("FP7 private_flash=%d accepted=%u duplicates=%u drawn=%u bob_gain=%.2f landing_gain=%.2f recoil_residual=0 native_visual_pending=1",int(fp7_flash_enabled),fp7_flashes.accepted,fp7_flashes.duplicates,fp7_flash_draws,kja_fp7::gains.bob,kja_fp7::gains.landing);
 log("FPMUZZLE01 v2=%d private_accepted=%u private_draw_layers=%u world_selected=%u native_visual_pending=1",int(kja_muzzle2::enabled),muzzle2_flashes.accepted,muzzle2_draws,vfx01.muzzle_v2_world);
 log("FP10 states draw=%d holster=%d idle=%d flourish=%d auto=%d timeout_s=%.3f active=%d cursor_s=%.3f quiet_s=%.3f request=%llu body_flourish=%d native_verified=0 contacts_fixed=0",
  int(kja_fp9::config.draw),int(kja_fp9::config.holster),int(kja_fp10::config.idle),int(kja_fp10::config.flourish),int(kja_fp10::config.automatic),kja_fp10::config.timeout,
  int(fpvm01_ops.flourish_active()),fpvm01_ops.flourish_cursor(),fpvm01_ops.flourish_quiet(),static_cast<unsigned long long>(fp10_flourish_request),int(kja_fp10::config.body_flourish));
 const auto& d=fpvm01_ops.feel_for_diagnostics();
 log("FP6 common contact delta_m=%.6f,%.6f,%.6f pitch=%.4f yaw=%.4f bob=0 landing=0 recoil_residual=0 native_art_pending=1",d.x,d.y,d.z,d.pitch,d.yaw);
 log("FPFAMILY01 registry=%u sealed=%d sample_frame=%llu hand=%u item=%08x model=%s pose_owner=%llu pass=%llu bolt_shifted=%d flash_projection=%d world_flash_emitter_admitted=0",
  unsigned(kja_fpintake::sealed_count),int(fpvm01_admitted_row!=nullptr),static_cast<unsigned long long>(fpvm01_last_sample.frame),fpvm01_last_sample.hand,
  fpvm01_last_sample.item,fpvm01_last_sample.model,static_cast<unsigned long long>(fpvm01_last_sample.pose_owner),static_cast<unsigned long long>(fpvm01_last_sample.pass),
  int(fpvm01_last_sample.bolt_shifted),int(fpvm01_last_sample.flash_projection_ready));
 log("FPACTION03 clip=%s plays=%u serial=%llu hand=%u owned_weapons=%d fire_r=%u fire_l=%u muzzle_admit_r=%u muzzle_admit_l=%u native_playback_unverified=1",
  fpvm01_ops.motion_clip_for_diagnostics(),fpvm01_ops.motion_plays_for_diagnostics(),
  static_cast<unsigned long long>(fpvm01_shot_serial),fpvm01_shot_hand,int(fpvm01_ops.owned_weapons_visible()),
  fpvm01_fire_hands[0],fpvm01_fire_hands[1],fpvm01_muzzle_hands[0],fpvm01_muzzle_hands[1]);
 log("FPMUZZLE03 shifted=%u authoritative_fallback=%u queued=%u discarded=%u native_unverified=1",fpvm01_muzzle_shifted,fpvm01_muzzle_fallback,vfx01.fp_pending.accepted,vfx01.fp_pending.discarded);
 log("FPRIFLE01 clip=%s plays=%u accepted=%u coalesced=%u rejected_sequence=%u serial=%llu ads=unavailable native_playback_unverified=1",
  fpvm01_ops.motion_clip_for_diagnostics(),fpvm01_ops.motion_plays_for_diagnostics(),fpvm01_shots.accepted,fpvm01_shots.coalesced,fpvm01_shots.rejected,fpvm01_shot_serial);
 log("FPVM01 status enabled=%d admitted=%d held=%d quarantined=%d load=%llu draws=%u creates=%u refusals=%u",
  int(fpvm01_enabled),int(fpvm01_admitted),int(fpvm01_owner.owns_storage()),int(fpvm01_ops.quarantined()),fpvm01_generation,fpvm01_draws,fpvm01_creates,fpvm01_refusals);
}

