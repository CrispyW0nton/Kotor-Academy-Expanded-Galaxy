// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <array>
#include <string_view>

namespace prcut01 {
enum class Defense { unresolved, perfect, boardersCleared };

struct MovieEdge {
    Defense defense = Defense::unresolved;
    std::string_view dialog;
    std::string_view script;
    std::string_view movie;
    std::string_view followingScript;
    unsigned entry = 0;
    unsigned reply = 0;
    unsigned slot = 0; // First action slot is 1.
    std::array<int, 5> params{};
    int followingParam1 = -1;
    bool preMovie = false;
    bool departureFilmFinished = false;
    bool bothDefensePathsQualified = false;
    bool effectiveProvidersQualified = false;
    bool durableMovieAndReplyOwner = false;
    bool releaseFullRetailMovie = false;
};

constexpr bool isPeragusDeparture(const MovieEdge& edge)
{
    if (edge.defense != Defense::perfect && edge.defense != Defense::boardersCleared)
        return false;
    if (!edge.preMovie || !edge.departureFilmFinished || !edge.bothDefensePathsQualified ||
        !edge.effectiveProvidersQualified || !edge.durableMovieAndReplyOwner ||
        !edge.releaseFullRetailMovie || edge.dialog != "003atton" ||
        edge.script != "a_playpermov" || edge.followingScript != "a_next_scene" ||
        edge.followingParam1 != 0 || edge.slot != 1 ||
        edge.params[1] || edge.params[2] || edge.params[3] || edge.params[4])
        return false;

    if (edge.params[0] == 6 && edge.movie == "permov06")
        return edge.entry == 13 && edge.reply == 19;
    if (edge.params[0] == 7 && edge.movie == "permov07")
        return (edge.entry == 16 && edge.reply == 23) || (edge.entry == 18 && edge.reply == 25);
    return false;
}

constexpr bool admission(bool spaceBattles, bool sblive02Peragus, bool laneHeld,
                         const MovieEdge& edge)
{
    return spaceBattles && sblive02Peragus && !laneHeld && isPeragusDeparture(edge);
}
} // namespace prcut01
