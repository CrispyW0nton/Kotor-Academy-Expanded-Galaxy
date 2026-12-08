#pragma once
#include <cmath>

namespace kja_chargen07b {
struct Vec {
    float x, y, z;
};
// Native quaternion storage is scalar first (00515620 / 00505020).
struct Quat {
    float w, x, y, z;
};
inline bool finite(Vec v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
inline Vec rotate(Quat q, Vec v) {
    return {
        (1 - 2 * (q.y * q.y + q.z * q.z)) * v.x + 2 * (q.x * q.y - q.w * q.z) * v.y + 2 * (q.x * q.z + q.w * q.y) * v.z,
        2 * (q.x * q.y + q.w * q.z) * v.x + (1 - 2 * (q.x * q.x + q.z * q.z)) * v.y + 2 * (q.y * q.z - q.w * q.x) * v.z,
        2 * (q.x * q.z - q.w * q.y) * v.x + 2 * (q.y * q.z + q.w * q.x) * v.y +
            (1 - 2 * (q.x * q.x + q.y * q.y)) * v.z};
}
inline Vec optical_forward(Quat q) {
    return rotate(q, {0, 0, -1});
}
// Resolve the camera's otherwise depth-ambiguous optical ray at the vertical plane through the original root, normal to
// the horizontal viewing direction. This recovers (0,0,1) from native MainCharGen height/yaw/pitch, and uses the actual
// cghead_light camera transform for head preview instead of guessing a head height or reusing the full-body camera's
// target.
inline bool camera_pivot(Vec camera, Quat q, Vec root, Vec& out) {
    if (!finite(camera) || !finite(root)) return false;
    const float n = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z;
    if (!std::isfinite(n) || n < 1e-8f) return false;
    const float inv = 1 / std::sqrt(n);
    q = {q.w * inv, q.x * inv, q.y * inv, q.z * inv};
    const Vec f = optical_forward(q);
    const float horizontal = f.x * f.x + f.y * f.y;
    if (!finite(f) || horizontal < 1e-4f) return false;
    const float t = ((root.x - camera.x) * f.x + (root.y - camera.y) * f.y) / horizontal;
    if (!std::isfinite(t) || t <= 0 || t > 20) return false;
    out = {camera.x + t * f.x, camera.y + t * f.y, camera.z + t * f.z};
    return finite(out);
}
// Absolute, baseline-relative compensation: the material point originally at pivot remains at pivot after rotating
// around world Z. Never integrate dx/dy.
inline Vec root_for_yaw(Vec original, Vec pivot, float degrees) {
    const float a = degrees * .01745329251994329577f, c = std::cos(a), s = std::sin(a);
    const float x = original.x - pivot.x, y = original.y - pivot.y;
    return {pivot.x + c * x - s * y, pivot.y + s * x + c * y, original.z};
}
}
