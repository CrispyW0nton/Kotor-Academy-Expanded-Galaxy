#pragma once
#include <windows.h>
#include <cstdint>
#include "../../protocol/kja_stun_STUN01_v001.h"
namespace kja_stun_native {
// 006DAA00 tests it for combat/AI. Reading the applied dominant state respects saves, immunity, stacking and native
// expiry. No commandable-only inference: +0xEC is also set by scripts/dialogue.
inline bool read(uintptr_t creature, const uint16_t* helpless, int nh, const uint16_t* fear, int nf, uint32_t& mask) {
    mask = 0;
    __try {
        if (!creature) return true;
        const uint8_t status = *reinterpret_cast<const uint8_t*>(creature + 0xff5);
        mask = kja_stun::classify(status, helpless, nh, fear, nf);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        mask = 0;
        return false;
    }
}
// The same applied dominant status byte, raw (player crush presentation only).
inline bool status(uintptr_t creature, uint16_t& out) {
    out = 0;
    __try {
        if (creature) out = *reinterpret_cast<const uint8_t*>(creature + 0xff5);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = 0;
        return false;
    }
}
}
