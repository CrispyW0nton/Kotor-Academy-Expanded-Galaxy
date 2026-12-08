#pragma once

// Locomotion runs independently of an HK's current weapon command.
namespace hk148 {
enum class Travel { stay, close, flank, back };

struct Motion {
    Travel travel = Travel::stay;
    int next_flank = 0;
    int pressure_until = 0;
    unsigned leg_count = 0;
    void hit(int now) { pressure_until = now + 1400; }
    void arrived(int now, unsigned actor) {
        if (travel == Travel::flank)
            next_flank = now + 450 + int(actor % 4) * 90;
        ++leg_count;
    }
};

inline Travel travel(const Motion& state, int now, bool mobile, bool gun, bool approach,
                     bool seek_line, bool aiming_at_hk, bool moving, float range) {
    if (!mobile) return Travel::stay;
    if (seek_line) return Travel::flank;
    if (approach) return Travel::close;
    if (!gun) return Travel::stay;
    if (range < 2.f) return Travel::back;
    if (range < 3.0f || range > 14.f) return Travel::stay;
    if ((aiming_at_hk || now < state.pressure_until) &&
        (now >= state.next_flank || (moving && state.travel == Travel::flank)))
        return Travel::flank;
    return Travel::stay;
}

inline const char* name(Travel motion) {
    switch (motion) {
        case Travel::close: return "close";
        case Travel::flank: return "flank";
        case Travel::back: return "back";
        default: return "stay";
    }
}
}
