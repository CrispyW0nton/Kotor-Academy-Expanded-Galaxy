#pragma once
// No file input, no Movie Duels, JKA or K2 pixels. RGB is white (tinted by vertex colour); alpha carries the shape. U,
// v in [-1,1] per cell, r = radius. Cell v axis is the LONG axis of the streak cells (0, 3, 7 across = u).
//   0 spark streak across exp(-(u/.30)^2); along: head at v=+.7, exponential tail to v=-1
//   1 hot core exp(-(r/.22)^2) + .25 exp(-(r/.60)^2)
//   2 soft halo (1-r)^2.2
//   3 anamorphic exp(-(u/.12)^2) (1-|v|)^1.6 + .6 exp(-(r/.12)^2)
//   4 4-point star rays exp(-(|w|/.035)^2)(1-|l|)^2 at 0/90 deg + 25% diagonal rays + core
//   5 smoke puff 3-octave value noise (period 4, 8, 16) x (1-r^2)
//   6 scorch blob 1 - smoothstep(.55, 1.0, r + .18 noise)
//   7 glow line across exp(-(u/.20)^2) + .35 exp(-(u/.55)^2); along x (.9 + .1 noise)
// The outer texel ring of every cell is alpha 0, so bilinear filtering never bleeds between cells.
#include <cstdint>
#include <cmath>
namespace kja_clash13m_atlas {
constexpr unsigned width = 256, height = 128, cell = 64, cells = 8, bytes = width * height * 4;
constexpr uint32_t seed = 0x13d5ab1u;
inline float hash(int x, int y, uint32_t s) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return float(h & 0xffffffu) / 16777215.f;
}
inline float vnoise(float x, float y, int period, uint32_t s) { // tileable bilinear value noise
    const float fx = std::floor(x), fy = std::floor(y);
    const int ix = int(fx), iy = int(fy);
    const float tx = x - fx, ty = y - fy;
    auto at = [&](int a, int b) { return hash(((a % period) + period) % period, ((b % period) + period) % period, s); };
    const float sx = tx * tx * (3 - 2 * tx), sy = ty * ty * (3 - 2 * ty);
    const float a = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * sx,
                b = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * sx;
    return a + (b - a) * sy;
}
inline float clampf(float x) {
    return x < 0 ? 0 : x > 1 ? 1 : x;
}
inline float smooth(float a, float b, float x) {
    const float t = clampf((x - a) / (b - a));
    return t * t * (3 - 2 * t);
}
inline float shape(unsigned c, float u, float v) {
    const float r = std::sqrt(u * u + v * v), au = std::fabs(u), av = std::fabs(v);
    const float nu = (u + 1) * .5f, nv = (v + 1) * .5f;
    switch (c) {
        case 0: {
            const float across = std::exp(-(u / .30f) * (u / .30f));
            const float along =
                v >= .7f ? std::exp(-((v - .7f) / .10f) * ((v - .7f) / .10f)) : std::exp(-(.7f - v) / .55f);
            return across * along * (1 - smooth(.9f, 1.f, av));
        }
        case 1: {
            const float a = std::exp(-(r / .22f) * (r / .22f)) + .25f * std::exp(-(r / .60f) * (r / .60f));
            return clampf(a) * (1 - smooth(.85f, 1.f, r));
        }
        case 2: return r >= 1 ? 0.f : std::pow(1 - r, 2.2f);
        case 3: {
            const float a = std::exp(-(u / .12f) * (u / .12f)) * std::pow(clampf(1 - av), 1.6f) +
                            .6f * std::exp(-(r / .12f) * (r / .12f));
            return clampf(a);
        }
        case 4: {
            auto ray = [](float w, float l) {
                return std::exp(-(std::fabs(w) / .035f) * (std::fabs(w) / .035f)) *
                       std::pow(clampf(1 - std::fabs(l)), 2.f);
            };
            const float k = .70710678f, du = (u + v) * k, dv = (v - u) * k;
            const float a =
                ray(v, u) + ray(u, v) + .25f * (ray(dv, du) + ray(du, dv)) + std::exp(-(r / .10f) * (r / .10f));
            return clampf(a) * (1 - smooth(.92f, 1.f, r));
        }
        case 5: {
            const float n = .5f * vnoise(nu * 4, nv * 4, 4, seed + 5) + .3f * vnoise(nu * 8, nv * 8, 8, seed + 6) +
                            .2f * vnoise(nu * 16, nv * 16, 16, seed + 7);
            return clampf(n * 1.3f - .15f) * clampf(1 - r * r);
        }
        case 6: {
            const float n = vnoise(nu * 6, nv * 6, 6, seed + 9) - .5f;
            return r >= 1.2f ? 0.f : 1 - smooth(.55f, 1.f, r + .18f * n);
        }
        case 7: {
            const float a = std::exp(-(u / .20f) * (u / .20f)) + .35f * std::exp(-(u / .55f) * (u / .55f));
            const float n = vnoise(0, nv * 8, 8, seed + 11);
            return clampf(a * (.9f + .1f * n));
        }
        default: return 0;
    }
}
// Writes width*height*4 bytes. Deterministic for a given compiler and CRT (no RNG state, no input); the hash is
// recorded.
inline void generate(uint8_t* rgba) {
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x) {
            const unsigned c = (y / cell) * 4 + x / cell, lx = x % cell, ly = y % cell;
            uint8_t* p = rgba + (size_t(y) * width + x) * 4;
            p[0] = p[1] = p[2] = 255;
            if (lx == 0 || ly == 0 || lx == cell - 1 || ly == cell - 1) {
                p[3] = 0;
                continue;
            }
            const float u = (float(lx) + .5f) / cell * 2 - 1, v = (float(ly) + .5f) / cell * 2 - 1;
            p[3] = uint8_t(std::lround(clampf(shape(c, u, v)) * 255.f));
        }
}
}
