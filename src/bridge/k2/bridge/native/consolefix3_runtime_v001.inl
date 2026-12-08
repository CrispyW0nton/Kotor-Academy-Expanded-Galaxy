// Typed dispatch before CONSOLE02's browser-row allowlist. No stock interpreter fallback.
bool consolefix3_command_gate(devcon_native::Position& p) {
    if (!consolefix3_enabled) {
        console02_result("spawn refused: consolefix3=0 (published behavior retained)");
        return false;
    }
    if (!console02_active() || !console01_enabled || !devcon_native::idle() || !devcon_native::position(p)) {
        console02_result("spawn refused: enabled console01/console02 and stable K2 world required");
        return false;
    }
    return true;
}
void consolefix3_raw(const kja_consolefix3::RawArgs& args, const devcon_native::Position& p,
                     const kja_e09::Row* test = nullptr, bool flyer = false, unsigned n = 0) {
    if (!spawnpick_batch.active) {
        if (spawnfix140_defer(p, [args, flyer, n, explicit_route = test != nullptr] {
                devcon_native::Position now{};
                if (!consolefix3_command_gate(now)) return;
                const auto& cfg = kja_e09_k2::cfg;
                const auto* selected =
                    explicit_route ? kja_consolefix3::route_at(cfg, flyer ? "flyer" : "native", n) : nullptr;
                if (explicit_route && (!selected || selected->templ != args.resref || !cfg.enabled ||
                                       (flyer ? !cfg.flyers : !cfg.native))) {
                    console01_result("spawn cancelled: requested ENEMYAI09 route changed");
                    return;
                }
                consolefix3_raw(args, now, selected, flyer, n);
            }))
            return;
    }
    // Read the UTC selected by the CURRENT native resource scope, then its loaded appearance size.
    consolefix3_native::TemplateInfo info{};
    const bool metadata = consolefix3_native::template_info(args.resref.c_str(), info);
    float radius = metadata ? info.radius : 3.5f;
    bool large = metadata ? info.large : true;
    for (const auto& row : console02_spawn_rows)
        if (row.utc == args.resref && row.group.compare(0, 11, "Test bodies") != 0) {
            radius = std::max(radius, row.radius);
            large = large || row.big;
            break;
        }
    if (test) {
        const float tableRadius = test->model == "c_khoundb"  ? 1.f
                                  : test->model == "c_drexlf" ? 3.5f
                                  : test->model == "c_borhek" ? 3.f
                                  : flyer                     ? 1.f
                                                              : .75f;
        if (!metadata)
            radius = tableRadius;
        else
            radius = std::max(radius, tableRadius);
        large = metadata ? large : (test->model == "c_drexlf" || test->model == "c_borhek");
    }
    log("CONSOLEFIX3 template resref=%s metadata=%s appearance=%d radius=%.2f large=%d current_module=%s",
        args.resref.c_str(), metadata ? "native_UTC_and_loaded_2DA" : "conservative_fallback", info.appearance, radius,
        int(large), p.module);
    // A route test must not create a known wrong variant and silently test another body.
    if (test && metadata && info.appearance != int(test->appearance)) {
        console01_result("spawn refused: route template appearance mismatch resref=" + args.resref +
                         " module=" + p.module + " expected=" + std::to_string(test->appearance) +
                         " loaded=" + std::to_string(info.appearance) + " no_object_created=1");
        return;
    }
    kja_console01::Spawn row{args.resref.c_str(), args.resref.c_str(), "", radius, large, false};
    if (args.close53 &&
        (!metadata || args.count != 1 || args.neutral || test || large || !kja_enemy::runtime.droidclose53_on)) {
        console01_result("DROIDCLOSE53 test refused: use one small hostile with loaded metadata and droidclose53=1");
        return;
    }
    consolefix3_spawn(row, args.count, p, args.neutral, test, flyer, n, args.close53);
}
bool consolefix3_execute(const std::string& text) {
    const auto p = kja_devcon::parse(text);
    if (p.words.empty()) return false;
    const auto cmd = kja_devcon::lower(p.words[0]);
    const bool alias = cmd == "spawnutc",
               raw = cmd == "spawn" && p.words.size() > 1 && kja_devcon::lower(p.words[1]) == "raw";
    const bool route = cmd == "spawn" && p.words.size() > 1 && kja_devcon::lower(p.words[1]) == "route";
    if (!alias && !raw && !route) return false;
    if (!p.error.empty()) {
        console02_result("spawn refused: " + p.error);
        return true;
    }
    devcon_native::Position world{};
    if (!consolefix3_command_gate(world)) return true;
    if (alias || raw) {
        kja_consolefix3::RawArgs args{};
        if (!kja_consolefix3::raw_args(p.words, alias ? 1 : 2, args)) {
            console02_result("spawn refused: spawn raw <resref> [1..7] [neutral] | spawnutc <resref> [1..7] [neutral]");
            return true;
        }
        if (testmap01_row(args.resref)) {
            console02_result("Use the Foundry spawn preset for this UTC");
            return true;
        }
        consolefix3_raw(args, world);
        return true;
    }
    const auto& cfg = kja_e09_k2::cfg;
    if (p.words.size() == 3 && kja_devcon::lower(p.words[2]) == "list") {
        for (const char* kind : {"native", "flyer"}) {
            const auto* rows = kja_consolefix3::route_rows(cfg, kind);
            for (size_t n = 0; n < rows->size(); ++n) {
                const auto& r = (*rows)[n];
                console02_result("spawn route " + std::string(kind) + " " + std::to_string(n + 1) + "/" +
                                 std::to_string(rows->size()) + " " + r.templ + " " + kja_consolefix3::label(r));
            }
        }
        console02_result("spawn route list native=" + std::to_string(cfg.rows.size()) + " flyer=" +
                         std::to_string(cfg.flyer_rows.size()) + " enemyai09=" + std::to_string(int(cfg.enabled)) +
                         "; entries are test identities, not in-game certification");
        return true;
    }
    int n = 1;
    const auto kind = p.words.size() > 2 ? kja_devcon::lower(p.words[2]) : "";
    if ((p.words.size() != 3 && p.words.size() != 4) ||
        (p.words.size() == 4 && !kja_devcon::integer(p.words[3], 1, 32, n))) {
        console02_result("spawn refused: spawn route <native|flyer> [n] | spawn route list");
        return true;
    }
    const auto* selected = kja_consolefix3::route_at(cfg, kind, unsigned(n));
    if (!selected) {
        console02_result("spawn refused: route index/table unavailable; native=" + std::to_string(cfg.rows.size()) +
                         " flyer=" + std::to_string(cfg.flyer_rows.size()));
        return true;
    }
    if (!cfg.enabled || (kind == "native" ? !cfg.native : !cfg.flyers)) {
        console02_result("spawn refused: requested ENEMYAI09 route disabled or unqualified; no route switch changed");
        return true;
    }
    kja_consolefix3::RawArgs args;
    args.resref = selected->templ;
    consolefix3_raw(args, world, selected, kind == "flyer", unsigned(n));
    return true;
}
void consolefix3_tick() {
    const auto scene = kja_script::read();
    devcon_native::Position p{};
    const bool world = devcon_native::position(p);
    for (auto& s : consolefix3_spawns) {
        if (!s.id) continue;
        const bool stale = scene.loading || scene.no_world || !console02_active() ||
                           (world && (p.area != s.area || p.actor != s.actor || s.module != p.module ||
                                      console01_native::identity(p.actor) != s.actor_identity)) ||
                           (s.identity && console01_native::identity(s.id) != s.identity);
        if (stale) {
            kja_consolefix3_bind::erase(s.id);
            s = {};
            continue;
        }
        // A successful faction setter may need a later native hostility refresh. Observe only; never repeat the setter.
        if (world && s.identity && s.placed && s.bound && s.pending == "faction_or_hostility_readback" &&
            devcon_native::idle() && !consolefix3_native::faulted) {
            kja_testkit_native::Vm vm{};
            int faction = -1;
            if (kja_testkit_native::open(vm) == kja_testkit_native::Open::ok &&
                consolefix3_native::read_int(vm, 713, s.id, faction) &&
                (s.neutral || (s.player_team && faction == 2) ||
                 (faction == 1 &&
                  (kja_enemy_native::is_enemy(s.id, p.actor) || kja_enemy_native::is_enemy(p.actor, s.id))))) {
                s.faction = faction;
                s.pending = (s.neutral || s.player_team || s.classic) ? "none" : "ENEMY01_CREATURE02_live_grant";
                if (s.classic && !s.neutral && !s.player_team) {
                    log("NATIVECOMBAT140 classic_ready resref=%s id=%08x faction=%d", s.resref.c_str(), s.id, faction);
                    s.reported = true;
                }
                if (s.neutral) {
                    char text[320];
                    snprintf(
                        text, sizeof text,
                        "CONSOLEFIX3 spawn_ready resref=%s id=%08x appearance=%d faction=%d AI_route=not_covered:neutral_template_kept ready=1",
                        s.resref.c_str(), s.id, kja_dm01_k2::appearance_row(s.identity), faction);
                    devcon_print(text);
                    s.reported = true;
                }
            }
        }
        if (consolefix3_native::faulted && !s.reported && s.placed && s.pending == "ENEMY01_CREATURE02_live_grant") {
            s.pending = "native_readback_quarantined";
            devcon_print("CONSOLEFIX3 spawn_pending resref=" + s.resref + " pending=" + s.pending);
        }
        if (!world || !s.identity || s.reported || !s.placed || !s.bound ||
            s.pending != "ENEMY01_CREATURE02_live_grant" || !devcon_native::idle() || GetTickCount64() < s.poll_at)
            continue;
        s.poll_at = GetTickCount64() + 500;
        bool live = false;
        const auto route = consolefix3_route(s.id, p, live);
        if (!live) {
            if (scene.pause || !foreground() || !spawnfix140_live_owner() || ++s.grant_polls < 16) continue;
            kja_testkit_native::Vm cleanup{};
            const bool requested = console01_native::identity(s.id) == s.identity &&
                                   kja_testkit_native::open(cleanup) == kja_testkit_native::Open::ok &&
                                   console01_native::erase_created(cleanup, s.id);
            s.pending = "JKA control unavailable";
            s.reported = true;
            console01_result("JKA could not take control of " + s.resref + ". " +
                             (requested ? "Removal requested." : "Use spawn remove.") + " Route: " + route);
            continue;
        }
        kja_testkit_native::Vm vm{};
        int faction = -1;
        if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok ||
            !consolefix3_native::read_int(vm, 713, s.id, faction) || faction != s.faction ||
            (!s.neutral && !kja_enemy_native::is_enemy(s.id, p.actor) && !kja_enemy_native::is_enemy(p.actor, s.id)))
            continue;
        char text[640];
        snprintf(
            text, sizeof text,
            "CONSOLEFIX3 spawn_ready resref=%s id=%08x appearance=%d faction=%d AI_route=%s test_scope=%s defense=%s ready=1",
            s.resref.c_str(), s.id, kja_dm01_k2::appearance_row(s.identity), faction, route.c_str(),
            s.test_scope ? "console_only" : "none",
            s.defense ? "applied_or_not_requested" : "skipped_native_effect_failed_body_retained");
        devcon_print(text);
        s.reported = true;
    }
}
