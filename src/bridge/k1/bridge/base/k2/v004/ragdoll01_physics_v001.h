//  RAGDOLL01. Original KJA presentation physics. KJK design credit: o2k and the kjk contributors (MIT).
#pragma once
#include "pose_core_v004.h"
#include <array>
#include <vector>
#include <limits>

namespace rag01 {
using kja_pose::V;
using kja_pose::T;
using kja_pose::length;
using kja_pose::dot;
using kja_pose::cross;
using kja_pose::unit;
using kja_pose::mul;
using kja_pose::rotate;
using kja_pose::inverse;
constexpr double step = 1.0 / 120.0;
inline V limited(V v, double cap) {
    const double n = length(v);
    return n > cap ? v * (cap / n) : v;
}
inline V point(const T& t, V p) {
    return t.p + rotate(t, p);
}
inline T turn(V w) {
    const double a = length(w);
    if (a < 1e-10) return {};
    const double k = std::sin(.5 * a) / a;
    return kja_pose::quaternion(w.x * k, w.y * k, w.z * k, std::cos(.5 * a));
}
inline V logrot(T t) {
    float q[4];
    kja_pose::to_quat(t, q);
    const double sign = q[3] < 0 ? -1. : 1.;
    const V v = {q[0] * sign, q[1] * sign, q[2] * sign};
    const double n = length(v);
    return n > 1e-10 ? v * (2 * std::atan2(n, std::abs(q[3])) / n) : V{};
}

struct Shape {
    int node = -1, parent = -1;
    V centre{}, axis{0, 0, 1}, halfBox{}, boxAxis[3]{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    double half = 0, radius = 0, mass = 0;
    bool metal = false, hinge = false;
    V joint{}, hingeAxis{};
};
inline Shape fit(int node, const std::vector<V>& pts, const T& bone, bool metal) {
    Shape s;
    s.node = node;
    s.metal = metal;
    if (pts.size() < 3 || !std::all_of(pts.begin(), pts.end(), [](V p) { return kja_pose::finite(p); })) return s;
    V mean{};
    for (auto p : pts) mean = mean + p;
    mean = mean * (1. / pts.size());
    double cov[3][3]{};
    for (auto p : pts) {
        const V d = p - mean;
        const double x[3] = {d.x, d.y, d.z};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) cov[i][j] += x[i] * x[j];
    }
    int k = cov[0][0] >= cov[1][1] ? 0 : 1;
    if (cov[2][2] > cov[k][k]) k = 2;
    V axis = {double(k == 0), double(k == 1), double(k == 2)};
    for (int n = 0; n < 10; ++n) {
        V next = {cov[0][0] * axis.x + cov[0][1] * axis.y + cov[0][2] * axis.z,
                  cov[1][0] * axis.x + cov[1][1] * axis.y + cov[1][2] * axis.z,
                  cov[2][0] * axis.x + cov[2][1] * axis.y + cov[2][2] * axis.z};
        if (length(next) < 1e-12) return s;
        axis = unit(next);
    }
    double lo = 1e20, hi = -1e20;
    std::vector<double> radial;
    V low{1e20, 1e20, 1e20}, high{-1e20, -1e20, -1e20};
    const T inv = inverse(bone);
    for (auto p : pts) {
        const V d = p - mean;
        const double z = dot(d, axis);
        lo = std::min(lo, z);
        hi = std::max(hi, z);
        radial.push_back(length(d - axis * z));
        const V b = point(inv, p);
        low = {std::min(low.x, b.x), std::min(low.y, b.y), std::min(low.z, b.z)};
        high = {std::max(high.x, b.x), std::max(high.y, b.y), std::max(high.z, b.z)};
    }
    const auto quant = radial.begin() + (radial.size() - 1) * 65 / 100;
    std::nth_element(radial.begin(), quant, radial.end());
    s.radius = std::clamp(*quant, .012, 2.);
    s.axis = axis;
    s.half = std::max(0., (hi - lo) * .5 - s.radius);
    s.centre = mean + axis * ((lo + hi) * .5);
    s.halfBox = (high - low) * .5;
    if (metal) {
        s.centre = point(bone, (low + high) * .5);
        for (int i = 0; i < 3; ++i) s.boxAxis[i] = rotate(bone, {double(i == 0), double(i == 1), double(i == 2)});
    }
    s.mass = std::clamp(metal ? 8 * s.halfBox.x * s.halfBox.y * s.halfBox.z
                              : kja_pose::pi * s.radius * s.radius * (2 * s.half + 4 * s.radius / 3),
                        .0001, 50.);
    return s;
}
struct Body {
    Shape shape;
    V x{}, v{}, w{}, travelOrigin{};
    T rotation{};
    double invMass = 0, invInertia = 0;
    bool detached = false, parked = false;
    explicit Body(Shape s) : shape(s), x(s.centre), travelOrigin(s.centre), invMass(1. / s.mass) {
        const double size = s.metal ? length(s.halfBox) : s.half + s.radius;
        invInertia = invMass / std::max(.001, size * size * .4);
    }
    V at(V initial) const { return x + rotate(rotation, initial - shape.centre); }
    double reach(V direction) const {
        if (!shape.metal) return shape.radius + shape.half * std::abs(dot(rotate(rotation, shape.axis), direction));
        const double sizes[] = {shape.halfBox.x, shape.halfBox.y, shape.halfBox.z};
        double extent = 0;
        for (unsigned i = 0; i < 3; ++i)
            extent += sizes[i] * std::abs(dot(rotate(rotation, shape.boxAxis[i]), direction));
        return extent;
    }
    V support() const {
        if (!shape.metal) {
            V a = rotate(rotation, shape.axis);
            return x + a * ((a.z > 0 ? -1. : 1.) * shape.half) - V{0, 0, shape.radius};
        }
        V result = x;
        const double sizes[] = {shape.halfBox.x, shape.halfBox.y, shape.halfBox.z};
        for (int i = 0; i < 3; ++i) {
            const V a = rotate(rotation, shape.boxAxis[i]);
            if (std::abs(a.z) > 1e-6) result = result + a * (a.z > 0 ? -sizes[i] : sizes[i]);
        }
        return result;
    }
    void angular(V d) { rotation = mul(turn(limited(d, .22)), rotation); }
};

inline double segments(V p, V q, V a, V b, double& along);
inline double capsule_gap(const Body& a, const Body& b, V& out) {
    const V ad = rotate(a.rotation, a.shape.axis) * a.shape.half;
    const V bd = rotate(b.rotation, b.shape.axis) * b.shape.half;
    double u = 0;
    const double gap = segments(a.x - ad, a.x + ad, b.x - bd, b.x + bd, u);
    const V p = a.x + ad * (2 * u - 1), start = b.x - bd, d = bd * 2;
    const double len2 = dot(d, d), v = len2 > 1e-12 ? std::clamp(dot(p - start, d) / len2, 0., 1.) : 0.;
    out = unit(start + d * v - p);
    if (length(out) < .5) out = unit(b.x - a.x);
    return gap - a.shape.radius - b.shape.radius;
}
struct Pair {
    unsigned a, b;
    double permittedOverlap;
};

// Distances outside the fitted proxy. A cut must reach the same point on the blade as its authored seam, even when the
// other end touches a different limb.
inline double proxy_distance(V witness, const Shape& shape) {
    const V d = witness - shape.centre;
    if (shape.metal) {
        const V excess = {std::max(0., std::abs(dot(d, shape.boxAxis[0])) - shape.halfBox.x),
                          std::max(0., std::abs(dot(d, shape.boxAxis[1])) - shape.halfBox.y),
                          std::max(0., std::abs(dot(d, shape.boxAxis[2])) - shape.halfBox.z)};
        return length(excess);
    }
    const double t = std::clamp(dot(d, shape.axis), -shape.half, shape.half);
    return std::max(0., length(d - shape.axis * t) - shape.radius);
}

enum class WallResult { clear, blocked, unavailable };
struct WallHit {
    WallResult result = WallResult::unavailable;
    V point{};
};
// Probe the diagonal, then constrain each signed axis for oblique movement. The room query supplies an impact point, so
// no face normal is assumed.
template <class Trace>
bool clip_room(Body& body, V previous, Trace& trace, const V* loot = nullptr, double radius = 0.) {
    // The destination is already inside the disc. Separate axis sweeps can still produce a point outside it, so
    // constrain each accepted segment.
    const bool contain = loot && std::hypot(previous.x - loot->x, previous.y - loot->y) <= radius + 1e-8;
    const V movement = {body.x.x - previous.x, body.x.y - previous.y, 0};
    if (length(movement) < 1e-6) return true;
    V origin = {previous.x, previous.y, std::max(previous.z, body.x.z)};
    auto sweep = [&](V delta, double& distance) {
        const double travel = length(delta);
        distance = 0;
        if (travel < 1e-6) return WallResult::clear;
        const V heading = delta * (1. / travel);
        const double padding = body.reach(heading) + .003;
        const auto hit = trace(origin, origin + heading * (travel + padding));
        if (hit.result == WallResult::clear) distance = travel;
        if (hit.result == WallResult::blocked && kja_pose::finite(hit.point)) {
            const double along = dot(hit.point - origin, heading);
            if (along >= 0 && along <= travel + padding + .002 && length(hit.point - (origin + heading * along)) <= .01)
                distance = std::clamp(along - padding, 0., travel);
        }
        return hit.result;
    };
    double distance = 0;
    switch (sweep(movement, distance)) {
        case WallResult::clear:
            // A clear diagonal ray can miss the full proxy reach along either axis.
            if (movement.x == 0. || movement.y == 0.) return true;
            break;
        case WallResult::unavailable: return false;
        case WallResult::blocked: break;
    }
    // Keep both tangent possibilities at corners, without traversing a blocked axis.
    for (const V axis : {V{movement.x, 0, 0}, V{0, movement.y, 0}}) {
        if (sweep(axis, distance) == WallResult::unavailable) return false;
        const double amount = length(axis);
        if (amount < 1e-6) continue;
        const V heading = axis * (1. / amount);
        if (contain) {
            const V relative = {origin.x - loot->x, origin.y - loot->y, 0};
            const double along = dot(relative, heading);
            const double exit =
                -along + std::sqrt(std::max(0., along * along + radius * radius - dot(relative, relative)));
            distance = std::min(distance, std::max(0., exit));
        }
        origin = origin + axis * (distance / amount);
    }
    body.x.x = origin.x;
    body.x.y = origin.y;
    return true;
}

// Driven at the proximal neck/upper-torso point. Body positions are in K2 metres.
struct AnchorDrive {
    int body = -1;
    V point{}, target{};
};
constexpr double anchorSpring = 160.; // s^-2, mass-normalized
constexpr double anchorDamping = 24.; // s^-1
constexpr double anchorSpeed = 6.;
constexpr double anchorTravel = 9.;   // metres from the captured drive point
constexpr double heldStepLimit = .10; // metres per proxy per 120 Hz substep
constexpr size_t corpseCapacity = 16;
template <class Pool> auto free_corpse(Pool& pool) {
    return std::find_if(pool.begin(), pool.end(), [](const auto& slot) { return !slot; });
}

enum class HoldEnd {
    keep,
    key_up,
    cap,
    hit,
    knockdown,
    no_force,
    pause,
    menu,
    focus,
    cutscene,
    area,
    save,
    load,
    inactive,
    stale,
    range
};
inline const char* hold_end_name(HoldEnd end) {
    switch (end) {
        case HoldEnd::keep: return "none";
        case HoldEnd::key_up: return "f_up";
        case HoldEnd::cap: return "hold_cap";
        case HoldEnd::hit: return "caster_hit";
        case HoldEnd::knockdown: return "caster_knockdown";
        case HoldEnd::no_force: return "out_of_force";
        case HoldEnd::pause: return "pause";
        case HoldEnd::menu: return "menu";
        case HoldEnd::focus: return "focus";
        case HoldEnd::cutscene: return "cutscene";
        case HoldEnd::area: return "area";
        case HoldEnd::save: return "save";
        case HoldEnd::load: return "load";
        case HoldEnd::inactive: return "inactive";
        case HoldEnd::stale: return "stale";
        case HoldEnd::range: return "range";
    }
    return "invalid";
}
inline HoldEnd hold_end(HoldEnd boundary, bool fresh, bool hit, bool knocked, int force, uint64_t now,
                        uint64_t deadline, bool inRange, bool held, bool samePress) {
    if (boundary != HoldEnd::keep) return boundary;
    if (hit) return HoldEnd::hit;
    if (knocked) return HoldEnd::knockdown;
    if (force <= 0) return HoldEnd::no_force;
    if (now >= deadline) return HoldEnd::cap;
    if (!fresh || !samePress) return HoldEnd::stale;
    if (!inRange) return HoldEnd::range;
    return held ? HoldEnd::keep : HoldEnd::key_up;
}
inline bool held_death(bool authorized, bool holding, bool keyDown, bool coherent, bool protectedBody, unsigned slot) {
    return authorized && holding && keyDown && coherent && !protectedBody && slot < 7;
}
inline V grip_target(V hand, double yaw, double pitch, double distance, unsigned slot) {
    const double skew = pitch - kja_pose::pi / 18.;
    const double side = double((slot + 1) / 2) * (38. / 36.) * (slot % 2 ? 1. : -1.);
    return hand + V{std::cos(skew) * std::cos(yaw) * distance - std::sin(yaw) * side,
                    std::cos(skew) * std::sin(yaw) * distance + std::cos(yaw) * side,
                    -std::sin(skew) * distance + double(slot / 3) * (10. / 36.)};
}
inline V grip_launch(bool massGrip, double yaw, double pitch, V measured) {
    // Single GRIP's existing deliberate release uses its traced carry velocity, with a 4u/s dead zone.
    const V aim{std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), -std::sin(pitch)};
    const V base = massGrip                       ? limited(aim * (420. / 36.) + V{0, 0, 80. / 36.}, 500. / 36.)
                   : length(measured) >= 4. / 36. ? limited(measured, 500. / 36.)
                                                  : V{};
    return limited(base + limited(measured, 3.), 500. / 36.);
}
struct ImpactOnce {
    bool armed = false;
    bool consume() {
        if (!armed) return false;
        armed = false;
        return true;
    }
};
struct SupportWitness {
    unsigned body_contacts = 0, piece_contacts = 0, samples = 0;
    double min_gap = 0., min_floor = 0., max_floor = 0.;
};
struct Rig {
    std::vector<Body> bodies;
    std::vector<Pair> pairs;
    bool pairsBuilt = false;
    double accumulator = 0;
    unsigned quiet = 0;
    bool asleep = false;
    double maxLinearSpeed = 8.;
    void seed_launch(V launch) {
        maxLinearSpeed = std::max(8., length(launch));
        for (auto& body : bodies)
            if (!body.detached) body.v = launch;
    }
    void joint(Body& a, Body& b) {
        const V pa = a.at(b.shape.joint), pb = b.at(b.shape.joint), delta = pb - pa;
        const double n = length(delta);
        if (n > 1e-8) {
            const V dir = delta * (1 / n), ra = cross(pa - a.x, dir), rb = cross(pb - b.x, dir);
            const double lambda = n / (a.invMass + b.invMass + dot(ra, ra) * a.invInertia + dot(rb, rb) * b.invInertia);
            a.x = a.x + dir * (lambda * a.invMass);
            b.x = b.x - dir * (lambda * b.invMass);
            a.angular(ra * (lambda * a.invInertia));
            b.angular(rb * (-lambda * b.invInertia));
        }
        // Relative to the death pose. Limits use the exponential map in radians.
        const V rot = logrot(mul(inverse(a.rotation), b.rotation));
        const V axis = b.shape.hinge ? b.shape.hingeAxis : b.shape.axis;
        const double twist = dot(rot, axis), limit = b.shape.metal ? .09 : .52;
        const V swing = rot - axis * twist;
        const V allowed = b.shape.hinge
                              ? axis * std::clamp(twist, -.15, 2.3) + limited(swing, .12)
                              : axis * std::clamp(twist, -limit, limit) + limited(swing, b.shape.metal ? .21 : .95);
        const V excess = rotate(a.rotation, rot - allowed);
        const double sum = a.invInertia + b.invInertia;
        a.angular(excess * (a.invInertia / sum));
        b.angular(excess * (-b.invInertia / sum));
    }
    enum class Advance { ok, unsupported_floor, unavailable_wall, invalid };
    template <class Ground, class Wall>
    Advance advance_world(double dt, Ground floor, Wall wall, unsigned maxSteps, const AnchorDrive* drive = nullptr,
                          bool containFloorEdge = false, SupportWitness* witness = nullptr) {
        if (!std::isfinite(dt) || dt < 0 || bodies.size() > 28) return Advance::invalid;
        if (drive &&
            (drive->body < 0 || size_t(drive->body) >= bodies.size() || bodies[drive->body].detached ||
             bodies[drive->body].parked || !kja_pose::finite(drive->target) || !kja_pose::finite(drive->point)))
            return Advance::invalid;
        if (asleep) return Advance::ok;
        accumulator = std::min(accumulator + dt, 8 * step);
        if (!maxSteps || accumulator + 1e-12 < step) return Advance::ok;
        if (!pairsBuilt) {
            for (unsigned i = 0; i < bodies.size(); ++i)
                for (unsigned j = i + 1; j < bodies.size(); ++j) {
                    if (bodies[j].shape.parent == int(i) || bodies[i].shape.parent == int(j)) continue;
                    V normal{};
                    const double gap = capsule_gap(bodies[i], bodies[j], normal);
                    pairs.push_back({i, j, std::max(0., -gap)});
                }
            pairsBuilt = true;
        }
        for (unsigned substep = 0; substep < maxSteps && accumulator + 1e-12 >= step; ++substep) {
            accumulator = std::max(0., accumulator - step);
            std::array<V, 28> old{};
            std::array<T, 28> orient{};
            std::array<double, 28> heights{};
            bool parkDetached = false;
            for (size_t i = 0; i < bodies.size(); ++i) {
                auto& b = bodies[i];
                old[i] = b.x;
                orient[i] = b.rotation;
                if (b.parked) continue;
                if (!floor(b.support(), heights[i]) || !std::isfinite(heights[i])) {
                    if (!b.detached) return Advance::unsupported_floor;
                    parkDetached = true;
                    heights[i] = -1e10;
                }
                if (drive && int(i) == drive->body) {
                    const V error = drive->target - b.at(drive->point);
                    b.v = limited((b.v + limited(error, 2.) * (anchorSpring * step)) *
                                      (1. / (1. + anchorDamping * step + anchorSpring * step * step)),
                                  anchorSpeed);
                } else
                    b.v.z -= 9.81 * step;
                b.x = b.x + b.v * step;
                b.angular(b.w * step);
            }
            for (int pass = 0; pass < 6; ++pass) {
                for (auto& b : bodies)
                    if (!b.parked && b.shape.parent >= 0 && !bodies[b.shape.parent].parked)
                        joint(bodies[b.shape.parent], b);
                if (pass == 1 || pass == 4)
                    for (auto pair : pairs) {
                        auto& a = bodies[pair.a];
                        auto& b = bodies[pair.b];
                        if (a.parked || b.parked || a.detached != b.detached) continue;
                        const V centres = b.x - a.x;
                        const double reach = a.shape.half + a.shape.radius + b.shape.half + b.shape.radius;
                        if (dot(centres, centres) > reach * reach) continue;
                        V n{};
                        const double depth = -capsule_gap(a, b, n) - pair.permittedOverlap;
                        if (depth <= 0 || length(n) < .5) continue;
                        const double magnitude = std::min(depth, .04) / (a.invMass + b.invMass);
                        a.x = a.x - n * (magnitude * a.invMass);
                        b.x = b.x + n * (magnitude * b.invMass);
                    }
                for (size_t i = 0; i < bodies.size(); ++i) {
                    auto& b = bodies[i];
                    if (b.parked) continue;
                    const V at = b.support();
                    const double depth = heights[i] - at.z;
                    if (depth <= 0) continue;
                    const V arm = cross(at - b.x, {0, 0, 1});
                    const double impulse = depth / (b.invMass + b.invInertia * dot(arm, arm));
                    b.x.z += impulse * b.invMass;
                    b.angular(arm * (impulse * b.invInertia));
                }
            }
            for (size_t i = 0; i < bodies.size(); ++i) {
                auto& b = bodies[i];
                if (b.parked || (b.detached && parkDetached)) continue;
                if (!kja_pose::finite(b.x) || length(b.x - b.travelOrigin) > 12) return Advance::invalid;
                if (drive && !b.detached) b.x = old[i] + limited(b.x - old[i], heldStepLimit);
                if (!wall(b, old[i])) return Advance::unavailable_wall;
                const V at = b.support();
                double projected = 0;
                if (!floor(at, projected) || !std::isfinite(projected)) {
                    if (!b.detached) {
                        if (!containFloorEdge || drive) return Advance::unsupported_floor;
                        // Only return to this substep's verified support pose. The first sample is still mandatory,
                        // including for a newly enrolled corpse.
                        b.x.x = old[i].x;
                        b.x.y = old[i].y;
                        b.rotation = orient[i];
                        // Gravity still advances. This footprint was checked at the start of the substep and keeps the
                        // same floor.
                        const double supportZ = b.support().z;
                        if (supportZ < heights[i]) b.x.z += heights[i] - supportZ;
                        continue;
                    }
                    parkDetached = true;
                    continue;
                }
                heights[i] = projected;
                if (at.z < heights[i]) b.x.z += heights[i] - at.z;
            }
            if (witness) *witness = {};
            double speed = 0;
            for (size_t i = 0; i < bodies.size(); ++i) {
                auto& b = bodies[i];
                if (b.detached && parkDetached) {
                    b.x = old[i];
                    b.rotation = orient[i];
                    b.v = {};
                    b.w = {};
                    b.parked = true;
                }
                if (b.parked) continue;
                const bool ground = b.support().z <= heights[i] + .003;
                if (witness) {
                    const double gap = b.support().z - heights[i];
                    witness->min_gap = witness->samples ? std::min(witness->min_gap, gap) : gap;
                    witness->min_floor = witness->samples ? std::min(witness->min_floor, heights[i]) : heights[i];
                    witness->max_floor = witness->samples ? std::max(witness->max_floor, heights[i]) : heights[i];
                    ++witness->samples;
                    if (ground) ++(b.detached ? witness->piece_contacts : witness->body_contacts);
                }
                b.v = limited((b.x - old[i]) * ((ground ? .86 : .996) / step), maxLinearSpeed);
                b.w = limited(logrot(mul(b.rotation, inverse(orient[i]))) * ((ground ? .77 : .985) / step), 12.);
                speed = std::max(speed, length(b.v) + length(b.w) * .1);
            }
            quiet = !drive && speed < .035 ? quiet + 1 : 0;
            if (quiet >= 36) {
                asleep = true;
                accumulator = 0;
                break;
            }
        }
        return Advance::ok;
    }
    template <class Ground> bool advance(double dt, Ground floor) {
        return advance_world(dt, floor, [](Body&, V) { return true; }, 8) == Advance::ok;
    }
};
struct Sweep {
    V a, b, c, d, contact;
};
struct Cut {
    V motion{}, normal{}, axis{};
    double score = std::numeric_limits<double>::infinity();
    double travel = 0;
    double contactDistance = 0, planeDistance = 0, proxyReach = 0;
};
inline V cut_impulse(const Cut& cut) {
    // The bridge has a four-endpoint sweep but no previous endpoint timestamp.
    return cut.motion * std::clamp(12. * cut.travel, .8, 5.);
}
// Closest points between two finite segments; point-segments are valid.
inline double segments(V p, V q, V a, V b, double& along) {
    const V u = q - p, v = b - a, w = p - a;
    const double uu = dot(u, u), vv = dot(v, v), uv = dot(u, v), uw = dot(u, w), vw = dot(v, w);
    const double det = uu * vv - uv * uv;
    along = det > 1e-12 * uu * vv ? std::clamp((uv * vw - vv * uw) / det, 0., 1.) : 0.;
    const double t = vv > 1e-14 ? std::clamp((uv * along + vw) / vv, 0., 1.) : 0.;
    along = uu > 1e-14 ? std::clamp((uv * t - uw) / uu, 0., 1.) : 0.;
    return length(w + u * along - v * t);
}

