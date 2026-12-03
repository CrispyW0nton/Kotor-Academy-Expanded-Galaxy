#pragma once
#include "../../protocol/kja_npc_shared_ENEMY01_v002.h"

namespace kja_enemy_ownership {
inline bool peer_live(const kja_npc_ja& peer, uint32_t session, uint32_t host,
                      uint64_t now, uint64_t freq) {
    return session && host && peer.producer_session == session &&
        peer.player.reserved == host && (peer.flags & KJA_NPC_J_ACTIVE) &&
        !(peer.flags & KJA_NPC_J_SELFTEST) && kja_npc::fresh(peer.qpc, now, freq);
}

inline bool seat_live(const kja_npc_grant& seat, const kja_npc_status& status,
                      uint32_t actor, uint32_t generation, uint64_t now, uint64_t freq) {
    return actor && actor != KJA_ITEM_NONE && generation && seat.owner_epoch &&
        seat.state == KJA_NPC_OWNED && seat.object_id == actor && seat.generation == generation &&
        status.state == KJA_NPC_JA_ACTIVE && status.entity && kja_npc::echoes(status, seat) &&
        kja_npc::fresh(status.qpc, now, freq);
}

struct Witness {
    uint32_t actor = 0, generation = 0, epoch = 0, host = 0, session = 0;
    int slot = -1;
    bool live() const {
        return slot >= 0 && unsigned(slot) < KJA_NPC_SLOTS &&
            actor && actor != KJA_ITEM_NONE && generation && epoch && host && session;
    }
};

struct Audit {
    uint64_t total = 0, orphan = 0;

    bool record(bool suppressed, uint32_t actor, const Witness& seat) {
        if (!suppressed) return false;
        ++total;
        if (seat.live() && seat.actor == actor) return true;
        ++orphan;
        return false;
    }
};
} // namespace kja_enemy_ownership
