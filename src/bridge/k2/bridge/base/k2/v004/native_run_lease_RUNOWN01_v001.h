#pragma once
#include <cstdint>
namespace kja_runown {
enum class Presence { invalid, foreign, gone, owned };
struct Scan {
 bool valid=false; unsigned names=0, addresses=0; uintptr_t run=0,clip=0;
};
struct Lease {
 uintptr_t gob=0,model=0,root=0,run=0,clip=0; uint64_t generation=0; unsigned flags=0;
 void clear(){*this={};}
 bool valid()const{return gob&&model&&root&&run&&clip&&generation;}
 template<class Ops> static Scan scan(Ops& op,uintptr_t g,const char* name,unsigned flags,uintptr_t expected=0){
  Scan out{};if(!g||!name||!*name)return out;
  unsigned n=op.template read<unsigned>(g,0xe0);auto list=op.template read<uintptr_t>(g,0xdc);
  if(n>64||(!list&&n))return out;
  for(unsigned i=0;i<n;++i){
   auto r=op.template read<uintptr_t>(list,4*i);if(!r)return out;
   for(unsigned j=0;j<i;++j)if(op.template read<uintptr_t>(list,4*j)==r)return out;
   if(r==expected)++out.addresses;
   auto c=op.template read<uintptr_t>(r,0);
   if(c&&op.template read<unsigned>(r,8)==flags&&op.named(c,name)){++out.names;out.run=r;out.clip=c;}
  }
  out.valid=true;return out;
 }
 template<class Ops> bool capture(Ops& op,uintptr_t g,uintptr_t m,uintptr_t rt,uintptr_t expected_clip,const char* name,unsigned f){
  clear();auto s=scan(op,g,name,f);
  if(!s.valid||s.names!=1||s.clip!=expected_clip||op.template read<uintptr_t>(g,0x84)!=m||op.template read<uintptr_t>(g,0x98)!=rt)return false;
  const auto nonce=op.generation(s.run,s.clip);if(!nonce)return false;
  gob=g;model=m;root=rt;run=s.run;clip=s.clip;generation=nonce;flags=f;return valid();
 }
 template<class Ops> Presence presence(Ops& op,uintptr_t current,const char* name)const{
  if(!valid()||!current)return Presence::invalid;
  if(current!=gob||op.template read<uintptr_t>(current,0x84)!=model||op.template read<uintptr_t>(current,0x98)!=root)return Presence::foreign;
  auto s=scan(op,current,name,flags,run);if(!s.valid)return Presence::invalid;
  if(!s.addresses)return s.names?Presence::foreign:Presence::gone;
  return s.addresses==1&&s.names==1&&s.run==run&&s.clip==clip&&op.generation(run,clip)==generation?Presence::owned:Presence::foreign;
 }
 // The caller has current actor/area identity and executes on the game thread.
 // Native absence is acknowledged before freeing. No stop-by-name or stale
 // run dereference is permitted. A lost/ambiguous lease is not a release ACK.
 template<class Ops> bool release(Ops& op,uintptr_t current,const char* name){
  const auto p=presence(op,current,name);
  if(p==Presence::gone){clear();return true;}
  if(p!=Presence::owned)return false;
  op.detach_transition(current,run);
  if(presence(op,current,name)!=Presence::owned)return false;
  op.remove(current,run);
  auto after=scan(op,current,name,flags,run);
  if(!after.valid||after.addresses||op.template read<uintptr_t>(current,0x84)!=model||op.template read<uintptr_t>(current,0x98)!=root)return false;
  if(op.generation(run,clip)!=generation)return false;
  op.destroy(run);clear();return true;
 }
};
}
