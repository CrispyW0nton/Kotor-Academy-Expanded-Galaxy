#pragma once
#include <cstdint>

namespace aj328 {
constexpr uint32_t contact = 0xa3280001u;
constexpr unsigned maxTargets = 64;
struct Target {
    uint32_t id, generation;
};
struct Row {
    uint32_t caster, actor, ticket, epoch, player, stamp;
    float x, y, z, yaw;
    uint32_t session;
};
struct Snapshot {
    Row rows[16];
    Target allowed[maxTargets];
    uint32_t incoming[2];
};
struct Echo {
    uint32_t session, epoch, caster, actor, ticket, stamp, alive;
};
inline bool current(const Row& r, uint32_t session, uint32_t epoch, uint32_t player, uint32_t now) {
    return r.ticket && r.actor && r.actor != player && session && r.session == session && epoch && r.epoch == epoch &&
           player && r.player == player && r.caster == player && now - r.stamp <= 700;
}
inline bool matches(const Row& r, const Echo& e) {
    return e.session == r.session && e.epoch == r.epoch && e.caster == r.caster && e.actor == r.actor &&
           e.ticket == r.ticket;
}
inline bool allowed(const Snapshot& s, uint32_t id, uint32_t gen) {
    if (!id || !gen) return false;
    for (const auto& t : s.allowed)
        if (t.id == id && t.generation == gen) return true;
    return false;
}
inline bool hostileToCaster(const Snapshot& s, uint32_t id, uint32_t gen) {
    for (unsigned i = 0; i < maxTargets; ++i)
        if (id && gen && s.allowed[i].id == id && s.allowed[i].generation == gen)
            return (s.incoming[i / 32] & (1u << (i % 32))) != 0;
    return false;
}
struct Spend {
    uint32_t ticket = 0, high = 0;
    bool accept(uint32_t cast, uint32_t token, bool commit) {
        if (!cast || !token || cast < ticket || (cast == ticket && token <= high)) return false;
        if (commit) {
            ticket = cast;
            high = token;
        }
        return true;
    }
};
struct Claim {
    uint32_t session, ticket, token, caster, target, generation, epoch;
    uint64_t qpc;
    uintptr_t victim = 0;
};
enum Stage { inspect, spend, dispatch, effect };
inline bool (*validate)(Claim&, Stage, uintptr_t, uintptr_t) = nullptr;
}
