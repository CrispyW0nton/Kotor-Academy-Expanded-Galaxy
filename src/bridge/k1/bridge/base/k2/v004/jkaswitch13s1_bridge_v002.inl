// Included after ENGINE13S and JKAREADY13R inside the root namespace. Timers observe real authority; they never supply
// a readiness bit.
struct JKASwitch13S1Trace {
    uint64_t ticket = 0, start = 0, hide = 0, ready = 0, toggle = 0, held = 0;
    char module[32]{};
    bool dropped = false, ready_logged = false, toggle_pending = false, toggle_on = false;
};
JKASwitch13S1Trace jkaswitch13s1_trace;
void jkaswitch13s1_log(const char* reason, uint64_t toggle_ms = 0) {
    const auto& t = jkaswitch13s1_trace;
    const auto now = GetTickCount64();
    const long long k2 = t.hide ? static_cast<long long>(t.hide - t.start) : -1;
    const long long ja = t.ready ? static_cast<long long>(t.ready - t.start) : -1;
    log("JKASWITCH13S1 module=%s k2_load_ms=%lld ja_ready_ms=%lld held_ms=%llu toggle_ms=%llu reason=%s ticket=%llu epoch=%u",
        t.module[0]           ? t.module
        : module_rt.module[0] ? module_rt.module
                              : "none",
        k2, ja,
        static_cast<unsigned long long>(t.dropped ? t.held
                                        : t.hide  ? now - t.hide
                                                  : 0),
        static_cast<unsigned long long>(toggle_ms), reason, static_cast<unsigned long long>(t.ticket), module_rt.epoch);
}
void jkaswitch13s1_begin(uint64_t ticket, const char* module) {
    if (!jkaswitch13s1_enabled || jkaswitch13s1_trace.ticket == ticket) return;
    auto& t = jkaswitch13s1_trace;
    if (t.toggle_pending) jkaswitch13s1_log("toggle_cancelled_load", GetTickCount64() - t.toggle);
    t = {};
    t.ticket = ticket;
    t.start = GetTickCount64();
    strcpy_s(t.module, module);
    jkaswitch13s1_log("parallel_prepare");
}
void jkaswitch13s1_request(bool on) {
    if (!jkaswitch13s1_enabled) return;
    auto& t = jkaswitch13s1_trace;
    if (t.toggle_pending && t.toggle_on == on) return;
    if (t.toggle_pending) jkaswitch13s1_log("toggle_superseded", GetTickCount64() - t.toggle);
    t.toggle = GetTickCount64();
    t.toggle_pending = true;
    t.toggle_on = on;
    jkaswitch13s1_log(on ? "handoff_on_requested" : "handoff_off_requested");
}
void jkaswitch13s1_hide_attempt() {
    if (jkaswitch13s1_enabled && jkaswitch13s1_trace.ticket && !jkaswitch13s1_trace.hide)
        jkaswitch13s1_trace.hide = GetTickCount64();
}
void jkaswitch13s1_hide_done() {
    auto& t = jkaswitch13s1_trace;
    if (!jkaswitch13s1_enabled || !t.hide || t.dropped) return;
    t.held = GetTickCount64() - t.hide;
    jkaswitch13s1_log(t.ready ? "screen_drop_ready" : "screen_drop_pending");
    t.dropped = true;
}
void jkaswitch13s1_service(const kja_ja_block* peer) {
    if (!jkaswitch13s1_enabled) return;
    auto& t = jkaswitch13s1_trace;
    const auto now = GetTickCount64();
    const bool gate = native_enabled && module_rt.enabled && !module_rt.terminal && module_rt.ready() &&
                      !module_rt.arming() && control.active && output.player_owner == KJA_OWNER_JA &&
                      host.player_valid && !host.scripted_reason && host.foreground && !host.gui && !host.paused &&
                      peer && (peer->flags & KJA_JA_INPUT_LIVE) &&
                      kja::age_ms(peer->qpc, kja::now(), kja::frequency()) <= KJA_STALE_MS &&
                      memchr(peer->map_name, 0, sizeof(peer->map_name)) && module_rt.row.map == peer->map_name;
    if (t.ticket && !t.ready_logged && module_rt.epoch != jkaready13r_request.prior_epoch &&
        !strcmp(module_rt.module, t.module) && gate) {
        t.ready = now;
        t.ready_logged = true;
        jkaswitch13s1_log(t.dropped ? "full_ready_after_screen" : "full_ready");
    }
    if (t.toggle_pending) {
        const bool off =
            !control.requested && !control.active && !handoff.off_pending && output.player_owner == KJA_OWNER_K2;
        if ((t.toggle_on && gate) || (!t.toggle_on && off)) {
            jkaswitch13s1_log(t.toggle_on ? "handoff_on_complete" : "handoff_off_complete", now - t.toggle);
            t.toggle_pending = false;
        }
    }
}
