// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <string_view>

namespace tariscut01 {

struct TurretEdge {
    std::string_view dialog;
    std::string_view incomingModule;
    std::string_view clearModule;
    std::string_view clearWaypoint;
    std::string_view clearFirstMovie;
    int reply = -1;
    int actionSlot = 0;
    bool exactNativeTransition = false;
    bool openingMoviesRetired = false;
    bool effectiveClearAndLossQualified = false;
    bool durableCheckpointAndClearBound = false;
};

constexpr bool admission(bool option, bool qualified, bool held, const TurretEdge& edge)
{
    return option && qualified && !held &&
        edge.dialog == "scene_start" && edge.reply == 4 && edge.actionSlot == 1 &&
        edge.incomingModule == "m12ab" && edge.clearModule == "ebo_m12aa" &&
        edge.clearWaypoint == "k_taris_destroyed" && edge.clearFirstMovie == "11b" &&
        edge.exactNativeTransition && edge.openingMoviesRetired &&
        edge.effectiveClearAndLossQualified && edge.durableCheckpointAndClearBound;
}

} // namespace tariscut01
