#pragma once
#include <algorithm>
#include <cmath>

// PORTCUST_p only. World metres, camera-local -Z forward, scalar-first quaternions.
namespace kja_cccam02 {
struct V3 {
    float x, y, z;
};
struct Q4 {
    float w, x, y, z;
};
struct Rect {
    int x, y, w, h;
};
struct Window {
    float cx, cy, wf, hf;
};
struct Box {
    V3 lo, hi;
};
struct Extent {
    float radius = 0, low = 0, high = 0;
}; // relative to the selected target
constexpr float native_fov = 22.7258f, deg = .01745329251994329577f;
inline V3 add(V3 a, V3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V3 sub(V3 a, V3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V3 mul(V3 a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float dot(V3 a, V3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline bool finite(V3 a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
inline bool normalize(Q4& q) {
    const float n = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z;
    if (!std::isfinite(n) || n < .25f || n > 4.f) return false;
    const float s = 1 / std::sqrt(n);
    q = {q.w * s, q.x * s, q.y * s, q.z * s};
    return true;
}
inline V3 rotate(Q4 q, V3 v) {
    return {
        (1 - 2 * (q.y * q.y + q.z * q.z)) * v.x + 2 * (q.x * q.y - q.w * q.z) * v.y + 2 * (q.x * q.z + q.w * q.y) * v.z,
        2 * (q.x * q.y + q.w * q.z) * v.x + (1 - 2 * (q.x * q.x + q.z * q.z)) * v.y + 2 * (q.y * q.z - q.w * q.x) * v.z,
        2 * (q.x * q.z - q.w * q.y) * v.x + 2 * (q.y * q.z + q.w * q.x) * v.y +
            (1 - 2 * (q.x * q.x + q.y * q.y)) * v.z};
}
inline bool window(Rect view, Rect top, Rect bottom, Window& w) {
    if (view.w <= 0 || view.h <= 0 || top.w <= 0 || top.h <= 0 || bottom.w <= 0 || bottom.h <= 0) return false;
    const auto left = (std::max)({view.x, top.x, bottom.x});
    const auto right = (std::min)({view.x + view.w, top.x + top.w, bottom.x + bottom.w});
    const auto upper = (std::max)(view.y, top.y + top.h), lower = (std::min)(view.y + view.h, bottom.y);
    if (right - left < .2f * view.w || lower - upper < .3f * view.h) return false;
    w = {float(left + right - 2 * view.x) / view.w - 1, 1 - float(upper + lower - 2 * view.y) / view.h,
         float(right - left) / view.w, float(lower - upper) / view.h};
    return true;
}
inline bool valid(Box b) {
    const V3 size = sub(b.hi, b.lo);
    return finite(b.lo) && finite(b.hi) && size.x > 0 && size.y > 0 && size.z > 0 && size.x < 8 && size.y < 8 &&
           size.z < 8;
}
inline V3 corner(Box b, unsigned i) {
    return {i & 1 ? b.hi.x : b.lo.x, i & 2 ? b.hi.y : b.lo.y, i & 4 ? b.hi.z : b.lo.z};
}
inline float support(Extent e, V3 plane) {
    return e.radius * std::hypot(plane.x, plane.y) + (std::max)(e.low * plane.z, e.high * plane.z);
}
struct Shot {
    V3 camera;
    float distance;
};
inline void enclose(Box& box, V3 p) {
    box.lo = {(std::min)(p.x, box.lo.x), (std::min)(p.y, box.lo.y), (std::min)(p.z, box.lo.z)};
    box.hi = {(std::max)(p.x, box.hi.x), (std::max)(p.y, box.hi.y), (std::max)(p.z, box.hi.z)};
}
// Current world-space corners of render-enabled body/head/hair meshes. For unusually complex models, coalesce
// additional corners into one enclosing box.
struct Outline {
    static constexpr unsigned capacity = 2048;
    V3 points[capacity + 8];
    unsigned count = 0;
    bool overflowed = false;
    Box bounds{{1e5f, 1e5f, 1e5f}, {-1e5f, -1e5f, -1e5f}}, overflow = bounds;
    void add_point(V3 p) {
        enclose(bounds, p);
        if (count < capacity)
            points[count++] = p;
        else {
            enclose(overflow, p);
            overflowed = true;
        }
    }
    void finish() {
        if (overflowed)
            for (unsigned i = 0; i < 8; ++i) points[count++] = corner(overflow, i);
    }
    Extent extent(V3 target) const {
        Extent e{};
        for (unsigned i = 0; i < count; ++i) {
            const V3 d = sub(points[i], target);
            e.radius = (std::max)(e.radius, std::hypot(d.x, d.y));
            e.low = (std::min)(e.low, d.z);
            e.high = (std::max)(e.high, d.z);
        }
        return e;
    }
};
struct ScreenPoint {
    float residual[2], inverse_depth;
};
// Shift in the camera plane, preserving every point's depth. At the root the two extremal projected edges are
// equidistant from the actual aperture midpoint.
inline float centre_shift(const ScreenPoint* points, unsigned count, unsigned axis) {
    float lower = points[0].residual[axis], upper = lower;
    for (unsigned i = 1; i < count; ++i) {
        lower = (std::min)(lower, points[i].residual[axis]);
        upper = (std::max)(upper, points[i].residual[axis]);
    }
    float shift = (lower + upper) * .5f;
    for (unsigned pass = 0; pass < 18; ++pass) {
        float min_value = 1e6f, max_value = -1e6f, near_slope = 0, far_slope = 0;
        for (unsigned i = 0; i < count; ++i) {
            const auto& p = points[i];
            const float value = (p.residual[axis] - shift) * p.inverse_depth;
            if (value < min_value) {
                min_value = value;
                near_slope = p.inverse_depth;
            }
            if (value > max_value) {
                max_value = value;
                far_slope = p.inverse_depth;
            }
        }
        const float sum = min_value + max_value;
        if (std::fabs(sum) < 1e-7f) break;
        if (sum > 0)
            lower = shift;
        else
            upper = shift;
        const float next = shift + sum / (near_slope + far_slope);
        shift = next > lower && next < upper ? next : (lower + upper) * .5f;
    }
    return shift;
}
inline bool centre_outline(Shot& shot, const Outline& outline, Q4 q, const Window& w, float aspect, float lens) {
    if (!outline.count || !normalize(q)) return false;
    const V3 right = rotate(q, {1, 0, 0}), up = rotate(q, {0, 1, 0}), fwd = rotate(q, {0, 0, -1});
    const float sy = std::tan(lens * .5f * deg);
    ScreenPoint samples[Outline::capacity + 8];
    for (unsigned i = 0; i < outline.count; ++i) {
        const auto d = sub(outline.points[i], shot.camera);
        const float z = dot(d, fwd);
        if (!std::isfinite(z) || z < .05f) return false;
        samples[i] = {{dot(d, right) - w.cx * sy * aspect * z, dot(d, up) - w.cy * sy * z}, 1.f / z};
    }
    shot.camera = add(shot.camera, add(mul(right, centre_shift(samples, outline.count, 0)),
                                       mul(up, centre_shift(samples, outline.count, 1))));
    return finite(shot.camera);
}
// Each of the four perspective window planes must clear the swept cylinder at every yaw. Keep the native head depth
// when it fits. Move the camera along the window-centre ray.
inline bool frame(V3 target, Q4 q, const Window& w, float aspect, float fov, Extent e, float min_depth, Shot& shot) {
    if (!finite(target) || !normalize(q) || !std::isfinite(aspect) || aspect < .2f || aspect > 8 ||
        !std::isfinite(fov) || fov < 5 || fov > 120 || !std::isfinite(min_depth) || !std::isfinite(e.radius) ||
        !std::isfinite(e.low) || !std::isfinite(e.high) || e.high <= e.low || e.radius <= 0 || w.wf <= 0 || w.hf <= 0)
        return false;
    const V3 right = rotate(q, {1, 0, 0}), up = rotate(q, {0, 1, 0}), forward = rotate(q, {0, 0, -1});
    const float sy = std::tan(fov * .5f * deg), sx = sy * aspect;
    const float mx = w.cx * sx, my = w.cy * sy, wx = .94f * w.wf * sx, wy = .94f * w.hf * sy;
    float depth = (std::max)(min_depth, .05f + support(e, mul(forward, -1)));
    for (float sign : {-1.f, 1.f}) {
        depth = (std::max)(depth, support(e, sub(mul(right, sign), mul(forward, wx + sign * mx))) / wx);
        depth = (std::max)(depth, support(e, sub(mul(up, sign), mul(forward, wy + sign * my))) / wy);
    }
    const V3 ray = add(forward, add(mul(right, mx), mul(up, my)));
    shot = {sub(target, mul(ray, depth)), depth};
    return finite(shot.camera) && depth >= .1f && depth <= 30.f;
}
} // namespace kja_cccam02
