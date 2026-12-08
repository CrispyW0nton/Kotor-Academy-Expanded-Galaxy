#pragma once
namespace kja_combat02 {
// Actor contacts end the VFX track; END produces no ammo impact sound. The confirmed K2 body-hit adapter owns this
// sound even with a healthy stream.
inline bool feedback_body_impact(bool enabled, bool prior_single_owner, bool stream_live) {
    return enabled || !prior_single_owner || !stream_live;
}
}
