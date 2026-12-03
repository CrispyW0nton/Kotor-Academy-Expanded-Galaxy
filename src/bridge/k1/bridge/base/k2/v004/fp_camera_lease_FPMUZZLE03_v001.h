#pragma once
#include <cstdint>
#include <cstring>
namespace kja_fplease {
struct Stamp {uint64_t version=0,pass=0,frame=0;uintptr_t module=0,camera=0;unsigned char pose[28]{};
 bool operator==(const Stamp&b)const{return version==b.version&&pass==b.pass&&frame==b.frame&&module==b.module&&camera==b.camera&&!std::memcmp(pose,b.pose,28);}
 bool valid()const{return version&&pass&&frame&&module&&camera;}};
template<class Ops>class Lease {
 Ops&ops;Stamp held_{};bool acquired_=false;
public:
 explicit Lease(Ops&o):ops(o){}Lease(const Lease&)=delete;Lease&operator=(const Lease&)=delete;
 bool acquire(){if(acquired_)return false;Stamp now{};uint32_t flag=0;
  if(!ops.read(now,flag)||flag!=1||!now.valid()||!ops.exchange(now,1,0))return false;
  held_=now;acquired_=true;return true;}
 bool release(){if(!acquired_)return false;acquired_=false;Stamp now{};uint32_t flag=0;
  return ops.read(now,flag)&&flag==0&&now==held_&&ops.exchange(held_,0,1);}
};
}
