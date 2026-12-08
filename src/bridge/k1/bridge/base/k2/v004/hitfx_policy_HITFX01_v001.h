#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace kja_hitfx {
inline bool accepted(int dispatch, unsigned result, int damage, uint32_t target, uint32_t player) {
    return dispatch == 1 && result >= 1 && result <= 3 && damage > 0 && player && target == player;
}
enum Material { Blood, Dust, Sparks };
inline Material material(bool armour, bool rigid, bool bite) {
    return rigid ? Sparks : armour && !bite ? Dust : Blood;
}
inline float strength(int damage, float height, float radius, bool large) {
    if (damage <= 0 || !std::isfinite(height) || !std::isfinite(radius)) return 0;
    const float size = std::clamp(std::max(height * .5f, radius), .75f, 1.6f);
    return std::clamp((.25f + std::min(damage, 60) / 60.f) * size * (large ? 1.2f : 1.f), .15f, 1.6f);
}
inline float decay(uint64_t born, uint64_t now, unsigned duration) {
    return born && now >= born && now - born < duration ? 1.f - float(now - born) / duration : 0.f;
}
inline float kick(float power) {
    return std::clamp(.15f + power * .6f, 0.f, 1.1f);
}
inline float gain(float power) {
    return std::clamp(.65f + power * .45f, .65f, 1.35f);
}
}
