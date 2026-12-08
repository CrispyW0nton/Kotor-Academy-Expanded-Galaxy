#pragma once
#include <cstdint>

// switches owns bits 0..6. Leave bit 7 and bits 25..31 untouched.
namespace kja_kungfu01 {
constexpr uint16_t feats[] = {245, 246, 207, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 265};
constexpr uint32_t kicks = 1u << 0, grapples = 1u << 1;
constexpr uint32_t firstAdvanced = (1u << 5) | (0x1fu << 9) | (1u << 14);
constexpr uint32_t featMask = (1u << 15) - 1, present = 1u << 23, all = 1u << 24;
constexpr uint32_t wireMask = (featMask << 8) | present | all;
static_assert((wireMask & 127u) == 0, "Keep MDMOVE feature bits");
constexpr uint32_t pack(uint32_t owns, bool unbounded) {
    return ((owns & featMask) << 8) | present | (unbounded ? all : 0);
}
constexpr uint32_t unpack(uint32_t bits) {
    return (bits >> 8) & featMask;
}
constexpr int tier(uint32_t owned) {
    if (owned & (grapples | firstAdvanced)) return 2;
    return (owned & featMask) ? 1 : 0;
}
constexpr bool allMode(uint32_t bits, int overrideMode) {
    return overrideMode > 0 || (overrideMode == 0 && (bits & all));
}
constexpr bool bareHands(uint32_t rightId, uint32_t leftId, uint32_t rightClass, uint32_t leftClass, uint32_t emptyId) {
    return rightId == emptyId && leftId == emptyId && rightClass == 0 && leftClass == 0;
}
constexpr bool bareInput(bool enabled, bool action, bool empty, bool drawn, bool fighting) {
    return enabled && action && empty && (drawn || fighting);
}
constexpr int gate(uint32_t bits, bool current, int overrideMode) {
    if (!current || !(bits & present)) return -1;
    return overrideMode < 0 ? -1 : tier(unpack(bits));
}
constexpr const char* grappleName(int direction) {
    return direction > 0 ? "grapple_pummel" : direction < 0 ? "grapple_throw" : "grapple_headlock";
}
constexpr int punchRecovery(int stockMs, uint32_t owns) {
    const uint32_t specialization = owns & ~(kicks | grapples);
    if (!specialization) return stockMs;
    const int target = tier(specialization) == 2 ? 400 : 550;
    return stockMs > target ? target : stockMs;
}
}
