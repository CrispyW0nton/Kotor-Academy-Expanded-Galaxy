#pragma once
#include <string_view>
#include "jettravel243_policy_v001.h"

namespace jettravel243 {
constexpr bool factoryFlightKey(std::string_view profile, int key) {
    return (profile == "K1Campaign" && key == 0xcf) || (profile == "K2" && key == 0xc7);
}
}
