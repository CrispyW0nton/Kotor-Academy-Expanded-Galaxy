#pragma once
// Copy of creature_toughness_TOUGH01_v001.h plus.
//  * Any other base is refused (unchanged rule: a saved / reacquired / foreign pool never compounds or refills).
// Size classes use KNOCK's adult profile list. HP is K2-owned; no damage calculation changes.
#include "../../protocol/kja_creature_CREATURE02_v001.h"
#include <algorithm>
#include <initializer_list>
namespace kja_tough01 {
enum Size { Small, Medium, Large, Huge };
struct Config {
    bool enabled = true;
    int percent[4]{100, 120, 175, 225};
    int huge_min = 160;
};
struct Row {
    unsigned profile;
    Size size;
    int original_base;
};
// HitPoints (base HP), not the stale serialized MaxHitPoints field. Exact installed KJA donor UTCs.
inline constexpr Row rows[]{
    {KJA_CR_P_BOMA_YOUNG, Medium, 70}, {KJA_CR_P_ZAKKEG, Large, 70},  {KJA_CR_P_ZAKKEG, Large, 264},
    {KJA_CR_P_BOMA, Large, 70},        {KJA_CR_P_DREXL, Large, 60},   {KJA_CR_P_RANCOR, Huge, 210},
    {KJA_CR_P_OBERON, Huge, 210},      {KJA_CR_P_BORHEK, Huge, 70},   {KJA_CR_P_DREXL_ALPHA, Huge, 60},
    {KJA_CR_P_OBERON135, Huge, 210},   {KJA_CR_P_OBERON_F, Huge, 210}};
inline const Row* row(unsigned p) {
    for (const auto& r : rows)
        if (r.profile == p) return &r;
    return nullptr;
}
inline Size size(unsigned p) {
    const auto* r = row(p);
    return r ? r->size : Small;
}
struct Change {
    bool change = false;
    int base = 0, current = 0, maximum = 0;
};
inline Change plan(const Config& c, const Row& r, int base, int current, int maximum) {
    Change out{};
    if (base <= 0 || current <= 0 || maximum <= 0 || maximum > 32767 || current > 32767) return out;
    const int pct = c.percent[r.size];
    if (pct < 100 || pct > 300 || c.huge_min < 0 || c.huge_min > 10000) return out;
    const int scaled = std::max((r.original_base * pct + 99) / 100, r.size == Huge ? c.huge_min : 0);
    const int from = c.enabled ? r.original_base : scaled, to = c.enabled ? scaled : r.original_base;
    if (base != from || from == to) return out; // saved/reacquired pools cannot compound or refill
    const int delta = to - from;
    if (to <= 0 || to > 30000 || maximum + delta <= 0 || maximum + delta > 32767 || current + delta > 32767) return out;
    out.change = true;
    out.base = to;
    out.maximum = maximum + delta;
    out.current = std::max(1, current + delta);
    return out;
}
// The donor row whose original (enabled) or scaled (rollback) base equals the live base; nullptr = no row (refused).
inline const Row* row_for(const Config& c, unsigned p, int base) {
    for (const auto& r : rows) {
        if (r.profile != p) continue;
        const int pct = c.percent[r.size];
        const int scaled = std::max((r.original_base * pct + 99) / 100, r.size == Huge ? c.huge_min : 0);
        if (base == (c.enabled ? r.original_base : scaled)) return &r;
    }
    return nullptr;
}
}
