// CAM01 pure camera math. No ABI changes, engine calls or persistent object pointers.
#pragma once
#include <cmath>
#include <algorithm>
namespace kja_cam {
struct V {
    float x, y, z;
};
inline V add(V a, V b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V sub(V a, V b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V mul(V a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float length(V a) {
    return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
}
inline bool finite(V a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
struct Box {
    V lo, hi;
};
// Swept cube vs an AABB (Minkowski sum). A solid start is explicitly distinguished from a clear ray; it must never be
// accepted merely because fraction == 1.
inline float sweep(V a, V b, Box box, float radius, bool& solid) {
    float lo[3] = {box.lo.x - radius, box.lo.y - radius, box.lo.z - radius};
    float hi[3] = {box.hi.x + radius, box.hi.y + radius, box.hi.z + radius};
    float p[3] = {a.x, a.y, a.z}, q[3] = {b.x, b.y, b.z};
    solid = true;
    for (int i = 0; i < 3; ++i) solid = solid && p[i] >= lo[i] && p[i] <= hi[i];
    if (solid) return 0;
    float enter = 0, leave = 1;
    for (int i = 0; i < 3; ++i) {
        const float d = q[i] - p[i];
        if (std::fabs(d) < 1e-7f) {
            if (p[i] < lo[i] || p[i] > hi[i]) return 1;
            continue;
        }
        float x = (lo[i] - p[i]) / d, y = (hi[i] - p[i]) / d;
        if (x > y) std::swap(x, y);
        enter = std::max(enter, x);
        leave = std::min(leave, y);
        if (enter > leave) return 1;
    }
    return enter;
}
// Damp recovery only. A newly blocking wall must clamp this frame; smoothing through a wall to avoid a pop violates the
// collision constraint.
struct Boom {
    float distance = 0;
    bool valid = false;
    void reset() {
        valid = false;
        distance = 0;
    }
    float step(float safe, float dt, bool discontinuity) {
        if (discontinuity || !valid || safe < distance)
            distance = safe;
        else
            distance += (safe - distance) * (1 - std::exp(-8.f * std::max(0.f, std::min(dt, .1f))));
        valid = true;
        return distance;
    }
};
inline bool owns(bool active, bool action, bool ja_owner, bool scripted) {
    return active && action && ja_owner && !scripted;
}
inline float vertical_fov(float horizontal, float aspect) {
    if (!std::isfinite(horizontal) || horizontal <= 1 || horizontal >= 179 || !std::isfinite(aspect) || aspect <= 0)
        return 0;
    constexpr float pi = 3.14159265358979323846f;
    return 2 * std::atan(std::tan(horizontal * pi / 360) / aspect) * 180 / pi;
}
}
