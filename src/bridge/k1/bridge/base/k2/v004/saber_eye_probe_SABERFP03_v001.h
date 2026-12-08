#pragma once
// Read-only measurement: where JA's exported first-person eye sits against the drawn body's own head hook, in the
// view-yaw frame. It never moves the camera, a bone or anything else. Why: the saber first-person eye now rides on JA's
// cervical joint. The two differ by the bodies' proportions. One log line (first_person_fov_native_FPV09_v001.inl,
// "SABERFP03 eye_vs_hook") gives the real offset, for tuning kja_fp_eye_neck_up_cm / first_person_blade_eye_neck_cm.
// With a perfect match at level pitch: fwd = forward_cm, up = neck_cm + up_cm, left = 0.
#include "pose_core_v004.h"
#include <algorithm>
#include <cmath>
namespace kja_saberfp03 {
struct Probe {
    bool want = false;
    uint32_t samples = 0;
    float fwd = 0, left = 0, up = 0, pitch = 0, fwd_lo = 0, fwd_hi = 0, up_lo = 0,
          up_hi = 0; // metres, degrees; last sample and the range since clear
    void clear() { samples = 0; }
    // hook = the head hook's world position (K2 metres); j = the JA view block paired with that pose.
    void sample(const kja_pose::V& hook, const kja_ja_block& j) {
        const double dx = double(j.cam_pos_k2.x) - hook.x, dy = double(j.cam_pos_k2.y) - hook.y,
                     dz = double(j.cam_pos_k2.z) - hook.z;
        const double c = std::cos(double(j.view_yaw_k2)), s = std::sin(double(j.view_yaw_k2));
        const float f = float(dx * c + dy * s), l = float(-dx * s + dy * c), u = float(dz);
        if (!std::isfinite(f) || !std::isfinite(l) || !std::isfinite(u)) return;
        fwd = f;
        left = l;
        up = u;
        pitch = j.view_pitch_deg;
        if (!samples) {
            fwd_lo = fwd_hi = f;
            up_lo = up_hi = u;
        } else {
            fwd_lo = std::min(fwd_lo, f);
            fwd_hi = std::max(fwd_hi, f);
            up_lo = std::min(up_lo, u);
            up_hi = std::max(up_hi, u);
        }
        ++samples;
    }
};
inline Probe probe{};
}
