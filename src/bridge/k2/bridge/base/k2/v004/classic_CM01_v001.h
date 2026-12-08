#pragma once
#include "input_v002.h"
// CM01 policy, independent of native pointers. Tests use this exact implementation.
namespace kja_classic {
inline bool locomotion(const uint32_t* keys, const kja::Keymap& map) {
    for (unsigned k : {0x11u, 0x1eu, 0x1fu, 0x20u, 0x39u, 0xc8u, 0xcbu, 0xcdu, 0xd0u})
        if (map.key_ja(kja::InputContext::classic, k) && kja::bit(keys, k)) return true;
    return false;
}
struct Decision {
    bool interrupt = false, hold_queue = false, k2_round = false;
};
struct Policy {
    bool moving_was = false;
    Decision step(bool eligible, bool moving, bool airborne, bool queued, bool started) {
        Decision d;
        if (!eligible) {
            moving_was = false;
            return d;
        }
        d.interrupt = moving && !moving_was && (queued || started);
        // Holding the queue (rather than deleting/recreating actions) preserves attacks selected in the air. A fresh
        // movement edge still cancels like vanilla.
        d.hold_queue = moving || airborne;
        d.k2_round = !d.hold_queue && (queued || started);
        moving_was = moving;
        return d;
    }
};
inline kja::InputContext context(bool gameplay, bool classic, bool combat) {
    return !gameplay           ? kja::InputContext::gui
           : classic && combat ? kja::InputContext::classic
                               : kja::InputContext::action;
}
// Queue opcodes from 00568540 / 005d56b0. The entire first action group is inspected, so an attack's preceding approach
// (opcode 1) is included.
inline bool combat_action(uint32_t op) {
    return op == 0xc || op == 0x3f || op == 0xf || op == 0x2e;
}
}
