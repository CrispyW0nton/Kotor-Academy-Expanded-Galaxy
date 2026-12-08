#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace trackrocket243 {
enum class Mode : uint32_t { Normal, Tracking };
constexpr unsigned trackingMask = 1u << 16;
constexpr int defaultWeight = 75;
constexpr unsigned blastSlots = 8;
constexpr unsigned blastCapacity = 64;
constexpr float blastRadius = 128.f;
inline float mineRadius(float units, bool k1) {
    return std::isfinite(units) && units > 0.f ? units * (k1 ? 3.3f : 4.f) : blastRadius;
}
inline int minorFragDamage(bool k1, float fraction) {
    if (k1) return 18;
    fraction = std::clamp(fraction, 0.f, 1.f);
    const int squaredPercent = int(10000.f * fraction * fraction);
    return std::max(2, 27 - 27 * squaredPercent / 10000);
}
inline int reflexMineDamage(int amount, unsigned saved, bool evasion) {
    return saved > 1 || (saved && evasion) ? 0 : saved ? amount / 2 : amount;
}

struct Vec {
    float x = 0, y = 0, z = 0;
    Vec operator+(Vec v) const { return {x + v.x, y + v.y, z + v.z}; }
    Vec operator-(Vec v) const { return {x - v.x, y - v.y, z - v.z}; }
    Vec operator*(float n) const { return {x * n, y * n, z * n}; }
};
inline float dot(Vec a, Vec b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline float length(Vec v) {
    return std::sqrt(dot(v, v));
}
inline bool finite(Vec v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
struct Identity {
    uint32_t id = 0, generation = 0;
    bool operator==(Identity v) const { return id == v.id && generation == v.generation; }
    explicit operator bool() const { return id && id != 0x7f000000u; }
};
struct Guidance {
    Identity target{};
    int entity = -1;
    int lastStep = -1;
    bool deflected = false;
    void clear() {
        target = {};
        entity = -1;
    }
    void redirect() {
        deflected = true;
        clear();
    }
};
template <class Roll> Mode enemyMode(bool enabled, bool eligible, int weight, Roll roll) {
    return enabled && eligible && roll() < std::clamp(weight, 0, 100) ? Mode::Tracking : Mode::Normal;
}
inline bool canUse(Mode mode, bool launcher, bool learned) {
    return launcher && (mode == Mode::Normal || (mode == Mode::Tracking && learned));
}
inline bool steer(Guidance& guide, Identity observed, bool visible, Vec origin, Vec target, Vec motion, Vec current,
                  float elapsed, Vec& next) {
    if (!guide.target || guide.deflected) return false;
    if (!(guide.target == observed)) {
        guide.clear();
        return false;
    }
    if (!visible || !finite(origin) || !finite(target) || !finite(motion) || !finite(current) ||
        !std::isfinite(elapsed) || elapsed <= 0.f)
        return false;
    const float speed = length(current);
    const Vec offset = target - origin;
    const float range = length(offset);
    if (!(speed > 1.f && range > 1.f) || !std::isfinite(speed) || !std::isfinite(range)) return false;
    const Vec aim = offset + motion * std::min(range / speed, .075f);
    const float distance = length(aim);
    if (!(distance > 1.f) || !std::isfinite(distance)) return false;
    const Vec desired = aim * (1.f / distance);
    const Vec direction = current * (1.f / speed);
    // Steering cannot reverse a missile that has already passed its target.
    if (dot(direction, desired) <= 0.f) {
        guide.clear();
        return false;
    }
    const float amount = std::clamp(elapsed * 15.f, 0.f, 1.f);
    const Vec adjusted = direction * (1.f - amount) + desired * amount;
    next = adjusted * (speed / length(adjusted));
    return finite(next);
}

enum class Deflection : uint32_t { None, Push, Catch };
struct Blast {
    uint32_t host = 0, area = 0, epoch = 0, cue = 0, serial = 0, when = 0;
    Identity shooter{}, source{};
    Deflection deflection = Deflection::None;
    uint32_t cast = 0, count = 0;
    Vec impact{};
    Identity victims[blastCapacity]{};
    float fraction[blastCapacity]{};

    bool add(Identity body, float distance = 0.f) {
        if (!body || body.id == source.id || count >= blastCapacity || !std::isfinite(distance)) return false;
        for (unsigned n = 0; n < count; ++n)
            if (victims[n].id == body.id) return false;
        victims[count] = body;
        fraction[count++] = distance;
        return true;
    }
    bool matches(uint32_t pid, uint32_t map, uint32_t lease, uint32_t action, Identity owner, uint32_t expectedSerial,
                 uint32_t now) const {
        return serial && (!expectedSerial || serial == expectedSerial) && host == pid && area == map &&
               epoch == lease && cue == action && shooter == owner && now - when <= 750u && source && finite(impact) &&
               count <= blastCapacity;
    }
};
}
