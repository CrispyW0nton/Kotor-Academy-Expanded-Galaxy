// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <string_view>

namespace kja::taris_return181 {

constexpr int requiredKills = 6;

constexpr bool hostedEdge(std::string_view from, std::string_view to, std::string_view waypoint,
                          std::string_view movies, bool retired)
{
    return from == "stunt_07" && to == "ebo_m12aa" && waypoint.empty() &&
           movies == "11a,11b,05_2a" && retired;
}

constexpr bool win(std::string_view line, std::string_view expected)
{
    return !expected.empty() && line == expected;
}

} // namespace kja::taris_return181
