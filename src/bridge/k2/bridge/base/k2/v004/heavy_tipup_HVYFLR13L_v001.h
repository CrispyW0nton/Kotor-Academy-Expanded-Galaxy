#pragma once
#include <cmath>
#include <cstring>
namespace kja_hvy13l {
inline bool fp_name(const char* n) {
    return n && (!std::strcmp(n, "fp_hvy13l") || !std::strcmp(n, "fp_hvy13l_w"));
}
inline bool tp_name(const char* n) {
    return n && (!std::strcmp(n, "tp_hvy13l") || !std::strcmp(n, "tp_hvy13l_w") || !std::strcmp(n, "tp_hvy13l_upper") ||
                 !std::strcmp(n, "tp_hvy13l_upper_w"));
}
// Two turns while elevated, C1 angular speed; final rotation is identity.
inline double barrel_angle(double t) {
    if (!std::isfinite(t)) return 0.;
    double x = t - .85;
    x = x < 0 ? 0 : x > .8 ? .8 : x;
    constexpr double ramp = .2, vmax = 12.566370614359172 / .6;
    if (x < ramp) {
        const double u = x / ramp;
        return vmax * ramp * (u * u * u - .5 * u * u * u * u);
    }
    if (x <= .6) return vmax * (x - ramp / 2);
    const double u = (x - .6) / ramp;
    return vmax * (.5 + ramp * (u - u * u * u + .5 * u * u * u * u));
}
}
