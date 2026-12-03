// SPDX-License-Identifier: GPL-2.0-only
#pragma once

namespace sbseam02 {

struct TarisRule {
    int kills = 5;
    int surviveMs = 55000;

    constexpr bool valid() const
    {
        return kills >= 1 && kills <= 128 && surviveMs >= 1000 && surviveMs <= 90000;
    }
};

enum class Unlock { none, kills, survived };

constexpr Unlock tarisUnlock(TarisRule rule, int kills, int ms)
{
    if (!rule.valid() || kills < 0 || kills > 128 || ms < 0) return Unlock::none;
    if (kills >= rule.kills) return Unlock::kills;
    return ms >= rule.surviveMs ? Unlock::survived : Unlock::none;
}

} // namespace sbseam02
