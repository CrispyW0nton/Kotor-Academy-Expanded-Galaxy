#pragma once
#include "kja_npc_shared_ENEMY01_v002.h"
#include "kja_blasters_BLASTER01_v001.h"
namespace kja_enemy02 {
constexpr uint32_t GrantTag = 0xe2020000u, ShotTag = 0xb2020000u;
inline bool ranged(const kja_npc_grant& g) {
    return (g.reserved[0] & 0xffff0000u) == GrantTag;
}
inline unsigned accuracy(const kja_npc_grant& g) {
    return g.reserved[0] & 15u;
}
inline unsigned cover(const kja_npc_grant& g) {
    return (g.reserved[0] >> 4) & 127u;
}
inline bool jumps(const kja_npc_grant& g) {
    return (g.reserved[0] & 0x800u) != 0;
}
inline kja_blaster::Profile profile(const kja_npc_grant& g) {
    return {g.reserved[1] & 15u, (g.reserved[1] >> 4) & 15u, (g.reserved[1] >> 8) & 15u};
}
// Formerly reserved ENEMY02 bits 12-15. Zero is the legacy route.
enum DroidFamily : unsigned { Stock, Spyder, War, Assault, MiningOne, MiningTwo, Sentry, Probe, Heavy };
inline unsigned droid_family(const kja_npc_grant& g) {
    return (g.reserved[0] >> 12) & 15u;
}
inline bool deflectable(const kja_npc_grant& g) {
    return (g.reserved[1] & 0x1000u) != 0;
}
inline unsigned interval(const kja_npc_grant& g) {
    return g.reserved[1] >> 16;
}
inline unsigned strafe_ms(const kja_npc_grant& g) {
    return g.reserved[3] & 65535u;
}
inline float cover_metres(const kja_npc_grant& g) {
    return float(g.reserved[3] >> 16) * .01f;
}
inline float speed(const kja_npc_grant& g) {
    return ranged(g) && g.reserved[2] >= 125 && g.reserved[2] <= 1500 ? g.reserved[2] * .001f : 1.f;
}
inline bool valid(const kja_npc_grant& g) {
    return ranged(g) && accuracy(g) <= 5 && cover(g) <= 100 && droid_family(g) <= Heavy &&
           kja_blaster::profile_ok(profile(g)) && interval(g) >= 250 && interval(g) <= 10000 && strafe_ms(g) <= 3000 &&
           cover_metres(g) >= .5f && cover_metres(g) <= 8.f;
}
inline void pack(kja_npc_grant& g, unsigned aim, unsigned use_cover, bool jump, kja_blaster::Profile p, bool deflect,
                 unsigned every, unsigned duration, unsigned radius_cm) {
    g.reserved[0] = GrantTag | aim | (use_cover << 4) | (jump ? 0x800u : 0);
    g.reserved[1] = p.simulation | (p.primary << 4) | (p.alternate << 8) | (deflect ? 0x1000u : 0) | (every << 16);
    g.reserved[2] = 1000;
    g.reserved[3] = duration | (radius_cm << 16);
}
inline unsigned mode_mask(const kja_npc_grant& g) {
    return (g.reserved[1] >> 12) & 14u;
}
inline bool supports(const kja_npc_grant& g, unsigned family) {
    const auto p = profile(g);
    const unsigned mask = mode_mask(g);
    return family == 0 || (mask ? ((mask & (1u << family)) != 0) : (family == p.primary || family == p.alternate));
}
inline unsigned charge(uint32_t w) {
    return (w >> 13) & 7u;
}
inline bool tagged(uint32_t w) {
    return (w & 0xffff0000u) == ShotTag && charge(w) <= 5 && (!charge(w) || (w & 255u) == kja_blaster::Power) &&
           (w & 255u) <= kja_blaster::Power && ((w >> 10) & 7u) != 0;
}
inline unsigned source_slot(uint32_t w) {
    return ((w >> 10) & 7u) - 1;
}
inline uint32_t metadata(unsigned slot, unsigned family, bool alt = false, bool reflected = false,
                         unsigned charge = 0) {
    return ShotTag | ((charge & 7u) << 13) | ((slot + 1) << 10) | family | (alt ? kja_blaster::Alt : 0) |
           (reflected ? kja_blaster::Reflected : 0);
}
// NPC source identity = source slot + full owner epoch in loadout_revision. An equipment change releases the grant and
// advances that epoch. attack_token carries deflector generation (0 for player), never a truncated ID. JA keeps a local
// shot token for gate/diagnostic caching.
inline bool request(const kja_cb_event& e, const kja_cb_k2& h, const kja_npc_grant* grants, uint64_t now, uint64_t freq,
                    kja_cb::DamageRequest& req) {
    if (!tagged(e.reserved) || e.kind != KJA_CB_BLASTER || e.hand > 1 || e.target == e.attacker ||
        h.entity_count > KJA_CB_ENTITIES || h.player_hp <= 0)
        return false;
    const auto& src = grants[source_slot(e.reserved)];
    if (!valid(src) || src.state != KJA_NPC_OWNED || src.hp <= 0 || src.owner_epoch != e.loadout_revision) return false;
    const auto& w = e.hand ? src.left : src.right;
    if (!kja_blaster::ranged(w.weapon_class)) return false;
    const bool reflected = (e.reserved & kja_blaster::Reflected) != 0;
    if (!reflected && e.attacker != src.object_id) return false;
    if (e.attacker == h.player_id) {
        if (!reflected || e.attack_token) return false;
    } else {
        bool actor = false;
        for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i) {
            const auto& a = grants[i];
            if (a.state == KJA_NPC_OWNED && a.object_id == e.attacker && a.generation == e.attack_token && a.hp > 0)
                actor = true;
        }
        if (!actor) return false;
    }
    const unsigned family = reflected ? 0 : (e.reserved & 255u);
    if (!reflected && !supports(src, family)) return false;
    if ((e.reserved & 255u) != family) return false;
    // Reuse CB01's field/time/loadout/target gates with a synthetic outgoing view.
    kja_loadout gear{};
    gear.tag = KJA_EQUIP_TAG;
    gear.flags = KJA_EQUIP_VALID;
    gear.player_id = h.player_id;
    gear.revision = e.loadout_revision;
    gear.right = src.right;
    gear.left = src.left;
    kja_cb_event probe = e;
    probe.attacker = h.player_id;
    kja_cb_k2 host = h;
    if (e.target == h.player_id) {
        if (e.target_generation) return false;
        probe.target = 0x7efffffeu;
        probe.target_generation = 1;
        host.entity_count = 1;
        host.entities[0] = {probe.target, 1, KJA_CB_ALIVE, KJA_W_NONE, {}, 0, .5f, 2.f, h.player_hp, 0};
    }
    if (!kja_cb::request(probe, host, gear, now, freq, req)) return false;
    req.attacker = e.attacker;
    req.target = e.target;
    req.ranged_family = family;
    req.source = reflected ? src.object_id : KJA_ITEM_NONE;
    return true;
}
}
