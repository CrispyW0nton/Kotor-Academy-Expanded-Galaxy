#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>
// Pure presentation policy. No projectile/damage/fire-rate authority.
namespace kja_muzzle2 {
inline bool enabled = true;
enum Style : unsigned { pistol, rifle, disruptor, ion, heavy, dual, sonic, bowcaster, basilisk, style_count };
enum Colour : unsigned { red, blue, green, white_blue, white, amber, colour_count };
struct RGB {
    float r, g, b;
};
inline constexpr RGB colours[] = {
    {1.0000000000f, 0.1163793103f, 0.1939655172f}, {0.1163793103f, 0.4698275862f, 1.0000000000f},
    {0.1163793103f, 1.0000000000f, 0.3404266879f}, {0.5500000000f, 0.8000000000f, 1.0000000000f},
    {1.0000000000f, 1.0000000000f, 1.0000000000f}, {1.0000000000f, 0.2300000000f, 0.0450000000f}};
struct Profile {
    double core, flare, glow, smoke, fp_diameter, world_diameter, light_radius, light_intensity;
};
inline constexpr Profile profiles[] = {
    {.025, .040, .060, 0, .110, .180, .75, .70},     {.028, .045, .065, 0, .130, .230, 1.0, .85},
    {.020, .035, .055, 0, .125, .200, .85, .75},     {.030, .050, .070, 0, .135, .220, 1.0, .80},
    {.033, .055, .080, .160, .170, .300, 1.25, 1.0}, {.022, .038, .055, 0, .095, .160, .65, .55},
    {.024, .045, .070, 0, .135, .220, .80, .65},     {.030, .050, .075, 0, .145, .250, 1.05, .85},
    {.033, .060, .090, .180, .185, .340, 1.4, 1.1}};
struct Selection {
    unsigned style = pistol, colour = red;
    bool eligible = false;
};
// Generated from the effective baseitems.2da row labels; protocol family is retained for heavy/dual and is never
// inferred from a friendly weapon name.
inline Selection select(unsigned base, unsigned family, const char* bolt, bool is_dual = false) {
    Selection s{};
    s.eligible = family >= 6 && family <= 10; // KJA_W_PISTOL..
    switch (base) {
        case 12:
        case 13:
        case 14:
        case 15:
        case 16:
        case 17:
        case 104: s.style = pistol; break;
        default: s.style = family == 6 ? pistol : (family == 8 || family == 10) ? heavy : rifle; break;
    }
    if (is_dual) s.style = dual;
    if (bolt && std::strstr(bolt, "bo_")) {
        s.colour = amber;
        s.style = basilisk;
    } else if (bolt && std::strstr(bolt, "_bc")) {
        s.colour = green;
        if (!is_dual) s.style = bowcaster;
    } else if (bolt && std::strstr(bolt, "_g")) {
        s.colour = green;
    } else if (bolt && (std::strstr(bolt, "_b") || std::strstr(bolt, "_pb_b"))) {
        s.colour = white_blue;
        if (!is_dual && s.style != heavy) s.style = ion;
    } else if (bolt && (std::strstr(bolt, "_w") || std::strstr(bolt, "_pb_w"))) {
        s.colour = white;
        if (!is_dual && s.style != heavy) s.style = disruptor;
    } else if (bolt && (std::strstr(bolt, "_s") || std::strstr(bolt, "_pb_s"))) {
        s.colour = white;
        if (!is_dual && s.style != heavy) s.style = sonic;
    } else
        s.colour = red;
    return s;
}
inline uint32_t mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
class Variations {
    struct Entry {
        bool used = false;
        uint32_t owner = 0, item = 0, count = 0;
        unsigned hand = 0;
        unsigned order[4]{0, 1, 2, 3}, last = 4;
    };
    Entry slots_[64]{};
    unsigned cursor_ = 0;

public:
    void clear() {
        for (auto& s : slots_) s = {};
        cursor_ = 0;
    }
    unsigned next(uint32_t owner, uint32_t item, unsigned hand) {
        Entry* e = nullptr;
        for (auto& s : slots_)
            if (s.used && s.owner == owner && s.item == item && s.hand == hand) {
                e = &s;
                break;
            }
        if (!e) {
            for (auto& s : slots_)
                if (!s.used) {
                    e = &s;
                    break;
                }
            if (!e) e = &slots_[cursor_++ % 64];
            *e = {true, owner, item, 0, hand};
        }
        // Shuffle each four-shot block; no adjacent repeat at a block boundary.
        if ((e->count & 3u) == 0) {
            for (unsigned i = 0; i < 4; ++i) e->order[i] = i;
            uint32_t h = mix(owner ^ mix(item) ^ hand ^ mix(e->count >> 2));
            for (unsigned i = 3; i > 0; --i) {
                h = mix(h + i * 0x9e3779b9u);
                std::swap(e->order[i], e->order[h % (i + 1)]);
            }
            if (e->order[0] == e->last) std::swap(e->order[0], e->order[1]);
        }
        const unsigned out = e->order[e->count++ & 3u];
        e->last = out;
        return out;
    }
};
inline constexpr double scales[] = {.90, 1.04, .96, 1.10};
inline constexpr double rotations[] = {.0872664626, .628318531, 1.274090354, 2.14675498};
inline bool model_name(Selection s, unsigned variant, char (&name)[17]) {
    if (!s.eligible || s.style >= style_count || s.colour >= colour_count || variant > 3) return false;
    const char prefix[] = "kzmz";
    std::memcpy(name, prefix, 4);
    name[4] = char('0' + s.style);
    name[5] = char('0' + s.colour);
    name[6] = char('0' + variant);
    name[7] = 0;
    return true;
}
}
