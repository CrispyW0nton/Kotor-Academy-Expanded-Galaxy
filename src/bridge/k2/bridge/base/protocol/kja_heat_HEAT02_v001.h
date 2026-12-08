#pragma once
// Player heat policy over HEAT01's unchanged v1 wire records. FamRepeater is a transport/tuning bucket for the added
// classes. Do not broaden HEAT01 family_of: its other callers also select K2 damage/TEMPO.
#include "kja_heat_HEAT01_v001.h"
namespace kja_heat02 {
constexpr uint32_t AllRanged = 1u << 14; // optional cfg flag; old readers ignore it
enum Mode : uint32_t { Normal = 0, Rapid = 1, Sniper = 2, Power = 3 };
inline bool ranged(uint32_t c) {
    return c == KJA_W_PISTOL || c == KJA_W_RIFLE || c == KJA_W_SNIPER || c == KJA_W_REPEATER || c == KJA_W_HEAVY;
}
inline bool enabled(const kja_heat::Cfg& c, bool local = true) {
    return local && (c.flags & kja_heat::F_ENABLED) && (c.flags & AllRanged);
}
inline uint32_t family(uint32_t c, uint32_t mode, bool all) {
    const uint32_t f = kja_heat::family_of(c);
    if (f) return f;
    return ranged(c) && (all || mode != Normal) ? uint32_t(kja_heat::FamRepeater) : uint32_t(kja_heat::FamNone);
}
inline kja_heat::Tune frame_tune(const kja_heat::Cfg& c, uint32_t cls, uint32_t mode, bool all) {
    const uint32_t f = family(cls, mode, all);
    kja_heat::Tune t = kja_heat::tune(c.fam[f]);
    // Preserve Rapid heat/cadence, but let slow light-weapon simulations accumulate it too (600 ms sniper x Rapid
    // stretch can exceed 300 ms).
    if (all && ranged(cls) && !kja_heat::family_of(cls)) t.cool_delay = 2000.f;
    if (all && ranged(cls) && mode != Rapid) {
        if (mode == Power || mode == Sniper || !kja_heat::family_of(cls)) {
            // Native 350-600 ms shots and quick charged releases must accumulate. The old 300 ms delay/60 per second
            // erased light-weapon heat.
            t.cool_delay = 2000.f;
            t.stretch_pct = 0.f;
        }
        if (mode == Power)
            t.lockout *= 1.5f;
        else if (mode == Sniper)
            t.lockout *= 1.2f;
    }
    return t;
}
// Pass the old adapter's per-shot multiplier so flag-off/old-peer behavior is exact, including GUNPLAY01's Rapid and
// Power multipliers and feat discounts.
inline kja_heat::Tune shot_tune(kja_heat::Tune t, uint32_t cls, uint32_t mode, int charge, bool all,
                                float legacy_multiplier) {
    if (!all || !ranged(cls) || mode == Rapid) {
        t.hps *= legacy_multiplier;
        if (mode == Power)
            t.lockout *= 1.5f;
        else if (mode == Sniper)
            t.lockout *= 1.2f;
        return t;
    }
    if (mode == Power) {
        const int q = charge < 1 ? 1 : charge > 5 ? 5 : charge;
        t.hps = t.overheat * .35f * (1.f + .5f * float(q)) / 3.5f;
    } else if (mode == Sniper || cls == KJA_W_SNIPER)
        t.hps = t.overheat * .25f;
    else if (cls == KJA_W_PISTOL)
        t.hps = t.overheat * .08f;
    else if (cls == KJA_W_RIFLE)
        t.hps = t.overheat * .06f;
    return t;
}
static_assert(sizeof(kja_heat::Cfg) == 384 && sizeof(kja_heat::Status) == 448 && sizeof(kja_heat::Shared) == 896,
              "HEAT02 retains HEAT01 ABI");
}
