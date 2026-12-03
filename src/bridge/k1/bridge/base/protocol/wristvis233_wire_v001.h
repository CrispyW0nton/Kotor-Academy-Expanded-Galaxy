#pragma once
#include "kja_vfx_VFX01_v002.h"

namespace kja_wristvis233 {
// VFX01 v2 extension. No mapping or layout change.
constexpr uint32_t request_flag = 0x01000000u;
constexpr uint32_t event_tag = 0x57523201u;

inline bool tagged(const kja_vfx_event& event) { return event.reserved2 == event_tag; }

// Immutable fields: projectile (nonzero VFX serial), owner (original host actor),
// base_item (actor generation), revision (launch-owner epoch), item_id (paid cue).
// Only LEFT is permitted. All coordinates/velocities are already in host units.
inline bool valid(const kja_vfx_event& event) {
    return tagged(event) && kja_vfx_valid(&event) &&
           event.owner && event.owner != KJA_ITEM_NONE && event.base_item &&
           event.revision && event.item_id && event.weapon_class == KJA_W_UNKNOWN &&
           !(event.flags & ~uint32_t(KJA_VFX_LEFT)) && event.kind != KJA_VFX_SWING;
}
}
