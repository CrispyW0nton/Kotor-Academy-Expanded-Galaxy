#pragma once
#include <windows.h>
#include <new>
#include "fp_handling_FP9_v001.h"
#include "freelook_bridge_FREELOOK02_v001.h"
#include "fp_states_FP18_v001.h"
#include "fp_states_FP19A_v001.h"
#include "fp_states_FP10_v001.h"
#include "fp_states_FP15_v001.h"
#include "fp_actions_motion_FPACTION02_v001.h"
#include "fp_layers_hook_FP4_v001.h"
#include "fp_run_dispatch_FPRUN01_v001.h"
#include "fp_pose_native_FPMUZZLE02_v001.h"
#include "fp_weapon_core_FPWEAPON01_v001.h"
#include "fp_viewmodel_native_FPVM01_v001.h"
#include "fp_weapon_pins_FPWEAPON01_v001.h"
namespace kja_fpweapon_native {
static_assert(sizeof(void*)==4,"Retail KOTOR II x86 only");
template<class T>inline T& at(uintptr_t p,size_t o=0){return *reinterpret_cast<T*>(p+o);}
inline uintptr_t slot(uintptr_t p,size_t o){return at<uintptr_t>(at<uintptr_t>(p),o);}
// FPBRINGUP01 v001 (Claude 2026-11-09): source lines that refused or quarantined this layer, newest first.
// Logged by the bridge when the viewmodel faults, so each native refusal names itself in one run.
struct Diag{unsigned first,last,count,recent[6];};
inline Diag& diag(){static Diag d{};return d;}
inline bool mark(unsigned line){auto&d=diag();if(!d.first)d.first=line;if(d.last!=line){for(unsigned i=5;i>0;--i)d.recent[i]=d.recent[i-1];d.recent[0]=line;}d.last=line;++d.count;return true;}
inline bool qualify(){__try{if(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))!=0x400000)return false;for(const auto& p:weapon_pins)if(std::memcmp(reinterpret_cast<const void*>(p.address),p.bytes,p.length))return false;return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
// Captures are consumed immediately on the admitted game/render thread. The host
// owns load, appearance and effective-resource revisions; none is a native pointer.
struct Capture {uint64_t poll=0,load=0,resources=0,appearance=0;uint32_t actor=0,area=0;uintptr_t client=0,creature=0;};
inline bool capture_raw(const Capture& c,kja_fpweapon::Snapshot& out,bool resources_required=true){
 if(!c.poll||!c.load||(resources_required&&!c.resources)||!c.actor||!c.area||!c.client||!c.creature)return false;
 const auto app=at<uintptr_t>(0xa1b4a4);if(!app||at<uintptr_t>(app,4)!=c.client)return false;
 if(reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(c.client)!=c.creature||reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(0x73f550)(c.client,c.actor)!=c.creature||at<uint32_t>(c.creature,4)!=c.actor)return false;
 kja_fpweapon::Snapshot s{};s.poll=c.poll;s.load=c.load;s.resources=c.resources;s.appearance=c.appearance;s.actor=c.actor;s.area=c.area;s.client=c.client;s.creature=c.creature;
 for(unsigned n=0;n<2;++n){
  const auto id=reinterpret_cast<uint32_t(__thiscall*)(uintptr_t,int)>(0x76e610)(c.creature,n?0x20:0x10);auto& h=s.hands[n];
  if(!kja_fpweapon::present(id))continue;
  const auto item=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(0x73f530)(c.client,id);
  if(!item||at<uint32_t>(item,0x14)!=id||at<uint32_t>(item,0x160)!=c.actor)return false;
  h.id=id;h.native_identity=item;h.base_item=at<uint32_t>(item,0xc);h.variation=at<uint8_t>(item,0x11c);h.gender=at<uint8_t>(item,0x11d);
  // CreateItem0x801fa0 chooses actual/default resource then copies its CResRef to
  // full CSWCItem+0x128 (00802366 add ecx,128; call710ca0). Internal MDL name
  // or baseitems filename synthesis would not preserve that fallback identity.
  std::memcpy(h.model,reinterpret_cast<void*>(item+0x128),16);h.model[16]=0;
  bool ended=false;for(unsigned k=0;k<16;++k){if(!h.model[k])ended=true;else if(ended)return false;}
 }
 if(!(resources_required?s.valid():s.identity_valid()))return false;out=s;return true;
}
inline bool capture(const Capture& c,kja_fpweapon::Snapshot& out){out={};if(!qualify())return false;__try{return capture_raw(c,out);}__except(EXCEPTION_EXECUTE_HANDLER){out={};return false;}}
inline bool capture_identity(const Capture&c,kja_fpweapon::Snapshot&out){out={};if(!qualify())return false;__try{return capture_raw(c,out,false);}__except(EXCEPTION_EXECUTE_HANDLER){out={};return false;}}
inline Capture context(const kja_fpweapon::Snapshot& s){return {s.poll,s.load,s.resources,s.appearance,s.actor,s.area,s.client,s.creature};}
inline bool still_current(const kja_fpweapon::Snapshot& s){kja_fpweapon::Snapshot now{};return capture(context(s),now)&&now.same_content(s);}

// Only the wrapper below binds this API to its own arms scene/accessor. The list
// checks establish that native mutations have not reordered/replaced our entries;
// no list entry is used to discover a world/GUI arms Gob.
class NativePairApi {
 const kja_fpintake::Row* intake_=nullptr;
 kja_fpload_native::Creator* loaded_[2]{};
 uintptr_t scene_=0,arms_=0;uintptr_t owned_[2]{};unsigned count_=0;DWORD thread_=0;bool uncertain_=false;
 bool thread_ok()const{return thread_&&thread_==GetCurrentThreadId();}
 bool scene_ok()const {
  if(!scene_||!arms_||at<int>(scene_,0x20)!=int(1+count_))return !mark(__LINE__);
  const auto get=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,int)>(0x4184b0);
  if(get(scene_,0)!=arms_||at<uintptr_t>(arms_,0x94)!=at<uintptr_t>(scene_,0x14))return !mark(__LINE__);
  for(unsigned i=0;i<count_;++i)if(get(scene_,int(i+1))!=owned_[i])return !mark(__LINE__);
  return true;
 }
 uintptr_t add_raw(const char* model){
  if(count_>=2||!scene_ok())return 0;
  const auto source=kja_fpload::find(model,count_?kja_fpload::Role::left:kja_fpload::Role::right,intake_);
  if(!source||loaded_[count_])return 0;
  loaded_[count_]=new(std::nothrow) kja_fpload_native::Creator;
  if(!loaded_[count_]||!loaded_[count_]->api.configure())return 0;
  const auto gob=loaded_[count_]->witness.create(scene_,*source);
  if(!gob||gob==arms_||(count_&&gob==owned_[0]))return 0;
  owned_[count_++]=gob;
  if(!scene_ok()||slot(gob,0)!=0x459d00||slot(gob,0x50)!=0x461670||slot(gob,0x58)!=0x461600||slot(gob,0x10c)!=0x4587f0||at<uintptr_t>(gob,0x1b4))return 0;
  return gob;
 }
 bool attach_raw(uintptr_t gob,const char* hook){
  if(!scene_ok()||!count_||owned_[count_-1]!=gob)return !mark(__LINE__);
  if(!reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const char*)>(0x4587f0)(arms_,hook))return !mark(__LINE__);
  const auto behavior=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uintptr_t,const char*,int)>(0x461670)(gob,arms_,hook,0);
  return behavior&&at<uintptr_t>(gob,0x1b4)==behavior&&at<uintptr_t>(gob,0x94)==at<uintptr_t>(scene_,0x14)&&scene_ok();
 }
 bool detach_raw(uintptr_t gob){
  if(!scene_ok()||!count_||owned_[count_-1]!=gob)return !mark(__LINE__);
  // This destroys the attach behavior and unregisters all six parent callbacks.
  // A fault can occur after +1b4 is cleared; never infer successful detach solely
  // from that field and never retry uncertain destructor work.
  reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t)>(0x461600)(gob,0);
  return at<uintptr_t>(gob,0x1b4)==0;
 }
 bool remove_raw(uintptr_t gob){
  if(!scene_ok()||!count_||owned_[count_-1]!=gob||at<uintptr_t>(gob,0x1b4))return !mark(__LINE__);
  const int index=int(count_);
  if(!reinterpret_cast<int(__thiscall*)(uintptr_t,int,int)>(0x418430)(scene_,index,1))return !mark(__LINE__);
  auto* source=loaded_[count_-1];
  if(!source||!source->witness.owner_destroyed())return !mark(__LINE__);
  delete source;loaded_[count_-1]=nullptr;owned_[--count_]=0;return scene_ok();
 }
