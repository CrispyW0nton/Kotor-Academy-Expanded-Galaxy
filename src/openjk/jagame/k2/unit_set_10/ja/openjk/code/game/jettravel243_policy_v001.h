#ifndef KJA_JETTRAVEL243_POLICY_V001_H
#define KJA_JETTRAVEL243_POLICY_V001_H
#include <algorithm>
#include <cmath>

namespace jettravel243 {
constexpr float cruiseRate = 8.f, boostRate = 14.f;
constexpr float planarSpeed = 4.8f, climbSpeed = 3.4f, descendSpeed = 3.0f;

struct Motor {
    bool primed = false, previous = false, running = false, airborne = false;
    float lift = 0.f;

    void stop() { running = airborne = false; lift = 0.f; }
    void sample(bool down, bool qualified, bool clear, bool grounded) {
        if (!qualified) { *this = {}; return; }
        const bool edge = primed && down && !previous;
        previous = down;
        if (!down) primed = true;
        if (!edge) return;
        if (running) stop();
        else if (clear) {
            running = true;
            airborne = !grounded;
            lift = grounded ? .30f : 0.f;
        }
    }

    bool contact(bool grounded) {
        if (!running) return false;
        if (!grounded) airborne = true;
        if (!grounded || !airborne) return false;
        stop();
        return true;
    }

    float vertical(float velocity, float dt, float units, bool ascend, bool descend) {
        if (descend) lift = 0.f;
        const int verticalInput = int(ascend) - int(descend);
        const float target = verticalInput > 0 ? climbSpeed : verticalInput < 0 ? -descendSpeed :
                             lift > 0.f ? 1.65f : 0.f;
        lift = std::max(0.f, lift - dt);
        return velocity + std::clamp((target * units - velocity) * 8.f, -24.f * units, 28.f * units) * dt;
    }
};

inline bool ignitionClear(bool supported, bool headroom, bool descendingNearFloor) {
    return supported && headroom && !descendingNearFloor;
}

// Inputs are projections of actual velocity in the actor's yaw frame. As in
// stock flight, travel direction and facing may differ. All takes own legs only.
enum class Direction { neutral, forward, backward, left, right };
inline Direction direction(float forward, float right, float units) {
    if (!std::isfinite(forward) || !std::isfinite(right) || !std::isfinite(units) || units <= 0.f)
        return Direction::neutral;
    const float threshold = 1.3f * units;
    if (std::fabs(right) > 1.5f * std::fabs(forward) && std::fabs(right) > threshold)
        return right > 0.f ? Direction::right : Direction::left;
    if (std::fabs(forward) > threshold) return forward > 0.f ? Direction::forward : Direction::backward;
    return Direction::neutral;
}

inline bool bladeDisengage(bool realBelt, bool blade, bool visible, float range, bool latched) {
    return realBelt && blade && (latched || (visible && range >= 0.f && range <= 2.5f));
}

constexpr unsigned beltRevisionShift = 8;
constexpr unsigned beltRevisionMask = 0x00ffffffu;
inline unsigned beltRevision(unsigned mask) { return mask >> beltRevisionShift; }
inline unsigned nextBeltRevision(unsigned current) { return current % beltRevisionMask + 1; }
}
#endif
