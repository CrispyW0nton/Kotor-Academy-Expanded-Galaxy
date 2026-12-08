#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace bobaflight139 {
constexpr int tellMinMs = 350, tellMaxMs = 900;
constexpr int cruiseMs = 1750, flightMaxMs = 3100;
constexpr float minRangeM = 2.1f, maxRangeM = 14.f;
constexpr uint32_t maxCue = 0x3fffffffu;
constexpr uint32_t nextCue(uint32_t cue) {
    return cue % maxCue + 1;
}
constexpr uint32_t flightWord(uint32_t cue, bool thrust) {
    return (cue << 2) | 1u | (thrust ? 2u : 0u);
}
constexpr uint32_t flightCue(uint32_t word) {
    return word >> 2;
}
constexpr bool packed(uint32_t ready) {
    return (ready & 0xffff0000u) == 0x42480000u;
}
constexpr bool permitted(uint32_t ready, bool named) {
    return packed(ready) ? (ready & 32u) != 0 : named && (ready & 1u) != 0;
}
constexpr bool ignition(int elapsed, uint32_t cue, uint32_t ack, bool planted) {
    return elapsed >= tellMinMs && elapsed <= tellMaxMs && cue && ack == cue && planted;
}
inline bool range(float distance) {
    return distance >= minRangeM && distance <= maxRangeM;
}
inline float axisSpeed(float delta, float seconds, float maxSpeed) {
    return std::clamp(delta / seconds, -maxSpeed, maxSpeed);
}
constexpr int classicHoverMs = 850;
enum class Classic { Ignite, Hover, Land, Done };
constexpr Classic advance(Classic phase) {
    return phase == Classic::Ignite ? Classic::Hover : phase == Classic::Hover ? Classic::Land : Classic::Done;
}
} // namespace bobaflight139
