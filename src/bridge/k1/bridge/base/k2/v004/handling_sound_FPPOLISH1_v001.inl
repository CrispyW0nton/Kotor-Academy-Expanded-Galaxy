// Existing VFX01 positional playback; bounded one-shot grains require no new stop hook.
bool fpsound1_handling = true, fpsound1_vent = true, fpsound1_barrel = true;
struct FpSound1 {
    uint32_t frame = 0, actor = 0, revision = 0, epoch = 0, area = 0, seq = 0;
    uint64_t session = 0;
    uint32_t serial = 0;
    unsigned action = 0, cues = 0;
    double shot_until = 0, next_grain = 0;
    bool spinning = false, was_fp = false;
};
FpSound1 fpsound1;
void fpsound1_configure(const wchar_t* ini) {
    fpsound1 = {};
    fpsound1_handling = GetPrivateProfileIntW(L"kja", L"fp_polish_handling_sound", 1, ini) != 0;
    fpsound1_vent = GetPrivateProfileIntW(L"kja", L"fp_polish_vent_sound", 1, ini) != 0;
    fpsound1_barrel = GetPrivateProfileIntW(L"kja", L"fp_polish_barrel_sound", 1, ini) != 0;
    log("FPPOLISH1 sound handling=%d vent=%d barrel=%d route=VFX01.sound_gain assets=CC0_PCM grains_ms=120",
        int(fpsound1_handling), int(fpsound1_vent), int(fpsound1_barrel));
}
bool fpsound1_context() {
    return control.active && output.player_owner == KJA_OWNER_JA && !kja_script_blocked(&output) && !host.gui &&
           host.foreground && !host.paused && input02_drawn && kja_valid_loadout(&polled_equipment);
}
void fpsound1_bind() {
    const auto& e = polled_equipment;
    if (fpsound1.actor != e.player_id || fpsound1.revision != e.revision || fpsound1.epoch != module_rt.epoch ||
        fpsound1.session != combat_stream.cursor.session || fpsound1.area != vfx01.area) {
        fpsound1 = {};
        fpsound1.actor = e.player_id;
        fpsound1.revision = e.revision;
        fpsound1.epoch = module_rt.epoch;
        fpsound1.session = combat_stream.cursor.session;
        fpsound1.area = vfx01.area;
    }
}
bool fpsound1_play(const char* name, float gain) {
    const bool ok = kja_vfx_native::sound_gain(name, host.feet, 15, gain);
    // Configuration plus bounded failure diagnostics; native replay never retries a refused cue.
    static unsigned failures = 0;
    if (!ok && failures < 4) {
        ++failures;
        log("FPPOLISH1 sound refused resref=%s step=%d", name, kja_vfx_native::fail_sound);
    }
    return ok;
}
void fpsound1_fire_raw(const kja_vfx_event& e, const kja_loadout& gear) {
    if (!fpsound1_barrel || !fpsound1_context()) return;
    const auto m = kja_fpauthored::match_fire(e, gear, vfx01.epoch);
    if (!m.ok() || m.hand || (e.weapon_class != KJA_W_HEAVY && e.weapon_class != KJA_W_REPEATER)) return;
    char model[17]{};
    if (!fpgrip01_model_of(gear.right.object_id, model, 1) ||
        (_stricmp(model, "w_hvrptbltr_001") && _stricmp(model, "w_hvrptbltr_002") &&
         _stricmp(model, "w_hvrptbltr_003")))
        return;
    fpsound1_bind();
    if (fpsound1.seq == e.sequence) return;
    fpsound1.seq = e.sequence;
    fpsound1.shot_until = double(kja::now()) / double(kja::frequency()) + .35;
}
void fpsound1_fire(const kja_vfx_event& e, const kja_loadout& gear) {
    __try {
        fpsound1_fire_raw(e, gear);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fpsound1 = {};
    }
}
void fpsound1_tick_raw() {
    if (!fpsound1_context()) {
        fpsound1 = {};
        return;
    }
    fpsound1_bind();
    if (fpsound1.frame == frame) return;
    fpsound1.frame = frame;
    const double now = double(kja::now()) / double(kja::frequency());
    const bool heavy =
        polled_equipment.right.weapon_class == KJA_W_HEAVY || polled_equipment.right.weapon_class == KJA_W_REPEATER;
    const bool spin = fpsound1_barrel && heavy && now < fpsound1.shot_until;
    if (spin && !fpsound1.spinning) {
        fpsound1_play("kfp1_spinup", .45f);
        fpsound1.next_grain = now + .14;
    } else if (!spin && fpsound1.spinning)
        fpsound1_play("kfp1_spindn", .40f);
    if (spin && now >= fpsound1.next_grain) {
        fpsound1_play("kfp1_spinlp", .28f);
        fpsound1.next_grain = now + .12;
    }
    fpsound1.spinning = spin;
    const bool fp = fpv01_render && fpweap02_live() && fpsuper01_lease.active;
    if (!fp) {
        fpsound1.action = fpsound1.serial = fpsound1.cues = 0;
        fpsound1.was_fp = false;
        return;
    }
    const unsigned a = kja_fpsuper::proc_action;
    const auto serial = fpsuper01_serial;
    if (!fpsound1.was_fp || serial != fpsound1.serial || a != fpsound1.action) {
        fpsound1.serial = serial;
        fpsound1.action = a;
        fpsound1.cues = 0;
        if (a == kja_fpsuper::flourish && fpsound1_handling) fpsound1_play("kfp1_cloth", .40f);
        if (a == kja_fpsuper::overheat && fpsound1_vent) fpsound1_play("kfp1_vent", .50f);
    }
    fpsound1.was_fp = true;
    const double t = kja_fpsuper::proc_t;
    if (a == kja_fpsuper::flourish && fpsound1_handling && t >= .35 && !(fpsound1.cues & 1u)) {
        fpsound1.cues |= 1;
        fpsound1_play("kfp1_click", .35f);
    }
    if (a == kja_fpsuper::overheat && fpsound1_vent) {
        for (unsigned k = 0; k < 4; ++k) {
            const double at = .45 + .4 * k;
            if (t >= at && !(fpsound1.cues & (1u << k))) {
                fpsound1.cues |= 1u << k;
                if (t - at < .15) fpsound1_play("kfp1_tick", .30f);
            }
        }
    }
}
void fpsound1_tick() {
    __try {
        fpsound1_tick_raw();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fpsound1 = {};
    }
}
