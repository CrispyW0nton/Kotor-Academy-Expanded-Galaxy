#pragma once
#include "fp_feel_FP6_v001.h"
#include "fp_run_dispatch_FPRUN01_v001.h"
#include "fp_authored_actions_FPACTION03_v002.h"
#include "fp_hand_shot_FPACTION03_v001.h"
#include "fp_loaded_native_FPLOAD01_v001.h"
#include "fp_rifle_motion_FPRIFLE01_v001.h"
#include <windows.h>
#include <cstring>
#include <cmath>
#include "fp_viewmodel_core_FPVM01_v001.h"
#include "fp_viewmodel_pins_FPVM01_v001.h"
namespace kja_fpvm_native {
static_assert(sizeof(void*)==4,"Retail KOTOR II x86 only");
template<class T> inline T& at(uintptr_t p,size_t off=0){return *reinterpret_cast<T*>(p+off);}
struct Exo {const char* value;uint32_t length;};
struct Asset {
 // Qualified dedicated arm model must contain its own camera hook and valid clip.
 // These are NOT body/head masking names; never pass the player's world Gob.
 char model[17]{},camera_hook[33]{},clip[33]{};float camera_fov_degrees=75.f;
 uint64_t revision=0;
 const kja_fpintake::Row* intake=nullptr; // appended internal context; native Witness still proves cached bytes
};
inline bool name_ok(const char* p,size_t n){size_t k=0;for(;k<n&&p[k];++k){const char c=p[k];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return false;}return k>0&&k<n;}
inline bool asset_ok(const Asset& a){return a.revision&&name_ok(a.model,sizeof a.model)&&name_ok(a.camera_hook,sizeof a.camera_hook)&&name_ok(a.clip,sizeof a.clip)&&std::isfinite(a.camera_fov_degrees)&&a.camera_fov_degrees>=40.f&&a.camera_fov_degrees<=110.f;}
// PINHOOK01 v001 (Claude 2026-11-09). The base install's custom-animation-core.dll (Oct 13) detours 0x4E3270 with a
// 5-byte JMP to an allocated trampoline that calls its handler, replays the original prologue and returns to +5, so the
// exact 1960-byte compare refused the viewmodel on every real launch (showcase 8: FPVM01 admit refused, no charge
// visuals, no first-person flourish). Accept that one entry only when the rest of the function is byte-identical and
// the trampoline provably replays the pinned prologue and jumps back to entry+5. Any other difference still refuses.
inline bool hooked_entry_ok(uintptr_t address,const char* bytes,size_t length){
 if(address!=0x4E3270||length<=5)return false;
 const auto* live=reinterpret_cast<const unsigned char*>(address);
 if(live[0]!=0xE9||std::memcmp(live+5,bytes+5,length-5))return false;
 int32_t rel=0;std::memcpy(&rel,live+1,4);
 const uintptr_t target=address+5+uintptr_t(intptr_t(rel));
 MEMORY_BASIC_INFORMATION mbi{};
 if(!VirtualQuery(reinterpret_cast<const void*>(target),&mbi,sizeof mbi)||mbi.State!=MEM_COMMIT||
    !(mbi.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))||(mbi.Protect&PAGE_GUARD))return false;
 const uintptr_t end=reinterpret_cast<uintptr_t>(mbi.BaseAddress)+mbi.RegionSize;
 if(target+74>end)return false;
 const auto* t=reinterpret_cast<const unsigned char*>(target);
 for(unsigned i=0;i<64;++i){
  if(std::memcmp(t+i,bytes,5)||t[i+5]!=0xE9)continue;
  int32_t back=0;std::memcpy(&back,t+i+6,4);
  if(target+i+10+uintptr_t(intptr_t(back))==address+5)return true;
 }
 return false;
}
inline bool qualify_code(){
 __try{
  if(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))!=0x400000)return false;
  for(const auto& p:pins)if(std::memcmp(reinterpret_cast<void*>(p.address),p.bytes,p.length)&&!hooked_entry_ok(p.address,p.bytes,p.length))return false;
  return true;
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// The same native conditions are checked again at render. On the qualified host
// they can already rule out a private draw before any model is demanded.
inline bool render_slot_available(){
 __try{
  if(at<int>(0xa32a30)!=0)return false;
  const short depth=at<short>(0xa309c0);
  return depth>=0 && depth<=8;
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// Standalone CSWGuiScene is 0x34 bytes. The GUI control embedding is unnecessary:
// 0x4184F0 operates on SCENE-relative fields, not CSWGuiControl or view base.
// No detour, render API replacement, or HUD underlay callback registration here.
// FPBRINGUP01 v001 (Claude 2026-11-09): source lines that refused or quarantined this layer, newest first.
// Logged by the bridge when the viewmodel faults, so each native refusal names itself in one run.
struct Diag{unsigned first,last,count,recent[6];};
inline Diag& diag(){static Diag d{};return d;}
inline bool mark(unsigned line){auto&d=diag();if(!d.first)d.first=line;if(d.last!=line){for(unsigned i=5;i>0;--i)d.recent[i]=d.recent[i-1];d.recent[0]=line;}d.last=line;++d.count;return true;}
class NativeOps {
 kja_fpload_native::Creator* loaded_=nullptr;
 uintptr_t scene_=0,arms_gob_=0;DWORD thread_=0;bool qualified_=false, uncertain_=false;Asset asset_{};
 using ThisVoid=void(__thiscall*)(uintptr_t);
 bool thread_ok()const{return thread_&&thread_==GetCurrentThreadId();}
 static uintptr_t slot(uintptr_t p,size_t off){return at<uintptr_t>(at<uintptr_t>(p),off);}
 bool clean_create_failure_=false, source_rejected_=false;
 bool create_raw(){
  scene_=reinterpret_cast<uintptr_t(__cdecl*)(size_t)>(0x919723)(0x34);
  if(!scene_)return !mark(__LINE__);
  std::memset(reinterpret_cast<void*>(scene_),0,0x34);
  reinterpret_cast<ThisVoid>(0x417f40)(scene_);
  const auto world=at<uintptr_t>(scene_,0x14),cam=at<uintptr_t>(scene_,0x18);
  if(!world||!cam)return !mark(__LINE__);
  const auto source=kja_fpload::find(asset_.model,kja_fpload::Role::arms,asset_.intake);
  loaded_=new(std::nothrow) kja_fpload_native::Creator;
  if(!source||!loaded_||!loaded_->api.configure())return !mark(__LINE__);
  const auto gob=loaded_->witness.create(scene_,*source);
  arms_gob_=gob;
  if(!kja_fpfix01::enabled){
   if(!gob||at<int>(scene_,0x20)!=1||slot(gob,0x18)!=0x4e3270||slot(gob,0x10c)!=0x4587f0||slot(cam,0x74)!=0x4819e0||slot(cam,0x44)!=0x47f190)return !mark(__LINE__);
  }else{
   const int count=at<int>(scene_,0x20);
   const auto s18=gob?slot(gob,0x18):0,s10c=gob?slot(gob,0x10c):0,c74=slot(cam,0x74),c44=slot(cam,0x44);
   if(!gob||count!=1||s18!=0x4e3270||s10c!=0x4587f0||c74!=0x4819e0||c44!=0x47f190){
    if(kja_fpfix01::logger)kja_fpfix01::logger("FPVM01 create detail gob=%d scene_count=%d slot18=%08x slot10c=%08x cam74=%08x cam44=%08x model=%s",int(gob!=0),count,unsigned(s18),unsigned(s10c),unsigned(c74),unsigned(c44),asset_.model);
    if(!gob)return !mark(__LINE__);
    if(count!=1)return !mark(__LINE__);
    if(s18!=0x4e3270)return !mark(__LINE__);
    if(s10c!=0x4587f0)return !mark(__LINE__);
    if(c74!=0x4819e0)return !mark(__LINE__);
    if(c44!=0x47f190)return !mark(__LINE__);
   }
  }
  if(!reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const char*)>(0x4587f0)(gob,asset_.camera_hook))return !mark(__LINE__);
  reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,const char*,int)>(0x4819e0)(cam,gob,asset_.camera_hook,0);
  reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(0x47f190)(cam,asset_.camera_fov_degrees);
  reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,float,int,float)>(0x4e3270)(gob,asset_.clip,1.f,0,0.f);
  // Native transparent-background sentinel. No room background geometry is added.
  at<float>(scene_,0x28)=at<float>(scene_,0x2c)=at<float>(scene_,0x30)=-1.f;
  return true;
 }
 // Retry only an empty witness that never entered native AddModel (or fully
 // released its rejected demands). A partial Gob, bad slot or SEH stays quarantined.
 bool release_empty_create(){
  if(!kja_fpfix01::enabled||!scene_||!loaded_||arms_gob_||
     loaded_->witness.state()!=kja_fpload::State::empty||at<int>(scene_,0x20)!=0)return false;
  const auto cam=at<uintptr_t>(scene_,0x18),rm=at<uintptr_t>(0xa1b490);
  if(!cam||slot(cam,0x74)!=0x4819e0||slot(cam,0x44)!=0x47f190||!rm||(at<unsigned char>(rm,0x34)&3)||!qualify_code())return false;
  reinterpret_cast<ThisVoid>(0x418130)(scene_);
  reinterpret_cast<void(__cdecl*)(uintptr_t)>(0x9196fd)(scene_);
  scene_=0;source_rejected_=loaded_->witness.source_rejected();
  delete loaded_;loaded_=nullptr;clean_create_failure_=true;return true;
 }
 bool render_raw(int width,int height,float dt){
  if(at<int>(0xa32a30)!=0)return !mark(__LINE__); // native GuiRender gate would skip render
  const short before=at<short>(0xa309c0);
  // Bound the known stack index without guessing its maximum capacity: only
  // ordinary top-level HUD depths accepted; native root/GUI caller owns the base.
  if(before<0||before>8)return !mark(__LINE__);
  at<int>(scene_,4)=0;at<int>(scene_,8)=0;at<int>(scene_,12)=width;at<int>(scene_,16)=height;
  bool returned=false,restored=false;
  __try {
   reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(0x4184f0)(scene_,dt);
   returned=true;
  } __finally {
   // Native Render normally pops. A camera fault after push needs one pop;
   // never pop an unrelated depth, write stack counters or clear GL state.
   if(at<int>(0xa32a30)==0){
    const short after=at<short>(0xa309c0);
    if(kja_fpvm::viewport_recovery(before,after,true)==kja_fpvm::Viewport::pop_owned)reinterpret_cast<void(__cdecl*)()>(0x4799c0)();
    restored=at<short>(0xa309c0)==before;
   }
  }
  return (returned&&restored)||!mark(__LINE__);
 }
