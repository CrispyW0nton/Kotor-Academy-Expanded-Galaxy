#pragma once
// CPU-only presentation math, shared verbatim by the bridge and offline replay. No native object, gameplay clock, GL
// state or damage authority lives here.
#include "pose_core_v004.h"
namespace kja_sabervfx06 {
using V = kja_pose::V;
using T = kja_pose::T;
constexpr double tau = 6.2831853071795864769;
inline double sat(double x) {
    return std::clamp(x, 0., 1.);
}
inline double smooth(double x) {
    x = sat(x);
    return x * x * (3 - 2 * x);
}
inline double smooth_integral(double x) {
    x = sat(x);
    return x * x * x - .5 * x * x * x * x;
}
struct Settings {
    double lag_ms = 34, extrap_ms = 25, launch_ms = 120, catch_ms = 160, shutter = 1;
};
struct Sample {
    double ms = 0;
    T pose{};
    V velocity{};
}; // velocity in metres / millisecond
struct Read {
    T pose{};
    bool extrapolated = false, capped = false;
};
struct Samples {
    Sample values[64]{};
    unsigned head = 0, count = 0, accepted = 0;
    double min_dt = 1e9, max_dt = 0, sum_dt = 0;
    const Sample& at(unsigned i) const { return values[(head + 64 - count + i) % 64]; }
    const Sample& last() const { return at(count - 1); }
    // 0: duplicate / sub-4-ms pass; 1: new source sample; -1: discontinuity.
    int push(double ms, const T& pose) {
        if (!std::isfinite(ms) || !kja_pose::finite(pose.p)) return -1;
        Sample s{};
        s.ms = ms;
        s.pose = pose;
        if (count) {
            const auto& p = last();
            const double dt = ms - p.ms;
            if (dt < 0) return -1;
            if (dt < 4) return 0;
            const V delta = pose.p - p.pose.p;
            if (dt > 250 || kja_pose::length(delta) > 2) return -1;
            s.velocity = delta * (1 / dt);
            const double speed = kja_pose::length(s.velocity);
            if (speed > .02) s.velocity = s.velocity * (.02 / speed);
            min_dt = std::min(min_dt, dt);
            max_dt = std::max(max_dt, dt);
            sum_dt += dt;
        }
        values[head] = s;
        head = (head + 1) % 64;
        if (count < 64) ++count;
        ++accepted;
        return 1;
    }
    Read read(double ms, double extrap_ms) const {
        Read r{};
        if (!count) return r;
        if (ms <= at(0).ms) {
            r.pose = at(0).pose;
            return r;
        }
        for (unsigned i = 1; i < count; ++i) {
            const auto& a = at(i - 1);
            const auto& b = at(i);
            if (ms > b.ms) continue;
            const double dt = b.ms - a.ms, t = sat((ms - a.ms) / dt), t2 = t * t, t3 = t2 * t;
            // Fixed endpoint tangents: neighbouring intervals share the same derivative, rather than resetting a lerp
            // at each arrival.
            r.pose = kja_pose::blend_rotation(a.pose, b.pose, smooth(t));
            r.pose.p = a.pose.p * (2 * t3 - 3 * t2 + 1) + a.velocity * ((t3 - 2 * t2 + t) * dt) +
                       b.pose.p * (-2 * t3 + 3 * t2) + b.velocity * ((t3 - t2) * dt);
            return r;
        }
        const auto& p = last();
        const double age = std::max(0., ms - p.ms), dt = std::min(age, extrap_ms);
        r.pose = p.pose;
        r.pose.p = r.pose.p + p.velocity * dt;
        r.extrapolated = age > 0;
        r.capped = age > extrap_ms;
        return r;
    }
};
struct Pose {
    T world{};
    double phase = 0, progress = 0, catch_weight = 0;
    bool extrapolated = false, capped = false;
};
struct Flight {
    T launch{}, aligned{};
    V target{}, normal{0, 1, 0};
    double duration = 1940, spin_ms = 180;
    V base[2]{}, tip[2]{};
    unsigned blades = 0;
    Samples samples{};
    void begin(const T& hand, V destination, V local_axis, double total, double period) {
        *this = {};
        launch = aligned = hand;
        target = destination;
        duration = total;
        spin_ms = period;
        const V path = target - launch.p;
        V n = kja_pose::cross(path, {0, 0, 1});
        normal = kja_pose::length(n) > .01 ? kja_pose::unit(n) : V{0, 1, 0};
        const V axis = kja_pose::unit(kja_pose::rotate(hand, local_axis));
        V projected = axis - normal * kja_pose::dot(axis, normal);
        if (kja_pose::length(projected) < .001)
            projected = kja_pose::length(path) > .001 ? kja_pose::unit(path) : V{1, 0, 0};
        T align = kja_pose::aim(axis, kja_pose::unit(projected));
        align.p = {};
        aligned = kja_pose::mul(align, hand);
        aligned.p = hand.p;
        samples.push(0, hand);
    }
    double launch_time(const Settings& s) const { return std::min(s.launch_ms, duration * .24); }
    double catch_time(const Settings& s) const { return std::min(s.catch_ms, duration * .24); }
    double phase(double age, const Settings& s) const {
        const double a = launch_time(s), b = catch_time(s), t = std::clamp(age, 0., duration);
        const double effective = duration - (a + b) * .5;
        // Smooth acceleration/deceleration; an integral number of turns meets the measured held orientation at catch.
        // Never a per-frame increment.
        const double turns = std::max(1., std::round(effective / spin_ms));
        double integral = 0;
        if (t < a)
            integral = a * smooth_integral(t / a);
        else if (t <= duration - b)
            integral = t - a * .5;
        else {
            const double x = (t - duration + b) / b;
            integral = duration - b - a * .5 + b * (x - smooth_integral(x));
        }
        return tau * turns * integral / effective;
    }
    Pose solve(double age, const Settings& s) const {
        const double t = std::clamp(age, 0., duration), catch_start = duration - catch_time(s);
        Pose out{};
        out.catch_weight = smooth((t - catch_start) / catch_time(s));
        // Remove presentation lag smoothly during handoff, reaching the exact latest native hand transform at the
        // terminal timestamp.
        const auto hand = samples.read(t - s.lag_ms * (1 - out.catch_weight), s.extrap_ms);
        out.extrapolated = hand.extrapolated;
        out.capped = hand.capped;
        const double wave = std::sin(kja_pose::pi * t / duration);
        out.progress = wave * wave;
        const double home = t > duration * .5 ? 1 - out.progress : 0;
        const V center = launch.p + (target - launch.p) * out.progress + (hand.pose.p - launch.p) * home;
        T reference = kja_pose::blend_rotation(launch, aligned, smooth(t / launch_time(s)));
        if (t >= catch_start) reference = kja_pose::blend_rotation(aligned, hand.pose, out.catch_weight);
        out.phase = phase(t, s);
        T spin = kja_pose::axis_angle(normal, out.phase);
        out.world = kja_pose::mul(spin, reference);
        out.world.p = center;
        return out;
    }
    V root(const Pose& p, unsigned b) const { return p.world.p + kja_pose::rotate(p.world, base[b]); }
    V end(const Pose& p, unsigned b) const { return p.world.p + kja_pose::rotate(p.world, tip[b]); }
    V tangent(double age, const Settings& s) const {
        return solve(std::min(duration, age + .5), s).world.p - solve(std::max(0., age - .5), s).world.p;
    }
    double cue_weight(double age, const Settings& s) const {
        return smooth(age / launch_time(s)) * (1 - smooth((age - duration + catch_time(s)) / catch_time(s)));
    }
};
static_assert(sizeof(Flight) < 16384, "fixed per-flight CPU state");
}
