#pragma once
//  GPL-2.0-only. Generated from DROID_PROFILES_v003.json; source-only opt-in.
//  ENEMY01 grant size/layout stays frozen. On DROIDAI13S machine ranged grants only,
//  reserved[2]: tag D513 (high 16), profile 13..15, tier 11..12, movement permille 0..10.
//  Old ENEMY02 readers see speed=1; both peers must opt in. No damage/defense field is reused.
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>
#include "hkai01_policy_v001.h"
namespace kja_d13 {
constexpr uint32_t Tag = 0xd5130000u;
constexpr uint32_t Droid02Tag = 0xd5170000u;
// HK50AI01 uses three reserved high-word values on an existing HK profile only. Wire layout, movement permille and
// ordinary DROIDAI13S words remain stable.
enum class HkStage : unsigned { none, peragus, polar, veteran };

struct Profile {
    unsigned code;
    const char* name;
    unsigned ranged;
    float range_m, band_m, move_mps, turn_dps;
    unsigned stance_ms, burst, cooldown_ms;
    float spacing_m, push_scale;
};
struct Row {
    unsigned row;
    const char* label;
    unsigned profile;
};
struct Tier {
    int settle_ms, gap_ms;
    unsigned burst_add;
    float cooldown_scale;
};
static const Profile Profiles[] = {
    {1u, "war_heavy", 2u, 10.0f, 3.0f, 1.5f, 90.0f, 2200u, 5u, 1000u, 2.5f, 0.05f},
    {2u, "assault_heavy", 2u, 9.0f, 2.5f, 1.7f, 105.0f, 1900u, 4u, 1000u, 2.5f, 0.08f},
    {3u, "sentry_mobile", 3u, 8.0f, 2.5f, 2.1f, 120.0f, 1500u, 3u, 1050u, 2.0f, 0.55f},
    {4u, "hk_ranged", 1u, 12.0f, 3.0f, 1.7f, 150.0f, 1700u, 3u, 1000u, 2.5f, 0.35f},
    {5u, "probe_mobile", 3u, 8.0f, 2.5f, 2.2f, 120.0f, 1400u, 3u, 1100u, 2.0f, 0.65f},
    {6u, "tank_heavy", 2u, 9.0f, 3.0f, 0.9f, 75.0f, 2400u, 5u, 1100u, 3.0f, 0.025f},
    {7u, "mining", 1u, 6.0f, 2.0f, 1.2f, 75.0f, 3000u, 1u, 2200u, 2.0f, 0.40f},
};
static const Row Rows[] = {
    {66u, "Droid_War_01", 1u},    {236u, "Droid_War_02", 1u},       {237u, "Droid_War_03", 1u},
    {238u, "Droid_War_04", 1u},   {239u, "Droid_War_05", 1u},       {56u, "Droid_Assassin", 2u},
    {59u, "Droid_Mark_Four", 2u}, {60u, "Droid_Mark_One", 2u},      {489u, "Droid_Telos_Military", 2u},
    {64u, "Droid_Sentry", 3u},    {490u, "Droid_Telos_Sentry", 3u}, {538u, "Droid_NPC_hk50", 4u},
    {539u, "Droid_NPC_hk51", 4u}, {62u, "Droid_Probe", 5u},         {571u, "Droid_SensorBall", 5u},
    {557u, "Droid_Tank", 6u},
};
static const Tier Tiers[] = {
    {500, 400, 0u, 1.15f},
    {400, 350, 0u, 1.0f},
    {300, 300, 1u, 0.9f},
};
inline bool same(const char* a, const char* b) {
    if (!a || !b) return false;
    for (; *a && *b; ++a, ++b) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return false;
    }
    return !*a && !*b;
}
inline const Profile* profile(unsigned code) {
    for (const auto& p : Profiles)
        if (p.code == code) return &p;
    return nullptr;
}
inline const Profile* select(unsigned row, const char* label) {
    for (const auto& r : Rows)
        if (r.row == row && same(label, r.label)) return profile(r.profile);
    return nullptr;
}
inline unsigned tier(unsigned plan_accuracy) {
    return plan_accuracy <= 2 ? 1u : plan_accuracy <= 3 ? 2u : 3u;
}
inline const Tier& skill(unsigned t) {
    return Tiers[t < 1 ? 0 : t > 3 ? 2 : t - 1];
}
inline unsigned code(uint32_t w) {
    return (w >> 13) & 7u;
}
inline unsigned tier_word(uint32_t w) {
    return (w >> 11) & 3u;
}
inline HkStage hk_stage(uint32_t w) {
    const unsigned marker = w >> 16;
    if (kja_hkai01::tagged(w)) return HkStage(marker - kja_hkai01::first_stage + 1);
    if (code(w) != 4u || tier_word(w) < 1u || tier_word(w) > 3u || marker <= 0xd513u || marker > 0xd516u)
        return HkStage::none;
    return HkStage(marker - 0xd513u);
}
inline uint32_t hk_stamp(uint32_t w, HkStage stage) {
    if (stage == HkStage::none || unsigned(stage) > unsigned(HkStage::veteran) || (w & 0xffff0000u) != Tag ||
        code(w) != 4u || tier_word(w) < 1u || tier_word(w) > 3u)
        return w;
    return (w & 0xffffu) | ((0xd513u + unsigned(stage)) << 16);
}
// Only stock K2 hand ordnance. No stun, poison, cryo or adhesive on an HK grant.
inline bool hk_grenade(HkStage stage, unsigned spell, bool hk51 = false) {
    if (stage == HkStage::none) return true;          // existing non-HK dispatcher owns its own list
    if (stage == HkStage::polar) return spell == 91u; // sonic
    if (stage != HkStage::veteran) return false;
    return spell == 89u || spell == 91u || spell == (hk51 ? 94u : 87u); // thermal, sonic, HK-51 fire or HK-50 frag
}
struct HkOrdnanceClock {
    uint64_t last = 0, remaining = 0;
    void frame(uint64_t now, bool running) {
        if (!running) {
            last = 0;
            return;
        }
        if (last && now >= last) {
            const auto elapsed = std::min(uint64_t(150), now - last);
            remaining -= std::min(remaining, elapsed);
        }
        last = now;
    }
    bool ready() const { return remaining == 0; }
    void offered(uint64_t maximum_flight_ms) { remaining = maximum_flight_ms + 6000u; }
};
inline bool droid02(uint32_t w) {
    const unsigned c = code(w);
    return (w & 0xffff0000u) == Droid02Tag && (c == 1 || c == 2 || c == 3 || c == 5 || c == 7) && tier_word(w) >= 1 &&
           tier_word(w) <= 3;
}
inline bool tagged(uint32_t w) {
    if (droid02(w)) return true;
    return ((w & 0xffff0000u) == Tag || hk_stage(w) != HkStage::none) && code(w) != 7u && profile(code(w)) &&
           tier_word(w) >= 1 && tier_word(w) <= 3;
}
inline uint32_t droid02_stamp(uint32_t word) {
    const uint32_t offered = Droid02Tag | (word & 0xffffu);
    return (word & 0xffff0000u) == Tag && droid02(offered) ? offered : word;
}
inline uint32_t stamp(uint32_t speed, unsigned c, unsigned t) {
    return profile(c) && t >= 1 && t <= 3 ? Tag | (c << 13) | (t << 11) | (speed & 2047u) : speed;
}
inline uint32_t respeed(uint32_t old, unsigned speed) {
    return tagged(old) ? (old & ~2047u) | (std::min(1500u, std::max(125u, speed))) : speed;
}
inline float speed(uint32_t w, float legacy) {
    const unsigned v = w & 2047u;
    return tagged(w) && v >= 125 && v <= 1500 ? float(v) * .001f : legacy;
}
inline float push_distance(const Profile& p, float normal_m) {
    return normal_m * p.push_scale;
}
} // kja_d13
