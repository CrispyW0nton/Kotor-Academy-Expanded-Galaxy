//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
// Included after sblive01_story_peer_v001.h.
namespace kja::space_return {

inline so01::Result travelOutcome(sbcampaign01::Result result) {
    switch (result) {
        case sbcampaign01::Result::victory: return so01::Result::arrived;
        case sbcampaign01::Result::retreat: return so01::Result::escaped;
        case sbcampaign01::Result::defeat: return so01::Result::destroyed;
        default: return so01::Result::aborted;
    }
}

// The caller owns the normal successful clear and all story terminals. The formatter supplies the current visit,
// content, route, seed and attempt.
template <class Format>
inline void readPartialTravel(const std::string& terminal, int count, Format format, sbcampaign01::Receipt& result) {
    for (int kills = 0; kills <= count; ++kills) {
        if ((kills < count || count == 0) && terminal == format("victory", "travel_jump_escape", kills)) {
            result.result = sbcampaign01::Result::retreat;
        } else if (terminal == format("defeat", "hawk_destroyed", kills)) {
            result.result = sbcampaign01::Result::defeat;
        } else {
            continue;
        }
        result.credited = kills;
        return;
    }
}
}
