// Included inside the bridge namespace by CONSOLE01. No new hook or damage override.
bool console01_god_wanted = false;

bool console01_wrist_plot_lease(uint32_t actor, uint32_t area, uintptr_t creature) {
    return console01_enabled && console01_persistent_god && console01_god && console01_god_wanted &&
           console01_old_plot == 0 && console01_god_scope.actor == actor && console01_god_scope.area == area &&
           creature && console01_god_identity == creature && console01_native::identity(actor) == creature;
}

void console01_restore_god() {
    if (!console01_god) return;
    if (console01_native::identity(console01_god_scope.actor) != console01_god_identity) {
        log("TESTFIX12L god lease_gone actor=%08x wanted=%d", console01_god_scope.actor, int(console01_god_wanted));
        console01_god = false;
        return;
    }
    if (!devcon_native::idle()) return; // temporary native modal: retain the restoration obligation
    kja_enemy_native::Facts f{};
    if (!kja_enemy_native::facts(console01_god_scope.actor, f, false) || !f.valid) return;
    kja_testkit_native::Vm v{};
    int current = -1;
    if (kja_testkit_native::open(v) != kja_testkit_native::Open::ok ||
        !console01_native::plot(v, console01_god_scope.actor, false, current))
        return;
    if (current == 1) {
        int value = console01_old_plot;
        if (!console01_native::plot(v, console01_god_scope.actor, true, value) || value != console01_old_plot) {
            log("CONSOLE01 god restore failed actor=%08x", console01_god_scope.actor);
            return;
        }
    }
    log("TESTFIX12L god restored actor=%08x prior=%d wanted=%d", console01_god_scope.actor, console01_old_plot,
        int(console01_god_wanted));
    console01_god = false;
}
void console01_god_frame() {
    console01_configure();
    if (!console01_enabled || !console01_persistent_god) return;
    const auto scene = kja_script::read();
    const bool idle = devcon_native::idle();
    const auto step = kja_testfix12l::god_life(scene.fault, scene.loading, scene.no_world, idle);
    if (step == kja_testfix12l::GodLife::Depart) {
        if (console01_god_wanted || console01_god)
            log("TESTFIX12L god leave_save wanted=0 native_no_world=1 loading=0 mode=%u", scene.mode);
        // The native world has been disposed. Never restore a saved pointer into a future world.
        console01_god_wanted = false;
        console01_god = false;
        console01_god_identity = 0;
        console01_god_scope = {};
        return;
    }
    if (step != kja_testfix12l::GodLife::Sync) return;
    devcon_native::Position p{};
    if (!devcon_native::position(p)) return;
    const auto identity = console01_native::identity(p.actor);
    if (!identity) return;
    if (console01_god && (p.actor != console01_god_scope.actor || identity != console01_god_identity))
        console01_restore_god();
    if (!console01_god_wanted) {
        console01_restore_god();
        return;
    }
    if (console01_god && (p.actor != console01_god_scope.actor || identity != console01_god_identity))
        return; // restore old actor before acquiring another
    kja_testkit_native::Vm v{};
    int current = -1;
    if (kja_testkit_native::open(v) != kja_testkit_native::Open::ok ||
        !console01_native::plot(v, p.actor, false, current))
        return;
    const bool acquire = !console01_god;
    // Record the obligation BEFORE the write; a failed readback may still have changed the native flag.
    if (acquire) {
        console01_old_plot = current;
        console01_god_scope = p;
        console01_god_identity = identity;
        console01_god = true;
    } else
        console01_god_scope = p; // area transitions do not end this actor's lease
    if (current != 1) {
        int value = 1;
        if (!console01_native::plot(v, p.actor, true, value) || value != 1) {
            log("TESTFIX12L god assert_failed actor=%08x wanted=1", p.actor);
            return;
        }
    }
    if (acquire || current != 1)
        log("TESTFIX12L god asserted actor=%08x area=%08x wanted=1 plot=1 prior=%d cause=%s", p.actor, p.area,
            console01_old_plot, acquire ? "acquire" : "native_flag_changed");
}
std::string console01_gate_reason() {
    if (!console01_restricted) return "switch off: [kja] console01=0";
    wchar_t flag[MAX_PATH]{};
    path(flag, L"ENABLE_CONSOLE01.flag");
    if (GetFileAttributesW(flag) == INVALID_FILE_ATTRIBUTES) return "enable flag missing: ENABLE_CONSOLE01.flag";
    if (!console01_enabled) return "native ABI qualification unavailable";
    const auto s = kja_script::read();
    if (s.fault) return "native state read fault";
    if (s.loading) return "loading";
    if (s.no_world) return "not in game: no native world";
    if (s.server_dialogue || s.client_dialogue || s.cutscene || s.movie || s.stunt || s.approach)
        return "native dialogue/cutscene/movie/approach";
    if (s.party) return "party modal open";
    if (s.gui) return "modal open: K2 mode=" + std::to_string(s.mode) + " panels=" + std::to_string(s.panel_count);
    return "stable player/module unavailable";
}
