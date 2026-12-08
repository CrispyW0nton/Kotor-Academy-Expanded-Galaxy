// Included inside the bridge namespace AFTER first_person_weapon_native_FPWEAP02_v001.inl and BEFORE
// camera_native_FPV01_v003.h. Pure rules: first_person_fov_FPV09_v001.h. FP19B eye settings are sent through the
// existing acknowledged JA command channel; JA applies them BEFORE its live/paused CAM01 sweep. Never translate the
// already collision-solved bridge camera, or touch aim/damage/pose data.
kja_fp19b::EyeSync fp19b_eye;
bool fp19b_eye_owned = false;
// Blade first person also sets JA's neck pivot with the same command (kja_fp_eye_neck_cm; 0 = the 13g eye), and logs
// the measured eye-to-hook offset of the drawn body. [kja] first_person_blade_eye_camera (default 1),
// first_person_blade_eye_neck_cm (14, clamp 0..25), first_person_blade_eye_probe_ms (5000, 0 = no probe line).
bool saberfp03_enabled = true;
int saberfp03_neck_cm = 14, saberfp03_sent = -1, saberfp03_probe_ms = 5000;
void saberfp03_probe(int neck) {
    auto& q = kja_saberfp03::probe;
    q.want = neck > 0 && saberfp03_probe_ms > 0;
    static uint64_t last = 0;
    const uint64_t ms = GetTickCount64();
    if (!q.samples || ms - last < uint64_t(saberfp03_probe_ms)) return;
    last = ms;
    log("SABERFP03 eye_vs_hook fwd_cm=%.1f up_cm=%.1f left_cm=%.1f pitch_down=%.1f range_fwd_cm=%.1f..%.1f range_up_cm=%.1f..%.1f samples=%u neck_cm=%d (level pitch target: fwd=forward_cm up=neck_cm+up_cm)",
        double(q.fwd) * 100, double(q.up) * 100, double(q.left) * 100, double(q.pitch), double(q.fwd_lo) * 100,
        double(q.fwd_hi) * 100, double(q.up_lo) * 100, double(q.up_hi) * 100, q.samples, neck);
    q.clear();
}
kja_fp19b::Wield fp19b_wield(bool first) {
    return kja_fp19b::select(kja_fp19b::config, first, (polled_equipment.flags & KJA_EQUIP_VALID) != 0,
                             polled_equipment.right.weapon_class, polled_equipment.left.weapon_class, false);
}
void fp19b_eye_sync(bool first) {
    const auto w = fp19b_wield(first);
    const auto& c = kja_fp19b::config;
    const int neck = saberfp03_enabled && w != kja_fp19b::Wield::off ? saberfp03_neck_cm : 0;
    saberfp03_probe(neck);
    int back_w = 0, up_w = 0;
    const bool trim_w = fpsuper01_eye_trim(first, back_w, up_w);
    if (w == kja_fp19b::Wield::off && !fp19b_eye_owned && !trim_w) return;
    const auto p = kja_fp19b::profile(c, w);
    const int forward = (w == kja_fp19b::Wield::off ? c.baseline_forward_cm : p.forward_cm) - back_w;
    const int up = (w == kja_fp19b::Wield::off ? c.baseline_up_cm : p.up_cm) + up_w;
    const auto now = kja::now();
    const auto ms = GetTickCount64();
    const bool eye_due = fp19b_eye.due(forward, up, ms); // The neck value rides on the same command
    if ((!eye_due && saberfp03_sent == neck) || !shared || !kja::header(*shared) || control.motion.waiting) return;
    kja_ja_block ack{};
    if (!kja::read(shared->ja, ack) || kja::age_ms(ack.qpc, now, kja::frequency()) > KJA_STALE_MS ||
        control.pending(output, &ack, now, kja::frequency()))
        return;
    output.command = KJA_CMD_EXEC;
    sprintf_s(output.command_text, "set kja_fp_eye_forward_cm %d; set kja_fp_eye_up_cm %d; set kja_fp_eye_neck_cm %d",
              forward, up, neck);
    control.stamp_command(output, now);
    control.external_pending = true;
    fp19b_eye.queued(forward, up);
    saberfp03_sent = neck;
    fp19b_eye_owned = w != kja_fp19b::Wield::off || trim_w;
    log("SABERFP03 eye queued wield=%s neck_cm=%d seq=%u (0 = the 13g eye)", kja_fp19b::name(w), neck,
        output.command_seq);
    if (trim_w)
        log("FPSUPER eye class=w back_cm=%d up_cm=%d forward_cm=%d total_up_cm=%d seq=%u collision=JA_CAM01_before_export",
            back_w, up_w, forward, up, output.command_seq);
    log("FP19B eye queued wield=%s forward_cm=%d up_cm=%d seq=%u collision=JA_CAM01_before_export", kja_fp19b::name(w),
        forward, up, output.command_seq);
}
void fp19b_configure(const wchar_t* ini) {
    auto& c = kja_fp19b::config;
    c.enabled = GetPrivateProfileIntW(L"kja", L"first_person_saber_profiles", 1, ini) != 0;
    c.mask = GetPrivateProfileIntW(L"kja", L"first_person_saber_proximal_mask", 1, ini) != 0;
    c.near_cm = std::clamp(int(GetPrivateProfileIntW(L"kja", L"first_person_saber_near_cm", 2, ini)), 2, 5);
    c.baseline_forward_cm =
        std::clamp(int(GetPrivateProfileIntW(L"kja", L"first_person_saber_restore_forward_cm", 10, ini)), 0, 12);
    c.baseline_up_cm =
        std::clamp(int(GetPrivateProfileIntW(L"kja", L"first_person_saber_restore_up_cm", 2, ini)), 0, 3);
    struct Row {
        const wchar_t* name;
        kja_fp19b::Profile* p;
    };
    for (auto r : {Row{L"single", &c.single}, Row{L"dual", &c.dual}, Row{L"staff", &c.staff}}) {
        wchar_t key[96]{};
        auto read = [&](const wchar_t* suffix, int value) {
            swprintf_s(key, L"first_person_saber_%s_%s", r.name, suffix);
            return int(GetPrivateProfileIntW(L"kja", key, value, ini));
        };
        r.p->hfov = read(L"hfov", r.p->hfov);
        r.p->forward_cm = read(L"forward_cm", r.p->forward_cm);
        r.p->up_cm = read(L"up_cm", r.p->up_cm);
        // Pitch remains zero: world aim/reticle and body-camera rotation stay aligned.
        r.p->body_cut_cm = float(read(L"body_cut_cm", int(r.p->body_cut_cm)));
        *r.p = kja_fp19b::sanitize(*r.p);
    }
    log("FP19B config profiles=%d mask=%d near_cm=%d single_hfov=%d dual_hfov=%d staff_hfov=%d pitch_offset=0 body_arm_pose=FPV03P_FP1",
        int(c.enabled), int(c.mask), c.near_cm, c.single.hfov, c.dual.hfov, c.staff.hfov);
    saberfp03_enabled = GetPrivateProfileIntW(L"kja", L"first_person_blade_eye_camera", 1, ini) != 0;
    saberfp03_neck_cm =
        std::clamp(int(GetPrivateProfileIntW(L"kja", L"first_person_blade_eye_neck_cm", 14, ini)), 0, 25);
    saberfp03_probe_ms =
        std::clamp(int(GetPrivateProfileIntW(L"kja", L"first_person_blade_eye_probe_ms", 5000, ini)), 0, 60000);
    log("SABERFP03 config v001 enabled=%d neck_cm=%d probe_ms=%d (blade first person: eye on the animated neck; 0 = the 13g eye)",
        int(saberfp03_enabled), saberfp03_neck_cm, saberfp03_probe_ms);
}
kja_fpv09::Blend fpv09_blend;
kja_fpv09::Request fpv09_last{};
kja_fpv09::Request fpv09_request(float aspect) {
    const auto w = fp19b_wield(true);
    if (w != kja_fp19b::Wield::off) {
        fpv09_blend.reset();
        fpv09_last = {};
        fpv09_last.saber = true;
        fpv09_last.hfov = float(kja_fp19b::profile(kja_fp19b::config, w).hfov);
        return fpv09_last;
    }
    const bool valid = (polled_equipment.flags & KJA_EQUIP_VALID) != 0;
    const bool saber =
        valid && kja_fpv09::saber_hands(polled_equipment.right.weapon_class, polled_equipment.left.weapon_class);
    return fpv09_last = kja_fpv09::request(kja_fpv09::config, fpv03_fov, aspect, saber, GetTickCount64(), fpv09_blend);
}
bool fpv09_active() {
    const auto& c = kja_fpv09::config;
    return c.vfov || c.hfov_max != 105 || c.near_cm != 5;
}
// FPV02 draw pass (first_person_native_FPV05_v001.inl, KJA_FPV09_TORSO_VISIBLE): keep the torso drawn for saber/unarmed
// hands unless FPWEAP02 presents a weapon. One log line per edge.
bool fpv09_torso_last = false;
unsigned fpv09_torso_passes = 0;
bool fpv09_torso_visible() {
    // The old 0/1/2 torso setting cannot reopen the blade body in the legacy path.
    if (kja_fpall::arms_only(kja_fpall::blade_arms_only_enabled, (polled_equipment.flags & KJA_EQUIP_VALID) != 0,
                             polled_equipment.right.weapon_class, polled_equipment.left.weapon_class))
        return false;
    if (kja_fpv09::config.torso_visible <= 0) return false;
    const bool valid = (polled_equipment.flags & KJA_EQUIP_VALID) != 0;
    const bool on = kja_fpv09::torso_visible(kja_fpv09::config, valid, polled_equipment.right.weapon_class,
                                             polled_equipment.left.weapon_class, fpweap02_live());
    if (on != fpv09_torso_last) {
        fpv09_torso_last = on;
        log("FPV09 torso visible=%d mode=%d right_class=%u left_class=%u presenting=%d (two-sided arms %s while the torso is drawn)",
            int(on), kja_fpv09::config.torso_visible, valid ? polled_equipment.right.weapon_class : 0u,
            valid ? polled_equipment.left.weapon_class : 0u, int(fpweap02_live()), on ? "off" : "as configured");
    }
    if (on) ++fpv09_torso_passes;
    return on;
}
void fpv09_configure(const wchar_t* ini) {
    auto& c = kja_fpv09::config;
    c.vfov = kja_fpv09::clamp_vfov(int(GetPrivateProfileIntW(L"kja", L"first_person_vfov", 0, ini)));
    c.vfov_saber = kja_fpv09::clamp_vfov(int(GetPrivateProfileIntW(L"kja", L"first_person_vfov_saber", 0, ini)));
    c.hfov_max = kja_fpv09::clamp_hfov_max(int(GetPrivateProfileIntW(L"kja", L"first_person_hfov_max", 105, ini)));
    c.blend_ms = kja_fpv09::clamp_blend(int(GetPrivateProfileIntW(L"kja", L"first_person_fov_blend_ms", 250, ini)));
    c.near_cm = kja_fpv09::clamp_near(int(GetPrivateProfileIntW(L"kja", L"first_person_near_cm", 5, ini)));
    c.torso_visible = kja_fpv09::clamp_torso(int(GetPrivateProfileIntW(L"kja", L"first_person_torso_visible", 0, ini)));
    fpv09_blend.reset();
    fpv09_last = {};
    log("FPV09 config v002 first_person_vfov=%d first_person_vfov_saber=%d first_person_hfov_max=%d first_person_fov_blend_ms=%d first_person_near_cm=%d(clamp 2..5) first_person_torso_visible=%d mode=%s",
        c.vfov, c.vfov_saber, c.hfov_max, c.blend_ms, c.near_cm, c.torso_visible, c.vfov ? "horplus" : "hfov");
}
