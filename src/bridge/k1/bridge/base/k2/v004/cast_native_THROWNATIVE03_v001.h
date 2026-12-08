#pragma once
#include <cstdint>
// Shared native object-target submission for THROWNATIVE and INPUT02b. Caller owns game-thread pinning, SEH,
// current-pointer resolution, acquisition, affordability, target/range and busy checks. No pointer is retained here.
// 0065D565..0065D5CE: 18 stack words, ret 48h. Final 0 queues round action 9.
// 006D9500 case 9 forwards its saved fields with final 1 to build action 0x0f.
// Both routes retain 005B96F0's cost, script, VFX and damage authority.
namespace kja_cast_native {
#ifndef KJA_CAST_NATIVE_TEST_BIAS
#define KJA_CAST_NATIVE_TEST_BIAS 0
#endif
constexpr uintptr_t address(uintptr_t value) {
    return value + KJA_CAST_NATIVE_TEST_BIAS;
}
// self_actions appends the normal native cast to an inspected-empty queue. Native AddCastSpellActions then skips its
// redundant self LOS action.
enum class Route : uint32_t { round_queue = 0, cast_actions = 1, self_actions = 2 };
using Add = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, float, float, float, uint32_t,
                             uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
inline int add(uintptr_t creature, uint32_t spell, int cls, uint32_t target, Route route = Route::round_queue) {
    // Explicit self route is never usable for a different target.
    if (route == Route::self_actions && target != *reinterpret_cast<const uint32_t*>(creature + 4)) return 0;
    if (*reinterpret_cast<const int*>(creature + 0x520) != 1)
        reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(address(0x563c90))(creature, 1);
    // Native object-target defaults. No instant cast, cheat or synthetic context.
    return reinterpret_cast<Add>(address(0x565310))(creature, spell, uint32_t(cls), 0, 0, 0, 0.f, 0.f, 0.f, target, 1,
                                                    0, route == Route::self_actions ? 0u : 1u, 0, 0, 0, 0xffffffffu,
                                                    0xffu, route == Route::round_queue ? 0u : 1u);
}
}
