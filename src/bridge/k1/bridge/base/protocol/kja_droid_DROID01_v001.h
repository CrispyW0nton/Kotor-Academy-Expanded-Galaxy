#pragma once
#include "kja_npc_core_ENEMY01_v002.h"
#include <algorithm>
// DROID01 pure policies; no ABI/layout changes and no appearance row constants.
namespace kja_droid {
inline void body_policy(unsigned mode, bool mapped, bool require_map, bool global_transform, bool& use_map,
                        bool& allow_transform) {
    use_map = mode != 1 && mapped;
    allow_transform = mode != 0 || global_transform || !require_map;
}
struct Priority {
    uint32_t id = KJA_ITEM_NONE;
    float distance = 0;
    bool ally = false;
};
inline bool before(const Priority& a, const Priority& b) {
    if (a.ally != b.ally) return a.ally;
    if (a.distance != b.distance) return a.distance < b.distance;
    return a.id < b.id;
}
// Never evict allies, a held/casting body, or a slot still in a handshake. At most one release may be outstanding. A
// new ally outranks every hostile; hostile replacement requires dwell time plus a configurable distance margin.
inline int victim(const kja_npc_core::Owner& owner, const Priority* p, const bool* casting, int cap,
                  const Priority& candidate, uint64_t now, uint32_t dwell, float margin) {
    if (!std::isfinite(candidate.distance)) return -1;
    int worst = -1;
    for (int i = 0; i < cap; ++i) {
        const auto& s = owner.slot[i];
        if (s.state == KJA_NPC_GRANTING || s.state == KJA_NPC_RELEASING) return -1;
        if (s.state != KJA_NPC_OWNED || p[i].ally || casting[i] || !std::isfinite(p[i].distance)) continue;
        if (!candidate.ally && (now < s.since_ms || now - s.since_ms < dwell)) continue;
        if (worst < 0 || before(p[worst], p[i])) worst = i;
    }
    return worst >= 0 && (candidate.ally || candidate.distance + margin < p[worst].distance) ? worst : -1;
}
// Native item action IDs are executable contracts, not mod table row IDs.
inline bool item_head(uint32_t head) {
    return head == 0x2e;
}
inline bool fire_identity(uint32_t state, bool transform, bool held, uint32_t epoch, uint32_t event_epoch,
                          uint32_t item, uint32_t event_item) {
    return state == KJA_NPC_OWNED && transform && !held && epoch == event_epoch && item == event_item;
}
// Native firing presentation uses the event's actual hand, matching ENEMY02/VFX ownership. Empty, melee, stale or
// mismatched item identities can never start a native firing clip.
inline bool fire_weapon_identity(uint32_t state, bool transform, bool held, const kja_npc_grant& grant, bool left,
                                 uint32_t event_epoch, uint32_t event_item, uint32_t event_base, uint32_t event_class) {
    const auto& weapon = left ? grant.left : grant.right;
    return weapon.object_id != KJA_ITEM_NONE && weapon.base_item != KJA_BASE_NONE &&
           weapon.weapon_class >= KJA_W_PISTOL && weapon.weapon_class <= KJA_W_HEAVY &&
           weapon.base_item == event_base && weapon.weapon_class == event_class &&
           fire_identity(state, transform, held, grant.owner_epoch, event_epoch, weapon.object_id, event_item);
}
}
