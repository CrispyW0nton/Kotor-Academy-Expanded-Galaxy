// K2 lethal receipt remains the only authority. No protocol changes.
#pragma once
#include <cstdint>
namespace kja_dismtrace {
struct Config {
    bool enabled = true, force = false, trace = true;
    unsigned chance = 100;
    bool attachment_select = true, party_kills = true, late_death = true, refusal_changes = true;
};
inline Config config;
constexpr uint32_t mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
constexpr unsigned roll(uint32_t session, uint32_t target, uint32_t hit, uint64_t qpc) {
    return mix(session ^ mix(target) ^ mix(hit) ^ uint32_t(qpc) ^ uint32_t(qpc >> 32)) % 100u;
}
constexpr bool allowed(bool enabled, bool force, unsigned chance, unsigned value) {
    return !enabled || force || (chance >= 100) || (chance > 0 && value < chance);
}
static_assert(!allowed(true, false, 0, 0), "zero chance never cuts");
static_assert(allowed(true, true, 0, 99), "force bypasses chance only");
static_assert(allowed(true, false, 35, 34) && !allowed(true, false, 35, 35), "percent boundary");
static_assert(allowed(true, false, 100, 99) && allowed(false, false, 0, 99), "full chance and legacy rollback");
}
