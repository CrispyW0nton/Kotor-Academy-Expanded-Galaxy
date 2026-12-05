// GPL-2.0-only. FCAST01 (Claude 2026-10-04): JKA torso gesture for a native K2 Force cast (F). K2 publishes the spells.2da
// row in kja_throw_state flags bits 16..27 while KJA_THROW_FORCE_CAST is set (protocol/kja_throw_THROWNATIVE_v001.h);
// the gesture follows the existing FP02 route table, so there is no second spell list. Include after g_local.h (anims.h).
// JA runs hidden: only the torso pose reaches K2's body; K2's own beam/VFX are the visible effect (director: K2 visual
// effects are the default for every power). No JA power, damage, particle or sound is started here.
#pragma once
#include "protocol/kja_force_map_FP02_v001.h"  // Claude 13u fix #3: the in-tree copy kja_game.cpp already includes (two physical copies -> C2086 redefinitions)
#include <string.h>
namespace kja_fcast {
enum Gesture { G_PUSH = 0, G_SELF = 1, G_LIGHTNING = 2, G_GRIP = 3, G_DRAIN = 4, G_SLAM = 5 };
inline int gesture(uint32_t row, bool self) {
    if (row == 310 || row == 311) return G_SLAM;
#if defined(KJA_K1_CAMPAIGN)
    // The mounted Judgment rows use the three stock lightning donor branches.
    // Destruction uses their Storm gesture while keeping its native self target.
    if (row == 308 || row == 309 || row == 330 || row == 320) return G_LIGHTNING;
#endif
    if (self) return G_SELF;
    for (const auto& s : kja_force::spells) if (s.id == row) {
        if (s.route == kja_force::Lightning) return G_LIGHTNING;
        if (s.route == kja_force::Drain) return G_DRAIN;
        if (s.route == kja_force::Grip || strstr(s.label, "CHOKE") || strstr(s.label, "KILL")) return G_GRIP;
        if (s.self_target || s.route == kja_force::Heal || s.route == kja_force::Speed) return G_SELF;
        return G_PUSH;
    }
    return G_PUSH;
}
inline int start_anim(int g) {
    switch (g) { case G_LIGHTNING: return BOTH_FORCELIGHTNING_START; case G_SLAM: case G_GRIP: return BOTH_FORCEGRIP_HOLD;
    case G_DRAIN: return BOTH_FORCE_DRAIN_START; case G_SELF: return BOTH_FORCEHEAL_QUICK; default: return BOTH_FORCEPUSH; }
}
inline int hold_anim(int g) {
    switch (g) { case G_LIGHTNING: return BOTH_FORCELIGHTNING_HOLD; case G_SLAM: case G_GRIP: return BOTH_FORCEGRIP_HOLD;
    case G_DRAIN: return BOTH_FORCE_DRAIN_HOLD; default: return 0; }
}
inline int release_anim(int g) {
    switch (g) { case G_LIGHTNING: return BOTH_FORCELIGHTNING_RELEASE; case G_SLAM: case G_GRIP: return BOTH_FORCEGRIP_RELEASE;
    case G_DRAIN: return BOTH_FORCE_DRAIN_RELEASE; default: return 0; }
}
}  // namespace kja_fcast
