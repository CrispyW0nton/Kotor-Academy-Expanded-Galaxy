#pragma once
// The existing pose hook cannot distinguish a head-sourced beam from an intentional head glow. Route ONLY the two
// self-source beam records at EffectBeam's SetObject(0, effector) call; all drawing still uses Cache::apply. Exact
// retail 1.0.2 image is gated by the compiled root before configure.
// 00672646 calls CGameEffect::SetObjectID (005E4F00), thiscall ret 8.
// By this point creator +18 and ints[visual,body-node,miss] are initialized. Native SetObject writes object[0] at +78,
// after which the effect is copied onto the VM stack by 0067266B. No VM stack or script bytecode is changed.
#include "force_hand_fx_FORCEFX01_v001.h"
namespace kja_forcefx_native {
inline bool (*owned_caster)(uint32_t) = nullptr;
inline void (*beam_observer)(uintptr_t, int, uint32_t) = nullptr;
inline bool installed = false;
inline uint32_t redirects = 0;
constexpr uintptr_t site = 0x672646;
constexpr unsigned char original[5] = {0xe8, 0xb5, 0x28, 0xf7, 0xff};
inline bool wanted(uint32_t visual, int node, uint32_t creator, uint32_t source, bool owned) {
    return kja_forcefx::enabled && owned && creator && creator != 0x7f000000u && source == creator && node == 2 &&
           (visual == 2026 || visual == 2061 || visual == 9160);
}
inline bool adjust(uintptr_t effect, int index, uint32_t source) {
    if (index != 0 || !kja_forcefx::enabled || !owned_caster) return false;
    uint32_t creator = 0, stored = 0;
    int count = 0;
    uintptr_t ints = 0;
    int args[3]{};
    if (!kja_pose::copy_read(effect + 0x18, &creator, 4) || !kja_pose::copy_read(effect + 0x78, &stored, 4) ||
        stored != source || !kja_pose::copy_read(effect + 0x30, &count, 4) || count < 3 || count > 4096 ||
        !kja_pose::copy_read(effect + 0x34, &ints, 4) || !ints || !kja_pose::copy_read(ints, args, sizeof(args)))
        return false;
    if (!wanted(uint32_t(args[0]), args[1], creator, source, owned_caster(creator)) || !kja_pose::writable(ints + 4, 4))
        return false;
    const int hand = 0;
    if (!kja_pose::copy_write(ints + 4, &hand, 4)) return false;
    ++redirects;
    return true;
}
inline void __fastcall source_object(uintptr_t effect, uintptr_t, int index, uint32_t source) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, int, uint32_t)>(0x5e4f00)(effect, index, source);
    // Preserve the native caller's FP state, as the existing pose hooks do.
    alignas(16) unsigned char fp_state[512];
    _fxsave(fp_state);
    __try {
        __try {
            adjust(effect, index, source);
            kja_heal01::flame_beam_created(effect, index, source);
            if (beam_observer) beam_observer(effect, index, source);
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    } __finally {
        _fxrstor(fp_state);
    }
}
inline bool install() {
    if (installed) return true;
    if (!kja_forcefx::enabled) return false;
    const unsigned char handler[16] = {0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x2b, 0x9f, 0x95, 0, 0x64, 0xa1, 0, 0, 0, 0};
    const unsigned char setter[12] = {0x55, 0x8b, 0xec, 0x51, 0x89, 0x4d, 0xfc, 0x8b, 0x45, 0x08, 0x8b, 0x4d};
    if (memcmp(reinterpret_cast<const void*>(site), original, 5) ||
        memcmp(reinterpret_cast<const void*>(0x6724e0), handler, 16) ||
        memcmp(reinterpret_cast<const void*>(0x5e4f00), setter, 12))
        return false;
    DWORD protection = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &protection)) return false;
    const int32_t relative = int32_t(reinterpret_cast<uintptr_t>(&source_object) - (site + 5));
    *reinterpret_cast<unsigned char*>(site) = 0xe8;
    memcpy(reinterpret_cast<void*>(site + 1), &relative, 4);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(site), 5, protection, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    installed = true;
    return true;
}
}
