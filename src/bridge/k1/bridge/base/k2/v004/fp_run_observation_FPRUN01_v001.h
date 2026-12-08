#pragma once
#include "fp_run_motion_FPRUN01_v001.h"
#include "../../protocol/kja_protocol.h"
#include "../../protocol/kja_anim_class_WOOKIEE01_v001.h"
namespace kja_fprun {
inline Movement observe(const kja_fpaction::Owner& owner, const kja_ja_block& j, bool fresh, bool acknowledged,
                        bool owned) {
    Movement m{};
    m.owner = owner;
    m.sample = j.frame;
    const unsigned required = KJA_JA_RUNNING | KJA_JA_ON_GROUND | KJA_JA_INPUT_LIVE;
    const unsigned excluded = KJA_JA_CROUCHED | KJA_JA_DEAD | KJA_JA_PAUSED | KJA_JA_FOLLOWING | KJA_JA_IN_AIR |
                              KJA_JA_FORCE_JUMP | KJA_JA_WALL_MOVE | KJA_JA_ACROBATIC;
    m.fresh = fresh && acknowledged && owned && owner.valid() && j.frame && std::isfinite(j.velocity_k2.x) &&
              std::isfinite(j.velocity_k2.y) && std::isfinite(j.velocity_k2.z);
    m.grounded = (j.flags & required) == required && !(j.flags & excluded);
    // RUNNING is transport liveness. Native JA legsAnim classification supplies locomotion; no speed threshold changes
    // gameplay or invents a running state.
    const double speed2 = double(j.velocity_k2.x) * j.velocity_k2.x + double(j.velocity_k2.y) * j.velocity_k2.y;
    m.running = m.fresh && m.grounded && speed2 > 0 && kja_anim_class::kind(j.legs_anim) == kja_anim_class::run;
    return m;
}
}
