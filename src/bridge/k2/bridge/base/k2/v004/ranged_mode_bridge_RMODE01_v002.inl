// Included in bridge namespace after INPUT02 and INT03 HUD. No new native hook or UI resource replacement. Supersedes
// ranged_mode_bridge_RMODE01_v001.inl.
//  - An unknown key name is "unknown_key_name", not "disabled".
//  - the reserved list adds kja_ranged_mode_key::ini_reserved (keys read outside the INPUT01 table, from INI values).
//  - the press log names the real key;
//  - [kja] ranged_mode_refusal_notice (default 1): when the key is refused for any reason other than
//    ranged_mode_key=none, one orange line at the fire-mode label position for 8 s the first time a ranged weapon is
//    drawn in the Action context, plus one F6-console line and the log line "RMODE02 refusal notice shown". Once per
//    session.
// Mode selection, the HUD label.
bool ranged_mode_hud = true;
uint64_t ranged_mode_banner_until = 0;
kja_input02::Edge ranged_mode_press;
std::string ranged_mode_key_label;
kja_int03_hud::Overlay ranged_mode_previous = nullptr;
void devcon_print(const std::string&); // devcon_runtime_DEVCON01_v001.inl (same anonymous namespace, root:2150)
bool ranged_mode_refusal_notice = true, ranged_mode_refusal_pending = false;
uint64_t ranged_mode_refusal_until = 0;
std::string ranged_mode_refusal_screen, ranged_mode_refusal_console, ranged_mode_refusal_why;
void ranged_mode_overlay(uintptr_t mi, float dt) {
    if (ranged_mode_previous) ranged_mode_previous(mi, dt);
    namespace bn = kja_blaster_native;
    if (ranged_mode_hud && input02_active && party01_valid && input02_drawn && !host.gui && !host.paused &&
        !host.scripted_reason) {
        char ml[112];
        int w = 0, h = 0;
        if (kja_meleefeat57::hud(ml, sizeof(ml), ranged_mode_key_label.c_str(), polled_equipment.player_id) &&
            kja_int03_hud::native_gui_size(w, h)) {
            const bool banner = GetTickCount64() < kja_meleefeat57::banner_until;
            const float rgb[] = {banner ? 1.f : .55f, banner ? 1.f : .9f, banner ? .4f : 1.f};
            kja_int03_hud::Point at{float(w) * .122f, float(h) - 196.f * std::clamp(h / 1080.f, .75f, 1.5f) -
                                                          float(std::clamp(hud06_desired, 0, 400))};
            kja_int03_hud::gl_text(ml, at, rgb, .9f, w, h);
            return;
        }
    }
    if (!ranged_mode_hud || !bn::mode_enabled || !bn::state.enabled || !bn::modes.mask || !input02_active ||
        !party01_valid || !input02_drawn || host.gui || host.paused || host.scripted_reason ||
        bn::state.player != polled_equipment.player_id || bn::state.revision != polled_equipment.revision ||
        !kja_cb::fresh(bn::state.qpc, kja_cb::now(), kja_cb::frequency()))
        return;
    int w = 0, h = 0;
    if (!kja_int03_hud::native_gui_size(w, h)) return;
    char line[96];
    snprintf(line, sizeof(line), "[%s] Fire mode: %s%s", ranged_mode_key_label.c_str(),
             kja_ranged_modes::name(bn::modes.selected),
             bn::modes.mask == kja_ranged_modes::standard_bit ? " (learn feats for more modes)"
             : bn::modes.selected == kja_blaster::Power       ? " (hold to charge)"
             : bn::modes.selected == kja_blaster::Rapid       ? " (hold)"
                                                              : "");
    const bool banner = GetTickCount64() < ranged_mode_banner_until;
    const float rgb[] = {banner ? 1.f : .55f, banner ? 1.f : .9f, banner ? .4f : 1.f};
    // gl_text centres on x. Was .23 w, h-158. Box centre measured on his capture: 0.117 w, 0.958 h; .122 w keeps the
    // longest line (Standard, learn feats) on screen. Was .41 w, h-112 (HUDPOS01). Box centre on his capture (1905 x
    // 1009): 231, 826 = 0.121 w, 0.819 h = h - 196 px at 1080. Was h - 46 (HUDPOS02, under the bar). In windowed mode
    // HUD06 lifts the bottom HUD by hud06_desired (71 px in his session), the label did not follow. It now moves with
    // the bar.
    kja_int03_hud::Point at{float(w) * .122f, float(h) - 196.f * std::clamp(h / 1080.f, .75f, 1.5f) -
                                                  float(std::clamp(hud06_desired, 0, 400))};
    kja_int03_hud::gl_text(line, at, rgb, .9f, w, h);
}
// The refusal notice, drawn at the fire-mode label position.
void ranged_mode_refusal_overlay(uintptr_t mi, float dt) {
    if (ranged_mode_previous) ranged_mode_previous(mi, dt);
    if (!ranged_mode_refusal_until || GetTickCount64() >= ranged_mode_refusal_until) return;
    if (!input02_active || !party01_valid || host.gui || host.paused || host.scripted_reason) return;
    int w = 0, h = 0;
    if (!kja_int03_hud::native_gui_size(w, h)) return;
    const float rgb[] = {1.f, .45f, .2f};
    kja_int03_hud::Point at{float(w) * .122f, float(h) - 196.f * std::clamp(h / 1080.f, .75f, 1.5f) -
                                                  float(std::clamp(hud06_desired, 0, 400))};
    kja_int03_hud::gl_text(ranged_mode_refusal_screen.c_str(), at, rgb, .9f, w, h);
}
// This file sits in an unnamed namespace; the function is defined at global scope in mdmove13s1_bridge_v002.inl, which
// sets this pointer at static init.
bool (*keybind50_console_reserved_fn)(int) = nullptr;
void ranged_mode_configure(const wchar_t* ini, kja_input::MenuKey menu,
                           const kja_ranged_mode_key::Reserved& menu_reserved) {
    namespace bn = kja_blaster_native;
    bn::mode_enabled = false;
    bn::modes = {};
    ranged_mode_refusal_pending = false;
    ranged_mode_refusal_until = 0;
    ranged_mode_refusal_screen.clear();
    ranged_mode_refusal_console.clear();
    ranged_mode_refusal_why.clear();
    if (!GetPrivateProfileIntW(L"kja", L"ranged_modes", 1, ini)) return;
    wchar_t text[48];
    GetPrivateProfileStringW(L"kja", L"ranged_mode_key", L"B", text, 48, ini);
    char key[48];
    unsigned i = 0;
    for (; text[i] && i < 47; ++i) key[i] = text[i] < 128 ? char(text[i]) : '?';
    key[i] = 0;
    int reserved[64]{}, count = 0;
    auto reserve = [&](UINT vk) {
        if (!vk || vk > 254) return;
        const UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
        if (sc && sc < 256 && count < 64) reserved[count++] = int(sc);
    };
    reserve(toggle_vk);
    reserve(pause_vk);
    reserve(testkit_vk);
    reserve(debug_script_vk[0]);
    reserve(debug_script_vk[1]);
    reserve(debug_form_vk);
    if (kja_heat_keys::on() && kja_heat_keys::k().vent) reserve(UINT(kja_heat_keys::k().vent_vk));
    if (fphud02_cfg.party_keys)
        for (auto k : fphud02_cfg.party_key)
            if (count < 64) reserved[count++] = k;
    // + every key read outside the INPUT01 table, from the INI values (DEVCON01 / SABERFORMS01 / SPAWNPICK / GRENADE01
    // configure after this point; their cfg structs are not set yet). The offline stage gate uses the same function.
    kja_ranged_mode_key::Reserved ini_keys;
    kja_ranged_mode_key::ini_reserved(ini, ini_keys);
    for (unsigned n = 0; n < ini_keys.count && count < 64; ++n) reserved[count++] = ini_keys.key[n];
    if (menu.saved)
        for (unsigned n = 0; n < menu_reserved.count && count < 64; ++n) reserved[count++] = menu_reserved.key[n];
    std::string why;
    const int dik = menu.saved ? menu.dik : kja_input::key_code(key);
    if (menu.saved && dik > 0 &&
        (dik == 0x57 || dik == 0xc5 || (keybind50_console_reserved_fn && keybind50_console_reserved_fn(dik))))
        why = "reserved_key";
    else
        bn::mode_enabled = kja_ranged_mode_key::bind(input01, dik, reserved, unsigned(count), why);
    log("KEYBIND50 action=ranged_mode source=%s requested=%d accepted=%d result=%s", menu.saved ? "keyboard" : "legacy",
        dik, bn::mode_enabled ? dik : 0, bn::mode_enabled ? "bound" : why.c_str());
    ranged_mode_hud = GetPrivateProfileIntW(L"kja", L"ranged_mode_hud", 1, ini) != 0;
    ranged_mode_refusal_notice = GetPrivateProfileIntW(L"kja", L"ranged_mode_refusal_notice", 1, ini) != 0;
    ranged_mode_key_label = dik == -2 ? (menu.saved ? "Invalid" : key) : kja_input::key_name(dik);
    if (bn::mode_enabled) {
        ranged_mode_previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = ranged_mode_overlay;
    } else if (ranged_mode_refusal_notice && why != "disabled") {
        const std::string shown = ranged_mode_key_label.substr(0, 12);
        ranged_mode_refusal_why = why;
        ranged_mode_refusal_screen = why == "unknown_key_name" ? "Fire modes off: '" + shown + "' is not a key name"
                                     : why == "invalid_table"  ? "Fire modes off: the keymap is invalid"
                                                               : "Fire modes off: key " + shown + " is taken";
        if (menu.saved)
            ranged_mode_refusal_console = "KEYBIND50 ranged mode binding refused (" + why +
                                          "). Choose a free key in Options > Keyboard and restart the game.";
        else
            ranged_mode_refusal_console =
                "RMODE02 fire modes off: kja_bridge.ini [kja] ranged_mode_key=" + std::string(key) + " refused (" +
                why + "). Pick a free key there; nothing else changed.";
        ranged_mode_refusal_pending = true;
        ranged_mode_previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = ranged_mode_refusal_overlay;
    }
    log("RMODE01 %s key=%s reason=%s signature=%u Standard/owned Power Blast/owned Sniper Shot; native damage",
        bn::mode_enabled ? "ready" : "disabled", ranged_mode_key_label.c_str(), why.c_str(), input01.signature);
    log("RMODE02 config v002 key=%s dik=%d binder=dead_keys(WALKMODIFY,ActionLeft,Freelook) reserved=%d ini_reserved=%s refusal_notice=%d pending=%d",
        ranged_mode_key_label.c_str(), dik, count, ini_keys.describe().c_str(), int(ranged_mode_refusal_notice),
        int(ranged_mode_refusal_pending));
}
void ranged_mode_sample(bool blocked) {
    namespace bn = kja_blaster_native;
    bool down = false;
    AcquireSRWLockShared(&input_lock);
    down = input02_down("firemode");
    ReleaseSRWLockShared(&input_lock);
    const bool active = bn::mode_enabled && input02_active && party01_valid && input02_drawn && !blocked;
    if (ranged_mode_press.step(down, active) && bn::modes.mask && bn::modes.id.actor == polled_equipment.player_id &&
        bn::modes.id.revision == polled_equipment.revision) {
        ranged_mode_banner_until = GetTickCount64() + 1500;
        __try {
            kja_vfx_native::sound("k18_click", host.feet);
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
        log("RMODE01 press key=%s owned_mask=0x%x current=%s", ranged_mode_key_label.c_str(), bn::modes.mask,
            kja_ranged_modes::name(bn::modes.selected));
    }
    bn::mode_input(active, down, polled_equipment.player_id, polled_equipment.revision);
    kja_meleefeat57::input(active, down, polled_equipment.player_id); // The same key cycles melee feats in Live Combat
    static uint32_t reported = 0;
    if (reported != bn::mode_changes) {
        reported = bn::mode_changes;
        ranged_mode_banner_until = GetTickCount64() + 1500;
        log("RMODE01 player=%08x revision=%u mode=%s owned_mask=0x%x changes=%u", bn::modes.id.actor,
            bn::modes.id.revision, kja_ranged_modes::name(bn::modes.selected), bn::modes.mask, reported);
    }
    // RMODE02 refusal notice: the first time a ranged weapon is drawn in the Action context. Gated on the blaster
    // publication and the polled class, never on modes.mask (the selector never runs while the key is refused, so mask
    // stays 0).
    if (ranged_mode_refusal_pending && !blocked && input02_active && party01_valid && input02_drawn && !host.gui &&
        !host.paused && !host.scripted_reason && bn::state.enabled && bn::state.player == polled_equipment.player_id &&
        kja_cb::fresh(bn::state.qpc, kja_cb::now(), kja_cb::frequency())) {
        const auto& weapon =
            polled_equipment.right.weapon_class == KJA_W_NONE ? polled_equipment.left : polled_equipment.right;
        if (kja_blaster::ranged(weapon.weapon_class)) {
            ranged_mode_refusal_pending = false;
            ranged_mode_refusal_until = GetTickCount64() + 8000;
            log("RMODE02 refusal notice shown key=%s reason=%s class=%u seconds=8 (once per session)",
                ranged_mode_key_label.c_str(), ranged_mode_refusal_why.c_str(), unsigned(weapon.weapon_class));
            devcon_print(ranged_mode_refusal_console);
        }
    }
}
