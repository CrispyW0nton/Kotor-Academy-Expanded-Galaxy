#pragma once
#include "kja_module_MOD01b_v001.h"
#include <limits>
namespace kja_modb {
struct Identity {
    uint32_t kind = 0, index = 0, tag = 0, resref = 0;
    float p[3]{}, yaw = 0;
};
inline float distance2(const Identity& a, const kja_mod_object& b) {
    float x = a.p[0] - b.position.x, y = a.p[1] - b.position.y, z = a.p[2] - b.position.z;
    return x * x + y * y + z * z;
}
// Identity first, GIT order if known, position only breaks otherwise equal ties. Exact remaining ties are deliberately
// unmatched; never bind a brush twice.
inline int match(const Identity& a, const kja_mod_request& r, const bool* used) {
    int chosen = -1;
    float best = std::numeric_limits<float>::infinity();
    bool tied = false;
    for (uint32_t i = 0; i < r.object_count; ++i) {
        const auto& b = r.objects[i];
        if (used[i] || a.kind != b.kind) continue;
        if (a.tag && b.tag_hash && a.tag != b.tag_hash) continue;
        if (a.resref && b.resref_hash && a.resref != b.resref_hash) continue;
        if (!(a.tag && b.tag_hash) && !(a.resref && b.resref_hash)) continue;
        if (b.git_index != 0xffffffffu && b.git_index != a.index) continue;
        float d = distance2(a, b);
        if (!std::isfinite(d)) continue;
        if (d < best - 1e-8f) {
            chosen = int(i);
            best = d;
            tied = false;
        } else if (std::fabs(d - best) <= 1e-8f)
            tied = true;
    }
    return tied ? -1 : chosen;
}
inline bool moved(const Identity& a, const kja_mod_object& b) {
    return distance2(a, b) > .0001f || std::fabs(std::sin(a.yaw - b.yaw)) > .01f || std::cos(a.yaw - b.yaw) < 0;
}
}
