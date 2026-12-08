#pragma once
//  GPL-2.0-only. PUSHDIST13P: metres/seconds policy; native adapters own queries and commits.
#include <cmath>
#include <algorithm>
namespace kja_push13 {
struct V {
    float x = 0, y = 0, z = 0;
};
inline V add(V a, V b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V sub(V a, V b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V mul(V a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline bool finite(V p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline float xy(V a) {
    return std::sqrt(a.x * a.x + a.y * a.y);
}
constexpr unsigned Samples = 97;
constexpr float Spacing = .125f, Width = .35f;
struct Corridor {
    V start, dir;
    float floor[Samples]{};
    unsigned count = 0;
};
// Continuous support is deliberately conservative: no unsupported gap or unrecoverable drop is admitted.
template <class Env> inline bool corridor(Corridor& c, V start, V dir, float radius, Env& e) {
    c = {};
    if (!finite(start) || !finite(dir) || std::fabs(xy(dir) - 1.f) > .01f || !std::isfinite(radius) || radius <= 0)
        return false;
    c.start = start;
    c.dir = dir;
    float last = start.z;
    for (unsigned i = 0; i < Samples; ++i) {
        V p = add(start, mul(dir, float(i) * Spacing));
        float z = 0;
        if (!e.floor(p, z) || !std::isfinite(z) || (i && std::fabs(z - last) > .25f) ||
            (i && std::fabs(z - c.floor[0]) > .5f))
            break;
        bool ok = true;
        const float rim = radius + Width;
        for (int x = -1; x <= 1 && ok; ++x)
            for (int y = -1; y <= 1 && ok; ++y) {
                V q{p.x + float(x) * rim, p.y + float(y) * rim, z};
                float h = 0;
                ok = e.floor(q, h) && std::isfinite(h) && std::fabs(h - z) <= .25f;
            }
        p.z = z;
        if (!ok || !e.free(p, radius)) break;
        c.floor[i] = z;
        c.count = i + 1;
        last = z;
    }
    return c.count >= 2;
}
inline bool support(const Corridor& c, V p, float& z) {
    if (c.count < 2 || c.count > Samples || !finite(p)) return false;
    const V d = sub(p, c.start);
    const float along = d.x * c.dir.x + d.y * c.dir.y;
    const float across = d.x * (-c.dir.y) + d.y * c.dir.x;
    if (along < -.02f || along > float(c.count - 1) * Spacing || std::fabs(across) > Width) return false;
    const float f = std::max(0.f, along) / Spacing;
    const unsigned i = std::min(c.count - 2, unsigned(f));
    z = c.floor[i] + (c.floor[i + 1] - c.floor[i]) * (f - float(i));
    return std::isfinite(z);
}
inline float ground_strength(float distance_m, float units, float gravity, float knockback) {
    // JKA: vx=knockback*k/200*.8; grounded ForceThrow sets vz>=k. D=vx*(2*k/g).
    if (!(distance_m > 0 && units > 0 && gravity > 0 && knockback > 0)) return 0;
    return std::sqrt(distance_m * units * gravity * 200.f / (1.6f * knockback));
}
inline float air_strength(unsigned tier, float separation_units) {
    // OpenJK ForceThrow push branch: max(100,200-distance), /3 for FORCE_LEVEL_1.
    if (!std::isfinite(separation_units) || separation_units < 0) return 0;
    const float k = std::max(100.f, 200.f - separation_units);
    return tier < 2 ? k / 3.f : k;
}
struct Flight {
    V at, velocity, start;
    bool active = false, landed = false, clipped = false;
    unsigned steps = 0;
};
// Env.sweep(a,b,out,normal) is a full creature hull sweep, including dynamic bodies. Invalid support freezes XY.
template <class Env> inline void step(Flight& f, const Corridor& c, float seconds, float gravity, Env& e) {
    if (!f.active || !finite(f.at) || !finite(f.velocity) || !std::isfinite(seconds) || seconds <= 0 ||
        seconds > .25f || !(gravity > 0))
        return;
    while (seconds > 0 && f.active) {
        const float dt = std::min(.008f, seconds);
        seconds -= dt;
        ++f.steps;
        V end = add(f.at, mul(f.velocity, dt));
        end.z -= .5f * gravity * dt * dt;
        f.velocity.z -= gravity * dt;
        float ground = 0;
        if (!support(c, end, ground)) {
            end.x = f.at.x;
            end.y = f.at.y;
            f.velocity.x = f.velocity.y = 0;
            f.clipped = true;
            if (!support(c, end, ground)) {
                f.velocity = {};
                return;
            }
        }
        V out, n;
        const bool clear = e.sweep(f.at, end, out, n);
        if (!clear) {
            f.clipped = true;
            // Keep a skin before contact. Never snap through a blocker to the nominal landing point.
            if (finite(out)) f.at = out;
            if (n.z > .7f && f.velocity.z <= 0 && std::fabs(f.at.z - ground) < .12f) {
                f.velocity = {};
                f.active = false;
                f.landed = true;
                break;
            }
            f.velocity.x = f.velocity.y = 0;
            if (n.z < -.7f && f.velocity.z > 0) f.velocity.z = 0;
        } else
            f.at = end;
        if (f.at.z <= ground + .015f && f.velocity.z <= 0) {
            V down = f.at;
            down.z = ground + .01f;
            if (e.sweep(f.at, down, out, n) && e.free(down)) {
                f.at = down;
                f.velocity = {};
                f.active = false;
                f.landed = true;
            } else {
                f.clipped = true;
                f.velocity.x = f.velocity.y = 0;
            }
        }
    }
}
}
