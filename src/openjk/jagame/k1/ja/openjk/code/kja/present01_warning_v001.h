#pragma once

#include "kja_redflash_REDFLASH01_v001.h"

namespace present01 {

using kja_redflash::Tick;

enum class Clear { Window, Cancel, Stagger, Death, Session };

inline const char* name(Clear reason) {
    switch (reason) {
        case Clear::Window: return "hit_window_end";
        case Clear::Cancel: return "cancel";
        case Clear::Stagger: return "stagger";
        case Clear::Death: return "death";
        case Clear::Session: return "session";
    }
    return "unknown";
}

// Creature owners use their committed clip clock. Humanoid owners can use level time.
struct Attack {
    std::uint32_t actor = 0, generation = 0, epoch = 0;
    Tick serial = 0;
    bool valid() const { return actor && generation && epoch && serial; }
    bool operator==(const Attack& other) const {
        return actor == other.actor && generation == other.generation &&
            epoch == other.epoch && serial == other.serial;
    }
};

struct Warning {
    Attack last{};
    Tick lead = 0, age = 0;
    int body = 0;
    bool active = false;
    bool sound_pending = false;
    bool drawn = false;

    bool begin(Attack move, int entity, Tick lead_ms, Tick elapsed_ms, unsigned difficulty) {
        if (!move.valid() || move == last || entity <= 0) return false;
        last = move;
        active = difficulty < 3 && lead_ms >= kja_redflash::MinLeadMs[difficulty] &&
            lead_ms <= kja_redflash::MaxLeadMs && elapsed_ms < lead_ms;
        body = entity;
        lead = lead_ms;
        age = elapsed_ms;
        sound_pending = active;
        drawn = false;
        return active;
    }

    bool update(Attack move, Tick elapsed_ms) {
        if (!active || !(last == move) || elapsed_ms < age) return false;
        age = elapsed_ms;
        return true;
    }

    bool clear() {
        const bool was_active = active;
        active = false;
        sound_pending = false;
        return was_active;
    }
};

inline Tick milliseconds(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0 || seconds > 1.0e8) return 0;
    return static_cast<Tick>(seconds * 1000.0 + 0.5);
}

} // namespace present01
