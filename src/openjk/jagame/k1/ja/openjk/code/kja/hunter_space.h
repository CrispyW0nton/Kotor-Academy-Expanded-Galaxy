#pragma once
#include <algorithm>
#include <cmath>

namespace hunter_space {
// The kit publishes distances in metres. Projectile splash and the flying
// actor's hull are in OpenJK world units.
inline bool clearOfSplash(float distanceUnits, float unitsPerMetre, float hullRadius, float blastRadius) {
    return std::isfinite(distanceUnits) && std::isfinite(unitsPerMetre) && unitsPerMetre > 0.f &&
        std::isfinite(hullRadius) && hullRadius >= 0.f && std::isfinite(blastRadius) && blastRadius > 0.f &&
        distanceUnits > blastRadius + hullRadius + .35f * unitsPerMetre;
}

// Positive speed approaches the target. Preserve the stock seeker strafe and
// height change while steering radially toward an available wrist weapon's band.
inline float approachSpeed(float range, bool flameAvailable, bool missileAvailable) {
    if (!std::isfinite(range) || range <= 0.f) return 0.f;
    if (flameAvailable && range >= 1.6f && range < 4.6f)
        return std::clamp((range - 2.45f) * 1.35f, -1.2f, 1.8f);
    if (missileAvailable && range >= 3.f && range < 7.5f)
        return std::clamp((range - 6.8f) * 1.25f, -1.8f, 1.f);
    return 0.f;
}
}
