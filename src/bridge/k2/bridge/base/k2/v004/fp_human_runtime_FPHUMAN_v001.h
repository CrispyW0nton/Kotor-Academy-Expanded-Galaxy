#pragma once
#include "pose_core_v004.h"
#include "fp_human_support_FPHUMAN_v002.h"
#include "fp_human_grip_baseline_FPHUMAN_v001.h"

namespace kja_fphuman {
// Pure presentation transform. Caller retains all existing owner, exact-body, equipment, current-frame and
// measured-hook gates. No gameplay/muzzle writes.
inline bool apply(kja_pose::ArmOverride& o, const BodyRow* row, int model, const kja_fpgrip::Row* primary,
                  const kja_fpgrip::Row* support, kja_pose::V down) {
    if (!enabled || !row || model < 0 || model >= 3 || !generic(primary) || !generic(support) || !baseline(primary) ||
        !baseline(support) || (primary && (primary->has_hook || primary->has_shift)) || !o.use[0] || !o.use[1] ||
        !o.rotate[1] || !(o.weight > 0) || !kja_pose::finite(down) || !kja_pose::finite(o.aim[1]) ||
        !kja_pose::finite(o.aim_up[1]))
        return false;
    // One rigid translation after solve avoids recomputing convergence/aim. Primary fingers/hook, orientation and
    // weapon-relative contact stay exact.
    for (int s = 0; s < 2; ++s) {
        o.root[s] = o.root[s] + down;
        o.hand[s] = o.hand[s] + down;
        o.hint[s] = o.hint[s] + down;
    }
    const auto aim = o.aim[1], up = o.aim_up[1], side = kja_pose::cross(aim, up);
    const double* p = row->support[model];
    o.hand[0] = o.hand[1] + side * p[0] + aim * p[1] + up * p[2];
    // Nominal reach audit: these three shorter rigs miss _002/_003 by 8.0-8.8 mm beyond the existing shoulder-shift
    // bound. Move their support shoulder/pole 15 mm toward the contact; retain the original IK limits.
    if (model > 0 && (kja_fpgrip::ieq(row->body, "pfbcs") || kja_fpgrip::ieq(row->body, "pfbmm") ||
                      kja_fpgrip::ieq(row->body, "pmbmm"))) {
        const auto nudge = kja_pose::unit(o.hand[0] - o.root[0]) * .015;
        o.root[0] = o.root[0] + nudge;
        o.hint[0] = o.hint[0] + nudge;
    }
    o.rotate[0] = true;
    o.fitted_support = true;
    o.barrel[0] = {row->axes[0], row->axes[1], row->axes[2]};
    o.up[0] = {row->axes[3], row->axes[4], row->axes[5]};
    o.aim[0] = aim;
    o.aim_up[0] = up;
    // Replace only the generic support-hand locals. Bind-specific translations and all ten finger joints were extracted
    // from this exact native body.
    auto& a = o.authored[0];
    a = kja_pose::ArmAuthored{};
    a.valid = true;
    strncpy_s(a.body, row->body, _TRUNCATE);
    for (const auto& n : row->nodes) {
        strcpy_s(a.name[a.n], n.name);
        auto t = kja_pose::quaternion(n.q[0], n.q[1], n.q[2], n.q[3]);
        t.p = {n.p[0], n.p[1], n.p[2]};
        a.local[a.n++] = t;
    }
    return true;
}
}
