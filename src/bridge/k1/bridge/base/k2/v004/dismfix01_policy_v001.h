//  GPL-2.0-only. Sealed K2 bridge policy, no shared memory layout changes.
#pragma once
#include <cstdint>
namespace kja_dismfix01 {
constexpr bool landed_saber(bool saber, bool rolled, unsigned result, int damage, int native_result) {
    return saber && rolled && result >= 1 && result <= 3 && damage > 0 && native_result > 0;
}
constexpr bool native_lethal(bool killed, int observed_hp) {
    return killed && observed_hp <= 0;
}
constexpr bool within_receipt(std::uint64_t now, std::uint64_t qpc, std::uint64_t frequency) {
    return frequency && now >= qpc && now - qpc <= frequency / 10;
}
}
