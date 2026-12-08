#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace sabercontact147 {
struct Vec {
    float x, y, z;
};
inline Vec operator+(Vec a, Vec b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline Vec operator-(Vec a, Vec b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline Vec operator*(Vec a, float t) {
    return {a.x * t, a.y * t, a.z * t};
}
inline float dot(Vec a, Vec b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline float length(Vec a) {
    return std::sqrt(dot(a, a));
}
inline Vec lerp(Vec a, Vec b, float t) {
    return a + (b - a) * t;
}
inline bool finite(Vec a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
inline float saturate(float v) {
    return std::max(0.f, std::min(1.f, v));
}

struct Scope {
    uint64_t host;
    uint32_t token, player, area, item, epoch, session;
};
inline bool same_scope(const Scope& a, const Scope& b) {
    return a.host && a.token && a.epoch && a.session && a.host == b.host && a.token == b.token &&
           a.player == b.player && a.area == b.area && a.item == b.item && a.epoch == b.epoch && a.session == b.session;
}

constexpr unsigned slots = 16;
constexpr unsigned blades = 8;
constexpr uint32_t cut_allowed = 0x100u;
struct Pose {
    Vec root, tip;
    uint64_t qpc;
};
struct Span {
    Pose from, to;
    uint32_t ordinal, blade;
};
struct Stream {
    Scope scope;
    uint32_t head, reserved;
    Span spans[slots];
};
inline bool recent(uint64_t qpc, uint64_t now, uint64_t budget) {
    return qpc && now >= qpc && now - qpc <= budget;
}
inline bool valid(const Span& s, uint64_t opened, uint64_t now, uint64_t frequency) {
    if (!frequency || !s.ordinal || (s.blade & ~cut_allowed) >= blades || !recent(s.to.qpc, now, frequency / 10) ||
        s.from.qpc < opened || s.from.qpc >= s.to.qpc || s.to.qpc - s.from.qpc > frequency / 10)
        return false;
    const auto& a = s.from;
    const auto& b = s.to;
    if (!finite(a.root) || !finite(a.tip) || !finite(b.root) || !finite(b.tip)) return false;
    const float oldLength = length(a.tip - a.root), newLength = length(b.tip - b.root);
    const float seconds = float(double(b.qpc - a.qpc) / double(frequency));
    const float rootLimit = std::clamp(65.f * seconds, 2.f, 6.f);
    return oldLength >= .05f && oldLength <= 2.f && newLength >= .05f && newLength <= 2.f &&
           length(b.root - a.root) <= rootLimit && length(b.tip - a.tip) <= rootLimit + 4.f;
}

// Split validated measured spans on the host. Ring occupancy is one packet per blade and simulation tick, independent
// of travel speed.
constexpr unsigned max_sweep_steps = 60;
struct SweepArc {
    Vec a, b;
    float aLength, bLength, angle;
    unsigned steps;
};

inline SweepArc sweep_arc(const Span& span) {
    const Vec a = span.from.tip - span.from.root, b = span.to.tip - span.to.root;
    const float aLength = length(a), bLength = length(b);
    const auto aDir = a * (1.f / aLength), bDir = b * (1.f / bLength);
    const float cosine = std::clamp(dot(aDir, bDir), -1.f, 1.f);
    // Opposed samples leave the spin direction ambiguous. Use their chord.
    const float angle = cosine > -.95f ? std::acos(cosine) : 0.f;
    const float rootTravel = length(span.to.root - span.from.root);
    const float tipTravel = angle > .001f
                                ? rootTravel + std::abs(bLength - aLength) + angle * std::max(aLength, bLength)
                                : length(span.to.tip - span.from.tip);
    const unsigned steps = unsigned(std::ceil(std::max(rootTravel, tipTravel) / .25f));
    return {aDir, bDir, aLength, bLength, angle, std::clamp(steps, 1u, max_sweep_steps)};
}

inline Pose sweep_pose_at(const Span& span, const SweepArc& arc, float t) {
    if (t <= 0.f) return span.from;
    if (t >= 1.f) return span.to;
    const Vec root = lerp(span.from.root, span.to.root, t);
    Vec tip = lerp(span.from.tip, span.to.tip, t);
    if (arc.angle > .001f) {
        const Vec direction =
            (arc.a * std::sin((1.f - t) * arc.angle) + arc.b * std::sin(t * arc.angle)) * (1.f / std::sin(arc.angle));
        tip = root + direction * (arc.aLength + (arc.bLength - arc.aLength) * t);
    }
    return {root, tip, span.from.qpc + uint64_t(double(span.to.qpc - span.from.qpc) * t)};
}

// A terminal or return frame retires the cursor before any of its retained spans can be read.
struct Cursor {
    uint32_t seen = 0;
    bool launched = false, retired = false, paid = false;
    bool accept_phase(bool outbound, bool terminal, bool stop) {
        retired = retired || terminal || stop || (!outbound && launched);
        launched = launched || outbound;
        return outbound && !retired && !paid;
    }
    bool consume() {
        if (retired || paid) return false;
        paid = true;
        return true;
    }
};

inline bool hostile(int a, int b) {
    // The native reputation scale treats <=10 as enemy and >=90 as friend.
    return a >= 0 && a <= 100 && b >= 0 && b <= 100 && a < 90 && b < 90 && (a <= 10 || b <= 10);
}

struct Witness {
    float time;
    Vec root, blade, axis;
};
inline float closest(Vec a, Vec b, Vec c, Vec d, Vec& blade, Vec& axis) {
    const auto u = b - a, v = d - c, w = a - c;
    const float uu = dot(u, u), vv = dot(v, v), uv = dot(u, v), uw = dot(u, w), vw = dot(v, w);
    float s = 0.f, t = 0.f;
    constexpr float epsilon = 1.e-8f;
    if (uu > epsilon && vv > epsilon) {
        const float denominator = uu * vv - uv * uv;
        if (denominator > epsilon) s = saturate((uv * vw - uw * vv) / denominator);
        t = (uv * s + vw) / vv;
        if (t < 0.f || t > 1.f) {
            t = saturate(t);
            s = saturate((uv * t - uw) / uu);
        }
    } else if (uu > epsilon) {
        s = saturate(-uw / uu);
    } else if (vv > epsilon) {
        t = saturate(vw / vv);
    }
    blade = a + u * s;
    axis = c + v * t;
    return length(blade - axis);
}

// Linear blade and feet motion between adjacent measured poses. Each accepted time has a real overlap on that motion.
// The bounded numerical search may shed grazing contacts.
inline bool sweep(const Span& span, Vec oldFeet, Vec feet, float radius, float height, Witness& witness) {
    if (!finite(oldFeet) || !finite(feet) || !(radius > 0.f && height > 0.f)) return false;
    const auto travel = feet - oldFeet;
    if (length(travel) > 1.5f) return false;
    const float r = std::min(radius, height * .5f);
    const auto lower = Vec{0, 0, r}, upper = Vec{0, 0, height - r};
    const float speed =
        std::max(length(span.to.root - span.from.root - travel), length(span.to.tip - span.from.tip - travel));
    const auto distance = [&](float t, Witness& w) {
        w.time = t;
        w.root = lerp(span.from.root, span.to.root, t);
        const auto base = lerp(oldFeet, feet, t);
        return closest(w.root, lerp(span.from.tip, span.to.tip, t), base + lower, base + upper, w.blade, w.axis);
    };

    float prior = 0.f, time = 0.f;
    for (unsigned i = 0; i < 64; ++i) {
        Witness current{};
        const float gap = distance(time, current) - r;
        if (gap <= 0.f) {
            for (unsigned n = 0; n < 8 && prior < time; ++n) {
                Witness mid{};
                const float t = (prior + time) * .5f;
                if (distance(t, mid) <= r) {
                    time = t;
                    current = mid;
                } else
                    prior = t;
            }
            witness = current;
            return true;
        }
        if (!(speed > 0.f) || time >= 1.f || gap > speed * (1.f - time)) return false;
        prior = time;
        time = std::min(1.f, time + std::max(gap * .95f / speed, 1.f / 1024.f));
    }
    return false;
}
}
