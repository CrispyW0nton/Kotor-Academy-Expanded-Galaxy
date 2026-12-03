#pragma once
#include "fp_feel_FP6_v001.h"
#include "fp_clock_FPREADY01_v001.h"
#include <windows.h>
#include <cstring>
#include <cmath>
#include "fp_pose_clock_FPMUZZLE02_v001.h"
#include "fp_pose_pins_FPMUZZLE02_v001.h"
#include "fp_pose_projection_FPMUZZLE02_v001.h"
namespace kja_fppose_native {
struct Binding {uint64_t owner=0;uintptr_t view=0,scene=0,arms=0,camera=0;unsigned weapons=0;};
static_assert(sizeof(void*)==4,"Retail x86");
template<class T>T&at(uintptr_t p,size_t n=0){return *reinterpret_cast<T*>(p+n);}
inline uintptr_t slot(uintptr_t p,size_t n){return at<uintptr_t>(at<uintptr_t>(p),n);}
// FPBRINGUP01 v001 (Claude 2026-11-09): source lines that refused or quarantined this layer, newest first.
// Logged by the bridge when the viewmodel faults, so each native refusal names itself in one run.
struct Diag{unsigned first,last,count,recent[6];};
inline Diag& diag(){static Diag d{};return d;}
inline bool mark(unsigned line){auto&d=diag();if(!d.first)d.first=line;if(d.last!=line){for(unsigned i=5;i>0;--i)d.recent[i]=d.recent[i-1];d.recent[0]=line;}d.last=line;++d.count;return true;}
inline bool fail(unsigned line){mark(line);return false;}
// custom-animation-core.dll (base install) detours the entry of Gob::Animate 0x4E1D40 with a 5-byte JMP whose
// trampoline replays the original five bytes and returns to +5 (seen live Nov 9 2026, trampoline 0x16AC0000).
// Accept exactly that shape; every other pinned byte must still match.
inline bool hooked_entry_ok(const Pin& p){
 if(p.address!=0x4e1d40||p.size<=5)return false;
 const auto* live=reinterpret_cast<const unsigned char*>(p.address);
 if(live[0]!=0xE9||std::memcmp(live+5,p.bytes+5,p.size-5))return false;
 int32_t rel=0;std::memcpy(&rel,live+1,4);
 const uintptr_t target=p.address+5+uintptr_t(intptr_t(rel));
 MEMORY_BASIC_INFORMATION mbi{};
 if(!VirtualQuery(reinterpret_cast<const void*>(target),&mbi,sizeof mbi)||mbi.State!=MEM_COMMIT||
    !(mbi.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))||(mbi.Protect&PAGE_GUARD))return false;
 const uintptr_t end=reinterpret_cast<uintptr_t>(mbi.BaseAddress)+mbi.RegionSize;
 if(target+74>end)return false;
 const auto* t=reinterpret_cast<const unsigned char*>(target);
 for(unsigned i=0;i<64;++i){
  if(std::memcmp(t+i,p.bytes,5)||t[i+5]!=0xE9)continue;
  int32_t back=0;std::memcpy(&back,t+i+6,4);
  if(target+i+10+uintptr_t(intptr_t(back))==p.address+5)return true;
 }
 return false;
}
// The engine's own camera-focus dummy (c_FocusGob<N>, created with the scene) is a legitimate extra entry in the
// private scene's Gob list. Live Nov 9 2026: list = [c_FocusGob5, arms, camera, right weapon], scene+0x58 = 4.
inline bool focus_gob(uintptr_t g,uintptr_t scene){
 return g&&at<uintptr_t>(g,0x94)==scene&&!at<uintptr_t>(g,0x1b4)&&slot(g,0x14)==0x4e1d40u&&!std::memcmp(reinterpret_cast<const void*>(g+0x64),"c_FocusGob",10);
}
// Borrowed exclusively from the existing allocation owner. This class neither
// allocates nor destroys. Its owner must outlive it and quarantine on any fault.
class Native {
 uintptr_t view_=0,scene_=0,camera_=0,gobs_[4]{},behavior_[4]{};unsigned count_=0;uint64_t owner_=0;DWORD thread_=0;int width_=0,height_=0;bool attempted_=false;
 bool graph()const {
  if(!view_||!scene_||!camera_||count_<2||count_>4||at<uintptr_t>(view_,0x14)!=scene_||at<uintptr_t>(view_,0x18)!=camera_||at<int>(view_,0x20)!=int(count_-1)||at<uintptr_t>(camera_,0x208))return fail(__LINE__);
  const unsigned listed=at<unsigned>(scene_,0x58);if(listed<count_||listed>count_+1)return fail(__LINE__);
  if(behavior_[0]||at<unsigned>(scene_,0xd8)||at<unsigned>(scene_,0xa4))return fail(__LINE__); // no room/emitter prewarm skipped by fresh serial
  if(slot(camera_,8)!=0x47f320||at<uintptr_t>(camera_,0x98)!=scene_)return fail(__LINE__);
  const auto list=at<uintptr_t>(scene_,0x54);if(!list)return fail(__LINE__);
  for(unsigned j=0;j<listed;++j){const auto g=at<uintptr_t>(list,j*4);bool ours=false;for(unsigned i=0;i<count_;++i)ours=ours||g==gobs_[i];
   if(!ours&&!focus_gob(g,scene_))return fail(__LINE__);}
  for(unsigned i=0;i<count_;++i){
   if(!gobs_[i]||at<uintptr_t>(gobs_[i],0x94)!=scene_||at<uintptr_t>(gobs_[i],0x1b4)!=behavior_[i]||slot(gobs_[i],0x14)!=(i+1==count_?0x481d50u:0x4e1d40u))return fail(__LINE__);
   if(i&&(!behavior_[i]||at<uintptr_t>(behavior_[i])!=0x9918d8||at<uintptr_t>(behavior_[i],0x10)!=gobs_[i]||at<uintptr_t>(behavior_[i],0x14)!=gobs_[0]||!at<uintptr_t>(behavior_[i],0x18)))return fail(__LINE__);
   if(i){const char*hook=i+1==count_?"fp_camera":(i==1?"rhand":"lhand");
    if(slot(gobs_[0],0x10c)!=0x4587f0||at<uintptr_t>(behavior_[i],0x18)!=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const char*)>(0x4587f0)(gobs_[0],hook))return fail(__LINE__);}
   unsigned occurrences=0;for(unsigned j=0;j<listed;++j)occurrences+=at<uintptr_t>(list,j*4)==gobs_[i];if(occurrences!=1)return fail(__LINE__);
  }
  return gobs_[count_-1]==camera_+4||fail(__LINE__);
 }
 bool render_raw(){
  if(at<int>(0xa32a54)||at<int>(0xa32a30)||width_<=0||height_<=0)return fail(__LINE__);
  const short before=at<short>(0xa309c0);if(before<0||before>8)return fail(__LINE__);
  // Native zero camera viewport inherits the freshly pushed view rectangle.
  for(unsigned i=0;i<4;++i)if(at<int>(camera_,0x218+i*4))return fail(__LINE__);
  bool returned=false,restored=false;__try{
   const auto push=reinterpret_cast<int(__cdecl*)(int,int,int,int,const float*,int,float)>(0x479460);
   if(push(0,0,width_,height_,reinterpret_cast<float*>(view_+0x28),1,1.f)){
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x47f320)(camera_);returned=true;
   }
  }__finally{
   if(!at<int>(0xa32a30)){const short after=at<short>(0xa309c0);if(after==before+1)reinterpret_cast<void(__cdecl*)()>(0x4799c0)();restored=at<short>(0xa309c0)==before;}
  }
  return (returned&&restored)||fail(__LINE__);
 }
