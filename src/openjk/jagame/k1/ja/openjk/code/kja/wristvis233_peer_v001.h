//  GPL-2.0-only. Peer-side hooks. No engine or shared-memory layout changes.
#pragma once
#include <cstdint>

struct gentity_s;

namespace kja_wristvis233 {
struct Launch {
    uint32_t player, area, actor, generation, authority, cue;
    bool left;
};
}

bool KJA_VfxWristFire(gentity_s*, const kja_wristvis233::Launch&, const float* muzzle);
bool KJA_VfxWristLive(const gentity_s*);
void KJA_VfxWristMove(gentity_s*, const float* velocity = nullptr);
void KJA_VfxWristDeflect(gentity_s*, const float* before, const float* after);
bool KJA_VfxWristImpact(gentity_s*, const float* point, const float* normal,
                       const float* velocity = nullptr);
bool KJA_VfxWristImpactPublished(const gentity_s*);
