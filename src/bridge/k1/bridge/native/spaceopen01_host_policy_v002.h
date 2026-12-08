//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "spaceopen01_worlds_v001.h"
#include "space_options_SBOPTION01_v001.h"
#include "travelenc01_rules_v002.h"
#include <initializer_list>

namespace so01::host {
enum class Continuation { original, k1RandomClear, k1RandomLoss, k1Quiet, reloadCheckpoint };

// A snapshot from the admitted native continuation producer, on the game thread.
struct Trip {
    unsigned long long visit = 0;
    Campaign campaign = Campaign::k2;
    Mode mode = Mode::encounters;
    const char* origin = nullptr;
    const char* destination = nullptr;
    unsigned seed = 0;
    int partyLevel = 0;
    int cooldown = 0;
    int misses = 0;
    bool k2BountyActive = false;
    sboption01::Options options{};
    bool exactProducer = false;
    bool ordinaryApprovedRoute = false;
    bool storyLocked = true;
    bool atK1EligibleRoll = false;
};

struct Plan {
    const World* origin = nullptr;
    const World* destination = nullptr;
    Encounter contact{};
    Roll roll = Roll::quiet;
    int nextCooldown = 0;
    int nextMisses = 0;
    int chance = 0;
    bool eligible = false;
    bool hunter = false;
    bool launch = false;
};

inline Plan plan(const Trip& trip) {
    Plan result;
    if (!travelenc01::encountersEnabled || !trip.options.kja_space_encounters_enabled() || !trip.exactProducer ||
        !trip.ordinaryApprovedRoute || trip.storyLocked || !trip.visit || trip.partyLevel < 1 || trip.partyLevel > 50 ||
        trip.cooldown < 0 || trip.misses < 0 || trip.misses > travelenc01::maxMisses || trip.mode != Mode::encounters ||
        (trip.campaign != Campaign::k1 && trip.campaign != Campaign::k2))
        return result;
    result.origin = world(trip.origin, trip.campaign);
    result.destination = world(trip.destination, trip.campaign);
    if (!result.origin || !result.destination || result.origin == result.destination ||
        std::strcmp(result.origin->id, "neutral") == 0 || std::strcmp(result.destination->id, "neutral") == 0)
        return {};
    // This candidate core always suppresses these as a safety net alongside the exact native branch gate.
    for (const auto* restricted :
         {"endar", "taris", "hawk", "leviathan", "lehon", "starforge", "malachor", "peragus"}) {
        if (std::strcmp(result.origin->id, restricted) == 0 || std::strcmp(result.destination->id, restricted) == 0)
            return {};
    }
    if (trip.campaign == Campaign::k2) {
        if (!trip.k2BountyActive) return {};
        for (const auto* protectedWorld : {"dxun", "onderon"}) {
            if (std::strcmp(result.origin->id, protectedWorld) == 0 ||
                std::strcmp(result.destination->id, protectedWorld) == 0)
                return {};
        }
    }
    if (trip.campaign == Campaign::k1 && !trip.atK1EligibleRoll) return {};
    const auto& rule = trip.campaign == Campaign::k1 ? travelenc01::k1Chance : travelenc01::k2Chance;
    if (trip.cooldown > rule.cooldown) return {};
    result.eligible = true;
    result.nextMisses = trip.misses;
    if (trip.cooldown) {
        result.nextCooldown = trip.cooldown - 1;
        return result;
    }
    result.chance = travelenc01::tripChance(rule, trip.misses, trip.seed);
    if (!travelenc01::hits(result.chance, trip.seed)) {
        if (result.nextMisses < travelenc01::maxMisses) ++result.nextMisses;
        return result;
    }
    result.roll = Roll::forced;
    result.hunter = travelenc01::hunterRoll(trip.seed);
    result.contact = travelenc01::contact(trip.campaign, trip.seed, trip.partyLevel, result.hunter);
    result.launch = true;
    result.nextMisses = 0;
    result.nextCooldown = rule.cooldown;
    return result;
}

struct Outcome {
    Result result = Result::aborted;
    Continuation continuation = Continuation::original;
    int xp = 0;
    int nextCooldown = 0;
    int nextMisses = 0;
};

inline Outcome resolve(const Trip& trip, const Plan& accepted, Result result, int credited) {
    Outcome outcome{Result::aborted, Continuation::original, 0, trip.cooldown, trip.misses};
    if (result == Result::aborted || !accepted.launch || credited < 0 || credited > accepted.contact.count ||
        (result == Result::arrived && credited != accepted.contact.count) ||
        (result == Result::escaped && credited == accepted.contact.count))
        return outcome;
    outcome.result = result;
    outcome.nextCooldown = accepted.nextCooldown;
    outcome.nextMisses = accepted.nextMisses;
    if (trip.campaign == Campaign::k1)
        outcome.continuation = result == Result::destroyed ? Continuation::k1RandomLoss : Continuation::k1RandomClear;
    else if (result == Result::destroyed)
        outcome.continuation = Continuation::reloadCheckpoint;
    if (travelenc01::rewardsEnabled && result == Result::arrived) {
        if (trip.campaign == Campaign::k1)
            outcome.xp = accepted.hunter ? travelenc01::k1BossClearXP : 0;
        else
            outcome.xp = accepted.hunter ? travelenc01::k2BossClearXP : credited * travelenc01::k2ClearXPPerFighter;
    }
    return outcome;
}

// A quiet choice still needs a durable visit so duplicate callbacks cannot advance the counter.
inline Outcome quiet(const Trip& trip, const Plan& accepted) {
    return {Result::arrived, trip.campaign == Campaign::k1 ? Continuation::k1Quiet : Continuation::original, 0,
            accepted.nextCooldown, accepted.nextMisses};
}
} // namespace so01::host
