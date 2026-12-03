// Included by kjfd_presentation inside kjfd_fx.
#include "forcefix05_contract_v001.h"

struct SummonLook05 {
    unsigned stamp = 0, owner = 0, item = 0, packed = 0;
    unsigned actors[kja_forcefix05::summon_limit]{};
};
static SummonLook05 summonLook05{};

static unsigned summonBlade05(const kjfd::Event& event) {
    auto& look = summonLook05;
    const unsigned colour = look.packed & 0xffu;
    if (!look.owner || look.owner != event.caster ||
        event.stamp - look.stamp > kja_forcefix05::look_window_ms ||
        !colour || colour > kja_forcefix05::blade_colour_max) return 0;
    for (auto& actor : look.actors) {
        if (actor && actor != event.target) continue;
        char path[80]{};
        Com_sprintf(path, sizeof(path), "effects/kja/forcefix05/blade_%02u.efx", colour);
        if (gi.FS_ReadFile(path, nullptr) <= 0) return 0;
        actor = event.target;
        gi.Printf("FORCEFIX05 summon look_bound owner=%08x ally=%08x right=%08x colour=%u variation=%u\n",
                  look.owner, actor, look.item, colour, (look.packed >> 8) & 0xffu);
        return colour;
    }
    return 0;
}