public:
 bool bind(uintptr_t scene,uintptr_t arms,const kja_fpintake::Row* intake=nullptr){intake_=intake;if(uncertain_||scene_||!scene||!arms)return !mark(__LINE__);thread_=GetCurrentThreadId();scene_=scene;arms_=arms;__try{if(!scene_ok()){uncertain_=mark(__LINE__);return !mark(__LINE__);}return true;}__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}}
 bool reset_after_clear(){if(uncertain_||count_||!thread_ok())return !mark(__LINE__);scene_=arms_=0;return true;}
 uintptr_t add(const char* model){if(!thread_ok()||uncertain_||!kja_fpweapon::resref_ok(model))return 0;__try{auto p=add_raw(model);if(!p)uncertain_=mark(__LINE__);return p;}__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return 0;}}
 bool attach(uintptr_t p,const char* hook){if(!thread_ok()||uncertain_)return !mark(__LINE__);__try{bool ok=attach_raw(p,hook);if(!ok)uncertain_=mark(__LINE__);return ok;}__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}}
 bool detach(uintptr_t p){if(!thread_ok()||uncertain_)return !mark(__LINE__);__try{bool ok=detach_raw(p);if(!ok)uncertain_=mark(__LINE__);return ok;}__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}}
 bool remove(uintptr_t p){if(!thread_ok()||uncertain_)return !mark(__LINE__);__try{bool ok=remove_raw(p);if(!ok)uncertain_=mark(__LINE__);return ok;}__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}}
 uintptr_t part(uintptr_t p,const char* hook){if(!thread_ok()||uncertain_)return 0;__try{bool own=false;for(unsigned i=0;i<count_;++i)if(owned_[i]==p)own=true;if(!own||!scene_ok())return 0;return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const char*)>(0x4587f0)(p,hook);}__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return 0;}}
 // Select keys on the already-owned banks; the existing PoseOwner alone
 // advances both weapons and arms. Never search for or animate world Gobs.
 bool play_action(const char* clip,unsigned flags){
  if(!thread_ok()||uncertain_||!intake_||!intake_->runtime.weapon_clips||
     !kja_fpintake::valid(*intake_)||!kja_fpauthored::transport(clip,flags))return !mark(__LINE__);
  bool admitted=false;
  for(unsigned n=1;n<unsigned(kja_fpauthored::Action::count);++n){auto a=kja_fpauthored::Action(n);
   if(kja_fprun::eq(clip,kja_fpauthored::name(intake_->family,a))&&
      flags==kja_fpauthored::flags(a)&&kja_fpintake::clip(*intake_,a))admitted=true;
  }
  if(!admitted||!count_||count_!=(intake_->family==kja_fprun::Family::dual?2u:1u))return !mark(__LINE__);
  __try{
   if(!scene_ok())return !mark(__LINE__);
   for(unsigned n=0;n<count_;++n)if(!owned_[n]||!loaded_[n]||!loaded_[n]->witness.healthy()||
      slot(owned_[n],0x18)!=0x4e3270||at<uintptr_t>(owned_[n],0x94)!=at<uintptr_t>(scene_,0x14)){
     uncertain_=mark(__LINE__);return !mark(__LINE__);
   }
   for(unsigned n=0;n<count_;++n)
    reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,float,unsigned,float)>(0x4e3270)(owned_[n],clip,1.f,flags,0.f);
   return true;
  }__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}
 }
 bool healthy(){if(!thread_ok()||uncertain_)return !mark(__LINE__);__try{if(!scene_ok())return !mark(__LINE__);for(unsigned i=0;i<count_;++i)if(!loaded_[i]||!loaded_[i]->witness.healthy()){uncertain_=mark(__LINE__);return !mark(__LINE__);}return true;}__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}}
};

