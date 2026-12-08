#pragma once
#include <cstdint>
namespace kja_sabervfx02 {
constexpr uint32_t request_flag = 0x10000000u, tag = 0x5ab20000u;
constexpr uint32_t action_bit = 0x8000u, flight_bit = 0x4000u;
constexpr bool tagged(uint32_t v) {
    return (v & 0xffff0000u) == tag;
}
constexpr unsigned blades(uint32_t v) {
    return (v >> 10) & 15u;
}
constexpr bool ordered(uint64_t a, uint64_t b) {
    return a && b >= a;
}
constexpr double elapsed(uint64_t a, uint64_t b, uint64_t freq) {
    return ordered(a, b) && freq ? double(b - a) * 1000.0 / double(freq) : -1.;
}
constexpr double saturate(double x) {
    return x < 0 ? 0 : x > 1 ? 1 : x;
}
// QPC only: no simulation, animation or input clock is writable here.
struct Gate {
    uint64_t stamp = 0, start = 0, stop = 0;
    uint32_t word = 0;
    void clear() {
        stamp = start = stop = 0;
        word = 0;
    }
    bool accept(uint32_t w, uint64_t q) {
        if (!tagged(w) || !q || (stamp && q <= stamp)) return false;
        const bool was = (word & action_bit) != 0, on = (w & action_bit) != 0;
        if (on && !was) {
            start = q;
            stop = 0;
        }
        if (!on && was) stop = q;
        stamp = q;
        word = w;
        return true;
    }
    constexpr bool fresh(uint64_t now, uint64_t freq) const {
        const double age = elapsed(stamp, now, freq);
        return age >= 0 && age <= 100.;
    }
    constexpr bool append(uint64_t sample, uint64_t now, uint64_t freq) const {
        return fresh(now, freq) && (word & action_bit) && !(word & flight_bit) && ordered(start, sample) &&
               blades(word);
    }
    constexpr double weight(uint64_t sample, uint64_t now, uint64_t freq) const {
        if (!fresh(now, freq) || (word & flight_bit) || !ordered(start, sample)) return 0;
        const double rise = saturate(elapsed(start, sample, freq) / 20.);
        if (word & action_bit) return rise;
        const double age = elapsed(stop, now, freq);
        return age >= 0 ? rise * (1. - saturate(age / 60.)) : 0.;
    }
};
}
