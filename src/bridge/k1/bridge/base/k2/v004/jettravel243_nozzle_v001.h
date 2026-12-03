#pragma once
#include "holster_core_HOLSTER01_v002.h"
#include "jetgren236_policy.h"

namespace jettravel243 {
// Serialized mouths on the reviewed Bendak-derived idle pack. They use the
// same local X and -Z convention as Bendak's NPC renderer route.
constexpr double bendakX = .130, bendakY = -.015, bendakZ = -.211;
using kja_holster01::TRS;
using kja_holster01::V;

inline bool mouthPair(V l,V r,V ld,V rd) {
    return jetgren236::nozzle_pair({l.x,l.y,l.z},{r.x,r.y,r.z},
                                  {ld.x,ld.y,ld.z},{rd.x,rd.y,rd.z});
}

inline bool fittedMouths(const TRS& bodyHook,const TRS& fittedPack,V (&at)[2],V (&axis)[2]) {
    using namespace kja_holster01;
    const auto root=compose(bodyHook,fittedPack);
    at[0]=compose(root,{{-bendakX,bendakY,bendakZ},{}}).p;
    at[1]=compose(root,{{ bendakX,bendakY,bendakZ},{}}).p;
    axis[0]=axis[1]=rotate(root.q,{0,0,-1});
    return mouthPair(at[0],at[1],axis[0],axis[1]);
}
}
