#pragma once
#include "native_cast_observer_CASTOBS01_v001.h"
#include "pose_runtime_v004.h"

namespace kja_cast_pose {
// Native motion corroborates run progression. Re-reading our own JA output never counts as animation evidence.
// Same-frame reapplication can reuse the already observed native sample; a new frame needs a fresh native change.
struct Proof {
    kja_cast_observer::Context context{};
    kja_pose::PartTRS previous[kja_pose::max_nodes]{};
    uintptr_t model = 0;
    uint32_t sample_frame = ~0u;
    int count = 0;
    bool have = false, confirmed = false;
    void reset() {
        have = confirmed = false;
        model = 0;
        count = 0;
        sample_frame = ~0u;
    }
    bool sample(kja_pose::Cache& cache, const kja_cast_observer::Context& c, uint32_t frame) {
        using namespace kja_pose;
        if (!c.valid() || !cache.map || cache.spine <= 0 || cache.gob != c.gob || cache.generation != c.generation ||
            !cache.identity()) {
            reset();
            return false;
        }
        PartTRS current[max_nodes]{};
        bool native_changed = false;
        for (int i = 0; i < cache.map->count; ++i) {
            if (!copy_read(cache.h[i].part + 8, &current[i], sizeof(PartTRS)) || !unit_trs(current[i])) {
                reset();
                return false;
            }
            const auto& h = cache.h[i];
            if (h.touched && !memcmp(&current[i], &h.written, sizeof(PartTRS))) {
                current[i] = h.saved;
            }
            if (!unit_trs(current[i])) {
                reset();
                return false;
            }
            if (have && cache.flourish_mask[i] > 0.f) {
                const auto& a = previous[i];
                const auto& b = current[i];
                double dot = 0, aa = 0, bb = 0, position = 0;
                for (int k = 0; k < 4; ++k) {
                    dot += double(a.q[k]) * b.q[k];
                    aa += double(a.q[k]) * a.q[k];
                    bb += double(b.q[k]) * b.q[k];
                }
                for (int k = 0; k < 3; ++k) {
                    const double d = double(a.p[k]) - b.p[k];
                    position += d * d;
                }
                if (dot * dot < aa * bb * (1.0 - 2e-7) || position > 1e-10 || std::abs(a.scale - b.scale) > 1e-6)
                    native_changed = true;
            }
        }
        const bool same = have && context == c && model == cache.model && count == cache.map->count;
        // Some unaffected upper nodes may exactly equal our output. At least a changed native sample is required for
        // new evidence; identical native data only reuses a confirmation within this render frame.
        const bool reuse = same && frame == sample_frame && confirmed && !native_changed;
        const bool observed = same && native_changed;
        memcpy(previous, current, cache.map->count * sizeof(PartTRS));
        context = c;
        model = cache.model;
        count = cache.map->count;
        sample_frame = frame;
        have = true;
        confirmed = reuse || observed;
        return confirmed;
    }
};
}
