//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "travelenc01_commit_v002.h"

namespace sbcCutscene01 {
enum class Seam { unknown, turret, landing, shuttle, chase };

struct Proof {
    Seam seam = Seam::unknown;
    bool precedingSceneComplete = false;
    bool successContinuationRetained = false;
    bool retryStartsAtOpening = false;
    bool peerEndsBeforeRetailContinuation = false;

    bool ready(Seam expected) const {
        return seam == expected && precedingSceneComplete && successContinuationRetained && retryStartsAtOpening &&
               peerEndsBeforeRetailContinuation;
    }
};

inline travelenc01::Effect retry(int cooldown = 0, int misses = 0) {
    return {travelenc01::Route::reloadCheckpoint, 0, cooldown, misses};
}
} // namespace sbcCutscene01
