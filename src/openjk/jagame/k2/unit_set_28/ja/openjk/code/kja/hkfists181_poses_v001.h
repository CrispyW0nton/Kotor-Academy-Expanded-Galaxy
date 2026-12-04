#pragma once
#include "hkfists181_style_v001.h"

namespace hkfists181 {

// HKPOSE181 verified both stock animations on the P_HK47 rig. Reach, sample height
// and floor tolerance are provisional fit gates pending native replay.
// Every authored JKA slot is empty until HKPOSE181 supplies its reviewed asset pins.
constexpr Pose poses[unsigned(Move::count)] = {
    {},
    {"g8a1", 500, 1467, 1.35f, 1.321f, .28f, "p_hk50_uc182"},
    {"g8a2", 500, 1467, 1.20f, 1.152f, .28f, "p_hk50_uc182"},
    {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {},
    {"g10a2", 500, 1467, 0.872f, 1.247f, .28f, "p_hk50_uc182"},
    {"g10a4", 500, 1467, 0.958f, 1.642f, .28f, "p_hk50_uc182"},
    {"c10a3", 1167, 1467, 0.943f, 1.675f, .28f, "p_hk50_uc182"},
};
constexpr const Pose& pose(Move move) { return poses[unsigned(move)]; }

// Optional recovery/stance names are enrolled separately from contact moves.
constexpr const char* stance = ""; // HK adaptation of BOTH_STAND6
constexpr const char* rangedAim = "kja_hk_aim";

} // namespace hkfists181
