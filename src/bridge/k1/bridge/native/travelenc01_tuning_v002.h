//  SPDX-License-Identifier: GPL-2.0-only
//  Projected from data_v002/travelenc01_tuning_v002.json.
#pragma once

namespace travelenc01 {
struct Chance {
    int base, growth, spread, floor, cap, cooldown;
};
constexpr bool encountersEnabled = true;
constexpr bool semiBossEnabled = true;
constexpr bool rewardsEnabled = true;
constexpr Chance k1Chance{27, 7, 12, 15, 65, 1};
constexpr Chance k2Chance{16, 6, 9, 7, 49, 2};
constexpr int k2HunterWingPercent = 60;
constexpr int semiBossPercent = 12;
constexpr int maxMisses = 20;
constexpr int hunterArmorPercent = 250;
constexpr int hunterShieldPercent = 300;
constexpr int hunterPeriodMs = 4200;
constexpr int hunterTellMs = 1000;
constexpr int hunterBurstMs = 1250;
constexpr int k1BossClearXP = 400;
constexpr int k2ClearXPPerFighter = 100;
constexpr int k2BossClearXP = 650;
constexpr int escapeXP = 0;
constexpr int lossXP = 0;

static_assert(hunterTellMs > 0 && hunterBurstMs > 0 && hunterPeriodMs > hunterTellMs + hunterBurstMs);
static_assert(semiBossPercent > 0 && semiBossPercent < 100 && k2HunterWingPercent > 0 && k2HunterWingPercent < 100);
static_assert(escapeXP == 0 && lossXP == 0);
}
