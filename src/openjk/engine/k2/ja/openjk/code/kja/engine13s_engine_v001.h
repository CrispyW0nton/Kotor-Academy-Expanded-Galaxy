#pragma once
#include "protocol/engine13s_wire_v001.h"
// Ordinary JA client frames continue during the screen hold, with physical
// movement/fire/mouse input neutral until the matching takeover view arrives.
static bool KJA_Engine13SHolding(){
    if(!Cvar_Get("kja_engine13s","1",0)->integer)return false;
    static kja_engine13s_wire::Mapping wire;kja_engine13s_wire::Hold h{};
    return wire.open(false)&&kja_mod::read(wire.data->hold,h)&&h.active
        &&kja_engine13s_wire::fresh(h.qpc);
}
