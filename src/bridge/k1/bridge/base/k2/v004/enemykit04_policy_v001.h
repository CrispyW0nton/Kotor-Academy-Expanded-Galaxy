#pragma once
#include <cstdint>

namespace kja_enemykit04 {
enum class Body { unknown, humanoid, creature, other_droid, hk47, hk50, hk51 };
enum class Role { ordinary, soldier, thug, mandalorian, bounty, heavy, grenadier };
enum class Denial { none, force, hk, body_unknown, creature, droid };

constexpr bool hk(Body b) { return b == Body::hk47 || b == Body::hk50 || b == Body::hk51; }
constexpr bool force_class(unsigned row) {
    return (row >= 3 && row <= 5) || (row >= 11 && row <= 17);
}
constexpr bool droid_class(unsigned row) { return row == 6 || row == 7; }

// Effective hosted spell tables use K2 numbering on both V115 products.
// 271-273 are Wookiee Rage. Forms/feat/item use are separate from learned Force.
constexpr bool force_spell(unsigned row) {
    return row == 4 || (row >= 6 && row <= 20) || (row >= 22 && row <= 38) ||
           (row >= 40 && row <= 50) || (row >= 133 && row <= 184) ||
           row == 200 || row == 201 || row == 269 || row == 270 || row == 283 ||
           (row >= 285 && row <= 298) || (row >= 302 && row <= 316);
}

constexpr Denial grenade(Body body, bool force) {
    if (hk(body)) return Denial::hk;
    if (force) return Denial::force;
    switch (body) {
    case Body::humanoid: return Denial::none;
    case Body::other_droid: return Denial::droid;
    case Body::creature: return Denial::creature;
    default: return Denial::body_unknown;
    }
}

struct Rates {
    unsigned ordinary = 30, soldier = 40, thug = 30, mandalorian = 45;
    unsigned bounty = 45, heavy = 50, grenadier = 55;
    unsigned level_step = 5, skill_step = 5, maximum = 65;
};

constexpr unsigned chance(const Rates& rates, Role role, int level, int skill) {
    const unsigned values[] = {rates.ordinary, rates.soldier, rates.thug, rates.mandalorian,
                               rates.bounty, rates.heavy, rates.grenadier};
    const int level_band = level >= 14 ? 1 : level <= 4 ? -1 : 0;
    const int skill_band = skill >= 2 ? 1 : skill <= 0 ? -1 : 0;
    const int result = int(values[unsigned(role)]) + level_band * int(rates.level_step) +
                       skill_band * int(rates.skill_step);
    return result <= 0 ? 0u : unsigned(result) > rates.maximum ? rates.maximum : unsigned(result);
}

constexpr unsigned roll(uint32_t actor, uint32_t generation, uint32_t area) {
    uint32_t value = actor ^ (generation * 0x9e3779b9u) ^ (area * 0x85ebca6bu);
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    value ^= value >> 16;
    return value % 100;
}

struct Item { const char* resref; unsigned base, spell; };
constexpr Item launcher(Body body, bool k1) {
    if (body == Body::hk51) return {k1 ? "g_i_drdutldev007" : "d_device_07", 76, 121};
    if (hk(body)) return {k1 ? "g_i_drdutldev006" : "d_device_03", 76, 120};
    return {nullptr, 0, 0};
}

struct Supply { Item item; unsigned count; };
constexpr Supply supply(Role role, bool droid_party, unsigned variant) {
    const unsigned count = role == Role::bounty || role == Role::heavy || role == Role::grenadier ? 2u : 1u;
    if (droid_party && variant < 50) return {{"g_w_iongren01", 34, 95}, count};
    if (role == Role::bounty)
        return variant % 2 ? Supply{{"g_w_sonicgren01", 30, 91}, count}
                           : Supply{{"g_w_stungren01", 26, 88}, count};
    return {{"g_w_fraggren01", 25, 87}, count};
}
}
