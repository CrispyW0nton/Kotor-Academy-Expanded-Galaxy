#pragma once

#include <algorithm>
#include <cmath>

namespace huntertactics160 {
constexpr unsigned stunReady = 16u;
constexpr int stunRearmMs = 9000;
constexpr float stunSeconds = 1.25f;
constexpr int cruiseMs = 2350;
constexpr int flightLimitMs = 3900;
constexpr int wristWindowMs = 1100;
constexpr float minimumAirClearanceM = .30f;
constexpr float fallProbeM = 1.85f;

enum class Lane { advance, retreat, left, right };

inline Lane preferredLane(float range, bool alternate) {
    if (range < 3.8f) return Lane::retreat;
    if (range > 9.f) return Lane::advance;
    return alternate ? Lane::right : Lane::left;
}

inline const char* laneName(Lane lane) {
    switch (lane) {
        case Lane::advance: return "advance";
        case Lane::retreat: return "retreat";
        case Lane::left: return "left";
        case Lane::right: return "right";
    }
    return "unknown";
}

inline float plannedRise(float cap, float targetDeltaM, bool foundry) {
    const float bias = std::clamp(targetDeltaM * .25f, -.15f, .15f);
    return std::clamp((foundry ? 1.35f : .65f) + bias, std::min(.28f, cap), cap);
}

inline bool wristWindow(int age, int cruise, float clearanceM) {
    return age >= 0 && age + wristWindowMs < cruise && clearanceM >= minimumAirClearanceM;
}

inline float clearance(float worldZ, float floorZ) {
    return std::isfinite(worldZ) && std::isfinite(floorZ) ? worldZ - floorZ : NAN;
}

inline bool bashWindow(bool enabled, bool standing, bool visible, bool busy, bool hurt) {
    return enabled && standing && visible && !busy && !hurt;
}

inline bool stunRange(float rangeM) {
    return rangeM >= 1.75f && rangeM <= 4.5f;
}
}
