// GPL-2.0-only. SABERFP03 v001 (Claude 2026-11-12): saber first-person eye on the neck, pure math.
// No JA, K2 or Windows types, so the offline test includes it unchanged.
//
// Director, Nov 12: "I wanted full body in saber first person, I just didn't want to actually see the headless part of
// the body, it should be like the camera is sitting where the head is without making the camera look weird and we
// should have good POV to realistically fight in first person".
//
// Why the 13g eye shows the collar opening: FPV05/FP19B put the eye on JA's body axis at JA's view height, pushed 12 cm
// forward, and it never moves with the body. Looking down bends the drawn spine forward by half the view pitch (JA's
// own spine split), and a lunge or a low stance moves the chest further, so the collar opening travels out under a
// camera that stays behind and above it. On the shorter K2 bodies that eye also floats about 10 cm above the real eyes
// (measured, SABERFP02 REST_SURVEY_v002: neck 1.45 m, eyes 1.59 m, old camera 1.70 m on a female body).
//
// What this does: the eye rides on the animated base of the neck (JA's cervical joint; the K2 head hook is rigid on the
// same upper-chest bone) and swings about it with the view pitch:
//     forward(t) = f*cos(t) + h*sin(t)      up(t) = h*cos(t) - f*sin(t)      t = view pitch DOWN, 0..max_deg
// f = the FPV05 forward offset, h = neck_cm. Looking down carries the eye forward and down over the chest, so the
// collar opening stays behind and above the view. Looking up never moves it. Only the POSITION of the neck is
// followed, lightly smoothed; no bone rotation enters, so head shakes, rolls and attack twists cannot steer the view.
//
// follow = 0 keeps the pivot on the body axis h below JA's own eye: at level pitch that is exactly the FPV05 eye
// (same forward, same up), and only the pitch swing is added. follow = 1 puts the pivot on the animated neck.
// neck_cm = 0 switches all of this off (the caller then keeps the FPV05 offset unchanged).
//
// Like FPV05 this only produces an offset for the DESIRED camera point. CAM01's swept cube still clamps it against
// the world, and the frozen (paused) path clamps it with CAM01's own arithmetic. JA's view, aim and traces are not
// touched. Known limit, stated openly: the pivot is JA's joint, not the K2 hook itself; the two differ by the bodies'
// proportions. neck_up_cm trims that, and the bridge logs the measured eye-to-hook offset (SABERFP03 eye_vs_hook).
#pragma once
#include <cmath>
namespace kja_saberfp03_eye {
constexpr float pi = 3.14159265358979323846f;
constexpr float max_neck_cm = 25.f, max_trim_cm = 15.f, max_reach_m = 1.f, min_up_m = .10f, max_up_m = 2.6f;
constexpr float ease_ms = 150.f;        // fade between the animated and the body-axis pivot when the neck comes or goes
struct Settings {
    float neck_cm = 0;      // h, eye above the neck pivot. 0 = off
    float neck_up_cm = 0;   // vertical trim of the pivot against JA's cervical joint, -15..15
    float follow = 1;       // 0..1
    float max_deg = 80;     // largest pitch that swings the eye, 0..89
    float half_ms = 50;     // position half-life, 0..250 (0 = no smoothing)
    float lag_cm = 2;       // the smoothed neck is never further than this from the real one, 0..5
};
inline float clampf(float v, float lo, float hi, float fallback) { return std::isfinite(v) ? (v < lo ? lo : (v > hi ? hi : v)) : fallback; }
inline Settings sanitize(Settings s) {
    s.neck_cm = clampf(s.neck_cm, 0, max_neck_cm, 0);
    s.neck_up_cm = clampf(s.neck_up_cm, -max_trim_cm, max_trim_cm, 0);
    s.follow = clampf(s.follow, 0, 1, 1);
    s.max_deg = clampf(s.max_deg, 0, 89, 80);
    s.half_ms = clampf(s.half_ms, 0, 250, 50);
    s.lag_cm = clampf(s.lag_cm, 0, 5, 2);
    return s;
}
// Actor-local metres: fwd along the legs yaw, left, up above the feet (the frame of the published pose bones).
struct Neck { bool valid = false; float fwd = 0, left = 0, up = 0; };
struct State { bool have = false; float fwd = 0, left = 0, up = 0, weight = 0; int time_ms = 0; void reset() { *this = State{}; } };
struct Input {
    Neck neck;                        // last published cervical joint (invalid = body-axis pivot)
    float eye_up_m = 0;               // JA's own eye above the feet, metres
    float body_yaw = 0;               // radians; the frame of neck. Yaw 0 faces +x, as in FPV05
    float dir_x = 1, dir_y = 0;       // unit horizontal view facing (FPV05's own choice)
    float pitch_down_deg = 0;         // JA convention: positive looks down
    float forward_m = 0, up_m = 0;    // FPV05 forward / up offsets, metres, already clamped
    int time_ms = 0;                  // game clock
    bool hold = false;                // paused frame: JA publishes no bones then, so keep the pivot exactly where it was
};
struct Offset { float x = 0, y = 0, z = 0; bool valid = false; float weight = 0, swing_deg = 0, pivot_fwd = 0, pivot_left = 0, pivot_up = 0; };
// FPV05's horizontal facing, same thresholds (kja_fp_eye_core_FPV05_v001.h offset()).
inline bool facing(bool body, float fwd_x, float fwd_y, float view_yaw, float body_yaw, float& dx, float& dy) {
    if (body) { if (!std::isfinite(body_yaw)) return false; dx = std::cos(body_yaw); dy = std::sin(body_yaw); return true; }
    const float h = std::sqrt(fwd_x * fwd_x + fwd_y * fwd_y);
    if (std::isfinite(h) && h >= .05f) { dx = fwd_x / h; dy = fwd_y / h; return true; }
    if (std::isfinite(view_yaw)) { dx = std::cos(view_yaw); dy = std::sin(view_yaw); return true; }
    return false;
}
inline float smoothstep(float w) { w = w < 0 ? 0 : (w > 1 ? 1 : w); return w * w * (3 - 2 * w); }
// Offset from JA's body-axis eye (the point FPV05 offsets and CAM01 sweeps from), K2 metres, world axes.
inline Offset offset(const Settings& raw, State& st, const Input& in) {
    Offset o{};
    const Settings s = sanitize(raw);
    if (!(s.neck_cm > 0)) { st.reset(); return o; }
    if (!std::isfinite(in.eye_up_m) || !std::isfinite(in.body_yaw) || !std::isfinite(in.dir_x) || !std::isfinite(in.dir_y)
        || !std::isfinite(in.forward_m) || !std::isfinite(in.up_m)) { st.reset(); return o; }
    const float h = s.neck_cm * .01f;
    const float sz = in.eye_up_m - h;                       // body-axis pivot: on the axis, h below JA's eye
    float ax = 0, ay = 0, az = sz;
    const bool live = in.neck.valid && std::isfinite(in.neck.fwd) && std::isfinite(in.neck.left) && std::isfinite(in.neck.up);
    if (live) {
        ax = in.neck.fwd; ay = in.neck.left; az = in.neck.up + s.neck_up_cm * .01f;
        const float r = std::sqrt(ax * ax + ay * ay);
        if (r > max_reach_m) { ax *= max_reach_m / r; ay *= max_reach_m / r; }
        az = az < min_up_m ? min_up_m : (az > max_up_m ? max_up_m : az);
    }
    const int dt = st.have ? in.time_ms - st.time_ms : 0;
    const bool held = in.hold && st.have;                   // a pause never pops or drifts the eye
    if (held) {
    } else if (!st.have || dt < 0 || dt > 250) {            // first frame, clock reset or a long hitch: no easing
        st.fwd = ax; st.left = ay; st.up = az; st.weight = live ? 1.f : 0.f;
    } else {
        if (live) {
            if (st.weight <= 0) { st.fwd = ax; st.left = ay; st.up = az; } // the neck returns: start from where it is now
            else if (dt > 0) {
                const float alpha = s.half_ms > 0 ? 1.f - std::exp(-.6931471805599453f * float(dt) / s.half_ms) : 1.f;
                st.fwd += (ax - st.fwd) * alpha; st.left += (ay - st.left) * alpha; st.up += (az - st.up) * alpha;
                // Bound the lag. This limits the position error, not the speed.
                const float ex = st.fwd - ax, ey = st.left - ay, ez = st.up - az, d = std::sqrt(ex * ex + ey * ey + ez * ez), lim = s.lag_cm * .01f;
                if (d > lim) { const float k = d > 1e-9f ? lim / d : 0; st.fwd = ax + ex * k; st.left = ay + ey * k; st.up = az + ez * k; }
            }
        }
        const float step = float(dt) / ease_ms;             // not live: the last smoothed neck stays and fades out
        st.weight = live ? (st.weight + step > 1 ? 1 : st.weight + step) : (st.weight - step < 0 ? 0 : st.weight - step);
    }
    if (!held) { st.have = true; st.time_ms = in.time_ms; }
    const float w = s.follow * smoothstep(st.weight);
    const float px = st.fwd * w, py = st.left * w, pz = sz + (st.up - sz) * w;
    float t = std::isfinite(in.pitch_down_deg) ? in.pitch_down_deg : 0;
    t = t < 0 ? 0 : (t > s.max_deg ? s.max_deg : t);        // looking up never moves the eye
    const float a = t * pi / 180.f, c = std::cos(a), sn = std::sin(a);
    const float reach = in.forward_m * c + h * sn, rise = h * c - in.forward_m * sn;
    const float cy = std::cos(in.body_yaw), sy = std::sin(in.body_yaw);
    o.x = cy * px - sy * py + in.dir_x * reach;             // actor-local (fwd, left) -> world, then the swing along the view facing
    o.y = sy * px + cy * py + in.dir_y * reach;
    o.z = pz + rise + in.up_m - in.eye_up_m;
    o.valid = std::isfinite(o.x) && std::isfinite(o.y) && std::isfinite(o.z);
    o.weight = w; o.swing_deg = t; o.pivot_fwd = px; o.pivot_left = py; o.pivot_up = pz;
    if (!o.valid) { st.reset(); o = Offset{}; }
    return o;
}
}
