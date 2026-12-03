// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <array>
#include <string_view>

namespace dxuncut01 {

// The native owner samples this after slot 1, before any part of slot 2.
struct FightEdge {
    std::string_view dialogue;
    std::string_view firstScript;
    std::string_view firstString;
    std::array<int, 5> firstParameters{};
    std::array<int, 5> fightParameters{};
    unsigned entry = 0;
    unsigned reply = 0;
    unsigned slot = 0;
    int spaceBattleGlobal = 0;
    int dxunStarted = 0;
    bool firstOnderonTransit = false;
    bool dxunVisited = true;
    bool openingFinished = false;
    bool effectiveProvidersVerified = false;
    bool durableOwnerRegistered = false;
};

constexpr bool admits(bool enabled, bool qualified, bool held, const FightEdge& edge)
{
    if (!enabled || !qualified || held || !edge.firstOnderonTransit || edge.dxunVisited ||
        !edge.openingFinished || !edge.effectiveProvidersVerified || !edge.durableOwnerRegistered ||
        edge.dialogue != "attond" || edge.entry != 10 || edge.reply != 12 || edge.slot != 2 ||
        edge.firstScript != "a_global_set" || edge.firstString != "400DXN_Space_Battle" ||
        edge.firstParameters[0] != 1 || edge.spaceBattleGlobal != 1 || edge.dxunStarted != 3)
        return false;
    for (unsigned i = 1; i < edge.firstParameters.size(); ++i)
        if (edge.firstParameters[i] != 0) return false;
    for (const int parameter : edge.fightParameters)
        if (parameter != 0) return false;
    return true;
}

// The host owner allows exactly one call to the native clear heartbeat in the
// armed 421DXN module. Pending and already observed writes are reconciled by
// the existing durable journal. No generic XP effect or synthesized movie runs.
constexpr const char* clearModule = "421dxn";
constexpr const char* clearHeartbeat = "k_421_modheart";
constexpr const char* nativeReturn = "003ebo";
constexpr int clearCredits = 6;
} // namespace dxuncut01
