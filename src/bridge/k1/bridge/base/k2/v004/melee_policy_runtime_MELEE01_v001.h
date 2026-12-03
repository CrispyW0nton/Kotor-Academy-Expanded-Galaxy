#pragma once
#include "../../protocol/kja_melee_MELEE01_v001.h"
// K2 is C++17; keep mutable bridge-only state out of JA's C++14 protocol.
namespace kja_melee {
inline unsigned current_player_tier=0;
inline bool (*veto)(const kja_cb_event&)=nullptr;
inline void (*after_hit)(const kja_cb_event&,int,const kja_cb::NativeVerdict&)=nullptr;
// MELEE02: no species/chargen entitlement; feats are authoritative.
}
