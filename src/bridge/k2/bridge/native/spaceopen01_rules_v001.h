//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

namespace so01 {
enum class Campaign { k1 = 1, k2 = 2 };
enum class Mode { never, encounters, always };
enum class Roll { normal, quiet, forced };
enum class Faction { none, sith, pirates, exchange };
enum class Leg { setup, departure, hyperspace, arrival, done };
enum class Result { arrived, escaped, destroyed, aborted };

constexpr int spoolMs = 2500;
constexpr int stretchMs = 350;
constexpr int tunnelMs = 1450;
constexpr int jumpMs = stretchMs + tunnelMs;
constexpr int flashMs = 480;
constexpr int retrySpoolMs = 350;
constexpr int threatDelayMs = 4500;
constexpr int clearRewardXp = 100;
constexpr float startX = -20000.0f;
constexpr float gateX = 20000.0f;
constexpr float laneZ = 3100.0f;
constexpr float departureY = -12200.0f;
constexpr float arrivalY = 12200.0f;
constexpr float landingRadius = 1550.0f;
constexpr float laneRadius = 2600.0f;
constexpr float readyDot = .9781476f; // 12 degrees
constexpr int shipOnlyTimeoutMs = 240000;

inline unsigned mixed(unsigned seed) {
    seed ^= seed >> 16;
    seed *= 0x7feb352du;
    seed ^= seed >> 15;
    seed *= 0x846ca68bu;
    return seed ^ (seed >> 16);
}

struct Encounter {
    Faction faction = Faction::none;
    int count = 0;
    int tier = 0;
};

inline Encounter encounter(Campaign campaign, unsigned seed, int partyLevel, Roll roll) {
    const unsigned value = mixed(seed);
    const unsigned chance = campaign == Campaign::k2 ? 22u : 50u;
    if (roll == Roll::quiet || (roll == Roll::normal && value % 100u >= chance)) return {};
    int tier = 0;
    if (partyLevel >= 20)
        tier = 2;
    else if (partyLevel >= 11)
        tier = 1;
    const auto faction =
        campaign == Campaign::k1 ? Faction::sith : ((value >> 8) % 5u < 3u ? Faction::pirates : Faction::exchange);
    return {faction, campaign == Campaign::k1 ? 6 : 2 + tier, tier};
}

inline bool firingWindow(int elapsed, int slot, int tier) {
    const int period = 1800 - 260 * tier;
    return elapsed >= threatDelayMs && (elapsed + slot * 273) % period < 420 + 230 * tier;
}

inline const char* factionName(Faction value) {
    switch (value) {
        case Faction::sith: return "sith";
        case Faction::pirates: return "pirates";
        case Faction::exchange: return "exchange";
        default: return "none";
    }
}

inline const char* resultName(Result value) {
    switch (value) {
        case Result::arrived: return "arrived";
        case Result::escaped: return "escaped";
        case Result::destroyed: return "destroyed";
        default: return "aborted";
    }
}
} // namespace so01
