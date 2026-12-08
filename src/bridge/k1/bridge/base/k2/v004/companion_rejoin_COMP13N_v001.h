#pragma once
// COMPFOLLOW01 extends the COMPANION13N native rejoin path with grounded samples and a rendered-view gate.
#include "kja_compfollow_wire_COMPFOLLOW01_v001.h"
#include <cmath>
#include <cstdint>

namespace kja_comp13n {
struct Config {
    bool enabled = true;
    float stuck_min_m = 4.f, far_m = 18.f;
    uint32_t stuck_ms = 200, far_ms = 1200, cooldown_ms = 6000;
    bool follow59 = true;
    uint32_t follow59_ms = 3000;
    bool follow61 = true;
    uint32_t follow61_ms = 4000, follow61_hold_ms = 10000;
    float follow61_regrant_m = 3.5f;
};
inline Config cfg;
struct P {
    float x = 0, y = 0, z = 0;
};
inline float dist(P a, P b) {
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return std::sqrt(x * x + y * y + z * z);
}
inline bool finite(P a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}

struct View {
    P eye, forward;
    bool valid = false;
    bool hides(P p) const {
        if (!valid || !finite(eye) || !finite(forward) || !finite(p)) return false;
        const float d = dist(eye, p);
        const float norm = dist(forward, {});
        if (!(d >= 2.2f && norm > .98f && norm < 1.02f)) return false;
        // A 1.1 m character envelope must stay beyond a conservative 81-degree view cone.
        const float dot = (p.x - eye.x) * forward.x + (p.y - eye.y) * forward.y + (p.z + .9f - eye.z) * forward.z;
        return dot + 1.1f < .15f * d;
    }
};

constexpr unsigned TrailN = 40;
struct Sample {
    P p;
    uint64_t ms = 0;
};
struct Trail {
    Sample points[TrailN];
    unsigned head = 0, count = 0;
    uint32_t area = 0, actor = 0;
};
struct Watch {
    uint32_t id = 0;
    uint64_t since = 0, last = 0, tried = 0;
    uint8_t reason = 0;
};

struct Recovery {
    Trail trail;
    Watch watch[2];
    P last_spot;
    uint64_t last_spot_ms = 0;

    void reset() { *this = {}; }

    void observe(uint32_t area, uint32_t actor, P p, uint64_t now) {
        if (!finite(p)) return;
        if (area != trail.area || actor != trail.actor) {
            reset();
            trail.area = area;
            trail.actor = actor;
        }
        if (trail.count) {
            const auto& previous = trail.points[(trail.head + TrailN - 1) % TrailN];
            const float gap = dist(previous.p, p);
            if (gap > 24.f) {
                trail.count = 0;
                trail.head = 0;
            } else if (gap < .55f && now - previous.ms < 1000)
                return;
        }
        trail.points[trail.head] = {p, now};
        trail.head = (trail.head + 1) % TrailN;
        if (trail.count < TrailN) ++trail.count;
    }

    bool time_to_recover(unsigned index, uint32_t id, uint8_t why, uint64_t now, uint32_t delay) {
        if (index < 1 || index > 2) return false;
        auto& w = watch[index - 1];
        if (w.id != id) {
            w = {};
            w.id = id;
        }
        if (w.reason != why) {
            w.reason = why;
            w.since = now;
        }
        if (!why || now - w.since < delay || (w.last && now - w.last < cfg.cooldown_ms) ||
            (w.tried && now - w.tried < 400))
            return false;
        w.tried = now;
        return true;
    }

    bool candidate(unsigned age, P leader, const View& view, uint64_t now, P& out) const {
        if (age >= trail.count) return false;
        const auto& sample = trail.points[(trail.head + TrailN - 1 - age) % TrailN];
        if (now < sample.ms || now - sample.ms > 9000) return false;
        const float gap = dist(leader, sample.p);
        if (!(gap >= 2.7f && gap <= 9.f) || std::fabs(leader.z - sample.p.z) > .85f || !view.hides(sample.p))
            return false;
        if (last_spot_ms && now - last_spot_ms < 3000 && dist(last_spot, sample.p) < 1.65f) return false;
        out = sample.p;
        return true;
    }

    void placed(unsigned index, P p, uint64_t now) {
        watch[index - 1].last = now;
        watch[index - 1].reason = 0;
        last_spot = p;
        last_spot_ms = now;
    }
};
} // namespace kja_comp13n
// Companions handed back to K2 native follow while stalled in view; JA waits before re-granting.
namespace kja_follow61 {
struct Hold {
    uint32_t id = 0;
    uint64_t since = 0, log = 0;
    float from = 0.f;
};
inline Hold hold[3]{};
inline Hold* find(uint32_t id) {
    if (!id) return nullptr;
    for (auto& h : hold)
        if (h.id == id) return &h;
    return nullptr;
}
inline void put(uint32_t id, uint64_t now, float gap) {
    Hold* h = find(id);
    if (!h)
        for (auto& x : hold)
            if (!x.id) {
                h = &x;
                break;
            }
    if (!h) {
        h = &hold[0];
        for (auto& x : hold)
            if (x.since < h->since) h = &x;
    }
    h->id = id;
    h->since = now;
    h->log = 0;
    h->from = gap;
}
} // namespace kja_follow61
