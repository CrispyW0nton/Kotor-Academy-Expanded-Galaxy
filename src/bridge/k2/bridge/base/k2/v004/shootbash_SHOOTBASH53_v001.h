//  SPDX-License-Identifier: GPL-2.0-only
//  SHOOTBASH53: game-thread VFX intake, then the normal DOORBASH01 frame.
#pragma once
#include "../../protocol/kja_vfx_mapping_VFX01_v002.h"
#include "../../protocol/kja_vfx_VFX01_v003.h"

namespace kja_shootbash53 {
struct Shot {
    uint32_t projectile = 0, owner = 0, revision = 0, item = 0, weapon = 0;
    uint64_t fired = 0;
};
struct Contact {
    kja_vfx_hit::Hit hit{};
    uint32_t player = 0, area = 0, weapon = 0, sequence = 0;
};

struct Relay {
    bool enabled = true;
    kja_vfx_hit::Mapping mapping;
    Shot shots[KJA_VFX_CAPACITY]{};
    Contact ready{};

    void reset() {
        for (auto& shot : shots) shot = Shot{};
        ready = Contact{};
    }
    void observe(const kja_vfx_event& e, uint64_t session, uint32_t player, uint32_t area) {
        if (!enabled || !session || !area) return;
        auto& shot = shots[e.projectile % KJA_VFX_CAPACITY];
        if (e.kind == KJA_VFX_FIRE) {
            if (e.owner == player && e.weapon_class >= KJA_W_PISTOL && e.weapon_class <= KJA_W_HEAVY &&
                !(e.flags & KJA_VFX_HITSCAN)) {
                shot = {e.projectile, e.owner, e.revision, e.item_id, e.weapon_class, e.qpc};
            }
            return;
        }
        if (shot.projectile != e.projectile ||
            (e.kind != KJA_VFX_IMPACT && e.kind != KJA_VFX_DEFLECT && e.kind != KJA_VFX_END))
            return;
        const Shot original = shot;
        shot = Shot{}; // every terminal event consumes the original shot
        if (e.kind != KJA_VFX_IMPACT || ready.hit.object || original.owner != player || e.owner != original.owner ||
            e.revision != original.revision || e.item_id != original.item || e.weapon_class != original.weapon ||
            (e.flags & KJA_VFX_HITSCAN) || !mapping.valid())
            return;

        kja_vfx_hit::Hit hit{};
        if (!mapping.read(e.projectile, hit) || hit.session != session || hit.epoch != e.epoch ||
            hit.sim_ms != e.sim_ms || hit.qpc < original.fired || hit.qpc > e.qpc || !kja_vfx::fresh(hit.qpc) ||
            !hit.object || hit.object >= 0x7f000000u ||
            (hit.kind != kja_vfx_hit::door && hit.kind != kja_vfx_hit::placeable))
            return;
        ready = {hit, player, area, e.weapon_class, e.sequence};
    }
    Contact take() {
        const Contact result = ready;
        ready = Contact{};
        return result;
    }
};
inline Relay relay;
}