// Host instantiates with its real NativeOps including owned_arms_gob(). Host must
// hash-admit the arms and effective weapon MDL/MDX/textures before using revision.
// This class never reads/writes a world weapon Gob, world visibility or gameplay.
template<class ArmsOps>class EquippedOps {
 const kja_fpintake::Row* intake_=nullptr;
 ArmsOps arms_;NativePairApi api_;kja_fpweapon::Pair<NativePairApi> pair_{api_};DWORD thread_=0;bool configured_=false,uncertain_=false,bound_=false;uint64_t revision_=0;kja_fpweapon::Snapshot active_{};uintptr_t muzzle_=0;
 kja_fpactions::Motion motion_;kja_fprun::Dispatch run_;kja_fpauthored::Motion authored_;kja_fprun::Selector authored_run_;unsigned motion_plays_=0;
 struct PoseOwner{kja_fppose_native::Native api;kja_fppose::Clock<kja_fppose_native::Native> clock{api};};
 PoseOwner* pose_=nullptr;uint64_t pose_generation_=0,pose_frame_=0,pose_pass_=0,motion_frame_=0;
 kja_fp6::Layers feel_;kja_fp9::CameraLease feel_camera_;kja_freelook_bridge02::Lease look_camera_;kja_fp7::Inputs next_;
 kja_fp19::Foley foley_;kja_fp9::Handling handling_;kja_fp10::Flourish flourish_;bool retiring_=false;uint64_t retiring_draw_=0;double fp15_heat_lift_=0,retiring_elapsed_=0,retiring_duration_=0;
 kja_fpmuzzle::Camera preview_{};bool weapons_visible_=true;const char* authored_clip_=nullptr;
 bool thread_ok()const{return thread_&&thread_==GetCurrentThreadId();}
 bool authored_clock()const{return intake_&&intake_->runtime.authored_clock;}
 bool cleanup_admitted(){__try{const auto rm=at<uintptr_t>(0xa1b490);return rm&&!(at<unsigned char>(rm,0x34)&3);}__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}}
