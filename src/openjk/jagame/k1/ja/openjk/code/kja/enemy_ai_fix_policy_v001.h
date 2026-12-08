#pragma once

namespace kja_enemy_ai_fix01 {
enum class Tactic { None, Strafe, Flank, Cover };

inline constexpr int tactic_interval_ms = 4500;
inline constexpr int cover_interval_ms = 9000;
inline constexpr int cover_hold_ms = 750;
inline constexpr int ally_fire_ms = 950;
inline constexpr int leg_window_ms = 8000;
inline constexpr float arrival_m = 0.58f;

inline Tactic choose(bool sight, bool recent_hit, unsigned shots, bool ally_fired,
                     int now, int next_tactic, int next_cover) {
    if (!sight || now < next_tactic) return Tactic::None;
    if (now >= next_cover && (recent_hit || shots >= 2)) return Tactic::Cover;
    if (ally_fired) return Tactic::Flank;
    return shots ? Tactic::Strafe : Tactic::None;
}

inline bool goal(Tactic tactic, float start_range, float end_range, float close_range,
                 float gap, float lateral, bool open, bool sheltered) {
    if (end_range <= close_range + .35f || gap < 1.15f) return false;
    if (tactic == Tactic::Cover) return sheltered && end_range <= start_range + 2.8f;
    const float required = tactic == Tactic::Flank ? .18f * start_range : .85f;
    return open && lateral >= required && end_range <= start_range + .55f;
}

inline bool arrived(float remaining, bool hidden, Tactic tactic) {
    return remaining <= arrival_m && (tactic != Tactic::Cover || hidden);
}

inline const char* name(Tactic tactic) {
    switch (tactic) {
    case Tactic::Strafe: return "strafe";
    case Tactic::Flank: return "flank";
    case Tactic::Cover: return "cover";
    default: return "none";
    }
}
}