public:
 NativeOps()=default;NativeOps(const NativeOps&)=delete;NativeOps& operator=(const NativeOps&)=delete;
 // Stage the next hash-qualified asset on the existing game/render thread. The
 // active Gob/camera remain untouched until Owner sees the new identity, safely
 // destroys its old scene, then creates the staged revision. Revision reuse with
 // different content is rejected; the caller must bind revision to its manifest.
 bool configure(const Asset& a){
  if(uncertain_||(thread_&&!thread_ok())||!asset_ok(a)||!qualify_code())return !mark(__LINE__);
  if(a.intake&&(!kja_fpintake::valid(*a.intake)||std::strcmp(a.model,a.intake->arms_model)||std::strcmp(a.camera_hook,a.intake->camera_hook)||
     std::strcmp(a.clip,kja_fpauthored::name(a.intake->family,kja_fpauthored::Action::idle))||a.revision!=a.intake->asset_revision||a.camera_fov_degrees!=a.intake->fov_v))return !mark(__LINE__);
  if(asset_.revision==a.revision&&asset_.revision&&
     (std::strcmp(asset_.model,a.model)||std::strcmp(asset_.clip,a.clip)||std::strcmp(asset_.camera_hook,a.camera_hook)||asset_.camera_fov_degrees!=a.camera_fov_degrees))return !mark(__LINE__);
  asset_=a;thread_=GetCurrentThreadId();qualified_=true;return true;
 }
 bool create(const kja_fpvm::Identity& id){
  if(!thread_ok()||!qualified_||scene_||uncertain_||id.asset_revision!=asset_.revision)return !mark(__LINE__);
  clean_create_failure_=false;source_rejected_=false;
  __try{const bool ok=create_raw();if(!ok){if(release_empty_create()){
    if(kja_fpfix01::logger)kja_fpfix01::logger("FPFIX01 vm_create=clean_refusal model=%s retry=next_load_or_equipment body_fallback=eligible",asset_.model);
   }else{uncertain_=mark(__LINE__);if(kja_fpfix01::enabled&&kja_fpfix01::logger)kja_fpfix01::logger("FPFIX01 vm_create=uncertain model=%s retry=held reason=ownership_unproven body_fallback=eligible",asset_.model);}}return ok;}
  __except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);if(kja_fpfix01::enabled&&kja_fpfix01::logger)kja_fpfix01::logger("FPFIX01 vm_create=seh model=%s retry=held body_fallback=eligible",asset_.model);return !mark(__LINE__);}
 }
 bool projection(float hfov,int w,int h){
  if(!thread_ok()||!scene_||uncertain_||w<1||h<1||!std::isfinite(hfov)||hfov<80||hfov>110)return !mark(__LINE__);
  const float vfov=float(2*std::atan(std::tan(hfov*3.14159265358979323846/360)*double(h)/w)*180/3.14159265358979323846);
  __try{const auto cam=at<uintptr_t>(scene_,0x18);if(!cam||slot(cam,0x44)!=0x47f190)return !mark(__LINE__);
   reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(0x47f190)(cam,vfov);return true;
  }__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}
 }
 // Only the hash-admitted owned arms Gob; no actor/world animation writes.
 bool play_rifle(kja_fprifle::Clip clip,bool pistol=false){
  if(asset_.intake)return !mark(__LINE__); // sealed family clips use the per-row authored path
  if(!thread_ok()||!scene_||!arms_gob_||uncertain_||!kja_fprifle::name(clip,pistol))return !mark(__LINE__);
  __try{
   if(!loaded_||!loaded_->witness.healthy()){uncertain_=mark(__LINE__);return !mark(__LINE__);}
   if(slot(arms_gob_,0x18)!=0x4e3270||at<uintptr_t>(arms_gob_,0x94)!=at<uintptr_t>(scene_,0x14)){uncertain_=mark(__LINE__);return !mark(__LINE__);}
   reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,float,unsigned,float)>(0x4e3270)
    (arms_gob_,kja_fprifle::name(clip,pistol),1.f,kja_fprifle::flags(clip),0.f);
   return true;
  }__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}
 }
 // Exact same owned PlayAnimation seam as rifle base clips; no native clock.
 bool play_action(const char* clip,unsigned flags){
  if(!thread_ok()||!scene_||!arms_gob_||uncertain_||!clip)return !mark(__LINE__);
  if(!kja_fpauthored::transport(clip,flags))return !mark(__LINE__);
  float rate=1.f;
  if(asset_.intake){bool found=false;for(unsigned n=1;n<unsigned(kja_fpauthored::Action::count);++n){auto a=kja_fpauthored::Action(n);
   if(kja_fprun::eq(clip,kja_fpauthored::name(asset_.intake->family,a))&&flags==kja_fpauthored::flags(a)&&kja_fpintake::clip(*asset_.intake,a)){found=true;rate=asset_.intake->runtime.authored_clock?1.f:float(kja_fp6::playback_rate(asset_.intake->family,a,asset_.intake->clips[n].seconds));}}
   if(!found)return !mark(__LINE__);}
  __try{
   if(!loaded_||!loaded_->witness.healthy()||slot(arms_gob_,0x18)!=0x4e3270||at<uintptr_t>(arms_gob_,0x94)!=at<uintptr_t>(scene_,0x14)){uncertain_=mark(__LINE__);return !mark(__LINE__);}
   reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,float,unsigned,float)>(0x4e3270)(arms_gob_,clip,rate,flags,0.f);return true;
  }__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}
 }
 // Check known render refusal gates before world masking; this does not render
 // and is not a guarantee that a later native call cannot fail.
 bool render_admitted(){
  if(!thread_ok()||!scene_||!arms_gob_||uncertain_)return !mark(__LINE__);
  __try{if(!loaded_||!loaded_->witness.healthy()){uncertain_=mark(__LINE__);return !mark(__LINE__);}return render_slot_available();}
  __except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}
 }
 bool draw(int w,int h,float dt){
  if(!thread_ok()||!scene_||uncertain_)return !mark(__LINE__);
  __try{const bool ok=render_raw(w,h,dt);if(!ok)uncertain_=mark(__LINE__);return ok;}__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return !mark(__LINE__);}
 }
 kja_fpvm::Cleanup destroy(){
  if(!thread_ok()||uncertain_)return kja_fpvm::Cleanup::fault;
  if(!scene_)return kja_fpvm::Cleanup::done;
  __try{
   const auto rm=at<uintptr_t>(0xa1b490);
   if(!rm)return kja_fpvm::Cleanup::deferred;
   // Destructor globally removes CHARGEN/MAINMENU RIMs when these flags are set.
   // Do not alter shared flags or call it while another GUI owns those mounts.
   if(at<unsigned char>(rm,0x34)&3)return kja_fpvm::Cleanup::deferred;
   if(!loaded_||!loaded_->witness.healthy()){uncertain_=mark(__LINE__);return kja_fpvm::Cleanup::fault;}
   reinterpret_cast<ThisVoid>(0x418130)(scene_);
   reinterpret_cast<void(__cdecl*)(uintptr_t)>(0x9196fd)(scene_);
   scene_=0;arms_gob_=0;
   if(!loaded_->witness.owner_destroyed()){uncertain_=mark(__LINE__);return kja_fpvm::Cleanup::fault;}
   delete loaded_;loaded_=nullptr;return kja_fpvm::Cleanup::done;
  }__except(EXCEPTION_EXECUTE_HANDLER){uncertain_=mark(__LINE__);return kja_fpvm::Cleanup::fault;}
 }
 uintptr_t owned_scene_for_diagnostics()const{return scene_;}
 uintptr_t owned_arms_gob()const{return uncertain_?0:arms_gob_;}
 bool source_rejected()const{return clean_create_failure_&&source_rejected_;}
 bool retryable_create()const{return kja_fpfix01::enabled&&clean_create_failure_&&!uncertain_&&!scene_&&!loaded_;}
 bool quarantined()const{return uncertain_;}
};
}
