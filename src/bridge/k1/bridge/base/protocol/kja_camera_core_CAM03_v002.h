// 2.0-only.
// Native model: cam01/diag/K2_CAMERA_v001.md.
//   - P3: K2's released tilt is not clamp(PITCH - 90, -TILTUP, TILTDOWN) of the AREA row. LoadCameraStyle 0x007E1CA0 loads the
//     area TILTUP/TILTDOWN into the globals 0x00A108EC/0x00A108F0, but every frame without mouse-look
//     UpdateInputAndWorldInteraction (disasm 0x007AEC98-0x007AEEA1, 2DA row 0, labels TILTUP/TILTDOWN at 0x0099FFF0/0x0099FFE4)
//     shrinks each global by 3 deg toward ROW 0's value while it is above it, and UpdateLookAtOrientation 0x007E08A0 clamps the
//     persistent tilt with them. Rows 1-6 therefore rest at -10, not 0. TiltK2 runs that rule; k2_fixed uses it.
//   - P4: CSWBehaviorCameraCombat::Control 0x008E3E60 starts its probe rays at leader feet + CSWCCreatureAppearance::GetHeight
//     0x0085CB40 (HEAD_G height; ECX = *(leader + 0x224), disasm 0x008E41C0-0x008E41DD), not at the camerahook target point.
//     Input::head carries that height; combat frames probe from it.
//
//  Pure maths, no engine calls, no ABI. Shared by the K2 bridge glue (k2/v004/camera_k2match_CAM03_v002.h), the offline
//  test (k2/v004/tests_CAM03_v002.cpp) and, through that test's CSV dump, the Python harness (cam01/cam03_harness_v002.py).
//  The feature id is CAM03 because the shipped source already uses CAM01 (swept-cube clamp) and CAM02 (combat framing).
//
// The per-frame rule is KOTOR II's own CSWCameraOnAStick / CSWBehaviorCameraCombat rule
//  and the pristine-exe disassembly; addresses in the comments), driven by JA's feet and aim instead of K2's creature and
//  mouse-look state. Collision is supplied by the caller through Scene: in the bridge these are K2's own
//  ClipSegmentAgainstCreatures 0x0051CF20 and Scene::IntersectSegment 0x00465770; in the test, a synthetic stand-in.
//
// Conventions: K2 Z-up, metres. Camera yaw psi = 0 faces +Y, forward
//  f(psi) = (-sin psi, cos psi, 0) (Vector3YawDegrees 0x00515D50 = atan2(-x, y)). The protocol yaw a is CCW from +X, so
//  psi = a - 90 deg. Elevation e (deg, + up): K2 pitch = 90 + e (QuaternionFromYawPitchRollDegrees 0x00515620 =
//  Rz(yaw) Rx(pitch) Ry(roll); the GL camera looks down local -Z, so pitch 0 looks straight down, 90 is level).
//  JA view_pitch_deg = -e (JA pitch is positive looking down).
#pragma once
#include "camera_stability_JKAFLICK01_v001.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace kja_cam03 {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDeg = kPi / 180.f;

// K2 constants -------------------------------------------------------------------------------------------
constexpr float kBoomCorrection =
    .5f;                       // g_FollowCameraDistanceCorrectionFraction 0x00A10908: d' = D + (d - D) - (d - D) * 0.5
constexpr float kProbe = .35f; // g_FollowCameraTraceOffsetDistance 0x00A108E8 (side and vertical probe offset)
constexpr float kRiseExtra = .15f; // ResolveCameraObstructions: rise = (0.35 + 0.15) * m / L
constexpr float kSeedBack = 1.f;   // CSWCameraOnAStick ctor 0x007DD380: position seeded 1 m behind (leaving free look)
constexpr float kCrouchDrop =
    .667f; // JA standing eye 60 u - crouched 36 u... (only used by cam03_crouch_follow=1, ASSUMED)

