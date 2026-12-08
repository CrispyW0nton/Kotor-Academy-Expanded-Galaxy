#pragma once
#include "chargen_camera_CCCAM02_v002.h"

// View intent belongs to the portrait session, not its replaceable camera/Gobs.
namespace kja_cccam02 {
struct ViewState {
    bool configured = false, body = false, fitted = false;
    float distance = 0;
    bool request(bool want_body) {
        if (configured && body == want_body) return false;
        configured = true;
        body = want_body;
        fitted = false;
        distance = 0;
        return true;
    }
    bool fit(float value) {
        if (!configured || fitted || !std::isfinite(value) || value < .1f || value > 30.f) return false;
        distance = value;
        fitted = true;
        return true;
    }
    bool wheel(int delta, bool foreground, bool eligible, bool dragging) {
        if (!delta || !foreground || !eligible || dragging || !configured || !fitted) return false;
        // DirectInput uses 120 units per notch; retain fractional high-res input.
        const float notches = (std::max)(-32.f, (std::min)(32.f, float(delta) / 120.f));
        distance = (std::max)(.1f, (std::min)(30.f, distance * std::pow(.90f, notches)));
        return true;
    }
};
inline bool frame_distance(V3 target, Q4 q, const Window& w, float aspect, float fov, float depth, Shot& shot) {
    if (!finite(target) || !normalize(q) || !std::isfinite(aspect) || aspect < .2f || aspect > 8 ||
        !std::isfinite(fov) || fov < 5 || fov > 120 || !std::isfinite(depth) || depth < .1f || depth > 30.f)
        return false;
    const float sy = std::tan(fov * .5f * deg);
    const V3 ray = add(rotate(q, {0, 0, -1}),
                       add(mul(rotate(q, {1, 0, 0}), w.cx * sy * aspect), mul(rotate(q, {0, 1, 0}), w.cy * sy)));
    shot = {sub(target, mul(ray, depth)), depth};
    return finite(shot.camera);
}
} // namespace kja_cccam02
