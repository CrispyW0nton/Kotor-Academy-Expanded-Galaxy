// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <cstdint>

namespace sblive02 {

enum class Beat : unsigned {
    travelK1, travelK2, taris, peragus, dxun, starForgeLight, starForgeDark, telos, count
};

constexpr std::uint32_t bit(Beat beat)
{
    const auto number = static_cast<unsigned>(beat);
    return number < static_cast<unsigned>(Beat::count) ? std::uint32_t{1} << number : 0;
}

struct Qualification {
    bool hold = true;
    std::uint32_t flags = 0;

    constexpr bool allows(Beat beat, bool option) const
    {
        return option && !hold && (flags & bit(beat)) != 0;
    }
};

} // namespace sblive02
