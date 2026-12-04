// GPL-2.0-only. FPV05 (c007 F4): first-person eye at the face, inside CAM01.
// Included by kja_game.cpp right AFTER kja_camera_CAM01_v001.h. KJA_PublishView
// calls KJA_FpEyeBeginFPV05 immediately before CameraExportCAM01(out) and
// KJA_FpEyeEndFPV05 immediately after it.
//
// Live first person: the offset is added to the desired point and CAM01's own
// swept cube (unchanged code) clamps it in CameraExportCAM01.
// Frozen first person (pause; CAM01 returns early there): the offset point is
// clamped HERE with CAM01's own tracer and CAM01's first-person arithmetic
// (kja_fpv05_eye::clamp_cam01), so a pause never pops the eye back to the
// body axis and never exports an unswept point. A solid result keeps the old
// unmodified eye.
// Everything else exports exactly what it did: third person, Classic, follow
// (dialogue/cutscene), script holds, out-of-range entity snapshots and the
// play-droid body. JA's own view (cg.refdef), aim and traces never change:
// only the eye published to K2 moves.
//
// Tuning (JA cvars, not archived; the K2 console sets them live with
// "kja exec set kja_fp_eye_forward_cm 12"):
//   kja_fp_eye_forward_cm  default 10, clamp 0..12 (0 = c006 body-axis eye)
//   kja_fp_eye_up_cm       default 2,  clamp 0..3
//   kja_fp_eye_facing      0 = horizontal view facing (default), 1 = legs yaw
#include "kja_fp_eye_core_FPV05_v001.h"
#include "kja_fp_eye_core_SABERFP03_v001.h"
struct FpEyeFPV05 { bool applied = false, paused = false; kja_vec3 desired = {0, 0, 0}; kja_fpv05_eye::Settings settings;
    bool neck = false, neck_live = false; float neck_cm = 0, neck_weight = 0, swing_deg = 0; kja_vec3 pivot = {0, 0, 0}; }; // SABERFP03
