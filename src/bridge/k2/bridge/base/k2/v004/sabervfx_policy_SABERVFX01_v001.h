#pragma once
#include <cstdint>
namespace kja_sabervfx {
// Reserved SWING subtype; neither changes VFX02 layout nor becomes a projectile.
constexpr uint32_t tag = 0x5ab10000u;
enum Kind : unsigned { clash = 1, wall = 2, lock = 3, bolt = 4, hit = 5 };
constexpr bool tagged(uint32_t v) {
    return (v & 0xffffff00u) == tag && (v & 255u) >= clash && (v & 255u) <= lock;
}
constexpr bool damaging(bool dispatch, bool fault, int native_result, bool rolled, unsigned result, int damage,
                        unsigned kind) {
    return dispatch && !fault && native_result > 0 && rolled && result >= 1 && result <= 3 && damage > 0 && kind == 1;
}
struct Rate {
    uint64_t start = 0;
    unsigned used = 0;
    bool take(uint64_t now, unsigned cap) {
        if (!start || now < start || now - start >= 1000) {
            start = now;
            used = 0;
        }
        if (used >= cap) return false;
        ++used;
        return true;
    }
};
constexpr double trail_alpha(double age, double life, double speed, double gain) {
    return age < 0 || age >= life || life <= 0 || speed < .15 || gain <= 0
               ? 0
               : (1 - age / life) * (speed >= 8 ? 1 : speed / 8) * .35 * gain;
}
}
