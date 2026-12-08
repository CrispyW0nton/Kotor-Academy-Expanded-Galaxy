#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
// K2 powers lightsabers on its own (it ignites them when combat mode starts and sheathes them when it ends). In Action
// mode JA's saber (key 1) owns the blade, and fighting K2 every few frames flickered the blade (ignite/retract
// animations). This gate sits on the per-item powered setter
// 0x007FE6C0(item, powered, 1, transition, quiet) and drops K2's own calls that would change the player's saber items
// while the bridge owns them. The bridge's own calls set bridge_call and always pass. Exact x86 entry detour, same
// contract as kja_cb_gate: the five stolen bytes are push ebp; mov ebp,esp; push -1 (no relative operands). Installed
// once on the game thread and kept until process exit.
namespace kja_saber_gate {
using Set = void(__thiscall*)(uintptr_t, int, int, int, int);
inline Set original = nullptr;
inline bool bridge_call = false;                // game thread only
inline int (*owned_state)(uintptr_t) = nullptr; // 1 = not owned (pass through), else the powered state to keep
inline uint32_t dropped = 0;
// Forcing quiet keeps K2's ignite sound and hum loop off, as for the bridge's own toggles.
inline bool force_quiet = false;
inline void __fastcall dispatch(uintptr_t self, uintptr_t, int powered, int a, int transition, int quiet) {
    if (!bridge_call && owned_state) {
        const int keep = owned_state(self);
        if (keep >= 0 && powered != keep) {
            ++dropped;
            return;
        }
    }
    if (force_quiet) quiet = 1;
    original(self, powered, a, transition, quiet);
}
inline void call(uintptr_t item, int powered, int transition) {
    const Set f = original ? original : reinterpret_cast<Set>(0x7fe6c0);
    bridge_call = true;
    f(item, powered, 1, transition, 1);
    bridge_call = false;
}
inline bool install(uintptr_t site) {
    if (original) return true;
    const uint8_t expected[5] = {0x55, 0x8b, 0xec, 0x6a, 0xff};
    if (memcmp(reinterpret_cast<void*>(site), expected, 5)) return false;
    auto code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!code) return false;
    memcpy(code, expected, 5);
    code[5] = 0xe9;
    const uint32_t back = uint32_t(site + 5 - reinterpret_cast<uintptr_t>(code + 10));
    memcpy(code + 6, &back, 4);
    DWORD old = 0;
    if (!VirtualProtect(code, 16, PAGE_EXECUTE_READ, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    FlushInstructionCache(GetCurrentProcess(), code, 16);
    if (!VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    original = reinterpret_cast<Set>(code);
    uint8_t jump[5] = {0xe9};
    const uint32_t offset = uint32_t(reinterpret_cast<uintptr_t>(&dispatch) - (site + 5));
    memcpy(jump + 1, &offset, 4);
    memcpy(reinterpret_cast<void*>(site), jump, 5);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(site), 5, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    return true;
}
}
