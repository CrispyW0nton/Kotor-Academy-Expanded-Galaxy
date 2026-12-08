#pragma once
#include <cstdint>

namespace kja_dominion_ground {
// GRIP04 reserved[0], scoped to controlled row 32, status 7. Formation uses bits 8–9.
constexpr uint32_t GroundLift = 1u << 16;
constexpr uint32_t StatusEffect = 8, KnockdownEffect = 0x14;
constexpr uint64_t LandingWaitMs = 450;

struct Knockdown {
    uint64_t uid = 0;
    bool ambiguous = false;

    void observe(uint64_t value) {
        if (!value || (uid && uid != value))
            ambiguous = true;
        else
            uid = value;
    }

    bool matches(uint64_t original, bool stillDown) const {
        return original && !ambiguous && (stillDown ? uid == original : uid == 0);
    }
};

enum class Body { clear, landing, protected_owner };

inline bool wait_open(uint64_t began, uint64_t now, uint64_t frequency) {
    return began && frequency && now >= began && now - began < frequency * LandingWaitMs / 1000;
}
}
