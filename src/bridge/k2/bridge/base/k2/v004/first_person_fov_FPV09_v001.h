#pragma once
// FPV09 v001 (Claude 2026-10-09, FPWEAP01 v002 quick wins QW1/QW2): first-person Hor+ field of view per weapon family,
// the first-person near plane and the torso-visible rule for saber/unarmed hands. Header only: no native addresses, no GL.
// The bridge glue is in camera_native_FPV01_v003.h (projection request, near plane) and first_person_native_FPV05_v001.inl
// (torso mask skip through KJA_FPV09_TORSO_VISIBLE). Every key's rollback value restores the v015 behaviour exactly:
//   [kja] first_person_vfov=0        -> the first_person_hfov angle as before (no Hor+)
//   [kja] first_person_vfov_saber=0  -> sabers use first_person_vfov
//   [kja] first_person_hfov_max=105  -> the reviewed v015 clamp of kja_fpv03::projection / kja_fpv05::hfov_setting
//   [kja] first_person_fov_blend_ms  -> 0 snaps (only used when first_person_vfov > 0)
//   [kja] first_person_near_cm=5     -> the v015 0.05 m near plane
//   [kja] first_person_torso_visible=0 -> the torso stays masked in every FP arms pass
// Repair v002 (Claude 2026-10-09, verifier issues): near clamp 2..5 (was 2..10: above 5 cm the near-plane corners could
// leave CAM01's swept cube, because kja_fpv03::projection's cap assumed 0.05; the cap now also takes the near plane);
// near_baseline() keeps K2's own near plane when a first-person write was never released before the next camera owner
// (CAM03 write_pose / camera_begin_CAM01); first_person_torso_visible=2 also covers weapons FPWEAP02 does not present.
#include <cstdint>
#include <cmath>
#include <algorithm>
#include "../../protocol/kja_equipment_v001.h"
namespace kja_fpv09 {
constexpr float rad = 0.017453292519943295f;
struct Config {
    int vfov = 0;          // [kja] first_person_vfov: vertical degrees for blasters/melee/unarmed; 0 = off. Clamp 60..80.
    int vfov_saber = 0;    // [kja] first_person_vfov_saber: right or left hand SABER/STAFF/SHORT; 0 = vfov. Clamp 60..80.
    int hfov_max = 105;    // [kja] first_person_hfov_max: clamp 105..120.
    int blend_ms = 250;    // [kja] first_person_fov_blend_ms: 0..2000.
    int near_cm = 5;       // [kja] first_person_near_cm: clamp 2..5 (repair v002; was 2..10).
    int torso_visible = 0; // [kja] first_person_torso_visible: 0 off, 1 saber/staff/short/empty hands, 2 any hands (repair v002)
};
inline Config config;
inline int clamp_vfov(int v) { return v <= 0 ? 0 : std::clamp(v, 60, 80); }
inline int clamp_hfov_max(int v) { return std::clamp(v, 105, 120); }
inline int clamp_blend(int v) { return std::clamp(v, 0, 2000); }
inline int clamp_near(int v) { return std::clamp(v, 2, 5); }
inline int clamp_torso(int v) { return std::clamp(v, 0, 2); }
inline float near_m(int cm) { return float(clamp_near(cm)) / 100.f; } // correctly rounded: near_m(5) == .05f exactly (v015)
// camera_restore_CAM01's near-plane guard: restore K2's near only while the camera still holds the value WE wrote (v015
// compared against the literal .05f, so a first_person_near_cm other than 5 would never have been restored).
inline bool near_restore(float current, float written) { return written > 0 && current == written; }
// Repair v002 (verifier: "near restore guaranteed" was overstated): K2's own near plane for a camera writer that captures
// it. If the previous owner's first-person write is still in the camera (same camera, value == the one written, no restore
// in between), the value captured before that write is K2's; otherwise the camera's current value is. KjaFrameBody calls
// release_camera() every frame (bridge_v004.cpp, before native updates), so the fallback branch is defensive.
inline float near_baseline(float current, float written, float saved, bool same_camera) {
    return same_camera && written > 0 && current == written && std::isfinite(saved) && saved > 0 ? saved : current;
}
// Hor+: the horizontal angle that gives vertical v at this aspect (2 atan(tan(v/2) aspect)).
inline float hor_plus(float v_deg, float aspect) {
    if (!std::isfinite(v_deg) || !std::isfinite(aspect) || v_deg <= 0 || v_deg >= 170 || aspect <= 0) return 0.f;
    return 2.f * std::atan(std::tan(v_deg * rad * .5f) * aspect) / rad;
}
inline bool saber_class(uint32_t c) { return c == KJA_W_SABER || c == KJA_W_STAFF || c == KJA_W_SHORT; }
// The design's saber FOV family: the right OR left hand holds a lightsaber of any kind.
inline bool saber_hands(uint32_t right, uint32_t left) { return saber_class(right) || saber_class(left); }
// QW2: the torso may stay drawn while the hands hold a saber, staff, short saber or nothing, and FPWEAP02 is not
// presenting a weapon. Any other weapon keeps the v015 mask (open-sleeve loops close only with the torso drawn).
inline bool torso_family(uint32_t right, uint32_t left) {
    const bool r = right == KJA_W_NONE || saber_class(right), l = left == KJA_W_NONE || saber_class(left);
    return r && l;
}
inline bool torso_visible(const Config& c, bool equipment_valid, uint32_t right, uint32_t left, bool presenting) {
    if (presenting || c.torso_visible <= 0) return false;  // a presented weapon moves the shoulder roots: torso stays masked
    if (c.torso_visible >= 2) return true;                  // repair v002: any hands FPWEAP02 does not present (A/B)
    return equipment_valid && torso_family(right, left);
}
// Eases the requested vertical angle when the family changes. smoothstep over blend_ms; the first sample, a gap of more
// than one second (FP re-entry) or blend_ms 0 snaps.
struct Blend {
    float from = 0, to = 0, value = 0; uint64_t start = 0, last = 0; bool have = false;
    float step(float target, uint64_t now, int ms) {
        if (!have || ms <= 0 || now < last || now - last > 1000) {
            have = true; from = to = value = target; start = last = now; return value;
        }
        last = now;
        if (target != to) { from = value; to = target; start = now; }
        const float t = std::clamp(float(now - start) / float(ms), 0.f, 1.f), e = t * t * (3.f - 2.f * t);
        value = t >= 1.f ? to : from + (to - from) * e;
        return value;
    }
    void reset() { *this = {}; }
};
struct Request {
    float hfov = 0;       // requested horizontal angle for kja_fpv03::projection (0 = JA's own)
    float vfov = 0;       // the eased vertical request (0 when Hor+ is off)
    float target_v = 0;   // the family's vertical target (log key; does not change while easing)
    float target_h = 0;   // repair v002: the settled horizontal request of target_v (FPV05 reporter key; 0 when off)
    bool horplus = false, saber = false;
};
// legacy_hfov: the v015 request (fpv03_fov = kja_fpv05::hfov_setting(first_person_hfov)).
inline Request request(const Config& c, float legacy_hfov, float aspect, bool saber, uint64_t now, Blend& b) {
    Request r{}; r.saber = saber;
    const int v = clamp_vfov(c.vfov);
    if (!v) { r.hfov = legacy_hfov; b.reset(); return r; }
    const int vs = clamp_vfov(c.vfov_saber);
    r.target_v = float(saber && vs ? vs : v);
    r.vfov = b.step(r.target_v, now, clamp_blend(c.blend_ms));
    r.target_h = hor_plus(r.target_v, aspect);
    const float h = hor_plus(r.vfov, aspect);
    if (!(h > 0)) { r.hfov = legacy_hfov; r.horplus = false; return r; }
    r.hfov = h; r.horplus = true; return r;
}
inline const char* family_name(bool saber) { return saber ? "saber" : "other"; }
}
