#pragma once
#include "blade_length_STANCE01_v003.h"
namespace kja_stance_length {
inline bool enabled = false;
inline bool native_read(uint32_t address, void* out, size_t size) {
    __try {
        memcpy(out, reinterpret_cast<const void*>(address), size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline uint32_t equipped(uint32_t item_id) {
    if (!enabled || item_id == KJA_ITEM_NONE) return 0;
    __try {
        uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        uintptr_t client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
        if (!client) return 0;
        uintptr_t item = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x73f530)(client, item_id);
        if (!item) return 0;
        // SetWeaponPowered's disassembly adds +0x10 before Get_0x68: full item +0x78.
        uintptr_t animation = *reinterpret_cast<uintptr_t*>(item + 0x78);
        if (!animation) return 0;
        uintptr_t vt = *reinterpret_cast<uintptr_t*>(animation);
        uintptr_t gob = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, int)>(*reinterpret_cast<uintptr_t*>(vt + 8))(
            animation, 0xff);
        if (!gob) return 0;
        uint32_t model = *reinterpret_cast<uint32_t*>(gob + 0x84);
        if (!model) return 0;
        auto reader = [](uint32_t a, void* out, size_t n) { return native_read(a, out, n); };
        // All native pointers are local to this exact-EXE-gated game-thread poll.
        return measure(reader, model).mm;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
}
