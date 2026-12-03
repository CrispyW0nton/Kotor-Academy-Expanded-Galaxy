#pragma once
#include <cmath>

namespace ordnance243 {
struct Direction { float x, y, z; };
struct Aim {
    float yaw = 0.f, pitch = 0.f;
    bool valid() const {
        return std::isfinite(yaw) && std::isfinite(pitch) &&
               std::fabs(yaw) <= 360.01f && std::fabs(pitch) <= 180.01f;
    }
    Direction forward() const {
        constexpr float radians = .01745329252f;
        const float y = yaw * radians, p = pitch * radians;
        const float xy = std::cos(p);
        return {xy * std::cos(y),xy * std::sin(y),-std::sin(p)};
    }
};
}
