#pragma once
#include "fp_handling_FP9_v001.h"
namespace kja_fp10 {
using Family = kja_fprun::Family;
struct Config {
    bool idle = true, flourish = true, automatic = true, body_flourish = true;
    double timeout = 12;
    double seconds[4] = {.75, .65, .80, .95};
};
inline Config config;
// FP1 still verifies every live body/rest/cache handle. A confirmed current native full-body flourish is itself the
// pose owner while JA prepare is idle.
inline bool body_pose_ready(bool prepared, bool body_family, bool current_native_flourish, bool lease_owned) {
    return prepared || (config.body_flourish && body_family && current_native_flourish && lease_owned);
}
struct Input {
    uint64_t owner = 0, frame = 0, request = 0;
    double dt = 0;
    Family family = Family::rifle;
    bool visible = false, drawn = false, paused = false, busy = false, stationary = false, quiet = false, fired = false,
         ready = false;
};
// Short contact-group check curves: metres/degrees, normalized time. Native aim, gameplay fire authority and sockets
// are untouched. Five C2 key poses per family.
inline kja_fp9::Pose curve(Family family, double t) {
    using P = kja_fp9::Pose;
    static const P keys[4][5] = {
        {{}, {.008, .010, .008, -3, 7}, {.022, .018, .012, -7, 11}, {-.006, .004, .003, 2, -3}, {}},
        {{}, {.012, .012, .005, -4, 10}, {.030, .022, .010, -8, 16}, {-.006, .006, .003, 2, -4}, {}},
        {{}, {-.010, .010, .006, -3, -7}, {.012, .018, .012, -6, 10}, {-.004, .004, .003, 1, -3}, {}},
        {{}, {.004, .006, .008, -2, 4}, {.012, .010, .015, -4, 7}, {-.003, .003, .004, 1, -2}, {}}};
    if (unsigned(family) > 3 || !std::isfinite(t) || t <= 0 || t >= 1) return {};
    const double times[5] = {0, .20, .48, .76, 1};
    unsigned k = 0;
    while (k < 3 && t > times[k + 1]) ++k;
    double u = (t - times[k]) / (times[k + 1] - times[k]);
    u = u * u * u * (u * (u * 6 - 15) + 10);
    const auto& a = keys[unsigned(family)][k];
    const auto& b = keys[unsigned(family)][k + 1];
    return {a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z + (b.z - a.z) * u, a.pitch + (b.pitch - a.pitch) * u,
            a.roll + (b.roll - a.roll) * u};
}
class Flourish {
    uint64_t owner_ = 0, frame_ = 0, request_ = 0;
    Family family_ = Family::rifle;
    double elapsed_ = 0, quiet_ = 0;
    bool active_ = false;
    kja_fp9::Pose out_{};

public:
    void reset() { *this = {}; }
    bool active() const { return active_; }
    double cursor() const { return elapsed_; }
    double quiet() const { return quiet_; }
    kja_fp9::Pose step(const Input& i) {
        if (!i.owner || !i.frame || unsigned(i.family) > 3 || !std::isfinite(i.dt) || i.dt < 0 || i.dt > .1)
            return out_;
        if (owner_ != i.owner || family_ != i.family) {
            reset();
            owner_ = i.owner;
            family_ = i.family;
            request_ = i.request;
        }
        if (frame_ == i.frame) return out_;
        if (frame_ && i.frame < frame_) {
            reset();
            return {};
        }
        frame_ = i.frame;
        const bool request = i.request > request_;
        request_ = i.request;
        if (!config.flourish || !i.visible || !i.drawn || i.busy || i.fired || !i.ready) {
            active_ = false;
            elapsed_ = quiet_ = 0;
            out_ = {};
            return out_;
        }
        // Drain requests but retain exact displayed pose on pause/zero delta.
        if (i.paused || i.dt == 0) return out_;
        if (!i.stationary) {
            active_ = false;
            elapsed_ = quiet_ = 0;
            out_ = {};
            return out_;
        }
        if (!i.quiet)
            quiet_ = 0;
        else if (!active_)
            quiet_ += i.dt;
        if (!active_ && (request || (config.automatic && i.quiet && quiet_ >= config.timeout))) {
            active_ = true;
            elapsed_ = 0;
            quiet_ = 0;
        }
        if (!active_) {
            out_ = {};
            return out_;
        }
        const double duration = config.seconds[unsigned(family_)];
        if (!std::isfinite(duration) || duration <= 0) {
            reset();
            return {};
        }
        out_ = curve(family_, elapsed_ / duration);
        elapsed_ += i.dt;
        if (elapsed_ > duration + i.dt) {
            active_ = false;
            elapsed_ = quiet_ = 0;
            out_ = {};
        }
        return out_;
    }
};
inline kja_fp9::Pose add(kja_fp9::Pose p, const kja_fp9::Pose& q) {
    p.x += q.x;
    p.y += q.y;
    p.z += q.z;
    p.pitch += q.pitch;
    p.roll += q.roll;
    return p;
}
}
