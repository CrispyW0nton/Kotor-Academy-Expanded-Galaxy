#pragma once
#include "animwire02_policy_v001.h"

namespace kja_animwire02 {
inline constexpr Model models[] = {
    {},
    // MDL 1f2f9ff642cababa34fe1d70ab6d89dbdaad9a8dee7ab86915dda065eae0ecfb / MDX
    // bca4693b12c9012a0b1cd3d995741fbb5c8c30e973910a344324b188bb728c93
    {"p_hk47",
     "p_hk47",
     1.000000f,
     {6.490000f, 4.590000f, 3.390000f, 2.390000f},
     {1400, 1333, 1300, 1167},
     {1933, 1867, 1833, 1700},
     {1000, 1000, 1000, 1000, 0, 0, 0, 0, 0, 0, 0},
     {"kja_hk_strfl", "kja_hk_strfr", "kja_hk_bkpdl", "kja_hk_bkpdl", nullptr, nullptr, nullptr, nullptr, nullptr,
      nullptr, nullptr}},
};
inline constexpr unsigned modelCount = sizeof(models) / sizeof(models[0]);
}
