#pragma once
//  GPL-2.0-only. Shared, CPU-only MESHCOLLD bounds; caller supplies QPC time.
#include <cmath>
#include <cstdint>
namespace kja_mc4 {
constexpr float CarryMps = 120.f, RootTeleportMps = 60.f, RootTeleportMetres = 8.f, StepMetres = .10f;
constexpr unsigned GraceMs = 350, MaxSteps = 256;
inline bool hold_agreement(bool ready, uint64_t good, uint64_t now, uint64_t limit) {
    return ready && good && now >= good && now - good <= limit;
}
inline bool root_teleport(float distance, double seconds) {
    return distance > RootTeleportMetres && seconds > 0 && distance / seconds > RootTeleportMps;
}
inline unsigned carry_steps(float distance, double seconds) {
    if (!std::isfinite(distance) || !std::isfinite(seconds) || seconds <= 0 || distance > CarryMps * seconds + .002)
        return 0;
    const unsigned steps = unsigned(std::ceil(distance / StepMetres));
    return steps <= MaxSteps ? (steps ? steps : 1) : 0;
}
inline bool grace(uint64_t since, uint64_t now, uint64_t frequency) {
    return since && now >= since && now - since <= frequency * GraceMs / 1000;
}
}
