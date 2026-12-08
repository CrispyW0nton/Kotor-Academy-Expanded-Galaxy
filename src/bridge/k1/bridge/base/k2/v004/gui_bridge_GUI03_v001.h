// Included in bridge anonymous namespace after log/control/game_ini.
bool gui03_enabled = false;
kja_gui03::Preference gui03_preference;
void (*gui03_on_request)() = nullptr;
void (*gui03_off_request)() = nullptr;
// The result of every Live toggle is said on screen (drawn by LIVEKEEP01's line, see toggle49_note).
bool toggle49_enabled = true, toggle49_on = false;
uint64_t toggle49_until = 0;
bool (*gui03_fallback)() = nullptr;
bool (*gui03_live_waiting)() = nullptr; // F10 OFF cancels a carried request even during a transient fallback
bool gui03_read() {
    return gui03_preference.live &&
           ((gui03_live_waiting && gui03_live_waiting()) || !(gui03_fallback && gui03_fallback()));
}
void gui03_log(const char* message) {
    log("%s", message);
}
bool gui03_ready() {
    return native_enabled && (!handoff.enabled || handoff.qualified) && combat_stream.enabled &&
           combat_stream.native_damage && !combat_stream.faulted;
}
void gui03_reconcile() {
    if (!gui03_enabled || GetCurrentThreadId() != game_thread) return;
    control.combat_mode = KJA_COMBAT_ACTION; // CM01 hybrid is never selected by GUI03.
    if (!gui03_preference.live) {
        if (control.requested && !handoff.off_pending) handoff_off();
    } else if (gui03_preference.activate(control.requested, handoff.off_pending, gui03_ready() || gui03_on_request)) {
        log("GUI03 LiveCombat=1 requested; VERT02 reverse acknowledgement required");
        if (gui03_on_request)
            gui03_on_request();
        else
            control.request_on();
    }
}
bool gui03_set(bool live, const char* source) {
    if (GetCurrentThreadId() != game_thread || !gui03_enabled) {
        log("GUI03 setting unavailable; install GUI03 marker first");
        return false;
    }
    const wchar_t* value = live ? L"1" : L"0";
    if (!WritePrivateProfileStringW(L"Kotor Academy", L"LiveCombat", value, game_ini)) {
        log("GUI03 save failed error=%lu; preference unchanged", GetLastError());
        return false;
    }
    wchar_t got[16]{};
    GetPrivateProfileStringW(L"Kotor Academy", L"LiveCombat", L"", got, 16, game_ini);
    if (wcscmp(got, value)) {
        log("GUI03 save readback failed; preference unchanged");
        return false;
    }
    gui03_preference.changed(live);
    if (!live && gui03_off_request) gui03_off_request();
    if (live && control.requested && gui03_on_request) {
        gui03_on_request();
        gui03_preference.armed = false;
    }
    gui03_reconcile();
    if (!live) {
        output.command = KJA_CMD_NONE;
        control.external_pending = false;
    }
    log("GUI03 set LiveCombat=%d source=%s requested=%d off_pending=%d ready=%d", live, source, control.requested,
        handoff.off_pending, gui03_ready());
    if (toggle49_enabled) {
        toggle49_on = live;
        toggle49_until = GetTickCount64() + (live ? 6000 : 2500);
        log("TOGGLE49 note=%s source=%s active=%d", live ? "on_starting" : "off", source, int(control.active));
    }
    kja_gui03::tick();
    return true;
}
bool gui03_toggle() {
    return gui03_set(!gui03_read(), "checkbox");
}
void gui03_initialize() {
    control.combat_mode = KJA_COMBAT_ACTION;
    wchar_t marker[MAX_PATH];
    path(marker, L"kja_gui03_v001.enable");
    FILE* file = _wfopen(marker, L"rb");
    if (!file) return;
    char token[32]{};
    size_t n = fread(token, 1, sizeof(token), file);
    fclose(file);
    static constexpr char expected[] = "KJA_GUI03_V001\n";
    if (n != sizeof(expected) - 1 || memcmp(token, expected, n)) {
        log("GUI03 invalid marker; withheld");
        return;
    }
    // Old marker must be retired by the receipt-aware migration at a restart.
    wchar_t old[MAX_PATH];
    path(old, L"kja_gui01_v001.enable");
    if (GetFileAttributesW(old) != INVALID_FILE_ATTRIBUTES) {
        log("GUI03 GUI01 migration incomplete; restore GUI01 first");
        return;
    }
    kja_gui03::read_live = gui03_read;
    kja_gui03::toggle = gui03_toggle;
    kja_gui03::report = gui03_log;
    if (!kja_gui03::install(game_thread)) {
        log("GUI03 native hook qualification rejected");
        return;
    }
    wchar_t value[32]{};
    GetPrivateProfileStringW(L"Kotor Academy", L"LiveCombat", L"1", value, 32, game_ini);
    gui03_preference.changed(kja_gui03::parse(value));
    gui03_enabled = true;
    if (wcscmp(value, L"0") && wcscmp(value, L"1")) log("GUI03 invalid LiveCombat; using default 1");
    if (!handoff.enabled)
        log("GUI03 safe_handoff=0: Live Combat uses the plain hand-off until VERT03 (resume deadlock) is integrated");
    if (!gui03_ready())
        log("GUI03 prerequisites native=%d safe_handoff=%d qualified=%d combat_bridge=%d combat_native=%d fault=%d",
            native_enabled, handoff.enabled, handoff.qualified, combat_stream.enabled, combat_stream.native_damage,
            combat_stream.faulted);
    gui03_reconcile();
    log("KJA_GUI03_V001 hooks ready; LiveCombat=%d requested=%d default=1; no GUI file replacement", gui03_read(),
        control.requested);
}
void gui03_world() {
    if (!gui03_enabled) return;
    // VERT02 invalidates at LoadGame/TransitionModule entry, including same-ID same-module reloads. No old actor
    // pointer is retained here.
    const bool changed = gui03_preference.epoch != handoff.epoch;
    gui03_preference.world(handoff.epoch);
    if (changed && gui03_preference.live && control.requested && gui03_on_request && !handoff.off_pending) {
        control.active = false;
        gui03_on_request();
        gui03_preference.armed = false;
    }
    gui03_reconcile();
}
void gui03_service() {
    if (!gui03_enabled || GetCurrentThreadId() != game_thread) return;
    // Frame input routing runs after VERT02's step. Preserve its neutral-input transaction contract all the way to
    // publication.
    if (handoff.off_pending || handoff.tx.pending) {
        memset(output.keys_down, 0, sizeof(output.keys_down));
        output.mouse_buttons = 0;
    }
    static unsigned last = ~0u;
    const unsigned state = (gui03_read() ? 1u : 0u) | (control.requested ? 2u : 0u) | (control.active ? 4u : 0u) |
                           (handoff.off_pending ? 8u : 0u) | (output.player_owner << 4);
    if (state != last) {
        log("GUI03 state LiveCombat=%d requested=%d active=%d off_pending=%d owner=%u epoch=%u", gui03_read(),
            control.requested, control.active, handoff.off_pending, output.player_owner, handoff.epoch);
        last = state;
    }
    kja_gui03::tick();
}
