// Pure presentation/selection math, shared by the syntax assertions.
#pragma once
#include <cmath>
namespace kja_sabervfx04 {
constexpr double clamp01(double x) {
    return x < 0 ? 0 : x > 1 ? 1 : x;
}
constexpr double ribbon_ms = 80.;
constexpr unsigned ribbon_samples = 12;
constexpr double tail_width(double t) {
    return .055 * clamp01(t);
}
constexpr double end_alpha(double t) {
    return 4 * clamp01(t) * (1 - clamp01(t));
}
constexpr double edge_alpha(double across) {
    return across <= -1 || across >= 1 ? 0 : 1 - (across < 0 ? -across : across);
}
constexpr bool short_segment(double distance, double blade) {
    return blade > 0 && distance > 0 && distance <= blade * .45;
}
// 120 degree full view cone, centred at the PLAYER, independent of camera setback.
constexpr bool facing(double forward_dot, double horizontal_distance) {
    return horizontal_distance < .001 || forward_dot >= .5 * horizontal_distance;
}
constexpr double surface_gap2(double horizontal, double ra, double rb, double za, double ha, double zb, double hb) {
    const double side = horizontal > ra + rb ? horizontal - ra - rb : 0;
    const double vertical = za > zb + hb ? za - zb - hb : zb > za + ha ? zb - za - ha : 0;
    return side * side + vertical * vertical;
}
inline double surface_gap(double horizontal, double ra, double rb, double za, double ha, double zb, double hb) {
    return std::sqrt(surface_gap2(horizontal, ra, rb, za, ha, zb, hb));
}
constexpr double glow_ms = 2500, smoke_ms = 4000;
}
