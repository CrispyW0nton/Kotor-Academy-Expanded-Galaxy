#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include "fp_pose_projection_FPMUZZLE02_v001.h"
#include "fp_authored_actions_FPACTION03_v002.h"
namespace kja_fp6 {
constexpr double pi = 3.14159265358979323846;
inline double cap(double x, double a) {
    return x < -a ? -a : (x > a ? a : x);
}
struct Spring {
    double x = 0, v = 0;
    void step(double target, double dt, double hz = 4) {
        const double w = 2 * pi * hz, y = x - target, j = v + w * y, e = std::exp(-w * dt);
        x = target + (y + j * dt) * e;
        v = (v - w * j * dt) * e;
    }
};
struct Parameters {
    double gain, cap_deg, draw, holster;
};
inline Parameters parameters(kja_fprun::Family f) {
    switch (f) {
        case kja_fprun::Family::single: return {.004, .75, .4, .25};
        case kja_fprun::Family::dual: return {.004, .7, .5, .35};
        case kja_fprun::Family::heavy: return {.007, 1.25, .8, .5};
        default: return {.005, .9, .5, .3};
    }
}
inline double handling_seconds(kja_fprun::Family f, kja_fpauthored::Action a, double authored) {
    auto p = parameters(f);
    return a == kja_fpauthored::Action::draw ? p.draw : (a == kja_fpauthored::Action::holster ? p.holster : authored);
}
inline double playback_rate(kja_fprun::Family f, kja_fpauthored::Action a, double authored) {
    const auto s = handling_seconds(f, a, authored);
    return std::isfinite(authored) && authored > 0 && s > 0 ? authored / s : 1;
}
struct Observation {
    uint32_t sample = 0;
    double seconds = 0, yaw_rad = 0, pitch_deg = 0;
    bool valid = false, grounded = false, running = false, moving = false;
};
struct Input {
    uint64_t owner = 0, frame = 0, asset = 0;
    double dt = 0;
    kja_fprun::Family family = kja_fprun::Family::rifle;
    kja_fpauthored::Action action = kja_fpauthored::Action::none;
    bool visible = false, paused = false, busy = false, quiet = false;
    Observation look{};
};
struct Delta {
    double x = 0, y = 0, z = 0, pitch = 0, yaw = 0;
}; // metres and degrees; no roll/camera shake
class Layers {
    uint64_t owner_ = 0, frame_ = 0, asset_ = 0;
    kja_fprun::Family family_{};
    Spring yaw_, pitch_, start_, breath_;
    double phase_ = 0, rate_yaw_ = 0, rate_pitch_ = 0, age_ = 1;
    Observation previous_{};
    bool have_ = false, running_ = false, grounded_ = false, movement_have_ = false;
    uint32_t movement_sample_ = 0;
    Delta out_{};

public:
    void reset() { *this = {}; }
    const Delta& output() const { return out_; }
    Delta step(const Input& i) {
        if (owner_ != i.owner || asset_ != i.asset || family_ != i.family) {
            reset();
            owner_ = i.owner;
            asset_ = i.asset;
            family_ = i.family;
        }
        if (!i.owner || !i.frame || !i.visible || i.busy) {
            reset();
            return {};
        }
        if (frame_ == i.frame) return out_;
        if (frame_ && i.frame < frame_) {
            reset();
            return {};
        }
        frame_ = i.frame;
        if (i.paused) {
            have_ = movement_have_ = grounded_ = false;
            rate_yaw_ = rate_pitch_ = 0;
            age_ = 1;
            return out_;
        }
        if (!std::isfinite(i.dt) || i.dt < 0 || i.dt > .1) {
            have_ = false;
            rate_yaw_ = rate_pitch_ = 0;
            return out_;
        }
        const double dt = i.dt;
        age_ += dt;
        const auto& o = i.look;
        bool obs =
            o.valid && o.sample && std::isfinite(o.seconds) && std::isfinite(o.yaw_rad) && std::isfinite(o.pitch_deg);
        if (obs && (!have_ || o.sample != previous_.sample)) {
            const double elapsed = o.seconds - previous_.seconds;
            const bool forward = !have_ || uint32_t(o.sample - previous_.sample) < 0x80000000u;
            if (have_ && forward && elapsed > 0 && elapsed <= .15) {
                const double y = std::remainder(o.yaw_rad - previous_.yaw_rad, 2 * pi) * 180 / pi;
                const double p = o.pitch_deg - previous_.pitch_deg;
                // A teleport/corrupt derivative is suppressed, never turned into max sway.
                if (std::fabs(y) <= 45 && std::fabs(p) <= 45 && std::fabs(y / elapsed) <= 1080 &&
                    std::fabs(p / elapsed) <= 1080) {
                    rate_yaw_ = y / elapsed;
                    rate_pitch_ = p / elapsed;
                    age_ = 0;
                } else {
                    rate_yaw_ = rate_pitch_ = 0;
                    age_ = 1;
                }
            } else {
                rate_yaw_ = rate_pitch_ = 0;
                age_ = 1;
            }
            previous_ = o;
            have_ = true;
        }
        if (!obs) {
            have_ = false;
            rate_yaw_ = rate_pitch_ = 0;
            age_ = 1;
        }
        const bool grounded = obs && o.grounded;
        const bool moving = grounded && (o.moving || o.running);
        const bool handling = i.action != kja_fpauthored::Action::idle && i.action != kja_fpauthored::Action::run;
        const double weight = handling ? .25 : (o.running ? .5 : 1.);
        const auto p = parameters(i.family);
        const double fresh = age_ <= .05 ? 1. : 0.;
        yaw_.step(cap(-rate_yaw_ * p.gain, p.cap_deg) * weight * fresh, dt);
        pitch_.step(cap(-rate_pitch_ * p.gain, p.cap_deg) * weight * fresh, dt);
        // A tiny grounded walk/run start/stop impulse, not a footstep oscillator. No landing: FP4 supplied no qualified
        // airborne impact speed.
        if (obs && (!movement_have_ || o.sample != movement_sample_)) {
            const bool forward = !movement_have_ || uint32_t(o.sample - movement_sample_) < 0x80000000u;
            if (movement_have_ && forward && grounded_ && grounded && !handling && moving != running_)
                start_.v += (moving ? -.0025 : .0025) * std::exp(1.) * 2 * pi * 4.5;
            movement_sample_ = o.sample;
            movement_have_ = forward;
            grounded_ = grounded;
            running_ = moving;
        }
        if (!obs) {
            movement_have_ = grounded_ = false;
        }
        if (!grounded || handling) {
            start_ = {};
        } else {
            start_.step(0, dt, 4.5);
            start_.x = cap(start_.x, .0035);
            if (std::fabs(start_.x) >= .0035 && start_.x * start_.v > 0) start_.v = 0;
        }
        const bool quiet = i.quiet && grounded && !moving && i.action == kja_fpauthored::Action::idle;
        // Linear fade: 80 ms out / 120 ms back. Time is bounded game delta only.
        breath_.x = quiet ? (breath_.x + dt / .12 > 1 ? 1 : breath_.x + dt / .12)
                          : (breath_.x - dt / .08 < 0 ? 0 : breath_.x - dt / .08);
        phase_ = std::fmod(phase_ + dt * 2 * pi * .25, 2 * pi);
        out_ = {0, .0008 * std::sin(phase_) * breath_.x, start_.x,
                cap(pitch_.x + .07 * std::sin(phase_ + .4) * breath_.x, p.cap_deg), cap(yaw_.x, p.cap_deg)};
        return out_;
    }
};
using V = kja_fpmuzzle::V;
struct Q {
    double w = 1, x = 0, y = 0, z = 0;
};
inline Q mul(Q a, Q b) {
    return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}
inline Q conjugate(Q q) {
    return {q.w, -q.x, -q.y, -q.z};
}
inline V rotate(Q q, V p) {
    auto a = mul(mul(q, {0, p.x, p.y, p.z}), conjugate(q));
    return {a.x, a.y, a.z};
}
struct CameraBytes {
    float a[7]{};
}; // eye XYZ, quaternion WXYZ; qualified existing camera convention
inline bool compose(const CameraBytes& base, const Delta& d, CameraBytes& out) {
    for (float a : base.a)
        if (!std::isfinite(a)) return false;
    for (double a : {d.x, d.y, d.z, d.pitch, d.yaw})
        if (!std::isfinite(a)) return false;
    Q c{base.a[3], base.a[4], base.a[5], base.a[6]};
    const double n = c.w * c.w + c.x * c.x + c.y * c.y + c.z * c.z;
    if (std::fabs(n - 1) > 1e-4 || std::fabs(d.x) > .01 || std::fabs(d.y) > .01 || std::fabs(d.z) > .01 ||
        std::fabs(d.pitch) > 1.25 || std::fabs(d.yaw) > 1.25)
        return false;
    const double p = d.pitch * pi / 360, y = d.yaw * pi / 360;
    Q delta = mul({std::cos(y), 0, std::sin(y), 0}, {std::cos(p), std::sin(p), 0, 0});
    Q inv = conjugate(delta), q = mul(c, inv);
    const double qn = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    q = {q.w / qn, q.x / qn, q.y / qn, q.z / qn};
    V shift = rotate(c, rotate(inv, {-d.x, -d.y, -d.z}));
    out = {{float(base.a[0] + shift.x), float(base.a[1] + shift.y), float(base.a[2] + shift.z), float(q.w), float(q.x),
            float(q.y), float(q.z)}};
    for (float a : out.a)
        if (!std::isfinite(a)) return false;
    return true;
}
// API only accesses a still-owned private camera. Never accumulate last frame's delta; compare/restore exact bytes
// before native evaluation or scene teardown.
class CameraLease {
    CameraBytes base_{}, written_{};
    bool active_ = false;

public:
    bool active() const { return active_; }
    template <class API> bool restore(API& api) {
        if (!active_) return true;
        if (!api.camera_exchange(written_, base_)) return false;
        active_ = false;
        return true;
    }
    template <class API> bool apply(API& api, const Delta& d) {
        if (active_ || !api.camera_bytes(base_) || !compose(base_, d, written_)) return false;
        if (!api.camera_exchange(base_, written_)) return false;
        active_ = true;
        return true;
    }
};
}
