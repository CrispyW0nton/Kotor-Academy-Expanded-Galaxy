#pragma once
#include <cstdint>

namespace kja_bhabil02 {
constexpr uint32_t invalid = 0x7f000000u;
constexpr unsigned hook = 2, flame = 3, bolt = 4, rocket = 5, hkRocket = 6, hkFlame = 7;
constexpr unsigned hkStun = 8; // The HK utility's retail stun ray (116) in Classic
constexpr bool native_hk(unsigned ability) {
    return ability == hkRocket || ability == hkFlame || ability == hkStun;
}
constexpr uint32_t bit(unsigned ability) {
    return 1u << ability;
}

constexpr bool in_range(unsigned ability, float range) {
    switch (ability) {
        case hook: return range >= 2.5f && range <= 6.8f;
        case flame: return range >= 1.6f && range <= 3.0f;
        case bolt: return range >= 2.8f && range <= 8.5f;
        case rocket: return range >= 5.f && range <= 11.f;
        case hkFlame: return range >= 2.f && range <= 3.f;
        case hkRocket: return range >= 8.f && range <= 12.f;
        case hkStun: return range >= 1.5f && range <= 4.5f; // (fireStun361 reach 4.5 m)
        default: return false;
    }
}

struct Cast {
    uint32_t actor = invalid, target = invalid, item = invalid, property = 0, spell = 0;
    uint64_t deadline = 0;
    unsigned ability = 0;
    bool committed = false;

    bool same(uint32_t source, uint32_t victim, uint32_t device, uint32_t prop) const {
        return ability && source == actor && victim == target && device == item && prop == property;
    }
    bool debit(uint32_t before, uint32_t after, unsigned charges, unsigned left) {
        if (committed || after != before + 1u) return false;
        committed = true;
        return charges >= 1u && left == charges - 1u;
    }
};

constexpr float distance2(float x, float y, float z) {
    return x * x + y * y + z * z;
}

inline bool clear_party_rocket(float dx, float dy, float dz, float x, float y, float z) {
    const float d = distance2(dx, dy, dz);
    if (!(d >= 64.f && d <= 144.f)) return false;
    const float u = (x * dx + y * dy + z * dz) / d;
    const float t = u < 0.f ? 0.f : u > 1.f ? 1.f : u;
    // Reserve a wider envelope at the victim for the native explosive spell.
    return distance2(x - dx, y - dy, z - dz) > 16.f && distance2(x - t * dx, y - t * dy, z - t * dz) > 2.25f;
}
}
