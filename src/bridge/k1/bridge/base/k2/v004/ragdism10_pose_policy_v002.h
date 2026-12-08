#pragma once
#include <cstdint>

namespace kja_ragdism10 {
constexpr bool death_or_knockdown_animation(std::uint16_t animation) {
    switch (animation) {
        case 10005:
        case 10007: // knockdown transitions, only eligible once HP is nonpositive
        case 10006:
        case 10008: // front/back corpse presentation
        case 10156: // prone corpse presentation
            return true;
        default: return false;
    }
}

constexpr bool keep_rendered_pose(bool jka_world, bool same_body, bool rendered) {
    return jka_world && same_body && rendered;
}

constexpr bool can_seed_launch(bool pending, bool early_pose, bool severed, bool frozen) {
    return !frozen && (pending || (early_pose && !severed));
}
}
