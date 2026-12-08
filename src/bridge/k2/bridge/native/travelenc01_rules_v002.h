//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "spaceopen01_rules_v001.h"
#include "travelenc01_tuning_v002.h"

namespace travelenc01 {
inline unsigned sample(unsigned seed, unsigned domain, unsigned bound) {
    return so01::mixed(seed ^ domain) % bound;
}

inline int tripChance(const Chance& rule, int misses, unsigned seed) {
    const int variation = static_cast<int>(sample(seed, 0x9b301f26u, 2u * rule.spread + 1)) - rule.spread;
    const int odds = rule.base + rule.growth * misses + variation;
    return odds < rule.floor ? rule.floor : odds > rule.cap ? rule.cap : odds;
}

inline bool hits(int percent, unsigned seed) {
    return sample(seed, 0x813e792bu, 100) < static_cast<unsigned>(percent);
}

inline bool hunterRoll(unsigned seed) {
    return semiBossEnabled && sample(seed, 0x0fac31a5u, 100) < semiBossPercent;
}

inline so01::Encounter contact(so01::Campaign campaign, unsigned seed, int level, bool hunter) {
    auto wave = so01::encounter(campaign, seed, level, so01::Roll::forced);
    if (campaign == so01::Campaign::k2)
        wave.faction =
            sample(seed, 0x64b37fd0u, 100) < k2HunterWingPercent ? so01::Faction::pirates : so01::Faction::exchange;
    if (hunter) wave.count = 1;
    return wave;
}

inline const char* hunterAlias(so01::Faction faction) {
    switch (faction) {
        case so01::Faction::sith: return "sb_te01_sith";
        case so01::Faction::exchange: return "sb_te01_exchange";
        default: return "sb_te01_hunter";
    }
}

inline const char* hunterHud(so01::Faction faction, bool telegraph) {
    switch (faction) {
        case so01::Faction::sith: return telegraph ? "MALAK'S PURSUER  /  BURST INCOMING" : "MALAK'S PURSUER";
        case so01::Faction::exchange: return telegraph ? "ENFORCER KRAIL  /  BURST INCOMING" : "ENFORCER KRAIL";
        default: return telegraph ? "VEXA RELL  /  BURST INCOMING" : "VEXA RELL";
    }
}

inline bool hunterTell(int elapsed) {
    return elapsed >= 0 && elapsed % hunterPeriodMs < hunterTellMs;
}

inline bool hunterFire(int elapsed) {
    if (elapsed < 0) return false;
    const int phase = elapsed % hunterPeriodMs;
    return phase >= hunterTellMs && phase < hunterTellMs + hunterBurstMs;
}
}
