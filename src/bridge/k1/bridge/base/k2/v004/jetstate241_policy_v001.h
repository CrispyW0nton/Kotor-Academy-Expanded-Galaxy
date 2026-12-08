//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace jetstate241 {
constexpr float maximumRiseM = 8.5f, probeM = 10.f, floorDepthM = 11.f;
constexpr float liftM = .6f, minimumRiseM = .85f, roofPaddingM = .12f, roofMarginM = .08f;
constexpr float maximumSpeedM = 4.f;
constexpr int planCadenceMs = 300, stunWindowMs = 1250;
constexpr std::uint32_t attackLock = 1u << 31, equipMelee = 1u << 30, equipRanged = 1u << 29, thermalWindow = 1u << 28;

struct Point {
    float x = 0, y = 0, z = 0;
};
inline bool finite(Point p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline float distance(Point a, Point b) {
    return std::hypot(std::hypot(a.x - b.x, a.y - b.y), a.z - b.z);
}
inline float riseCap(float fraction) {
    if (!std::isfinite(fraction) || fraction < 0.f || fraction > 1.f) return 0.f;
    return std::clamp(probeM * fraction - roofMarginM, 0.f, maximumRiseM);
}

struct Station {
    Point at{};
    float cap = 0.f;
    float score = 0.f;
    bool valid = false;
};
struct Request {
    Point origin, target;
    float rangeM = 7.f;
    bool movingAway = false;
    bool breakSight = false;
};

// Native Query owns the swept actor hull, linked entities, authored limits, floor/roof traces and a weapon ray from the
// candidate origin.
template <class Query> Station station(Request request, Query& query) {
    if (!finite(request.origin) || !finite(request.target) || !std::isfinite(request.rangeM) || request.rangeM <= 0.f)
        return {};
    const auto& from = request.origin;
    const auto& target = request.target;
    const float planar = std::hypot(from.x - target.x, from.y - target.y);
    const float dx = planar > .01f ? (from.x - target.x) / planar : 1.f;
    const float dy = planar > .01f ? (from.y - target.y) / planar : 0.f;
    constexpr float offsets[][2] = {{0, 0}, {3, 0}, {-3, 0}, {0, 3.5f}, {0, -3.5f}};
    constexpr float heights[] = {.95f, 2.7f, 4.8f, 6.5f, maximumRiseM};
    Station best;
    for (const auto& offset : offsets) {
        Point column{from.x + dx * offset[0] - dy * offset[1], from.y + dy * offset[0] + dx * offset[1], from.z};
        float floor = 0.f, cap = 0.f;
        if (!query.column(column, floor, cap) || !std::isfinite(floor) || !std::isfinite(cap) || cap < minimumRiseM)
            continue;
        float lastRise = -1.f;
        for (const float height : heights) {
            const float rise = std::min(height, cap);
            if (rise == lastRise) continue;
            lastRise = rise;
            const Point at{column.x, column.y, floor + rise};
            const float range = distance(at, target);
            const float planarRange = std::hypot(at.x - target.x, at.y - target.y);
            if (request.movingAway && (planarRange < planar + .25f || range < distance(from, target) + .25f)) continue;
            const float score =
                2.f * std::abs(range - request.rangeM) + .24f * distance(from, at) + .36f * std::abs(rise - 5.6f);
            if (best.valid && score >= best.score) continue;
            if (!query.sweep(from, at) || (!request.breakSight && !query.weaponLine(at))) continue;
            best = {at, cap, score, true};
        }
    }
    return best;
}

enum class Hit : std::uint32_t { Saber = 0, Pull, Push, Repulse, Destruction, Grapple };
constexpr bool force(Hit hit) {
    return hit >= Hit::Pull && hit <= Hit::Destruction;
}
enum class Resolution { applied, saved, immune, blocked, noEffect };
constexpr bool confirms(Hit hit, Resolution result, int before = 0, int after = 0) {
    if (result != Resolution::applied) return false;
    return hit == Hit::Saber ? after > 0 && after < before : force(hit) || hit == Hit::Grapple;
}
constexpr bool currentHit(std::uint64_t issued, std::uint64_t contact, std::uint64_t published) {
    return issued && contact >= issued && contact <= published;
}

enum class AttackOwner : unsigned { wrist, grenade, count };
struct Cancel {
    std::uint32_t host = 0, area = 0, actor = 0, generation = 0, epoch = 0, flightCue = 0, wristCue = 0;
};
struct StunWindow {
    std::uint32_t target = 0, generation = 0, cue = 0;
    int until = 0;
    bool accept(std::uint32_t id, std::uint32_t gen, std::uint32_t stamp, int now, Resolution result) {
        if (!id || !stamp || stamp == cue || result != Resolution::applied) return false;
        target = id;
        generation = gen;
        cue = stamp;
        until = now + stunWindowMs;
        return true;
    }
    bool active(std::uint32_t id, std::uint32_t gen, int now) const {
        return cue && id == target && gen == generation && now < until;
    }
};

enum class Draw { none, blade, guns };
inline Draw draw(float rangeM, float dzM, bool walkable, bool busy, bool blade, bool retreat) {
    if (!walkable || busy || !std::isfinite(rangeM) || !std::isfinite(dzM)) return Draw::none;
    if (blade) return retreat || rangeM >= 5.5f || std::abs(dzM) > 1.5f ? Draw::guns : Draw::none;
    return !retreat && rangeM <= 2.5f && std::abs(dzM) <= .8f ? Draw::blade : Draw::none;
}
}
