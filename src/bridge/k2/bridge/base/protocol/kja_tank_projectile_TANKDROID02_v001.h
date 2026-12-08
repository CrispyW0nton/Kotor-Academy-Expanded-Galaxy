#pragma once

#include <stdint.h>

namespace kja_tank02 {
enum class Fire : uint8_t { None, Burst, Lob, Salvo };

constexpr uint32_t Release = 1u << 4;
constexpr uint32_t Impact = 1u << 5;
constexpr uint32_t ImpactMask = Release | Impact;
constexpr uint32_t VfxTag = 0xe202d201u; // dedicated, never interpreted as a player or trooper mode
constexpr unsigned ImpactKeyBit = 8;     // separate from the three CREATURE02 release beats
constexpr int BoltLifeMs = 600;
constexpr int BombLifeMs = 1250;
constexpr int BombWarningMs = 650;
constexpr float BombFlightSeconds = 1.00f;
constexpr float BombRadiusMetres = 2.35f;
constexpr float BombFollowupOffsetMetres = 2.0f;
constexpr float BombKnockbackUnits = 92.0f;
constexpr float BombKnockbackUp = 22.0f;
constexpr float CoverRangeMetres = 10.0f;
constexpr float SalvoRangeMetres = 8.0f;

inline bool bomb(Fire fire) {
    return fire == Fire::Lob || fire == Fire::Salvo;
}
inline int life_ms(Fire fire) {
    return bomb(fire) ? BombLifeMs : BoltLifeMs;
}
inline bool live_age(Fire fire, double elapsed_ms) {
    return elapsed_ms >= (bomb(fire) ? BombWarningMs : 0) && elapsed_ms <= life_ms(fire);
}

inline int damage_cap(Fire fire, int difficulty) {
    const int tier = difficulty <= 0 ? 0 : difficulty >= 2 ? 2 : 1;
    return bomb(fire) ? 6 + 2 * tier : 3 + tier;
}

// K2 has already applied native difficulty, shields, resistance and immunities. Preserve absent channels and total
// zero. The effect formatter supplies the total in slot 14.
inline int cap_damage(int16_t types[15], int total, int cap) {
    if (total <= cap) return total;
    int weight = 0;
    for (int i = 0; i < 14; ++i) {
        if (types[i] > 0) weight += types[i];
    }
    int allocated = 0, cumulative = 0;
    for (int i = 0; i < 14; ++i) {
        if (types[i] <= 0) continue;
        cumulative += types[i];
        const int share = cumulative * cap / weight;
        types[i] = int16_t(share - allocated);
        allocated = share;
    }
    return cap;
}
} // namespace kja_tank02
