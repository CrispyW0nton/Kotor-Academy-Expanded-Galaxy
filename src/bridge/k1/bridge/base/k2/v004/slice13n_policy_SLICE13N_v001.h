#pragma once
// Policy for glowing saber slice lines on creature / enemy bodies. Pure functions only (no GL, no native reads):
// limits, settings defaults, name hashing, the life envelopes and the two ORIGINAL procedural textures (scorch band and
// hot core band, 64 x 16 RGBA each, generated from integer hashes at configure time; no asset from any game).
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace kja_slice13n {
constexpr unsigned pool_cap = 64;     // lines alive at once (all bodies)
constexpr unsigned max_samples = 13;  // centreline samples per line (conformed to the hit surface)
constexpr unsigned walk_samples = 11; // samples walked per line (odd: centre + 5 per side)
constexpr unsigned max_bones = 8;     // distinct skin bones a line may use
constexpr unsigned max_chain = 24;    // ancestors of the dominant bone kept for the DISM04 limb test
constexpr unsigned max_inf = 4;       // skin influences per strip vertex
constexpr unsigned pending_cap = 8;   // accepted hits waiting for MESHCOLL's first capture (late route)
constexpr unsigned miss_limit = 30;   // consecutive unreadable frames before a line is retired
constexpr unsigned tex_w = 64, tex_h = 16;
constexpr float late_window_s = .35f; // late route: give up if the actor is not captured / not hit within this time
struct Config {
    bool enabled = true;
    unsigned per_body = 8;
    float life_s = 25, length_cm = 16, width_cm = 3, glow_gain = 1, scorch_gain = 1, kill_scale = 1.3f, lift_mm = 3;
};
inline float clampf(float v, float lo, float hi) {
    return std::isfinite(v) ? std::min(hi, std::max(lo, v)) : lo;
}
// 1a of the lower-cased node name (MDL node names compare case-insensitively).
inline uint32_t fnv_lower(const char* s, unsigned max = 64) {
    uint32_t h = 2166136261u;
    if (!s) return h;
    for (unsigned i = 0; i < max && s[i]; ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + 32);
        h ^= c;
        h *= 16777619u;
    }
    return h;
}
inline float hash01(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return float(x & 0xffffffu) / float(0x1000000u);
}
inline float smooth(float e0, float e1, float x) {
    const float t = clampf((x - e0) / (e1 - e0), 0, 1);
    return t * t * (3 - 2 * t);
}
inline float noise1(float x, uint32_t seed) {
    const float f = std::floor(x);
    const uint32_t i = uint32_t(int32_t(f));
    const float t = x - f, u = t * t * (3 - 2 * t);
    return hash01(i * 747796405u + seed) * (1 - u) + hash01((i + 1u) * 747796405u + seed) * u;
}
inline float noise2(float x, float y, uint32_t seed) {
    const float fx = std::floor(x), fy = std::floor(y);
    const uint32_t ix = uint32_t(int32_t(fx)), iy = uint32_t(int32_t(fy));
    const float tx = x - fx, ty = y - fy, ux = tx * tx * (3 - 2 * tx), uy = ty * ty * (3 - 2 * ty);
    auto h = [&](uint32_t a, uint32_t b) { return hash01(a * 747796405u + b * 2891336453u + seed); };
    const float a = h(ix, iy) * (1 - ux) + h(ix + 1u, iy) * ux,
                b = h(ix, iy + 1u) * (1 - ux) + h(ix + 1u, iy + 1u) * ux;
    return a * (1 - uy) + b * uy;
}
// Life envelopes. Age = unpaused seconds since the hit (paused / menu / dialogue frames do not age a line). White-hot
// onset 0.25 s; orange-white core cooling (e-fold 3 s, gone below 2 %); dark scorch fades in over 0.6 s, holds, and
// fades over the last 30 % of the life (default 25 s).
inline float onset(float age) {
    return age >= 0 && age < .25f ? 1 - age / .25f : 0;
}
inline float glow(float age) {
    if (age < 0) return 0;
    const float g = std::exp(-age / 3.f);
    return g < .02f ? 0 : g;
}
inline float flicker(float age, uint32_t seed) {
    return 1 + .3f * (2 * noise1(age * 2.f, seed) - 1) * clampf(1 - age / 12.f, 0, 1);
}
inline float scorch(float age, float life) {
    if (age < 0 || life <= 0 || age >= life) return 0;
    return .88f * smooth(0, .6f, age) * (1 - smooth(.7f * life, life, age));
}
inline void heat_colour(float age, float& r, float& g, float& b) {
    const float h = std::exp(-std::max(0.f, age) / 1.2f), deep = clampf((age - 4.f) / 6.f, 0, 1);
    r = 1 - .15f * deep;
    g = .42f + (.93f - .42f) * h;
    b = .07f + (.72f - .07f) * h;
    g = g + (.14f - g) * deep;
    b = b + (.03f - b) * deep;
}
inline float taper(float s) {
    return smooth(0, .16f, s) * smooth(0, .16f, 1 - s);
}
// Scorch band: ragged dark smoky edge (alpha; RGB white so the vertex colour decides the tint). Border texels are fully
// transparent so GL_CLAMP_TO_EDGE never smears the band past the strip ends.
inline void build_scorch(uint8_t* rgba) {
    for (unsigned y = 0; y < tex_h; ++y)
        for (unsigned x = 0; x < tex_w; ++x) {
            const float s = (x + .5f) / tex_w, t = (y + .5f) / tex_h, d = std::fabs(2 * t - 1);
            const float rag = .72f + .28f * noise2(s * 11.f, t * 2.f, 0x51c3u);
            const float edge = 1 - smooth(.30f * rag, .98f * rag, d);
            const float ends = smooth(0, .20f, s + .06f * (noise1(t * 6.f, 0x77u) - .5f)) *
                               smooth(0, .20f, 1 - s + .06f * (noise1(t * 6.f, 0x99u) - .5f));
            float a = edge * ends * (.72f + .28f * noise2(s * 23.f, t * 7.f, 0x2bu));
            if (x == 0 || y == 0 || x == tex_w - 1 || y == tex_h - 1) a = 0;
            uint8_t* p = rgba + 4 * (y * tex_w + x);
            p[0] = p[1] = p[2] = 255;
            p[3] = uint8_t(clampf(a, 0, 1) * 255.f + .5f);
        }
}
// Hot core band: narrow gaussian core whose width breathes slightly along the cut, ember speckle; alpha carries the
// intensity.
inline void build_glow(uint8_t* rgba) {
    for (unsigned y = 0; y < tex_h; ++y)
        for (unsigned x = 0; x < tex_w; ++x) {
            const float s = (x + .5f) / tex_w, t = (y + .5f) / tex_h, d = std::fabs(2 * t - 1);
            const float w = .16f + .07f * noise1(s * 7.f, 0x5u);
            const float core = std::exp(-(d / w) * (d / w));
            float a =
                core * smooth(0, .24f, s) * smooth(0, .24f, 1 - s) * (.82f + .18f * noise2(s * 29.f, t * 5.f, 0x41u));
            if (x == 0 || y == 0 || x == tex_w - 1 || y == tex_h - 1) a = 0;
            uint8_t* p = rgba + 4 * (y * tex_w + x);
            p[0] = p[1] = p[2] = 255;
            p[3] = uint8_t(clampf(a, 0, 1) * 255.f + .5f);
        }
}
}
