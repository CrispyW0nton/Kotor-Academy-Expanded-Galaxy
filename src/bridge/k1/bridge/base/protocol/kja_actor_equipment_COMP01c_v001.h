#pragma once
// Actor-bound equipment routing. No new mapping or ABI changes. Player: EQ12 on v1. NPC: right/left/revision on its
// npc.v2 grant, protected by {object_id,generation,owner_epoch}. Never synthesize v1 from an NPC grant.
#include "kja_npc_shared_ENEMY01_v002.h"
namespace kja_actor_equipment {
inline bool player_entity(int number) {
    return number == 0;
}
inline bool publish_player(kja_k2_block& output, kja_loadout next, uint32_t controlled) {
    if (controlled == KJA_ITEM_NONE || next.player_id != controlled) return false;
    kja_loadout old{};
    kja_get_loadout(&output, &old);
    next.revision = old.revision;
    if (memcmp(&old, &next, sizeof(next)) && ++next.revision == 0) ++next.revision;
    kja_put_loadout(&output, &next);
    return true;
}
inline bool publish_slot(kja_npc_grant& g, const kja_loadout& e, uint32_t controlled) {
    if (g.object_id == controlled || e.player_id != g.object_id || !kja_valid_loadout(&e) || !g.owner_epoch ||
        !g.generation)
        return false;
    if (!g.loadout_revision || memcmp(&g.right, &e.right, sizeof(g.right)) || memcmp(&g.left, &e.left, sizeof(g.left)))
        if (++g.loadout_revision == 0) ++g.loadout_revision;
    g.right = e.right;
    g.left = e.left;
    return true;
}
inline bool slot_entity(int entity, const kja_npc_grant& g, uint32_t id, uint32_t generation, uint32_t epoch) {
    return entity > 0 && g.object_id == id && g.generation == generation && g.owner_epoch == epoch &&
           (g.state == KJA_NPC_GRANTING || g.state == KJA_NPC_OWNED || g.state == KJA_NPC_HOLD);
}
// Compare authoritative content, never the transient JA weapon (INPUT02 uses WP_NONE while holstered).
// Revision/form/seed-only updates do not re-equip.
inline bool equipment_changed(const kja_loadout& a, const kja_loadout& b) {
    return a.player_id != b.player_id || a.gender != b.gender || memcmp(&a.right, &b.right, sizeof(a.right)) ||
           memcmp(&a.left, &b.left, sizeof(a.left));
}
}
