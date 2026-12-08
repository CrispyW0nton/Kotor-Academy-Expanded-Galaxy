//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <charconv>
#include <limits>
#include <string>
#include <string_view>

namespace kja::dxun_return180 {

// DXB1 retains one integral field. The admitted Dxun producer emits its actual credited Hawk fighter kills there after
// the seven-system objective and ending.
static_assert(std::numeric_limits<int>::digits == 31);
inline constexpr int maxFighterKills = std::numeric_limits<int>::max();

constexpr bool fighterKillsValid(int count) {
    return count >= 0 && count <= maxFighterKills;
}

enum class Outcome { victory, defeat };

struct Terminal {
    Outcome outcome = Outcome::defeat;
    int fighterKills = 0;
};

inline bool readTerminal(std::string_view wire, bool qa, std::string_view edge, std::string_view ticket,
                         std::string_view nonce, Terminal& result) {
    std::string prefix = qa ? "DXQ1 " : "DXB1 ";
    prefix.append(edge).append(" ").append(ticket).append(" ").append(nonce).append(" dxbg_ass ");
    if (wire.substr(0, prefix.size()) != prefix) return false;
    wire.remove_prefix(prefix.size());

    Outcome outcome;
    if (wire.substr(0, 8) == "victory ")
        outcome = Outcome::victory;
    else if (wire.substr(0, 7) == "defeat ")
        outcome = Outcome::defeat;
    else
        return false;
    wire.remove_prefix(outcome == Outcome::victory ? 8 : 7);
    if (wire.size() < 2 || wire.size() > 11 || wire.back() != '\n' || wire.front() < '0' || wire.front() > '9' ||
        (wire.size() > 2 && wire.front() == '0'))
        return false;
    wire.remove_suffix(1);

    int count = 0;
    const auto end = wire.data() + wire.size();
    const auto parsed = std::from_chars(wire.data(), end, count);
    if (parsed.ec != std::errc{} || parsed.ptr != end || !fighterKillsValid(count)) return false;
    result = {outcome, count};
    return true;
}

} // namespace kja::dxun_return180
