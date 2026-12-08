//  SPDX-License-Identifier: GPL-2.0-only
//  AREAFIX355: CSWSArea::AllocateRoomEnvironmentArrays (0x0052d8f0) sizes the room map at area + 0x29c by the ARE "Rooms" list, but
//  CSWSArea::LoadArea (0x005236b0) writes one byte per LYT room into it. An area whose layout has more rooms than its ARE (KOTOR I stunt_07,
//  the Taris escape: 17 against 7) writes past the block and damages the heap: the "random" crashes after that scene. The map is made big
//  enough here and cleared, so a room without an ARE row reads row 0 instead of left-over memory.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace kja_areafix355 {

inline bool installed = false;
inline const char* reason = "not_run";
inline volatile LONG areas = 0;
constexpr uintptr_t site = 0x0052db5a, engineNew = 0x00919723;
constexpr size_t mapBytes = 4096;

inline void* __cdecl roomMap(size_t n) {
    const size_t size = n < mapBytes ? mapBytes : n;
    void* p = reinterpret_cast<void*(__cdecl*)(size_t)>(engineNew)(size);
    if (p) std::memset(p, 0, size);
    InterlockedIncrement(&areas);
    return p;
}

inline const char* install() {
    if (installed) return reason;
    uint8_t before[5] = {0xe8}, after[5] = {0xe8};
    const uint32_t from = uint32_t(engineNew - (site + 5)),
                   to = uint32_t(reinterpret_cast<uintptr_t>(&roomMap) - (site + 5));
    std::memcpy(before + 1, &from, 4);
    std::memcpy(after + 1, &to, 4);
    const uint8_t around[4] = {0x8b, 0x55, 0x08, 0x52}; // mov edx,[ebp+8]; push edx
    __try {
        if (std::memcmp(reinterpret_cast<const void*>(site), before, 5) ||
            std::memcmp(reinterpret_cast<const void*>(site - 4), around, 4))
            return reason = "bytes_differ";
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return reason = "unreadable";
    }
    DWORD old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(site), 5, PAGE_EXECUTE_READWRITE, &old))
        return reason = "protect_failed";
    std::memcpy(reinterpret_cast<void*>(site), after, 5);
    VirtualProtect(reinterpret_cast<void*>(site), 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), 5);
    installed = true;
    return reason = "ok";
}

} // namespace kja_areafix355