// Sweep a moving proxy centre against the native actor's standing capsule.
inline bool body_contact(V start, V end, double proxyRadius, V feet, double radius, double height, double& distance,
                         V& witness) {
    if (length(end - start) < .02 || height <= .1 || radius <= 0 || proxyRadius <= 0) return false;
    const double ball = std::min(radius, height * .5);
    const V bottom = feet + V{0, 0, ball}, top = feet + V{0, 0, height - ball};
    if (segments(start, end, bottom, top, distance) > proxyRadius + ball) return false;
    const V touch = start + (end - start) * distance;
    witness = {feet.x, feet.y, std::clamp(touch.z, bottom.z, top.z)};
    return true;
}

// Intersect finite cap facets with the ruled blade surface. Coplanar containment and edge crossings also supply
// witnesses. All vectors here are in K2 metres.
struct Facet {
    V a, b, c;
};
inline bool inside(V p, const Facet& t, V n) {
    const double eps = 1e-9;
    return dot(cross(t.b - t.a, p - t.a), n) >= -eps && dot(cross(t.c - t.b, p - t.b), n) >= -eps &&
           dot(cross(t.a - t.c, p - t.c), n) >= -eps;
}
template <class Hit> inline void segment_facet(V a, V b, const Facet& face, Hit hit) {
    const V raw = cross(face.b - face.a, face.c - face.a);
    if (length(raw) < 1e-10) return;
    const V n = unit(raw);
    const double h0 = dot(a - face.a, n), h1 = dot(b - face.a, n);
    if (std::abs(h0) <= .000001 && inside(a, face, n)) hit(a);
    if (std::abs(h1) <= .000001 && inside(b, face, n)) hit(b);
    if ((h0 > 0) == (h1 > 0) || std::abs(h0 - h1) < 1e-12) return;
    const V p = a + (b - a) * (h0 / (h0 - h1));
    if (inside(p, face, n)) hit(p);
}
template <class Hit> inline void intersect_facets(const Facet& a, const Facet& b, Hit hit) {
    const V p[] = {a.a, a.b, a.c}, q[] = {b.a, b.b, b.c};
    for (unsigned i = 0; i < 3; ++i) {
        segment_facet(p[i], p[(i + 1) % 3], b, hit);
        segment_facet(q[i], q[(i + 1) % 3], a, hit);
        for (unsigned j = 0; j < 3; ++j) {
            double u = 0;
            if (segments(p[i], p[(i + 1) % 3], q[j], q[(j + 1) % 3], u) < .000001)
                hit(p[i] + (p[(i + 1) % 3] - p[i]) * u);
        }
    }
}
template <class Witness>
inline bool visit_cap_crossings(const Sweep& s, const std::vector<Facet>& faces, Witness witness) {
    if (faces.empty() || !kja_pose::finite(s.contact) || !kja_pose::finite(s.a) || !kja_pose::finite(s.b) ||
        !kja_pose::finite(s.c) || !kja_pose::finite(s.d))
        return false;
    const V base = s.c - s.a, tip = s.d - s.b;
    const double travel = std::max(length(base), length(tip));
    if (!std::isfinite(travel) || travel < .0001 || travel > 5) return false;
    // Bilinear-to-triangle error over an interval is at most |tip-base|/(4*n).
    // A >1 mm error would make an edge near-miss indistinguishable from a cut.
    const int n = std::max(1, int(std::ceil(length(tip - base) / .004)));
    if (n > 256) return false;
    bool found = false;
    auto offer = [&](V p) {
        found = true;
        witness(p);
    };
    for (int i = 0; i < n; ++i) {
        const double a = double(i) / n, b = double(i + 1) / n;
        const V p = s.a + base * a, q = s.b + tip * a, r = s.a + base * b, t = s.b + tip * b;
        for (const auto& f : faces) {
            for (const Facet blade : {Facet{p, q, t}, Facet{p, t, r}}) {
                intersect_facets(blade, f, offer);
                const V fn = unit(cross(f.b - f.a, f.c - f.a)), bn = unit(cross(blade.b - blade.a, blade.c - blade.a));
                const V projected = s.contact - fn * dot(s.contact - f.a, fn);
                if (dot(fn, fn) > .99 && dot(bn, bn) > .99 && std::abs(dot(projected - blade.a, bn)) <= .000001 &&
                    inside(projected, f, fn) && inside(projected, blade, bn))
                    offer(projected);
            }
        }
    }
    return found;
}
inline bool cap_crossing(const Sweep& s, const std::vector<Facet>& faces, V& nearest) {
    double best = std::numeric_limits<double>::infinity();
    visit_cap_crossings(s, faces, [&](V p) {
        const double d = dot(p - s.contact, p - s.contact);
        if (d < best) {
            best = d;
            nearest = p;
        }
    });
    return std::isfinite(best);
}

