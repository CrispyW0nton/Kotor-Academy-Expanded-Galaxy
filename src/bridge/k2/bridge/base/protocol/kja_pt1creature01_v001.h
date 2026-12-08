#pragma once
// Metres, simulation time; presentation/navigation only. No combat authority.
#include <algorithm>
#include <cmath>
namespace kja_pt1cr {
constexpr float StoppedMps = .03f;
// Swept allied-body clearance. Existing overlap may escape monotonically, never cross the centre.
inline bool party_clear(float ax, float ay, float bx, float by, float px, float py, float radius) {
    const float fx = ax - px, fy = ay - py, dx = bx - ax, dy = by - ay, rr = radius * radius;
    const float start = fx * fx + fy * fy, length = dx * dx + dy * dy;
    if (!std::isfinite(start) || !std::isfinite(length) || !std::isfinite(rr) || radius <= 0) return false;
    if (start < rr) return fx * dx + fy * dy >= 0;
    const float t = length > 0 ? std::max(0.f, std::min(1.f, -(fx * dx + fy * dy) / length)) : 0;
    const float x = fx + t * dx, y = fy + t * dy;
    return x * x + y * y >= rr;
}
struct FollowBand {
    float stop, resume, run;
};
inline FollowBand follow_band(float radius, float leader_radius) {
    const float stop = std::max(6.f, std::min(8.f, 4.f + radius + leader_radius));
    return {stop, stop + 1.f, std::max(15.f, stop + 7.f)};
}
// The centre is the root support; surrounding WALK surfaces qualify a coherent footprint. A rigid upright mesh cannot
// plant both feet on a discontinuity. Probe must reject missing/solid/steep/other-storey floors. A failed sample never
// fabricates height.
template <class Probe>
inline bool footprint(float x, float y, float z, float radius, Probe probe, float& support, float& spread) {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(radius) || radius <= 0)
        return false;
    float centre = 0;
    if (!probe(x, y, z, centre) || !std::isfinite(centre) || std::fabs(centre - z) > .5f) return false;
    float lo = centre, hi = centre;
    const float d = radius * .65f;
    for (int i = 0; i < 8; ++i) {
        const float angle = float(i) * .7853981633974483f;
        float h = 0;
        if (!probe(x + std::cos(angle) * d, y + std::sin(angle) * d, centre, h) || !std::isfinite(h) ||
            std::fabs(h - centre) > d * .8f + .5f)
            return false;
        lo = std::min(lo, h);
        hi = std::max(hi, h);
    }
    support = centre;
    spread = hi - lo;
    return true;
}
}
