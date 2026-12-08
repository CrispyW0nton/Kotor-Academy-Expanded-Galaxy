#pragma once
#include "slamrig242_pose_v001.h"
#include <cstring>

namespace kja_slam325 {
using namespace kja_slamrig242;

inline bool directCreature(const Rig& rig) {
    if (!rig.model || !rig.provider || std::strcmp(rig.model, rig.provider)) return false;
    constexpr const char* names[] = {"c_klorslug", "c_kinrath", "c_zakkeg", "c_drexl", "c_drdsentry"};
    for (auto name : names)
        if (!std::strcmp(rig.model, name)) return true;
    return false;
}

// This is a visual cursor. The lease still samples the original slam Hit on the first authoritative floor receipt, even
// during an early interruption.
inline Pose airborneRelease(const Variant& v, Pose slam, float heldSeconds, float elapsed) {
    if (!valid(v.hold) || !valid(slam.clip) || !std::isfinite(heldSeconds) || heldSeconds < 0.f ||
        !std::isfinite(elapsed) || elapsed < 0.f || !(slam.clip.hit > 0.f))
        return slam;
    const float loop = v.hold.seconds;
    const float phase = std::fmod(heldSeconds, loop);
    const float travel = phase < .5f * loop ? -phase : loop - phase;
    const float join = std::min(std::fabs(travel), std::min(.16f, .40f * slam.clip.hit));
    const float rejoin = .78f * slam.clip.hit;
    if (!(join > 0.f) || elapsed >= rejoin) return slam;
    if (elapsed < join) {
        const float u = elapsed / join;
        const float ease = u * u * (3.f - 2.f * u);
        return {v.hold, Clock::loop, std::clamp(phase + travel * ease, 0.f, loop)};
    }
    // Both clips have identical skin at this switch. Ease the slam cursor up to the ordinary pre-contact cursor with
    // matching speed at rejoin.
    const float u = (elapsed - join) / (rejoin - join);
    const float cursor = u * u * ((3.f - 2.f * u) * rejoin + (u - 1.f) * (rejoin - join));
    slam.cursor = std::clamp(cursor, 0.f, slam.cursor);
    return slam;
}
}