inline bool crossed(const Sweep& s, const Shape& shape, V joint, double seamRadius, Cut& out) {
    if (!std::isfinite(shape.radius) || shape.radius <= 0 || !std::isfinite(shape.half) || shape.half < 0 ||
        !kja_pose::finite(shape.axis) || !kja_pose::finite(shape.centre) || !kja_pose::finite(s.a) ||
        !kja_pose::finite(s.b) || !kja_pose::finite(s.c) || !kja_pose::finite(s.d) || !kja_pose::finite(s.contact) ||
        !kja_pose::finite(joint) || !std::isfinite(seamRadius) || seamRadius <= 0)
        return false;
    const V end1 = shape.centre - shape.axis * shape.half, end2 = shape.centre + shape.axis * shape.half;
    const double travel = std::max(length(s.c - s.a), length(s.d - s.b));
    if (travel < .0001 || travel > 5) return false;
    const double tolerance = std::clamp(seamRadius, .012, .35);
    // Sample finite interpolated segments. The interval is at most one quarter of the smaller radius.
    const int count = int(std::ceil(travel / (.25 * std::min(tolerance, shape.radius))));
    if (count < 1 || count > 1024) return false;
    bool found = false;
    for (int i = 0; i <= count; ++i) {
        const double t = double(i) / count;
        const V p = s.a + (s.c - s.a) * t, q = s.b + (s.d - s.b) * t;
        double u = 0;
        if (segments(p, q, end1, end2, u) > shape.radius) continue;
        const double d = segments(p, q, joint, joint, u);
        if (d > tolerance || proxy_distance(p + (q - p) * u, shape) > tolerance) continue;
        const V motion = (s.c - s.a) * (1 - u) + (s.d - s.b) * u, axis = unit(q - p);
        const V n = cross(axis, motion);
        if (length(n) < 1e-5) continue;
        const V normal = unit(n);
        const double plane = std::abs(dot(joint - s.contact, normal));
        if (plane > tolerance || length(joint - s.contact) > shape.half * 2 + shape.radius * 2 + tolerance) continue;
        const double score = plane * 4 + length(joint - s.contact) + d * .25;
        if (score < out.score) {
            out = {unit(motion), normal, axis, score, length(motion)};
            found = true;
        }
    }
    return found;
}
}
