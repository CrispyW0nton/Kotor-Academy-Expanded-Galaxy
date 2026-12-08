#pragma once
// Cosmetic policy only. Never consumes the combat RNG or applies damage.
#include "blaster13n_policy_BLASTER13N_v001.h"
namespace kja_pt1deflect {
struct Sounds {
    unsigned last = 2;
    unsigned choose(uint32_t seed) const { return last < 2 ? 1u - last : seed % 2u; }
    void commit(unsigned variant) {
        if (variant < 2) last = variant;
    }
    static const char* name(unsigned variant) { return variant == 0 ? "cb_pa_blast1" : "cb_pa_saber1"; }
};
// Conservative body AABB, expanded for the bolt head. Return a travel distance BEFORE the first intersection. No hit
// cue or effect is generated there.
inline double clip_body(kja_blaster13n::V3 from, kja_blaster13n::V3 dir, double travel, kja_blaster13n::V3 feet,
                        double radius, double height) {
    using namespace kja_blaster13n;
    if (!finite(from) || !finite(dir) || !finite(feet) || !std::isfinite(travel) || !std::isfinite(radius) ||
        !std::isfinite(height) || radius <= 0 || height <= 0 || travel <= 0)
        return 0;
    const double lo[3] = {feet.x - radius - .20, feet.y - radius - .20, feet.z - .20};
    const double hi[3] = {feet.x + radius + .20, feet.y + radius + .20, feet.z + height + .20};
    const double p[3] = {from.x, from.y, from.z}, d[3] = {dir.x, dir.y, dir.z};
    double enter = 0, leave = travel;
    for (unsigned i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-9) {
            if (p[i] < lo[i] || p[i] > hi[i]) return travel;
            continue;
        }
        double a = (lo[i] - p[i]) / d[i], b = (hi[i] - p[i]) / d[i];
        if (a > b) {
            double t = a;
            a = b;
            b = t;
        }
        if (a > enter) enter = a;
        if (b < leave) leave = b;
        if (enter > leave) return travel;
    }
    return enter > .20 ? enter - .20 : 0;
}
}
