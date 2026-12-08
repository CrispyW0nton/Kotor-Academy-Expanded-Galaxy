#pragma once
#include <cstdint>
#include <cmath>

namespace guard_runtime149 {
constexpr unsigned ModeKey = 0x100u;
constexpr unsigned ContactTag = 0x100u;
constexpr unsigned Timed = 0x10u;
constexpr unsigned Aimed = 0x1u;
constexpr unsigned GradeShift = 1;
constexpr uint8_t Verdict = 0x20u;

constexpr unsigned stamp(unsigned grade, bool timed, bool aimed) {
    return ContactTag | (grade << GradeShift) | (timed ? Timed : 0u) | (aimed ? Aimed : 0u);
}
constexpr unsigned grade(unsigned flags) {
    return (flags >> GradeShift) & 3u;
}
constexpr bool qualified(unsigned flags) {
    return (flags & ContactTag) && !(flags & ~0x117u) && grade(flags) <= 2;
}
// Planar facing is sampled in JA, before any resource debit or host receipt.
inline bool covers(float forward, float right) {
    return std::isfinite(forward) && std::isfinite(right) && forward > 0.001f &&
           std::abs(right) <= 3.73205f * forward; // 75 degrees either side
}
inline bool centered(float forward, float right) {
    return covers(forward, right) && std::abs(right) <= 0.46631f * forward; // 25 degrees
}
constexpr bool guarded_roll(int die, int threshold) {
    return die >= 1 && die <= 20 && die >= threshold;
}
constexpr unsigned saber_grade(int power) {
    return power <= 1 ? 0u : power == 2 ? 1u : 2u;
}
constexpr int melee_cost(unsigned grade) {
    return 12000 + 6000 * int(grade);
}
constexpr unsigned physical_key(unsigned key) {
    return (key & ModeKey) ? key & 0xffu : 0u;
}

constexpr bool can_guard(unsigned native_result, bool red, bool helpless, bool saber) {
    return saber && !red && !helpless && (native_result == 1 || native_result == 2);
}
}
