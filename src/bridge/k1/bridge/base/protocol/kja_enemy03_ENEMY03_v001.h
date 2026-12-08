#pragma once
// No layout changes. Melee grants use a distinct reserved-word tag.
#include "kja_npc_core_ENEMY01_v002.h"
namespace kja_enemy03 {
constexpr uint32_t Tag = 0xe3030000u, ContactTag = 0xc3030000u;
enum Technique { Normal = 0, Flurry = 1, Power = 2 };
inline bool melee_class(uint32_t w) {
    return w == KJA_W_MELEE || w == KJA_W_MELEE_STAFF || w == KJA_W_NONE;
}
inline bool saber_class(uint32_t w) {
    return w >= KJA_W_SABER && w <= KJA_W_SHORT;
}
inline bool empty(const kja_equipped_weapon& w) {
    return w.weapon_class == KJA_W_NONE && w.object_id == KJA_ITEM_NONE;
}
// Only two distinct one-handed physical weapons, never staves, sabers or a phantom item.
inline bool dual(const kja_npc_grant& g) {
    return g.right.weapon_class == KJA_W_MELEE && g.left.weapon_class == KJA_W_MELEE &&
           g.right.object_id != KJA_ITEM_NONE && g.left.object_id != KJA_ITEM_NONE &&
           g.right.object_id != g.left.object_id;
}
inline bool tagged(const kja_npc_grant& g) {
    return (g.reserved[0] & 0xffff0000u) == Tag;
}
inline unsigned technique(const kja_npc_grant& g) {
    return g.reserved[0] & 3u;
}
inline unsigned cadence(const kja_npc_grant& g) {
    return g.reserved[1] & 65535u;
}
inline unsigned delay(const kja_npc_grant& g) {
    return g.reserved[1] >> 16;
}
inline bool valid(const kja_npc_grant& g) {
    return tagged(g) && !(g.reserved[0] & 0xfffcu) && technique(g) <= Power && cadence(g) >= 500 &&
           cadence(g) <= 1500 && delay(g) >= 100 && delay(g) <= 3000 && melee_class(g.right.weapon_class) &&
           (empty(g.left) || dual(g)) && (g.right.weapon_class != KJA_W_NONE || empty(g.right));
}
inline void pack(kja_npc_grant& g, unsigned move, unsigned speed, unsigned gap, uint32_t damage) {
    g.reserved[0] = Tag | move;
    g.reserved[1] = speed | (gap << 16);
    g.reserved[2] = 1000;
    g.reserved[3] = damage;
    if (dual(g)) {
        g.saber_style = kja_npc_core::SS_DUAL;
        g.styles_known = uint8_t(1u << g.saber_style);
    }
}
inline float speed(const kja_npc_grant& g) {
    return valid(g) && g.reserved[2] >= 125 && g.reserved[2] <= 1500 ? g.reserved[2] * .001f : 1.f;
}
// Ownership epoch is full-width; swing token remains diagnostic, never an identity.
inline bool contact(const kja_cb_event& e) {
    return e.reserved == ContactTag;
}
inline bool request(const kja_cb_event& e, const kja_cb_k2& h, const kja_npc_grant* grants, uint64_t now, uint64_t freq,
                    kja_cb::DamageRequest& out) {
    if (!contact(e) || !kja_npc_core::common_gates(e, h, now, freq) || h.player_hp <= 0 || e.attacker == h.player_id ||
        e.target != h.player_id || e.target_generation || e.hand > 1 || e.kind != KJA_CB_MELEE)
        return false;
    const kja_npc_grant* g = nullptr;
    for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i)
        if (grants[i].object_id == e.attacker) {
            g = &grants[i];
            break;
        }
    if (!g || !valid(*g) || g->state != KJA_NPC_OWNED || g->hp <= 0 || g->owner_epoch != e.loadout_revision ||
        (g->effects & (KJA_NPC_E_KNOCKDOWN | KJA_NPC_E_HELPLESS | KJA_NPC_E_FEARED)))
        return false;
    if (e.hand && !dual(*g)) return false;
    const auto& weapon = e.hand ? g->left : g->right;
    auto* a = kja_npc_core::snapshot_entity(h, e.attacker);
    if (!a || a->generation != g->generation || e.weapon_class != weapon.weapon_class || e.item_id != weapon.object_id)
        return false;
    out = {e.attacker, e.target, e.item_id, e.hand, e.critical_hint, e.kind, e.location, e.point, 0, KJA_W_NONE};
    return true;
}
// Only lightsabers can ever enter a bolt deflection gate, irrespective of JA WP_SABER.
inline bool cannot_deflect(uint32_t right, uint32_t left) {
    return !saber_class(right) && !saber_class(left);
}
} // namespace kja_enemy03
