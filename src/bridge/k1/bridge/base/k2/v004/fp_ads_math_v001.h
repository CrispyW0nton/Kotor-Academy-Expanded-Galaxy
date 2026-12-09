#pragma once
#include "pose_core_v004.h"

namespace kja_fpads57 {
using namespace kja_pose;

enum class Sight : unsigned { none, iron, holo, scope };
struct Optic {
    Sight sight{};
    V eye{}, forward{}, up{}, reticle{};
};

inline double weight(double value) {
    return std::isfinite(value) ? std::clamp(value, 0.0, 1.0) : 0.0;
}

inline bool valid(const Optic& optic) {
    if (optic.sight == Sight::none || !finite(optic.eye) || !finite(optic.reticle) || !finite(optic.forward) ||
        !finite(optic.up) || length(optic.eye) > 1.0 || std::abs(length(optic.forward) - 1) > .01 ||
        std::abs(length(optic.up) - 1) > .01 || std::abs(dot(optic.forward, optic.up)) > .01)
        return false;
    const V ray = optic.reticle - optic.eye;
    const double relief = dot(ray, optic.forward);
    return relief >= .065 && relief <= .40 && length(ray - optic.forward * relief) <= .008;
}

inline bool hand_target(const Optic& optic, V eye, V forward, V up, const T& ready, double amount, double near_m,
                        T& result) {
    if (!valid(optic) || !finite(eye) || !finite(forward) || !finite(up) || !finite(ready.p) ||
        !(near_m > 0 && near_m <= .10))
        return false;
    T aimed;
    if (!frame_to_frame(optic.forward, optic.up, forward, up, aimed)) return false;
    aimed.p = eye - rotate(aimed, optic.eye);
    const double w = weight(amount);
    result = w == 1 ? aimed : blend_rotation(ready, aimed, w);
    if (w < 1) result.p = ready.p + (aimed.p - ready.p) * w;
    // Admission tests the illuminated plane, not the receiver, body or walls.
    const V reticle = result.p + rotate(result, optic.reticle);
    return dot(reticle - eye, forward) > near_m + .015;
}

inline double lens(double base_v, Sight sight, double amount, bool audition) {
    if (!audition || !std::isfinite(base_v) || base_v <= 0 || sight == Sight::none) return base_v;
    const double scale = sight == Sight::scope ? .60 : sight == Sight::holo ? .75 : .80;
    return base_v * (1 - weight(amount) * (1 - scale));
}

inline bool on_screen(V point, V eye, V forward, V left, V up, double vfov, double aspect, double near_m) {
    if (!(vfov > 0 && vfov < 170 && aspect > 0)) return false;
    const V delta = point - eye;
    const double depth = dot(delta, forward);
    const double half_height = depth * std::tan(vfov * pi / 360);
    return depth > near_m + .015 && std::abs(dot(delta, left)) <= half_height * aspect &&
           std::abs(dot(delta, up)) <= half_height;
}
}
