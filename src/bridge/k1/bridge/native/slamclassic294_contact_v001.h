#pragma once
#include <cmath>
#include <cstdint>

namespace slam294_contact {
struct Key {
    std::uint32_t cast{}, victim{}, caster{}, area{}, epoch{}, row{}, generation{};
    std::uint64_t effect{}; // independently re-read native post-save lifetime witness
    bool same(const Key& k) const {
        return cast && victim && caster && area && epoch && generation && effect && (row == 310 || row == 311) &&
               cast == k.cast && victim == k.victim && caster == k.caster && area == k.area && epoch == k.epoch &&
               generation == k.generation && effect == k.effect && row == k.row;
    }
};
struct Point {
    float x{}, y{}, z{};
};
inline bool finite(Point p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
struct Receipt {
    Key key{};
    std::uint32_t frame{};
    Point hit{};
};

// The endpoints are the same visible skinned vertex in two native animated frames. Ray contact must lie on its
// descending segment and coincide with a walkable floor at the hit XY. The endpoints alone cannot certify a floor on a
// ledge.
template <class World> bool supportingFloor(World& world, Point from, Point to, Point& contact) {
    if (!finite(from) || !finite(to) || from.z <= to.z + .001f) return false;
    float oldFloor{}, newFloor{};
    if (!world.floor(from, oldFloor) || !world.floor(to, newFloor) || !std::isfinite(oldFloor) ||
        !std::isfinite(newFloor) || from.z <= oldFloor + .003f || to.z > newFloor + .003f)
        return false;
    auto end = to;
    end.z -= .003f; // same three-millimetre contact skin as the endpoint test
    Point hit{};
    if (!world.hit(from, end, hit) || !finite(hit)) return false;
    float floor{};
    if (!world.floor(hit, floor) || !std::isfinite(floor) || std::fabs(hit.z - floor) > .006f) return false;
    const float t = (from.z - hit.z) / (from.z - end.z);
    if (t < 0.f || t > 1.f) return false;
    const float dx = from.x + (end.x - from.x) * t - hit.x;
    const float dy = from.y + (end.y - from.y) * t - hit.y;
    if (dx * dx + dy * dy > .006f * .006f) return false;
    contact = hit;
    return true;
}

struct Flight {
    Key key{};
    std::uint32_t stamp{};
    bool sampled{}, airborne{}, consumed{}, invalid{};
    Receipt pending{};
    void cancel() { *this = {}; }

    template <class World>
    bool observe(const Key& live, std::uint32_t frame, float cursor, float previousCursor, float holdStart,
                 float dropStart, Point from, Point lowest, World& world, Receipt& out) {
        if (!key.same(live) || consumed || invalid || (sampled && std::int32_t(frame - stamp) <= 0) ||
            !std::isfinite(cursor) || !std::isfinite(previousCursor) || cursor <= previousCursor ||
            !std::isfinite(holdStart) || !std::isfinite(dropStart) || holdStart <= 0.f || dropStart < holdStart ||
            !finite(lowest))
            return false;
        const bool wasAirborne = airborne;
        pending = {};
        sampled = true;
        stamp = frame;
        float floor{};
        if (!world.floor(lowest, floor) || !std::isfinite(floor)) {
            invalid = true;
            return false;
        }
        if (cursor >= holdStart - .001f && cursor <= dropStart + .001f && lowest.z - floor > .15f) airborne = true;
        Point hit{};
        if (!wasAirborne || cursor <= dropStart || !supportingFloor(world, from, lowest, hit)) return false;
        pending = {live, frame, hit};
        out = pending;
        return true;
    }

    bool take(const Receipt& receipt) {
        if (!airborne || consumed || invalid || !sampled || stamp != receipt.frame || !key.same(receipt.key) ||
            !pending.key.same(receipt.key) || pending.hit.x != receipt.hit.x || pending.hit.y != receipt.hit.y ||
            pending.hit.z != receipt.hit.z)
            return false;
        consumed = true; // precedes RunScript, also final on a native refusal
        return true;
    }
};
}
