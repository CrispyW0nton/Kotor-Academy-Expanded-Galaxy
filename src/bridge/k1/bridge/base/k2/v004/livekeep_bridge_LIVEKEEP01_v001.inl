// Included after HANDOFF02 + MODCOV01 in the compiled JR01 root's anonymous namespace. All calls run on the existing
// game thread. No new native address or hook.
kja_livekeep::Frame livekeep01_frame_state;
bool livekeep01_deadline() {
    return livekeep01.defer_deadline(livekeep01_frame_state);
}
bool livekeep01_checkbox() {
    return livekeep01.enabled && livekeep01.wanted && livekeep01.waiting;
}
const char* livekeep01_note() {
    if (!livekeep01.enabled || !module_rt.notice.display || !livekeep01.wanted || !livekeep01.waiting ||
        !host.player_valid || module_rt.raw_loading || control.active || livekeep01_frame_state.refused)
        return nullptr;
    if (kja_ready13r::quiet_area_note(jkaready13r_enabled, livekeep01_frame_state.scene, module_rt.ready(),
                                      module_rt.arming())) {
        static uint32_t visit = ~0u;
        if (visit != module_rt.visit) {
            visit = module_rt.visit;
            log("JKAREADY13R note module=%s suppressed=area_already_ready gui_resume=1 ownership=unchanged",
                module_rt.module);
        }
        return nullptr;
    }
    return livekeep01_frame_state.scene ? "JKA mode resumes after this scene" : "JKA mode is waiting for this area";
}
const char* toggle49_note() { // Same line and Render slot as the waiting note; a press is answered at once
    const char* keep = livekeep01_note();
    if (!toggle49_enabled || !toggle49_until || GetTickCount64() >= toggle49_until || !host.player_valid ||
        module_rt.raw_loading)
        return keep;
    if (!toggle49_on) return "JKA mode OFF";
    if (control.active) {
        toggle49_until = 0;
        return keep;
    }
    return keep ? keep : "JKA mode ON - starting";
}
void livekeep01_configure(const wchar_t* ini) {
    livekeep01.enabled = GetPrivateProfileIntW(L"kja", L"livekeep01", 1, ini) != 0;
    peer05_wait_unbounded = livekeep01_deadline;
    modcov_wait_note = toggle49_note;
    toggle49_enabled = GetPrivateProfileIntW(L"kja", L"toggle_note", 1, ini) != 0;
    log("TOGGLE49 config v001 toggle_note=%d", int(toggle49_enabled));
    gui03_live_waiting = livekeep01_checkbox;
    log("LIVEKEEP01 config v001 enabled=%d deadline=until_armed_or_refused_or_player_off save=LiveCombat_preference",
        int(livekeep01.enabled));
}
// At most liveon61_per_hold LIVEKEEP01 live-on requests per INT04 lease / menu hold. The retry re-requested live-on
// every frame of a hold (106per: 146 DLG01 13/0 toggles in 169 frames).
struct LiveOn61 {
    bool loaded = false, enabled = true, in = false;
    uint32_t per_hold = 1, max_ms = 8000, sent = 0, total = 0, suppressed = 0, holds = 0, target = 0;
    uint64_t since = 0, window = 0;
};
LiveOn61 lo61;
void liveon61_track() {
    if (!lo61.loaded) {
        lo61.loaded = true;
        wchar_t ini[MAX_PATH];
        path(ini, L"kja_bridge.ini");
        lo61.enabled = GetPrivateProfileIntW(L"kja", L"liveon61", 1, ini) != 0;
        lo61.per_hold = uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja", L"liveon61_per_hold", 1, ini)), 0, 20));
        lo61.max_ms =
            uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja", L"liveon61_max_ms", 8000, ini)), 1000, 60000));
        log("LIVEON61 v001 config enabled=%d per_hold=%u max_ms=%u (LIVEKEEP01 live-on requests per INT04 lease / menu hold)",
            int(lo61.enabled), lo61.per_hold, lo61.max_ms);
    }
    const bool hold = control.lease || control.lease_now() || kja_int04_flow::held();
    const uint64_t t = GetTickCount64();
    if (hold && !lo61.in) {
        lo61.in = true;
        lo61.since = lo61.window = t;
        lo61.sent = lo61.total = lo61.suppressed = 0;
        ++lo61.holds;
        lo61.target = kja_int04_flow::state.hold.target;
    } else if (!hold && lo61.in) {
        lo61.in = false;
        if (lo61.total || lo61.suppressed)
            log("LIVEON61 v001 hold end #%u target=%08x sent=%u suppressed=%u ms=%llu active=%d", lo61.holds,
                lo61.target, lo61.total, lo61.suppressed, (unsigned long long)(t - lo61.since), int(control.active));
    }
}
bool liveon61_allow() {
    if (!lo61.enabled || !lo61.in) return true;
    const uint64_t t = GetTickCount64();
    if (t - lo61.window >= lo61.max_ms) {
        lo61.window = t;
        lo61.sent = 0;
    }
    if (lo61.sent < lo61.per_hold) {
        ++lo61.sent;
        ++lo61.total;
        return true;
    }
    if (++lo61.suppressed == 1)
        log("LIVEON61 v001 retry held #%u target=%08x sent=%u lease=%d lease_now=%d held=%d", lo61.holds, lo61.target,
            lo61.total, int(control.lease), int(control.lease_now()), int(kja_int04_flow::held()));
    return false;
}
void livekeep01_prepare(bool loading, bool no_world) {
    if (!livekeep01.enabled) return;
    auto& f = livekeep01_frame_state;
    f = {};
    f.wanted = gui03_enabled ? gui03_preference.live : (control.requested || peer05_attempt.pending);
    f.requested = control.requested;
    f.pending = peer05_attempt.pending;
    f.active = control.active;
    f.boundary = loading || no_world || !host.player_valid;
    f.why = loading ? "loading" : no_world ? "no_world" : "no_player";
    f.blocked = host.gui || host.paused || host.dialogue || host.cutscene || host.scripted_reason ||
                !host.player_valid || !host.foreground || host.classic_round;
    f.scene = host.dialogue || host.cutscene || kja_modrt::Runtime::scene(host.scripted_reason);
    f.module = module_rt.module;
    f.visit = module_rt.visit;
    f.cls = kja_modcov::name(module_rt.cls());
    f.refused = module_rt.enabled && kja_modcov::refused(module_rt.cls());
    f.armed =
        !module_rt.enabled || module_rt.phase == kja_modrt::Phase::legacy || (module_rt.ready() && !module_rt.arming());
    livekeep01.observe(f, &log);
    if (f.refused) {
        if (peer05_attempt.pending) peer05_result("cancelled", "module-held");
        // guard still supplies LOADING: normal Authority/safe hand-back keeps K2 in control.
        return;
    }
    liveon61_track();
    if (livekeep01.retry(f) && !peer05_attempt.fallback && !handoff.off_pending && liveon61_allow()) {
        peer05_on();
        peer05_manual = false; // ordinary fresh token/ground/strict acknowledgement, never a direct activation
    }
}
void livekeep01_finish() {
    livekeep01.finish(control.active, livekeep01_frame_state.blocked, livekeep01_frame_state.armed,
                      peer05_attempt.fallback, &log);
}
