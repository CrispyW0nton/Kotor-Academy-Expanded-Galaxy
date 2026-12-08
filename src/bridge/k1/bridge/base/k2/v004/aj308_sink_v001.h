#pragma once
#include "aj308_authority_v001.h"

namespace aj308_sink {
struct Request {
    uint32_t slot, session, world, area, player, attacker, target, generation, owner, item, token;
    aj308::Witness admitted{};
};
// A producer must supply distinct NPC and CB01 sessions, the simulation deadline, a live target read, and an
// acknowledged native drain. Unbound readers always refuse. Only this CB01 sink may spend a committed swing.
using Read = bool (*)(const Request&, aj308::Witness&, aj308::Seat*&);
inline Read read = nullptr;
inline bool requested = false;
enum class Stage { admit, roll, effect };
inline bool check(Request& e, Stage stage, uintptr_t attacker = 0, uintptr_t target = 0) {
    if (!requested || !read) return false;
    aj308::Witness w{};
    aj308::Seat* lease = nullptr;
    if (!read(e, w, lease) || !lease || w.slot != e.slot || w.cbSession != e.session || w.caster.world != e.world ||
        w.caster.area != e.area || w.player != e.player || w.actor != e.attacker || w.target != e.target ||
        w.targetGen != e.generation || w.seatEpoch != e.owner || w.sword != e.item || !lease->quiet(w) ||
        !lease->swings.current(w))
        return false;
    if (stage == Stage::admit) {
        if (e.token <= lease->swings.high) return false;
        e.admitted = w;
        return true;
    }
    if (!e.admitted.sameLease(w) || w.targetBody != e.admitted.targetBody || w.body != attacker ||
        w.targetBody != target)
        return false;
    if (stage == Stage::effect) return e.token && lease->swings.high == e.token;
    return lease->swings.reserve(w, e.token);
}
} // namespace aj308_sink