static cvar_t* fpEyeForwardFPV05 = nullptr;
static cvar_t* fpEyeUpFPV05 = nullptr;
static cvar_t* fpEyeFacingFPV05 = nullptr;
static kja_fpv05_eye::Settings FpEyeSettingsFPV05() {
    if (!fpEyeForwardFPV05) fpEyeForwardFPV05 = gi.cvar("kja_fp_eye_forward_cm", "10", 0);
    if (!fpEyeUpFPV05) fpEyeUpFPV05 = gi.cvar("kja_fp_eye_up_cm", "2", 0);
    if (!fpEyeFacingFPV05) fpEyeFacingFPV05 = gi.cvar("kja_fp_eye_facing", "0", 0);
    return kja_fpv05_eye::sanitize(fpEyeForwardFPV05 ? fpEyeForwardFPV05->value : kja_fpv05_eye::default_forward_cm,
        fpEyeUpFPV05 ? fpEyeUpFPV05->value : kja_fpv05_eye::default_up_cm,
        fpEyeFacingFPV05 ? fpEyeFacingFPV05->integer : 0);
}
// SABERFP03 v001 (Claude 2026-11-12): saber first person rides the eye on the animated base of the neck and swings it
// about that point with the view pitch (kja_fp_eye_core_SABERFP03_v001.h). JA cvars, not archived. The K2 bridge sets
// kja_fp_eye_neck_cm for blade wields only; 0 = off = the FPV05 eye, exactly as before. Live tuning from the K2 console,
// for example "kja exec set kja_fp_eye_follow_pct 0".
//   kja_fp_eye_neck_cm        default 0,   clamp 0..25   eye above the neck pivot; 0 switches SABERFP03 off
//   kja_fp_eye_neck_up_cm     default 0,   clamp -15..15 trim of the pivot against JA's cervical joint
//   kja_fp_eye_follow_pct     default 100, clamp 0..100  0 = pivot under JA's own eye, 100 = pivot on the animated neck
//   kja_fp_eye_pivot_max_deg  default 80,  clamp 0..89   largest look-down pitch that swings the eye
//   kja_fp_eye_half_ms        default 50,  clamp 0..250  neck position half-life
//   kja_fp_eye_lag_cm         default 2,   clamp 0..5    largest distance of the smoothed neck from the real one
//   kja_fp_eye_neck_acrobatic default 0                  1 = follow the neck in flips, rolls and wall moves too
bool KJA_PoseNeckSABERFP03(float p_m[3], uint32_t& frame); // kja_pose.cpp: last published cervical joint, actor-local metres
static kja_saberfp03_eye::State fpEyeNeckStateSABERFP03;
static kja_saberfp03_eye::Offset FpEyeNeckSABERFP03(const kja_ja_block& out, bool paused, FpEyeFPV05& r) {
    static cvar_t *neck = nullptr, *trim = nullptr, *follow = nullptr, *maxDeg = nullptr, *half = nullptr, *lag = nullptr, *acrobatic = nullptr;
    if (!neck) neck = gi.cvar("kja_fp_eye_neck_cm", "0", 0);
    if (!trim) trim = gi.cvar("kja_fp_eye_neck_up_cm", "0", 0);
    if (!follow) follow = gi.cvar("kja_fp_eye_follow_pct", "100", 0);
    if (!maxDeg) maxDeg = gi.cvar("kja_fp_eye_pivot_max_deg", "80", 0);
    if (!half) half = gi.cvar("kja_fp_eye_half_ms", "50", 0);
    if (!lag) lag = gi.cvar("kja_fp_eye_lag_cm", "2", 0);
    if (!acrobatic) acrobatic = gi.cvar("kja_fp_eye_neck_acrobatic", "0", 0);
    kja_saberfp03_eye::Settings s;
    s.neck_cm = neck ? neck->value : 0; s.neck_up_cm = trim ? trim->value : 0; s.follow = follow ? follow->value * .01f : 1;
    s.max_deg = maxDeg ? maxDeg->value : 80; s.half_ms = half ? half->value : 50; s.lag_cm = lag ? lag->value : 2;
    r.neck_cm = kja_saberfp03_eye::sanitize(s).neck_cm;
    kja_saberfp03_eye::Input in;
    float p[3] = {0, 0, 0}; uint32_t at = 0;
    // The pose is extracted after the view is published, so this is the previous frame's joint, in that frame's
    // actor-local axes; it is applied to the current feet and legs yaw.
    // Flips, rolls and wall moves swing the neck through big arcs: the pivot eases back to the body axis there (the 13g eye).
    const bool acro = (out.flags & (KJA_JA_ACROBATIC | KJA_JA_WALL_MOVE)) != 0 && !(acrobatic && acrobatic->integer);
    if (!acro && KJA_PoseNeckSABERFP03(p, at) && uint32_t(out.frame - at) <= 2u) { in.neck.valid = true; in.neck.fwd = p[0]; in.neck.left = p[1]; in.neck.up = p[2]; }
    in.eye_up_m = out.cam_pos_k2.z - out.feet_k2.z;
    in.body_yaw = out.body_yaw_k2;
    if (!kja_saberfp03_eye::facing(r.settings.facing == kja_fpv05_eye::body, kja_freelook_game02::valid ? std::cos(out.view_yaw_k2) : out.cam_forward.x,
        kja_freelook_game02::valid ? std::sin(out.view_yaw_k2) : out.cam_forward.y, out.view_yaw_k2, out.body_yaw_k2, in.dir_x, in.dir_y)) {
        fpEyeNeckStateSABERFP03.reset(); return kja_saberfp03_eye::Offset{};
    }
    // The rendered view axis gives the pitch K2 draws (JA forward z = -sin(pitch down)); free look keeps the player's own pitch.
    const float fz = out.cam_forward.z;
    in.pitch_down_deg = kja_freelook_game02::valid || !std::isfinite(fz) ? out.view_pitch_deg
        : -std::asin(fz < -1 ? -1 : (fz > 1 ? 1 : fz)) * 180.f / kja_saberfp03_eye::pi;
    in.forward_m = r.settings.forward_cm * .01f; in.up_m = r.settings.up_cm * .01f;
    in.time_ms = cg.time; in.hold = paused;
    r.neck_live = in.neck.valid;
    return kja_saberfp03_eye::offset(s, fpEyeNeckStateSABERFP03, in);
}
static FpEyeFPV05 KJA_FpEyeBeginFPV05(kja_ja_block& out) {
    FpEyeFPV05 r;
    r.settings = FpEyeSettingsFPV05();
    // CameraExportCAM01's own gates, minus 'live'; a frozen frame is handled below.
    if (follow || input.combat_mode != KJA_COMBAT_ACTION || kja_script_blocked(&input)) return r;
    if (input.entity_count > KJA_MAX_ENTITIES) return r;
    if (cg.renderingThirdPerson || kja_droid_ja::active) return r;
    const bool paused = !live && frozen;
    if (!live && !paused) return r;
    const kja_fpv05_eye::Offset o = kja_fpv05_eye::offset(r.settings, kja_freelook_game02::valid?std::cos(out.view_yaw_k2):out.cam_forward.x, kja_freelook_game02::valid?std::sin(out.view_yaw_k2):out.cam_forward.y,
        out.view_yaw_k2, out.body_yaw_k2);
    if (!std::isfinite(out.cam_pos_k2.x) || !std::isfinite(out.cam_pos_k2.y) || !std::isfinite(out.cam_pos_k2.z)) return r;
    // SABERFP03 v001: with kja_fp_eye_neck_cm > 0 the desired point rides on the animated neck instead. Same contract
    // as the FPV05 offset: only the DESIRED point changes, before CAM01's sweep or the paused clamp below.
    const kja_saberfp03_eye::Offset n = FpEyeNeckSABERFP03(out, paused, r);
    if (!o.valid && !n.valid) return r;
    const kja_vec3 desired = n.valid ? kja_vec3{out.cam_pos_k2.x + n.x, out.cam_pos_k2.y + n.y, out.cam_pos_k2.z + n.z}
        : kja_vec3{out.cam_pos_k2.x + o.x, out.cam_pos_k2.y + o.y, out.cam_pos_k2.z + o.z};
    if (n.valid) { r.neck = true; r.neck_weight = n.weight; r.swing_deg = n.swing_deg; r.pivot = kja_vec3{n.pivot_fwd, n.pivot_left, n.pivot_up}; }
    if (!paused) { // live: CameraExportCAM01 sweeps this point next
        out.cam_pos_k2 = desired; r.applied = true; r.desired = desired; return r;
    }
    const float scale = mapping.data->units_per_metre;
    const float radius = kja_fpv05_eye::cam01_radius(out.fov_x_deg, out.fov_y_deg, scale);
    if (radius <= 0) return r;
    const float eye[3] = {cg_entities[0].lerpOrigin[0] / scale, cg_entities[0].lerpOrigin[1] / scale,
        (cg_entities[0].lerpOrigin[2] + cg.predicted_player_state.viewheight) / scale};
    const float want[3] = {desired.x, desired.y, desired.z};
    float final[3] = {0, 0, 0};
    const bool ok = kja_fpv05_eye::clamp_cam01(eye, want, radius,
        [](const float a[3], const float b[3], float cube, bool& solid) {
            return CameraTraceCAM01(kja_cam::V{a[0], a[1], a[2]}, kja_cam::V{b[0], b[1], b[2]}, cube, solid);
        }, final);
    if (!ok) return r; // solid: keep the unmodified eye, exactly as before FPV05
    out.cam_pos_k2.x = final[0]; out.cam_pos_k2.y = final[1]; out.cam_pos_k2.z = final[2];
    r.applied = true; r.paused = true; r.desired = desired;
    return r;
}
// Logs to the JA console/logfile on a change of settings, applied or paused
// state, and on a collision-limited change at most once per second.
static void KJA_FpEyeEndFPV05(const FpEyeFPV05& r, const kja_ja_block& out) {
    static int lastApplied = -1, lastPaused = -1, lastLimited = -1, lastFacing = -1, lastTime = 0;
    static float lastForward = -1, lastUp = -1;
    { // SABERFP03 v001: one line on a change of state and at most every 5 s while the neck eye is applied
        static int lastNeck = -1, lastLive = -1, lastNeckTime = 0; static float lastNeckCm = -1;
        const bool tick = r.neck && (cg.time - lastNeckTime >= 5000 || cg.time < lastNeckTime);
        if (int(r.neck) != lastNeck || int(r.neck_live) != lastLive || r.neck_cm != lastNeckCm || tick) {
            gi.Printf("SABERFP03 eye neck=%d live=%d neck_cm=%.1f weight=%.2f swing_deg=%.1f pivot_m=(%.3f %.3f %.3f) pitch_down=%.1f paused=%d\n",
                int(r.neck), int(r.neck_live), double(r.neck_cm), double(r.neck_weight), double(r.swing_deg),
                double(r.pivot.x), double(r.pivot.y), double(r.pivot.z), double(out.view_pitch_deg), int(r.paused));
            lastNeck = int(r.neck); lastLive = int(r.neck_live); lastNeckCm = r.neck_cm; lastNeckTime = cg.time;
        }
    }
    const bool failed = r.applied && out.fov_x_deg == 0; // CameraExportCAM01 refused the frame
    const float moved = r.applied ? kja_fpv05_eye::moved_m(r.desired.x, r.desired.y, r.desired.z,
        out.cam_pos_k2.x, out.cam_pos_k2.y, out.cam_pos_k2.z) : 0.f;
    const int limited = r.applied && kja_fpv05_eye::limited(moved, failed) ? 1 : 0;
    const bool settings = r.settings.forward_cm != lastForward || r.settings.up_cm != lastUp || r.settings.facing != lastFacing;
    const bool state = int(r.applied) != lastApplied || int(r.paused) != lastPaused;
    const bool clock = cg.time - lastTime >= 1000 || cg.time < lastTime;
    if (!settings && !state && (limited == lastLimited || !clock)) return;
    gi.Printf("FPV05 eye applied=%d paused=%d fwd_cm=%.1f up_cm=%.1f facing=%s collision_limited=%d clamp_mm=%.1f export_failed=%d\n",
        int(r.applied), int(r.paused), double(r.settings.forward_cm), double(r.settings.up_cm),
        r.settings.facing == kja_fpv05_eye::body ? "body" : "view", limited, double(moved * 1000.f), int(failed));
    lastApplied = int(r.applied); lastPaused = int(r.paused); lastLimited = limited; lastFacing = r.settings.facing;
    lastTime = cg.time; lastForward = r.settings.forward_cm; lastUp = r.settings.up_cm;
}
