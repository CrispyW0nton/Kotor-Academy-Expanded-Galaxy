#pragma once
// AIActionCastSpell 0x005B96F0 drops a cast whose ForbidItemMask (+0x198) meets GetEquippedArmorCategoryMask 0x0058AD80
// (call 0x005B9B86, test 0x005B9BA6/0x005B9BA9 -> RemoveSpellActionFromRound
// 0x00589BF0 + FlushPendingEquipmentActions 0x00589C30, return 3: no FP, no impact, no visual, nothing logged).
// Lightning/Shock/Storm/Drain/Death Field/Speed (forbid 0x3F) never resolved in armour although [kja]
// force_ignore_armor let the F-cast through (live: Lightning accepted three times, 0 damage, no hp_drop, no fizzle).
// Live player only (caster id == the polled player while INPUT02 is active and the waiver is on): clear armour bits
// 0x01..0x20 and keep 0x40 (lightsaber), because the required-item test 0x005B9C13 reuses the same mask from [ebp-0x5C]
// (Lightsaber Throw requires 0x40). Party NPCs, enemies and Classic mode stay vanilla.
// 0x0058AD80 is __thiscall with no stack arguments and a plain ret (0x0058AE5E): __fastcall (ECX=creature, EDX unused)
// has the same shape. Exact-byte gated: another patch on the call refuses the install (logged), behaviour unchanged.
#include <windows.h>
#include <cstdint>
#include <cstring>
namespace kja_cast_armor {
constexpr uintptr_t site = 0x5b9b86;
constexpr uint8_t orig[5] = {0xE8, 0xF5, 0x11, 0xFD, 0xFF}; // call 0x0058AD80
inline volatile bool waive = false;
inline volatile uint32_t player_id = 0x7f000000u;
inline volatile uint32_t waived = 0, last_mask = 0;
inline bool installed = false;
inline uint32_t __fastcall thunk(uintptr_t c, uintptr_t) {
    const uint32_t m = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x58ad80)(c);
    if (waive && c && *reinterpret_cast<const uint32_t*>(c + 4) == player_id && (m & 0x3fu)) {
        last_mask = m;
        ++waived;
        return m & ~0x3fu;
    }
    return m;
}
inline bool install() {
    if (installed) return true;
    if (memcmp(reinterpret_cast<const void*>(site), orig, 5)) return false;
    DWORD o = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &o)) return false;
    const int32_t rel = int32_t(reinterpret_cast<uintptr_t>(&thunk) - (site + 5));
    *reinterpret_cast<uint8_t*>(site) = 0xE8;
    memcpy(reinterpret_cast<void*>(site + 1), &rel, 4);
    VirtualProtect(reinterpret_cast<void*>(site), 5, o, &o);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    return installed = true;
}
// The bridge DLL is pinned and never unloads; kept for an explicit future shutdown path.
inline void uninstall() {
    if (!installed) return;
    DWORD o = 0;
    VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &o);
    memcpy(reinterpret_cast<void*>(site), orig, 5);
    VirtualProtect(reinterpret_cast<void*>(site), 5, o, &o);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    installed = false;
}
}
