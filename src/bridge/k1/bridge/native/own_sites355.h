//  SPDX-License-Identifier: GPL-2.0-only
//  OWNSITES355: the campaign script observer (SBLIVE02) replaces the first 6 bytes of the script runner (0x006fd8d0) once a flight can start. Code that
//  checks that function before it hands out a lightsaber, repairs a transition or revives an HK-50 must accept that one change, and only that.
#ifndef KJA_OWN_SITES355_H
#define KJA_OWN_SITES355_H
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace kja_own_sites {

constexpr uintptr_t scriptRunner = 0x006fd8d0;
inline const void* scriptRunnerOwner = nullptr; // set by sblive02::install to its own entry

inline bool matches(uintptr_t at, const void* expected, size_t size) {
    if (!std::memcmp(reinterpret_cast<const void*>(at), expected, size)) return true;
    static constexpr uint8_t stock[6] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08};
    if (at != scriptRunner || !scriptRunnerOwner || size < sizeof stock || std::memcmp(expected, stock, sizeof stock))
        return false;
    const auto* now = reinterpret_cast<const uint8_t*>(at);
    uint32_t rel = 0;
    std::memcpy(&rel, now + 1, 4);
    return now[0] == 0xe9 && now[5] == 0x90 &&
           uintptr_t(uint32_t(at + 5) + rel) == reinterpret_cast<uintptr_t>(scriptRunnerOwner) &&
           !std::memcmp(now + sizeof stock, static_cast<const uint8_t*>(expected) + sizeof stock, size - sizeof stock);
}

} // namespace kja_own_sites
#endif
