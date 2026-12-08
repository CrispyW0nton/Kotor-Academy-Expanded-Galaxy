//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <string>
#include <vector>

namespace travel368 {
inline bool ordinaryMovies(so01::Campaign campaign, int to, const std::vector<std::string>& q) {
    const bool k1 = campaign == so01::Campaign::k1;
    if ((k1 && to != 14) || (!k1 && to != 3 && to != 6)) return true; // No release pack can launch.
    if (q.empty() || q.back() != (k1 ? "05_3a" : to == 6 ? "narmov01" : "kormov01")) return false;
    if (!k1 && q.size() == 1) return true; // Extended map rows can queue just the landing.
    if (q.size() != 2 && q.size() != 3) return false;
    if (q[q.size() - 2] != (k1 ? "08" : "hypmov01")) return false;
    if (q.size() == 2) return true;
    const auto& leave = q.front();
    if (k1) return leave == "05_2c" || leave == "05_4c" || leave == "05_5c" || leave == "05_7c";
    return leave == "danmov02" || leave == "kormov02" || leave == "narmov02" || leave == "telmov02" ||
           leave == "telmov14" || leave == "dromov04";
}
// The same plain queue (leave, hyperspace, landing) for every world the map can reach. Anything else is a story branch
// and never gets a boss.
inline bool bossMovies(so01::Campaign campaign, int to, const std::vector<std::string>& q) {
    const bool k1 = campaign == so01::Campaign::k1;
    const char* land = nullptr;
    if (k1)
        land = to == 0    ? "05_2a"
               : to == 3  ? "05_7a"
               : to == 11 ? "05_4a"
               : to == 14 ? "05_3a"
               : to == 15 ? "05_5a"
                          : nullptr;
    else
        land = to == 0 ? "danmov01" : to == 3 ? "kormov01" : to == 6 ? "narmov01" : nullptr;
    if (!land || q.size() < 2 || q.size() > 3 || q.back() != land || q[q.size() - 2] != (k1 ? "08" : "hypmov01"))
        return false;
    if (q.size() == 2) return true;
    const auto& leave = q.front();
    if (k1) return leave == "05_2c" || leave == "05_3c" || leave == "05_4c" || leave == "05_5c" || leave == "05_7c";
    return leave == "danmov02" || leave == "kormov02" || leave == "narmov02" || leave == "telmov02" ||
           leave == "telmov14" || leave == "dromov04";
}

// Saved in the miss counter's free bits: 32 = Pursuer / Krail beaten, 64 = Vexa beaten (the number stays below 128).
inline constexpr int missMask = 31, firstBoss = 32, secondBoss = 64;
inline int bossFor(so01::Campaign campaign, unsigned seed, int won, bool exchange) {
    if (campaign == so01::Campaign::k1) return (won & firstBoss) ? 0 : firstBoss;
    const bool krail = exchange && !(won & firstBoss), vexa = !(won & secondBoss);
    if (krail && vexa) return (so01::mixed(seed ^ 0x3b55u) & 1) ? firstBoss : secondBoss;
    return krail ? firstBoss : vexa ? secondBoss : 0;
}

inline bool k1Window(int maps, int master, int capture) {
    return maps >= 10 && master >= 10 && master < 50 && capture >= 0 &&
           (capture < 5 || (capture == 5 && maps < 40) || capture == 11);
}

inline bool k2Window(int escapedTelos, int yacht, int destination) {
    // The Exchange bounty gates Nar Shaddaa. The Korriban wing serves the Sith. Other ordinary destinations may age a
    // cooldown without offering a pack.
    return escapedTelos == 1 && yacht >= 0 && (destination != 6 || yacht == 0);
}

inline unsigned seed(int counter, int from, int to) {
    return so01::mixed(0x8f5a9123u ^ static_cast<unsigned>((counter << 16) | (from << 8) | to));
}

inline so01::host::Plan decide(const so01::host::Trip& trip, bool force, bool bossRoute = false, int won = 0,
                               bool exchange = false, bool forceBoss = false, int* bossOut = nullptr) {
    // Stock held branches never reach here. Preserve the historical draw, level bands, misses and cooldown. The release
    // table supplies the destination's wing.
    auto plan = so01::host::plan(trip);
    if (!plan.eligible || trip.cooldown) return plan;
    const bool k1 = trip.campaign == so01::Campaign::k1;
    const std::string_view to(trip.destination);
    const int boss = bossRoute ? bossFor(trip.campaign, trip.seed, won, exchange) : 0;
    if (boss && ((plan.launch && plan.hunter) || forceBoss)) {
        plan.roll = so01::Roll::forced;
        plan.launch = true;
        plan.hunter = true;
        plan.contact = so01::encounter(trip.campaign, trip.seed, trip.partyLevel, so01::Roll::forced);
        plan.contact.count = 1;
        plan.contact.faction = k1                  ? so01::Faction::sith
                               : boss == firstBoss ? so01::Faction::exchange
                                                   : so01::Faction::pirates;
        plan.nextMisses = 0;
        plan.nextCooldown = (k1 ? travelenc01::k1Chance : travelenc01::k2Chance).cooldown;
        if (bossOut) *bossOut = boss;
        return plan;
    }
    if (!(k1 ? to == "tatooine" : to == "korriban" || to == "narshaddaa")) {
        plan.launch = false;
        plan.nextMisses = trip.misses;
        plan.nextCooldown = 0;
        return plan;
    }
    if (!plan.launch && !force) return plan;
    plan.roll = so01::Roll::forced;
    plan.launch = true;
    plan.hunter = false; // The historic hunter flag selects a named boss.
    plan.contact = so01::encounter(trip.campaign, trip.seed, trip.partyLevel, so01::Roll::forced);
    plan.contact.faction = k1                 ? so01::Faction::sith
                           : to == "korriban" ? so01::Faction::pirates
                                              : so01::Faction::exchange;
    plan.nextMisses = 0;
    plan.nextCooldown = (k1 ? travelenc01::k1Chance : travelenc01::k2Chance).cooldown;
    return plan;
}
} // namespace travel368
