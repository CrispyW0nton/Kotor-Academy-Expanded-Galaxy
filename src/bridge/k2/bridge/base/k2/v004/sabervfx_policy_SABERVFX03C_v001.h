#pragma once
#include <cstdint>
namespace kja_sabervfx03c {
// Mirrored from the inspected wp_saber.h enum and PM_SaberInAttack in bg_panimate.cpp:1309. 36..46 are kicks; 61 is
// hilt bash. No animation guess.
constexpr bool blade_attack(int move) {
    return (move >= 4 && move <= 35) || (move >= 47 && move <= 60);
}
constexpr double clamp01(double x) {
    return x < 0 ? 0 : x > 1 ? 1 : x;
}
constexpr double flight_fraction(double age, double out_ms, double back_ms) {
    return out_ms <= 0 || back_ms <= 0 ? 0
           : age <= out_ms             ? clamp01(age / out_ms)
                                       : 1 - clamp01((age - out_ms) / back_ms);
}
constexpr bool flight_live(double age, double out_ms, double back_ms) {
    return age >= 0 && out_ms > 0 && back_ms > 0 && age < out_ms + back_ms;
}
}
