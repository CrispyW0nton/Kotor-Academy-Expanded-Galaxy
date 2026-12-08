#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
// CSWSCreature::UpdateActiveMovement (int thiscall, one int argument, retail ret 4). Installed only behind the bridge's
// existing exact retail SHA gate; mismatches refuse allies.
namespace kja_companion_move {
inline bool (*owned)(uintptr_t) = nullptr;
using Move = int(__thiscall*)(uintptr_t, int);
inline Move original = nullptr;
inline unsigned skipped = 0;
inline int __fastcall dispatch(uintptr_t c, uintptr_t, int mode) {
    if (owned && owned(c)) {
        ++skipped;
        return 1;
    }
    return original(c, mode);
}
inline bool install(uintptr_t site = 0x5c3f70) {
    if (original) return true;
    const uint8_t expected[] = {0x55, 0x8b, 0xec, 0x6a, 0xff};
    constexpr size_t N = sizeof(expected);
    if (memcmp(reinterpret_cast<void*>(site), expected, N)) return false;
    auto* code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!code) return false;
    memcpy(code, expected, N);
    code[N] = 0xe9;
    uint32_t rel = uint32_t(site + N - reinterpret_cast<uintptr_t>(code + N + 5));
    memcpy(code + N + 1, &rel, 4);
    DWORD old = 0;
    if (!VirtualProtect(code, 64, PAGE_EXECUTE_READ, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    if (!VirtualProtect(reinterpret_cast<void*>(site), N, PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return false;
    }
    original = reinterpret_cast<Move>(code);
    uint8_t patch[N];
    memset(patch, 0x90, N);
    patch[0] = 0xe9;
    rel = uint32_t(reinterpret_cast<uintptr_t>(&dispatch) - (site + 5));
    memcpy(patch + 1, &rel, 4);
    memcpy(reinterpret_cast<void*>(site), patch, N);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(site), N, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    return true;
}
}
