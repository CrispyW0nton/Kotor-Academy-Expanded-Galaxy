#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>
namespace kja_fpv03 {
// Retail projection uses vertical degrees and a 5 cm near plane. JA's exported horizontal/vertical pair already
// participated in CAM01's swept cube. A wider native projection is permitted only inside that SAME solved cube.
struct Projection {
    float horizontal = 0, vertical = 0, radius = 0;
    bool limited = false;
};
// `max` is the upper clamp of the requested angle ([kja] first_person_hfov_max). The CAM01 cube cap below still
// applies. The cap keeps the near-plane corners (near_plane * sqrt(1 + tan_h^2 + tan_v^2)) inside the swept radius;
// (Not named `near`: <windows.h> defines near/far as empty macros.)
inline Projection projection(float hx, float vy, float aspect, float units, float requested, float max = 105.f,
                             float near_plane = .05f) {
    constexpr float rad = 0.017453292519943295f;
    if (!std::isfinite(hx) || !std::isfinite(vy) || !std::isfinite(aspect) || !std::isfinite(units) || hx <= 0 ||
        hx >= 170 || vy <= 0 || vy >= 170 || aspect <= 0 || units <= 0)
        return {};
    const float tx = std::tan(hx * rad * .5f), ty = std::tan(vy * rad * .5f);
    const float radius = std::max(4.f / units, .05f * std::sqrt(1 + tx * tx + ty * ty));
    // The shipped JA baseline is cg_fov 80. Scaling tangent preserves a zoomed or effect-modified incoming projection
    // instead of replacing every sample with the base FOV. 0 keeps the incoming angle. 95 is an unreviewed candidate.
    float desired = tx;
    if (std::isfinite(requested) && requested > 0) {
        requested = std::clamp(requested, 80.f, std::isfinite(max) ? std::clamp(max, 80.f, 169.f) : 105.f); // Was 105
        desired *= std::tan(requested * rad * .5f) / std::tan(80.f * rad * .5f);
    }
    const float n = std::isfinite(near_plane) && near_plane > 0 ? near_plane : .05f;
    const float cap = std::sqrt(std::max(0.f, ((radius / n) * (radius / n) - 1) / (1 + 1 / (aspect * aspect))));
    const float tangent = std::min(desired, cap);
    if (!std::isfinite(tangent) || tangent <= 0) return {};
    return {2 * std::atan(tangent) / rad, 2 * std::atan(tangent / aspect) / rad, radius, desired > cap};
}
struct Identity {
    uintptr_t module = 0, camera = 0, creature = 0, gob = 0, model = 0, root = 0, node = 0;
    uint32_t actor = 0, area = 0, equipment = 0;
    bool same(const Identity& b) const {
        return module == b.module && camera == b.camera && creature == b.creature && gob == b.gob && model == b.model &&
               root == b.root && node == b.node && actor == b.actor && area == b.area && equipment == b.equipment;
    }
};
struct Pause {
    Identity identity{};
    uint64_t at = 0;
    bool ready = false, holding = false;
    void clear() { *this = {}; }
    void remember(const Identity& current, uint64_t now) {
        identity = current;
        at = now;
        ready = true;
        holding = false;
    }
    bool enter(const Identity& current, uint64_t now, bool ordinary_pause, unsigned max_age) {
        if (!ready || !ordinary_pause || !identity.same(current) || now < at || (!holding && now - at > max_age)) {
            clear();
            return false;
        }
        holding = true;
        return true;
    }
};
}
