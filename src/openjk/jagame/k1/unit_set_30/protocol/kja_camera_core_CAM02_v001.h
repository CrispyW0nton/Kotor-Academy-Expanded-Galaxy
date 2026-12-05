// CAM02 v001 (seventeenth round item 3, Claude 2026-10-07): pure third-person combat-camera maths. No engine calls, no
// ABI or protocol change. Used by ja/openjk/code/kja/kja_camera_CAM02_v001.h (JA cgame glue) and by
// k2/v004/tests_CAM02_v001.cpp (offline framing tests). Units: JA units (36 per metre) unless a name ends in _m.
//
// What it changes (only while [kja] cam02=1, JA owns the player, Action mode, third person, not a droid body):
//  1. A combat profile blended in by a smooth 0..1 factor: a shorter boom, a pivot just above the head instead of 0.61 m
//     above the eye, a small shoulder offset so the screen centre passes beside the head, and tighter damping.
//  2. A ceiling-aware pivot: the camera rises vert + range*sin(pitch) above the eye. Under a low ceiling JA's own boom
//     trace shortened the boom toward a pivot above the head (the v003 "camera hovers over the player's head" view);
//     CAM02 first lowers the pivot (down to vert_min) so the boom keeps its length. JA's traces and CAM01's final cube
//     still decide collision; CAM02 never moves a camera through anything.
//  3. Caps on CAM01's camera-only creature proxies (K2 sends 1 m x 3 m boxes for every creature, dead ones included).
// The exploration camera (combat factor 0) is the stock JA camera with the shipped cvars, unchanged.
#pragma once
#include <algorithm>
#include <cmath>

