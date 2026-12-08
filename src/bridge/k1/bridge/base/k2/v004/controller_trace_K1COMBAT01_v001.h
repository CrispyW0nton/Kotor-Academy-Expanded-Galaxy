#pragma once
#include <cstdint>

namespace kja_combat_controller {
enum class State : std::uint8_t { stock, handoff, jka, retired };

constexpr const char* name(State state) {
    switch (state) {
        case State::stock: return "stock";
        case State::handoff: return "handoff";
        case State::jka: return "jka";
        case State::retired: return "retired";
    }
    return "unknown";
}

constexpr bool change(State& state, State next) {
    if (state == next || (state == State::stock && next == State::retired)) return false;
    state = next;
    return true;
}

constexpr State after_release(bool terminal) {
    return terminal ? State::retired : State::stock;
}

constexpr bool scope_changed(std::uint32_t old_area, std::uint32_t old_player, std::uint32_t area,
                             std::uint32_t player) {
    return old_area != area || old_player != player;
}

constexpr bool current(bool valid, std::uint32_t observed_area, std::uint32_t observed_player, std::uint32_t area,
                       std::uint32_t player) {
    return valid && !scope_changed(observed_area, observed_player, area, player);
}
}
