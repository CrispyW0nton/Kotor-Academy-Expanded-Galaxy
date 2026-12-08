#pragma once
#include <string_view>

namespace kja_throwfix01 {
enum class Route { unavailable_throw, item, direct, self, live_throw };

// Stable spell identity survives row renumbering. Stock K2 exposes two rows. A third row under the same family label
// must also refuse without payment.
constexpr bool saber_throw_label(std::string_view label) {
    constexpr std::string_view family = "force_power_light_saber_throw";
    if (label.size() < family.size()) return false;
    for (size_t i = 0; i < family.size(); ++i) {
        char ch = label[i];
        if (ch >= 'A' && ch <= 'Z') ch = char(ch - 'A' + 'a');
        if (ch != family[i]) return false;
    }
    return label.size() == family.size() || (label.size() > family.size() + 1 && label[family.size()] == '_');
}

constexpr Route wheel_route(bool saber_throw, bool item, bool self, bool self_actions) {
    if (saber_throw) return Route::unavailable_throw;
    if (item) return Route::item;
    return self && self_actions ? Route::self : Route::direct;
}

constexpr const char* route_name(Route route) {
    if (route == Route::unavailable_throw) return "throw_unavailable";
    if (route == Route::live_throw) return "live_throw";
    return route == Route::self ? "self_append" : "direct_actions";
}
}
