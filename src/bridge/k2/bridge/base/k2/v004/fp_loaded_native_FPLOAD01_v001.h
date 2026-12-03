#pragma once
#include <windows.h>
#include <cstring>
#include <new>
#include "fp_loaded_core_FPLOAD01_v001.h"
#include "fp_loaded_assets_FPLOAD01_v001.h"
#include "fp_loaded_pins_FPLOAD01_v001.h"
#include "saber_rebuild_sha_SBR2_v001.h"
namespace kja_fpload_native {
static_assert(sizeof(void*)==4,"KOTOR II retail x86 only");
template<class T>inline T&at(uintptr_t p,size_t o=0){return *reinterpret_cast<T*>(p+o);}
inline bool digest(uintptr_t p,size_t n,const char*h){try{return kja_sbr2_resources::sha256_hex(reinterpret_cast<const uint8_t*>(p),n)==h;}catch(...){return false;}}
// Same qualified read-only ResMan lookup used by texture_kind_unique.
inline kja_fpload::Presence resource_presence(const char* name,uint16_t type){
 using P=kja_fpload::Presence;
 __try{
  if(!name||std::memcmp(reinterpret_cast<const void*>(0x711ed0),"\x55\x8b\xec\x83\xec\x10\x89\x4d\xf0",9))return P::unknown;
  const auto manager=*reinterpret_cast<uintptr_t*>(0xa1b490);
  const auto length=strnlen(name,17);
  if(!manager||!length||length>16)return P::unknown;
  char ref[16]{};std::memcpy(ref,name,length);
  using Exists=int(__thiscall*)(uintptr_t,const void*,uint32_t,int*);
  return reinterpret_cast<Exists>(0x711ed0)(manager,ref,type,nullptr)?P::present:P::absent;
 }__except(EXCEPTION_EXECUTE_HANDLER){return P::unknown;}
}
struct Exo{const char*p;uint32_t length;};
class Api{
 DWORD thread_=0;bool qualified_=false,faulted_=false;
 bool callbacks()const{return at<uintptr_t>(0xa3082c)==0x93bc00&&at<uintptr_t>(0xa30830)==0x93c130;}
 bool source_raw(const kja_fpload::Demand&d)const{
  return d.owned&&!d.attempted&&d.data&&d.wrapper&&d.resource&&at<uint16_t>(d.data-6)==d.type&&at<uintptr_t>(d.data-4)==d.wrapper&&at<uintptr_t>(d.wrapper,8)==d.resource&&at<uint16_t>(d.resource,4)>0&&at<uint32_t>(d.resource,0x2c)==d.size&&at<uintptr_t>(d.resource,0x30)==d.data;
 }
 kja_fpload::Acquire acquire_raw(const kja_fpload::Asset&a,bool mdl,kja_fpload::Demand&d){
  if(mdl&&kja_fpload::missing_model_pair(a.alias,resource_presence))return kja_fpload::Acquire::rejected;
  int n=0;const auto data=reinterpret_cast<uintptr_t(__cdecl*)(const char*,const char*,int*)>(0x93bc00)(a.alias,mdl?"MDL":"MDX",&n);
  if(!data)return kja_fpload::Acquire::rejected;
  d.data=data;d.size=n>0?uint32_t(n):0;d.type=mdl?2002:3008;d.owned=true;
  // If ownership prefix is malformed, no speculative release through it.
  if(at<uint16_t>(data-6)!=d.type)return kja_fpload::Acquire::fault;
  d.wrapper=at<uintptr_t>(data-4);if(!d.wrapper)return kja_fpload::Acquire::fault;d.resource=at<uintptr_t>(d.wrapper,8);
  if(!source_raw(d))return kja_fpload::Acquire::fault;
  if(n<=0||d.size!=(mdl?a.mdl_size:a.mdx_size)||!digest(data,d.size,mdl?a.mdl_hash:a.mdx_hash))return kja_fpload::Acquire::rejected;
  if(mdl&&(d.size<196||at<uint32_t>(data)!=0||at<uint32_t>(data,4)!=d.size-12||at<uint32_t>(data,8)!=a.mdx_size||std::strncmp(reinterpret_cast<const char*>(data+20),a.alias,32)||_strnicmp(reinterpret_cast<const char*>(data+148),"NULL",32)))return kja_fpload::Acquire::rejected;
  return kja_fpload::Acquire::ok;
 }
 bool release_raw(kja_fpload::Demand&d){
  if(!d.owned)return !d.attempted;
  if(!callbacks()||!source_raw(d))return false;
  const auto before=at<uint16_t>(d.resource,4);d.attempted=true;
  reinterpret_cast<void(__cdecl*)(uintptr_t,int)>(0x93c130)(d.data,0);
  // Positive remaining demand means other native owners stay alive. Only our
  // one increment is released. Last-demand wrapper may now be dead: no read.
  if(before>1){d.attempted=false;const bool ok=source_raw(d)&&at<uint16_t>(d.resource,4)==before-1;d.attempted=true;if(!ok)return false;}
  d={};return true;
 }
public:
 bool configure(){if(faulted_||(thread_&&thread_!=GetCurrentThreadId()))return false;__try{
  if(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))!=0x400000)return false;
  for(const auto&p:pins)if(!digest(p.address,p.size,p.hash))return false;
  if(!callbacks())return false;thread_=GetCurrentThreadId();qualified_=true;return true;
 }__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return false;}}
 bool admit(){if(!qualified_||faulted_||thread_!=GetCurrentThreadId())return false;__try{return callbacks()&&at<int>(0xa7374c)==0;}__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return false;}}
 uintptr_t cached(const char*n){__try{return reinterpret_cast<uintptr_t(__cdecl*)(const char*)>(0x48e060)(n);}__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return 0;}}
 int count(uintptr_t v){__try{return at<int>(v,0x20);}__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return -1;}}
 uintptr_t get(uintptr_t v,int n){__try{return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,int)>(0x4184b0)(v,n);}__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return 0;}}
 kja_fpload::Counters counters(){__try{return {at<uint32_t>(0xa20084),at<uint32_t>(0xa1ffac)};}__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return {UINT32_MAX,UINT32_MAX};}}
 kja_fpload::Acquire acquire(const kja_fpload::Asset&a,bool mdl,kja_fpload::Demand&d){if(!admit())return kja_fpload::Acquire::fault;__try{auto r=acquire_raw(a,mdl,d);if(r==kja_fpload::Acquire::fault)faulted_=true;return r;}__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return kja_fpload::Acquire::fault;}}
 bool source(const kja_fpload::Demand&d){__try{return source_raw(d);}__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return false;}}
 bool hash(const kja_fpload::Demand&d,const char*h){__try{return source_raw(d)&&digest(d.data,d.size,h);}__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return false;}}
 uintptr_t add(uintptr_t v,const char*n){if(!admit())return 0;__try{Exo rr{n,uint32_t(std::strlen(n)+1)};return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,const Exo*,int)>(0x418360)(v,&rr,-1);}__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return 0;}}
 bool model(uintptr_t gob,uintptr_t m,const kja_fpload::Asset&a,const kja_fpload::Demand&mdx){__try{
  if(!gob||!m||at<uintptr_t>(gob,0x84)!=m||at<uint32_t>(m,0x54)==0||std::strncmp(reinterpret_cast<const char*>(m+8),a.alias,32))return false;
  const auto reader=at<uintptr_t>(m,0xb4);if(!reader)return false;
  return at<uintptr_t>(reader)==0&&at<uintptr_t>(reader,0x18)==mdx.data&&at<uintptr_t>(reader,0xc)==mdx.data+mdx.size&&at<uint32_t>(reader,0x10)==0;
 }__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return false;}}
 bool release(kja_fpload::Demand&d){if(thread_!=GetCurrentThreadId()||faulted_)return false;__try{const bool ok=release_raw(d);if(!ok)faulted_=true;return ok;}__except(EXCEPTION_EXECUTE_HANDLER){faulted_=true;return false;}}
};
// Heap owner is retained on quarantine. No destructor invokes native cleanup.
struct Creator{Api api;kja_fpload::Witness<Api>witness{api};};
}
