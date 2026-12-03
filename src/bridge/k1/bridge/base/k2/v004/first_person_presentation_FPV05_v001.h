#pragma once
// FPV05 (c007 F4): first-person presentation settings and the two-sided arm
// draw state. Header-only, no native addresses, no GL calls: the bridge glue in
// first_person_native_FPV05_v001.inl supplies the GL adapter. Additive to
// first_person_presentation_FPV03_v001.h (kja_fpv03::projection is unchanged).
#include <cstdint>
#include <cmath>
namespace kja_fpv05 {
// Director decision V1 (2026-10-06): 90 degrees horizontal, A/B 95/85 between
// runs through [kja] first_person_hfov. 0 keeps JA's incoming angle (cg_fov).
// Other values clamp to kja_fpv03::projection's reviewed 80..105 range.
constexpr int default_hfov = 90;
struct Config {
    float hfov = float(default_hfov);
    int hfov_key = -1;    // [kja] first_person_hfov as read (-1 = absent)
    int legacy_key = -1;  // [kja] first_person_fov (candidate006, 95): reported, never applied
    bool two_sided = true; // [kja] first_person_two_sided_arms (only inside the FPV02 arms path)
};
inline Config config;
// FPWEAP01/FPV09 (Claude 2026-10-09): `max` = [kja] first_person_hfov_max (default 105 = the v015 clamp exactly).
inline float hfov_setting(int key, int max = 105) {
    if (key < 0) return float(default_hfov);
    if (key == 0) return 0.f;
    return float(key < 80 ? 80 : (key > max ? max : key));
}
// GL_CULL_FACE off for ONE native draw pass while FPV02 has the torso masked:
// the open shoulder/sleeve loops of LArm/RArm then show their inner faces
// instead of the floor behind them. The state seen at begin is restored at the
// SAME call frame's end, or on release when a pass never reached its end hook.
// GL is a duck-typed adapter: current(), culling(), set_culling(bool).
struct TwoSided {
    uintptr_t frame = 0; bool restore = false;
    unsigned begins = 0, restores = 0, refusals = 0;
    bool active() const { return frame != 0; }
    template<class GL> bool begin(uintptr_t bp, bool torso_masked, bool enabled, GL& gl) {
        if (active() || !bp || !enabled || !torso_masked) return false;
        if (!gl.current()) { ++refusals; return false; }
        frame = bp; restore = gl.culling();
        if (restore) gl.set_culling(false);
        ++begins; return true;
    }
    template<class GL> bool end(uintptr_t bp, GL& gl) {
        if (!active() || bp != frame) return false;
        finish(gl); return true;
    }
    template<class GL> void release(GL& gl) { if (active()) finish(gl); }
private:
    template<class GL> void finish(GL& gl) {
        const bool r = restore; frame = 0; restore = false;
        if (r && gl.current()) { gl.set_culling(true); ++restores; }
    }
};
// Where the exported eye actually sits relative to the published feet (body
// axis), measured along the horizontal view facing: the bridge-side proof that
// JA's FPV05 offset arrived after CAM01's clamp. Metres in, centimetres out.
struct EyeMeasure { float forward_cm = 0, lateral_cm = 0, height_cm = 0; bool valid = false; };
inline EyeMeasure measure(float cx, float cy, float cz, float fx, float fy, float fz, float vx, float vy) {
    EyeMeasure m{};
    const float h = std::sqrt(vx * vx + vy * vy);
    if (!std::isfinite(h) || h < .05f || !std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(cz)
        || !std::isfinite(fx) || !std::isfinite(fy) || !std::isfinite(fz)) return m;
    const float ux = vx / h, uy = vy / h, dx = cx - fx, dy = cy - fy;
    m.forward_cm = (dx * ux + dy * uy) * 100.f;
    m.lateral_cm = (dy * ux - dx * uy) * 100.f; // + = left of the view
    m.height_cm = (cz - fz) * 100.f;
    m.valid = true; return m;
}
// One "FPV05 projection" line on FP (re)entry (no sample for 1 s), on a hfov /
// two-sided change, or when the measured eye moves by a whole centimetre, at
// most once per second for the measured case.
struct Reporter {
    uint64_t seen_ms = 0, logged_ms = 0; int forward = -100000, hfov = -1, two_sided = -1;
    bool due(uint64_t now, float forward_cm, float h, bool two) {
        const bool entry = !seen_ms || now < seen_ms || now - seen_ms > 1000;
        seen_ms = now;
        const int f = int(std::lround(forward_cm)), hv = int(std::lround(h)), t = two ? 1 : 0;
        const bool changed = hv != hfov || t != two_sided;
        const bool moved = f != forward && (now < logged_ms || now - logged_ms >= 1000);
        if (!entry && !changed && !moved) return false;
        forward = f; hfov = hv; two_sided = t; logged_ms = now; return true;
    }
};
}
