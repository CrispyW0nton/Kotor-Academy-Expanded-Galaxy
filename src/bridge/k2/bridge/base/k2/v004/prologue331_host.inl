// Game-thread only. The receiving hook already passed the bridge's exact EXE check.
bool prologue331_scope() {
    return initialized && !failed && native_enabled && GetCurrentThreadId() == game_thread && control.requested &&
           control.combat_mode == KJA_COMBAT_ACTION && module_rt.epoch && !_stricmp(module_rt.module, "001ebo");
}
bool prologue331_sync() {
    const bool active = prologue331_scope();
    prologue331_visit.enter(module_rt.epoch);
    if (!active) prologue331_visit.cancel();
    return active;
}
bool prologue331_trace_here() {
    return prologue331_trace && prologue331_scope();
}
bool prologue331_name(uintptr_t exo, const char* expected) {
    char name[32]{};
    return jkaready13r_argument(exo, name) && !strcmp(name, expected);
}
bool prologue331_world(uintptr_t& app, uintptr_t& server) {
    const auto module = kja::telos_return203::currentModule(app, server);
    return module && prologue331_name(module + 0x5c, "001ebo");
}
void prologue331_vm(uintptr_t vm, uintptr_t caller, const uintptr_t* args) {
    if (prologue331_sync()) __try {
            char name[17]{};
            if (sblive02::resref(args[1], name)) {
                const bool dlg = args[0] == sblive02::dialogueCall + sizeof(sblive02::dialogueBefore);
                const bool end = !strcmp(name, "a_end_001");
                if (dlg && end) {
                    prologue331_visit.terminal = true;
                    prologue331_visit.speaker = static_cast<uint32_t>(args[2]);
                }
                if (prologue331_trace &&
                    (end || !strcmp(name, "a_bet3m4") || !strcmp(name, "a_controls") || !strcmp(name, "a_move_t3") ||
                     !strcmp(name, "a_jump_t3") || !strcmp(name, "a_video_effect") || !strcmp(name, "a_stop_sound") ||
                     !strcmp(name, "a_global_set") || !strcmp(name, "a_outro") || !strcmp(name, "a_galaxy_map")))
                    log("PROLOGUE331 vm visit=%u script=%s dlg_action=%d param1=%d object=%08x", module_rt.epoch, name,
                        int(dlg), dlg ? *reinterpret_cast<const int*>(vm) : -1, args[2]);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            prologue331_visit.cancel();
        }
    if (campaignScriptObserver) campaignScriptObserver(vm, caller, args);
}
// Called before JKAREADY's optional admission and VERT's nested-call shortcut.
bool prologue331_consumer(unsigned site, uintptr_t self, const uint32_t* args) {
    if (!prologue331_sync()) return false;
    const auto caller = args[-1]; // return address immediately before the first argument in VERT02_ENTRY
    if (site == 4) {
        char resource[32]{};
        if (prologue331_trace) {
            const bool named = jkaready13r_argument(args[1], resource);
            log("PROLOGUE331 conversation visit=%u resource=%s", module_rt.epoch, named ? resource : "default");
        }
        prologue331_visit.cancel(); // a new conversation supersedes any prior ending
        return false;
    }
    if (site == 11) {
        uintptr_t app{}, server{};
        const bool peragus = prologue331_name(args[0], "101per");
        const bool stock = peragus && caller == 0x00693ff9 && prologue331_world(app, server) &&
                           self == *reinterpret_cast<const uintptr_t*>(app + 8) &&
                           *reinterpret_cast<const int*>(server + 0x10080) == 1 &&
                           kja::galaxy_travel204::readNumber(server, "001EBO_End") == 1;
        prologue331_visit.destination(stock);
        if (prologue331_trace)
            log("PROLOGUE331 destination visit=%u peragus=%d opcode509=%d terminal_ticket=%d", module_rt.epoch,
                int(peragus), int(caller == 0x00693ff9), int(prologue331_visit.requested));
        return false; // site 11 always forwards its native call
    }
    const bool named = (site == 1 || site == 3) && prologue331_name(args[0], "101per");
    const bool expected = prologue331_visit.consumer(site, caller, named);
    if ((site == 1 || site == 3) && !expected) prologue331_visit.cancel();
    if (prologue331_trace && (site == 1 || site == 2 || site == 3))
        log("PROLOGUE331 consumer visit=%u site=%u stock_departure=%d managed=%d", module_rt.epoch, site, int(expected),
            int(handoff.managed));
    // Only the authenticated transition-save, area-exit and nested load inherit the existing non-vetoable native story
    // handback. Manual save/load use stock policy.
    return prologue331_enabled && expected;
}
bool prologue331_speaker_idle(uintptr_t wrapper, uint32_t id) {
    if (!wrapper || !id || id == 0x7f000000) return false;
    // Same object lookup and virtual cast as scripted_DLG01. The retail FindQueuedActionById empty test at 0053f56c
    // uses this subobject's +100.
    using Lookup = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
    using AsObject = uintptr_t(__thiscall*)(uintptr_t);
    const auto raw = reinterpret_cast<Lookup>(0x51c0a0)(wrapper, id);
    if (!raw) return false;
    const auto vt = *reinterpret_cast<const uintptr_t*>(raw);
    const auto obj = (*reinterpret_cast<const AsObject*>(vt + 0x10))(raw);
    if (!obj || *reinterpret_cast<const uint32_t*>(obj + 0x54) != 0x7f000000) return false;
    const auto list = *reinterpret_cast<const uintptr_t*>(obj + 0x100);
    return list && *reinterpret_cast<const uintptr_t*>(list) == 0;
}
void prologue331_frame(const kja_script::Sample& s) {
    if (!prologue331_sync()) return;
    static unsigned last = ~0u, lastEpoch = 0;
    const unsigned bits = (unsigned(s.mode) & 15) | (unsigned(s.server_dialogue) << 4) |
                          (unsigned(s.client_dialogue) << 5) | (unsigned(s.movie) << 6) | (unsigned(s.loading) << 7) |
                          (unsigned(host.foreground) << 8) | (unsigned(s.pause_mask) << 9) |
                          (unsigned(s.approach) << 17) | (unsigned(s.cutscene) << 18) | (unsigned(s.stunt) << 19) |
                          (unsigned(s.fault) << 20);
    if (prologue331_trace && (lastEpoch != module_rt.epoch || last != bits)) {
        log("PROLOGUE331 scene visit=%u mode=%u server_dlg=%d client_dlg=%d panels=%u movie=%d load=%d fg=%d pause_mask=%u approach=%d cut=%d stunt=%d fault=%d owner=%u managed=%d",
            module_rt.epoch, s.mode, int(s.server_dialogue), int(s.client_dialogue), s.panel_count, int(s.movie),
            int(s.loading), int(host.foreground), unsigned(s.pause_mask), int(s.approach), int(s.cutscene),
            int(s.stunt), int(s.fault), unsigned(output.player_owner), int(handoff.managed));
        lastEpoch = module_rt.epoch;
        last = bits;
    }
    if (!prologue331_enabled || !prologue331_visit.requested || prologue331_visit.spent) return;
    __try {
        uintptr_t app{}, server{};
        if (!prologue331_world(app, server)) {
            prologue331_visit.cancel();
            return;
        }
        const int pending = *reinterpret_cast<const int*>(server + 0x10080);
        const bool dest = prologue331_name(server + 0x10084, "101per");
        // A live 509 callback can re-enter the frame hook before the setter copies the string.
        kja_trig01_native::Retail retail;
        if (!dest && retail.vm_idle()) {
            prologue331_visit.cancel();
            return;
        }
        const auto client = *reinterpret_cast<const uintptr_t*>(app + 4);
        const auto ci = client ? *reinterpret_cast<const uintptr_t*>(client + 4) : 0;
        const auto ig = ci ? *reinterpret_cast<const uintptr_t*>(ci + 0x40) : 0;
        const int films = ci ? *reinterpret_cast<const int*>(ci + 0x2dc) : -1;
        const int restoring = ci ? *reinterpret_cast<const int*>(ci + 0x200) : -1;
        const int transit = *reinterpret_cast<const int*>(server + 0x100b4);
        const auto actor = kja_classic_native::read();
        const auto creature = actor.valid ? kja_cb_native::creature(kja_cb_native::server(), actor.player) : 0;
        uintptr_t area{};
        uint32_t id{};
        const auto wrapper = *reinterpret_cast<const uintptr_t*>(app + 8);
        const bool speakerIdle = prologue331_speaker_idle(wrapper, prologue331_visit.speaker);
        const prologue331::NativeIdle stateNow{
            dest,
            ig && !*reinterpret_cast<const int*>(ig + 0xf4) && !kja_script::reason(s, host.player_valid) &&
                !s.pause_mask && foreground() && !retail.server_paused(),
            actor.valid && !actor.dead && !actor.has_actions && !actor.started && speakerIdle,
            creature && retail.area(creature, area, id) && !retail.transition_pending(area),
            retail.vm_idle(),
            !scene_safe_guard.signals && !party02.pending && !kja_handoff_hooks::event_pending &&
                !kja_handoff_hooks::pause_pending,
            kja::galaxy_travel204::readNumber(server, "001EBO_End") == 1,
            pending,
            transit,
            *reinterpret_cast<const int*>(server + 0x1007c),
            films,
            restoring};
        const bool idle = stateNow.allows();
        static uint32_t sampleEpoch = 0;
        static int prior = -1;
        const int state = (!!pending) | ((!!transit) << 1) | ((films != 0 || restoring != 0) << 2) | (int(idle) << 3);
        if (prologue331_trace && (sampleEpoch != module_rt.epoch || prior != state)) {
            log("PROLOGUE331 ticket visit=%u pending=%d transit=%d films=%d movie_restore=%d actor_queue=%d speaker_idle=%d vm_idle=%d eligible=%d",
                module_rt.epoch, pending, transit, films, restoring, int(actor.has_actions), int(speakerIdle),
                int(retail.vm_idle()), int(idle));
            sampleEpoch = module_rt.epoch;
            prior = state;
        }
        if (!prologue331_visit.recover(GetTickCount64(), idle)) return;
        // The destination and other operands still belong to the retail request. Re-arm only the stock pending flag;
        // the engine pumps it on its own thread.
        log("PROLOGUE331 recover visit=%u dest=101per quiet_ms=5000 action=rearm_native_pending", module_rt.epoch);
        reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(0x0051be50)(wrapper, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        prologue331_visit.cancel();
    }
}
void prologue331_verdict(unsigned site, bool allowed) {
    if (prologue331_trace_here() && (site == 1 || site == 2 || site == 3 || site == 4))
        log("PROLOGUE331 verdict visit=%u site=%u allow=%d", module_rt.epoch, site, int(allowed));
}
