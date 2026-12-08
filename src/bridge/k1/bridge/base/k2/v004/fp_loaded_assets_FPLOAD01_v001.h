#pragma once
#include "fp_loaded_core_FPLOAD01_v001.h"
#include "fp_family_intake_FPFAMILY01_v001.h"
namespace kja_fpload {
inline constexpr Asset assets[] = {
    {"kja_fparms01", "kf091e847def4c00", Role::arms, "afb6e6a7eb5cf19b6ccb4f644c95bfa5017ed193567c10c0090444c70e82d26c",
     "813744e3ab79e12d6aacb02c4e6f103d0e3e33642c263f343e5b1c0ec40b3a92", 1754545, 505664},
    {"w_blstrrfl_001", "kfede1a6ac1602b6", Role::right,
     "e61f5d4296195e21b50ca05bc25260dd9d865d24f1f75d952f851b01d4135b2d",
     "2e39d4659a1c9213748520b7497c46aa0ff3630d9280fec66a3cd6f66e4a9501", 9290, 6528},
    {"w_blstrrfl_001", "kf1e88553d3b3ef8", Role::left,
     "58b3e264f75b69f977c317a7cf31844d7a39e1215ac932c44b057cb6fbeeb611",
     "2e39d4659a1c9213748520b7497c46aa0ff3630d9280fec66a3cd6f66e4a9501", 9290, 6528},
    {"w_blstrpstl_001", "kf2c1e865d84478b", Role::right,
     "13611eb44f4c19db7b31a444dfdad52f01509f387390752b30241cb82a7742db",
     "ed4eada58fe69c5f086d7e91468b772c6f5322a42d2aa98dfda30674aa71b47f", 30898, 13888},
};
inline const Asset* find(const char* logical, Role role, const kja_fpintake::Row* intake = nullptr) {
    if (intake) return kja_fpintake::loaded(intake, logical, role);
    for (const auto& a : assets)
        if (a.role == role && same_name(a.logical, logical)) return &a;
    return nullptr;
}
}
