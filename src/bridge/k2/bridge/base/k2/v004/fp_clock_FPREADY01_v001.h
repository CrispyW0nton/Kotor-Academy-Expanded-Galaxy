#pragma once
#include <algorithm>
#include <cmath>
namespace kja_fpready01 {
// Canonical switch: [kja] first_person_viewmodel_hitch_safe_clock = 1 in patch_config.toml. No global simulation clock
// is changed.
inline bool hitch_safe_clock = true;
inline bool delta(float raw, float& out) {
    if (!std::isfinite(raw) || raw < 0 || raw > 5.f) return false;
    // 0.1f promoted to double is 0.10000000149011612. All downstream double-second consumers must see <=0.1, including a
    // capped hitch. The adjacent lower float changes the 100ms cap by <8 nanoseconds.
    const float cap = hitch_safe_clock ? std::nextafter(.1f, 0.f) : .1f;
    out = std::min(raw, cap);
    return true;
}
}
