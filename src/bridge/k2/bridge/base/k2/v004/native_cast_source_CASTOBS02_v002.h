#pragma once
#include <cstdint>
namespace kja_cast_source {
// A native pose observation belongs to one current tree, cache incarnation and render frame. A cache rebuild is an
// invalidation even if native addresses recur.
struct Key {
    uintptr_t gob = 0, model = 0, root = 0;
    uint32_t generation = 0, frame = 0;
    uint64_t incarnation = 0;
    bool valid() const { return gob && model && root && generation && incarnation; }
    bool same(const Key& b) const {
        return valid() && b.valid() && gob == b.gob && model == b.model && root == b.root &&
               generation == b.generation && frame == b.frame && incarnation == b.incarnation;
    }
};
}
