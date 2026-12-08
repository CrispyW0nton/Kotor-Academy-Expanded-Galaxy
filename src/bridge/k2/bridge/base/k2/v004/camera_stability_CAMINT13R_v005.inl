// The final camera owner of every main K2 render. 2.0-only.
//  Included by native/bridge_root_registration_JR01_v001.cpp right after camera_interaction_native_CAM03_v006.inl (it uses cam_saved,
//  cam_module, cam_player_body, camera_quat, publish_testcam, override_on, camera_override_version and cam03b's K2 scene ray).
//  KjaBeforeRenderBody = camstab13n_pre (K2's own pose for this frame, before any write) + the unchanged body (every existing writer:
//  CAM03, FPV01/CAM01 live, Classic, INT04 lease, CAM03 interaction, FPV04/FPV08, release) + camstab13n_post, which reads what the
//  writers left and commits ONE final pose (camera object +0xA8/+0xB4/+0x204 and the 0x00A32A54 view override, with cam_saved
//  bookkeeping so KjaFrameBody's release_camera() restores K2's own pose exactly as for any other write).
//  Policy: camera_stability_core_CAMSTAB13N_v001.h. Third person only: a first-person frame (JA view not third person, FPV01 body hide on)
//  is never touched and resets the state, so first-person framing is unchanged.
//  [kja] camstab13n=1 (0 = 13n behaviour), camstab13n_blend_ms=250, camstab13n_return_ms=150, camstab13n_leave_ms=50,
//  camstab13n_snap_cm=20, camstab13n_snap_deg=45, camstab13n_snap_blend_ms=180, camstab13n_freeze_ms=250, camstab13n_log=1,
//  camstab13n_status_ms=5000.
#include "camera_interaction_core_CAMINT13R_v002.h" // C.orbit_immediate=0 retains the legacy algorithm
namespace camstab13n {
kja_cs13n::Config cfg;
kja_cs13n::State st;
kja_ci13r::Config ci_cfg;
kja_ci13r::State ci;
bool log_on = true;
int status_ms = 5000;
float freeze_s = .25f;
uint32_t pre_frame = 0xffffffffu, post_frame = 0xffffffffu, last_frame = 0xffffffffu;
bool k2_ok = false;
kja_cs13n::Pose k2{};
uintptr_t last_mod = 0, last_camera = 0, last_area = 0;
uint32_t last_actor = 0;
uint64_t last_qpc = 0, status_at = 0, snap_logged_at = 0;
uint32_t snap_quiet = 0;
float ja_fov = 55.f;
bool ja_fov_ok = false;
uint64_t freeze_since = 0;
const char* bypass_seen = "";
inline kja_cs13n::V v(kja_vec3 a) {
    return {a.x, a.y, a.z};
}
inline double since_s(uint64_t t, uint64_t now) {
    return t ? double(now - t) / double(kja::frequency()) : 1e9;
}
bool read_pose(uintptr_t camera, kja_cs13n::Pose& p) {
    __try {
        memcpy(&p.p, reinterpret_cast<void*>(camera + 0xa8), 12);
        float q[4];
        memcpy(q, reinterpret_cast<void*>(camera + 0xb4), 16);
        p.q = {q[0], q[1], q[2], q[3]};
        p.fov = *reinterpret_cast<float*>(camera + 0x204);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return kja_cs13n::finite(p) && p.fov > 1.f && p.fov < 179.f;
}
bool main_pass(uintptr_t bp, uintptr_t& mod, uintptr_t& camera, uintptr_t& area) {
    __try {
        if (*reinterpret_cast<uintptr_t*>(bp + 4) != 0x7a24ca) return false;
        mod = *reinterpret_cast<uintptr_t*>(bp - 0x24);
        camera = mod ? *reinterpret_cast<uintptr_t*>(mod + 0x40) : 0;
        if (!camera || *reinterpret_cast<uintptr_t*>(camera) != 0x98c45c) return false;
        area = *reinterpret_cast<uintptr_t*>(mod + 0x48);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}
// One K2 scene ray (the room AABB trees + gobs, the player body excluded), exactly as CAM03 and K2's own camera
// collide. True = clear (or no scene to ask), false = hit.
bool scene_clear(uintptr_t area, kja_cs13n::V a, kja_cs13n::V b, bool& asked) {
    asked = false;
    const uintptr_t scene = (cam03b::cached_scene && cam03b::cached_scene_area == area)
                                ? cam03b::cached_scene
                                : (cam03b::s.area == area ? cam03b::s.scene : 0);
    if (!scene) return true;
    cam03b::Trace t;
    t.scene = scene;
    __try {
        t.exclude = cam_player_body();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        t.exclude = 0;
    }
    bool hit = false;
    __try {
        cam03b::trace_begin(t);
        kja_cam03::V3 h{};
        hit = cam03b::k2_ray(&t, {a.x, a.y, a.z}, {b.x, b.y, b.z}, h);
        cam03b::trace_end(t);
        asked = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        t.built = false;
        return true;
    }
    return !hit;
}
// Commit one final pose. A writer's own save (old_pose = K2's pose before any write) is kept; on a released frame K2's
// pose is saved here, so KjaFrameBody's release_camera -> camera_restore_CAM01 puts K2's own pose and FOV back after
// the render.
bool commit(uintptr_t mod, uintptr_t camera, const kja_cs13n::Pose& p) {
    if (mod != cam_module() || !kja_cs13n::finite(p) || p.fov <= 1.f || p.fov >= 179.f) return false;
    __try {
        if (!override_on || cam_saved.camera != camera || cam_saved.module != mod) {
            cam_saved.camera = camera;
            cam_saved.module = mod;
            memcpy(cam_saved.old_pose, reinterpret_cast<void*>(camera + 0xa8), 28);
            cam_saved.fov = *reinterpret_cast<float*>(camera + 0x204);
            cam_saved.near_z = *reinterpret_cast<float*>(camera + 0x210);
            cam_saved.near_written = 0;
        }
        const float q[4] = {p.q.w, p.q.x, p.q.y, p.q.z};
        memcpy(reinterpret_cast<void*>(camera + 0xa8), &p.p, 12);
        memcpy(reinterpret_cast<void*>(camera + 0xb4), q, 16);
        *reinterpret_cast<float*>(camera + 0x204) = p.fov;
        cam_saved.wfov = p.fov;
        memcpy(cam_saved.written_pose, reinterpret_cast<void*>(camera + 0xa8), 28);
        ++camera_override_version;
        memcpy(reinterpret_cast<void*>(0xa32a58), &p.p, 12);
        memcpy(reinterpret_cast<void*>(0xa32a70), q, 16);
        MemoryBarrier();
        *reinterpret_cast<volatile uint32_t*>(0xa32a54) = 1;
        override_on = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}
void status(uint64_t now, bool force) {
    if (!log_on || (!force && since_s(status_at, now) * 1000.0 < double(status_ms))) return;
    status_at = now;
    const auto& s = st.st;
    if (!s.frames) return;
    log("CAMSTAB13N status frames=%u raw_src_switches=%u owner_switches=%u held=%u blends=%u snaps=%u pullins=%u clamps=%u ray_cuts=%u k2_cuts=%u "
        "jumps_over_0.5m_or_20deg raw=%u shown=%u max_frame_jump raw=%.3fm/%.1fdeg shown=%.3fm/%.1fdeg owner=%s camfix13p_orbit_frames=%u",
        s.frames, s.raw_switches, s.owner_switches, s.held, s.blends, s.snaps, s.pullins, s.clamps, s.ray_cuts,
        s.k2_cuts, s.raw_big, s.out_big, double(s.raw_max_m), double(s.raw_max_deg), double(s.out_max_m),
        double(s.out_max_deg), kja_cs13n::name(st.owner), s.orbit_frames);
    st.st = kja_cs13n::Stats{};
}
void bypass(const char* why) {
    if (st.owner != kja_cs13n::None && log_on && strcmp(why, bypass_seen) != 0)
        log("CAMSTAB13N idle reason=%s (first person, scripted load or no JA view: the writers' camera is shown unchanged)",
            why);
    bypass_seen = why;
    st.reset();
    if (strcmp(why, "no_ja_view") || ci.phase != kja_ci13r::Scene) ci.reset();
}
// Existing bounded panel walker, with exact recognition for workbench/create-item GUIs.
bool interaction_panels(kja_fpv08::Panels& p, bool& workshop, bool& other_menu) {
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
        const uintptr_t client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
        const uintptr_t ci = client ? *reinterpret_cast<uintptr_t*>(client + 4) : 0;
        const uintptr_t manager = ci ? *reinterpret_cast<uintptr_t*>(ci + 0x274) : 0;
        if (!manager) return false;
        const uintptr_t list = *reinterpret_cast<uintptr_t*>(manager + 0x88);
        const int n = *reinterpret_cast<int*>(manager + 0x8c);
        if (n < 0 || n > 128 || (n && !list)) return false;
        for (int i = 0; i < n; ++i) {
            const uintptr_t panel = *reinterpret_cast<uintptr_t*>(list + 4 * i);
            if (!panel) continue;
            const uint32_t vt = *reinterpret_cast<uint32_t*>(panel);
            p.add(vt, (*reinterpret_cast<uint32_t*>(panel + 0x48) & 8u) != 0);
            const auto* row = kja_fpv08::find_vtable(vt);
            if (row && row->panel == kja_fpv08::Panel::menu) {
                const bool craft = camint13r_workbench_gui(vt);
                workshop = workshop || craft;
                other_menu = other_menu || !craft;
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
kja_ci13r::Frame interaction_frame(const kja_script::Sample& sc, const kja_ja_block& j, bool context, bool third,
                                   uintptr_t mod) {
    kja_ci13r::Frame f;
    kja_fpv08::Panels p;
    bool workshop = false, other_menu = false;
    const bool panels_ok = interaction_panels(p, workshop, other_menu);
    kja_fpv08::Script script;
    script.loading = sc.loading;
    script.movie = sc.movie;
    script.cutscene = sc.cutscene;
    script.stunt = sc.stunt;
    script.minigame = sc.mode == 1;
    script.party = sc.party;
    script.server_dialogue = sc.server_dialogue;
    script.client_dialogue = sc.client_dialogue;
    auto gui = kja_fpv08::resolve(p, script);
    f.scene = p.dialogue || p.computer_camera || sc.cutscene || sc.stunt || sc.movie;
    const bool craft = workshop && !other_menu && !p.unknown_modal && !p.party && !sc.party;
    f.kind = craft && gui == kja_fpv08::Gui::menu ? "workbench" : kja_fpv08::gui_name(gui);
    // No broad reason==8 exemption: an unknown modal/minigame/party/menu still refuses.
    const bool ordinary = kja_fpv08::keepable(gui) || (gui == kja_fpv08::Gui::menu && craft);
    const bool ja_safe = !cam03b::fault && j.fov_x_deg > 1.f && !cam03_ja_refused(j);
    f.safe = context && third && !fpv01_render && native_enabled && shared && control.requested &&
             control.combat_mode == KJA_COMBAT_ACTION && host.foreground && host.player_valid && !sc.fault &&
             !sc.no_world && !sc.loading && sc.mode != 1 && panels_ok && cam03b::cfg.enabled && mod == cam_module() &&
             fpv08_alive(sc.player_id) && (f.scene || (ordinary && (ci.phase == kja_ci13r::Scene || ja_safe)));
    f.gui = ordinary && gui != kja_fpv08::Gui::none && gui != kja_fpv08::Gui::bark;
    f.pending_dialogue = sc.server_dialogue || sc.client_dialogue;
    f.interacting = sc.approach || kja_int04_flow::state.hold.held || control.lease_now();
    f.live_ready = control.active && output.player_owner == KJA_OWNER_JA && !control.script_hold &&
                   !control.resume_wait && !kja_script_blocked(&output) && !host.gui && !host.paused && !sc.gui &&
                   !sc.pause && !f.pending_dialogue && ja_safe;
    return f;
}
// Keep CAM03's own history aligned with the actually shown frozen pose. No camera/body authority is changed.
void remember_hold(uintptr_t mod, uintptr_t camera, uintptr_t area, uint32_t actor, uint64_t now,
                   const kja_cs13n::Pose& p, const kja_cs13n::V& focus) {
    cam03b::last_pos = {p.p.x, p.p.y, p.p.z};
    const float q[4] = {p.q.w, p.q.x, p.q.y, p.q.z};
    memcpy(cam03b::last_q, q, 16);
    cam03b::last_fov = p.fov;
    cam03b::last_valid = true;
    cam03b::last_module = mod;
    cam03b::last_camera = camera;
    cam03b::last_area = area;
    cam03b::last_actor = actor;
    cam03b::rendered_frame = frame;
    cam03b::rendered_qpc = now;
    cam03b::blend.on = false;
    cam03b::st.seed_from({p.p.x, p.p.y, p.p.z});
    cam03b::last.pos = {p.p.x, p.p.y, p.p.z};
    memcpy(cam03b::last.q, q, 16);
    cam03b::last.fov_v = p.fov;
    cam03b::last.target = {focus.x, focus.y, focus.z};
    float yaw = 0.f, elev = 0.f;
    kja_cam03::yaw_elev_of(q, yaw, elev);
    cam03b::last.yaw_deg = yaw - 90.f;
    cam03b::last.e_cam = elev;
    cam03b::last.e_aim = elev;
}
} // namespace camstab13n

bool camint13r_workbench_gui(uint32_t vt) {
    return vt == 0x009A8B4Cu || vt == 0x009A83C4u || vt == 0x009A8CBCu || vt == 0x009A88A4u || vt == 0x009A86CCu ||
           vt == 0x009A876Cu;
}
bool camint13r_freeze_fp_gui() {
    return camstab13n::ci_cfg.on && camstab13n::ci_cfg.gui_hold;
}

bool camint13r_cut_seed() {
    return camstab13n::cfg.on && camstab13n::ci_cfg.on && camstab13n::ci_cfg.dialogue_cuts &&
           camstab13n::ci.phase == kja_ci13r::Scene;
}

void camstab13n_configure(const wchar_t* ini) {
    using namespace camstab13n;
    kja_cs13n::Config c;
    c.on = GetPrivateProfileIntW(L"kja", L"camstab13n", 1, ini) != 0;
    c.blend_s = std::clamp(cam03b::key_float(ini, L"camstab13n_blend_ms", 250.f, .001f), 0.f, 2.f);
    c.return_s = std::clamp(cam03b::key_float(ini, L"camstab13n_return_ms", 150.f, .001f), 0.f, 2.f);
    c.leave_s = std::clamp(cam03b::key_float(ini, L"camstab13n_leave_ms", 50.f, .001f), 0.f, 2.f);
    c.snap_m = std::clamp(cam03b::key_float(ini, L"camstab13n_snap_cm", 20.f, .01f), .02f, 5.f);
    c.snap_deg = std::clamp(cam03b::key_float(ini, L"camstab13n_snap_deg", 45.f, 1.f), 5.f, 180.f);
    c.snap_blend_s = std::clamp(cam03b::key_float(ini, L"camstab13n_snap_blend_ms", 180.f, .001f), 0.f, 2.f);
    freeze_s = std::clamp(cam03b::key_float(ini, L"camstab13n_freeze_ms", 250.f, .001f), 0.f, 1.f);
    log_on = GetPrivateProfileIntW(L"kja", L"camstab13n_log", 1, ini) != 0;
    status_ms = std::max(500, int(GetPrivateProfileIntW(L"kja", L"camstab13n_status_ms", 5000, ini)));
    c.orbit_immediate = GetPrivateProfileIntW(L"kja", L"camfix13p_orbit", 1, ini) != 0;
    cfg = c;
    ci_cfg.on = GetPrivateProfileIntW(L"kja", L"camint13r", 1, ini) != 0;
    ci_cfg.gui_hold = GetPrivateProfileIntW(L"kja", L"camint13r_gui_hold", 1, ini) != 0;
    ci_cfg.dialogue_cuts = GetPrivateProfileIntW(L"kja", L"camint13r_dialogue_cuts", 1, ini) != 0;
    ci_cfg.resume_gate = GetPrivateProfileIntW(L"kja", L"camint13r_resume_gate", 1, ini) != 0;
    ci_cfg.settle_s = std::clamp(cam03b::key_float(ini, L"camint13r_settle_ms", 100.f, .001f), .016f, .5f);
    ci_cfg.return_s = float(fpv08_cfg.return_ms) * .001f; // same existing bounded return timeout
    log("CAMINT13R config enabled=%d gui_hold=%d dialogue_cuts=%d resume_gate=%d settle_ms=%.0f return_ms=%.0f",
        int(ci_cfg.on), int(ci_cfg.gui_hold), int(ci_cfg.dialogue_cuts), int(ci_cfg.resume_gate),
        double(ci_cfg.settle_s * 1000.f), double(ci_cfg.return_s * 1000.f));
    log("CAMFIX13P bridge config orbit=%d normal_motion_snaps=%d owner_hysteresis=kept collision_check=kept",
        int(c.orbit_immediate), int(!c.orbit_immediate));
    log("CAMSTAB13N config v001 enabled=%d blend_ms=%.0f return_ms=%.0f leave_ms=%.0f snap_cm=%.0f snap_deg=%.0f snap_blend_ms=%.0f freeze_ms=%.0f "
        "decay=critically_damped third_person_only=1 mouse=immediate",
        int(c.on), double(c.blend_s * 1000.f), double(c.return_s * 1000.f), double(c.leave_s * 1000.f),
        double(c.snap_m * 100.f), double(c.snap_deg), double(c.snap_blend_s * 1000.f), double(freeze_s * 1000.f));
}
// Before the body: K2's own camera pose of this frame (KjaFrameBody released every write of the last frame).
void camstab13n_pre(uintptr_t bp) {
    using namespace camstab13n;
    if (!cfg.on || !initialized || failed || GetCurrentThreadId() != game_thread) return;
    uintptr_t mod = 0, camera = 0, area = 0;
    if (!main_pass(bp, mod, camera, area) || pre_frame == frame) return;
    pre_frame = frame;
    k2_ok = read_pose(camera, k2);
}
// After the body: one owner, one final pose.
void camstab13n_post(uintptr_t bp) {
    using namespace camstab13n;
    if (!cfg.on || !initialized || failed || GetCurrentThreadId() != game_thread) return;
    uintptr_t mod = 0, camera = 0, area = 0;
    if (!main_pass(bp, mod, camera, area) || post_frame == frame || pre_frame != frame) return;
    post_frame = frame;
    const uint64_t now = kja::now();
    kja_cs13n::Input in;
    in.dt = last_qpc ? float(since_s(last_qpc, now)) : 0.f;
    last_qpc = now;
    const uint32_t actor = uint32_t(polled_equipment.player_id);
    const bool context =
        mod == last_mod && camera == last_camera && area == last_area && actor == last_actor && last_frame + 1 == frame;
    if (!context) ci.reset(); // a scene latch never crosses native identity/frame discontinuity
    last_mod = mod;
    last_camera = camera;
    last_area = area;
    last_actor = actor;
    last_frame = frame;
    // JA's latest view (third person, fresh, alive): focus, and JA's camera when the writers released.
    kja_ja_block j{};
    const bool have = shared && kja::read(shared->ja, j) && kja::valid_pose(j) && (j.flags & KJA_JA_RUNNING) &&
                      kja::age_ms(j.qpc, now, kja::frequency()) <= double(KJA_STALE_MS);
    const bool third = have && (j.flags & KJA_JA_THIRD_PERSON) && !(j.flags & KJA_JA_DEAD);
    const auto sc = kja_script::read();
    if (sc.loading || sc.no_world || sc.fault) {
        bypass(sc.loading ? "loading" : "no_world");
        status(now, false);
        return;
    }
    if (!third || fpv01_render) {
        bypass(fpv01_render ? "first_person_body" : have ? "first_person_or_dead" : "no_ja_view");
        status(now, false);
        return;
    }
    bypass_seen = "";
    in.src = override_on ? kja_cs13n::JA : kja_cs13n::K2;
    in.scripted =
        sc.cutscene || sc.server_dialogue || sc.client_dialogue || sc.movie || sc.stunt || kja_script_blocked(&output);
    in.k2_ok = k2_ok;
    in.k2 = k2;
    in.focus = {j.feet_k2.x, j.feet_k2.y, j.feet_k2.z + (std::isfinite(cam03b::s.hook) ? cam03b::s.hook : 1.634f)};
    in.focus_ok = kja_cs13n::finite(in.focus);
    if (in.src == kja_cs13n::JA) {
        __try {
            memcpy(&in.ja.p, reinterpret_cast<void*>(0xa32a58), 12);
            float q[4];
            memcpy(q, reinterpret_cast<void*>(0xa32a70), 16);
            in.ja.q = {q[0], q[1], q[2], q[3]};
            in.ja.fov = *reinterpret_cast<float*>(camera + 0x204);
            in.ja_ok = kja_cs13n::finite(in.ja) && in.ja.fov > 1.f && in.ja.fov < 179.f;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            in.ja_ok = false;
        }
        if (in.ja_ok) {
            ja_fov = in.ja.fov;
            ja_fov_ok = true;
            freeze_since = 0;
        }
    } else {
        // Released frame: JA's own latest camera, if it continues the last JA pose; else the last shown pose, frozen
        // for at most freeze_ms (a stale or re-seeding JA view is never shown for a single frame).
        float q[4];
        camera_quat(j, q);
        kja_cs13n::Pose p;
        p.p = v(j.cam_pos_k2);
        p.q = kja_cs13n::qnorm({q[0], q[1], q[2], q[3]});
        p.fov = ja_fov;
        // j.fov_x_deg 0 = JA's CAM01 refused this camera (allsolid endpoint): never shown, not even held.
        const bool cont =
            ja_fov_ok && st.cand_valid && st.last_focus_ok && kja_cs13n::finite(p) && j.fov_x_deg > 1.f &&
            (cfg.orbit_immediate ||
             (kja_cs13n::len(kja_cs13n::sub(kja_cs13n::sub(p.p, in.focus),
                                            kja_cs13n::sub(st.last_out.p, st.last_focus))) <= cfg.snap_m &&
              kja_cs13n::qangle_deg(p.q, st.last_out.q) <=
                  cfg.snap_deg)); // fresh, valid solved JA orbit may move quickly
        if (cont) {
            in.ja = p;
            in.ja_ok = true;
            freeze_since = 0;
        } else if (st.last_valid && st.owner == kja_cs13n::JA) {
            if (!freeze_since) freeze_since = now;
            in.ja = st.last_out;
            in.ja_ok = since_s(freeze_since, now) <= double(freeze_s);
        }
    }
    in.valid = context;
    const bool was_active = st.owner != kja_cs13n::None;
    kja_ci13r::Result interaction;
    kja_ci13r::Frame ci_frame;
    if (ci_cfg.on) {
        ci_frame = interaction_frame(sc, j, context, third, mod);
        interaction = kja_ci13r::step(ci, st, in, ci_frame, ci_cfg);
    }
    auto o = interaction.handled ? interaction.out : kja_cs13n::step(st, in, cfg);
    if (!was_active && st.owner != kja_cs13n::None && log_on)
        log("CAMSTAB13N active owner=%s (third person; one final camera per frame)", kja_cs13n::name(st.owner));
    bool ci_applied = !o.write;
    if (o.write) {
        // World check of a blended position: the K2 scene between the player focus and the composed camera. A held GUI
        // pose is the previously accepted solve, exactly like CAM03's pause/interaction retention. It is not an
        // inertial offset. Freshness/refusal/context checks above remain mandatory every frame.
        const kja_cs13n::Pose solved = interaction.hold ? o.pose : st.owner == kja_cs13n::K2 ? in.k2 : in.ja;
        if (kja_cs13n::len(kja_cs13n::sub(o.pose.p, solved.p)) > .01f && in.focus_ok) {
            bool asked = false;
            if (!scene_clear(area, in.focus, o.pose.p, asked) && scene_clear(area, in.focus, solved.p, asked))
                kja_cs13n::drop_position(st, o, solved);
        }
        if (commit(mod, camera, o.pose)) {
            publish_testcam(camera);
            ci_applied = true;
        }
    }
    if (interaction.handled && !ci_applied) {
        ci.reset();
        st.reset();
    }
    if (interaction.handled && ci_applied && interaction.hold)
        remember_hold(mod, camera, area, actor, now, o.pose, in.focus);
    if (log_on && ci_applied && interaction.hold_edge)
        log("CAMINT13R hold reason=%s gui=%s owner=ja", interaction.reason, ci_frame.kind);
    if (log_on && ci_applied && interaction.cut)
        log("CAMINT13R cut from=%s to=%s reason=%s", kja_cs13n::name(interaction.from), kja_cs13n::name(o.owner),
            interaction.reason);
    if (o.event && log_on) {
        const bool owner_event = !strcmp(o.event, "scripted") || !strcmp(o.event, "owner_unavailable") ||
                                 !strcmp(o.event, "ja_steady") || !strcmp(o.event, "k2_steady");
        if (owner_event)
            log("CAMSTAB13N owner=%s reason=%s blend_ms=%.0f jump_m=%.3f jump_deg=%.1f held_frames=%u",
                kja_cs13n::name(st.owner), o.event, double(cfg.blend_s * 1000.f), double(o.jump_m), double(o.jump_deg),
                st.st.held);
        else if (since_s(snap_logged_at, now) >= .25) {
            log("CAMSTAB13N %s jump_m=%.3f jump_deg=%.1f blend_ms=%.0f quiet=%u", o.event, double(o.jump_m),
                double(o.jump_deg), double(cfg.snap_blend_s * 1000.f), snap_quiet);
            snap_logged_at = now;
            snap_quiet = 0;
        } else
            ++snap_quiet;
    }
    status(now, false);
}
