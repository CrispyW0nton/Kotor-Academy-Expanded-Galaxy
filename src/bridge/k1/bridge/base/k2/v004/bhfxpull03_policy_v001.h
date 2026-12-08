#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kja_bhfxpull {
constexpr float minRange = 2.5f, maxRange = 6.8f, standOff = 1.65f;
constexpr float maxRise = .20f, maxStep = .19f, speed = 5.5f;
constexpr int ackMs = 270, travelMs = 1150;

inline bool start_range(float gap, float dz) {
    return gap >= minRange && gap <= maxRange && std::fabs(dz) <= .7f;
}

inline float advance(float gap, float dz, int elapsedMs) {
    if (!std::isfinite(gap) || gap > maxRange || !(std::fabs(dz) <= .7f) || gap <= standOff + .02f || elapsedMs <= 0 ||
        elapsedMs > 120)
        return 0.f;
    return std::min({maxStep, gap - standOff, .001f * speed * float(elapsedMs)});
}

// A projectile ordinal is scoped to one granted cue and cannot replay.
struct BurstPermit {
    uint32_t actor = 0, cue = 0, target = 0, generation = 0, last = 0;
    bool resolved = false;
    bool consume(uint32_t activeActor, uint32_t contactCue, uint32_t victim, uint32_t gen, uint32_t pulse) {
        if (!cue || actor != activeActor || cue != contactCue || target != victim || generation != gen ||
            pulse <= last || pulse > 3u)
            return false;
        last = pulse;
        return true;
    }
    // Follow-up visual pulses can provide the first valid contact. The paid burst has one native saving throw and one
    // damage opportunity.
    bool settle(uint32_t activeActor, uint32_t contactCue, uint32_t victim, uint32_t gen, uint32_t pulse) {
        if (!consume(activeActor, contactCue, victim, gen, pulse) || resolved) return false;
        resolved = true;
        return true;
    }
};

struct Contact {
    uint32_t stamp = 0, cue = 0, target = 0, generation = 0;
    int issued = 0;
    bool accepted = false;

    bool admit(uint32_t ackStamp, uint32_t ackCue, int now) {
        if (accepted || !stamp || !cue || !target || now < issued || now - issued > ackMs || ackStamp != stamp ||
            ackCue != cue)
            return false;
        accepted = true;
        return true;
    }
};
}
