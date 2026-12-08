#pragma once
#include "pose_core_v004.h"

namespace kja_hunteraim {
using namespace kja_pose;
constexpr double rad = pi / 180.0;
constexpr V bore{0, 1, 0};
struct Chain {
    int joints[4]{-1, -1, -1, -1};
    int hook = -1;
};

inline bool descendant(const Map& map, int node, int ancestor) {
    for (int depth = 0; node >= 0 && depth < map.count; ++depth) {
        if (node == ancestor) return true;
        node = map.entries[node].parent;
    }
    return false;
}
inline bool transforms(const Map& map, const T* local, T* global) {
    if (map.count <= 0 || map.count > max_nodes) return false;
    for (int i = 0; i < map.count; ++i) {
        const int p = map.entries[i].parent;
        if (p < -1 || p >= i || !finite(local[i].p)) return false;
        global[i] = p < 0 ? local[i] : mul(global[p], local[i]);
    }
    return true;
}
inline double angular_error(V axis, V to) {
    if (!finite(axis) || !finite(to) || length(axis) < 1e-6 || length(to) < 1e-5) return 180.;
    return std::acos(std::clamp(dot(unit(axis), unit(to)), -1., 1.)) / rad;
}
inline T swing(V from, V to, double maxAngle) {
    const double angle = angular_error(from, to);
    const V turn = cross(unit(from), unit(to));
    if (angle <= 1e-5 || length(turn) < 1e-7) return {};
    return axis_angle(turn, std::min(angle, maxAngle) * rad);
}
inline void turn_joint(const Map& map, T* local, const T* global, int joint, const T& worldDelta) {
    const int parent = map.entries[joint].parent;
    const T basis = parent < 0 ? T{} : global[parent];
    const V offset = local[joint].p;
    local[joint] = mul(mul(mul(inverse(basis), worldDelta), basis), local[joint]);
    local[joint].p = offset;
}
inline T barrel_at(const T* global, const Chain& arm, const T& handToMuzzle) {
    return mul(global[arm.hook], handToMuzzle);
}

inline bool solve_arm(const Map& map, T* local, T* global, const Chain& arm, const T& handToMuzzle, V target) {
    if (arm.hook < 0 || arm.hook >= map.count) return false;
    int child = arm.hook;
    for (int k = 3; k >= 0; --k) {
        const int joint = arm.joints[k];
        if (joint < 0 || joint >= child || !descendant(map, child, joint)) return false;
        child = joint;
    }
    const T first = barrel_at(global, arm, handToMuzzle);
    if (angular_error(rotate(first, bore), target - first.p) > 125.) return false;
    constexpr double limits[]{14., 39., 29., 21.};
    constexpr double shares[]{.24, .57, .80, 1.};
    for (int k = 0; k < 4; ++k) {
        const T gun = barrel_at(global, arm, handToMuzzle);
        const V forward = rotate(gun, bore), toward = target - gun.p;
        const double angle = angular_error(forward, toward);
        turn_joint(map, local, global, arm.joints[k], swing(forward, toward, std::min(limits[k], angle * shares[k])));
        if (!transforms(map, local, global)) return false;
    }
    return true;
}

inline double phase_weight(unsigned stage, float phase) {
    if (!std::isfinite(phase)) return 0.;
    const double t = std::clamp(double(phase), 0., 1.);
    const double x = stage == 1                                                           ? .65 * t
                     : stage == 2 || stage == 3 || stage == 5 || stage == 6 || stage == 7 ? 1.
                     : stage == 4                                                         ? 1. - t
                                                                                          : 0.;
    return x * x * (3. - 2. * x);
}
inline double step_delta(double previous, double desired, double seconds) {
    return previous + std::clamp(desired - previous, -seconds * 7., seconds * 9.);
}
}