namespace kja_cam02 {
constexpr float kPi = 3.14159265358979323846f;
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline bool finite(float v) { return std::isfinite(v); }

struct Profile {
    float range_u, vert_u, side_u;  // boom length, pivot height above the eye, pivot shift to the view's right
    float cam_damp, target_damp;    // JA cg_thirdPersonCameraDamp / cg_thirdPersonTargetDamp semantics (0..1, per 50 ms)
};

struct Config {
    bool enabled = false;               // [kja] cam02
    Profile combat{92.16f, 7.92f, 11.16f, .45f, .70f};  // cam02_combat_range_cm=256 vert_cm=22 side_cm=31 cam_damp=450 target_damp=700 (cm x 0.36 = units)
    float vert_min_u = 2.16f;           // cam02_vert_min_cm=6: lowest pivot (above the eye) the ceiling rule may use in combat
    float explore_vert_min_u = 11.88f;    // cam02_explore_vert_min_cm=33: same for exploration (no shoulder offset there, so the
                                        // pivot stays ~0.25 m above the head top); only acts under a ceiling that would pop v003
    float max_cam_h_u = 99.f;           // cam02_max_cam_height_cm=275: combat camera at most 2.75 m above the feet (standing:
                                        // 39 u above the 1.667 m eye); blended in with the combat factor; 0 = no cap
    float min_range_u = 36.f;           // cam02_min_range_cm=100: CAM02 never shortens the boom below 1 m itself
    float margin_u = 2.16f;             // cam02_ceiling_margin_cm=6: extra clearance kept under a ceiling
    float blend_in_s = .35f;            // cam02_blend_in_ms
    float blend_out_s = 1.2f;           // cam02_blend_out_ms
    float hold_s = 1.5f;                // cam02_hold_ms: combat framing kept this long after the last combat signal
    float engage_m = 12.f;              // cam02_engage_m: a live hostile JA NPC this close counts as combat
    float proxy_r_m = .8f, proxy_h_m = 2.f;  // cam02_proxy_r_cm / _h_cm: caps on CAM01 creature proxies (0 = keep K2 bounds)
    float drop_tau_s = .05f, rise_tau_s = .30f;  // pivot smoothing: fast down (ceiling), slow back up (no pop)
    bool log = true;                    // cam02_log
};

// Sanitise a config read from the INI / cvars. Out-of-range values fall back to the defaults, never to something odd.
inline Config sanitize(Config c) {
    const Config d;
    auto pick = [](float v, float lo, float hi, float def) { return finite(v) && v >= lo && v <= hi ? v : def; };
    c.combat.range_u = pick(c.combat.range_u, 36.f, 216.f, d.combat.range_u);      // 1..6 m
    c.combat.vert_u = pick(c.combat.vert_u, -18.f, 36.f, d.combat.vert_u);         // -0.5..1 m
    c.combat.side_u = pick(c.combat.side_u, -36.f, 36.f, d.combat.side_u);         // -1..1 m
    c.combat.cam_damp = pick(c.combat.cam_damp, 0.f, 1.f, d.combat.cam_damp);
    c.combat.target_damp = pick(c.combat.target_damp, 0.f, 1.f, d.combat.target_damp);
    c.vert_min_u = pick(c.vert_min_u, -18.f, 36.f, d.vert_min_u);
    c.explore_vert_min_u = pick(c.explore_vert_min_u, -18.f, 72.f, d.explore_vert_min_u);
    c.max_cam_h_u = pick(c.max_cam_h_u, 0.f, 360.f, d.max_cam_h_u);
    c.min_range_u = pick(c.min_range_u, 0.f, 216.f, d.min_range_u);
    c.margin_u = pick(c.margin_u, 0.f, 36.f, d.margin_u);
    c.blend_in_s = pick(c.blend_in_s, 0.f, 5.f, d.blend_in_s);
    c.blend_out_s = pick(c.blend_out_s, 0.f, 10.f, d.blend_out_s);
    c.hold_s = pick(c.hold_s, 0.f, 30.f, d.hold_s);
    c.engage_m = pick(c.engage_m, 0.f, 60.f, d.engage_m);
    c.proxy_r_m = pick(c.proxy_r_m, 0.f, 5.f, d.proxy_r_m);
    c.proxy_h_m = pick(c.proxy_h_m, 0.f, 10.f, d.proxy_h_m);
    c.drop_tau_s = pick(c.drop_tau_s, 0.f, 2.f, d.drop_tau_s);
    c.rise_tau_s = pick(c.rise_tau_s, 0.f, 5.f, d.rise_tau_s);
    if (c.vert_min_u > c.combat.vert_u) c.vert_min_u = c.combat.vert_u;
    return c;
}

// Combat factor. Linear ramp in/out (time constants are full-ramp durations), output eased with smoothstep, so the
// camera glides between framings: no step in range, pivot or offset when a fight starts or ends.
struct Blend {
    float raw = 0.f, hold = 0.f;
    void reset() { raw = 0.f; hold = 0.f; }
    float step(bool engaged, float dt, const Config& c) {
        if (!finite(dt) || dt < 0.f) dt = 0.f;
        dt = std::min(dt, .25f);
        if (engaged) hold = c.hold_s; else hold = std::max(0.f, hold - dt);
        const bool on = engaged || hold > 0.f;
        const float span = on ? c.blend_in_s : c.blend_out_s;
        const float delta = span > 1e-4f ? dt / span : 1.f;
        raw = clampf(raw + (on ? delta : -delta), 0.f, 1.f);
        return value();
    }
    float value() const { return raw * raw * (3.f - 2.f * raw); }
};

// The profile for combat factor c. The exploration side comes from JA's live cvars (cg_thirdPersonRange, ...VertOffset,
// ...CameraDamp, ...TargetDamp); its side offset is 0. Damping only ever tightens.
inline Profile mix(const Profile& explore, const Profile& combat, float c) {
    c = clampf(finite(c) ? c : 0.f, 0.f, 1.f);
    Profile p;
    p.range_u = lerp(explore.range_u, combat.range_u, c);
    p.vert_u = lerp(explore.vert_u, combat.vert_u, c);
    p.side_u = lerp(explore.side_u, combat.side_u, c);
    p.cam_damp = lerp(explore.cam_damp, std::max(explore.cam_damp, combat.cam_damp), c);
    p.target_damp = lerp(explore.target_damp, std::max(explore.target_damp, combat.target_damp), c);
    return p;
}

// Ceiling-aware pivot height (units above the eye). headroom_u = how far the camera cube's centre can rise straight up
// from the eye before touching the ceiling (a cube trace; <= 0 or non-finite = unknown / open sky -> no change).
// The camera sits at pivot - range*forward, i.e. vert + range*sin(pitch) above the eye (pitch > 0 looks down).
// Lower the pivot just enough for the full boom to fit, never below min(vert, vert_min). Whatever still does not fit is
// left to JA's own boom trace, as before.
inline float pivot_vert(float vert_u, float range_u, float pitch_deg, float headroom_u, float margin_u, float vert_min_u) {
    if (!finite(vert_u)) return 0.f;
    if (!finite(headroom_u) || headroom_u <= 0.f || !finite(range_u) || !finite(pitch_deg)) return vert_u;
    const float s = std::max(0.f, std::sin(clampf(pitch_deg, -89.f, 89.f) * kPi / 180.f));
    const float room = headroom_u - margin_u - range_u * s;
    const float floor_v = std::min(vert_u, vert_min_u);
    return std::max(floor_v, std::min(vert_u, room));
}

// One frame's boom: pivot height and boom length (units). Two ceilings, whichever is lower:
//  - the measured one (headroom_u, a cube trace straight up from the eye; <= 0 = none), and
//  - the combat height cap (max_rise_u above the eye; <= 0 = none): "lower and slightly closer" when looking down.
// First the pivot drops (down to vert_min), then the boom shortens (never below min_range_u; JA's own boom trace and
// CAM01's final cube still guard the real geometry). Both are continuous in pitch, so mouse pitch never pops the camera
// (v003's low-ceiling boom jumped up to 1 m per 0.1 degree of pitch; tests T4).
struct Boom2 { float vert_u, range_u; bool pivot_dropped, boom_shortened; };
inline Boom2 solve(float vert_u, float range_u, float pitch_deg, float headroom_u, float max_rise_u, float margin_u,
                   float vert_min_u, float min_range_u) {
    Boom2 b{vert_u, range_u, false, false};
    if (!finite(vert_u) || !finite(range_u) || !finite(pitch_deg)) return b;
    float top = INFINITY;  // highest the camera cube centre may go, above the eye
    if (finite(headroom_u) && headroom_u > 0.f) top = headroom_u - margin_u;
    if (finite(max_rise_u) && max_rise_u > 0.f) top = std::min(top, max_rise_u);
    if (!finite(top)) return b;
    b.vert_u = pivot_vert(vert_u, range_u, pitch_deg, top + margin_u, margin_u, vert_min_u);
    b.pivot_dropped = b.vert_u < vert_u - 1e-4f;
    const float s = std::sin(clampf(pitch_deg, -89.f, 89.f) * kPi / 180.f);
    if (s > 1e-4f && b.vert_u + range_u * s > top) {
        const float fit = (top - b.vert_u) / s;
        b.range_u = clampf(fit, std::min(min_range_u, range_u), range_u);
        b.boom_shortened = b.range_u < range_u - 1e-4f;
    }
    return b;
}

// Asymmetric exponential smoothing of the pivot height: drops quickly (a ceiling is coming), comes back slowly.
struct Smooth {
    float v = 0.f; bool valid = false;
    void reset() { valid = false; v = 0.f; }
    float step(float target, float dt, float drop_tau, float rise_tau, bool discontinuity) {
        if (!finite(target)) return v;
        if (discontinuity || !valid || !finite(dt) || dt <= 0.f) { v = target; valid = true; return v; }
        const float tau = target < v ? drop_tau : rise_tau;
        v = tau > 1e-4f ? v + (target - v) * (1.f - std::exp(-std::min(dt, .25f) / tau)) : target;
        return v;
    }
};

// CAM01 creature proxies: cap the radius/height K2 publishes (1 m x 3 m for every creature) while CAM02 is on.
inline void proxy_caps(float& radius_m, float& height_m, const Config& c, bool active) {
    if (!active) return;
    if (c.proxy_r_m > 0.f && finite(radius_m)) radius_m = std::min(radius_m, c.proxy_r_m);
    if (c.proxy_h_m > 0.f && finite(height_m)) height_m = std::min(height_m, c.proxy_h_m);
}

// JA's damping law (cg_view.cpp): the fraction of the remaining distance kept after dt is (1-damp)^(dt/50 ms).
// The steady-state lag behind a target moving at constant speed v is v * tau, tau = -50 ms / ln(1-damp).
inline float lag_tau_s(float damp) {
    if (!finite(damp) || damp >= 1.f) return 0.f;
    if (damp <= 0.f) return INFINITY;
    return -.05f / std::log(1.f - damp);
}

// ----- Framing model (tests and grading). Metres; z up; the player stands at the origin facing +x; pitch > 0 = down. ---
struct V3 { float x, y, z; };
inline V3 add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 mul(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }

struct Room {
    float ceiling_m;   // ceiling height above the floor (<= 0 = open)
    float back_wall_m; // a wall this far behind the player (<= 0 = none)
};
struct Body {
    float eye_m = 60.f / 36.f;   // JA standing eye (origin + viewheight 36 u, feet 24 u below the origin)
    float head_top_m = 1.75f, pelvis_m = .95f, radius_m = .22f, head_r_m = .13f, head_c_m = 1.62f;
};
struct Lens { float hfov_deg = 80.f, aspect = 1.9f; };  // K2 keeps JA's horizontal FOV; 1920x1010 window ~ 1.9

struct Shot {
    V3 pivot, cam, fwd, up, right;
    float boom_m, cam_h_m, back_m, clip_fraction;
    bool valid;
};

// Steady-state JA camera (no damping lag): pivot = eye + up*vert + right*side (pivot clipped below the ceiling by the
// eye->pivot cube trace), camera = pivot - range*fwd clipped by the pivot->camera cube trace against ceiling, floor and
// a back wall, then JA's look direction (pivot - camera) = fwd. cube_m = JA's camera box half-size (4 u).
inline Shot shoot(const Body& b, const Room& room, float range_m, float vert_m, float side_m, float pitch_deg,
                  float cube_m = 4.f / 36.f) {
    Shot s{};
    const float p = clampf(pitch_deg, -89.f, 89.f) * kPi / 180.f;
    s.fwd = {std::cos(p), 0.f, -std::sin(p)};
    s.right = {0.f, -1.f, 0.f};  // Quake right of yaw 0
    s.up = {std::sin(p), 0.f, std::cos(p)};
    const V3 eye{0.f, 0.f, b.eye_m};
    V3 piv = add(add(eye, {0.f, 0.f, vert_m}), mul(s.right, side_m));
    if (room.ceiling_m > 0.f && piv.z + cube_m > room.ceiling_m) {  // eye -> pivot trace
        const float f = clampf((room.ceiling_m - cube_m - eye.z) / std::max(1e-6f, piv.z - eye.z), 0.f, 1.f);
        piv = add(eye, mul(sub(piv, eye), f));
    }
    s.pivot = piv;
    const V3 ideal = sub(piv, mul(s.fwd, range_m));
    float f = 1.f;
    const V3 d = sub(ideal, piv);
    if (room.ceiling_m > 0.f && ideal.z + cube_m > room.ceiling_m && d.z > 1e-6f)
        f = std::min(f, (room.ceiling_m - cube_m - piv.z) / d.z);
    if (ideal.z - cube_m < 0.f && d.z < -1e-6f) f = std::min(f, (cube_m - piv.z) / d.z);
    if (room.back_wall_m > 0.f && ideal.x - cube_m < -room.back_wall_m && d.x < -1e-6f)
        f = std::min(f, (-room.back_wall_m + cube_m - piv.x) / d.x);
    f = clampf(f, 0.f, 1.f);
    s.clip_fraction = f;
    s.cam = add(piv, mul(d, f));
    s.boom_m = len(sub(s.cam, piv));
    s.cam_h_m = s.cam.z;
    s.back_m = -s.cam.x;
    s.valid = finite(s.cam.x) && finite(s.cam.z);
    return s;
}

// Screen position of a world point: sx 0..1 left..right, sy 0..1 top..bottom; on=false behind the camera.
struct Px { float sx, sy; bool on; };
inline Px project(const Shot& s, const Lens& lens, V3 w) {
    const V3 v = sub(w, s.cam);
    const float depth = dot(v, s.fwd);
    if (depth <= 1e-4f) return {0.5f, 2.f, false};
    const float th = std::tan(lens.hfov_deg * kPi / 360.f), tv = th / lens.aspect;
    const float x = dot(v, s.right) / (depth * th), y = dot(v, s.up) / (depth * tv);
    return {.5f + .5f * x, .5f - .5f * y, true};
}

// Distance from a segment a-b to the player's body (vertical capsule up to head_c, plus a head sphere), minus radii.
inline float clearance_to_body(const Body& b, V3 a, V3 c) {
    float best = INFINITY;
    for (int i = 0; i <= 200; ++i) {
        const V3 q = add(a, mul(sub(c, a), i / 200.f));
        const float h = std::sqrt(q.x * q.x + q.y * q.y);
        if (q.z >= 0.f && q.z <= b.head_c_m - b.head_r_m) best = std::min(best, h - b.radius_m);
        const V3 hc{0.f, 0.f, b.head_c_m};
        best = std::min(best, len(sub(q, hc)) - b.head_r_m);
    }
    return best;
}

// Pitch at which the screen centre (the ray from the camera through the pivot) passes through a point `ahead_m` in front
// of the player at height `h_m` (the director centring a droid). Bisection over 0..60 degrees; NaN if not reachable.
template <class ShotFn>
inline float centring_pitch(ShotFn fn, float ahead_m, float h_m) {
    auto miss = [&](float p) {
        const Shot s = fn(p);
        const float t = (ahead_m - s.cam.x) / std::max(1e-6f, s.fwd.x);
        return (s.cam.z + s.fwd.z * t) - h_m;  // > 0: the centre ray passes above the point
    };
    float lo = -10.f, hi = 60.f;
    if (miss(lo) < 0.f || miss(hi) > 0.f) return NAN;
    for (int i = 0; i < 60; ++i) { const float m = .5f * (lo + hi); (miss(m) > 0.f ? lo : hi) = m; }
    return .5f * (lo + hi);
}
}  // namespace kja_cam02
