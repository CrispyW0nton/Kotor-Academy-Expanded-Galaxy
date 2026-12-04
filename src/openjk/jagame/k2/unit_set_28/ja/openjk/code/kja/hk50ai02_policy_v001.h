#pragma once

namespace kja_hk50ai02 {
enum class Close { Normal, Bash, Step, Shot };

struct CloseFacts {
    bool enabled, visible, inside, bashActive, bashStarted;
    bool saber, canTryStep, weaponReady;
};

constexpr Close choose(CloseFacts f) {
    if (!f.enabled) return Close::Normal;
    if (f.bashActive || f.bashStarted) return Close::Bash;
    if (!f.visible || !f.inside) return Close::Normal;
    if (f.canTryStep && (f.saber || !f.weaponReady)) return Close::Step;
    return Close::Shot; // the ordinary native fire path still owns aim, tickets and the actual trigger
}

constexpr unsigned lead(unsigned count, unsigned turn) {
    return count ? turn % count : 0;
}

constexpr bool pressure(int others, int cap, bool holding, bool active) {
    return active && (holding || others < cap);
}

enum class Hit { None, Flinch, Stagger };

constexpr Hit hit(int before, int after, int heavy, bool held) {
    if (held || after <= 0 || before <= after) return Hit::None;
    return before - after >= heavy ? Hit::Stagger : Hit::Flinch;
}
}
