#pragma once
#include "fp_muzzle_core_FPMUZZLE01_v001.h"
namespace kja_fpintake {
struct PresentationSample {
    uint64_t frame = 0, pass = 0, pose_owner = 0, resources = 0, load = 0;
    uint32_t actor = 0, item = 0;
    unsigned hand = 0;
    char model[17]{};
    kja_fpmuzzle::V private_muzzle{}, world_origin{};
    bool bolt_shifted = false, flash_projection_ready = false, flash_emission_admitted = false;
};
// Records the exact current posed barrel and projected world emission AFTER obstruction resolution. This never creates
// a shot, flash or native attachment.
inline PresentationSample presentation_sample(const kja_fpmuzzle::Context& c, const kja_fpmuzzle::Pending& p,
                                              uint64_t pass, uint64_t pose_owner, uint64_t posed_frame,
                                              const char* model, kja_fpmuzzle::V muzzle,
                                              const kja_fpmuzzle::Camera& view, const kja_fpmuzzle::Camera& world,
                                              const kja_fpmuzzle::Emission& e, bool shifted) {
    PresentationSample out;
    const unsigned hand = (p.fire.flags & KJA_VFX_LEFT) ? 1u : 0u;
    if (!c.valid() || !p.used || !p.context.same(c) || !pass || !pose_owner || posed_frame != c.frame || !model ||
        p.fire.kind != KJA_VFX_FIRE || p.fire.owner != c.actor || p.fire.item_id != c.item[hand] || !p.fire.item_id ||
        p.fire.epoch != c.epoch || p.fire.revision != c.revision || !kja_fpmuzzle::valid_emission(e))
        return out;
    unsigned n = 0;
    for (; n < 17 && model[n]; ++n) out.model[n] = model[n];
    if (!n || n > 16) return {};
    out.frame = c.frame;
    out.pass = pass;
    out.pose_owner = pose_owner;
    out.resources = c.resources;
    out.load = c.load;
    out.actor = c.actor;
    out.item = p.fire.item_id;
    out.hand = hand;
    out.private_muzzle = muzzle;
    out.world_origin = e.origin;
    out.bolt_shifted = shifted;
    kja_fpmuzzle::V mapped{};
    out.flash_projection_ready =
        shifted && kja_fpmuzzle::projected_origin(muzzle, view, world, mapped) == kja_fpmuzzle::Mapping::ready &&
        kja_fpmuzzle::length(mapped - e.origin) < 1e-5;
    // Existing cross-scene flash route is unqualified. A projected point is not permission to attach an engine flash to
    // another scene or enable its emitter.
    out.flash_emission_admitted = false;
    return out;
}
}
