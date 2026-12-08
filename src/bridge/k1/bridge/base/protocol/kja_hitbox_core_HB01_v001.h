// HB01 geometry only; no ABI or native outcome changes.
#pragma once
#include <cmath>
namespace kja_hb {
inline float clamp(float v, float low, float high) {
    return std::fmin(std::fmax(v, low), high);
}
inline bool positive(float v) {
    return std::isfinite(v) && v > 0.f;
}
// Separate movement bounds from attack bounds. Inscribe the expanded movement square in the circle with radius (body
// radius + moving actor half-width). Retain existing human-scale collision; large bodies no longer add diagonal overlap
// beyond that circle. Units cancel: arguments may be metres or JA units.
inline float movement_radius(float body, float mover) {
    if (!positive(body) || !positive(mover)) return body;
    return std::fmin(body, std::fmax(mover, (body + mover) * 0.7071067811865475244f - mover));
}
struct Bounds {
    float radius, height, offset, xy_scale, z_scale;
};
inline Bounds bounds(float radius, float height, float units, bool g2) {
    Bounds b{radius * units, height * units, 24.f, 1.f, 1.f};
    if (g2) {
        // Reborn uses the standard humanoid box: +/-15, -24..40. A proxy remains an approximation of the visible K2
        // mesh.
        b.xy_scale = b.radius / 15.f;
        b.z_scale = b.height / 64.f;
        b.offset = 24.f * b.z_scale; // keep the scaled Ghoul2 feet on K2's feet plane
    }
    return b;
}
}
