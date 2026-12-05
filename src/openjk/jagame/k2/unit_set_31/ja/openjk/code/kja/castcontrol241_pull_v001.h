#pragma once

#include <algorithm>
#include <cmath>

namespace castcontrol241 {
constexpr float stop_distance_m = 2.f;
constexpr float speed_m_s = 14.f;
constexpr int max_step_ms = 50;
constexpr int timeout_ms = 1100; // The native script can knock down at 1200 ms.

struct Point { float x, y, z; };
struct Step {
    float gap_m = 0;
    Point delta{};
    enum Status { invalid, arrived, wait, move } status = invalid;
};

inline Step pull_step(Point target, Point caster, float units, bool airborne, int dt_ms) {
    if (!std::isfinite(units) || units <= 0.f ||
        !std::isfinite(target.z) || !std::isfinite(caster.z)) return {};
    const Point d{caster.x - target.x, caster.y - target.y, airborne ? caster.z - target.z : 0.f};
    const float gap = std::hypot(std::hypot(d.x, d.y), d.z) / units;
    if (!std::isfinite(gap)) return {};
    if (gap <= stop_distance_m) return {gap, {}, Step::arrived};
    if (dt_ms <= 0) return {gap, {}, Step::wait};
    const float travel = (std::min)(gap - stop_distance_m, speed_m_s * .001f * (std::min)(dt_ms, max_step_ms));
    const float scale = travel / gap;
    return {gap, {d.x * scale, d.y * scale, d.z * scale}, Step::move};
}
}
