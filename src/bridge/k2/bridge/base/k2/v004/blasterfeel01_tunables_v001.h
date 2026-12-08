#pragma once
#include <cstdint>

namespace kja_blastfeel01 {
struct Mode {
    unsigned damage_percent;   // Positive, mitigated native damage only.
    unsigned interval_percent; // Percent of the ordinary JA weapon interval, before heat.
    unsigned stagger_percent;  // Chance to request the longer torso reaction on an ordinary hit.
    unsigned rolls_per_round;  // Existing TEMPO01 token rate floor, if the gate is enabled.
};
// Shared KOTOR I campaign host and KOTOR II setting. Power uses the native charge/release and feat. A Power tap that
// resolves as Standard uses Standard here.
inline constexpr Mode standard{135, 85, 10, 3};
inline constexpr Mode rapid{112, 40, 6, 4};
inline constexpr Mode power{155, 125, 18, 3};
inline constexpr unsigned marker_ms = 125;
inline constexpr unsigned critical_marker_ms = 195;
inline constexpr unsigned flinch_ms = 115;
inline constexpr unsigned stagger_ms = 175;
inline constexpr unsigned critical_flinch_ms = 230;
inline constexpr bool starter_row(unsigned row) {
    return row == 12 || row == 77;
}

// kja_blasters_BLASTER01_v001.h family tags. Sniper is intentionally outside this setting.
inline constexpr const Mode* mode(unsigned family) {
    return family == 0 ? &standard : family == 1 ? &rapid : family == 3 ? &power : nullptr;
}
inline constexpr int scaled(int damage, unsigned percent) {
    const int n = (damage * int(percent) + 50) / 100;
    return n > 32767 ? 32767 : n;
}
inline int scale_channels(int16_t* channels, int total, unsigned percent) {
    if (!channels || total <= 0 || total > 32767 || percent < 100 || percent > 155) return total;
    int sum = 0;
    for (unsigned i = 0; i < 14; ++i) {
        if (channels[i] < -1) return total;
        if (channels[i] > 0) sum += channels[i];
    }
    if (sum != total || channels[14] != total) return total;
    int prefix = 0;
    int previous = 0;
    for (unsigned i = 0; i < 14; ++i) {
        if (channels[i] <= 0) continue;
        prefix += channels[i];
        const int next = scaled(prefix, percent);
        channels[i] = int16_t(next - previous);
        previous = next;
    }
    channels[14] = int16_t(previous);
    return previous;
}
inline constexpr uint32_t mix(uint32_t n) {
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    return n ^ (n >> 16);
}
inline constexpr unsigned reaction_ms(unsigned family, bool critical, uint32_t event_seed) {
    if (critical) return critical_flinch_ms;
    const Mode* setting = mode(family);
    return setting && mix(event_seed) % 100 < setting->stagger_percent ? stagger_ms : flinch_ms;
}
}
