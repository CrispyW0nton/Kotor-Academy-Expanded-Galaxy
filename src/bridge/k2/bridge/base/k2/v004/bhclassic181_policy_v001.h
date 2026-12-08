#pragma once
#include <array>
#include <cmath>
#include <cstdint>

namespace bhclassic181 {
constexpr unsigned segments = 6;
constexpr unsigned travelMs = 600, hoverMs = 350, cooldownMs = 12000;
constexpr float rise = .22f, margin = .12f;

enum class Owner { unavailable, native, paused };
inline Owner owner(bool selected, bool settled, bool world, bool paused) {
    if (!selected || !settled || !world) return Owner::unavailable;
    return paused ? Owner::paused : Owner::native;
}

struct Clock {
    uint64_t wall = 0, elapsed = 0;
    bool running = false;
    void step(uint64_t now, Owner owner) {
        if (running && owner == Owner::native && now >= wall) elapsed += now - wall;
        wall = now;
        running = owner == Owner::native;
    }
};

template <class V> float distance(V a, V b) {
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

template <class V> struct Route {
    std::array<V, segments + 1> feet{};
    unsigned choice = 0;
};
enum class Failure { none, target, takeoff, headroom, floor, sweep, angle };

template <class V, class World> Failure plan(V start, V target, World& world, Route<V>& out) {
    out = {};
    const float dx = target.x - start.x, dy = target.y - start.y;
    const float range = std::hypot(dx, dy);
    if (!(range >= 1.5f && range <= 16.f) || !(std::fabs(target.z - start.z) <= 2.f)) return Failure::target;
    V support{};
    if (!world.floor(start, support) || !(distance(start, support) <= .08f)) return Failure::takeoff;
    if (!world.headroom(support)) return Failure::headroom;

    const float x = dx / range, y = dy / range;
    const float bias = range < 4.f ? -.65f : range > 8.f ? .65f : 0.f;
    const bool startsFacing = world.shot(support, target);
    float best = -100.f;
    Failure failure = Failure::floor;
    constexpr float sides[]{1.45f, -1.45f, .85f, -.85f};
    for (unsigned i = 0; i < 4; ++i) {
        const float side = sides[i];
        const V goal{support.x + x * bias - y * side, support.y + y * bias + x * side, support.z};
        Route<V> route{};
        route.feet[0] = support;
        for (unsigned j = 1; j <= segments; ++j) {
            const float t = float(j) / segments;
            const auto previous = route.feet[j - 1];
            const V hint{support.x + (goal.x - support.x) * t, support.y + (goal.y - support.y) * t, previous.z};
            V floor{};
            if (!world.floor(hint, floor) || !(std::fabs(floor.z - support.z) <= .30f)) {
                failure = Failure::floor;
                break;
            }
            if (!world.sweep(previous, floor)) {
                failure = Failure::sweep;
                break;
            }
            route.feet[j] = floor;
            if (j == segments) route.choice = i + 1;
        }
        if (!route.choice) continue;
        const auto landing = route.feet.back();
        if (!world.headroom(landing) || !world.shot(landing, target)) {
            failure = Failure::angle;
            continue;
        }
        const float score = std::fabs(side) * .65f - .22f * std::fabs(distance(landing, target) - 6.5f) -
                            .4f * std::fabs(landing.z - support.z);
        if (score > best) {
            out = route;
            best = score;
        }
    }
    if (out.choice && (!startsFacing || best > -.9f)) return Failure::none;
    out = {};
    return failure;
}

inline bool castAdvanced(uintptr_t beforeRound, uintptr_t afterRound, uint32_t before, uint32_t after) {
    return beforeRound && beforeRound == afterRound && after == before + 1u;
}
inline bool sameOrder(uint32_t target, uint32_t current, uint32_t actor, uint32_t invalid) {
    // A retail self-use can temporarily be the current spell target.
    return current == target || current == actor || !current || current == invalid;
}
}
