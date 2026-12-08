#pragma once
#include "fp_muzzle_core_FPMUZZLE01_v001.h"
namespace kja_fppose {
struct Pose {
    kja_fpmuzzle::V eye{};
    double w = 1, x = 0, y = 0, z = 0;
    double vfov = 75, near_m = .1, far_m = 10000;
    unsigned width = 0, height = 0;
};
inline kja_fpmuzzle::Matrix product(const kja_fpmuzzle::Matrix& a, const kja_fpmuzzle::Matrix& b) {
    kja_fpmuzzle::Matrix o{};
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r)
            for (int k = 0; k < 4; ++k) o.m[c * 4 + r] += a.m[k * 4 + r] * b.m[c * 4 + k];
    return o;
}
// Matches Camera::SetViewMatrix0x435f00 (inverse WXYZ rotation then negative translation) and gluPerspective in
// Camera::Render0x47f320. Perspective aspect is viewport width/height, NEVER Camera+0x20c.
inline bool camera(const Pose& p, kja_fpmuzzle::Camera& out) {
    using namespace kja_fpmuzzle;
    double norm = p.w * p.w + p.x * p.x + p.y * p.y + p.z * p.z;
    if (!finite(p.eye) || !std::isfinite(norm) || std::fabs(norm - 1) > 1e-4 || !p.width || !p.height ||
        !std::isfinite(p.vfov) || p.vfov <= 0 || p.vfov >= 179 || !std::isfinite(p.near_m) || !std::isfinite(p.far_m) ||
        p.near_m <= 0 || p.far_m <= p.near_m)
        return false;
    V right{1 - 2 * (p.y * p.y + p.z * p.z), 2 * (p.x * p.y + p.z * p.w), 2 * (p.x * p.z - p.y * p.w)};
    V up{2 * (p.x * p.y - p.z * p.w), 1 - 2 * (p.x * p.x + p.z * p.z), 2 * (p.y * p.z + p.x * p.w)};
    V back{2 * (p.x * p.z + p.y * p.w), 2 * (p.y * p.z - p.x * p.w), 1 - 2 * (p.x * p.x + p.y * p.y)};
    Matrix view{};
    view.m[0] = right.x;
    view.m[4] = right.y;
    view.m[8] = right.z;
    view.m[12] = -dot(right, p.eye);
    view.m[1] = up.x;
    view.m[5] = up.y;
    view.m[9] = up.z;
    view.m[13] = -dot(up, p.eye);
    view.m[2] = back.x;
    view.m[6] = back.y;
    view.m[10] = back.z;
    view.m[14] = -dot(back, p.eye);
    view.m[15] = 1;
    const double t = std::tan(p.vfov * 3.141592653589793 / 360.), aspect = double(p.width) / p.height;
    Matrix projection{};
    projection.m[0] = 1 / (t * aspect);
    projection.m[5] = 1 / t;
    projection.m[10] = -(p.far_m + p.near_m) / (p.far_m - p.near_m);
    projection.m[11] = -1;
    projection.m[14] = -2 * p.far_m * p.near_m / (p.far_m - p.near_m);
    out = {product(projection, view), p.eye, back * -1, p.near_m};
    return valid(out);
}
}
