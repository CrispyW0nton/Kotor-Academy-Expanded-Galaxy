#pragma once
// Additive CB v4 flags, bits 8..12 in player/entity flags only. No ABI resize. Never put these bits in NPC grant flags
// (a different flag namespace).
#include "kja_combat_CB01_v001.h"
#include "kja_npc_ENEMY01_v002.h"
namespace kja_lock_feats {
enum : uint32_t {
    Present = 0x100u,
    Finesse = 0x200u,
    Proficiency = 0x400u,
    FamilyMask = 0x1800u,
    Mask = Present | Finesse | Proficiency | FamilyMask
};
enum Family : uint32_t { None = 0, Saber = 1, Melee = 2 };
inline Family family(uint32_t weapon) {
    switch (weapon) {
        case KJA_W_SABER:
        case KJA_W_STAFF:
        case KJA_W_SHORT: return Saber;
        case KJA_W_MELEE:
        case KJA_W_MELEE_STAFF: return Melee;
        default: return None;
    }
}
inline uint32_t primary(uint32_t right, uint32_t left) {
    return right == KJA_W_NONE ? left : right;
}
struct Feats {
    bool saber_finesse = false, melee_finesse = false, saber_proficiency = false, melee_proficiency = false,
         universal_proficiency = false;
};
inline uint32_t pack(uint32_t flags, uint32_t weapon, const Feats& f) {
    flags &= ~Mask;
    const auto k = family(weapon);
    if (k == None) return flags;
    // Retail 0x6B8DA0 allows finesse194 on wield1/2/3, including current sabers.
    const bool finesse = k == Saber ? (f.saber_finesse || f.melee_finesse) : f.melee_finesse;
    const bool proficient = f.universal_proficiency || (k == Saber ? f.saber_proficiency : f.melee_proficiency);
    return flags | Present | (uint32_t(k) << 11) | (finesse ? Finesse : 0u) | (proficient ? Proficiency : 0u);
}
inline int points(uint32_t flags, uint32_t weapon) {
    const auto k = family(weapon);
    if (k == None || !(flags & Present) || ((flags & FamilyMask) >> 11) != uint32_t(k)) return 0;
    return int((flags & Finesse) != 0) + int((flags & Proficiency) != 0);
}
inline bool same_scope(const kja_cb_k2& current, const kja_cb_k2& accepted, bool fresh, bool usable) {
    return fresh && usable && current.host_epoch && current.host_epoch == accepted.host_epoch &&
           current.player_id == accepted.player_id && current.area_id == accepted.area_id &&
           (current.flags & KJA_CB_ENABLED) && current.combat_mode == KJA_COMBAT_ACTION;
}
// One fresh value per combatant; never accumulate dual weapons, aliases or old frames.
inline int bonus(const kja_cb_k2& current, const kja_cb_k2& accepted, uint32_t actor, uint32_t generation,
                 uint32_t weapon, bool fresh, bool usable) {
    if (!same_scope(current, accepted, fresh, usable) || actor == KJA_ITEM_NONE) return 0;
    if (actor == current.player_id) return generation == 0 && current.player_hp > 0 ? points(current.flags, weapon) : 0;
    if (!generation || current.entity_count > KJA_CB_ENTITIES) return 0;
    const kja_cb_entity* found = nullptr;
    for (uint32_t i = 0; i < current.entity_count; ++i) {
        const auto& e = current.entities[i];
        if (e.object_id != actor) continue;
        if (found) return 0; // ambiguous identity is never a second bonus
        found = &e;
    }
    return found && found->generation == generation && (found->flags & KJA_CB_ALIVE) && found->hp > 0
               ? points(found->flags, weapon)
               : 0;
}
inline bool lease(const kja_npc_k2& current, const kja_cb_k2& combat, int slot, const kja_npc_grant& accepted,
                  bool fresh) {
    if (!fresh || !combat.host_epoch || current.host_epoch != combat.host_epoch || current.area_id != combat.area_id ||
        current.player_id != combat.player_id || (current.flags & KJA_NPC_K_FAULTED) || slot < 0 ||
        slot >= int(KJA_NPC_SLOTS))
        return false;
    const auto& g = current.grants[slot];
    return g.state == KJA_NPC_OWNED && g.object_id == accepted.object_id && g.generation &&
           g.generation == accepted.generation && g.owner_epoch && g.owner_epoch == accepted.owner_epoch &&
           g.loadout_revision == accepted.loadout_revision && g.right.object_id == accepted.right.object_id &&
           g.left.object_id == accepted.left.object_id && g.right.weapon_class == accepted.right.weapon_class &&
           g.left.weapon_class == accepted.left.weapon_class;
}

}
