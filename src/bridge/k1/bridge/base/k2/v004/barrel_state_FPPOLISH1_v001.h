#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace kja_barrel1 {
struct Owner {
    uint64_t session = 0;
    uint32_t epoch = 0, area = 0, actor = 0, revision = 0, item = 0;
    uintptr_t body = 0;
    bool same(const Owner& b) const {
        return session == b.session && epoch == b.epoch && area == b.area && actor == b.actor &&
               revision == b.revision && item == b.item && body == b.body;
    }
};
struct State {
    Owner owner{};
    bool seeded = false, clock = false;
    uint32_t frame = 0, sequence = 0;
    double last = 0, until = 0, speed = 0, angle = 0;
    void reset() { *this = {}; }
    void bind(const Owner& o) {
        if (!seeded || !owner.same(o)) {
            reset();
            owner = o;
            seeded = true;
        }
    }
    bool shot(uint32_t seq, double now) {
        if (!seq || sequence == seq || !std::isfinite(now)) return false;
        sequence = seq;
        until = now + .35;
        return true;
    }
    void step(uint32_t f, double now, bool paused, bool flourish) {
        if (clock && f == frame) return;
        double dt = clock ? now - last : 0;
        frame = f;
        last = now;
        clock = true;
        if (!std::isfinite(dt) || dt < 0 || dt > .5) {
            until = 0;
            speed = 0;
            return;
        }
        if (paused) {
            until = 0;
            return;
        }
        const double want = flourish || now < until ? 1. : 0.;
        const double before = speed, d = dt / (want > speed ? .12 : .25);
        speed = want > speed ? (std::min)(want, speed + d) : (std::max)(want, speed - d);
        angle = std::remainder(angle + (before + speed) * .5 * 9.42477796076938 * dt, 6.283185307179586);
    }
};
}
