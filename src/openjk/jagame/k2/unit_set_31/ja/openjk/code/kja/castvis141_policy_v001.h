#pragma once
#include <cstdint>

namespace castvis141 {
struct Scope {
    uint32_t pid, area, caster, epoch, cast, spell;
};
inline bool same_scope(Scope a, Scope b) {
    return a.cast && a.epoch && a.pid == b.pid && a.area == b.area && a.caster == b.caster &&
        a.epoch == b.epoch && a.cast == b.cast && a.spell == b.spell;
}

struct Body {
    uintptr_t creature, gob, root;
    uint32_t area, damager;
    int hp;
};
inline bool same_body(Body captured, Body current) {
    return captured.creature && captured.gob && captured.root && captured.creature == current.creature &&
        captured.gob == current.gob && captured.root == current.root && captured.area == current.area;
}

// A dead actor drops out of CB01. An absent generation is admissible only
// on the verified lethal route and still requires the original native body.
inline bool victim_current(Body captured, Body current, uint32_t generation, uint32_t listed,
                           uint32_t caster, bool allow_lethal) {
    if (!same_body(captured, current) || captured.hp <= 0 || !generation ||
        (listed && listed != generation)) return false;
    return current.hp > 0 ? listed == generation : allow_lethal && current.damager == caster;
}
inline bool marked_target(uint32_t direct, uint32_t target, unsigned payload) {
    return direct && target && (payload == 17u ? direct == target : payload == 18u || payload == 19u);
}
inline bool new_marker(uint64_t effect, const uint64_t* prior, unsigned count) {
    if (!effect) return false;
    for (unsigned i = 0; i < count; ++i)
        if (prior[i] == effect) return false;
    return true;
}
inline bool proxy_impact(int expected, int hit, float fraction, bool start_solid, bool all_solid) {
    return expected > 0 && expected == hit && fraction >= 0.f && fraction < 1.f &&
        !start_solid && !all_solid;
}
}
