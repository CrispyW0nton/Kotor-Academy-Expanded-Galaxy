#pragma once
#include "fp_ads_math_v001.h" // FP sight look-through math
// Per-shot kick gain / recovery speed of the selected fire mode.
namespace kja_fpweap02_mode {
inline double gain = 1.0, recover = 1.0;
}
// Per-family pose rows from the INI (camera space right/down/forward, metres): right/left shoulder roots, off-hand
// target, right/left elbow hints; [kja] fp_present_contact_shoulder=0 stops the FP9 contact shift from also moving the
// shoulders forward/down; fp_present_ref_arm_m>0 scales every target by (body arm / ref arm) so a Wookiee (0.649 m)
// keeps the reference (PMBAM 0.547 m) arm angles; fp_present_pistol_offhand_* locks the free arm of a single pistol low
// behind the frame (h26e left it on the body clip: on a Wookiee its shoulder sits 1-9 cm ABOVE the FP eye and the run
// swing filled 12-14 % of the screen). The first-person "weapon ready" upper-body layer. Pure header: no native
// addresses, no GL, no Win32. The bridge glue is first_person_weapon_native_FPWEAP02_v001.inl; the arm IK seam is
// kja_pose::ArmOverride in pose_core_v004.h.
//
// What it does (first person only; JA aim, timing, hits and the third-person pose are untouched).
//  - Families from the K2 loadout weapon_class (right/left). SABER/STAFF/SHORT, NONE, GRENADE and UNKNOWN never
//    present.
//  - Draw/holster cue: HOLSTERED -> RAISING (300 ms ease-out cubic from 0.35 m below with -25 deg pitch) -> READY;
//    unequip/swap -> LOWERING (250 ms ease-in) -> HOLSTERED or RAISING the new weapon. Melee: a swing fades the layer
//    out in 80 ms so JA's swing shows, and back in 250 ms after JA's torso returns to its ready animation.
//  - Per arm: the IK root moves to a camera-space shoulder, the hand to the family grip, the elbow hint 0.15 m below
//    and 0.08 m outside the shoulder-hand midpoint; the barrel (measured hand-local axis) points at cam_pos +
//    fwd*converge_m, the weapon's up is the view up canted inward by cant_deg. Melee blades aim at the tip NDC instead.
//  - Motion (weapon only, x motion_pct/100): breathing, look sway (lag spring + soft clamp + yaw-rate roll), JA's
//    walk/run bob coefficients (cg_weapons.cpp CG_CalculateWeaponPosition), landing dip, per-class recoil. Camera kick
//    is separate (x camera_motion_pct/100) and visual only.
// Units: metres, seconds, radians internally. Camera space is (right, down, forward) from the eye, as in the design.
// The barrel/up/bore offset come from the bullethook frame and the bore through the muzzle is aimed at the convergence
// point; axes need two agreeing still-hand samples (AxisSampler); melee needs VFX01 SWING events (Input::swing_events);
// Gate reasons and the first-person HUD stack (QW5 proof) are logged by the bridge. The camera kick is rendered through
// the 0xA32A70 view override as well (camera_native_FPV01_v003.h).
#include <cstdint>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include "../../protocol/kja_equipment_v001.h"
#include "pose_core_v004.h"
#include "fp_body_animation_FPBODYANIM2_v001.h"
#include "fp_states_FP10_v001.h"
namespace kja_fpweap02 {
using kja_pose::V;
constexpr double pi = 3.14159265358979323846, deg = pi / 180;
using kja_pose::dot;
using kja_pose::cross;
using kja_pose::unit;
using kja_pose::finite; // one overload set (ADL finds kja_pose too)
inline double len(V a) {
    return kja_pose::length(a);
}
// Rodrigues rotation of v about unit axis k by angle a (right-hand rule).
inline V rot(V v, V k, double a) {
    const double c = std::cos(a), s = std::sin(a);
    return v * c + cross(k, v) * s + k * (dot(k, v) * (1 - c));
}

// families ------------------------------------------------------------------------------------------------------
enum class Family : uint8_t { none, pistol, dual, rifle, repeater, heavy, sniper, melee, melee2h, saber, other };
constexpr int family_count = 11;
inline const char* family_name(Family f) {
    static const char* n[] = {"none",   "pistol", "dual",    "rifle", "repeater", "heavy",
                              "sniper", "melee",  "melee2h", "saber", "other"};
    return n[int(f) < family_count ? int(f) : 10];
}
inline bool presentable(Family f) {
    return f >= Family::pistol && f <= Family::melee2h;
}
inline bool ranged(Family f) {
    return f >= Family::pistol && f <= Family::sniper;
}
inline bool is_melee(Family f) {
    return f == Family::melee || f == Family::melee2h;
}
inline bool two_handed(Family f) {
    return f == Family::rifle || f == Family::repeater || f == Family::heavy || f == Family::sniper ||
           f == Family::melee2h;
}
inline Family family_of(uint32_t right, uint32_t left) {
    auto saber = [](uint32_t c) { return c == KJA_W_SABER || c == KJA_W_STAFF || c == KJA_W_SHORT; };
    if (saber(right) || saber(left)) return Family::saber;
    switch (right) {
        case KJA_W_PISTOL: return left == KJA_W_PISTOL ? Family::dual : Family::pistol;
        case KJA_W_RIFLE: return Family::rifle;
        case KJA_W_REPEATER: return Family::repeater;
        case KJA_W_HEAVY: return Family::heavy;
        case KJA_W_SNIPER: return Family::sniper;
        case KJA_W_MELEE: return Family::melee;
        case KJA_W_MELEE_STAFF: return Family::melee2h;
        case KJA_W_NONE: return left == KJA_W_NONE ? Family::none : Family::other;
        default: return Family::other;
    }
}
inline unsigned bit(Family f) {
    return 1u << unsigned(f);
}

// configuration --------------------------------------------------------------------------------------------------
struct Config {
    bool enabled = false; // [kja] first_person_weapon_present
    unsigned families = bit(Family::pistol) | bit(Family::dual) | bit(Family::rifle) | bit(Family::repeater) |
                        bit(Family::heavy) | bit(Family::sniper) | bit(Family::melee) | bit(Family::melee2h);
    double contact_forward_m[family_count]{}; // metres: FP9 family contact-group seeds, CPU checked below.
    V grip[family_count]{};                   // fp_present_<family>_grip (camera space, m)
    double foregrip[family_count]{};          // fp_present_<family>_foregrip_m (along the barrel from the trigger grip)
    V shoulder_1h{.15, .19, -.05}, shoulder_2h{.15, .17, .04};
    double left_shoulder_2h_x = -.10;            // the design's "mirrored for the left arm at x -0.10"
    double offhand_drop_m = .03;                 // the off hand sits 3 cm below the barrel line
    double melee_tip_x = .28, melee_tip_y = .25; // fp_present_melee_tip_ndc
    double melee_blade_m = .60;                  // ASSUMED blade length used to place the tip on the NDC ray
    double staff_offhand_m = .30;                // melee2h: left hand 0.30 m back along the shaft
    // fp_present_melee_axis / fp_present_melee_up: hand-local blade and edge-up axes of the melee hand. K2 melee models
    // carry no bullethook, so nothing is measured for them; (0,0,0) = unknown = the blade keeps JA's hand rotation.
    V melee_axis{}, melee_up{};
    double converge_m = 10, cant_deg = 4, reach_pct = 95, stretch_pct = 0;
    int raise_ms = 300, lower_ms = 250, attack_fade_ms = 80, attack_return_ms = 250;
    bool bolt_converge = true; // fp_present_bolt_converge (only while the layer is presenting)
    int motion_pct = 70, camera_motion_pct = 50;
    bool log = true; // fp_present_log
    double raise_drop_m = .35, raise_pitch_deg = 25;
    // Index = Family.
    V root_r[family_count]{}, root_l[family_count]{}, offhand[family_count]{}, elbow_r[family_count]{},
        elbow_l[family_count]{};
    bool has_root_r[family_count]{}, has_root_l[family_count]{}, has_offhand[family_count]{},
        has_elbow_r[family_count]{}, has_elbow_l[family_count]{};
    bool contact_shoulder = true; // fp_present_contact_shoulder
    double ref_arm_m = 0;         // fp_present_ref_arm_m (0 = off; >0 = scale targets by body arm / ref arm, 0.8..1.3)
    bool pistol_offhand = false;
    V pistol_off_root{}, pistol_off_hand{}, pistol_off_elbow{}; // fp_present_pistol_offhand_*
    // Per-family reference arm (fp_present_<family>_ref_arm_m, wins over fp_present_ref_arm_m) and the support-hand
    // rotation row (fp_present_<family>_offhand_axes = hand-local weapon barrel xyz, up xyz): the off hand is turned so
    // these axes lie on the weapon barrel / up (overhand grips).
    double ref_arm_fam[family_count]{};
    V offhand_barrel[family_count]{}, offhand_up[family_count]{};
    bool has_offhand_axes[family_count]{};
    // Optional camera weapon frame, populated by the Wookiee-class overlay only.
    V aim_cam[family_count]{}, up_cam[family_count]{};
    bool has_weapon_frame[family_count]{};
    // Authored arm rows per family / side ([1] right, [0] left); rotations in CAMERA space until solve converts them.
    kja_pose::ArmAuthored authored[family_count][2]{};
    Config() {
        auto set = [&](Family f, V g, double fg) {
            grip[int(f)] = g;
            foregrip[int(f)] = fg;
        };
        set(Family::pistol, {.21, .16, .34}, 0);
        set(Family::dual, {.21, .16, .34}, 0);
        set(Family::rifle, {.15, .17, .26}, .16);
        set(Family::repeater, {.14, .19, .25}, .18);
        set(Family::heavy, {.13, .20, .24}, .18);
        set(Family::sniper, {.15, .17, .26}, .16);
        set(Family::melee, {.24, .18, .30}, 0);
        set(Family::melee2h, {.20, .16, .32}, 0);
        contact_forward_m[int(Family::rifle)] = contact_forward_m[int(Family::sniper)] = .15;
        contact_forward_m[int(Family::repeater)] = contact_forward_m[int(Family::heavy)] = .30;
    }
    bool family_on(Family f) const { return enabled && presentable(f) && (families & bit(f)); }
};
// "a,b,c" -> V. False (out unchanged) unless exactly three finite numbers.
inline bool parse3(const char* s, V& out) {
    if (!s) return false;
    double v[3];
    const char* p = s;
    for (int i = 0; i < 3; ++i) {
        char* end = nullptr;
        v[i] = std::strtod(p, &end);
        if (end == p || !std::isfinite(v[i])) return false;
        p = end;
        while (*p == ' ' || *p == '\t') ++p;
        if (i < 2) {
            if (*p != ',') return false;
            ++p;
        }
    }
    while (*p == ' ' || *p == '\t') ++p;
    if (*p) return false;
    out = {v[0], v[1], v[2]};
    return true;
}
inline bool parse2(const char* s, double& a, double& b) {
    if (!s) return false;
    char* end = nullptr;
    const double x = std::strtod(s, &end);
    if (end == s || !std::isfinite(x)) return false;
    const char* p = end;
    while (*p == ' ') ++p;
    if (*p != ',') return false;
    ++p;
    const double y = std::strtod(p, &end);
    if (end == p || !std::isfinite(y)) return false;
    p = end;
    while (*p == ' ') ++p;
    if (*p) return false;
    a = x;
    b = y;
    return true;
}
// Comma list of family names; unknown names are ignored. Returns the mask (0 = none listed).
inline unsigned parse_families(const char* s) {
    unsigned mask = 0;
    if (!s) return 0;
    char word[16]{};
    int n = 0;
    for (const char* p = s;; ++p) {
        const char ch = *p;
        if (ch == ',' || ch == ' ' || ch == 0) {
            if (n) {
                word[n] = 0;
                for (int f = int(Family::pistol); f <= int(Family::melee2h); ++f)
                    if (!strcmp(word, family_name(Family(f)))) mask |= 1u << f;
                n = 0;
            }
            if (!ch) break;
        } else if (n < 15)
            word[n++] = char(ch >= 'A' && ch <= 'Z' ? ch + 32 : ch);
    }
    return mask;
}

// camera frame ---------------------------------------------------------------------------------------------------
struct Camera {
    V pos{}, fwd{1, 0, 0}, left{0, 1, 0}, up{0, 0, 1};
};
inline bool valid(const Camera& c) {
    return finite(c.pos) && finite(c.fwd) && finite(c.left) && finite(c.up) && std::fabs(len(c.fwd) - 1) < .05 &&
           std::fabs(len(c.left) - 1) < .05 && std::fabs(len(c.up) - 1) < .05;
}
// Camera space (right, down, forward) -> world: W = pos - right*left - down*up + fwd*forward (the design's formula).
inline V to_world(const Camera& c, V p) {
    return c.pos + c.left * -p.x + c.up * -p.y + c.fwd * p.z;
}
inline V dir_world(const Camera& c, V d) {
    return c.left * -d.x + c.up * -d.y + c.fwd * d.z;
}
inline V to_cam(const Camera& c, V w) {
    const V d = w - c.pos;
    return {-dot(d, c.left), -dot(d, c.up), dot(d, c.fwd)};
}
// NDC (x right, y up) through a symmetric projection with tan(h/2), tan(v/2).
inline bool ndc(V cam, double tan_h, double tan_v, double& x, double& y) {
    if (!(cam.z > 1e-4) || !(tan_h > 0) || !(tan_v > 0)) return false;
    x = cam.x / (cam.z * tan_h);
    y = -cam.y / (cam.z * tan_v);
    return std::isfinite(x) && std::isfinite(y);
}
// Visual camera kick: pitch up about the camera's right axis, then roll about the new forward. Radians.
inline Camera kicked(const Camera& c, double pitch_up, double roll) {
    if (pitch_up == 0 && roll == 0) return c;
    Camera k = c;
    const double cp = std::cos(pitch_up), sp = std::sin(pitch_up);
    k.fwd = c.fwd * cp + c.up * sp;
    k.up = c.up * cp - c.fwd * sp;
    const double cr = std::cos(roll), sr = std::sin(roll);
    const V l = k.left, u = k.up;
    k.left = l * cr + u * sr;
    k.up = u * cr - l * sr;
    return k;
}

// motion layers (QW4) --------------------------------------------------------------------------------------------
struct Recoil {
    double back_m, up_deg, recover_ms;
    int stack;
    double cam_deg, cam_recover_ms;
};
inline Recoil recoil_for(Family f) {
    switch (f) {
        case Family::pistol:
        case Family::dual: return {.020, 4.0, 120, 1, .4, 100};
        case Family::rifle: return {.012, 2.5, 75, 1, .3, 100};
        case Family::repeater: return {.010, 2.0, 60, 3, .3, 100};
        case Family::heavy: return {.035, 7.0, 250, 1, .8, 150};
        case Family::sniper: return {.030, 6.0, 220, 1, .8, 150};
        default: return {0, 0, 1, 1, 0, 1};
    }
}
struct Offsets {
    V pos{};                                       // weapon translation, camera space (m): breathing + bob + landing
    double grip_pitch = 0, grip_yaw = 0, roll = 0; // weapon rotation about its grip (rad; pitch > 0 = muzzle up)
    double eye_yaw = 0, eye_pitch = 0;             // look sway: rigid rotation about the eye (rad; yaw > 0 = left)
    double recoil_back = 0, recoil_up = 0;         // m along -barrel, rad muzzle up
    double cam_pitch = 0, cam_roll = 0;            // camera kick (rad)
};
inline double soft_clamp(double x, double limit) {
    return limit > 0 ? limit * std::tanh(x / limit) : 0;
}
struct Motion {
    double t = 0; // breathing clock (s)
    bool have_view = false;
    double yaw = 0, pitch = 0, lag_yaw = 0, lag_pitch = 0, yaw_rate = 0;
    double phase = 0; // bob phase (rad, a half cycle per step)
    bool was_ground = true;
    double fall_speed = 0, land_at = -1, land_dip = 0;
    double recoil = 0;
    Recoil rc{0, 0, 1, 1, 0, 1};
    double cam = 0, cam_roll_sign = 1;
    uint32_t seed = 0x2545f491u;
    void reset() { *this = Motion{}; }
    // Called for every presented player shot.
    void shot(Family f) {
        if (!ranged(f)) return;
        rc = recoil_for(f);
        rc.back_m *= kja_fpweap02_mode::gain;
        rc.up_deg *= kja_fpweap02_mode::gain;
        rc.recover_ms /= std::max(0.25, kja_fpweap02_mode::recover);
        recoil = std::min(recoil + 1.0, double(rc.stack));
        cam = 1;
        seed = seed * 1664525u + 1013904223u;
        cam_roll_sign = (seed >> 16) & 1 ? 1 : -1;
    }
    // dt in seconds (clamped by the caller), v = horizontal speed (m/s), vz vertical speed (m/s).
    Offsets step(double dt, double now, double view_yaw, double view_pitch, double speed, double vz, bool ground,
                 double units_per_m, int motion_pct, int camera_pct) {
        Offsets o{};
        const double k = std::clamp(motion_pct, 0, 200) / 100.0, kc = std::clamp(camera_pct, 0, 200) / 100.0;
        t += dt;
        // Breathing: 4.5 s period, +-2.5 mm vertical, +-0.25 deg pitch (ASSUMED, design QW4).
        const double b = std::sin(2 * pi * t / 4.5);
        if (!kja_fpbodyanim::owns_breath) {
            o.pos.y += .0025 * b * k;
            o.grip_pitch += .25 * deg * std::sin(2 * pi * t / 4.5 + pi / 2) * k;
        }
        // Look sway: first-order lag, 63% caught up after 75 ms, soft clamp 2.5 deg; roll from yaw rate, at most 1.5
        // deg.
        if (!have_view || !std::isfinite(lag_yaw)) {
            have_view = true;
            lag_yaw = yaw = view_yaw;
            lag_pitch = pitch = view_pitch;
            yaw_rate = 0;
        } else {
            const double dyaw = std::remainder(view_yaw - yaw, 2 * pi);
            yaw = view_yaw;
            pitch = view_pitch;
            const double a = dt > 0 ? 1 - std::exp(-dt / .075) : 0;
            lag_yaw = view_yaw + std::remainder(lag_yaw - view_yaw, 2 * pi) * (1 - a);
            lag_pitch = view_pitch + (lag_pitch - view_pitch) * (1 - a);
            const double rate = dt > 1e-4 ? dyaw / dt : 0;
            yaw_rate += (rate - yaw_rate) * (dt > 0 ? 1 - std::exp(-dt / .05) : 0);
        }
        o.eye_yaw = soft_clamp(std::remainder(lag_yaw - view_yaw, 2 * pi), 2.5 * deg) * k;
        o.eye_pitch = soft_clamp(lag_pitch - view_pitch, 2.5 * deg) * k;
        o.roll += -1.5 * deg * std::tanh(yaw_rate / pi) * k;
        // Walk/run bob: step-synced figure-8, 1.2 cm walking (2 m/s) to 2.5 cm running (>= 5 m/s) (ASSUMED);
        // roll/yaw/pitch use JA's CG_CalculateWeaponPosition coefficients 0.0075/0.01/0.0075 deg per unit/s. No camera
        // bob.
        const double v = std::isfinite(speed) ? std::max(0.0, speed) : 0;
        if (ground && v > .3) {
            const double steps = std::clamp(1.3 * std::sqrt(v), 0.0, 3.2); // steps per second (ASSUMED)
            phase = std::fmod(phase + pi * steps * dt, 4 * pi);
        }
        const double amp = v <= .3 ? 0 : v < 2 ? .012 * (v - .3) / 1.7 : v < 5 ? .012 + .013 * (v - 2) / 3 : .025;
        if (!kja_fpbodyanim::owns_move && ground && amp > 0) {
            const double s = std::sin(phase), units = v * (units_per_m > 0 ? units_per_m : 36);
            o.pos.x += amp * s * k;
            o.pos.y += .5 * amp * std::sin(2 * phase) * k;
            o.roll += units * s * .0075 * deg * k;
            o.grip_yaw += units * s * .01 * deg * k;
            o.grip_pitch -= units * std::fabs(s) * .0075 * deg * k; // JA PITCH > 0 = muzzle down
        }
        // Landing: on the ON_GROUND rising edge, dip min(4 cm, 0.008 * fall speed) over 150 ms, return over 300 ms.
        if (!ground) fall_speed = std::max(fall_speed, std::isfinite(vz) ? -vz : 0.0);
        if (ground && !was_ground) {
            land_at = now;
            land_dip = std::min(.04, .008 * fall_speed);
            fall_speed = 0;
        }
        was_ground = ground;
        if (land_at >= 0) {
            const double e = (now - land_at) * 1000;
            if (e < 0 || e >= 450)
                land_at = -1;
            else
                o.pos.y += land_dip * (e < 150 ? e / 150 : 1 - (e - 150) / 300) * k;
        }
        // Recoil: per class kick back / muzzle up, linear recovery (repeater stacks to 3x). Camera kick separately.
        if (recoil > 0) {
            recoil = std::max(0.0, recoil - dt * 1000 / std::max(1.0, rc.recover_ms));
        }
        if (cam > 0) {
            cam = std::max(0.0, cam - dt * 1000 / std::max(1.0, rc.cam_recover_ms));
        }
        o.recoil_back = rc.back_m * recoil * k;
        o.recoil_up = rc.up_deg * deg * recoil * k;
        o.cam_pitch = rc.cam_deg * deg * cam * kc;
        o.cam_roll = .3 * deg * cam_roll_sign * cam * kc;
        // Procedural first-person actions picked by the FPSUPER selector, played on the ready presentation. The hands
        // follow the weapon through the ready IK, so the family grips (overhand support hand) and the framing stay
        // those of READY.
        if (kja_fpsuper::proc) {
            const unsigned a = kja_fpsuper::proc_action;
            const double pt = kja_fpsuper::proc_t;
            const Family pf = Family(kja_fpsuper::proc_family);
            auto ss = [](double x) {
                x = std::clamp(x, 0.0, 1.0);
                return x * x * (3 - 2 * x);
            };
            auto env = [&](double t, double in, double hold, double out) {
                return t < 0                 ? 0.0
                       : t < in              ? ss(t / in)
                       : t < in + hold       ? 1.0
                       : t < in + hold + out ? 1 - ss((t - in - hold) / out)
                                             : 0.0;
            };
            double spin = 0;
            if (a == kja_fpsuper::flourish && (pf == Family::pistol || pf == Family::dual)) {
                const double e =
                    env(pt, .15, .55, .3); // lift toward the centre while the weapon turns twice in the hand
                o.pos.y -= .02 * e;
                o.pos.x -= .03 * e;
                o.grip_pitch += 10 * deg * e;
                const double s = std::clamp((pt - .12) / .7, 0.0, 1.0);
                if (pt < .82) spin = -4 * pi * s * s * s * (s * (s * 6 - 15) + 10);
            } else if (a == kja_fpsuper::flourish && two_handed(pf) &&
                       (!kja_fpsuper::proc_clip || ((kja_fpsuper::flr_proc_mask >> (int(pf) - 1)) & 1u))) {
                const double e = env(pt, .35, .6, .45); // inspect: turn the side of the weapon toward the eye
                o.roll += 35 * deg * e;
                o.grip_yaw += 18 * deg * e;
                o.grip_pitch += 6 * deg * e;
                o.pos.x -= .03 * e;
                o.pos.y -= .025 * e;
                o.pos.z -= .04 * e;
            } else if (
                a == kja_fpsuper::overheat &&
                (kja_fpsuper::vent_proc ||
                 !kja_fpsuper::
                     proc_clip)) { // The vent plays on every overheat (dual included); the clip motion adds on top
                const double e = env(pt, .25, 1.25, .45); // vent: lowered, rolled, muzzle up, a short shake
                o.pos.y += .05 * e;
                o.roll -= 22 * deg * e;
                o.grip_pitch += 14 * deg * e;
                if (pt < 1.3) o.grip_yaw += .6 * deg * std::sin(2 * pi * 17 * pt) * e;
            }
            kja_fpsuper::spin = spin;
        }
        return o;
    }
};

// draw / holster / attack state (QW3) ----------------------------------------------------------------------------
// SUSPENDED: the gate dropped (pause, K2 GUI, FPCONT01 keep, an arms=0 / pose-cache frame, a droid) while a weapon was
// shown. Weight 0 (JA's own pose, no kick/recoil/converge) but the draw state is kept: the same loadout resumes exactly
// where it stopped (READY stays READY, an interrupted raise/lower continues), a loadout changed meanwhile (inventory)
// raises the new weapon from below at once.
enum class State : uint8_t { holstered, raising, ready, lowering, attack, suspended };
inline const char* state_name(State s) {
    static const char* n[] = {"HOLSTERED", "RAISING", "READY", "LOWERING", "ATTACK", "SUSPENDED"};
    return n[int(s) < 6 ? int(s) : 0];
}
struct Equip {
    Family family = Family::none;
    uint32_t right = 0, left = 0;
    bool operator==(const Equip& b) const { return family == b.family && right == b.right && left == b.left; }
    bool operator!=(const Equip& b) const { return !(*this == b); }
};
inline double ease_out_cubic(double t) {
    t = std::clamp(t, 0.0, 1.0);
    const double u = 1 - t;
    return 1 - u * u * u;
}
inline double ease_in_cubic(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * t;
}
struct Presenter {
    State base = State::holstered;
    Equip shown{};
    double t0 = 0, r_start = 0, r = 0;
    // Melee attack fade: f is the presentation share (1 = presented), fading to 0 on a swing.
    double f = 1, f_start = 1, f_t0 = 0;
    bool attacking = false, returning = false;
    double last_swing = -1, torso_since = -1;
    int32_t ready_anim = -1, stable_torso = -1, last_torso = -1;
    bool suspended = false;
    double suspend_at = 0;
    unsigned raises = 0, lowers = 0, attacks = 0, suspends = 0, resumes = 0, resume_swaps = 0;
    void reset() { *this = Presenter{}; }
    // Full drop to HOLSTERED, counters kept (third-person camera, layer off): the next first-person entry draws again.
    void drop() {
        Presenter k = *this;
        reset();
        raises = k.raises;
        lowers = k.lowers;
        attacks = k.attacks;
        suspends = k.suspends;
        resumes = k.resumes;
        resume_swaps = k.resume_swaps;
    }
    State state() const {
        return suspended && base != State::holstered              ? State::suspended
               : (attacking || returning) && base == State::ready ? State::attack
                                                                  : base;
    }
    double weight() const { return base == State::holstered || suspended ? 0 : std::clamp(f, 0.0, 1.0); }
    double raise() const { return r; }
    // The VFX01 SWING event of the player (the only swing trigger: a torso-anim change alone also happens when JA
    // starts or stops running, so it is used only to END the attack, on the torso anim that was stable before the
    // swing).
    void swing(double now) {
        if (!is_melee(shown.family) || base != State::ready || suspended) return;
        if (!attacking) {
            attacking = true;
            returning = false;
            f_start = f;
            f_t0 = now;
            ++attacks;
            ready_anim = stable_torso;
        }
        last_swing = now;
    }
    void step(bool gate, const Equip& want_in, int32_t torso_anim, double now, const Config& c) {
        if (!gate) {
            if (base != State::holstered && !suspended) {
                suspended = true;
                suspend_at = now;
                ++suspends;
                attacking = returning = false;
                f = 1;
            }
            return;
        }
        Equip want = want_in;
        if (!c.family_on(want.family)) want = Equip{};
        const auto& dual_timing = kja_fp9::config.family[unsigned(kja_fprun::Family::dual)];
        const double raise_s =
            shown.family == Family::dual ? std::max(.001, dual_timing.draw) : std::max(1, c.raise_ms) / 1000.0;
        const double lower_s =
            shown.family == Family::dual ? std::max(.001, dual_timing.holster) : std::max(1, c.lower_ms) / 1000.0;
        auto start_raise = [&](const Equip& e) {
            shown = e;
            base = State::raising;
            t0 = now;
            r_start = r;
            ++raises;
            f = 1;
            attacking = returning = false;
        };
        auto start_lower = [&]() {
            base = State::lowering;
            t0 = now;
            r_start = r;
            ++lowers;
        };
        if (suspended) {
            suspended = false;
            ++resumes;
            if (want !=
                shown) { // the loadout changed while hidden: draw the new weapon from below (or holster) at once
                ++resume_swaps;
                r = 0;
                if (presentable(want.family))
                    start_raise(want);
                else {
                    base = State::holstered;
                    shown = {};
                }
            } else if (now > suspend_at)
                t0 += now - suspend_at; // continue an interrupted raise/lower where it stopped
            torso_since = -1;           // the torso history restarts (JA kept animating while hidden)
        }
        switch (base) {
            case State::holstered:
                r = 0;
                if (presentable(want.family)) start_raise(want);
                break;
            case State::raising:
                if (want != shown) {
                    start_lower();
                    break;
                }
                r = r_start + (1 - r_start) * ease_out_cubic((now - t0) / raise_s);
                if (now - t0 >= raise_s) {
                    r = 1;
                    base = State::ready;
                    t0 = now;
                }
                break;
            case State::ready:
                if (want != shown) start_lower();
                break;
            case State::lowering:
                if (want == shown && presentable(want.family)) {
                    start_raise(want);
                    --raises;
                    break;
                } // swapped back: rise again
                r = r_start * (1 - ease_in_cubic((now - t0) / lower_s));
                if (now - t0 >= lower_s) {
                    r = 0;
                    if (presentable(want.family))
                        start_raise(want);
                    else {
                        base = State::holstered;
                        shown = {};
                    }
                }
                break;
            default: break;
        }
        if (base == State::raising && now == t0) r = r_start; // first frame of a raise
        // Melee attack fade (design ATTACK): a swing fades the layer out over attack_fade_ms; it returns over
        // attack_return_ms once JA's torso is back on the animation that was stable (>= 0.2 s) before the swing and the
        // last swing is 150 ms old, or 1.2 s after the last swing at the latest.
        if (torso_anim != last_torso || torso_since < 0) torso_since = now;
        if (!attacking && now - torso_since >= .2) stable_torso = torso_anim;
        last_torso = torso_anim;
        if (!is_melee(shown.family) || base != State::ready) {
            attacking = returning = false;
            f = 1;
            return;
        }
        const double fade_s = std::max(1, c.attack_fade_ms) / 1000.0, back_s = std::max(1, c.attack_return_ms) / 1000.0;
        if (attacking) {
            f = f_start * (1 - std::clamp((now - f_t0) / fade_s, 0.0, 1.0));
            const bool settled = now - last_swing >= .15 && (ready_anim < 0 || torso_anim == ready_anim);
            if (settled || now - last_swing >= 1.2) {
                attacking = false;
                returning = true;
                f_start = f;
                f_t0 = now;
            }
        } else if (returning) {
            f = f_start + (1 - f_start) * std::clamp((now - f_t0) / back_s, 0.0, 1.0);
            if (f >= 1) {
                f = 1;
                returning = false;
            }
        }
    }
};

// measured weapon axes -------------------------------------------------------------------------------------------
// Hand-local (limb END node) barrel/blade axis, weapon-up axis and the muzzle offset from the hand origin.
//   muzzle = barrel * bore_along + up * bore_up + cross(barrel, up) * bore_side (hand-local, metres)
// The weapon item's root attaches at the hand hook, so the bullethook's world frame gives the barrel in the hand frame.
//   method "hook": barrel = hook +Y, up = hook +Z, accepted only if the hook +Y is within hook_max_offset_deg of the
//                  hand->muzzle line and the muzzle is ahead of the hand (a body rbullet/lbullet or a foreign model whose
//                  hook frame is not barrel-aligned falls back).
struct Axis {
    bool valid = false;
    V barrel{}, up{}, muzzle{};
    double muzzle_m = 0, bore_along = 0, bore_up = 0, bore_side = 0, offset_deg = 0;
    char hook[16]{}, method[8]{};
};
constexpr double hook_max_offset_deg = 35; // principal axes are 90 deg apart: the nearest is unambiguous below 45 deg
inline bool rotation_finite(const kja_pose::T& t) {
    for (double v : t.r)
        if (!std::isfinite(v)) return false;
    return true;
}
inline bool measure_axis(const kja_pose::T& hand_world, V muzzle_world, const char* hook, Axis& out,
                         const kja_pose::T* hook_world = nullptr) {
    const V d = muzzle_world - hand_world.p;
    const double m = len(d);
    if (!finite(muzzle_world) || !finite(hand_world.p) || !rotation_finite(hand_world) || m < .03 || m > 1.2)
        return false;
    const kja_pose::T inv = kja_pose::inverse(hand_world);
    const V ml = kja_pose::rotate(inv, d), line = unit(ml);
    Axis a{};
    a.muzzle = ml;
    a.muzzle_m = m;
    if (hook_world && rotation_finite(*hook_world)) {
        const V b = unit(kja_pose::rotate(inv, kja_pose::rotate(*hook_world, V{0, 1, 0})));
        V u = kja_pose::rotate(inv, kja_pose::rotate(*hook_world, V{0, 0, 1}));
        u = u - b * dot(u, b);
        const double off = std::acos(std::clamp(dot(b, line), -1.0, 1.0));
        if (finite(b) && len(u) > .5 && off <= hook_max_offset_deg * deg) {
            u = unit(u);
            const double along = dot(ml, b), up_c = dot(ml, u), side_c = dot(ml, cross(b, u));
            if (along > .02 && up_c > -.02) {
                a.barrel = b;
                a.up = u;
                a.bore_along = along;
                a.bore_up = up_c;
                a.bore_side = side_c;
                a.offset_deg = off / deg;
                strcpy_s(a.method, "hook");
            }
        }
    }
    if (!a.method[0]) {
        V u = kja_pose::rotate(inv, V{0, 0, 1});
        u = u - line * dot(u, line);
        if (len(u) < .2) return false; // barrel nearly vertical: no usable up reference
        a.barrel = line;
        a.up = unit(u);
        a.bore_along = m;
        strcpy_s(a.method, "line");
    }
    a.valid = true;
    if (hook) {
        strncpy_s(a.hook, sizeof(a.hook), hook, _TRUNCATE);
    }
    out = a;
    return true;
}
// A weapon node one frame behind the hand shifts a sample by the hand's own per-frame motion, so a still hand makes
// that lag harmless and agreement proves it.
struct AxisSampler {
    static constexpr double still_m = .003, still_deg = 1.0, agree_m = .003, agree_deg = .5;
    bool have = false;
    uint32_t frame = 0;
    kja_pose::T hand{};
    Axis last{};
    unsigned samples = 0, moving = 0, disagree = 0;
    void reset() { *this = AxisSampler{}; }
    void miss() { have = false; }
    static double turn(const kja_pose::T& a, const kja_pose::T& b) {
        const kja_pose::T r = kja_pose::mul(kja_pose::inverse(a), b);
        return std::acos(std::clamp((r.r[0] + r.r[4] + r.r[8] - 1) * .5, -1.0, 1.0));
    }
    bool feed(uint32_t f, const kja_pose::T& hand_world, const Axis& sample, Axis& accepted) {
        ++samples;
        bool ok = false;
        if (have && f == frame + 1 && sample.valid && last.valid) {
            if (len(hand_world.p - hand.p) > still_m || turn(hand, hand_world) > still_deg * deg)
                ++moving;
            else if (std::acos(std::clamp(dot(sample.barrel, last.barrel), -1.0, 1.0)) > agree_deg * deg ||
                     len(sample.muzzle - last.muzzle) > agree_m || strcmp(sample.method, last.method))
                ++disagree;
            else {
                accepted = sample;
                ok = true;
            }
        }
        have = sample.valid;
        frame = f;
        hand = hand_world;
        last = sample;
        return ok;
    }
};

// solver ---------------------------------------------------------------------------------------------------------
struct ArmTarget {
    bool use = false, rotate = false;
    V root{}, hand{}, hint{}, aim{}, aim_up{};
    kja_pose::ArmAuthored auth{};
};
struct Solve {
    ArmTarget arm[2]; // [0] left, [1] right; WORLD space
    double weight = 0, reach = 0, stretch[2]{};
    double aim_grip_z = 0;                             // FREELOOK02 stable hand depth for species/heavy lowering
    V grip_cam{}, muzzle_cam{}, off_cam{}, root_cam{}; // probe, camera space (right hand)
    V off_barrel{}, off_up{};
    bool off_axes = false; // Support-hand rotation axes (hand-local)
    double grip_ndc[2]{}, muzzle_ndc[2]{};
    bool muzzle_ok = false, grip_ok = false;
    V barrel_cam{}; // right-hand aim direction, camera space
};
// Direction d (camera space) rotated "muzzle up" by a about the camera right axis (x).
inline V pitch_up(V d, double a) {
    const double c = std::cos(a), s = std::sin(a);
    return {d.x, d.y * c - d.z * s, d.y * s + d.z * c};
}
// Yaw left by a about the camera up axis.
inline V yaw_left(V d, double a) {
    const double c = std::cos(a), s = std::sin(a);
    return {d.x * c - d.z * s, d.y, d.x * s + d.z * c};
}
// Melee: the blade direction whose tip (blade_m from the grip) lies on the NDC ray (tip_x, tip_y).
inline V melee_dir(V g, double tip_x, double tip_y, double tan_h, double tan_v, double blade_m) {
    const V r = unit(V{tip_x * tan_h, -tip_y * tan_v, 1});
    const double rg = dot(r, g), disc = rg * rg - dot(g, g) + blade_m * blade_m;
    const double t = disc > 0 ? rg + std::sqrt(disc) : std::max(rg, 0.0) + blade_m;
    return unit(r * t - g);
}
// The weapon up in camera space: view up (0,-1,0) made orthogonal to d, then rolled about d by roll (rad; > 0 tilts the
// weapon's top to the right as seen by the player, because camera space (right, down, forward) is right handed).
inline V weapon_up(V d, double roll) {
    V u = V{0, -1, 0};
    u = u - d * dot(u, d);
    if (len(u) < 1e-6) u = V{0, 0, -1} - d * dot(V{0, 0, -1}, d);
    return rot(unit(u), d, roll);
}
inline void solve(const Config& c, Family f, double raise_level, double weight, const Camera& cam, double tan_h,
                  double tan_v, const Offsets& m, const Axis axes[2], Solve& out, double arm_m = 0) {
    out = Solve{};
    out.weight = weight;
    if (!(weight > 0) || !presentable(f) || !valid(cam)) {
        out.weight = 0;
        return;
    }
    const bool two = two_handed(f), dual = f == Family::dual, melee = is_melee(f);
    const double k = 1 - std::clamp(raise_level, 0.0, 1.0);
    const V drop{0, c.raise_drop_m * k, 0};
    const double raise_pitch = -c.raise_pitch_deg * deg * k;
    const V aim_point{0, 0, std::max(1.0, c.converge_m)};
    const V contact_shift{0, 0, c.contact_forward_m[int(f)]};
    const int fi = int(f);
    // Species scale about the eye (targets authored for ref_arm_m), contact-shoulder switch, per-family rows.
    const double ref_m = c.ref_arm_fam[fi] > 0 ? c.ref_arm_fam[fi] : c.ref_arm_m;
    const double sc = ref_m > 0 && arm_m > 0 ? std::clamp(arm_m / ref_m, .8, 1.3) : 1.0;
    const V sh = (c.has_root_r[fi]     ? c.root_r[fi]
                  : c.contact_shoulder ? (two ? c.shoulder_2h : c.shoulder_1h) + contact_shift +
                                             V{0, c.contact_forward_m[int(f)] * .5, 0}
                                       // Keep the shoulder cut below the gameplay frame.
                                       : (two ? c.shoulder_2h : c.shoulder_1h)) *
                 sc;
    // Rigid look sway about the eye.
    auto sway = [&](V p) { return yaw_left(pitch_up(p, m.eye_pitch), m.eye_yaw); };
    const double cant = c.cant_deg * deg;
    // One weapon hand: grip g, aim direction d (camera space, before sway). Fixed point on d = unit(P - (g + U*bore_up
    // + S*bore_side)), U = weapon_up(d, roll), S = cross(d, U); the offset is ~0.08 m against converge_m >= 2 m, so 4
    // passes settle far below 1e-6 rad. Line-method axes have no offset.
    auto weapon = [&](V g0, double side_sign, double roll, const Axis& ax, V& g, V& d) {
        g = g0 * sc + m.pos + drop;
        V aim = melee ? melee_dir(g, c.melee_tip_x * side_sign, c.melee_tip_y, tan_h, tan_v, c.melee_blade_m)
                      : unit(aim_point - g);
        if (!melee && ax.valid && (ax.bore_up != 0 || ax.bore_side != 0))
            for (int i = 0; i < 4; ++i) {
                const V U = weapon_up(aim, roll), S = cross(aim, U);
                aim = unit(aim_point - (g + U * ax.bore_up + S * ax.bore_side));
            }
        aim = yaw_left(pitch_up(aim, m.grip_pitch + m.recoil_up + raise_pitch), m.grip_yaw);
        g = g - aim * m.recoil_back;
        g = sway(g);
        d = unit(sway(aim));
    };
    double roll_r = -cant + m.roll;
    const double roll_l =
        cant +
        m.roll; // roll_r may follow the clip weapon motion; // WOOKFP01 shares mutable roll; clip motion retained
    V g_r{}, d_r{};
    weapon(c.grip[int(f)] + contact_shift, 1, roll_r, axes[1], g_r, d_r);
    if (c.has_weapon_frame[fi] && !melee) { // Camera-authored READY barrel/up; preserve existing motion layers.
        const V d0 = d_r;
        auto motion_dir = [&](V v) {
            return sway(yaw_left(pitch_up(v, m.grip_pitch + m.recoil_up + raise_pitch), m.grip_yaw));
        };
        const V d = unit(motion_dir(c.aim_cam[fi]));
        V u = motion_dir(c.up_cam[fi]);
        u = u - d * dot(u, d);
        if (len(d) > .5 && len(u) > .5) {
            d_r = d;
            u = rot(unit(u), d_r, m.roll);
            const V u0 = weapon_up(d_r, 0);
            roll_r = std::atan2(dot(cross(u0, u), d_r), dot(u0, u));
            g_r = g_r + (d0 - d_r) * m.recoil_back;
        }
    }
    // Proc mode, the authored clip moves the WEAPON: its right-hand motion since the settled reference (hand-local,
    // measured by the pose cache) is applied to the right weapon hand in the weapon frame; the support hand follows the
    // weapon below.
    const V cf15_g0 = g_r, cf15_d0 = d_r, cf15_u0 = weapon_up(d_r, roll_r),
            cf15_s0 = cross(d_r, weapon_up(d_r, roll_r));
    bool cf15 = false;
    if (kja_fpsuper::proc && kja_fpsuper::proc_clip && kja_fpsuper::delta_ok && axes[1].valid && !dual && !melee) {
        const unsigned pa = kja_fpsuper::proc_action;
        const double k =
            (pa == kja_fpsuper::idle                               ? kja_fpsuper::motion_idle
             : (pa == kja_fpsuper::walk || pa == kja_fpsuper::run) ? kja_fpsuper::motion_move
             : pa == kja_fpsuper::overheat                         ? 1.0
             : pa == kja_fpsuper::flourish && fi >= 1 && !((kja_fpsuper::flr_proc_mask >> (fi - 1)) & 1u) ? 1.0
                                                                                                          : 0.0) *
            ((pa == kja_fpsuper::overheat || pa == kja_fpsuper::flourish) ? kja_fpsuper::delta_gain
                                                                          : 1.0); // fp_super_delta_gain
        if (k > 0) {
            const V Bl = unit(axes[1].barrel);
            const V Ul = unit(axes[1].up - Bl * dot(axes[1].up, Bl));
            const V Nl = cross(Bl, Ul);
            auto Rv = [&](V v) { return cf15_d0 * dot(Bl, v) + cf15_u0 * dot(Ul, v) + cf15_s0 * dot(Nl, v); };
            kja_pose::T D{};
            for (int i = 0; i < 9; ++i) D.r[i] = kja_fpsuper::delta_r[i];
            D.p = V{kja_fpsuper::delta_p[0], kja_fpsuper::delta_p[1], kja_fpsuper::delta_p[2]};
            float q[4];
            kja_pose::to_quat(D, q);
            if (q[3] < 0)
                for (float& x : q) x = -x;
            const double half = std::acos(std::clamp(double(q[3]), -1.0, 1.0)), sn = std::sin(half);
            kja_pose::T Ds = kja_pose::quaternion(0, 0, 0, 1);
            if (sn > 1e-9) Ds = kja_pose::axis_angle(V{q[0] / sn, q[1] / sn, q[2] / sn}, 2 * half * k);
            const V nd = unit(Rv(kja_pose::rotate(Ds, Bl))), nu = unit(Rv(kja_pose::rotate(Ds, Ul))),
                    ng = g_r + Rv(D.p * k);
            if (finite(nd) && finite(nu) && finite(ng)) {
                const V u0 = weapon_up(nd, 0);
                kja_fpsuper::delta_peak_deg =
                    std::max(kja_fpsuper::delta_peak_deg, 2 * half * k / deg); // Logged when the action ends
                kja_fpsuper::delta_peak_cm = std::max(kja_fpsuper::delta_peak_cm, 100 * std::sqrt(dot(D.p, D.p)) * k);
                g_r = ng;
                d_r = nd;
                roll_r = std::atan2(dot(cross(u0, nu), nd), dot(u0, nu));
                cf15 = true;
            }
        }
    }
    auto fill = [&](int side, V root, V hand, V aim, bool rotate_hand, double roll, const V* elbow = nullptr) {
        const double out_sign = side ? 1 : -1;
        ArmTarget& a = out.arm[side];
        a.use = true;
        const V hint = elbow ? *elbow : (root + hand) * .5 + V{.08 * out_sign, .15, 0};
        a.root = to_world(cam, root);
        a.hand = to_world(cam, hand);
        a.hint = to_world(cam, hint);
        if (rotate_hand && (axes[side].valid || (side == 0 && out.off_axes))) {
            a.rotate = true;
            a.aim = unit(dir_world(cam, aim));
            a.aim_up = unit(dir_world(cam, weapon_up(aim, roll)));
        }
    };
    const V er = c.elbow_r[fi] * sc, el = c.elbow_l[fi] * sc;
    fill(1, sh, g_r, d_r, true, roll_r, c.has_elbow_r[fi] ? &er : nullptr);
    // Authored rows -> world rotations (camera basis right=-left, down=-up, forward=fwd)
    auto authored = [&](int side) {
        const auto& src = c.authored[fi][side];
        auto& dst = out.arm[side].auth;
        dst = src;
        if (!src.valid || !src.roll) return;
        kja_pose::T B{};
        const V cx = dir_world(cam, V{1, 0, 0}), cy = dir_world(cam, V{0, 1, 0}), cz = dir_world(cam, V{0, 0, 1});
        B.r[0] = cx.x;
        B.r[3] = cx.y;
        B.r[6] = cx.z;
        B.r[1] = cy.x;
        B.r[4] = cy.y;
        B.r[7] = cy.z;
        B.r[2] = cz.x;
        B.r[5] = cz.y;
        B.r[8] = cz.z;
        B.p = {};
        dst.bicep = kja_pose::mul(B, src.bicep);
        dst.forearm = kja_pose::mul(B, src.forearm);
        dst.bicep.p = {};
        dst.forearm.p = {};
    };
    if (dual) {
        V gl0 = c.grip[int(f)];
        gl0.x = -gl0.x;
        V g_l{}, d_l{};
        weapon(gl0, -1, roll_l, axes[0], g_l, d_l);
        fill(0, (c.has_root_l[fi] ? c.root_l[fi] : V{-c.shoulder_1h.x, c.shoulder_1h.y, c.shoulder_1h.z}) * sc, g_l,
             d_l, true, roll_l, c.has_elbow_l[fi] ? &el : nullptr);
    } else if (two) {
        V off = f == Family::melee2h ? g_r - d_r * c.staff_offhand_m
                                     : g_r + d_r * c.foregrip[int(f)] - weapon_up(d_r, roll_r) * c.offhand_drop_m;
        if (c.has_offhand[fi]) off = c.offhand[fi] * sc + m.pos + drop; // Absolute off-hand row (moves with bob/raise)
        if (cf15 && c.has_offhand[fi]) {
            const V v = off - cf15_g0, u1 = weapon_up(d_r, roll_r); // The absolute support hand rides with the weapon
            off = g_r + d_r * dot(v, cf15_d0) + u1 * dot(v, cf15_u0) + cross(d_r, u1) * dot(v, cf15_s0);
        }
        out.off_cam = off;
        if (c.has_offhand_axes[fi]) {
            out.off_axes = true;
            out.off_barrel = c.offhand_barrel[fi];
            out.off_up = c.offhand_up[fi];
        }
        fill(0, c.has_root_l[fi] ? c.root_l[fi] * sc : V{c.left_shoulder_2h_x * sc, sh.y, sh.z}, off, d_r, out.off_axes,
             roll_r, c.has_elbow_l[fi] ? &el : nullptr);
    } else if (f == Family::pistol && c.pistol_offhand) { // Free arm locked low behind the frame (no run swing)
        const V pr = c.pistol_off_root * sc, ph = c.pistol_off_hand * sc, pe = c.pistol_off_elbow * sc;
        fill(0, pr, ph, V{0, 0, 1}, false, 0, &pe);
    }
    for (int sd = 0; sd < 2; ++sd)
        if (out.arm[sd].use) authored(sd);
    out.reach = std::clamp(c.reach_pct, 50.0, 99.9) / 100;
    if (two) out.stretch[0] = out.stretch[1] = std::clamp(c.stretch_pct, 0.0, 50.0) / 100;
    out.grip_cam = g_r;
    out.root_cam = sh;
    out.barrel_cam = d_r;
    out.grip_ok = ndc(g_r, tan_h, tan_v, out.grip_ndc[0], out.grip_ndc[1]);
    if (axes[1].valid) { // the muzzle as the pose seam places it (hand + R * muzzle_local, R: barrel -> d, up -> U)
        const double along = axes[1].bore_along > 0 ? axes[1].bore_along : axes[1].muzzle_m;
        const V U = weapon_up(d_r, roll_r), S = cross(d_r, U);
        out.muzzle_cam = g_r + d_r * along + U * axes[1].bore_up + S * axes[1].bore_side;
        out.muzzle_ok = ndc(out.muzzle_cam, tan_h, tan_v, out.muzzle_ndc[0], out.muzzle_ndc[1]);
    }
}
// To the pose seam (still WORLD space; Runtime::skin converts to map space).
inline void to_override(const Solve& s, const Axis axes[2], kja_pose::ArmOverride& o) {
    o = kja_pose::ArmOverride{};
    o.weight = s.weight;
    o.reach = s.reach;
    for (int i = 0; i < 2; ++i) {
        const auto& a = s.arm[i];
        if (!a.use) continue;
        o.use[i] = true;
        o.root[i] = a.root;
        o.hand[i] = a.hand;
        o.hint[i] = a.hint;
        o.stretch[i] = s.stretch[i];
        o.authored[i] = a.auth;
        if (a.rotate && axes[i].valid) {
            o.rotate[i] = true;
            o.barrel[i] = axes[i].barrel;
            o.up[i] = axes[i].up;
            o.aim[i] = a.aim;
            o.aim_up[i] = a.aim_up;
        } else if (a.rotate && i == 0 && s.off_axes) {
            o.rotate[0] = true;
            o.barrel[0] = s.off_barrel;
            o.up[0] = s.off_up;
            o.aim[0] = a.aim;
            o.aim_up[0] = a.aim_up;
        }
    }
}

// bolt convergence (QW4 muzzle readability) ----------------------------------------------------------------------
// Re-aim the VISUAL velocity from the presented muzzle at ja_origin + unit(v) * converge_m, keeping the speed. Offset
// is the muzzle-minus-JA-origin vector that later positions fade out over converge_m of JA travel. JA's impacts are
// unchanged.
inline bool converge_velocity(V ja_origin, V muzzle, V& velocity, double converge_m, V& offset) {
    const double speed = len(velocity);
    if (!(speed > 1e-3) || !(converge_m > .5) || !finite(ja_origin) || !finite(muzzle) || !finite(velocity))
        return false;
    const V target = ja_origin + unit(velocity) * converge_m, d = target - muzzle;
    if (len(d) < 1e-3) return false;
    velocity = unit(d) * speed;
    offset = muzzle - ja_origin;
    return true;
}
inline V converge_position(V ja_pos, V ja_origin, V offset, double converge_m) {
    if (!(converge_m > .5)) return ja_pos;
    const double f = std::max(0.0, 1 - len(ja_pos - ja_origin) / converge_m);
    return ja_pos + offset * f;
}

// per-frame runtime ----------------------------------------------------------------------------------------------
struct Input {
    bool gate = false; // live FP, JA owner, pose lease, arms path qualified, no GUI/keep, not a droid
    uint32_t right_class = 0, left_class = 0, right_object = 0, left_object = 0;
    Camera cam{}; // actual rendered look (unkicked)
    Camera aim{};
    bool body_aim = false; // FREELOOK02 world weapon targets remain on JA aim
    V velocity{};
    bool on_ground = true;
    int32_t torso_anim = -1;
    double vfov_deg = 0, aspect = 0, now = 0, units_per_m = 36;
    uint32_t frame = 0;
    // Without them ([kja] vfx01=0, a VFX01 fault) a presented blade would hide JA's FP swings, so melee families do not
    // present at all.
    bool swing_events = true;
    bool drawn = true, paused = false, stationary = false;
    uint64_t owner = 0, flourish_request = 0;
};
struct Runtime {
    Config cfg;
    Presenter pres;
    Motion motion;
    Axis axis[2];
    uint32_t axis_object[2]{};
    unsigned axis_tries[2]{};
    AxisSampler sampler[2];
    Offsets off{};
    Solve solve_out{};
    Camera view{}, aim_view{};
    Family family = Family::none;
    uint32_t frame = 0xffffffffu;
    double last_now = -1;
    bool presenting = false, melee_blocked = false;
    unsigned frames = 0, shots = 0, swings = 0, converged = 0;
    double arm_m = 0; // Right arm length of the posed body (the bridge sets it before update)
    kja_fp10::Flourish body_flourish;
    bool fired_pending = false;
    uint32_t updated_frame = 0xffffffffu;
    void reset_axes() {
        for (int i = 0; i < 2; ++i) {
            axis[i] = {};
            axis_object[i] = 0;
            axis_tries[i] = 0;
            sampler[i].reset();
        }
    }
    // Third-person camera / layer off: everything back to HOLSTERED at once (no stale kick, recoil or converge).
    void drop(uint32_t f) {
        pres.drop();
        motion.reset();
        off = {};
        solve_out = Solve{};
        presenting = false;
        frame = f;
        body_flourish.reset();
        fired_pending = false;
        updated_frame = 0xffffffffu;
    }
    // The hand object the axis belongs to (0 = none needed): ranged families measure every weapon hand.
    uint32_t axis_wanted(int side, const Input& in) const {
        if (!ranged(family)) return 0;
        if (side == 1) return in.right_object;
        return family == Family::dual ? in.left_object : 0;
    }
    void update(const Input& in) {
        if (updated_frame == in.frame) return;
        updated_frame = in.frame;
        ++frames;
        const Family f = family_of(in.right_class, in.left_class);
        family = f;
        double dt = last_now < 0 ? 0 : in.now - last_now;
        if (!(dt >= 0) || dt > .1) dt = dt > .1 ? .1 : 0;
        last_now = in.now;
        Equip e{f, in.right_object, in.left_object};
        if (!in.drawn) e = {}; // Native holster is authoritative even while items remain equipped.
        melee_blocked = is_melee(f) && !in.swing_events && cfg.family_on(f);
        if (melee_blocked)
            e = Equip{}; // no SWING events: never hold a blade in front of JA's swings (lowers / holsters)
        pres.step(in.gate && cfg.enabled, e, in.torso_anim, in.now, cfg);
        for (int s = 0; s < 2; ++s) {
            const uint32_t want = axis_wanted(s, in);
            if (want != axis_object[s]) {
                axis[s] = {};
                axis_object[s] = want;
                axis_tries[s] = 0;
                sampler[s].reset();
            }
        }
        if (is_melee(f) && len(cfg.melee_axis) > 1e-6) { // configured melee blade axes (no hook to measure)
            Axis a{};
            a.barrel = unit(cfg.melee_axis);
            const V u = cfg.melee_up - a.barrel * dot(cfg.melee_up, a.barrel);
            if (len(u) > 1e-6) {
                a.valid = true;
                a.up = unit(u);
                a.muzzle_m = a.bore_along = cfg.melee_blade_m;
                a.muzzle = a.barrel * a.bore_along;
                strcpy_s(a.hook, "ini");
                strcpy_s(a.method, "ini");
            }
            axis[1] = a;
        }
        const double w = pres.weight();
        presenting = w > 0;
        if (!presenting) {
            motion.reset();
            body_flourish.reset();
            fired_pending = false;
            off = {};
            view = aim_view = in.cam;
            solve_out = Solve{};
            frame = in.frame;
            return;
        }
        const Camera& target = in.body_aim ? in.aim : in.cam;
        const V fwd = target.fwd;
        const double yaw = std::atan2(fwd.y, fwd.x), pitch = std::asin(std::clamp(fwd.z, -1.0, 1.0));
        const double speed = std::sqrt(in.velocity.x * in.velocity.x + in.velocity.y * in.velocity.y);
        off = motion.step(dt, in.now, yaw, pitch, speed, in.velocity.z, in.on_ground, in.units_per_m, cfg.motion_pct,
                          cfg.camera_motion_pct);
        // Reuse FP10 contact-group keys on the body path; no second recoil owner.
        kja_fp10::Input fi{};
        fi.owner = in.owner;
        fi.frame = in.frame;
        fi.request = in.flourish_request;
        fi.dt = dt;
        fi.family = f == Family::dual                               ? kja_fprun::Family::dual
                    : f == Family::pistol                           ? kja_fprun::Family::single
                    : (f == Family::heavy || f == Family::repeater) ? kja_fprun::Family::heavy
                                                                    : kja_fprun::Family::rifle;
        fi.visible = in.gate && ranged(f);
        fi.drawn = in.drawn;
        fi.paused = in.paused;
        fi.stationary = in.stationary;
        fi.quiet = in.stationary;
        fi.fired = fired_pending;
        fi.ready = pres.state() == State::ready;
        fi.busy = !in.gate;
        if (kja_fpbodyanim::owns_handling) fi.visible = false; // FPBODYANIM owns these named handling samples
        const auto flourish = body_flourish.step(fi);
        fired_pending = false;
        off.pos = off.pos + V{flourish.x, -flourish.y, -flourish.z};
        off.grip_pitch += flourish.pitch * deg;
        off.roll += flourish.roll * deg;
        view = kicked(in.cam, off.cam_pitch, off.cam_roll);
        aim_view = kicked(target, off.cam_pitch, off.cam_roll);
        const double tan_v = std::tan(std::clamp(in.vfov_deg, 10.0, 160.0) * deg * .5),
                     tan_h = tan_v * (in.aspect > 0 ? in.aspect : 16.0 / 9);
        solve(cfg, pres.shown.family, pres.raise(), w, aim_view, tan_h, tan_v, off, axis, solve_out, arm_m);
        solve_out.aim_grip_z = solve_out.grip_cam.z;
        if (in.body_aim) {
            solve_out.grip_cam = to_cam(view, to_world(aim_view, solve_out.grip_cam));
            solve_out.muzzle_cam = to_cam(view, to_world(aim_view, solve_out.muzzle_cam));
            solve_out.root_cam = to_cam(view, to_world(aim_view, solve_out.root_cam));
            solve_out.grip_ok = ndc(solve_out.grip_cam, tan_h, tan_v, solve_out.grip_ndc[0], solve_out.grip_ndc[1]);
            solve_out.muzzle_ok =
                ndc(solve_out.muzzle_cam, tan_h, tan_v, solve_out.muzzle_ndc[0], solve_out.muzzle_ndc[1]);
        }
        frame = in.frame;
    }
    // A player FIRE event (VFX01 blaster02_fire chain): recoil of the presented family.
    void shot() {
        if (!presenting || !ranged(pres.shown.family)) return;
        ++shots;
        fired_pending = true;
        motion.shot(pres.shown.family);
    }
    void swing(double now) {
        ++swings;
        pres.swing(now);
    }
    bool converge_on() const { return presenting && cfg.bolt_converge && ranged(pres.shown.family); }
};

// gate reasons -----------------------------------------------------------------------------
// Why the layer is not live this frame, first failing condition of the bridge's fpweap02_gate. Logged with the state so
// a live run can tell an arms=0 body (never presents, by design: no floating weapon) from a pause/GUI suspension.
enum class Gate : uint8_t {
    ok,
    layer_off,
    not_first_person,
    not_live,
    paused_or_gui,
    pose,
    arms0,
    arms_stale,
    keep,
    droid,
    equipment,
    camera
};
inline const char* gate_name(Gate g) {
    static const char* n[] = {"ok",        "layer_off", "not_first_person", "not_live", "paused_or_gui",
                              "pose",      "arms0",     "arms_stale",       "keep",     "droid",
                              "equipment", "camera"};
    return n[int(g) < 12 ? int(g) : 0];
}

// first-person HUD stack -----------------------------------------------------------------
// This is the stack hud_target_FPV01_v003.h main_render draws, in order, so the bridge logs it from live state on every
// change: when kja_fpv01::wants_hud holds -> [DROIDEYE01 underlay] -> native draw with its contents block suppressed
// (feedback only) -> HUD04 minimal subset (or FPV01's contents-suppressed button copy) -> overlay chain (FPV01
// crosshair + HUD03 Force selector). The JKA HUD is never a layer: JA's window is hidden and nothing of JA's is
// composited. FPWEAP02 takes no input here because it adds no HUD element (the weapon is a body pose).
enum class HudLayer : uint8_t { droid_optics, native_feedback, hud04_subset, fpv01_button_copy, overlay, native_full };
struct HudStack {
    HudLayer layer[5]{};
    int count = 0;
    bool minimal = false;
};
inline HudStack fp_hud_stack(bool wants_hud, bool hud04_subset, bool underlay, bool overlay) {
    HudStack s;
    if (!wants_hud) {
        s.layer[s.count++] = HudLayer::native_full;
        if (overlay) s.layer[s.count++] = HudLayer::overlay;
        return s;
    }
    if (underlay) s.layer[s.count++] = HudLayer::droid_optics;
    s.layer[s.count++] = HudLayer::native_feedback;
    s.layer[s.count++] = hud04_subset ? HudLayer::hud04_subset : HudLayer::fpv01_button_copy;
    if (overlay) s.layer[s.count++] = HudLayer::overlay;
    s.minimal = true;
    return s;
}
inline const char* hud_layer_name(HudLayer l) {
    static const char* n[] = {"droid_optics",      "native_feedback", "hud04_subset",
                              "fpv01_button_copy", "overlay",         "native_full"};
    return n[int(l) < 6 ? int(l) : 5];
}
inline void hud_stack_text(const HudStack& s, char* out, size_t n) {
    if (!out || !n) return;
    out[0] = 0;
    for (int i = 0; i < s.count; ++i) {
        if (i) strncat_s(out, n, ">", _TRUNCATE);
        strncat_s(out, n, hud_layer_name(s.layer[i]), _TRUNCATE);
    }
}
}
