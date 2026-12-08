#pragma once
#include "force_power_wire_PUSHDIST13P_v001.h"
namespace kja_forcepwr13 {
inline bool push = true, wave = true, whirl = true;
inline uint32_t whirlwind_mask(uintptr_t c) {
    uint16_t status = 0;
    return whirl && kja_stun_native::status(c, status) && status == 10
               ? uint32_t(KJA_NPC_E_HELPLESS | kja_forcepwr13_wire::Whirl)
               : 0u;
}
}
