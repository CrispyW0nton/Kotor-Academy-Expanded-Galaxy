#pragma once
#include <cstdint>

namespace kja_v104e {
constexpr unsigned space = 0x39;

enum class SpaceRoute { stock, native_toggle, withhold_for_handover };

constexpr SpaceRoute space_route(bool native_paused, bool handover, bool press, bool ja_jump) {
    if (!press) return SpaceRoute::stock;
    if (native_paused) return SpaceRoute::native_toggle;
    if (handover && ja_jump) return SpaceRoute::withhold_for_handover;
    return SpaceRoute::stock;
}

constexpr bool world_pause(uint8_t mask, bool autopause, bool world_input) {
    return world_input && ((mask & ~2u) != 0 || ((mask & 2u) != 0 && autopause));
}

constexpr bool suppress_autopause(bool live, unsigned enable, unsigned reason) {
    return live && enable == 1 &&
           (reason == 1 || reason == 5 || reason == 7 || reason == 8 || reason == 9 || reason == 11);
}

// 00898f60 installs the dismiss-only callback for these IDs. Leave the
// specialised callbacks in charge of their own native gameplay actions.
constexpr bool dismiss_only_tutorial(unsigned id) {
    return id >= 5 && id < 0xff && !(id >= 0x1d && id <= 0x22) && id != 0x27;
}

constexpr bool suppress_tutorial(bool live, unsigned id) {
    return live && dismiss_only_tutorial(id);
}

constexpr bool dismember_hold(bool loading, bool scripted_scene, bool fault) {
    return loading || scripted_scene || fault;
}
constexpr double ragdoll_return_seconds = 0.12;
constexpr float ragdoll_return_weight(double elapsed) {
    if (elapsed <= 0) return 1;
    if (elapsed >= ragdoll_return_seconds) return 0;
    return float(1.0 - elapsed / ragdoll_return_seconds);
}
}
