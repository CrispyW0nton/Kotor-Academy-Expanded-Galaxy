#pragma once

namespace throwdamage159 {
enum class Admission { none, direct, companion, reverse };

// The target-to-player native verdict is the same gate as CB01. A companion's
// opponent must still be actively hostile in its own direction.
inline Admission admit(bool target_enemy, int toward_player, int from_player,
                       bool fighting_companion, bool companion_enemy) {
    if (target_enemy) return Admission::direct;
    if (toward_player < 0 || toward_player >= 90 || from_player < 0 || from_player >= 90)
        return Admission::none;
    if (fighting_companion && companion_enemy) return Admission::companion;
    return from_player <= 10 ? Admission::reverse : Admission::none;
}

inline bool attack_hit(int result) { return result >= 1 && result <= 3; }
inline bool attack_blocked(int result) { return result >= 8 && result <= 10; }
}
