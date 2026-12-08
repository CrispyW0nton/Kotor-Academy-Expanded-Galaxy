#pragma once
#include "fp_family_intake_FPFAMILY01_v001.h"
namespace kja_fpintake {
// Current anatomy, clips and skins are HELD.
inline constexpr const Row* sealed_rows = nullptr;
inline constexpr size_t sealed_count = 0;
template <class Snapshot>
inline const Row* find(const Snapshot& s, const kja_fpskin::Identity& i, const kja_fpskin::Raw& raw) {
    const Row* found = nullptr;
    for (size_t n = 0; n < sealed_count; ++n) {
        const auto& r = sealed_rows[n];
        if (matches(r, s) && r.skin.matches(i, raw)) {
            if (found) return nullptr;
            found = &r;
        }
    }
    return found && valid(*found) ? found : nullptr;
}
}
