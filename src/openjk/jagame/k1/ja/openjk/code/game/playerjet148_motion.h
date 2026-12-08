#pragma once
#include <algorithm>
#include <cmath>

namespace playerjet148 {

// Require a fresh press after a handback or removal, and firm support at ignition.
struct Motor {
    bool primed = false, previous = false, running = false;
    float rise = 0.f;

    void stop() {
        running = false;
        rise = 0.f;
    }

    void sample(bool held, bool qualified, bool supported) {
        if (!qualified) { *this = {}; return; }
        if (!held) {
            stop();
            primed = true;
        } else if (primed && !previous && supported) {
            running = true;
            rise = .30f;
        }
        previous = held;
    }

    float vertical(float velocity, float gravity, float dt, bool boost) {
        const float target = boost ? 240.f : rise > 0.f ? 112.f : 0.f;
        rise = std::max(0.f, rise - dt);
        return std::clamp(velocity + std::clamp((target - velocity) * 8.f + gravity,
                                               -1800.f, 2200.f) * dt, -420.f, 420.f);
    }
};

inline float tetherImpulse(float outward, float stretch, float dt) {
    return std::clamp(std::min(420.f, stretch / dt) - outward, 0.f, 1800.f * dt);
}

}
