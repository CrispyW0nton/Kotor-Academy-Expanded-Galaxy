#pragma once
#include "kja_grip_GRIP01_v001.h"
namespace kja_grip {
// A separate producer can publish while read() runs. Only the post-read clock is comparable.
template<class Reader,class Clock>
inline bool read_fresh(Host& host,Reader read,Clock clock,uint64_t frequency){
    if(!read(host))return false;
    const uint64_t now=clock();
    return kja_npc::fresh(host.qpc,now,frequency)&&kja_npc::fresh(host.f_qpc,now,frequency);
}
}
