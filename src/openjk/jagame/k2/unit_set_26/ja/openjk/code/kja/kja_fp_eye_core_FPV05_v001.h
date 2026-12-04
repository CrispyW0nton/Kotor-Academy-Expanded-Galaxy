// GPL-2.0-only. FPV05 (c007 F4): first-person eye placement, pure math.
// No JA, K2 or Windows types, so the K2 offline tests include it unchanged.
//
// JA's first-person eye is cg.refdef.vieworg = origin + viewheight ON the body
// axis (cg_view.cpp). K2 draws the arm meshes around that axis, so the shoulder
// loops of LArm/RArm sit level with the eye and show as open rings once FPV02
// masks the torso. FPV05 moves the exported eye to the face: forward along the
// HORIZONTAL facing and slightly up. View pitch never moves the eye.
//
// The offset is added to the DESIRED camera point before CAM01's swept cube
// (kja_camera_CAM01_v001.h), so CAM01 clamps it against walls exactly like any
// other desired camera point. This header never clamps against geometry itself.
#pragma once
#include <cmath>
namespace kja_fpv05_eye {
enum Facing { view = 0, body = 1 };
// Plan F4: forward 8-12 cm (start 10), up 0-3 cm. 0 disables either axis.
constexpr float max_forward_cm = 12.f, max_up_cm = 3.f;
constexpr float default_forward_cm = 10.f, default_up_cm = 2.f;
struct Settings { float forward_cm = default_forward_cm, up_cm = default_up_cm; int facing = view; };
struct Offset { float x = 0, y = 0, z = 0; bool valid = false; };
inline float clamp_cm(float v, float hi) { return std::isfinite(v) ? (v < 0 ? 0 : (v > hi ? hi : v)) : 0; }
inline Settings sanitize(float forward_cm, float up_cm, int facing) {
    Settings s;
    s.forward_cm = clamp_cm(forward_cm, max_forward_cm);
    s.up_cm = clamp_cm(up_cm, max_up_cm);
    s.facing = facing == body ? body : view;
    return s;
}
// Metres (K2 units). Horizontal facing:
//  view (default): the horizontal projection of the rendered view axis. The
//    head, shoulders and arms turn with the view in JA first person, so the eye
//    stays in front of them; falls back to the view yaw when looking straight
//    up or down (projection shorter than 0.05).
//  body: the rendered legs yaw (ps.legsYaw -> out.body_yaw_k2). The legs lag
//    and swing, so this drifts the eye sideways while turning in place.
// JA and K2 share axes (k2 = ja / units_per_metre): yaw 0 faces +x.
inline Offset offset(const Settings& s, float fwd_x, float fwd_y, float view_yaw_rad, float body_yaw_rad) {
    Offset o{};
    float dx = 0, dy = 0;
    if (s.facing == body) {
        if (!std::isfinite(body_yaw_rad)) return o;
        dx = std::cos(body_yaw_rad); dy = std::sin(body_yaw_rad);
    } else {
        const float h = std::sqrt(fwd_x * fwd_x + fwd_y * fwd_y);
        if (std::isfinite(h) && h >= .05f) { dx = fwd_x / h; dy = fwd_y / h; }
        else if (std::isfinite(view_yaw_rad)) { dx = std::cos(view_yaw_rad); dy = std::sin(view_yaw_rad); }
        else return o;
    }
    const float f = clamp_cm(s.forward_cm, max_forward_cm) * .01f, u = clamp_cm(s.up_cm, max_up_cm) * .01f;
    o.x = dx * f; o.y = dy * f; o.z = u;
    o.valid = f > 0 || u > 0;
    return o;
}
// CAM01 subtracts a 2 mm skin when it shortens the sweep. Anything above 1 mm
// between the requested and exported point means the swept cube limited it.
inline float moved_m(float ax, float ay, float az, float bx, float by, float bz) {
    const float x = ax - bx, y = ay - by, z = az - bz;
    return std::sqrt(x * x + y * y + z * z);
}
inline bool limited(float moved, bool export_failed) { return export_failed || !std::isfinite(moved) || moved > .001f; }
// CAM01's cube (kja_camera_CAM01_v001.h): covers K2's 5 cm near-plane
// rectangle at the incoming FOV and is never smaller than JA's 4-unit box.
inline float cam01_radius(float fov_x_deg, float fov_y_deg, float units_per_metre) {
    if (!std::isfinite(units_per_metre) || units_per_metre <= 0) return 0;
    const float pi = 3.14159265358979323846f;
    const float tx = std::tan(fov_x_deg * pi / 360), ty = std::tan(fov_y_deg * pi / 360);
    const float a = 4.f / units_per_metre, b = .05f * std::sqrt(1 + tx * tx + ty * ty);
    return std::isfinite(b) && b > a ? b : a;
}
// CameraExportCAM01's FIRST-PERSON arithmetic, line for line (no boom damping
// in first person): sweep the cube from the body-axis eye to the desired point,
// keep a 2 mm skin when blocked, refuse a solid start or a solid endpoint.
// Used ONLY for frozen (paused) first-person frames, where CAM01 itself returns
// early; the live path keeps CAM01's own code. Trace has CameraTraceCAM01's
// contract: float trace(const float a[3], const float b[3], float radius, bool& solid).
template<class Trace>
inline bool clamp_cam01(const float eye[3], const float desired[3], float radius, Trace&& trace, float out[3]) {
    for (int i = 0; i < 3; ++i) if (!std::isfinite(eye[i]) || !std::isfinite(desired[i])) return false;
    if (!std::isfinite(radius) || radius <= 0) return false;
    bool solid = false; const float fraction = trace(eye, desired, radius, solid);
    if (solid || !std::isfinite(fraction)) return false;
    const float d[3] = {desired[0] - eye[0], desired[1] - eye[1], desired[2] - eye[2]};
    const float distance = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    float safe = distance * fraction - (fraction < 1 ? .002f : 0);
    if (!(safe > 0)) safe = 0;
    const float k = distance > 1e-6f ? safe / distance : 0;
    for (int i = 0; i < 3; ++i) out[i] = eye[i] + d[i] * k;
    bool end_solid = false; trace(out, out, radius, end_solid);
    return !end_solid;
}
}
