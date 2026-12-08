#pragma once
#include "../../protocol/kja_blasters_BLASTER01_v001.h"

// Value-only policies. K2 keeps eligibility, feats, rolls and damage authority; the optional publication mask only
// disables JA's extra percentage pre-roll.
namespace kja_combat01 {
inline void publish_deflection_authority(kja_blaster::State& state, bool k2_only) {
    if (!k2_only) return;
    const unsigned capacity = sizeof(state.actors) / sizeof(state.actors[0]);
    for (unsigned i = 0; i < state.count && i < capacity; ++i) state.actors[i].eligible = 0;
}
// Projectile VFX already plays the ammo impact, including world hits. Feedback retains its legacy fallback while that
// owner is off, faulted, or inactive.
inline bool projectile_audio_live(bool enabled, bool faulted, bool active, unsigned long long session) {
    return enabled && !faulted && active && session != 0;
}
inline bool feedback_impact(bool single_owner, bool projectile_live) {
    return !single_owner || !projectile_live;
}
}
