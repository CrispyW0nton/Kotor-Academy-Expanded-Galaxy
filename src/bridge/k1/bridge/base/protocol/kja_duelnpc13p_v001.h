#pragma once
// Value-only helpers; no ABI change. Contact-start mode uses Cfg.actors for a full-Key NPC hostility matrix. Bit 31
// tags a row, bits 16..23 index the other rows. No unkeyed faction or party guess is ever an authority grant.
#include <cstdint>
#include <cmath>
namespace kja_duelnpc13p {
constexpr unsigned MaxPairs = 1, HostileShift = 16;
constexpr uint32_t MatrixTag = 0x80000000u;
template <class C, class K> bool hostile(const C& c, const K& a, const K& b) {
    if (!c.npc_pairs || !c.contact_start || a == b) return false;
    for (unsigned i = 0; i < c.count && i < 8; ++i)
        if (c.actors[i].key == a && (c.actors[i].flags & MatrixTag))
            for (unsigned j = 0; j < c.count && j < 8; ++j)
                if (c.actors[j].key == b) return (c.actors[i].flags & (1u << (HostileShift + j))) != 0;
    return false;
}
template <class Q> bool npc(const Q& q, uint32_t player) {
    return q.side[0].key.id && q.side[1].key.id && q.side[0].key.id != player && q.side[1].key.id != player;
}
template <class Q> bool includes(const Q& q, uint32_t id) {
    return id && (q.side[0].key.id == id || q.side[1].key.id == id);
}
// O(1) backpressure: neither queued requests nor waits are introduced into AI/combat.
inline const char* capacity(bool pending, bool overlap) {
    return pending ? (overlap ? "npc_busy" : "npc_limit") : nullptr;
}
inline bool range_ok(float d2a, float d2b, float units, float metres) {
    return std::isfinite(units) && units > 0 && std::isfinite(metres) && metres > 0 && std::isfinite(d2a) &&
           std::isfinite(d2b) && d2a >= 0 && d2b >= 0 && d2a <= units * units * metres * metres &&
           d2b <= units * units * metres * metres;
}
}
