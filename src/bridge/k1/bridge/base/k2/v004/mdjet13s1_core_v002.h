#pragma once
// Original MDJET13S1 policy. Metres, monotonic wall milliseconds. No damage or native calls.
#include <cstdint>
#include <cmath>
namespace mdjet13s1_core {
constexpr uint32_t TimeoutMs = 2000, RiseMs = 220, HoverEndMs = 500, LandMs = 1100, CooldownMs = 2500;
constexpr float RiseM = .65f;
struct Vec {
    float x = 0, y = 0, z = 0;
};
inline bool finite(Vec p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline bool same(Vec a, Vec b, float e = .08f) {
    return finite(a) && finite(b) && std::fabs(a.x - b.x) <= e && std::fabs(a.y - b.y) <= e &&
           std::fabs(a.z - b.z) <= e;
}
enum Phase : uint32_t { Idle, Boost, Hover, Descend, Landed, Aborted };
struct Context {
    bool enabled = false, feat = false, ground = false, landing = false, clear = false, world = false;
    uint32_t session = 0, actor = 0, area = 0, epoch = 0, serial = 0;
    uint64_t now = 0;
    Vec anchor{};
};
inline bool permitted(const Context& c) {
    return c.enabled && c.feat && c.ground && c.landing && c.clear && c.world && c.session && c.actor && c.area &&
           c.epoch && c.serial && finite(c.anchor);
}
struct Plan {
    Phase phase = Idle;
    float height = 0;
    bool thrust = false, land = false;
};
inline Plan sample(uint64_t elapsed) {
    if (elapsed >= TimeoutMs) return {Aborted, 0, false, false};
    if (elapsed >= LandMs) return {Landed, 0, false, true};
    if (elapsed < RiseMs) {
        float t = float(elapsed) / RiseMs;
        return {Boost, RiseM * t * t * (3 - 2 * t), true, false};
    }
    if (elapsed < HoverEndMs) return {Hover, RiseM, true, false};
    float t = float(elapsed - HoverEndMs) / (LandMs - HoverEndMs);
    return {Descend, RiseM * (1 - t * t * (3 - 2 * t)), false, false};
}
// Consume every observed grant once, including a refused grant. A new consumer baselines the current serial. Thus a JA
// restart or a blocked first offer cannot replay an old boost later.
struct Receiver {
    uint32_t session = 0, serial = 0;
    bool offer(uint32_t producer, uint32_t id, bool enabled, uint32_t issued_ms, uint32_t now_ms) {
        if (!producer) return false;
        if (session != producer) {
            session = producer;
            serial = id;
            return false;
        }
        if (!id || id == serial) return false;
        serial = id;
        return enabled && uint32_t(now_ms - issued_ms) < TimeoutMs;
    }
};
struct Flight {
    Phase phase = Idle;
    Context scope{};
    uint64_t started = 0, ready_at = 0;
    bool active() const { return phase == Boost || phase == Hover || phase == Descend; }
    bool begin(const Context& c) {
        if (active() || c.now < ready_at || !permitted(c)) return false;
        scope = c;
        started = c.now;
        phase = Boost;
        return true;
    }
    void abort() { phase = Aborted; }
    Plan step(const Context& c) {
        if (!active()) return {phase, 0, false, false};
        if (!c.world || !c.enabled || !c.feat || !c.landing || !c.clear || c.session != scope.session ||
            c.actor != scope.actor || c.area != scope.area || c.epoch != scope.epoch || c.serial != scope.serial ||
            !same(c.anchor, scope.anchor, .001f) || c.now < started) {
            abort();
            ready_at = c.now + CooldownMs;
            return {Aborted, 0, false, false};
        }
        Plan p = sample(c.now - started);
        phase = p.phase;
        if (!active()) ready_at = c.now + CooldownMs;
        return p;
    }
};
} // namespace mdjet13s1_core
