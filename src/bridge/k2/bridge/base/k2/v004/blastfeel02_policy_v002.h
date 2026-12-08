#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kja_blastfeel02 {

enum class Surface : unsigned {
    Flesh,
    Armor,
    Droid,
    Shield,
    Saber,
    Stone,
    Metal,
    Dirt,
    Critical,
    Kill,
    Muzzle,
    MuzzleVariant
};
enum class Mode { Standard, Rapid, Power, Other };
inline constexpr Mode mode(unsigned family) {
    switch (family) {
        case 0: return Mode::Standard;
        case 1: return Mode::Rapid;
        case 3: return Mode::Power;
        default: return Mode::Other;
    }
}

struct Tuning {
    double size;
    double tracer_metres;
    double kick_degrees;
    double impact_seconds;
    unsigned flinch_ms;
    const char* shot_sound;
};
inline constexpr Tuning tuning(Mode m) {
    switch (m) {
        case Mode::Rapid: return {.82, 1.15, .095, .24, 95, "kb2_shot_r"};
        case Mode::Power: return {1.24, 1.90, .32, .38, 175, "kb2_shot_p"};
        case Mode::Standard: return {1., 1.50, .16, .30, 115, "kb2_shot_s"};
        default: return {1., 1.32, 0., .28, 115, nullptr};
    }
}
inline constexpr unsigned marker_ms = 115;
inline constexpr unsigned critical_marker_ms = 153;
inline constexpr unsigned kill_marker_ms = 178;
inline constexpr unsigned critical_flinch_ms = 202;
inline constexpr unsigned camera_recovery_ms = 84;
inline constexpr double flash_seconds = .043;
inline constexpr double close_tracer_m = 1.18;
inline constexpr double tracer_fade_m = 1.35;

// IMPACT only. JA may replace an empty reserved2 or preserve the mode tag and charge while populating spare bits 8..10.
// Other owners stay opaque.
inline constexpr std::uint32_t material_mask = 0x700u;
inline constexpr std::uint32_t prefire_tag = 0x800u; // NPC MOVE presentation only
inline constexpr std::uint32_t material_bits(unsigned material) {
    return (material >= 1 && material <= 3) ? material << 8u : 0u;
}
inline constexpr Surface world_surface(std::uint32_t bits) {
    switch ((bits & material_mask) >> 8u) {
        case 2: return Surface::Metal;
        case 3: return Surface::Dirt;
        default: return Surface::Stone;
    }
}

inline constexpr Surface contact_surface(Surface base, int result, int damage, bool killed) {
    if (damage <= 0 || base == Surface::Shield) return base;
    if (killed) return Surface::Kill;
    return result == 2 ? Surface::Critical : base;
}

struct CameraPulse {
    std::uint64_t born = 0;
    double degrees = 0.;
    unsigned gain = 0;

    void clear() {
        born = 0;
        degrees = 0.;
    }
    void fire(std::uint64_t now, Mode m) {
        if (!gain || m == Mode::Other) return;
        born = now;
        degrees = tuning(m).kick_degrees;
    }
    double sample(std::uint64_t now) const {
        if (!born || now < born || now - born >= camera_recovery_ms) return 0.;
        const double remaining = 1. - double(now - born) / camera_recovery_ms;
        return degrees * (gain / 100.) * remaining * remaining;
    }
};
}