struct V3 {
    float x, y, z;
};
inline V3 add(V3 a, V3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V3 sub(V3 a, V3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V3 mul(V3 a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float dot(V3 a, V3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline float len(V3 a) {
    return std::sqrt(dot(a, a));
}
inline bool finite(V3 a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
inline V3 normalized(V3 a) {
    const float l = len(a);
    return l > 1e-12f ? mul(a, 1.f / l) : V3{0.f, 0.f, 0.f};
}
inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}
inline V3 lerp3(V3 a, V3 b, float t) {
    return {lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.z, b.z, t)};
}
inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}
inline float wrap360(float d) {
    d = std::fmod(d, 360.f);
    return d < 0.f ? d + 360.f : d;
}
inline float wrap180(float d) {
    d = wrap360(d);
    return d > 180.f ? d - 360.f : d;
}
// K2 yaw of a horizontal direction (Vector3YawDegrees 0x00515D50).
inline float yaw_of(V3 d) {
    return std::atan2(-d.x, d.y) / kDeg;
}
inline V3 forward(float psi_deg) {
    return {-std::sin(psi_deg * kDeg), std::cos(psi_deg * kDeg), 0.f};
}
inline float psi_from_protocol(float yaw_rad) {
    return yaw_rad / kDeg - 90.f;
}
inline float protocol_from_psi_deg(float psi) {
    return wrap180(psi + 90.f);
}

// camerastyle.2da ---------------------------------------------------------------------------------------------------
struct Style {
    char name[16];
    float distance, pitch, height, tiltup, tiltdown, viewangle, fl_lookup, fl_lookdown;
};
// The 9 vanilla rows. Columns not used by the camera (speed, tiltspeed, rotation, turn rates, fl_* speeds) are not
// carried (K2_CAMERA s1 row 24).
constexpr int kVanillaRows = 9;
inline const Style kVanilla[kVanillaRows] = {
    {"DEFAULT", 3.2f, 83.f, .45f, 10.f, -10.f, 55.f, 15.f, 20.f},
    {"EbonHawk", 1.3f, 78.f, .15f, 0.f, 0.f, 60.f, 30.f, 30.f},
    {"OutDoor", 6.25f, 80.f, 2.f, 0.f, 0.f, 55.f, 30.f, 30.f},
    {"Manaan", 4.25f, 60.f, 1.f, 0.f, 0.f, 55.f, 30.f, 30.f},
    {"E3test", 3.f, 80.f, .8f, 0.f, 0.f, 55.f, 30.f, 30.f},
    {"Highview", 100.f, 80.f, 100.f, 0.f, 0.f, 55.f, 30.f, 30.f},
    {"Chess", 10.f, 80.f, 4.f, 0.f, 0.f, 55.f, 30.f, 30.f},
    {"QAVis", 60.f, 60.f, 30.f, 10.f, 10.f, 55.f, 30.f, 30.f},
    {"Combat", 3.6f, 76.f, .55f, 0.f, 0.f, 55.f, 15.f, 20.f},
};
constexpr int kMaxRows = 64;
struct Table {
    Style rows[kMaxRows];
    int count = 0;
    int override_rows = 0; // rows that came from an Override camerastyle.2da (0 = embedded only)
    Table() { reset(); }
    void reset() {
        count = kVanillaRows;
        override_rows = 0;
        for (int i = 0; i < kVanillaRows; ++i) rows[i] = kVanilla[i];
    }
    // CAM03 rule: 0..count-1, else row 0 (K2 itself accepts row <= rowCount, off by one; LoadCameraStyle 0x007E1CA0).
    const Style& row(int index, bool* valid = nullptr) const {
        const bool ok = index >= 0 && index < count;
        if (valid) *valid = ok;
        return rows[ok ? index : 0];
    }
};

// K2's tilt with mouse-look released. State: the globals g_CameraStyleTiltUpLimit / TiltDownLimit (0x00A108EC /
// 0x00A108F0) and OnAStick's persistent tiltDegrees.
//  load: LoadCameraStyle 0x007E1CA0 copies the AREA row's TILTUP / TILTDOWN into the globals (only when the style index
//            changes); creating OnAStick (ctor; leaving free look, combat or dialogue) starts the tilt at PITCH - 90.
//  frame: UpdateInputAndWorldInteraction, released branch (disasm 0x007AEC98-0x007AEEA1): for each limit, if row0 < g.
//            g = max(g - 3, row0) (3 deg per frame, 0x0098B968 = 3.0); then, while OnAStick runs, UpdateLookAtOrientation
//            0x007E08A0: tilt = min(max(tilt, -g_up), g_down). With no vertical input the RK4 tilt advance adds 0 (ASSUMED).
// Vanilla rows: every row ends at -10 (row 0 TILTUP 10 / TILTDOWN -10 bound the window from both sides).
struct TiltK2 {
    bool valid = false;
    float g_up = 0.f, g_down = 0.f, tilt = 0.f;
    float key_pitch = 0.f, key_up = 0.f, key_down = 0.f; // the area row last loaded (LoadCameraStyle reloads on change)
    void create(const Style& area) {
        valid = true;
        tilt = area.pitch - 90.f;
        load(area);
    }
    void load(const Style& area) {
        g_up = area.tiltup;
        g_down = area.tiltdown;
        key_pitch = area.pitch;
        key_up = area.tiltup;
        key_down = area.tiltdown;
    }
    bool same(const Style& area) const {
        return key_pitch == area.pitch && key_up == area.tiltup && key_down == area.tiltdown;
    }
    void released_limits(const Style& row0) {
        if (row0.tiltup < g_up) {
            g_up -= 3.f;
            if (g_up < row0.tiltup) g_up = row0.tiltup;
        }
        if (row0.tiltdown < g_down) {
            g_down -= 3.f;
            if (g_down < row0.tiltdown) g_down = row0.tiltdown;
        }
    }
    void clamp() {
        if (tilt < -g_up) tilt = -g_up;
        if (tilt > g_down) tilt = g_down;
    }
    // One K2 frame without mouse-look. Onastick = false while K2's combat behaviour replaces OnAStick (globals still
    // shrink).
    float frame(const Style& area, const Style& row0, bool onastick) {
        if (!valid)
            create(area);
        else if (!same(area))
            load(area);
        released_limits(row0);
        if (onastick) clamp();
        return tilt;
    }
};
// Steady released elevation of an area (vanilla rows: -10). For logs and checks; the camera runs TiltK2 frame by frame.
inline float rest_elev(const Style& area, const Style& row0) {
    TiltK2 t;
    t.create(area);
    for (int i = 0; i < 512; ++i) t.frame(area, row0, true);
    return t.tilt;
}
// Combat: the row-8 PITCH is the live pitch (CSWBehaviorCameraCombat::Control 0x008E3E60): 76 - 90 = -14.
inline float combat_elev(const Style& s) {
    return s.pitch - 90.f;
}
struct Window {
    float lo, hi;
};
// Mouse-look window, hard-wired to row 0 (0x007AC470 push 0): limits FL_LOOKUP / FL_LOOKDOWN -> tilt in [-15, +20].
// tilt_sign = -1 mirrors it (CK-3: if K2's mouse-look "up" proves reversed, the window is 20 down.. 15 up).
inline Window window_of(const Style& row0, float tilt_sign) {
    return tilt_sign < 0.f ? Window{-row0.fl_lookdown, row0.fl_lookup} : Window{-row0.fl_lookup, row0.fl_lookdown};
}

// 2DA V2.b reader for camerastyle.2da (header "2DA V2.b\n", tab-separated column labels ended by NUL, uint32 rows, row
// labels ended by TAB, uint16 cell offsets rows*cols, uint16 data size, NUL-terminated cell strings). Rows replace the
// embedded rows by index; "****" or missing cells keep the embedded value (row 0's for new rows). False = unusable
// file.
inline bool parse_2da(const unsigned char* p, size_t n, Table& t, char* why = nullptr, size_t why_n = 0) {
    auto fail = [&](const char* m) {
        if (why && why_n) {
            strncpy(why, m, why_n - 1);
            why[why_n - 1] = 0;
        }
        return false;
    };
    if (!p || n < 9 || memcmp(p, "2DA V2.b", 8) != 0) return fail("not 2DA V2.b");
    size_t i = 8;
    while (i < n && (p[i] == '\n' || p[i] == '\r')) ++i;
    constexpr int kMaxCols = 64;
    char cols[kMaxCols][24]{};
    int ncols = 0;
    {
        char cur[24]{};
        size_t cl = 0;
        for (;; ++i) {
            if (i >= n) return fail("truncated header");
            const char ch = char(p[i]);
            if (ch == '\t' || ch == 0) {
                if (cl) {
                    if (ncols >= kMaxCols) return fail("too many columns");
                    cur[cl] = 0;
                    memcpy(cols[ncols++], cur, sizeof(cur));
                    cl = 0;
                }
                if (ch == 0) {
                    ++i;
                    break;
                }
            } else if (cl + 1 < sizeof(cur))
                cur[cl++] = char(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
        }
    }
    if (ncols == 0) return fail("no columns");
    if (i + 4 > n) return fail("truncated row count");
    uint32_t rows = 0;
    memcpy(&rows, p + i, 4);
    i += 4;
    if (rows == 0 || rows > uint32_t(kMaxRows)) return fail("row count out of range");
    for (uint32_t r = 0; r < rows; ++r) {
        while (i < n && p[i] != '\t') ++i;
        if (i >= n) return fail("truncated row labels");
        ++i;
    }
    const size_t cells = size_t(rows) * size_t(ncols);
    if (i + cells * 2 + 2 > n) return fail("truncated offsets");
    const unsigned char* offs = p + i;
    i += cells * 2;
    uint16_t data_size = 0;
    memcpy(&data_size, p + i, 2);
    i += 2;
    if (i + data_size > n) return fail("truncated data");
    const unsigned char* data = p + i;
    auto col = [&](const char* name) {
        for (int c = 0; c < ncols; ++c)
            if (!strcmp(cols[c], name)) return c;
        return -1;
    };
    const int cn = col("name"), cd = col("distance"), cp = col("pitch"), ch = col("height"), cu = col("tiltup"),
              cw = col("tiltdown"), cv = col("viewangle"), clu = col("fl_lookup"), cld = col("fl_lookdown");
    if (cd < 0 || cp < 0 || ch < 0 || cv < 0) return fail("missing camera columns");
    auto cell = [&](uint32_t r, int c, char* out, size_t on) {
        out[0] = 0;
        if (c < 0) return false;
        uint16_t o = 0;
        memcpy(&o, offs + (size_t(r) * ncols + c) * 2, 2);
        if (o >= data_size) return false;
        size_t k = 0;
        while (o + k < data_size && data[o + k] && k + 1 < on) {
            out[k] = char(data[o + k]);
            ++k;
        }
        out[k] = 0;
        return k > 0 && strcmp(out, "****") != 0;
    };
    Table nt = t;
    for (uint32_t r = 0; r < rows; ++r) {
        Style s = r < uint32_t(nt.count) ? nt.rows[r] : nt.rows[0];
        char b[64];
        auto num = [&](int c, float& v) {
            if (cell(r, c, b, sizeof(b))) {
                char* e = nullptr;
                const float x = strtof(b, &e);
                if (e != b && std::isfinite(x)) v = x;
            }
        };
        if (cell(r, cn, b, sizeof(b))) {
            strncpy(s.name, b, sizeof(s.name) - 1);
            s.name[sizeof(s.name) - 1] = 0;
        }
        num(cd, s.distance);
        num(cp, s.pitch);
        num(ch, s.height);
        num(cu, s.tiltup);
        num(cw, s.tiltdown);
        num(cv, s.viewangle);
        num(clu, s.fl_lookup);
        num(cld, s.fl_lookdown);
        nt.rows[r] = s;
    }
    nt.count = std::max(nt.count, int(rows));
    nt.override_rows = int(rows);
    t = nt;
    return true;
}

// configuration ([kja] cam03_* keys; defaults = the design's recommended options) ------------------------------------
enum class PitchPolicy { window = 0, k2_fixed = 1, aim_clamped = 2, free_aim = 3 };
enum class CombatFraming { k2 = 0, cam02 = 1, off = 2 };
enum class CombatSwitch { blend = 0, cut = 1, k2_flag = 2 };
enum class FovMode { k2 = 0, ja = 1 };
enum class Reticle { off = 0, autoshow = 1, always = 2 };
struct Config {
    bool enabled = true;                     // cam03
    PitchPolicy pitch = PitchPolicy::window; // cam03_pitch_policy
    float follow_margin_deg = 20.f; // cam03_follow_margin_deg (window policy; 0 = never follow past the window)
    float tilt_sign = 1.f;          // cam03_tilt_sign (CK-3; mirrors the mouse-look window)
    CombatFraming combat = CombatFraming::k2;         // cam03_combat
    float combat_shoulder_m = 0.f;                    // cam03_combat_shoulder_cm / 100 (DD-2 option C uses 0.15)
    CombatSwitch combat_switch = CombatSwitch::blend; // cam03_combat_switch
    float air_tau_s = .15f;                           // cam03_air_tau_ms / 1000 (DD-4; 0 = K2 snap while airborne too)
    bool crouch_follow = false;                       // cam03_crouch_follow
    bool z_ease_always = false;          // cam03_z_ease=always (DD-4 C: ease the height on the ground too; default air)
    FovMode fov = FovMode::k2;           // cam03_fov
    bool collision_plus_ja = false;      // cam03_collision=k2+ja
    Reticle reticle = Reticle::autoshow; // cam03_reticle
    bool seed_from_k2 = true;            // cam03_seed_from_k2
    bool sync_k2_yaw = true;             // cam03_sync_k2_yaw
    float exit_blend_s = .25f;           // cam03_exit_blend_ms / 1000 (0 = cut)
    bool pause_hold = true;              // cam03_pause_hold
    int style_override = -1;             // cam03_style_override (testing only)
    int log = 1;                         // cam03_log
    int status_ms = 5000;                // cam03_status_ms
    bool shadow = true;                  // cam03_shadow (section 11.3 live comparison line)
};
inline Config sanitize(Config c) {
    const Config d;
    auto pick = [](float v, float lo, float hi, float def) { return std::isfinite(v) && v >= lo && v <= hi ? v : def; };
    c.follow_margin_deg = pick(c.follow_margin_deg, 0.f, 89.f, d.follow_margin_deg);
    c.tilt_sign = c.tilt_sign < 0.f ? -1.f : 1.f;
    c.combat_shoulder_m = pick(c.combat_shoulder_m, -1.f, 1.f, d.combat_shoulder_m);
    c.air_tau_s = pick(c.air_tau_s, 0.f, 2.f, d.air_tau_s);
    c.exit_blend_s = pick(c.exit_blend_s, 0.f, 2.f, d.exit_blend_s);
    if (c.style_override < -1 || c.style_override >= kMaxRows) c.style_override = -1;
    c.status_ms = std::max(1000, std::min(c.status_ms, 600000));
    return c;
}
inline const char* name(PitchPolicy p) {
    return p == PitchPolicy::k2_fixed      ? "k2_fixed"
           : p == PitchPolicy::aim_clamped ? "aim_clamped"
           : p == PitchPolicy::free_aim    ? "free"
                                           : "window";
}
inline const char* name(CombatFraming p) {
    return p == CombatFraming::cam02 ? "cam02" : p == CombatFraming::off ? "off" : "k2";
}
inline const char* name(CombatSwitch p) {
    return p == CombatSwitch::cut ? "cut" : p == CombatSwitch::k2_flag ? "k2_flag" : "blend";
}
inline const char* name(FovMode p) {
    return p == FovMode::ja ? "ja" : "k2";
}
inline const char* name(Reticle p) {
    return p == Reticle::off ? "off" : p == Reticle::always ? "always" : "auto";
}
inline bool parse(const char* s, PitchPolicy& v) {
    if (!s) return false;
    if (!strcmp(s, "window"))
        v = PitchPolicy::window;
    else if (!strcmp(s, "k2_fixed"))
        v = PitchPolicy::k2_fixed;
    else if (!strcmp(s, "aim_clamped"))
        v = PitchPolicy::aim_clamped;
    else if (!strcmp(s, "free"))
        v = PitchPolicy::free_aim;
    else
        return false;
    return true;
}
inline bool parse(const char* s, CombatFraming& v) {
    if (!s) return false;
    if (!strcmp(s, "k2"))
        v = CombatFraming::k2;
    else if (!strcmp(s, "cam02"))
        v = CombatFraming::cam02;
    else if (!strcmp(s, "off"))
        v = CombatFraming::off;
    else
        return false;
    return true;
}
inline bool parse(const char* s, CombatSwitch& v) {
    if (!s) return false;
    if (!strcmp(s, "blend"))
        v = CombatSwitch::blend;
    else if (!strcmp(s, "cut"))
        v = CombatSwitch::cut;
    else if (!strcmp(s, "k2_flag"))
        v = CombatSwitch::k2_flag;
    else
        return false;
    return true;
}
inline bool parse(const char* s, FovMode& v) {
    if (!s) return false;
    if (!strcmp(s, "k2"))
        v = FovMode::k2;
    else if (!strcmp(s, "ja"))
        v = FovMode::ja;
    else
        return false;
    return true;
}
inline bool parse(const char* s, Reticle& v) {
    if (!s) return false;
    if (!strcmp(s, "auto"))
        v = Reticle::autoshow;
    else if (!strcmp(s, "always"))
        v = Reticle::always;
    else if (!strcmp(s, "off"))
        v = Reticle::off;
    else
        return false;
    return true;
}

// policies ----------------------------------------------------------------------------------------------------------
// Combat factor (DD-3). Blend: CAM02's eased factor; cut: 1 while CAM02's signal (engaged or holding) is on; k2_flag: 1
// only while K2's own combat behaviour (type 0x1070) is installed.
inline float combat_mix(float ja_c, bool ja_on, bool k2_combat_cam, CombatSwitch sw) {
    if (sw == CombatSwitch::k2_flag) return k2_combat_cam ? 1.f : 0.f;
    if (sw == CombatSwitch::cut) return ja_on ? 1.f : 0.f;
    return std::isfinite(ja_c) ? clampf(ja_c, 0.f, 1.f) : 0.f;
}
// Camera elevation from the aim (DD-1). e_aim / result in degrees, + up. rest_tilt = K2's released tilt this frame
// (TiltK2).
inline float pitch_policy(float e_aim, float c_geom, float rest_tilt, const Style& row8, Window w, const Config& cfg,
                          bool* clamped = nullptr) {
    float e = e_aim;
    switch (cfg.pitch) {
        case PitchPolicy::k2_fixed: e = lerp(rest_tilt, combat_elev(row8), c_geom); break;
        case PitchPolicy::aim_clamped: e = clampf(e_aim, w.lo, w.hi); break;
        case PitchPolicy::free_aim: e = clampf(e_aim, -89.f, 89.f); break;
        case PitchPolicy::window:
        default: {
            const float e1 = clampf(e_aim, w.lo, w.hi);
            e = cfg.follow_margin_deg > 0.f ? clampf(e1, e_aim - cfg.follow_margin_deg, e_aim + cfg.follow_margin_deg)
                                            : e1;
            break;
        }
    }
    if (clamped) *clamped = std::fabs(e - e_aim) > 1e-4f;
    return e;
}
// Boom length rule (SmoothFollowPosition 0x007E0F40): the horizontal length error is halved once per frame (no dt);
// combat (CSWBehaviorCameraCombat, InterpolatePosition given rate 0) snaps.
inline float boom_step(float d_prev, float D, bool snap) {
    if (snap) return D;
    const float e = d_prev - D;
    return (e - e * kBoomCorrection) + D;
}
// Reticle: screen y (0 = top, 1 = bottom) of the aim direction when the camera elevation differs from the aim.
inline float reticle_y(float e_aim, float e_cam, float vfov_deg) {
    const float h = std::tan(clampf(vfov_deg, 1.f, 179.f) * .5f * kDeg);
    return .5f - .5f * std::tan(clampf(e_aim - e_cam, -89.f, 89.f) * kDeg) / h;
}
// Quaternion (w, x, y, z) of K2's QuaternionFromYawPitchRollDegrees(yaw, pitch, 0) = Rz(yaw) * Rx(pitch).
inline void quat_yaw_pitch(float yaw_deg, float pitch_deg, float q[4]) {
    const float hy = yaw_deg * kDeg * .5f, hp = pitch_deg * kDeg * .5f;
    const float cz = std::cos(hy), sz = std::sin(hy), cx = std::cos(hp), sx = std::sin(hp);
    q[0] = cz * cx;
    q[1] = cz * sx;
    q[2] = sz * sx;
    q[3] = sz * cx;
}
// View forward of a K2 camera quaternion (w, x, y, z): R * (0, 0, -1).
inline V3 quat_forward(const float q[4]) {
    const float w = q[0], x = q[1], y = q[2], z = q[3];
    return {-(2.f * (x * z + w * y)), -(2.f * (y * z - w * x)), -(1.f - 2.f * (x * x + y * y))};
}
inline void quat_slerp(const float a[4], const float b0[4], float t, float out[4]) {
    float b[4] = {b0[0], b0[1], b0[2], b0[3]};
    float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (d < 0.f) {
        d = -d;
        for (float& v : b) v = -v;
    }
    float wa, wb;
    if (d > .9995f) {
        wa = 1.f - t;
        wb = t;
    } else {
        const float th = std::acos(clampf(d, -1.f, 1.f)), s = std::sin(th);
        wa = std::sin((1.f - t) * th) / s;
        wb = std::sin(t * th) / s;
    }
    float n = 0.f;
    for (int i = 0; i < 4; ++i) {
        out[i] = wa * a[i] + wb * b[i];
        n += out[i] * out[i];
    }
    n = n > 0.f ? 1.f / std::sqrt(n) : 0.f;
    for (int i = 0; i < 4; ++i) out[i] *= n;
}
inline float smoothstep(float t) {
    t = clampf(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
// Protocol yaw (deg, CCW from +X) and elevation (deg, + up) of a K2 camera quaternion: what JA seeds its view from.
inline void yaw_elev_of(const float q[4], float& yaw_protocol_deg, float& elev_deg) {
    const V3 f = quat_forward(q);
    yaw_protocol_deg = std::atan2(f.y, f.x) / kDeg;
    elev_deg = std::asin(clampf(f.z, -1.f, 1.f)) / kDeg;
}

// per-frame step ----------------------------------------------------------------------------------------------------
// Collision callbacks. Ray: first hit of segment a->b against the room model AABB trees + gobs (true = hit, hit =
// point). Clip: K2's creature clip of a->b (true = clipped, out = new end).
struct Scene {
    void* ctx = nullptr;
    bool (*clip)(void* ctx, const V3& a, const V3& b, V3& out) = nullptr;
    bool (*ray)(void* ctx, const V3& a, const V3& b, V3& hit) = nullptr;
};
struct Input {
    V3 feet{};                    // JA feet, K2 metres
    float view_yaw_rad = 0.f;     // protocol yaw (radians CCW from +X)
    float view_pitch_deg = 0.f;   // JA pitch (+ down)
    float mdcam13s1_side_m = 0.f; // original presentation offset, before world collision
    bool airborne = false, crouched = false;
    float hook = 1.634f;  // camerahook height above the feet (OnAStick +0x6C; male M 1.634)
    float head = NAN;     // K2 combat probe origin above the feet = CSWCCreatureAppearance::GetHeight (HEAD_G).
                          // non-finite or <= 0: the target point
    float dt = 0.f;       // seconds since the last K2 frame (only the airborne ease uses it; K2's rules are per frame)
    float combat_c = 0.f; // JA CAM02 factor
    bool combat_on = false;                   // JA CAM02 signal (engaged or holding)
    bool k2_combat_cam = false;               // K2's own combat behaviour is installed
    float shake_yaw = 0.f, shake_pitch = 0.f; // K2 camera shake offsets (OnAStick +0x90 / +0x94), degrees
    const Style* area = nullptr;
    const Style* row0 = nullptr;
    const Style* row8 = nullptr;
};
struct State {
    kja_flick01::Boom stable_boom;
    bool valid = false; // cprev holds last frame's camera position
    V3 cprev{};
    bool tz_valid = false, catching = false;
    float tz = 0.f;
    TiltK2 tilt; // K2's released tilt (k2_fixed); re-created whenever the boom is re-seeded (K2 ctor)
    void reset() { *this = State{}; }
    // Entry: continue from K2's own camera pose (section 6). FP -> 3P: K2's ctor seed, 1 m behind the target.
    void seed_from(V3 camera_pos) {
        valid = true;
        cprev = camera_pos;
    }
};
enum HitBits : unsigned { kHitLeft = 1, kHitRight = 2, kHitUp = 4, kHitDown = 8, kHitCreature = 16 };
struct Output {
    V3 pos{}, target{};
    float yaw_deg = 0.f, pitch_deg = 90.f; // K2 convention (pitch 90 = level)
    float q[4]{1.f, 0.f, 0.f, 0.f};
    float fov_v = 55.f;
    float d = 0.f; // horizontal boom after smoothing, before collision
    float pull = 0.f, rise = 0.f;
    unsigned hits = 0;
    float e_cam = 0.f, e_aim = 0.f, c = 0.f, c_geom = 0.f;
    float rest_tilt = 0.f; // K2's released tilt this frame (TiltK2)
    V3 ray_origin{};       // Start of the probe rays (exploration: target point; combat: feet + head)
    bool window_clamped = false, reticle = false;
    float reticle_y = .5f;
};
// Probe rays of ResolveCameraObstructions 0x007DFB80: four segments from the target point T to C +/- 0.35 m along
// side = normalize((T - C) x up) and C +/- 0.35 m vertically; m = the largest |hit - probe end| over the hit rays; then
// C -= m * normalize(C - T) and C += up * 0.5 * m / L (L = |C - T| before the response). One pass.
inline V3 probe_response(const Scene& s, V3 T, V3 C, float& pull, float& rise, unsigned& hits) {
    pull = rise = 0.f;
    if (!s.ray) return C;
    const V3 tc = sub(T, C);
    const V3 side = normalized({tc.z * 0.f - tc.y * 1.f, tc.x * 1.f - tc.z * 0.f, tc.y * 0.f - tc.x * 0.f});
    const V3 off_s = mul(side, kProbe), off_u = {0.f, 0.f, kProbe};
    const V3 P[4] = {add(C, off_s), sub(C, off_s), add(C, off_u), sub(C, off_u)};
    const unsigned bit[4] = {kHitLeft, kHitRight, kHitUp, kHitDown};
    float m = 0.f;
    bool any = false;
    for (int i = 0; i < 4; ++i) {
        V3 h{};
        if (s.ray(s.ctx, T, P[i], h)) {
            any = true;
            hits |= bit[i];
            const float l = len(sub(h, P[i]));
            if (l >= m) m = l;
        }
    }
    if (!any) return C;
    const float L = len(sub(C, T));
    C = sub(C, mul(normalized(sub(C, T)), m));
    const float r = L > 1e-6f ? (kProbe + kRiseExtra) * (m / L) : 0.f;
    C.z += r;
    pull = m;
    rise = r;
    return C;
}
// One K2 frame of the K2-match camera. Returns false (state untouched) on a non-finite input. Stability probes the full
// requested boom every frame, independently of last collision's correction. The same K2 scene supplies every ray. JA
// BSP is never mixed into this decision.
inline V3 stable_response(State& st, const Scene& scene, V3 T, V3 goal, float dt, float seed, Output& out) {
    const V3 delta = sub(goal, T);
    const float L = len(delta);
    const V3 side = mul(normalized(V3{-delta.y, delta.x, 0}), kProbe);
    const V3 ends[5] = {goal, add(goal, side), sub(goal, side), add(goal, V3{0, 0, kProbe}),
                        sub(goal, V3{0, 0, kProbe})};
    const unsigned bits[5] = {kHitLeft | kHitRight, kHitLeft, kHitRight, kHitUp, kHitDown};
    float fraction = 1.f;
    if (scene.ray)
        for (int i = 0; i < 5; ++i) {
            V3 hit{};
            if (scene.ray(scene.ctx, T, ends[i], hit) && finite(hit)) {
                const V3 ray = sub(ends[i], T);
                const float rr = dot(ray, ray);
                if (rr > 1e-10f) fraction = std::min(fraction, clampf(dot(sub(hit, T), ray) / rr, 0.f, 1.f));
                out.hits |= bits[i];
            }
        }
    if (scene.clip) {
        V3 hit{};
        if (scene.clip(scene.ctx, T, goal, hit) && finite(hit) && L > 1e-6f) {
            fraction = std::min(fraction, clampf(dot(sub(hit, T), delta) / (L * L), 0.f, 1.f));
            out.hits |= kHitCreature;
        }
    }
    const float safe = std::max(0.f, L * fraction - (fraction < 1.f ? .02f : 0.f));
    const float distance = st.stable_boom.step(safe, dt, seed);
    out.pull = L - distance;
    out.rise = 0;
    return add(T, mul(delta, L > 1e-6f ? distance / L : 0.f));
}
inline bool step(State& st, const Input& in, const Config& cfg, const Scene& scene, Output& out,
                 bool stabilize = false) {
    if (!finite(in.feet) || !std::isfinite(in.view_yaw_rad) || !std::isfinite(in.view_pitch_deg) ||
        !std::isfinite(in.hook) || !in.area || !in.row0 || !in.row8)
        return false;
    const Style& SA = *in.area;
    const Style& S8 = *in.row8;
    out = Output{};
    const float c = cfg.combat == CombatFraming::off
                        ? 0.f
                        : combat_mix(in.combat_c, in.combat_on, in.k2_combat_cam, cfg.combat_switch);
    const float cg =
        cfg.combat == CombatFraming::k2 ? c : 0.f; // combat geometry share (cam02 framing is blended by the glue)
    out.c = c;
    out.c_geom = cg;
    const float D = lerp(SA.distance, S8.distance, cg), H = lerp(SA.height, S8.height, cg);
    // Target point: feet + camerahook (SetCameraFollowObject 0x007F3770 / ResolveCameraObstructions 0x007DFCC4). K2
    // snaps z; DD-4 B eases it with air_tau while airborne and until it has caught up after landing.
    float tz_raw = in.feet.z + in.hook - (cfg.crouch_follow && in.crouched ? kCrouchDrop : 0.f);
    float tz = tz_raw;
    if (st.tz_valid && cfg.air_tau_s > 0.f && (in.airborne || st.catching || cfg.z_ease_always)) {
        const float dt = clampf(std::isfinite(in.dt) ? in.dt : 0.f, 0.f, .25f);
        tz = st.tz + (tz_raw - st.tz) * (1.f - std::exp(-dt / cfg.air_tau_s));
        st.catching = in.airborne || std::fabs(tz_raw - tz) > .005f;
        if (!st.catching && !cfg.z_ease_always) tz = tz_raw;
    } else
        st.catching = false;
    st.tz = tz;
    st.tz_valid = true;
    const V3 T = {in.feet.x, in.feet.y, tz};
    const float psi = psi_from_protocol(in.view_yaw_rad);
    const V3 f = forward(psi);
    // A re-seeded boom (entry reset, FP -> 3P) is a new OnAStick, whose ctor restarts the tilt.
    if (!st.valid) {
        st.tilt.valid = false;
        if (stabilize) st.stable_boom = kja_flick01::Boom{};
    }
    out.rest_tilt = st.tilt.frame(SA, *in.row0, cg < .5f);
    const V3 cprev = st.valid ? st.cprev : sub(T, mul(f, kSeedBack));
    V3 o = sub(cprev, T);
    o.z = 0.f;
    const float d = len(o);
    const float dN = stabilize ? D : boom_step(d, D, cg >= .5f);
    V3 C = sub(T, mul(f, dN));
    C.z = T.z + H;
    out.d = dN;
    if (in.mdcam13s1_side_m != 0.f ||
        (cfg.combat_shoulder_m != 0.f && cg > 0.f)) { // presentation offset, before collision
        const V3 right = {std::cos(psi * kDeg), std::sin(psi * kDeg), 0.f};
        C = add(C, mul(right, cfg.combat_shoulder_m * cg + in.mdcam13s1_side_m));
    }
    // Creature clip (exploration only; the combat behaviour has none, K2_CAMERA s6).
    if (!stabilize && cg < .5f && scene.clip) {
        V3 cl{};
        if (scene.clip(scene.ctx, T, C, cl) && finite(cl)) {
            C = cl;
            out.hits |= kHitCreature;
        }
    }
    // Probe origin. Exploration: the target point T (ResolveCameraObstructions 0x007DFB80). Combat: leader feet +
    // GetHeight (ResolveCameraObstruction 0x008E4550 called with &local_38 = feet + HEAD_G height from Control
    // 0x008E3E60); T.z - hook keeps the DD-4 airborne ease and the optional crouch drop on the feet part.
    V3 O = T;
    if (cg >= .5f && std::isfinite(in.head) && in.head > 0.f) O.z = T.z - in.hook + in.head;
    out.ray_origin = O;
    if (stabilize)
        C = stable_response(st, scene, T, C, in.dt, len(sub(cprev, T)), out);
    else
        C = probe_response(scene, O, C, out.pull, out.rise, out.hits);
    // Look yaw: the yaw of horizontal (T - C) after collision (UpdateLookAtOrientation); C stays on the orbit line, so
    // it equals psi unless the boom collapsed. A shoulder offset keeps the view parallel to the aim.
    V3 tc = sub(T, C);
    tc.z = 0.f;
    const float yaw_look =
        in.mdcam13s1_side_m != 0.f || (cfg.combat_shoulder_m != 0.f && cg > 0.f) || len(tc) < 1e-4f ? psi : yaw_of(tc);
    out.e_aim = -in.view_pitch_deg;
    out.e_cam =
        pitch_policy(out.e_aim, cg, out.rest_tilt, S8, window_of(*in.row0, cfg.tilt_sign), cfg, &out.window_clamped);
    out.yaw_deg = yaw_look + in.shake_yaw;
    out.pitch_deg = 90.f + out.e_cam + in.shake_pitch;
    quat_yaw_pitch(out.yaw_deg, out.pitch_deg, out.q);
    out.fov_v = lerp(SA.viewangle, S8.viewangle, cg);
    out.pos = C;
    out.target = T;
    const float de = out.e_aim - out.e_cam;
    out.reticle = cfg.reticle == Reticle::always || (cfg.reticle == Reticle::autoshow && std::fabs(de) > .5f);
    out.reticle_y = reticle_y(out.e_aim, out.e_cam, out.fov_v);
    st.cprev = C;
    st.valid = true;
    return true;
}
// Pinhole framing for logs: screen y (0 top, 1 bottom) of the point `h` metres above the feet, seen from the output
// pose.
inline float frame_y(const Output& o, V3 feet, float h) {
    const V3 fw = quat_forward(o.q);
    const float w = o.q[0], x = o.q[1], y = o.q[2], z = o.q[3];
    const V3 up = {2.f * (x * y - w * z), 1.f - 2.f * (x * x + z * z), 2.f * (y * z + w * x)};
    const V3 v = sub({feet.x, feet.y, feet.z + h}, o.pos);
    const float fz = dot(v, fw);
    if (fz <= 1e-4f) return 2.f;
    return .5f - .5f * (dot(v, up) / fz) / std::tan(o.fov_v * .5f * kDeg);
}
} // namespace kja_cam03
