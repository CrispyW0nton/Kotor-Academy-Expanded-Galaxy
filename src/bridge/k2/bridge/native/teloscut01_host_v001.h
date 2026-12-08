//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <array>
#include <string_view>

namespace tcut01 {

enum class Commander { unknown, carth, cede };

// Supplied by the native dialogue owner before either action has run.
struct Action {
    unsigned node = 0;
    unsigned slot = 0;
    std::string_view script;
    std::array<int, 5> params{};
};

struct Briefing {
    Commander commander = Commander::unknown;
    int revanEnd = -1;
    std::string_view dialog;
    Action movie;
    Action ingress;
    std::string_view movieResref;
    std::string_view destination;
    std::string_view waypoint;
    bool briefingFinished = false;
    bool beforeMovieAction = false;
    bool bothEffectiveBranchesVerified = false;
    bool callerAndReplyParkable = false;
};

constexpr bool isAction(const Action& action, int param) {
    return action.node == 10 && action.slot == 1 && action.script == "a_to851" && action.params[0] == param &&
           !action.params[1] && !action.params[2] && !action.params[3] && !action.params[4];
}

constexpr bool permits(bool option, bool qualified, bool held, const Briefing& edge) {
    return option && qualified && !held &&
           ((edge.commander == Commander::carth && edge.revanEnd == 0) ||
            (edge.commander == Commander::cede && edge.revanEnd == 1)) &&
           edge.dialog == "carth" && isAction(edge.movie, 1) && isAction(edge.ingress, 2) &&
           edge.movieResref == "malmov04" && edge.destination == "851nih" && edge.waypoint == "from_222tel" &&
           edge.briefingFinished && edge.beforeMovieAction && edge.bothEffectiveBranchesVerified &&
           edge.callerAndReplyParkable;
}

} // namespace tcut01