public:
 bool bind(uint64_t owner,uintptr_t view,uintptr_t arms,uintptr_t right,uintptr_t left,int width,int height,bool unarmed=false){
  if(attempted_||!owner||!view||!arms||(!right&&!unarmed)||(unarmed&&(right||left))||width<=0||height<=0)return fail(__LINE__);attempted_=true;
  __try{
   if(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))!=0x400000)return fail(__LINE__);
   for(const auto&p:pins)if(std::memcmp(reinterpret_cast<void*>(p.address),p.bytes,p.size)&&!hooked_entry_ok(p))return fail(__LINE__);
   view_=view;scene_=at<uintptr_t>(view,0x14);camera_=at<uintptr_t>(view,0x18);if(!camera_)return fail(__LINE__);
   gobs_[count_++]=arms;if(right)gobs_[count_++]=right;if(left)gobs_[count_++]=left;gobs_[count_++]=camera_+4;
   for(unsigned i=0;i<count_;++i)behavior_[i]=at<uintptr_t>(gobs_[i],0x1b4);
   if(!graph())return fail(__LINE__);owner_=owner;thread_=GetCurrentThreadId();width_=width;height_=height;return true;
  }__except(EXCEPTION_EXECUTE_HANDLER){return fail(__LINE__);}
 }
 bool same(uint64_t owner){if(!owner_||owner!=owner_||thread_!=GetCurrentThreadId())return false;__try{return graph();}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
 // Read-only; actual current native graph is checked, including camera hook.
 bool binding(Binding& out){
  out={};if(!same(owner_))return false;
  out={owner_,view_,scene_,gobs_[0],camera_,count_-2};return true;
 }
 unsigned count()const{return count_;}
 bool read_serial(uint32_t&v){__try{v=at<uint32_t>(scene_,0x50);return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
 bool write_serial(uint32_t old,uint32_t value){__try{if(at<uint32_t>(scene_,0x50)!=old)return false;at<uint32_t>(scene_,0x50)=value;return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
 bool animate(unsigned i,float dt){if(i>=count_)return false;__try{if(!at<int>(0xa04a20))return false;reinterpret_cast<void(__thiscall*)(uintptr_t,float)>(slot(gobs_[i],0x14))(gobs_[i],dt);return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
 bool read_stamp(unsigned i,uint32_t&v){if(i>=count_)return false;__try{v=at<uint32_t>(gobs_[i],0x1b8);return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
 bool stamp_is(unsigned i,uint32_t value){uint32_t v=0;return read_stamp(i,v)&&v==value;}
 bool write_stamp(unsigned i,uint32_t old,uint32_t value){if(i>=count_)return false;__try{if(at<uint32_t>(gobs_[i],0x1b8)!=old)return false;at<uint32_t>(gobs_[i],0x1b8)=value;return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
 bool deferred(bool&v){__try{v=at<int>(0x9f5d40)!=0&&at<unsigned char>(0xa2004c)!=0;return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
 // Requires a successful Clock::prepare of this exact owner/pass in the host.
 bool muzzle(unsigned hand,kja_fpmuzzle::V&out){
  const unsigned i=hand+1;if(hand>1||i>=count_-1)return false;
  __try{if(!same(owner_))return false;float p[3]={NAN,NAN,NAN},q[4]{};
   if(slot(gobs_[i],0x98)!=0x462b90)return false;
   if(!reinterpret_cast<int(__thiscall*)(uintptr_t,const char*,float*,float*)>(0x462b90)(gobs_[i],"bullethook",p,q))return false;
   out={p[0],p[1],p[2]};return kja_fpmuzzle::representable(out);
  }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
 }
 bool viewport(int w,int h){if(w<=0||h<=0||w>16384||h>16384||!same(owner_))return false;width_=w;height_=h;return true;}
 bool camera_snapshot(kja_fpmuzzle::Camera&out){return same(owner_)&&snapshot_camera(camera_,width_,height_,out,true);}
 static bool delta(float&out){__try{return kja_fpready01::delta(at<float>(0x9f62b0),out);}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
 static bool snapshot_camera(uintptr_t camera,int width,int height,kja_fpmuzzle::Camera&out,bool own_preview=false){
  if(!camera||width<=0||height<=0)return false;__try{
   if(slot(camera,8)!=0x47f320||(!own_preview&&at<int>(0xa32a54)))return false;
   const int x=at<int>(camera,0x218),y=at<int>(camera,0x21c),w=at<int>(camera,0x220),h=at<int>(camera,0x224);
   if(x||y||((w||h)&&(w!=width||h!=height)))return false; // partial viewport needs a separate pixel mapping
   kja_fppose::Pose p{};p.eye={at<float>(camera,0xa8),at<float>(camera,0xac),at<float>(camera,0xb0)};
   p.w=at<float>(camera,0xb4);p.x=at<float>(camera,0xb8);p.y=at<float>(camera,0xbc);p.z=at<float>(camera,0xc0);
   p.vfov=at<float>(camera,0x204);p.near_m=at<float>(camera,0x210);p.far_m=at<float>(camera,0x214);p.width=width;p.height=height;
   return kja_fppose::camera(p,out);
  }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
 }
 // Exact known Camera pose bytes, qualified by bind()/graph()/thread, also read
 // by snapshot_camera and Camera::SetViewMatrix. No world address is accepted.
 bool camera_bytes(kja_fp6::CameraBytes&out){
  if(!same(owner_))return false;
  __try{std::memcpy(out.a,reinterpret_cast<void*>(camera_+0xa8),sizeof out.a);
   kja_fpmuzzle::Camera check{};return camera_snapshot(check);
  }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
 }
 bool camera_exchange(const kja_fp6::CameraBytes&expected,const kja_fp6::CameraBytes&value){
  if(!same(owner_))return false;
  __try{void* p=reinterpret_cast<void*>(camera_+0xa8);
   if(std::memcmp(p,expected.a,sizeof expected.a))return false;
   std::memcpy(p,value.a,sizeof value.a);MemoryBarrier();
   return same(owner_)&&!std::memcmp(p,value.a,sizeof value.a);
  }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
 }
 bool draw_owned(){__try{return render_raw();}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
};
}
