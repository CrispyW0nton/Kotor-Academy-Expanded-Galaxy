#pragma once
#include "enemy_ownership_policy_ENEMYAIFIX02_v001.h"

namespace hkactive181 {
inline bool current(const kja_npc_ja& peer, const kja_npc_grant& seat, const kja_npc_status& status, uint32_t session,
                    uint32_t host, uint32_t actor, uint32_t generation, uint32_t epoch, uint64_t tell, uint64_t now,
                    uint64_t frequency) {
    // Calo status is written with the parent NPC publication's QPC. A later main publication can revoke the old cue
    // even while it would be fresh.
    return seat.owner_epoch == epoch && tell >= status.qpc && tell <= now &&
           kja_enemy_ownership::peer_live(peer, session, host, now, frequency) &&
           kja_enemy_ownership::seat_live(seat, status, actor, generation, now, frequency);
}
}
