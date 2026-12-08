#pragma once
// Pure shared choices; no saved threat registry or native pointers.
#include <cstdint>
namespace kja_tamefeel {
constexpr uint32_t Grant = 1u << 18; // above TAME01 TargetOverride/AllyCreature, no wire layout change
constexpr uint32_t bucket(uint32_t id) {
    id = (id ^ (id >> 16)) * 0x85ebca6bu;
    id = (id ^ (id >> 13)) * 0xc2b2ae35u;
    return (id ^ (id >> 16)) % 100u;
}
constexpr bool on_player(uint32_t enemy, int share) {
    return bucket(enemy) < uint32_t(share);
}
// Troops before other hostiles; nearest first, then the one attacking the player, then stable id.
constexpr bool better(bool troop, float d2, bool attacking, uint32_t id, bool have, bool bt, float bd2, bool ba,
                      uint32_t bid) {
    return !have || (troop != bt ? troop : (d2 != bd2 ? d2 < bd2 : (attacking != ba ? attacking : id < bid)));
}
constexpr bool attack_committed(uint16_t state) {
    return state >= 1 && state <= 5;
} // Tell..Chain
constexpr int scaled(int value, int milli) {
    return value < 0                                       ? value
           : (int64_t(value) * milli + 500) / 1000 > 32767 ? 32767
                                                           : int((int64_t(value) * milli + 500) / 1000);
}
}