public:
 bool uses_authored_clock()const{return authored_clock();}
 kja_fp9::Phase handling_phase()const{
  if(!authored_clock())return handling_.phase();
  if(retiring_)return retire_complete()?kja_fp9::Phase::hidden:kja_fp9::Phase::holster;
  using A=kja_fpauthored::Action;const auto a=authored_.current();
  if(a==A::draw)return kja_fp9::Phase::draw;
  if(a==A::holster)return kja_fp9::Phase::holster;
  if(a==A::none||a==A::holstered_idle||a==A::holstered_run)return kja_fp9::Phase::hidden;
  return kja_fp9::Phase::ready;
 }
 unsigned draw_milliseconds()const{
  if(authored_clock())return unsigned(intake_->clips[unsigned(kja_fpauthored::Action::draw)].seconds*1000.+.5);
  return unsigned(kja_fp9::config.family[unsigned(intake_?intake_->family:kja_fprun::Family::rifle)].draw*1000);
 }
 bool source_rejected()const{return retryable_create()&&arms_.source_rejected();}
 bool retryable_create()const{return kja_fpfix01::enabled&&!uncertain_&&!bound_&&arms_.retryable_create();}
 bool projection(float hfov,int w,int h){return arms_.projection(hfov,w,h);}
 EquippedOps()=default;EquippedOps(const EquippedOps&)=delete;EquippedOps& operator=(const EquippedOps&)=delete;
 bool configure(const kja_fpvm_native::Asset& a){
  if(uncertain_||(thread_&&!thread_ok())||!kja_fpvm_native::asset_ok(a)||(a.intake?(!kja_fpintake::valid(*a.intake)||std::strcmp(a.model,a.intake->arms_model)||std::strcmp(a.clip,kja_fpauthored::name(a.intake->family,kja_fpauthored::Action::idle))||a.revision!=a.intake->asset_revision||a.camera_fov_degrees!=a.intake->fov_v):std::strcmp(a.model,"kja_fparms01")||std::strcmp(a.clip,"fp_idle"))||std::strcmp(a.camera_hook,"fp_camera")||!qualify()||!arms_.configure(a))return !mark(__LINE__);
  revision_=a.revision;intake_=a.intake;thread_=GetCurrentThreadId();configured_=true;return true;
 }
 bool create(const kja_fpweapon::Frame& f){
  if(!thread_ok()||!configured_||uncertain_||bound_||!f.visible()||!kja_fpweapon::qualified_grip(f)||f.intake!=intake_||f.arms.id.asset_revision!=revision_||!kja_fpvm_native::qualify_code()||!still_current(f.equipment))return !mark(__LINE__);
  if(!arms_.create(f.arms.id)){if(!arms_.retryable_create())uncertain_=mark(__LINE__);return !mark(__LINE__);}
  // From this point any failure retains the complete scene/camera/arm allocation.
  bound_=true;
  if(!api_.bind(arms_.owned_scene_for_diagnostics(),arms_.owned_arms_gob(),intake_)||!pair_.create(f.equipment)){uncertain_=mark(__LINE__);return !mark(__LINE__);}
  muzzle_=api_.part(pair_.owned(0),"bullethook");
  if(!muzzle_){uncertain_=mark(__LINE__);return !mark(__LINE__);}
  pose_=new(std::nothrow) PoseOwner;
  if(!pose_||!++pose_generation_||!pose_->api.bind(pose_generation_,arms_.owned_scene_for_diagnostics(),arms_.owned_arms_gob(),pair_.owned(0),pair_.owned(1),f.arms.width,f.arms.height)){uncertain_=mark(__LINE__);return !mark(__LINE__);}
  feel_.reset();next_.reset();foley_.reset();handling_.reset();flourish_.reset();retiring_=false;retiring_draw_=0;fp15_heat_lift_=0;
  active_=f.equipment;weapons_visible_=true;motion_.reset();run_.reset();authored_.reset();authored_run_.reset();authored_clip_=nullptr;pose_frame_=pose_pass_=motion_frame_=0;return true;
 }
 bool set_owned_weapons(const kja_fpweapon::Frame& f,bool visible){
  if(!thread_ok()||uncertain_||!bound_||!pose_||!active_.same_content(f.equipment)||!still_current(f.equipment))return !mark(__LINE__);
  if(weapons_visible_==visible)return true;
  if(f.arms.paused||!cleanup_admitted()||!api_.healthy())return !mark(__LINE__);
  const auto binding=kja_fpweapon::authored_binding(f);
  if(!binding.revision||!binding.unarmed_lifecycle_verified||!kja_fprun::admitted(kja_fpweapon::run_equipment(f),binding.equipment))return !mark(__LINE__);
  if(!(look_camera_.restore(pose_->api)&&feel_camera_.restore(pose_->api))){uncertain_=mark(__LINE__);return !mark(__LINE__);}feel_.reset();next_.reset();
  delete pose_;pose_=nullptr;pose_frame_=pose_pass_=0;
  bool ok=visible?pair_.create(f.equipment):(pair_.clear()==kja_fpvm::Cleanup::done);
  if(!ok){uncertain_=mark(__LINE__);return !mark(__LINE__);}
  muzzle_=visible?api_.part(pair_.owned(0),"bullethook"):0;
  if(visible&&!muzzle_){uncertain_=mark(__LINE__);return !mark(__LINE__);}
  pose_=new(std::nothrow) PoseOwner;
  if(!pose_||!++pose_generation_||!pose_->api.bind(pose_generation_,arms_.owned_scene_for_diagnostics(),arms_.owned_arms_gob(),
     pair_.owned(0),pair_.owned(1),f.arms.width,f.arms.height,!visible)){uncertain_=mark(__LINE__);return !mark(__LINE__);}
  weapons_visible_=visible;return true;
 }
 bool owned_weapons_visible()const{return !uncertain_&&weapons_visible_;}
 bool ready(const kja_fpweapon::Frame& f){
  if(!thread_ok()||uncertain_||!bound_||arms_.quarantined()||!f.visible()||!kja_fpweapon::qualified_grip(f)||f.intake!=intake_||!active_.same_content(f.equipment)||!still_current(f.equipment))return !mark(__LINE__);
  if(!f.drawn){const auto b=kja_fpweapon::authored_binding(f);
   if(!f.holstered_presentation||!b.revision||!b.holster_lifecycle_verified||!b.unarmed_lifecycle_verified||
      !kja_fprun::admitted(kja_fpweapon::run_equipment(f),b.equipment))return !mark(__LINE__);}
  if(!api_.healthy()){uncertain_=mark(__LINE__);return !mark(__LINE__);}return arms_.render_admitted();
 }
 // All motion/clip selection occurs before this simulation-frame evaluation.
 // Inspect/heat presentation selects its owned clip here, before prepare;
 // it must not call Animate or advance the HUD render delta a second time.
 bool prepare_pose(const kja_fpweapon::Frame& f,uint64_t frame,uint64_t pass){
  if(!frame||!pass||!pose_||!ready(f)||!pose_->api.viewport(f.arms.width,f.arms.height))return !mark(__LINE__);
  float dt=0;if(!kja_fppose_native::Native::delta(dt))return !mark(__LINE__);
  // Restore exact prior writes before animation can update its private camera.
  if(frame!=pose_frame_&&!look_camera_.restore(pose_->api)){uncertain_=mark(__LINE__);return !mark(__LINE__);}
  if(frame!=pose_frame_&&!f.arms.paused&&dt>0&&!(look_camera_.restore(pose_->api)&&feel_camera_.restore(pose_->api))){uncertain_=mark(__LINE__);return !mark(__LINE__);}
  if(motion_frame_!=frame){
   auto input=f.action;input.available=input.available&&f.visible();input.armed=f.drawn;input.paused=f.arms.paused;
   const bool pistol=kja_fpweapon::single_pistol_study(f.equipment);
   // Authored heat clips exist for review; native pistols have no HEAT01 gameplay.
   // A stale/foreign heavy status cannot make a pistol overheat.
   if(!f.intake)kja_fpweapon::qualify_handling(f.equipment,input);
   const auto binding=kja_fpweapon::authored_binding(f);
   if(binding.revision){
    const auto equipment=kja_fpweapon::run_equipment(f);
    if(!kja_fprun::admitted(equipment,binding.equipment)){authored_.reset();return !mark(__LINE__);}
    const auto run=authored_run_.step(equipment,binding.equipment,f.movement,
     input.available,input.armed||binding.unarmed_lifecycle_verified,input.paused,input.busy,f.motion_fresh_shot,true);
    kja_fpauthored::Input a{};a.equipment=equipment;a.frame=frame;a.dt=dt;
    a.visible=input.available;a.drawn=input.armed;a.paused=input.paused;a.busy=input.busy;
    a.quiet_verified=input.quiet_verified;a.run_verified=run.run;
    a.heat_verified=input.heat_verified;a.overheated=input.overheated;a.draw=f.authored_draw;
    // FP9 supplies short whole-contact-group handling; do not also play old flourishes.
    if(kja_fp9::config.enabled&&!authored_clock()){a.draw={};a.drawn=true;if(!f.drawn){a.shot={};a.run_verified=false;a.quiet_verified=false;}}
    a.quiet_verified=input.quiet_verified&&f.drawn&&(authored_clock()||!kja_fp9::config.enabled||handling_.phase()==kja_fp9::Phase::ready);
    if(!f.drawn){a.heat_verified=false;a.overheated=false;}
    a.flourish_request=kja_fp10::config.flourish?f.flourish_request:0;a.flourish_stationary=f.flourish_stationary&&f.drawn;
    a.shot={input.owner,f.motion_shot,f.motion_hand,f.motion_fresh_shot&&f.drawn};
    const auto command=authored_.step(a,binding);
    if(command.action!=kja_fpauthored::Action::none&&!input.paused){
     const bool hands_only=command.action==kja_fpauthored::Action::holstered_idle||command.action==kja_fpauthored::Action::holstered_run;
     if(!set_owned_weapons(f,!hands_only))return !mark(__LINE__);
    }
    if(command.play){
     const auto shown=authored_clock()?command:kja_fp15::presentation(command,binding.equipment.family,kja_fp15::donor(intake_?intake_->skin.skin_resource:nullptr));
     if(!arms_.play_action(shown.clip,shown.flags)||(weapons_visible_&&intake_&&intake_->runtime.weapon_clips&&!api_.play_action(shown.clip,shown.flags))){authored_.failure();uncertain_=mark(__LINE__);return !mark(__LINE__);}
     authored_clip_=command.clip;++motion_plays_;
     if(kja_fp19::trace)kja_fp19::trace("FP19A state family=%u base=%u action=%u clip=%s cursor=%.3f",unsigned(binding.equipment.family),binding.equipment.base[0],unsigned(command.action),command.clip,command.cursor);
    }
    if(command.release&&!input.paused&&input.available){
     const char* neutral=kja_fpauthored::release_clip(binding,input.armed);
     if(!neutral||!set_owned_weapons(f,input.armed))return !mark(__LINE__);
     if(!arms_.play_action(neutral,0x42u)||(weapons_visible_&&intake_&&intake_->runtime.weapon_clips&&!api_.play_action(neutral,0x42u))){uncertain_=mark(__LINE__);return !mark(__LINE__);}
     authored_clip_=neutral;++motion_plays_;
    }
    // HUD owns pass retention; private weapon graph changes stay in this
    // once-per-frame preparation. Manifest admission remains independent.
   }else{
   const auto base=motion_.step(input,f.motion_aim,f.motion_shot,f.motion_fresh_shot,dt);
   const auto command=run_.step(kja_fpweapon::run_equipment(f),kja_fpweapon::run_binding(f),f.movement,
    input.available,input.armed,input.paused,input.busy||motion_.action_owned(),
    f.motion_fresh_shot,motion_.base_ready(),base);
   if(command.play){
    bool ok=false;
    if(kja_fprun::run_transport(command.clip,command.flags))ok=arms_.play_action(command.clip,command.flags);
    else if(command.clip&&(!std::strncmp(command.clip,"fp_heat",7)||!std::strcmp(command.clip,"fp_inspect")))ok=arms_.play_action(kja_fpweapon::handling_clip(command.clip,pistol),command.flags);
    else{for(auto clip:{kja_fprifle::Clip::idle,kja_fprifle::Clip::fire,kja_fprifle::Clip::aim_in,kja_fprifle::Clip::aim,kja_fprifle::Clip::aimfire,kja_fprifle::Clip::aim_out})if(command.clip&&!std::strcmp(command.clip,kja_fprifle::name(clip))){ok=arms_.play_rifle(clip,pistol);break;}}
    if(!ok){motion_.failure();run_.reset();uncertain_=mark(__LINE__);return !mark(__LINE__);}++motion_plays_;
   }
   }
   motion_frame_=frame;
  }
  const bool freeze_idle=!kja_fp10::config.idle&&authored_clip_&&
   (kja_fprun::eq(authored_clip_,kja_fpauthored::name(intake_?intake_->family:kja_fprun::Family::rifle,kja_fpauthored::Action::idle)));
  if(!pose_->clock.prepare({pose_generation_,frame},freeze_idle?0:dt,f.arms.paused)){
   if(pose_->clock.faulted())uncertain_=mark(__LINE__);return !mark(__LINE__);
  }
  // One composition point, from the freshly evaluated base, before BOTH muzzle
  // projection and rendering. Repeated passes and pause retain exact pose bytes.
  if(frame!=pose_frame_){
   kja_fp6::Input i{};i.owner=pose_generation_;i.frame=frame;i.asset=revision_;i.dt=dt;
   i.family=intake_?intake_->family:kja_fprun::Family::rifle;
   i.action=kja_fpauthored::Action::none;
   if(authored_clip_)for(unsigned a=1;a<unsigned(kja_fpauthored::Action::count);++a)
    if(kja_fprun::eq(authored_clip_,kja_fpauthored::name(i.family,kja_fpauthored::Action(a))))i.action=kja_fpauthored::Action(a);
   i.visible=f.visible();i.paused=f.arms.paused;i.busy=f.action.busy;
   i.quiet=kja_fp10::config.idle&&(i.action==kja_fpauthored::Action::idle||f.action.quiet_verified);i.look=f.feel_observation;
   auto delta=feel_.step(i);
   const auto extra=next_.step(pose_generation_,frame,dt,i.visible,i.paused,i.busy,i.family,i.action,f.next_observation,kja_fp7::gains);
   delta.x+=extra.x;delta.y+=extra.y;delta.z+=extra.z;
   delta.pitch=kja_fp6::cap(delta.pitch+extra.pitch,1.25);delta.yaw=kja_fp6::cap(delta.yaw+extra.yaw,1.25);
   auto handling=authored_clock()?kja_fp9::Pose{}:handling_.step(pose_generation_,frame,i.family,dt,i.paused,f.drawn);
   kja_fp10::Input flourish{};flourish.owner=pose_generation_;flourish.frame=frame;flourish.request=0;flourish.family=i.family;flourish.dt=dt;
   flourish.visible=i.visible;flourish.drawn=f.drawn;flourish.paused=i.paused;flourish.busy=i.busy;flourish.stationary=f.flourish_stationary;flourish.quiet=false;flourish.fired=f.motion_fresh_shot;
   flourish.ready=i.action==kja_fpauthored::Action::idle&&(authored_clock()||!kja_fp9::config.enabled||handling_.phase()==kja_fp9::Phase::ready);
   handling=kja_fp10::add(handling,kja_fp15::gesture(flourish_.step(flourish),i.family,kja_fp15::donor(intake_?intake_->skin.skin_resource:nullptr)));
   foley_.step(pose_generation_,frame,i.family,handling_phase(),authored_.current(),authored_.cursor(),i.paused,motion_plays_,authored_clock(),intake_&&intake_->runtime.heavy_arch_foley,intake_?intake_->runtime.foley_profile:0);
   if(!authored_clock())handling=kja_fp15::heat_framing(handling,fp15_heat_lift_,i.family,kja_fp15::donor(intake_?intake_->skin.skin_resource:nullptr),i.action,dt,i.paused);
   if(!i.paused&&dt>0&&!feel_camera_.apply(pose_->api,delta,handling)){uncertain_=mark(__LINE__);return !mark(__LINE__);}
  }
  if(frame!=pose_frame_&&!look_camera_.apply(pose_->api)){uncertain_=mark(__LINE__);return !mark(__LINE__);}
  if(!pose_->api.camera_snapshot(preview_)){
   if(pose_->clock.faulted())uncertain_=mark(__LINE__);return !mark(__LINE__);
  }
  pose_frame_=frame;pose_pass_=pass;return true;
 }
 // Retain only an already owned, exact current, independently admitted
 // native holster scene. The provisional flag queries ready; it grants nothing.
 bool retains_holstered(const kja_fpweapon::Frame& f){
  if(f.drawn||!pose_||(!authored_clock()&&kja_fp9::config.enabled&&handling_.hidden()))return !mark(__LINE__);auto check=f;check.holstered_presentation=true;
  return ready(check)&&pose_->api.same(pose_generation_);
 }
 bool camera_binding(const kja_fpweapon::Frame& f,kja_fppose_native::Binding& out){
  out={};return pose_&&ready(f)&&pose_->api.binding(out)&&out.owner==pose_generation_;
 }
 bool current_pose(uint64_t frame,uint64_t pass,kja_fpmuzzle::Camera& camera,unsigned hand,kja_fpmuzzle::V& muzzle){
  if((kja_fp9::config.enabled&&handling_phase()!=kja_fp9::Phase::ready)||!weapons_visible_||!pose_||uncertain_||frame!=pose_frame_||pass!=pose_pass_||!pose_->clock.prepared({pose_generation_,frame}))return !mark(__LINE__);
  if(!pose_->api.camera_snapshot(camera)||!pose_->api.muzzle(hand,muzzle))return !mark(__LINE__);return true;
 }
 bool draw(const kja_fpweapon::Frame& f,float){
  if(!pose_||!ready(f)||!pose_frame_||!pose_pass_)return !mark(__LINE__);
  if(!authored_clock()&&kja_fp9::config.enabled&&handling_.hidden())return true;
  if(!pose_->clock.draw({pose_generation_,pose_frame_},pose_pass_)){uncertain_=mark(__LINE__);return !mark(__LINE__);}return true;
 }
 // The outgoing scene owns every allocation; never read old world items.
 bool retiring()const{return retiring_;}
 bool handling_blocks_fire()const{return retiring_||(authored_clock()?handling_phase()==kja_fp9::Phase::draw:handling_.blocks());}
 bool begin_retiring(){
  if(retiring_)return true;
  if(!kja_fp9::config.enabled||!thread_ok()||uncertain_||!pose_||!pose_frame_||!weapons_visible_||(!authored_clock()&&handling_.hidden())||!arms_.render_admitted()||!api_.healthy()||!pose_->api.same(pose_generation_))return !mark(__LINE__);
  if(authored_clock()){
   const auto a=kja_fpauthored::Action::holster;
   if(!kja_fpintake::clip(*intake_,a))return !mark(__LINE__);
   const auto*clip=kja_fpauthored::name(intake_->family,a);const auto flags=kja_fpauthored::flags(a);
   if(!arms_.play_action(clip,flags)||!api_.play_action(clip,flags)){uncertain_=mark(__LINE__);return !mark(__LINE__);}
   retiring_elapsed_=0;retiring_duration_=intake_->clips[unsigned(a)].seconds;
  }else handling_.release();
  retiring_=true;return true;
 }
 bool retire_complete()const{return retiring_&&(authored_clock()?retiring_elapsed_>=retiring_duration_:handling_.hidden());}
 bool prepare_retiring(uint64_t frame,uint64_t pass,int w,int h,bool paused){
  if(!retiring_||!pose_||uncertain_||!thread_ok()||!api_.healthy()||!arms_.render_admitted()||!pose_->api.viewport(w,h))return !mark(__LINE__);
  if(frame==pose_frame_)return true;
  if(!look_camera_.restore(pose_->api))return !mark(__LINE__); // outgoing holster, including pause
  float dt=0;if(!kja_fppose_native::Native::delta(dt))return !mark(__LINE__);
  if(paused||dt==0){if(!pose_->clock.prepare({pose_generation_,frame},0,true))return !mark(__LINE__);}
  else{
   if(!(look_camera_.restore(pose_->api)&&feel_camera_.restore(pose_->api))||!pose_->clock.prepare({pose_generation_,frame},authored_clock()?dt:0,!authored_clock()))return !mark(__LINE__);
   const auto family=intake_?intake_->family:kja_fprun::Family::rifle;
   if(authored_clock())retiring_elapsed_+=dt;
   const auto p=authored_clock()?kja_fp9::Pose{}:handling_.step(pose_generation_,frame,family,dt,false,false);
   foley_.step(pose_generation_,frame,family,handling_phase(),authored_clock()?kja_fpauthored::Action::holster:kja_fpauthored::Action::none,retiring_elapsed_,false,0,authored_clock());
   if(!feel_camera_.apply(pose_->api,{},p))return !mark(__LINE__);
  }
  if(!look_camera_.apply(pose_->api))return !mark(__LINE__); // same detached camera during the outgoing holster
  pose_frame_=frame;pose_pass_=pass;return true;
 }
 bool draw_retiring(uint64_t frame){
  if(!retiring_||!pose_||uncertain_||frame!=pose_frame_||retiring_draw_==frame||!api_.healthy()||!arms_.render_admitted())return !mark(__LINE__);
  retiring_draw_=frame;if(retire_complete())return true;
  if(!pose_->clock.draw({pose_generation_,pose_frame_},pose_pass_)){uncertain_=mark(__LINE__);return !mark(__LINE__);}return true;
 }
 const kja_fp9::Handling& handling_for_diagnostics()const{return handling_;}
 void quarantine(){uncertain_=mark(__LINE__);}
 bool flourish_active()const{return flourish_.active();}
 double flourish_cursor()const{return flourish_.cursor();}
 double flourish_quiet()const{return flourish_.quiet();}
 kja_fpvm::Cleanup destroy(){
  if(!thread_ok()||uncertain_||arms_.quarantined())return kja_fpvm::Cleanup::fault;
  if(!qualify()||!kja_fpvm_native::qualify_code()){uncertain_=mark(__LINE__);return kja_fpvm::Cleanup::fault;}
  if(!cleanup_admitted())return uncertain_?kja_fpvm::Cleanup::fault:kja_fpvm::Cleanup::deferred;
  if(pose_&&!(look_camera_.restore(pose_->api)&&feel_camera_.restore(pose_->api))){uncertain_=mark(__LINE__);return kja_fpvm::Cleanup::fault;}feel_.reset();next_.reset();foley_.reset();handling_.reset();flourish_.reset();retiring_=false;retiring_draw_=0;
  if(bound_){if(pair_.clear()!=kja_fpvm::Cleanup::done||!api_.reset_after_clear()){uncertain_=mark(__LINE__);return kja_fpvm::Cleanup::fault;}bound_=false;muzzle_=0;active_={};motion_.reset();run_.reset();authored_.reset();authored_run_.reset();authored_clip_=nullptr;delete pose_;pose_=nullptr;pose_frame_=pose_pass_=motion_frame_=0;}
  const auto result=arms_.destroy();if(result==kja_fpvm::Cleanup::fault)uncertain_=mark(__LINE__);return result;
 }
 const kja_fp6::Delta& feel_for_diagnostics()const{return feel_.output();}
 uintptr_t owned_scene_for_diagnostics()const{return arms_.owned_scene_for_diagnostics();}
 uintptr_t owned_weapon(unsigned n)const{return uncertain_?0:pair_.owned(n);}
 const char* motion_clip_for_diagnostics()const{return authored_clip_?authored_clip_:(run_.running()?"aimed_run":motion_.clip());}
 unsigned motion_plays_for_diagnostics()const{return motion_plays_;}
 uintptr_t muzzle_part_for_diagnostics()const{return uncertain_?0:muzzle_;}
 bool quarantined()const{return uncertain_||arms_.quarantined()||pair_.faulted();}
};
}
