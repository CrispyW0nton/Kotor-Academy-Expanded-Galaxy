#pragma once
#include <cstdint>

namespace kja_self_attack {
constexpr uint32_t none = 0x7f000000;
constexpr bool same_target(uint32_t owner, uint32_t target) {
    return owner != none && owner == target;
}

constexpr bool distinct_recipient(uint32_t owner, uint32_t requested, uint32_t resolved) {
    return requested != none && requested == resolved && !same_target(owner, resolved);
}

struct Damage {
    uint32_t target, creator, spell, caller, count;
    uint16_t type, subtype;
    int weapon, adjusted, shield, quiet;
    bool queued;
};

constexpr bool reject_damage(Damage e) {
    // Engine reflection retains the shooter's effect creator but posts from the defender.
    if (e.queued && e.caller != e.target) return false;
    // NWScript EffectDamage allocates 21 ints. K2 weapon impact uses 22 and the already-adjusted flag. Melee stamps
    // slot 15; ranged stamps slot 20.
    return same_target(e.target, e.creator) && e.type == 38 && (e.subtype & 7u) == 0 && e.spell == 0xffffffffu &&
           e.count == 22 && e.adjusted == 1 && (e.weapon == 1 || e.shield == 1) && (e.quiet == 0 || e.quiet == 1);
}

enum Repair : unsigned {
    attack = 1,
    round = 2,
    spell = 4,
    item_spell = 8,
    hostile = 16,
    pending = 32,
    native_round = 64
};
struct Targets {
    uint32_t attack_id, round_id, spell_id, item_spell_id, hostile_id, pending_id, native_round_id;
};

constexpr unsigned repair_targets(uint32_t owner, Targets& t, bool weapon_context) {
    unsigned repaired = 0;
    if (same_target(owner, t.attack_id)) {
        t.attack_id = none;
        repaired |= attack;
    }
    if (same_target(owner, t.round_id)) {
        t.round_id = none;
        repaired |= round;
    }
    // These two fields are spell targets. Clear self only with positive evidence of stale weapon state and no active or
    // queued self spell.
    if (weapon_context && same_target(owner, t.spell_id)) {
        t.spell_id = none;
        repaired |= spell;
    }
    if (weapon_context && same_target(owner, t.item_spell_id)) {
        t.item_spell_id = none;
        repaired |= item_spell;
    }
    if (same_target(owner, t.hostile_id)) {
        t.hostile_id = none;
        repaired |= hostile;
    }
    if (same_target(owner, t.pending_id)) {
        t.pending_id = none;
        repaired |= pending;
    }
    if (same_target(owner, t.native_round_id)) {
        t.native_round_id = none;
        repaired |= native_round;
    }
    return repaired;
}
}
