#pragma once
#include "kja_blasters_BLASTER01_v001.h"
namespace kja_ranged_modes {
using namespace kja_blaster;
constexpr uint32_t standard_bit = 1u << Normal;
inline bool offered(uint32_t mask, uint32_t family) {
    return family <= Power && (mask & (1u << family)) != 0;
}
template <class Has> uint32_t available(uint32_t weapon_class, Has has) {
    if (!ranged(weapon_class)) return 0;
    // Rapid Fire on blaster pistols and blaster rifles, locked behind Rapid Shot (30/92/26).
    const bool rapid = weapon_class == KJA_W_PISTOL || weapon_class == KJA_W_RIFLE;
    return standard_bit | (rapid && best_feat(Rapid, has) ? 1u << Rapid : 0) |
           (best_feat(Power, has) ? 1u << Power : 0) | (best_feat(Sniper, has) ? 1u << Sniper : 0);
}
inline uint32_t next(uint32_t current, uint32_t mask) {
    const uint32_t order[] = {Normal, Rapid, Power, Sniper};
    unsigned i = 0;
    for (; i < 4 && order[i] != current; ++i) {}
    for (unsigned n = 1; n <= 4; ++n) {
        const uint32_t f = order[(i + n) % 4];
        if (offered(mask, f)) return f;
    }
    return Normal;
}
inline const char* name(uint32_t family) {
    return family == Rapid    ? "Rapid Fire"
           : family == Power  ? "Power Blast"
           : family == Sniper ? "Sniper Shot"
                              : "Standard";
}
struct Identity {
    uint32_t epoch = 0, area = 0, actor = 0, revision = 0, right = 0, left = 0, right_class = 0, left_class = 0;
    bool operator==(const Identity& o) const {
        return epoch == o.epoch && area == o.area && actor == o.actor && revision == o.revision && right == o.right &&
               left == o.left && right_class == o.right_class && left_class == o.left_class;
    }
};
struct Selector {
    Identity id{};
    uint32_t selected = Normal, mask = 0;
    bool seen = false, down = false, context = false;
    // Called even when native combat publication stops in menus/pause, so held keys cannot queue a later cycle.
    void suspend(bool key) {
        context = false;
        down = key;
    }
    // Rebaseline held input on every identity/context transition: no delayed cycle after menus, loads or possession.
    bool step(const Identity& now, uint32_t owned, bool active, bool key) {
        const bool changed = !seen || !(id == now);
        const bool edge = seen && !changed && context && active && key && !down;
        if (changed) {
            id = now;
            selected = Normal;
            seen = true;
        }
        mask = owned;
        if (!offered(mask, selected)) selected = Normal;
        down = key;
        context = active;
        if (edge) {
            const auto before = selected;
            selected = next(selected, mask);
            return selected != before;
        }
        return false;
    }
};
// Current native ownership, not the newly selected profile, validates a captured bolt family. This allows already-fired
// Power/Sniper bolts to finish after cycling, without granting an unowned feat.
inline bool accepts(uint32_t mask, uint32_t captured) {
    return offered(mask, captured);
} // Rapid is a selectable, owned mode
}
