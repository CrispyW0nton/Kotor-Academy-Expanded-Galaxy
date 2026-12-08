// Included by DEVCON after its spawn adapters. The queued operation owns resolved arguments and re-enters the same
// placement handler once the player seat returns.
bool spawnfix140_action_requested() {
    return control.combat_mode == KJA_COMBAT_ACTION && (control.requested || (gui03_enabled && gui03_preference.live));
}

bool spawnfix140_live_owner() {
    return control.combat_mode == KJA_COMBAT_ACTION && control.requested && control.active &&
           output.player_owner == KJA_OWNER_JA && !handoff.off_pending && !handoff.tx.pending;
}

const char* spawnfix140_admission(const devcon_native::Position& p, bool classic, bool test_route) {
    auto& rt = kja_enemy::runtime;
    if (!console02_active() || !console01_enabled || !consolefix3_enabled) return "console_disabled";
    if (!classic && !rt.live()) return "JKA enemy control is unavailable";
    if (!foreground() || !devcon_native::idle()) return "foreground_world_required";
    if (!classic) {
        if (!spawnfix140_live_owner()) return "Waiting for JKA player control";
        if (rt.area != p.area || rt.player != p.actor || _stricmp(rt.module, p.module) || !rt.module_ok())
            return "JKA has not admitted enemy control for this player and area";
        return nullptr;
    }
    if (test_route) return "explicit_enemy01_route_requires_jka";
    if (control.active || output.player_owner != KJA_OWNER_K2 || handoff.managed || handoff.off_pending ||
        handoff.tx.pending || scene_safe_npcs_owned())
        return "Waiting for the game to regain control of the party";
    const uint64_t visit = (uint64_t(handoff.epoch) << 32) | p.area;
    if (!handoff.actor.valid || handoff.actor.id != p.actor || handoff.actor.area != p.area ||
        _stricmp(scene_safe_module(), p.module) || scene_safe_guard.visit != visit ||
        scene_safe_guard.world_cause(GetTickCount64(), scene_safe_grace(p.module)) != kja_scene_safe::Cause::none)
        return "Waiting for the current scene and party to settle";
    // Classic creates native actors. A stable campaign world with a returned native seat does not require an OpenJK map
    // or an ENEMY01 module list.
    if (module_rt.minigame_type) return "Creature placement is disabled in minigames";
    return nullptr;
}

struct Spawnfix140Pending {
    std::function<void()> place;
    devcon_native::Position scope{};
    uintptr_t identity = 0;
    uint32_t epoch = 0;
    uint64_t deadline = 0;
    LONG console_serial = 0;
};
Spawnfix140Pending spawnfix140_pending;

bool spawnfix140_defer(const devcon_native::Position& scope, std::function<void()> place) {
    if (spawnfix140_pending.place) {
        console01_result("spawn refused: another F6 placement is pending");
        return true;
    }
    if (!spawnfix140_action_requested() || !InterlockedCompareExchange(&devcon_open, 0, 0)) return false;
    const auto identity = console01_native::identity(scope.actor);
    if (!scope.valid || !identity || !foreground() || !console02_active() || !devcon_native::idle()) {
        console01_result("spawn refused: F6 placement scope unqualified");
        return true;
    }
    spawnfix140_pending = {std::move(place),       scope, identity, handoff.epoch, GetTickCount64() + 8000,
                           consolefix4_open_serial};
    console01_result("NATIVECOMBAT140 queued: closing F6 for the JKA seat");
    log("NATIVECOMBAT140 queued module=%s actor=%08x serial=%ld", scope.module, scope.actor, consolefix4_open_serial);
    devcon_toggle(false);
    devcon_queue.clear();
    return true;
}

void spawnfix140_tick(bool open) {
    auto& pending = spawnfix140_pending;
    if (!pending.place) return;
    const auto state = kja_script::read();
    const auto now_ms = GetTickCount64();
    devcon_native::Position now{};
    const char* cancel = nullptr;
    if (open || pending.console_serial != consolefix4_open_serial)
        cancel = "console_reopened";
    else if (!foreground())
        cancel = "focus_lost";
    else if (!devcon_cfg.enabled || !console02_active() || !consolefix3_enabled || !spawnfix140_action_requested())
        cancel = "mode_or_console_changed";
    else if (state.fault || state.loading || state.no_world || state.party || state.movie || state.cutscene ||
             state.stunt || state.server_dialogue || state.client_dialogue || state.approach)
        cancel = "scene_or_load";
    else if (handoff.epoch != pending.epoch || !devcon_native::position(now) || !console01_same(pending.scope, now) ||
             console01_native::identity(now.actor) != pending.identity)
        cancel = "scope_changed";
    else if (now_ms >= pending.deadline)
        cancel = "jka_seat_timeout";
    if (cancel) {
        pending = {};
        console01_result(std::string("NATIVECOMBAT140 cancelled reason=") + cancel);
        return;
    }
    if (devcon_capture() || devcon_pause_owned || host.paused || !devcon_native::idle() || !spawnfix140_live_owner())
        return;
    // Consume before dispatch. A refusal or a partial native batch is final.
    auto place = std::move(pending.place);
    const auto serial = pending.console_serial;
    pending = {};
    log("NATIVECOMBAT140 dispatch module=%s actor=%08x serial=%ld", now.module, now.actor, serial);
    place();
}
