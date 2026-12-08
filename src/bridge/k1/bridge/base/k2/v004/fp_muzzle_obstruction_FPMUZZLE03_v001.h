#pragma once
#include "fp_muzzle_core_FPMUZZLE01_v001.h"
namespace kja_fpmuzzle {
struct Obstruction {
    Clearance state = Clearance::unknown;
    V hit{};
};
// Retain the original accepted visual ray when a shifted prefix cannot be qualified. This is not a new shot, impact,
// damage trace or forged clearance.
inline Resolve authoritative(const Pending& p, Emission& out) {
    out = {};
    out.origin = vec(p.fire.position);
    out.velocity = vec(p.fire.velocity);
    if (p.fire.flags & KJA_VFX_HITSCAN) out.velocity = (vec(p.fire.endpoint) - out.origin) * (1 / .06);
    return valid_emission(out) ? Resolve::ready : Resolve::refused;
}
template <class Trace>
Resolve obstructed_plan(const Pending& p, V muzzle, const Camera& view, const Camera& world, double requested_join,
                        Trace&& trace, Emission& out, bool& shifted) {
    shifted = false;
    V origin{};
    const V from = vec(p.fire.position), velocity = vec(p.fire.velocity);
    const double speed = length(velocity);
    if (projected_origin(muzzle, view, world, origin) != Mapping::ready || !std::isfinite(requested_join) ||
        requested_join <= 0 || speed < 1e-8)
        return authoritative(p, out);
    if (trace(world.eye, origin).state != Clearance::clear) return authoritative(p, out);
    const bool hitscan = (p.fire.flags & KJA_VFX_HITSCAN) != 0;
    double join_m = requested_join;
    V join = hitscan ? vec(p.fire.endpoint) : from + velocity * (join_m / speed);
    if (!hitscan) {
        const auto obstruction = trace(from, join);
        if (obstruction.state == Clearance::unknown) return authoritative(p, out);
        if (obstruction.state == Clearance::blocked) {
            // The native walk/static trace uses a 1 mm tolerance. Validate its hit on the segment and choose a join just before
            // it, then recheck that exact prefix.
            const V axis = velocity * (1 / speed);
            const double d = dot(obstruction.hit - from, axis);
            if (!finite(obstruction.hit) || d <= .002 || d > join_m ||
                length(obstruction.hit - (from + axis * d)) > .01)
                return authoritative(p, out);
            join_m = d - .001;
            join = from + axis * join_m;
        }
    }
    if (trace(origin, join).state != Clearance::clear) return authoritative(p, out);
    const auto result = plan(p, muzzle, view, world, Clearance::clear, Clearance::clear, join_m, out);
    if (result != Resolve::ready) return authoritative(p, out);
    out.flash = false; // cross-scene flash attachment is NOT yet qualified
    shifted = true;
    return result;
}
}
