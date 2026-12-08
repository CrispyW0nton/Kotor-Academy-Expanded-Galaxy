#pragma once
// C THROWNATIVE notes + decomp_0003.c). 7 callers incl. The AI round case 9 re-entry. The detour refuses (returns 0,
// nothing queued) for an owned caster unless the bridge has a pending cast for exactly that (caster, spell); the player
// and THROWNATIVE are never owned, so they pass untouched. Stolen bytes (exact check): 55 8B EC 81 EC 20 01 00 00 =
// push ebp; mov ebp,esp; sub esp,0x120 (no relative operand).
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <intrin.h> // _ReturnAddress
namespace kja_cast_gate {
using Add = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                             uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                             uint32_t);
inline Add original = nullptr;
inline bool (*refuse)(uintptr_t caster, uint32_t spell) = nullptr;
inline uint32_t refused = 0;
// Return address of the current AddCastSpellActions call (the site JMPs here, so _ReturnAddress is the original
// caller). ECHANI01 locks only casts issued from the bridge image (JKA-mode inputs).
inline uintptr_t last_caller = 0;
constexpr uintptr_t site = 0x565310;
constexpr uint8_t expected[9] = {0x55, 0x8b, 0xec, 0x81, 0xec, 0x20, 0x01, 0x00, 0x00};
// __fastcall: ECX=this, EDX unused, the callee pops the 18 stack dwords (0x48) exactly like the thiscall original. The
// by-value target vector (3 floats) passes through as raw dwords.
inline int __fastcall dispatch(uintptr_t self, uintptr_t, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                               uint32_t a5, uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10,
                               uint32_t a11, uint32_t a12, uint32_t a13, uint32_t a14, uint32_t a15, uint32_t a16,
                               uint32_t a17, uint32_t a18) {
    last_caller = reinterpret_cast<uintptr_t>(_ReturnAddress());
    if (refuse && refuse(self, a1)) {
        ++refused;
        return 0;
    }
    return original(self, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18);
}
inline bool installed() {
    return original != nullptr;
}
inline bool install() {
    if (original) return true;
    if (memcmp(reinterpret_cast<void*>(site), expected, 9)) return false;
    auto code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!code) return false;
    memcpy(code, expected, 9);
    code[9] = 0xe9;
    const uint32_t back = uint32_t(site + 9 - reinterpret_cast<uintptr_t>(code + 14));
    memcpy(code + 10, &back, 4);
    DWORD old = 0;
    if (!VirtualProtect(code, 32, PAGE_EXECUTE_READ, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    FlushInstructionCache(GetCurrentProcess(), code, 32);
    if (!VirtualProtect(reinterpret_cast<void*>(site), 9, PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    original = reinterpret_cast<Add>(code);
    uint8_t patch[9] = {0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90};
    const uint32_t offset = uint32_t(reinterpret_cast<uintptr_t>(&dispatch) - (site + 5));
    memcpy(patch + 1, &offset, 4);
    memcpy(reinterpret_cast<void*>(site), patch, 9);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(site), 9, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 9);
    return true;
}
} // namespace kja_cast_gate
