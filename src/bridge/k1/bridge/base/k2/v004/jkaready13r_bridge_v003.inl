// Included inside the compiled root's anonymous namespace, after LIVEKEEP01. No native write, sleeping, waiting or
// game-object pointer retention.
bool jkaready13r_wanted() {
    return gui03_enabled ? gui03_preference.live : (control.requested || peer05_attempt.pending);
}
bool jkaready13r_preparing() {
    return jkaready13r_wanted() || kja_switch13s1::prepare(jkaswitch13s1_enabled, native_enabled, module_rt.enabled);
}
void jkaready13r_publish() {
    if (jkaready13r_map.open(true)) kja_mod::put(jkaready13r_map.data->request, jkaready13r_request);
}
bool jkaready13r_argument(uintptr_t str, char (&out)[32]) {
    // CExoString is {char*, uint32 length}; native observer's SEH wrapper owns faults.
    __try {
        if (!str) return false;
        const auto p = *reinterpret_cast<const char* const*>(str);
        auto n = *reinterpret_cast<const uint32_t*>(str + 4);
        // CExoString producers may count the terminator. Never read beyond the bound.
        if (n && n <= 17 && p && p[n - 1] == 0) --n;
        return kja_ready13r::module_name(p, n, out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void jkaready13r_cancel_pending(const char* why) {
    if (!jkaready13r_request.ticket || jkaready13r_done) return;
    jkaready13r_request.stage = kja_ready13r::cancelled;
    jkaready13r_publish();
    jkaready13r_done = true;
    log("JKAREADY13R cancel module=%s reason=%s", jkaready13r_request.module, why);
}
void jkaready13r_observe(unsigned site, uintptr_t, const uint32_t* args) {
    if (scene352_passive()) return;
    if (!jkaready13r_enabled || !module_rt.enabled || !native_enabled || !jkaready13r_preparing()) return;
    char m[32]{};
    if (!jkaready13r_argument(args[0], m)) {
        jkaready13r_cancel_pending("invalid_destination");
        log("JKAREADY13R refuse source=%s reason=destination_not_resref", site == 11 ? "SetMoveToModule" : "LoadGame");
        return;
    }
    if (site == 11 || std::strcmp(m, jkaready13r_request.module)) jkaready13r_cancel_pending("destination_replaced");
    // Preflight the bridge manifest as well as the engine's launch/image/hash gates.
    const kja_modrt::Row* row = nullptr;
    std::string why;
    if (module_rt.manifest.legacy_exempt(m) ||
        kja_modrt::classify(module_rt.manifest, m, row, why) != kja_modrt::RowState::ready || !row ||
        module_rt.verify(*row) != kja_modrt::Reason::none) {
        jkaready13r_cancel_pending("manifest_or_content_refused");
        log("JKAREADY13R refuse module=%s reason=manifest_or_content detail=%s", m, why.c_str());
        return;
    }
    const auto now = kja_mod::now();
    // SetMoveToModule and its later LoadGame are ONE visit.
    if (site == 11 || !jkaready13r_request.ticket || jkaready13r_done || std::strcmp(m, jkaready13r_request.module) ||
        !kja_ready13r_wire::fresh(jkaready13r_request)) {
        jkaready13r_request = {};
        jkaready13r_request.ticket = now ? now : 1;
        jkaready13r_request.prior_epoch = module_rt.epoch;
        jkaready13r_request.started_at = now;
        strcpy_s(jkaready13r_request.module, m);
        jkaready13r_request.stage = kja_ready13r::announced;
        jkaready13r_done = false;
        jkaready13r_seen_ready = 0;
        log("JKAREADY13R preload module=%s started_at=%llu ready_at=0 hold_ms=0 phase=announce source=%s", m,
            static_cast<unsigned long long>(now), site == 11 ? "SetMoveToModule" : "LoadGame");
    }
    // A load hook may run between K2 frames. Do not evict a JA-owned world. In that case tick commits after the
    // ordinary authority has yielded.
    if (site == 3 &&
        kja_ready13r::can_load(jkaready13r_preparing(), true, control.active, output.player_owner == KJA_OWNER_K2))
        jkaready13r_request.stage = kja_ready13r::loading;
    jkaswitch13s1_begin(jkaready13r_request.ticket, jkaready13r_request.module);
    jkaready13r_publish();
}
void jkaready13r_tick(bool loading) {
    if (!jkaready13r_enabled || !jkaready13r_request.ticket || jkaready13r_done) return;
    if (!jkaready13r_preparing() || !kja_ready13r_wire::fresh(jkaready13r_request)) {
        jkaready13r_request.stage = kja_ready13r::cancelled;
        jkaready13r_publish();
        jkaready13r_done = true;
        log("JKAREADY13R cancel module=%s reason=off_or_expired", jkaready13r_request.module);
        return;
    }
    if (jkaready13r_request.stage == kja_ready13r::announced &&
        kja_ready13r::can_load(true, loading, control.active, output.player_owner == KJA_OWNER_K2)) {
        jkaready13r_request.stage = kja_ready13r::loading;
        jkaready13r_publish();
        log("JKAREADY13R commit module=%s source=loading_frame owner=K2", jkaready13r_request.module);
    }
    kja_ready13r_wire::Status s{};
    if (jkaready13r_map.open(false) && kja_mod::read(jkaready13r_map.data->status, s) &&
        s.ticket == jkaready13r_request.ticket && !std::strcmp(s.module, jkaready13r_request.module) &&
        s.state == kja_ready13r::resident && s.ready_at && s.ready_at != jkaready13r_seen_ready) {
        jkaready13r_seen_ready = s.ready_at;
        log("JKAREADY13R preload module=%s started_at=%llu ready_at=%llu hold_ms=0 phase=map_resident pairing=pending",
            s.module, static_cast<unsigned long long>(jkaready13r_request.started_at),
            static_cast<unsigned long long>(s.ready_at));
    }
    if (module_rt.ready() && module_rt.epoch != jkaready13r_request.prior_epoch &&
        !std::strcmp(module_rt.module, jkaready13r_request.module)) {
        jkaready13r_done = true;
        log("JKAREADY13R preload module=%s started_at=%llu ready_at=%llu hold_ms=0 phase=MODRT01_ready armed=%d",
            module_rt.module, static_cast<unsigned long long>(jkaready13r_request.started_at),
            static_cast<unsigned long long>(kja_mod::now()), !module_rt.arming());
    }
}
