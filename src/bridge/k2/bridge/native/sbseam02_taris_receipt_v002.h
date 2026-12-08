//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "sbseam02_taris_rule_v002.h"
#include "sblive01_fleet_wire_v001.h"

namespace sbseam02 {

struct TarisWitness {
    int kills = -1;
    int ageMs = -1;
};

inline std::string tarisJumpReceipt(const sblive01::FleetIdentity& identity, TarisRule rule, TarisWitness unlock,
                                    int finalKills) {
    if (!identity.valid() || identity.spec->scene != sblive01::FleetScene::taris || finalKills < unlock.kills ||
        finalKills > identity.spec->maximumCredits || unlock.ageMs >= 110000 ||
        tarisUnlock(rule, unlock.kills, unlock.ageMs) == Unlock::none)
        return {};
    return "SBLIVE01/2 " + identity.ticket + " " + identity.package + " " + std::to_string(identity.checkpoint) + " " +
           std::to_string(identity.visit) + " taris jump " + std::to_string(finalKills) + " " +
           std::to_string(unlock.kills) + " " + std::to_string(unlock.ageMs) + " " + std::to_string(rule.kills) + " " +
           std::to_string(rule.surviveMs) + "\n";
}

inline bool readTarisJumpReceipt(std::string_view line, const sblive01::FleetIdentity& identity, TarisRule expected,
                                 int& finalKills) {
    if (line.size() > 224 || line.empty() || line.back() != '\n') return false;
    auto end = line.size() - 1;
    int values[5]{};
    for (int i = 4; i >= 0; --i) {
        if (!end) return false;
        const auto space = line.rfind(' ', end - 1);
        if (space == std::string_view::npos) return false;
        const auto first = line.data() + space + 1;
        const auto last = line.data() + end;
        const auto decoded = std::from_chars(first, last, values[i]);
        if (decoded.ec != std::errc{} || decoded.ptr != last) return false;
        end = space;
    }
    if (values[3] != expected.kills || values[4] != expected.surviveMs ||
        line != tarisJumpReceipt(identity, expected, {values[1], values[2]}, values[0]))
        return false;
    finalKills = values[0];
    return true;
}

} // namespace sbseam02
