#pragma once
// COMP01a additive contract. Frozen NPC v2 / ENEMY02 headers remain byte-identical. JA advertises Capability in
// npc.ja.reserved[0]; K2 never grants allies to old JA. K2 reserved[0]=Capability, [1]=solo, [2]=native follow distance
// in centimetres. Grant flags Ally=32; upper 16 bits = per-ally native formation spacing in cm. Entity flags Party=4.
// Melee contacts carry slot + full owner epoch.
#include "kja_npc_core_ENEMY01_v002.h"
#include "kja_enemy02_ENEMY02_v001.h"
#include "kja_enemy03_ENEMY03_v001.h"
namespace kja_companion {
constexpr uint32_t Capability = 0x434f4d31u, Ally = 32u, Party = 4u, Contact = 0xc1010000u;
inline bool ally(const kja_npc_grant& g) {
    return (g.flags & Ally) != 0;
}
inline bool tagged(const kja_cb_event& e) {
    return (e.reserved & 0xfffffff8u) == Contact && (e.reserved & 7u) > 0;
}
inline const kja_npc_grant* actor(const kja_npc_grant* g, uint32_t id) {
    for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i)
        if (g[i].object_id == id && g[i].state == KJA_NPC_OWNED && g[i].hp > 0) return &g[i];
    return nullptr;
}
inline bool party(const kja_cb_k2& h, uint32_t id) {
    if (id == h.player_id) return true;
    const auto* e = kja_npc_core::snapshot_entity(h, id);
    return e && (e->flags & Party);
}
inline int direction(const kja_cb_k2& h, uint32_t attacker, uint32_t target) {
    const bool a = party(h, attacker), t = party(h, target);
    return a && !t ? 1 : !a && t ? 2 : 0;
}
inline bool request(const kja_cb_event& e, const kja_cb_k2& h, const kja_npc_grant* grants, uint64_t now, uint64_t freq,
                    kja_cb::DamageRequest& out, bool native_npc_pair = false) {
    // The native caller has already verified current K2 hostility and both owned identities.
    const bool npc_pair = native_npc_pair && e.attacker != h.player_id && e.target != h.player_id &&
                          !party(h, e.attacker) && !party(h, e.target);
    if (!tagged(e) || !kja_npc_core::common_gates(e, h, now, freq) ||
        (!direction(h, e.attacker, e.target) && !npc_pair))
        return false;
    const auto& g = grants[(e.reserved & 7u) - 1];
    if (g.state != KJA_NPC_OWNED || g.object_id != e.attacker || g.hp <= 0 || g.owner_epoch != e.loadout_revision ||
        (g.effects & (KJA_NPC_E_KNOCKDOWN | KJA_NPC_E_HELPLESS | KJA_NPC_E_FEARED)))
        return false;
    const auto* a = kja_npc_core::snapshot_entity(h, e.attacker);
    if (!a || a->generation != g.generation) return false;
    const auto* t = kja_npc_core::snapshot_entity(h, e.target);
    if (e.target == h.player_id) {
        if (e.target_generation || h.player_hp <= 0) return false;
    } else if (!t || t->generation != e.target_generation)
        return false;
    if (kja_enemy03::tagged(g)) {
        if (!kja_enemy03::valid(g) || e.hand != 0 || e.kind != KJA_CB_MELEE || e.item_id != g.right.object_id ||
            e.weapon_class != g.right.weapon_class)
            return false;
    } else if (e.hand <= 1) {
        const auto& w = e.hand ? g.left : g.right;
        if (e.item_id != w.object_id || e.weapon_class != w.weapon_class || e.kind != kja_cb::kind(w.weapon_class) ||
            e.kind == KJA_CB_BLASTER)
            return false;
    } else if (!kja_npc_core::kick_shape(e) || !(g.flags & KJA_NPC_G_KICKS))
        return false;
    out = {e.attacker, e.target,   e.item_id, e.hand,           e.critical_hint,
           e.kind,     e.location, e.point,   t ? t->flags : 0, t ? t->weapon_class : KJA_W_NONE};
    return true;
}
inline bool cast_target(uint32_t power, uint32_t caster, uint32_t target, bool hostile, bool both_party) {
    return kja_npc_core::self_power(power) ? caster == target : caster != target && hostile && !both_party;
}
inline uint32_t release_reason(bool live, bool scripted, bool area, bool member, bool controlled, bool alive,
                               bool in_range) {
    if (area) return KJA_NPC_R_AREA;
    if (controlled) return KJA_NPC_R_LOAD;
    if (!member) return KJA_NPC_R_HOSTILITY;
    if (!alive) return KJA_NPC_R_DEATH;
    if (!live) return KJA_NPC_R_LIVE_OFF;
    if (scripted) return KJA_NPC_R_SCRIPTED;
    return in_range ? KJA_NPC_R_NONE : KJA_NPC_R_RANGE;
}
}
