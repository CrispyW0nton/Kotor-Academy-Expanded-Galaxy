// GPL-2.0-only. CAMFIX13P v001 pure orbit framing; metres/degrees, no engine or ABI dependencies.
#pragma once
#include <cmath>
#include <algorithm>
namespace kja_camfix13p {
inline float pitch(float requested, float eye, float pivotAboveEye, float range, float maxHeight) {
    if (!std::isfinite(requested) || !std::isfinite(eye) || !std::isfinite(pivotAboveEye)
        || !std::isfinite(range) || !(range > .001f) || !std::isfinite(maxHeight)) return requested;
    const float rise = std::clamp((maxHeight-eye-pivotAboveEye)/range, -1.f, 1.f);
    const float limit = std::asin(rise)*57.295779513f;
    return std::min(requested, limit); // constant radius; never a combat-only range cap
}
inline bool actor(bool hasClient, int type, int playerType, int npcType) {
    return hasClient || type == playerType || type == npcType;
}
}
