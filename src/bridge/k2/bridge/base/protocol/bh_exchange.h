// Cooperative source-built game exchange. The owning process initializes an encounter for its active creature.
#pragma once
#include <cstdint>
namespace bhwire {
enum Phase { Idle, Requested, Scheduled, Granted, Fired, Denied };
enum { Flame = 3, Bolt = 4, Rocket = 5, WristMask = (1 << Flame) | (1 << Bolt) | (1 << Rocket), MaxContacts = 64 };
struct Hit {
    DWORD target, generation;
};
enum { BoltMiss = 1, BoltHit, BoltDeflected, BoltReflected };
struct BoltReport {
    DWORD seq, target, generation, outcome;
    LONG natural, bonus, defense, hpLost;
};
struct FlameLive {
    DWORD pose, item, beat, stop, tick, last, input, context;
};
struct Exchange {
    DWORD pid, actor, epoch, area, profile, seq, kind, phase, stamp;
    DWORD written, read;
    DWORD rocketMode, rocketItem, rocketTerminal, rocketEdgeLow, rocketEdgeHigh;
    Hit contacts[MaxContacts];
    BoltReport bolt;
    DWORD seenBolt;
    FlameLive live;
};
inline uint64_t rocketEdge(const Exchange& e) {
    return (uint64_t(e.rocketEdgeHigh) << 32) | e.rocketEdgeLow;
}
inline bool wrist(DWORD gear) {
    return gear == Flame || gear == Bolt || gear == Rocket;
}
inline bool payable(const Pools& p, DWORD kind) {
    return valid(p) && p.recovery <= 0 &&
           (kind == Bolt || (kind == Flame && !p.exhausted && p.fuel >= 20.f) || kind == Rocket);
}
inline bool sameEncounter(const Exchange& e, const Ledger& b) {
    return e.pid == b.pid && e.actor == b.actor && e.epoch == b.epoch && e.area == b.area && e.profile == b.profile;
}
inline void cancelUnfired(Exchange& e, const Ledger& b, DWORD ticket, DWORD gear) {
    if (ticket && sameEncounter(e, b) && e.seq == ticket && e.kind == gear &&
        (e.phase == Requested || e.phase == Scheduled || e.phase == Granted))
        e.phase = Denied;
}
inline void resetExchange(Exchange& e, const Ledger& b) {
    if (sameEncounter(e, b)) return;
    memset(&e, 0, sizeof e);
    e.pid = b.pid;
    e.actor = b.actor;
    e.epoch = b.epoch;
    e.area = b.area;
    e.profile = b.profile;
}
inline DWORD ask(Exchange& e, const Ledger& b, DWORD kind, DWORD now) {
    if (!wrist(kind) || !(b.mask & (1u << kind)) || !payable(b.pools, kind)) return 0;
    if (e.phase != Idle && e.phase != Denied && (e.phase != Fired || e.read != e.written || now - e.stamp < 2500))
        return 0;
    if (e.seq == 0xffffffffUL) return 0;
    e.live = {};
    ++e.seq;
    e.kind = kind;
    e.phase = Requested;
    e.stamp = now;
    e.written = e.read = 0;
    e.rocketMode = e.rocketItem = e.rocketTerminal = e.rocketEdgeLow = e.rocketEdgeHigh = 0;
    return e.seq;
}
inline bool addHit(Exchange& e, DWORD ticket, DWORD id, DWORD generation) {
    if ((e.kind == Bolt && e.written) || e.seq != ticket || e.phase != Fired || id == 0x7f000000UL ||
        e.written >= MaxContacts)
        return false;
    for (DWORD i = 0; i < e.written; ++i)
        if (e.contacts[i].target == id) return false;
    e.contacts[e.written].target = id;
    e.contacts[e.written++].generation = generation;
    return true;
}
}
