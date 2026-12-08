// Included in the root's anonymous namespace, after JKAREADY13R definitions. Only native presentation is deferred; no
// re-entry, sleeping or synthetic tick.
kja_engine13s::Hold engine13s_hold;
kja_engine13s_wire::Mapping engine13s_wire;
uint32_t engine13s_hide_args[3]{};
uint64_t engine13s_closed_ticket = 0;
char engine13s_module[32]{};
void engine13s_reset_wire() {
    if (engine13s_wire.open(false)) {
        kja_engine13s_wire::Hold empty{};
        kja_mod::put(engine13s_wire.data->hold, empty);
    }
}
void engine13s_publish_hold() {
    if (!engine13s_wire.open(true)) return;
    kja_engine13s_wire::Hold h{};
    h.active = engine13s_hold.active;
    h.qpc = kja_mod::now();
    h.ticket = engine13s_hold.ticket;
    strcpy_s(h.module, engine13s_module);
    kja_mod::put(engine13s_wire.data->hold, h);
}
bool engine13s_panel_present() {
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4),
                        cl = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0,
                        ci = cl ? *reinterpret_cast<uintptr_t*>(cl + 4) : 0;
        return ci && reinterpret_cast<int(__thiscall*)(uintptr_t)>(0x798540)(ci) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool engine13s_hide_original() {
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4),
                        cl = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0,
                        ci = cl ? *reinterpret_cast<uintptr_t*>(cl + 4) : 0;
        if (!ci || !kja_handoff_hooks::original[12]) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t)>(kja_handoff_hooks::original[12])(
            ci, engine13s_hide_args[0], engine13s_hide_args[1], engine13s_hide_args[2]);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool engine13s_on_hide_base(const uint32_t* args) {
    if (!kja_engine13s_native::enabled || !native_enabled || !module_rt.enabled || !jkaready13r_wanted() ||
        control.combat_mode != KJA_COMBAT_ACTION || !jkaready13r_request.ticket ||
        jkaready13r_request.stage != kja_ready13r::loading || !kja_ready13r_wire::fresh(jkaready13r_request) ||
        engine13s_closed_ticket == jkaready13r_request.ticket || !engine13s_panel_present())
        return true;
    if (engine13s_hold.active && engine13s_hold.ticket == jkaready13r_request.ticket) return false;
    if (!engine13s_limit_ms) return true;
    engine13s_hold.begin(GetTickCount64(), jkaready13r_request.ticket, engine13s_limit_ms);
    strcpy_s(engine13s_module, jkaready13r_request.module);
    memcpy(engine13s_hide_args, args, sizeof(engine13s_hide_args));
    kja_engine13s_native::held = true;
    engine13s_publish_hold();
    log("ENGINE13S hold module=%s cap_ms=%u ticket=%llu", jkaready13r_request.module, engine13s_limit_ms,
        static_cast<unsigned long long>(engine13s_hold.ticket));
    return false;
}
void engine13s_service(const kja_ja_block* peer) {
    if (!engine13s_hold.active) return;
    const auto now = GetTickCount64();
    // A new destination owns its own panel. Never replay an old close into it.
    if (engine13s_hold.ticket != jkaready13r_request.ticket) {
        engine13s_hold.active = false;
        kja_engine13s_native::held = false;
        engine13s_publish_hold();
        log("ENGINE13S ready module=%s ms=0 held_ms=%llu reason=superseded", engine13s_module,
            static_cast<unsigned long long>(now - engine13s_hold.started_ms));
        return;
    }
    engine13s_publish_hold();
    const bool gate = native_enabled && module_rt.enabled && !module_rt.terminal && module_rt.ready() &&
                      !module_rt.arming() && module_rt.epoch != jkaready13r_request.prior_epoch &&
                      !strcmp(module_rt.module, jkaready13r_request.module) && control.active &&
                      output.player_owner == KJA_OWNER_JA && host.player_valid && !host.scripted_reason &&
                      host.foreground && !host.gui && !host.paused;
    kja_engine13s_wire::Proof p{};
    const bool proof = engine13s_wire.data && kja_mod::read(engine13s_wire.data->proof, p) &&
                       p.ticket == engine13s_hold.ticket && p.epoch == module_rt.epoch &&
                       kja_engine13s_wire::fresh(p.qpc) && p.flags == 15 && memchr(p.module, 0, sizeof(p.module)) &&
                       memchr(p.map, 0, sizeof(p.map)) && !strcmp(p.module, module_rt.module) &&
                       module_rt.row.map == p.map && peer && kja_engine13s::reached(peer->frame, p.view_frame) &&
                       kja::age_ms(peer->qpc, kja::now(), kja::frequency()) <= KJA_STALE_MS &&
                       (peer->flags & KJA_JA_INPUT_LIVE) && memchr(peer->map_name, 0, sizeof(peer->map_name)) &&
                       !strcmp(peer->map_name, p.map);
    const bool wanted = kja_engine13s_native::enabled && jkaready13r_wanted() &&
                        jkaready13r_request.stage == kja_ready13r::loading &&
                        kja_ready13r_wire::fresh(jkaready13r_request);
    const auto result =
        engine13s_hold.poll(now, jkaready13r_request.ticket, wanted, gate, proof, output.frame, p.host_frame);
    if (result == kja_engine13s::Result::wait) return;
    const char* reason = result == kja_engine13s::Result::ready     ? "full_ready"
                         : result == kja_engine13s::Result::timeout ? "timeout_fallback"
                                                                    : "cancelled_fallback";
    const auto held_ms = now - engine13s_hold.started_ms;
    const auto qnow = kja_mod::now(), freq = kja_mod::freq();
    const uint64_t ms =
        freq && qnow >= jkaready13r_request.started_at ? (qnow - jkaready13r_request.started_at) * 1000 / freq : 0;
    engine13s_closed_ticket = engine13s_hold.ticket;
    engine13s_hold.active = false;
    kja_engine13s_native::held = false;
    engine13s_publish_hold();
    const bool closed = engine13s_hide_original();
    if (closed) jkaswitch13s1_hide_done();
    log("ENGINE13S ready module=%s ms=%llu held_ms=%llu reason=%s epoch=%u first_host_frame=%u view_frame=%u close_ok=%d",
        jkaready13r_request.module, static_cast<unsigned long long>(ms), static_cast<unsigned long long>(held_ms),
        closed ? reason : "native_close_fault", module_rt.epoch, engine13s_hold.first_live_frame, p.view_frame,
        int(closed));
}

bool engine13s_on_hide(const uint32_t* args) {
    jkaswitch13s1_hide_attempt();
    const bool close = engine13s_on_hide_base(args);
    if (close) jkaswitch13s1_hide_done();
    return close;
}
