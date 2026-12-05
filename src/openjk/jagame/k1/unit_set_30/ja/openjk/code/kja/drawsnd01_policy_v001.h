#pragma once

namespace kja_drawsnd01 {
constexpr bool native_power(bool solid, int powered_item) {
    return solid && powered_item == 1;
}

constexpr bool audible_edge(bool same_item, int previous, int next) {
    return same_item && (previous == 0 || previous == 1) &&
           (next == 0 || next == 1) && previous != next;
}

template<class Saber>
inline void suppress_peer_transition(Saber& saber, bool solid) {
    if (!solid) return;
    saber.soundOn = 0;
    saber.soundOff = 0;
}

template<class State>
inline bool peer_retraction(const State& ps) {
    return ps.saber[0].soundOff != 0 ||
           (ps.dualSabers && ps.saber[1].soundOff != 0);
}
}
