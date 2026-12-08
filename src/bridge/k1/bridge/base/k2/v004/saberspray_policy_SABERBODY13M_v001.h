// SABERBODY13M SPRAY + procedural textures. Pure values: no Windows, GL, native memory or allocation. Body hits: the
// stock JKA `sparks/blood_sparks2` emitters, droid hits: `saber/saber_cut`, with every JKA number converted at 36 JA
// units per metre (protocol/kja_protocol.h KJA_DEFAULT_UNITS_PER_METRE). No JKA file is read or shipped: the parameters
// are re-expressed here and the sprites are generated procedurally (own art). Particles are analytic (p0 + v t + a t^2
// / 2), so a draw evaluates any age exactly and no per-frame integration or tick is needed. Fixed pool of 256, oldest
// overwritten. Deviations from stock (stated): sparks use the hemisphere around the hit normal instead of the full
// axisFromSphere sphere (half of the stock sparks spawn inside the body and are hidden by depth); droid tails do not
// bounce (no world collision here); `volumetric/black_smoke` of saber_cut is approximated by two black
// blood_sparks2-style smoke puffs.
#pragma once
#include <cstdint>
#include <cmath>
#include <type_traits>
#include <initializer_list>
namespace kja_saberbody13m {
constexpr float units_per_metre = 36.f;
constexpr float u2m(float units) {
    return units / units_per_metre;
}
constexpr unsigned pool_size = 256;
struct V3 {
    float x = 0, y = 0, z = 0;
};
constexpr V3 add(V3 a, V3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
constexpr V3 sub(V3 a, V3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
constexpr V3 mul(V3 a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
constexpr float dot3(V3 a, V3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
constexpr V3 cross3(V3 a, V3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float len3(V3 a) {
    return std::sqrt(dot3(a, a));
}
inline bool finite3(V3 a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
inline V3 unit3(V3 a, V3 fallback) {
    const float l = len3(a);
    return std::isfinite(l) && l > 1e-6f ? mul(a, 1 / l) : fallback;
}
struct Rng {
    uint32_t s = 0x9e3779b9u;
    uint32_t next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    float unit() { return float(next() & 0xffffffu) / float(0x1000000u); } // [0,1)
    float range(float a, float b) { return a + (b - a) * unit(); }
    unsigned count(unsigned a, unsigned b) {
        return a + unsigned(next() % (b - a + 1));
    } // inclusive, like JKA int ranges
};
enum Kind : uint8_t { None = 0, Spark = 1, Smoke = 2, Line = 3, Tail = 4, Steam = 5 };
enum Blend : uint8_t { Additive = 0, Alpha = 1 };
// One particle. Times in seconds (QPC-derived), lengths in metres, K2 world space (+Z up).
struct Particle {
    double born = 0;
    float delay = 0, life = 0;             // visible from born+delay to born+delay+life
    V3 p0{}, v{}, a{};                     // analytic motion
    V3 tip{};                              // Line: second end point (offset from p0)
    float size0 = 0, size1 = 0;            // half-width (JKA `size`), linear start -> end
    float length0 = 0, length1 = 0;        // Tail streak length, linear start -> end
    float r = 1, g = 1, b = 1, alpha0 = 1; // colour, start alpha
    float hold = 0;                        // JKA alpha `nonlinear`: alpha holds until hold*life, then linear to 0
    bool fade = true;                      // false = constant alpha until death (JKA particles without an alpha block)
    float rot0 = 0, drot = 0;              // degrees, degrees per second
    float cull = 0;                        // JKA cullrange in metres (0 = none)
    Kind kind = None;
    Blend blend = Additive;
};
static_assert(std::is_trivially_copyable<Particle>::value, "particles are values");
struct Pool {
    Particle p[pool_size]{};
    unsigned head = 0;
    uint32_t emitted = 0, overwritten = 0;
    void clear() {
        for (auto& x : p) x = Particle{};
        head = 0;
    }
    Particle& take() {
        auto& x = p[head++ % pool_size];
        if (x.kind != None) ++overwritten;
        x = Particle{};
        ++emitted;
        return x;
    }
    unsigned live(double now) const {
        unsigned n = 0;
        for (const auto& x : p)
            if (x.kind != None && now < x.born + x.delay + x.life) ++n;
        return n;
    }
};
static_assert(sizeof(Pool) < 64u * 1024u, "spray pool stays small");
struct Basis {
    V3 n{}, t1{}, t2{};
};
inline Basis basis(V3 n) {
    n = unit3(n, {0, 0, 1});
    const V3 ref = std::fabs(n.z) < .9f ? V3{0, 0, 1} : V3{1, 0, 0};
    const V3 t1 = unit3(cross3(ref, n), {1, 0, 0});
    return {n, t1, cross3(n, t1)};
}
// JKA axis-space velocity (x along the axis, y/z across it).
inline V3 axis_vel(const Basis& b, float x, float y, float z) {
    return add(add(mul(b.n, x), mul(b.t1, y)), mul(b.t2, z));
}
struct Gains {
    float spark = 1, smoke = 1;
};
// alpha at age t (seconds since born+delay); 0 outside the life
inline float alpha_at(const Particle& x, float t) {
    if (t < 0 || t >= x.life || x.life <= 0) return 0;
    if (!x.fade) return x.alpha0;
    const float h = x.hold * x.life;
    if (t <= h) return x.alpha0;
    const float span = x.life - h;
    return span > 0 ? x.alpha0 * (1 - (t - h) / span) : 0;
}
inline float size_at(const Particle& x, float t) {
    const float f = x.life > 0 ? t / x.life : 1;
    return x.size0 + (x.size1 - x.size0) * (f < 0 ? 0 : f > 1 ? 1 : f);
}
inline float length_at(const Particle& x, float t) {
    const float f = x.life > 0 ? t / x.life : 1;
    return x.length0 + (x.length1 - x.length0) * (f < 0 ? 0 : f > 1 ? 1 : f);
}
inline V3 position_at(const Particle& x, float t) {
    return add(add(x.p0, mul(x.v, t)), mul(x.a, .5f * t * t));
}
inline V3 velocity_at(const Particle& x, float t) {
    return add(x.v, mul(x.a, t));
}
// sparks/blood_sparks2 (stock JKA), per K2-accepted damaging hit on an organic body.
inline unsigned spawn_body(Pool& pool, double now, V3 point, V3 normal, Rng& rng, Gains g) {
    const Basis hb = basis(normal);
    unsigned n = 0;
    auto spark = [&](float smin, float smax, float vmax, bool coloured) {
        auto& x = pool.take();
        ++n;
        x.kind = Spark;
        x.blend = Additive;
        x.born = now;
        x.life = rng.range(.3f, .8f);
        V3 dir{rng.range(-1, 1), rng.range(-1, 1), rng.range(-1, 1)};
        dir = unit3(dir, hb.n);
        if (dot3(dir, hb.n) < 0) dir = mul(dir, -1); // hemisphere
        const Basis b = basis(dir);
        x.p0 = add(point, mul(dir, u2m(rng.range(0, 2)))); // radius 2
        x.v = axis_vel(b, u2m(rng.range(90, vmax)), u2m(rng.range(-80, 80)), u2m(rng.range(-80, 80)));
        x.a = {0, 0, u2m(-rng.range(200, 400))};
        x.size0 = x.size1 = u2m(rng.range(smin, smax));
        if (coloured) {
            x.r = rng.range(.9098f, 1.f);
            x.g = rng.range(.3412f, .9255f);
            x.b = rng.range(.01961f, .03922f); // per-component like JKA
            x.fade = true;
            x.hold = rng.range(.40f, .70f);
        } // alpha end 0, parm 40-70 nonlinear
        else {
            x.r = 1;
            x.g = .82f;
            x.b = .55f;
            x.fade = false;
            x.cull = u2m(150);
        } // exp01_2 tint, no alpha block
        x.alpha0 = std::fmin(1.f, g.spark);
    };
    for (unsigned i = 0; i < 3; ++i) spark(.5f, .6f, 120, false); // nearSmallSparks: count 3, size .5-.6, vel 90-120
    for (unsigned i = 0, c = rng.count(4, 5); i < c; ++i)
        spark(1.f, 1.2f, 150, true); // regularSparks: count 4-5, size 1-1.2, vel 90-150
    auto puff = [&](float life, float hold, float vx0, float vx1, float vyz, float g0, float g1, float delay) {
        auto& x = pool.take();
        ++n;
        x.kind = Smoke;
        x.blend = Alpha;
        x.born = now;
        x.delay = delay;
        x.life = life;
        x.p0 = point;
        x.v = axis_vel(hb, u2m(rng.range(vx0, vx1)), u2m(rng.range(-vyz, vyz)), u2m(rng.range(-vyz, vyz)));
        x.a = {0, 0, u2m(rng.range(g0, g1))};
        x.size0 = u2m(rng.range(5, 7));
        x.size1 = u2m(rng.range(13, 20));
        x.r = x.g = x.b = 0;
        x.alpha0 = std::fmin(1.f, .55f * g.smoke);
        x.fade = true;
        x.hold = hold;
        x.rot0 = rng.range(0, 360);
        x.drot = rng.range(0, 10);
        x.cull = u2m(450);
    };
    for (unsigned i = 0; i < 2; ++i)
        puff(rng.range(.5f, .8f), rng.range(.2f, .6f), 20, 30, 10, 20, 30, rng.range(0, .05f));  // smoke
    for (unsigned i = 0, c = rng.count(0, 1); i < c; ++i) puff(1.6f, .6f, 20, 20, 5, 20, 20, 0); // longSmoke
    return n;
}
// saber/saber_cut (stock JKA), per K2-accepted damaging hit on a droid.
inline unsigned spawn_droid(Pool& pool, double now, V3 point, V3 normal, Rng& rng, Gains g) {
    const Basis hb = basis(normal);
    unsigned n = 0;
    for (unsigned i = 0, c = rng.count(4, 6); i < c; ++i) {
        auto& x = pool.take();
        ++n;
        x.kind = Line;
        x.blend = Additive;
        x.born = now;
        x.life = .1f;
        x.p0 = point;
        x.tip = axis_vel(hb, u2m(rng.range(12, 18)), u2m(rng.range(-10, 10)),
                         u2m(rng.range(-10, 10))); // origin2 12..18, +-10
        x.size0 = x.size1 = u2m(rng.range(.2f, .5f));
        x.r = 1;
        x.g = .9f;
        x.b = .7f;
        x.alpha0 = std::fmin(1.f, rng.range(.25f, 1.f) * g.spark);
        x.fade = true;
        x.hold = 0;
    }
    for (unsigned i = 0, c = rng.count(3, 6); i < c; ++i) {
        auto& x = pool.take();
        ++n;
        x.kind = Tail;
        x.blend = Additive;
        x.born = now;
        x.life = rng.range(.6f, .8f);
        x.p0 = point;
        x.v = axis_vel(hb, u2m(rng.range(120, 250)), u2m(rng.range(-80, 80)), u2m(rng.range(-80, 80)));
        x.a = {0, 0, u2m(-rng.range(350, 450))};
        x.size0 = x.size1 = u2m(rng.range(.3f, .4f));
        x.length0 = u2m(rng.range(4, 10));
        x.length1 = u2m(rng.range(.1f, 1.f));
        x.r = 1;
        x.g = .78f;
        x.b = .42f;
        x.alpha0 = std::fmin(1.f, g.spark);
        x.fade = false;
    }
    for (unsigned i = 0, c = rng.count(3, 5); i < c; ++i) {
        auto& x = pool.take();
        ++n;
        x.kind = Steam;
        x.blend = Alpha;
        x.born = now;
        x.life = rng.range(.8f, 1.f);
        x.p0 = point;
        x.v = axis_vel(hb, u2m(rng.range(8, 16)), u2m(rng.range(-12, 12)), u2m(rng.range(-12, 12)));
        x.a = {0, 0, u2m(rng.range(12, 24))};
        x.size0 = u2m(rng.range(4, 12));
        x.size1 = u2m(rng.range(12, 24));
        x.r = x.g = .82f;
        x.b = .85f;
        x.alpha0 = std::fmin(1.f, rng.range(.2f, .4f) * g.smoke);
        x.fade = true;
        x.hold = 0;
        x.rot0 = rng.range(0, 360);
        x.drot = rng.range(0, 10);
    }
    for (unsigned i = 0; i < 2; ++i) {
        auto& x = pool.take();
        ++n;
        x.kind = Smoke;
        x.blend = Alpha;
        x.born = now;
        x.delay = rng.range(0, .05f);
        x.life = rng.range(.5f, .8f);
        x.p0 = point;
        x.v = axis_vel(hb, u2m(rng.range(20, 30)), u2m(rng.range(-10, 10)), u2m(rng.range(-10, 10)));
        x.a = {0, 0, u2m(rng.range(20, 30))};
        x.size0 = u2m(rng.range(5, 7));
        x.size1 = u2m(rng.range(13, 20));
        x.r = x.g = x.b = 0;
        x.alpha0 = std::fmin(1.f, .55f * g.smoke);
        x.fade = true;
        x.hold = rng.range(.2f, .6f);
        x.rot0 = rng.range(0, 360);
        x.drot = rng.range(0, 10);
        x.cull = u2m(450);
    }
    return n;
}
// Droid bodies by K2 model name (case-insensitive): every shipped mechanical DISM family plus the stock K2 droid model
// families.
inline char lower(char c) {
    return c >= 'A' && c <= 'Z' ? char(c + 32) : c;
}
inline bool starts(const char* s, const char* p) {
    for (; *p; ++s, ++p)
        if (lower(*s) != *p) return false;
    return true;
}
inline bool contains(const char* s, const char* p) {
    for (; *s; ++s)
        if (starts(s, p)) return true;
    return false;
}
inline bool droid_model(const char* m) {
    if (!m || !*m) return false;
    for (const char* p : {"c_drd", "p_hk", "n_hk", "c_hk", "p_t3", "p_g0t0", "c_remote", "c_sentry", "c_senball"})
        if (starts(m, p)) return true;
    return contains(m, "_drd") || contains(m, "droid");
}
// Procedural sprite atlas: 128 x 128 RGBA8, four 64 x 64 tiles. 0 spark (white hot core, soft round falloff), 1 smoke
// (white, soft noisy puff alpha), 2 char (dark brown/black crust, cracks), 3 ember (orange cells and streaks on black,
// used additively).
constexpr unsigned atlas_size = 128, tile_size = 64;
inline float vnoise2(float x, float y, uint32_t seed) {
    const int ix = int(std::floor(x)), iy = int(std::floor(y));
    const float fx = x - float(ix), fy = y - float(iy);
    auto h = [&](int a, int b) {
        uint32_t n = uint32_t(a) * 374761393u + uint32_t(b) * 668265263u + seed * 2246822519u;
        n = (n ^ (n >> 13)) * 1274126177u;
        return float((n ^ (n >> 16)) & 0xffffu) / 65535.f;
    };
    const float sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
    const float a = h(ix, iy), b = h(ix + 1, iy), c = h(ix, iy + 1), d = h(ix + 1, iy + 1);
    return (a + (b - a) * sx) + ((c + (d - c) * sx) - (a + (b - a) * sx)) * sy;
}
inline float fbm(float x, float y, uint32_t seed) {
    return .5f * vnoise2(x, y, seed) + .25f * vnoise2(x * 2, y * 2, seed + 1) +
           .125f * vnoise2(x * 4, y * 4, seed + 2) + .125f * vnoise2(x * 8, y * 8, seed + 3);
}
inline unsigned char byte(float v) {
    return (unsigned char)(v <= 0 ? 0 : v >= 1 ? 255 : int(v * 255.f + .5f));
}
inline void make_atlas(unsigned char (&rgba)[atlas_size * atlas_size * 4]) {
    for (unsigned y = 0; y < atlas_size; ++y)
        for (unsigned x = 0; x < atlas_size; ++x) {
            const unsigned tile = (y / tile_size) * 2 + (x / tile_size);
            const float u = (float(x % tile_size) + .5f) / tile_size, v = (float(y % tile_size) + .5f) / tile_size;
            const float dx = u - .5f, dy = v - .5f, r = 2 * std::sqrt(dx * dx + dy * dy);
            float R = 1, G = 1, B = 1, A = 0;
            if (tile == 0) {
                const float core = std::exp(-r * r * 18.f), halo = r < 1 ? (1 - r) * (1 - r) : 0;
                A = core + .55f * halo;
                R = 1;
                G = .85f + .15f * core;
                B = .7f + .3f * core;
            } else if (tile == 1) {
                const float n = fbm(u * 5, v * 5, 11);
                const float edge = r < 1 ? (1 - r * r) : 0;
                A = edge * edge * (.45f + .55f * n);
            } else if (tile == 2) {
                const float n = fbm(u * 6, v * 6, 23), crack = std::fabs(vnoise2(u * 9, v * 9, 29) - .5f);
                const float k = .10f + .16f * n;
                R = k * 1.25f;
                G = k * .82f;
                B = k * .55f;
                if (crack < .035f) {
                    R *= .35f;
                    G *= .35f;
                    B *= .35f;
                }
                A = .88f;
            } else {
                const float cells = fbm(u * 7, v * 7, 37),
                            streak = std::fabs(std::sin((u * 1.3f + v * .7f) * 9.f + 6.f * fbm(u * 3, v * 3, 41)));
                float e = std::fmax(0.f, cells - .48f) * 3.2f + (streak > .92f ? (streak - .92f) * 9.f : 0.f);
                e = e > 1 ? 1 : e;
                const float rim = r < 1 ? 1.f : 0.f;
                R = e;
                G = e * e * .55f;
                B = e * e * e * .12f;
                A = rim;
            }
            unsigned char* o = rgba + (y * atlas_size + x) * 4;
            o[0] = byte(R);
            o[1] = byte(G);
            o[2] = byte(B);
            o[3] = byte(A);
        }
}
// Tile rectangle in atlas texture coordinates, inset half a texel against bilinear bleeding.
inline void tile_rect(unsigned tile, float& s0, float& t0, float& s1, float& t1) {
    const float in = .5f / atlas_size;
    s0 = (tile % 2) * .5f + in;
    t0 = (tile / 2) * .5f + in;
    s1 = s0 + .5f - 2 * in;
    t1 = t0 + .5f - 2 * in;
}
}
