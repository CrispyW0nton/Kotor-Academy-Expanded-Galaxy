// Included inside bridge's anonymous namespace, after gob_from. Evidence: 0073f430 -> 00726f80, Camera::Render
// 0047f320, Gob::Render 004b3fe0 and the existing attachment handler discovery.
struct CamSaved {
    uintptr_t camera = 0, module = 0;
    float old_pose[7]{}, written_pose[7]{}, fov = 0, near_z = 0, wfov = 0, near_written = 0;
}; // near_written
CamSaved cam_saved;
uintptr_t cam_module() {
    const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
    const uintptr_t client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
    const uintptr_t ci = client ? *reinterpret_cast<uintptr_t*>(client + 4) : 0;
    return ci ? *reinterpret_cast<uintptr_t*>(ci + 0x18) : 0;
}
uintptr_t fpv03_pause_body();
uintptr_t cam_player_body() {
    const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
    const uintptr_t client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
    const uintptr_t cc = client ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x73f450)(client) : 0;
    const auto body = cc ? gob_from(cc) : 0;
    if (body) return body;
    if (const auto paused = fpv03_pause_body()) return paused;
    return cc ? fpcont01_anchor_body(cc) : 0;
}
#include "first_person_body_FPV01_v004.inl"
void camera_retire_native_scene350() {
    cam_saved = {};
    fpv01_restore_body();
}
void camera_restore_CAM01() {
    fpv01_restore_body();
    __try {
        const uintptr_t mod = cam_module(), camera = mod ? *reinterpret_cast<uintptr_t*>(mod + 0x40) : 0;
        if (mod == cam_saved.module && camera && camera == cam_saved.camera) {
            if (!memcmp(reinterpret_cast<void*>(camera + 0xa8), cam_saved.written_pose, 28))
                memcpy(reinterpret_cast<void*>(camera + 0xa8), cam_saved.old_pose, 28);
            if (*reinterpret_cast<float*>(camera + 0x204) == cam_saved.wfov)
                *reinterpret_cast<float*>(camera + 0x204) = cam_saved.fov;
            // Compare against the value actually written (was the literal .05f, so a non-default first_person_near_cm
            // would never have been restored).
            if (kja_fpv09::near_restore(*reinterpret_cast<float*>(camera + 0x210), cam_saved.near_written))
                *reinterpret_cast<float*>(camera + 0x210) = cam_saved.near_z;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    cam_saved = {};
}
// Retain the eye offset of one coherent camera/feet sample.
bool fppad53_interaction_eye(const kja_ja_block& j, kja_vec3& eye) {
    kja_vec3 feet{};
    if (!fpv01_body || !kja_pose::copy_read(fpv01_body + 0xa4, &feet, sizeof(feet)) || !kja::finite(feet)) return false;
    const float dx = j.cam_pos_k2.x - j.feet_k2.x;
    const float dy = j.cam_pos_k2.y - j.feet_k2.y;
    const float dz = j.cam_pos_k2.z - j.feet_k2.z;
    if (!(dx * dx + dy * dy <= 1.f && dz > 0.f && dz <= 3.f)) return false;
    eye = {feet.x + dx, feet.y + dy, feet.z + dz};
    return kja::finite(eye);
}
bool camera_begin_CAM01(uintptr_t mod, uintptr_t camera, const kja_ja_block& j) {
    if (mod != cam_module()) return false;
    int w = *reinterpret_cast<int*>(camera + 0x220), h = *reinterpret_cast<int*>(camera + 0x224);
    if (w <= 0 || h <= 0) {
        RECT r{};
        const HWND hwnd = static_cast<HWND>(InterlockedCompareExchangePointer(&game_window, nullptr, nullptr));
        if (!hwnd || !GetClientRect(hwnd, &r)) return false;
        w = r.right - r.left;
        h = r.bottom - r.top;
    }
    const bool first = (j.flags & KJA_JA_THIRD_PERSON) == 0;
    if (fp327::active()) fp327::camera_first |= first;
    fp19b_eye_sync(first);
    const auto fp19b_style = fp19b_wield(first);
    const float aspect = h > 0 ? float(w) / h : 0;
    // Hor+ request per weapon family (first_person_vfov[_saber], eased) and the first_person_hfov_max clamp.
    const kja_fpv09::Request fpv09 = first ? fpv09_request(aspect) : kja_fpv09::Request{};
    const float requested = first ? fpv09.hfov : fpv03_fov,
                near_m = first ? kja_fpv09::near_m(fp19b_style != kja_fp19b::Wield::off ? kja_fp19b::config.near_cm
                                                                                        : kja_fpv09::config.near_cm)
                               : .05f;
    const auto projected =
        first ? kja_fpv03::projection(j.fov_x_deg, j.fov_y_deg, aspect, shared ? shared->units_per_metre : 0, requested,
                                      float(fp19b_style != kja_fp19b::Wield::off
                                                ? 120
                                                : kja_fpv09::clamp_hfov_max(kja_fpv09::config.hfov_max)),
                                      near_m)
              : kja_fpv03::Projection{};
    float fov = kja_ads57::lens(
        kja_mobfx::lens(kja_forcejka::fov(first ? projected.vertical : kja_cam::vertical_fov(j.fov_x_deg, aspect)),
                        first),
        first);
        /* Aim lens */ // Real host lens, existing compare/restore; Sprint/dash delta after it (first person only with mobility_fx_fp=1)
    if (!fov) return false;
    {
        static int last = -1;
        static float last_h = -1;
        const int style = int(fp19b_style);
        if (style != last || (style && projected.horizontal != last_h)) {
            const auto p = kja_fp19b::profile(kja_fp19b::config, fp19b_style);
            log("FP19B camera wield=%s requested_h=%.1f actual_h=%.2f actual_v=%.2f near_cm=%.1f eye_forward_cm=%d eye_up_cm=%d pitch_offset=0 collision_limited=%d body_cut_cm=%.1f pose=native_body_arms",
                kja_fp19b::name(fp19b_style), double(requested), double(projected.horizontal),
                double(projected.vertical), double(near_m * 100), p.forward_cm, p.up_cm, int(projected.limited),
                double(p.body_cut_cm));
            last = style;
            last_h = projected.horizontal;
        }
    }
    if (first && !fpv01_boundary()) {
        fpc_fail("boundary");
        return false;
    }
    {
        kja_ja_block aim = j;
        const float y = j.view_yaw_k2, p = j.view_pitch_deg * float(3.141592653589793 / 180.);
        aim.cam_forward = {cosf(p) * cosf(y), cosf(p) * sinf(y), -sinf(p)};
        aim.cam_left = {-sinf(y), cosf(y), 0};
        aim.cam_up = {sinf(p) * cosf(y), sinf(p) * sinf(y), cosf(p)};
        float a[4], v[4];
        camera_quat(aim, a);
        camera_quat(j, v);
        kja_freelook_bridge02::relative =
            first ? kja_fp6::mul(kja_fp6::conjugate({a[0], a[1], a[2], a[3]}), {v[0], v[1], v[2], v[3]})
                  : kja_fp6::Q{1, 0, 0, 0};
    }
    const bool measure_prepare = first && fp327::active();
    const auto previous_prepare = measure_prepare ? fp327::window.stages[fp327::camera_prepare].ticks : 0;
    fp327::timed(fp327::camera_prepare, [&] { return fpvm01_prepare_camera(mod, camera, first, w, h); });
    if (measure_prepare) {
        // Accumulate every camera_prepare call, including multiple passes in one host frame.
        static uint64_t last_frame = ~uint64_t(0), sampled = 0, over = 0, peak_frame = 0, calls = 0;
        static long long frame_ticks = 0, peak = 0, next_report = 0;
        static bool crossed = false;
        if (last_frame != frame) {
            last_frame = frame;
            frame_ticks = 0;
            crossed = false;
            ++sampled;
        }
        ++calls;
        frame_ticks += fp327::window.stages[fp327::camera_prepare].ticks - previous_prepare;
        if (frame_ticks > peak) {
            peak = frame_ticks;
            peak_frame = frame;
        }
        const bool threshold = !crossed && frame_ticks * 1000 >= fp327::frequency;
        if (threshold) {
            crossed = true;
            ++over;
        }
        const auto now = fp327::clock();
        if (now >= next_report || (threshold && over == 1)) {
            next_report = now + fp327::frequency;
            log("FPBUDGET356 frames=%llu calls=%llu over_1ms=%llu max_ms=%.4f peak_frame=%llu", sampled, calls, over,
                fp327::ms(peak), peak_frame);
        }
    }
    if (first && !fp327::timed(fp327::body_hide, [&] { return fpv01_hide_body(cam_player_body()); })) {
        fpc_fail("body");
        return false;
    }
    kja_vec3 eye = j.cam_pos_k2;
    if (first && fpclip53_pass && fppad53_eye_enabled) {
        if (!fppad53_interaction_eye(j, eye)) {
            fpv01_restore_body();
            fpc_fail("fppad53_eye");
            return false;
        }
        fppad53_eye_pass = true;
    }
    static unsigned old_hidden = 0, old_kept = 0;
    static bool old_body_masked = false;
    if (fpv01_render && (!fpv01_logged || old_hidden != fpv01_roots.count || old_kept != fpv01_weapons ||
                         old_body_masked != fp356_body_masked)) {
        log("FPV01 first_person on body_hidden=%u weapons_kept=%u hud=%s shadow=per_pass faults=%u deferred=%d hooks=%x body_root_masked=%d",
            fpv01_roots.count, fpv01_weapons, kja_fpv01::hud.keep ? "kept" : "hidden", fpv01_faults,
            int(fpv02_deferred), kja_fpv02::hook_seen, int(fp356_body_masked));
        old_body_masked = fp356_body_masked;
        fpv01_logged = true;
        old_hidden = fpv01_roots.count;
        old_kept = fpv01_weapons;
    } else if (!fpv01_render && fpv01_logged) {
        log("FPV01 first_person off restored=1");
        fpv01_logged = false;
    }
    if (first) fpcont01_anchor_note();
    if (first && !fpv09_active()) {
        static int last_w = 0, last_h = 0;
        static float last_requested = -1;
        if (w != last_w || h != last_h || fpv03_fov != last_requested) {
            log("FPV03 projection viewport=%dx%d incoming_h=%.3f incoming_v=%.3f requested_base=%.3f actual_h=%.3f actual_v=%.3f near=0.05 radius=%.5f collision_limited=%d",
                w, h, double(j.fov_x_deg), double(j.fov_y_deg), double(fpv03_fov), double(projected.horizontal),
                double(projected.vertical), double(projected.radius), int(projected.limited));
            last_w = w;
            last_h = h;
            last_requested = fpv03_fov;
        }
    } else if (first) {
        // One line per viewport/target/near change, logged once the family ease has settled (mode/v_req/family added).
        static int last_w = 0, last_h = 0;
        static float last_requested = -1, last_near = -1;
        const float key = fpv09.horplus ? fpv09.target_v : requested;
        if ((!fpv09.horplus || fpv09.vfov == fpv09.target_v) &&
            (w != last_w || h != last_h || key != last_requested || near_m != last_near)) {
            log("FPV03 projection viewport=%dx%d incoming_h=%.3f incoming_v=%.3f requested_base=%.3f actual_h=%.3f actual_v=%.3f near=%.3f radius=%.5f collision_limited=%d mode=%s v_req=%.1f family=%s hfov_max=%d",
                w, h, double(j.fov_x_deg), double(j.fov_y_deg), double(requested), double(projected.horizontal),
                double(projected.vertical), double(near_m), double(projected.radius), int(projected.limited),
                fpv09.horplus ? "horplus" : "hfov", double(fpv09.vfov), kja_fpv09::family_name(fpv09.saber),
                kja_fpv09::clamp_hfov_max(kja_fpv09::config.hfov_max));
            last_w = w;
            last_h = h;
            last_requested = key;
            last_near = near_m;
        }
    }
    if (first && !fpvm01_exclusive())
        fp327::timed(fp327::weapon_pose, [&] { return fpweap02_frame(j, fov, aspect); });
    else
        fpweap02_off(); // (QW3/QW4): per-frame layer state; no-op when the key is 0
    fov = fpads57::prepare(j, eye, fov, aspect, near_m,
                           first);   // FP sight lens + aim blend; returns fov unchanged when off
    if (first) fpweap02_hud_proof(); // Silent at rollback
    const float k2_near =
        kja_fpv09::near_baseline(*reinterpret_cast<float*>(camera + 0x210), cam_saved.near_written, cam_saved.near_z,
                                 cam_saved.camera == camera && cam_saved.module == mod);
    cam_saved.camera = camera;
    cam_saved.module = mod;
    memcpy(cam_saved.old_pose, reinterpret_cast<void*>(camera + 0xa8), 28);
    cam_saved.fov = *reinterpret_cast<float*>(camera + 0x204);
    cam_saved.near_z = k2_near;
    float q[4];
    bool kicked = false;
    {
        kja_ja_block view = j;
        if (first) kicked = fpweap02_view(view);
        if (!kicked) kja_ads57::shake(view);
        camera_quat(view, q);
    } /* Fire shake, view only */ // FPWEAP02 QW4: visual kick only (identity unless presenting)
    {
        kja_vec3 pos = eye;
        if (!first)
            pos.z += kja_mobfx::bob_z_free(
                j); // 1 cm 3P sprint bob at the live third-person writer (own boom + ground gate, QPC)
        *reinterpret_cast<kja_vec3*>(camera + 0xa8) = pos;
    }
    memcpy(reinterpret_cast<void*>(camera + 0xb4), q, 16);
    cam_saved.wfov = fov;
    *reinterpret_cast<float*>(camera + 0x204) = fov;
    *reinterpret_cast<float*>(camera + 0x210) = near_m; // first_person_near_cm (3P stays .05f)
    cam_saved.near_written = near_m;
    memcpy(cam_saved.written_pose, reinterpret_cast<void*>(camera + 0xa8), 28);
    // All callers (live, lease, FPV04 pause, FPV08 GUI) commit one exact final camera pose here. FPV08 used to set an
    // un-kicked override after returning, while FPV04 could arrive with an older/cleared override. Both made the
    // current-pose consumer observe a different camera or reject a fresh pass.
    ++camera_override_version;
    memcpy(reinterpret_cast<void*>(0xa32a58), cam_saved.written_pose, 12);
    memcpy(reinterpret_cast<void*>(0xa32a70), cam_saved.written_pose + 3, 16);
    MemoryBarrier();
    *reinterpret_cast<volatile uint32_t*>(0xa32a54) = 1;
    override_on = true;
    fp327::timed(fp327::camera_finish, [&] {
        return fpvm01_finish_camera(mod, camera, first, w, h);
    }); // world camera + override committed, exactly once
    if (fp327::active()) fp327::committed_view = int(first);
    if (first) sabervfx03::fp_camera(camera); // after all muzzle/obstruction resolution, render quaternion only
    return true;
}
// Camera-only snapshots include friendlies/neutrals, independent of CB01's hostile-only damage proxies. Bounds are
// conservative humanoid approximations; large creatures still require measured appearance bounds (see CAM01 report).
void camera_entities_CAM01() {
    output.entity_count = 0;
    if (!control.active || control.combat_mode != KJA_COMBAT_ACTION) return;
    // An out-of-range count is rejected by the CAM01 consumer. Do not silently turn an unreadable/dense creature
    // snapshot into an apparently empty room.
    output.entity_count = KJA_MAX_ENTITIES + 1;
    __try {
        using namespace kja_cb_native;
        const uintptr_t srv = server();
        if (!srv) return;
        const uint32_t id = reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv);
        const uintptr_t pc = creature(srv, id);
        if (!pc) return;
        const uintptr_t area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(pc);
        if (!area) return;
        const uintptr_t ids = field<uintptr_t>(area, 0x194);
        const int count = field<int>(area, 0x198);
        if (count < 0 || count > 65536 || (!ids && count)) return;
        output.entity_count = 0;
        for (int i = 0; i < count; ++i) {
            const uint32_t eid = field<uint32_t>(ids, i * 4);
            if (eid == id) continue;
            const uintptr_t c = creature(srv, eid);
            if (!c || field<uint32_t>(c, 0x90) != field<uint32_t>(pc, 0x90)) continue;
            const kja_vec3 p = field<kja_vec3>(c, 0x94);
            if (!kja::finite(p)) continue;
            const float cx = p.x - host.feet.x, cy = p.y - host.feet.y, cz = p.z - host.feet.z;
            if (cx * cx + cy * cy + cz * cz > 400) continue;
            // CM01 also stops at 63.
            if (output.entity_count == KJA_MAX_ENTITIES - 1) {
                output.entity_count = KJA_MAX_ENTITIES + 1;
                return;
            }
            output.entities[output.entity_count++] = {eid, KJA_ENT_CREATURE, p, 0, 1.f, 3.f};
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        output.entity_count = KJA_MAX_ENTITIES + 1;
    }
}
