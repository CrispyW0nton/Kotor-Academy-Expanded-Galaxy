#pragma once
#include <cstdint>

namespace playergear256 {
// Cast counters alone can advance even when a consumable did not debit.
constexpr bool paid(bool sameRound, uint32_t beforeCast, uint32_t afterCast,
                    bool finite, uint16_t before, bool readAfter, uint16_t after) {
    return sameRound && afterCast == beforeCast + 1u &&
           (!finite || (before && readAfter && unsigned(after) + 1u == before));
}

constexpr bool retainLastUse(uint32_t age, bool sameContext, bool slotEmpty,
                            bool itemGone, bool deletionObserved) {
    return age < 750 && sameContext && slotEmpty && itemGone && deletionObserved;
}
}
