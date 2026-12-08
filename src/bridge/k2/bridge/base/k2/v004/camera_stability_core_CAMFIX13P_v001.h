// Normal orbit/follow is not a reseed. Legacy CAMSTAB13N policy: one final camera owner per K2 frame. 2.0-only.
//  No engine calls, no ABI, no allocation; the bridge glue (camera_stability_CAMSTAB13N_v001.inl) feeds it once per main render.
//  is smooth". 13m evidence: at the end of every console interaction the camera owner flipped JA <-> K2 every 1-2 frames for ~0.8 s
//  (K2's console camera <-> JA's camera, up to 180 deg apart), and every JA <-> K2 change was a hard cut (CAM03, which owns the exit
//  blend and the interaction keeper, never paired in 13m).
//  Rules:
//   - owner hysteresis: a source change must hold for leave_s (JA -> K2) / return_s (K2 -> JA) of consecutive frames; meanwhile the
//     current owner's pose for THIS frame is shown (K2's own pose sampled before any write, or JA's latest camera). A scripted K2 scene
//     (dialogue / cutscene) or an owner that cannot be shown switches at once.
//   - every owner switch is blended by inertialization: offset = last shown pose - new pose, decayed critically damped
//     (w = (1 + k t) e^-kt, no overshoot), applied on top of the live new pose, so mouse look is never delayed.
//   - JA-owned continuous frames: a camera jump relative to the player focus > snap_m that is NOT a pull-in, or a turn > snap_deg in one
//     frame (a re-seed, never mouse speed), is blended the same way over snap_blend_s; pull-ins pass at once (collision first), and an
//     active offset may never hold the camera further from the focus than the solved camera (+5 cm).
//   - K2-owned frames: a K2 cut (> 1 m or > 30 deg, e.g. a dialogue shot change) drops any offset: K2's own cuts stay cuts.
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
namespace kja_cs13n {
struct V {
    float x, y, z;
};
inline V add(V a, V b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V sub(V a, V b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V mul(V a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float len(V a) {
    return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
}
inline bool finite(V a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
struct Q {
    float w = 1, x = 0, y = 0, z = 0;
}; // K2 camera quaternion order (w, x, y, z)
inline Q qmul(Q a, Q b) {
    return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}
inline Q qconj(Q a) {
    return {a.w, -a.x, -a.y, -a.z};
}
inline Q qnorm(Q a) {
    const float n = std::sqrt(a.w * a.w + a.x * a.x + a.y * a.y + a.z * a.z);
    if (!(n > 1e-8f) || !std::isfinite(n)) return Q{};
    return {a.w / n, a.x / n, a.y / n, a.z / n};
}
inline bool finite(Q a) {
    return std::isfinite(a.w) && std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
inline float qangle_deg(Q a, Q b) { // smallest rotation between two orientations
    const float d = std::fabs(a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z);
    return 2.f * std::acos(std::min(1.f, d)) * 57.2957795f;
}
inline Q qpow_identity(Q d, float t) { // slerp(identity, d, t), shortest arc
    if (d.w < 0) d = {-d.w, -d.x, -d.y, -d.z};
    const float c = std::min(1.f, d.w);
    const float th = std::acos(c), s = std::sin(th);
    if (s < 1e-5f) return qnorm({1.f + (d.w - 1.f) * t, d.x * t, d.y * t, d.z * t});
    const float a = std::sin((1.f - t) * th) / s, b = std::sin(t * th) / s;
    return qnorm({a + b * d.w, b * d.x, b * d.y, b * d.z});
}
struct Pose {
    V p{};
    Q q{};
    float fov = 55.f;
};
inline bool finite(const Pose& p) {
    return finite(p.p) && finite(p.q) && std::isfinite(p.fov);
}
enum Src : uint8_t { None = 0, JA = 1, K2 = 2 };
inline const char* name(Src s) {
    return s == JA ? "ja" : s == K2 ? "k2" : "none";
}
struct Config {
    bool on = true;
    bool orbit_immediate = true; // 0 restores 13o.1 positional/rotation snap detection exactly
    float blend_s = .25f, return_s = .15f, leave_s = .05f, snap_m = .20f, snap_deg = 45.f, snap_blend_s = .18f;
};
// Critically damped decay of an offset; 5 % left at t = blend.
inline float decay(float t, float blend) {
    if (!(blend > 0.f)) return 0.f;
    if (t <= 0.f) return 1.f;
    const float x = 4.744f / blend * t;
    return x > 14.f ? 0.f : (1.f + x) * std::exp(-x);
}
struct Offset {
    bool on = false;
    V p{};
    Q q{};
    float fov = 0.f, t = 0.f, blend = .25f;
    // After start, target + offset == from (the pose shown last frame): no jump.
    void start(const Pose& from, const Pose& target, float b) {
        p = sub(from.p, target.p);
        q = qnorm(qmul(from.q, qconj(target.q)));
        fov = from.fov - target.fov;
        t = 0.f;
        blend = b;
        on = b > 0.f;
    }
    float weight() const { return on ? decay(t, blend) : 0.f; }
};
struct Input {
    bool valid = false;    // same module/camera/area/actor, continuous frame, JA third person, not loading
    Src src = None;        // who wrote this frame's camera (JA = a bridge writer, K2 = released, K2's own camera)
    bool scripted = false; // dialogue / cutscene / movie / stunt: K2 owns at once (still blended)
    bool k2_ok = false;
    Pose k2; // K2's own pose this frame, sampled before any write
    bool ja_ok = false;
    Pose ja; // JA's camera this frame (the written pose, or JA's latest camera when released)
    bool focus_ok = false;
    V focus{}; // player focus (JA feet + hook)
    float dt = 0.f;
};
struct Output {
    bool write = false; // commit `pose` (it differs from what the writers left)
    Pose pose;
    Src owner = None;
    const char* event = nullptr; // non-null: log line (owner switch / snap)
    bool held = false;
    float jump_m = 0.f, jump_deg = 0.f; // last shown -> new pose at the event
};
struct Stats {
    uint32_t orbit_frames = 0;
    uint32_t frames = 0, raw_switches = 0, owner_switches = 0, held = 0, blends = 0, snaps = 0, pullins = 0, clamps = 0,
             ray_cuts = 0, k2_cuts = 0;
    uint32_t raw_big = 0, out_big = 0; // per-frame jumps > 0.5 m or > 20 deg (raw = what the writers produced)
    float raw_max_m = 0, out_max_m = 0, raw_max_deg = 0, out_max_deg = 0;
};
struct State {
    Src owner = None, last_raw = None;
    float pend = 0.f;
    bool last_valid = false;
    Pose last_out{};
    bool cand_valid = false;
    Pose last_cand{};
    V last_focus{};
    bool last_focus_ok = false;
    Offset off;
    Stats st;
    void reset() {
        const Stats keep = st;
        *this = State{};
        st = keep;
    }
};
inline void jump_stats(Stats& s, const Pose& a, const Pose& b, bool raw) {
    const float m = len(sub(a.p, b.p)), d = qangle_deg(a.q, b.q);
    if (raw) {
        s.raw_max_m = std::max(s.raw_max_m, m);
        s.raw_max_deg = std::max(s.raw_max_deg, d);
        if (m > .5f || d > 20.f) ++s.raw_big;
    } else {
        s.out_max_m = std::max(s.out_max_m, m);
        s.out_max_deg = std::max(s.out_max_deg, d);
        if (m > .5f || d > 20.f) ++s.out_big;
    }
}
inline bool same(const Pose& a, const Pose& b) {
    return a.p.x == b.p.x && a.p.y == b.p.y && a.p.z == b.p.z && a.q.w == b.q.w && a.q.x == b.q.x && a.q.y == b.q.y &&
           a.q.z == b.q.z && a.fov == b.fov;
}
inline Output step(State& s, const Input& in, const Config& c) {
    Output o;
    const Pose cand = in.src == JA ? in.ja : in.k2; // what the writers left this frame
    if (!c.on || !in.valid || in.src == None || !finite(cand) || !(in.src == JA ? in.ja_ok : in.k2_ok)) {
        s.reset();
        o.owner = s.owner;
        return o;
    }
    const float dt = std::isfinite(in.dt) ? std::max(0.f, std::min(in.dt, .1f)) : 0.f;
    ++s.st.frames;
    if (s.last_raw != None && s.last_raw != in.src) ++s.st.raw_switches;
    s.last_raw = in.src;
    if (s.cand_valid) jump_stats(s.st, s.last_cand, cand, true);
    if (s.owner == None || !s.last_valid) { // first frame of a context: show the writers' pose unchanged
        s.owner = in.src;
        s.pend = 0.f;
        s.off.on = false;
        s.last_out = cand;
        s.last_valid = true;
        s.last_cand = cand;
        s.cand_valid = true;
        s.last_focus = in.focus;
        s.last_focus_ok = in.focus_ok;
        o.owner = s.owner;
        o.pose = cand;
        return o;
    }
    // owner hysteresis ----
    bool switched = false;
    const char* why = nullptr;
    if (in.src == s.owner)
        s.pend = 0.f;
    else {
        s.pend += dt;
        const bool can_hold = s.owner == K2 ? in.k2_ok : in.ja_ok;
        if (in.scripted && in.src == K2) {
            switched = true;
            why = "scripted";
        } else if (!can_hold) {
            switched = true;
            why = "owner_unavailable";
        } else if (s.pend >= (in.src == JA ? c.return_s : c.leave_s)) {
            switched = true;
            why = in.src == JA ? "ja_steady" : "k2_steady";
        }
    }
    Pose target;
    if (switched) {
        s.owner = in.src;
        s.pend = 0.f;
        target = cand;
        s.off.start(s.last_out, target, c.blend_s);
        ++s.st.owner_switches;
        ++s.st.blends;
        o.event = why;
        o.jump_m = len(sub(s.last_out.p, target.p));
        o.jump_deg = qangle_deg(s.last_out.q, target.q);
    } else if (in.src != s.owner) {
        target = s.owner == K2 ? in.k2 : in.ja;
        o.held = true;
        ++s.st.held;
    } else {
        target = cand;
        if (s.owner == JA && c.orbit_immediate) {
            // Context changes already reset in the glue. A continuous mouse turn, player motion or wall release must
            // never seed/restart an inertial offset. Owner transitions use one offset.
            ++s.st.orbit_frames;
        } else if (s.owner == JA && in.focus_ok && s.last_focus_ok && s.cand_valid) {
            const V rel = sub(cand.p, in.focus), relPrev = sub(s.last_cand.p, s.last_focus);
            const float jump = len(sub(rel, relPrev)), turn = qangle_deg(cand.q, s.last_cand.q);
            const bool pullin = len(rel) + .01f < len(sub(s.last_out.p, in.focus));
            if (turn > c.snap_deg || (jump > c.snap_m && !pullin)) {
                o.jump_m = len(sub(s.last_out.p, target.p));
                o.jump_deg = qangle_deg(s.last_out.q, target.q);
                s.off.start(s.last_out, target, c.snap_blend_s);
                ++s.st.snaps;
                o.event = turn > c.snap_deg ? "turn_snap" : "push_snap";
            } else if (jump > c.snap_m)
                ++s.st.pullins;
        } else if (s.owner == K2 && s.cand_valid && s.off.on) {
            if (len(sub(cand.p, s.last_cand.p)) > 1.f || qangle_deg(cand.q, s.last_cand.q) > 30.f) {
                s.off.on = false;
                ++s.st.k2_cuts;
                o.event = "k2_cut";
            }
        }
    }
    // compose ----
    Pose out = target;
    const float w = s.off.weight();
    if (w > .0005f) {
        out.p = add(target.p, mul(s.off.p, w));
        out.q = qnorm(qmul(qpow_identity(s.off.q, w), target.q));
        out.fov = target.fov + s.off.fov * w;
        // Collision first: a JA-owned offset never holds the camera further from the player than the solved camera.
        if (s.owner == JA && in.focus_ok) {
            const V r = sub(out.p, in.focus);
            const float lr = len(r), lt = len(sub(target.p, in.focus));
            if (lr > lt + .05f && lr > 1e-4f) {
                out.p = add(in.focus, mul(r, (lt + .05f) / lr));
                ++s.st.clamps;
            }
        }
        s.off.t += dt;
    } else
        s.off.on = false;
    jump_stats(s.st, s.last_out, out, false);
    s.last_out = out;
    s.last_cand = cand;
    s.cand_valid = true;
    s.last_focus = in.focus;
    s.last_focus_ok = in.focus_ok;
    o.owner = s.owner;
    o.pose = out;
    o.write = !same(out, cand);
    return o;
}
// The glue's world check failed for the composed position: show the solved position and drop the positional offset.
inline void drop_position(State& s, Output& o, const Pose& solved) {
    s.off.p = {0, 0, 0};
    o.pose.p = solved.p;
    s.last_out.p = solved.p;
    ++s.st.ray_cuts;
}
} // namespace kja_cs13n
