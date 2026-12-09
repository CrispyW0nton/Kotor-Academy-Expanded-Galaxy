// Included in the bridge anonymous namespace right after gui_bridge_GUI03_v001.h. The player's third-person camera
// distance for JKA mode: persisted like GUI03's LiveCombat in swkotor2.ini [Kotor Academy] CameraDistance
// (centimetres), changed from the Gameplay options row (camera_distance_native_DUELCAM13O_v001.h) or "kja camdist <m>",
// applied live by pushing "set kja_duelcam13o_dist_cm <cm>" through the existing EXEC slot (free-slot rule of the
// s_volume / player_vocal commands: never over a pending command), again after a JA restart. The bridge writes no
// camera; JA's CAM02/CAM01 path applies it with every world check (kja_duelcam_DUELCAM13O_v001.h). [kja] duelcam13o=1
// (0: no push, no menu row; JA keeps its own cvar), duelcam13o_menu=1, duelcam13o_dist_cm=350 (used until the player
// picks a value), duelcam13o_log=1.
struct Duelcam13o {
    bool enabled = false, menu = false, logged_push = false;
    int cm = 350, sent = -1, log = 1;
    uint32_t ja_frame = 0;
};
Duelcam13o duelcam13o;
constexpr int duelcam13o_presets[5] = {260, 319, 350, 400, 460};
int duelcam13o_clamp(int cm) {
    return cm < 150 ? 150 : (cm > 600 ? 600 : cm);
}
int duelcam13o_get() {
    return duelcam13o.cm;
}
bool duelcam13o_set(int cm, const char* source) {
    if (GetCurrentThreadId() != game_thread) return false;
    cm = duelcam13o_clamp(cm);
    wchar_t value[16];
    swprintf_s(value, L"%d", cm);
    if (!WritePrivateProfileStringW(L"Kotor Academy", L"CameraDistance", value, game_ini)) {
        log("DUELCAM13O save failed error=%lu; CameraDistance unchanged (%d cm)", GetLastError(), duelcam13o.cm);
        return false;
    }
    wchar_t got[16]{};
    GetPrivateProfileStringW(L"Kotor Academy", L"CameraDistance", L"", got, 16, game_ini);
    if (wcscmp(got, value)) {
        log("DUELCAM13O save readback failed; CameraDistance unchanged (%d cm)", duelcam13o.cm);
        return false;
    }
    const int old = duelcam13o.cm;
    duelcam13o.cm = cm;
    duelcam13o.sent = -1;
    log("DUELCAM13O set CameraDistance=%d cm (was %d) source=%s saved=swkotor2.ini push=pending", cm, old, source);
    return true;
}
void duelcam13o_cycle() {
    int next = duelcam13o_presets[0];
    for (int p : duelcam13o_presets)
        if (p > duelcam13o.cm) {
            next = p;
            break;
        }
    duelcam13o_set(next, "options_menu");
}
void duelcam13o_note(const char* s) {
    log("%s", s);
}
// "kja camdist" prints; "kja camdist 4" / "kja camdist 4.0" metres or "kja camdist 400" centimetres sets and saves.
bool duelcam13o_console(const char* rest) {
    if (!rest || (*rest && *rest != ' ')) return false;
    while (*rest == ' ') ++rest;
    if (!*rest) {
        log("DUELCAM13O CameraDistance=%d cm sent=%d enabled=%d menu=%d presets=260,319,350,400,460 usage: kja camdist <metres|cm>",
            duelcam13o.cm, duelcam13o.sent, int(duelcam13o.enabled), int(duelcam13o.menu));
        return true;
    }
    const double v = atof(rest);
    if (!(v > 0)) {
        log("DUELCAM13O usage: kja camdist <metres 1.5..6 | centimetres 150..600>");
        return true;
    }
    duelcam13o_set(int(v <= 10 ? v * 100 + .5 : v + .5), "console");
    return true;
}
void duelcam13o_configure(const wchar_t* ini) {
    duelcam13o.enabled = GetPrivateProfileIntW(L"kja", L"duelcam13o", 1, ini) != 0;
    duelcam13o.menu = GetPrivateProfileIntW(L"kja", L"duelcam13o_menu", 1, ini) != 0;
    duelcam13o.log = GetPrivateProfileIntW(L"kja", L"duelcam13o_log", 1, ini);
    const int def = duelcam13o_clamp(int(GetPrivateProfileIntW(L"kja", L"duelcam13o_dist_cm", 350, ini)));
    wchar_t saved[16]{};
    GetPrivateProfileStringW(L"Kotor Academy", L"CameraDistance", L"", saved, 16, game_ini);
    const int s = saved[0] ? _wtoi(saved) : 0;
    duelcam13o.cm = s > 0 ? duelcam13o_clamp(s) : def;
    bool row = false;
    if (duelcam13o.enabled && duelcam13o.menu && kja_gui03::installed) {
        kja_camdist13o::get_cm = duelcam13o_get;
        kja_camdist13o::cycle = duelcam13o_cycle;
        kja_camdist13o::report = duelcam13o_note;
        kja_camdist13o::install();
        row = true;
    }
    log("DUELCAM13O config v001 enabled=%d menu=%d menu_row=%s CameraDistance=%d cm source=%s default_cm=%d (13n: 319 cm) push=EXEC set kja_duelcam13o_dist_cm",
        int(duelcam13o.enabled), int(duelcam13o.menu),
        row ? "armed(Gameplay options)"
            : (kja_gui03::installed ? "off" : "unavailable(GUI03 hooks not installed; use kja camdist)"),
        duelcam13o.cm, s > 0 ? "swkotor2.ini" : "kja_bridge.ini", def);
}
// After gui03_service each frame: push the value when it changed or JA restarted (its frame counter went back), through
// a free EXEC slot.
void duelcam13o_service() {
    if (!duelcam13o.enabled || GetCurrentThreadId() != game_thread || !shared || !kja::header(*shared)) return;
    kja_ja_block ackb{};
    if (!kja::read(shared->ja, ackb) || kja::age_ms(ackb.qpc, kja::now(), kja::frequency()) > KJA_STALE_MS ||
        !(ackb.flags & KJA_JA_RUNNING))
        return;
    if (ackb.frame < duelcam13o.ja_frame) {
        duelcam13o.sent = -1;
        kja_ads57::sent_h = -100000;
    } // JA restarted: its cvar came back from its own config
    duelcam13o.ja_frame = ackb.frame;
    const int ads_cm = kja_ads57::cm(duelcam13o.cm), ads_h = kja_ads57::horz(); // Blended aim distance / shoulder
    if (duelcam13o.sent == ads_cm && kja_ads57::sent_h == ads_h) return;
    if (control.pending(output, &ackb, kja::now(), kja::frequency()) || control.motion.waiting) return;
    const bool shoulder_changed = kja_ads57::sent_h != ads_h; // Distance + shoulder in one EXEC batch
    output.command = KJA_CMD_EXEC;
    sprintf_s(output.command_text, "set kja_duelcam13o_dist_cm %d;set cg_thirdPersonHorzOffset %d", ads_cm, ads_h);
    control.stamp_command(output, kja::now());
    control.external_pending = true;
    duelcam13o.sent = ads_cm;
    kja_ads57::sent_h = ads_h;
    if (duelcam13o.log && (!kja_ads57::aiming || kja_ads57::full || shoulder_changed))
        log("DUELCAM13O push dist_cm=%d shoulder=%d seq=%u ja_frame=%u ads57=%d ease=%.2f", ads_cm, ads_h,
            output.command_seq, ackb.frame, int(kja_ads57::aiming), double(kja_ads57::camera_ease()));
}
