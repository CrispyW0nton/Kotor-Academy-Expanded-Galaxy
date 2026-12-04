#pragma once
#include <cstdint>

namespace kja_forcefix06 {
constexpr uint32_t rocketReturned = 0x463601u;
constexpr uint32_t rocketRetired = 0x463602u;

// One permit comes from the existing host-acknowledged rocket warning.
struct RocketPermit {
    uint32_t cue = 0;

    void authorize(uint32_t serial) { cue = serial; }
    void retire() { cue = 0; }

    bool consume(uint32_t serial) {
        if (!cue || serial != cue) return false;
        retire();
        return true;
    }
};
}
