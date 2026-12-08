// Original fixed-cost articulated PBD corpse presentation. Metres, seconds, world Z up.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
namespace mdrag13s1 {
constexpr unsigned Bodies = 4, Points = 15;
constexpr float Step = 1.f / 60.f, Travel = 1.5f;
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
inline float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline float length(V a) {
    return std::sqrt(dot(a, a));
}
inline bool finite(V a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z) && std::fabs(a.x) < 100000 &&
           std::fabs(a.y) < 100000 && std::fabs(a.z) < 100000;
}
struct Key {
    uint32_t host = 0, area = 0, target = 0, generation = 0, serial = 0;
};
inline bool same(Key a, Key b) {
    return a.host == b.host && a.area == b.area && a.target == b.target && a.generation == b.generation &&
           a.serial == b.serial;
}
#pragma pack(push, 4)
struct Seed {
    Key key;
    uint32_t active = 0;
    V p[Points];
    float floor[Points]{};
    int32_t parent[Points]{};
    float radius[Points]{};
    V origin;
};
struct Result {
    Key key;
    uint32_t state = 0, tick = 0;
    float elapsed = 0;
    V p[Points];
};
#pragma pack(pop)
// pelvis, chest, head; right/left arms and right/left legs (a,b,end).
constexpr int Parents[Points] = {-1, 0, 1, 1, 3, 4, 1, 6, 7, 0, 9, 10, 0, 12, 13};
inline bool valid(const Seed& s) {
    if (!s.active || !s.key.host || !s.key.target || !s.key.generation || !s.key.serial || !finite(s.origin))
        return false;
    for (unsigned i = 0; i < Points; ++i) {
        if (s.parent[i] != Parents[i] || !finite(s.p[i]) || !std::isfinite(s.floor[i]) || !std::isfinite(s.radius[i]) ||
            s.radius[i] < .025f || s.radius[i] > .25f)
            return false;
        if (s.p[i].z < s.floor[i] - .1f || s.p[i].z - s.floor[i] > 5.f) return false;
        if (i) {
            const float l = length(sub(s.p[i], s.p[Parents[i]]));
            if (l < .015f || l > 1.5f) return false;
        }
    }
    return true;
}
struct State {
    Seed seed{};
    Result out{};
    V previous[Points]{};
    float accum = 0;
    unsigned quiet = 0;
    void clear() { *this = State{}; }
    bool begin(const Seed& s) {
        clear();
        if (!valid(s)) return false;
        seed = s;
        out.key = s.key;
        out.state = 1;
        const V shoulders = sub(s.p[3], s.p[6]);
        const float xy = std::sqrt(shoulders.x * shoulders.x + shoulders.y * shoulders.y);
        const V forward = xy > 1e-4f ? V{-shoulders.y / xy, shoulders.x / xy, 0} : V{0, 1, 0};
        for (unsigned i = 0; i < Points; ++i) {
            out.p[i] = previous[i] = s.p[i];
            // Small asymmetric collapse impulse, never inherited Grip/throw velocity.
            const float v = (i == 2 ? .55f : i == 1 ? .4f : .15f) * (s.key.serial & 1 ? 1.f : -1.f);
            previous[i].x -= forward.x * v * Step;
            previous[i].y -= forward.y * v * Step;
        }
        return true;
    }
    void distance(unsigned a, unsigned b, float lo, float hi) {
        const V d = sub(out.p[b], out.p[a]);
        const float n = length(d);
        if (n < 1e-7f) return;
        const float goal = n < lo ? lo : n > hi ? hi : n;
        const V c = mul(d, .5f * (n - goal) / n);
        out.p[a] = add(out.p[a], c);
        out.p[b] = sub(out.p[b], c);
    }
    void constrain() {
        for (unsigned i = 1; i < Points; ++i) {
            const unsigned p = unsigned(Parents[i]);
            const float l = length(sub(seed.p[i], seed.p[p]));
            distance(p, i, l, l);
        }
        // The shoulder/hip frame is rigid; limbs articulate at their roots.
        constexpr unsigned pairs[][2] = {{3, 6}, {9, 12}, {0, 3}, {0, 6}, {1, 9}, {1, 12}};
        for (const auto& pair : pairs) {
            float l = length(sub(seed.p[pair[0]], seed.p[pair[1]]));
            distance(pair[0], pair[1], l, l);
        }
        for (unsigned a : {3u, 6u, 9u, 12u}) {
            const float l = length(sub(seed.p[a + 1], seed.p[a])) + length(sub(seed.p[a + 2], seed.p[a + 1]));
            distance(a, a + 2, .25f * l, .999f * l); // bounded flexion, no endpoint inversion/collapse
        }
    }
    bool admissible() const {
        for (unsigned i = 0; i < Points; ++i) {
            if (!finite(out.p[i])) return false;
            const V d = sub(out.p[i], seed.origin);
            if (d.x * d.x + d.y * d.y > Travel * Travel + .001f) return false;
            if (out.p[i].z < seed.floor[i] + seed.radius[i] - .002f || out.p[i].z > seed.p[i].z + .3f) return false;
            if (i) {
                float a = length(sub(seed.p[i], seed.p[Parents[i]])), b = length(sub(out.p[i], out.p[Parents[i]]));
                if (std::fabs(a - b) > .08f) return false;
            }
        }
        return true;
    }
    template <class Collision> void advance(const Seed& s, float seconds, bool paused, Collision collision) {
        if (!same(seed.key, s.key)) {
            begin(s);
            return;
        }
        if (out.state != 1 || paused) return;
        if (!valid(s)) {
            out.state = 3;
            return;
        }
        // K2 refreshes support at these exact XY positions; no extrapolated floor.
        for (unsigned i = 0; i < Points; ++i) {
            if (std::fabs(s.floor[i] - seed.floor[i]) > .5f) {
                out.state = 3;
                return;
            }
            seed.floor[i] = s.floor[i];
        }
        if (!std::isfinite(seconds) || seconds < 0) {
            out.state = 3;
            return;
        }
        accum += seconds > .066667f ? .066667f : seconds;
        unsigned steps = 0;
        while (accum >= Step && steps++ < 4 && out.state == 1) {
            accum -= Step;
            V before[Points];
            std::memcpy(before, out.p, sizeof before);
            for (unsigned i = 0; i < Points; ++i) {
                V v = mul(sub(out.p[i], previous[i]), .985f);
                const float speed = length(v) / Step;
                if (speed > 4) v = mul(v, 4 / speed);
                previous[i] = out.p[i];
                out.p[i] = add(add(out.p[i], v), {0, 0, -9.81f * Step * Step});
            }
            for (unsigned n = 0; n < 8; ++n) {
                constrain();
                for (unsigned i = 0; i < Points; ++i) {
                    V d = sub(out.p[i], seed.origin);
                    float xy = std::sqrt(d.x * d.x + d.y * d.y);
                    if (xy > Travel) {
                        out.p[i].x = seed.origin.x + d.x * Travel / xy;
                        out.p[i].y = seed.origin.y + d.y * Travel / xy;
                    }
                    const float z = seed.floor[i] + seed.radius[i];
                    if (out.p[i].z < z) out.p[i].z = z;
                }
            }
            float motion = 0, height = 0;
            for (unsigned i = 0; i < Points; ++i) {
                out.p[i] = collision(before[i], out.p[i], seed.radius[i]);
                const float z = seed.floor[i] + seed.radius[i];
                if (out.p[i].z < z) out.p[i].z = z;
                if (out.p[i].z <= z + .002f) {
                    previous[i].x = out.p[i].x + (previous[i].x - out.p[i].x) * .65f;
                    previous[i].y = out.p[i].y + (previous[i].y - out.p[i].y) * .65f;
                    previous[i].z = out.p[i].z;
                }
                const float v = length(sub(out.p[i], before[i])) / Step;
                if (v > motion) motion = v;
                const float h = out.p[i].z - seed.floor[i];
                if (h > height) height = h;
            }
            ++out.tick;
            out.elapsed = float(out.tick) / 60.f;
            quiet = motion < .04f && height < .65f ? quiet + 1 : 0;
            if (quiet >= 15)
                out.state = admissible() ? 2u : 3u;
            else if (out.tick >= 120)
                out.state = height < .65f && admissible() ? 2u : 3u;
            // A bad pose is never published as a successful settled corpse.
            for (const auto& p : out.p)
                if (!finite(p)) out.state = 3;
        }
    }
};
}
