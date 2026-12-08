std::vector<Console02Spawn> spawnui02_last_batch;
// Legal stock K2 VM script execution; helper uses only a temporary 0.75 s effect.
bool spawnui02_hold(uint32_t id) {
    kja_testkit_native::Vm v{};
    if (strcmp(measured_exe_sha, EXPECTED_SHA) || GetCurrentThreadId() != game_thread || !devcon_native::idle() ||
        !consolefix3_native::qualified() || !devcon_native::resource("kjsu_hold01", 2010) ||
        kja_testkit_native::open(v) != kja_testkit_native::Open::ok)
        return false;
    char b[] = "kjsu_hold01";
    kja_testkit_native::ExoStr script{b, 12};
    __try {
        if (memcmp(reinterpret_cast<const void*>(0x6fd8d0), "\x55\x8b\xec\x83\xec\x08\x89\x4d\xf8\x83\x7d\x08", 12))
            return false;
        reinterpret_cast<int(__thiscall*)(uintptr_t, kja_testkit_native::ExoStr*, uint32_t, int)>(0x6fd8d0)(
            v.vm, &script, id, 1);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool spawnui02_ally(const kja_testkit_native::Vm& v, uint32_t id, uint32_t creator, int& faction) {
    if (!spawnui02 || !spawnui02_teams || !spawnui02_player)
        return consolefix3_native::hostile(v, id, creator, faction);
    namespace tn = kja_testkit_native;
    const int depth = tn::depth(v);
    bool ok = false, staged = false;
    uint32_t mode = 0, self = 0;
    if (!consolefix3_native::qualified() || !devcon_native::idle() || depth != 0) return false;
    __try {
        mode = tn::at<uint32_t>(v.cmds, 4);
        self = tn::at<uint32_t>(v.cmds, 8);
        staged = true;
        tn::at<uint32_t>(v.cmds, 4) = 1;
        tn::at<uint32_t>(v.cmds, 8) = creator;
        ok = reinterpret_cast<const uintptr_t*>(v.table)[412] == 0x66f0a0 && tn::push_int(v, 2) &&
             tn::push_object(v, id) && tn::run(v, 412, 2) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    __try {
        if (staged) {
            tn::at<uint32_t>(v.cmds, 4) = mode;
            tn::at<uint32_t>(v.cmds, 8) = self;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok && tn::depth(v) == depth && consolefix3_native::read_int(v, 713, id, faction) && faction == 2;
}
void spawnui02_spawned(uint32_t id, uint32_t area, uintptr_t identity, bool placed) {
    if (!spawnui02 || !placed || !identity) return;
    if (spawnui02_teams && spawnui02_player) {
        const bool ok = kja_su02_allies::add(id, area, identity);
        log("SPAWNUI02 player_team id=%08x area=%08x ally_registry=%d path=MINDTRICK13O_tamed_follow", id, area,
            int(ok));
    }
    if (spawnui02_ai && !spawnui02_ai_on) {
        for (auto& h : spawnui02_held)
            if (!h.id) {
                h = {id, area, identity, 0};
                const bool ok = spawnui02_hold(id);
                h.due = GetTickCount64() + 250;
                log("SPAWNUI02 ai_hold id=%08x applied=%d lease_ms=750 refresh_ms=250 scope=created_while_off", id,
                    int(ok));
                break;
            }
    }
}
bool spawnfix140_menu_place(const std::string& utc, int count, bool vicinity, bool wantPlayer,
                            const std::string& epoch) {
    if (!spawnui02 || epoch != std::to_string(InterlockedCompareExchange(&spawnui02_epoch, 0, 0))) {
        console02_result("spawn cancelled: area or actor changed after click");
        return true;
    }
    devcon_native::Position pos{};
    if (!spawnpick_gate(pos)) {
        console02_result("spawn refused: stable world and qualified ownership required");
        return true;
    }
    const auto row = std::find_if(console02_spawn_rows.begin(), console02_spawn_rows.end(),
                                  [&](const Console02SpawnRow& r) { return (r.campaign ? r.name : r.utc) == utc; });
    if (row == console02_spawn_rows.end()) {
        console02_result("spawn refused: registered catalog row missing");
        return true;
    }
    console02_refresh_spawns(pos, true);
    const size_t n = size_t(row - console02_spawn_rows.begin());
    if (!console02_campaign_available(*row, kja_devcon::lower(pos.module)) || !spawnpick_available(n, pos)) {
        if (!devcon_native::resource(row->utc.c_str(), 2027))
            console02_result("This area has no creature template named " + row->utc + ".");
        else if (row->campaign)
            console02_result("The loaded creature or a required resource differs from the catalog for " + row->name +
                             ".");
        else
            console02_result(
                "This row is unavailable here. Foundry groups require the Foundry and their enabled preset.");
        return true;
    }
    const auto* preset = testmap01_row(row->utc);
    if (preset && count != preset->count) {
        console02_result("Foundry row requires its fixed quantity");
        return true;
    }
    if (vicinity && (!spawnnear_enabled || console01_noclip_active())) {
        console02_result("Vicinity requires enabled placement and noclip off");
        return true;
    }
    if (wantPlayer && !spawnui02_teams) {
        console02_result("Player team disabled: spawnui02_teams=0");
        return true;
    }
    if (spawnui02_ai && !spawnui02_ai_on && !devcon_native::resource("kjsu_hold01", 2010)) {
        console02_result("spawn refused: AI hold script is not registered; no body created");
        return true;
    }
    if (spawnfix140_defer(pos, [utc, count, vicinity, wantPlayer, epoch] {
            spawnfix140_menu_place(utc, count, vicinity, wantPlayer, epoch);
        }))
        return true;
    console02_spawn_count = count;
    spawnpick_arm(n);
    if (spawnpick.armed != int(n)) return true;
    const int before = int(console02_spawned.size());
    const int savedMode = spawnui02_mode;
    const bool savedTeam = spawnui02_player;
    spawnui02_mode = vicinity ? 2 : 1;
    spawnui02_player = wantPlayer;
    spawnpick_place();
    spawnui02_mode = savedMode;
    spawnui02_player = savedTeam;
    if (spawnnear_retry.id) {
        log("SPAWNUI02 retry cancelled mode=direct cleanup=retained_no_automatic_replacement");
        spawnnear_retry.quarantine = true;
    }
    if (int(console02_spawned.size()) > before) {
        spawnui02_last_batch.assign(console02_spawned.begin() + before, console02_spawned.end());
        spawnui02_recent.erase(std::remove(spawnui02_recent.begin(), spawnui02_recent.end(), utc),
                               spawnui02_recent.end());
        spawnui02_recent.insert(spawnui02_recent.begin(), utc);
        if (spawnui02_recent.size() > 32) spawnui02_recent.pop_back();
    }
    log("SPAWNUI02 direct utc=%s mode=%s team=%s requested=%d returned_ids=%d native_result=CONSOLEFIX3",
        row->utc.c_str(), vicinity ? "vicinity" : "crosshair", wantPlayer ? "player" : "enemy", count,
        int(console02_spawned.size()) - before);
    return true;
}
bool spawnui02_execute(const std::string& text) {
    if (!spawnui02) return false;
    const auto p = kja_devcon::parse(text);
    if (p.words.empty()) return false;
    const auto cmd = kja_devcon::lower(p.words[0]);
    if (cmd == "help" && p.words.size() == 2 && p.words[1] == "ai") {
        console02_result(
            "ai [on|off]: session staging; only NPCs created while off are held; ai on releases within 0.75 simulation seconds; load resets on. su02open: open NPC menu. spawn undo / spawn remove: only this session's tracked spawns.");
        return true;
    }
    if (cmd == "ai") {
        if (!spawnui02_ai) {
            console02_result("ai disabled: spawnui02_ai=0");
            return true;
        }
        if (!p.error.empty() || p.words.size() > 2 ||
            (p.words.size() == 2 && p.words[1] != "on" && p.words[1] != "off")) {
            console02_result("ai [on|off]");
            return true;
        }
        if (p.words.size() == 2) {
            const bool want = p.words[1] == "on";
            if (want != spawnui02_ai_on) {
                spawnui02_ai_on = want;
                log("SPAWNUI02 ai state=%s scope=created_while_off session_only=1 release_bound_ms=750",
                    want ? "on" : "off");
            }
        }
        console02_result(std::string("AI ") + (spawnui02_ai_on ? "on" : "off") +
                         " (new spawns; release <=0.75 simulation seconds)");
        return true;
    }
    if (cmd == "su02open") {
        if (p.words.size() == 1) spawnui_open("");
        return true;
    }
    if (cmd == "spawn" && p.words.size() == 2 && (p.words[1] == "undo" || p.words[1] == "remove")) {
        devcon_native::Position pos{};
        kja_testkit_native::Vm v{};
        if (!spawnpick_gate(pos) || kja_testkit_native::open(v) != kja_testkit_native::Open::ok) {
            console02_result("remove refused: stable world / qualified VM required");
            return true;
        }
        const auto targets = p.words[1] == "undo" ? spawnui02_last_batch : console02_spawned;
        unsigned requested = 0;
        for (auto i = targets.rbegin(); i != targets.rend(); ++i) {
            if (i->area != pos.area || !i->identity || i->id == pos.actor || kja_companion_native::member(i->id) ||
                console01_native::identity(i->id) != i->identity)
                continue;
            requested += console01_native::erase_created(v, i->id);
        }
        console02_result("remove my spawns requested=" + std::to_string(requested) +
                         "; destruction pending native readback");
        log("SPAWNUI02 cleanup mode=%s requested=%u ledger=console_created_identity_only", p.words[1].c_str(),
            requested);
        return true;
    }
    if (cmd != "su02spawn") return false;
    if (!p.error.empty() || p.words.size() != 6) {
        console02_result("spawn request malformed");
        return true;
    }
    if (p.words[5] != std::to_string(InterlockedCompareExchange(&spawnui02_epoch, 0, 0))) {
        console02_result("spawn cancelled: area or actor changed after click");
        return true;
    }
    int count = 0;
    if (!kja_devcon::integer(p.words[2], 1, 7, count) || (p.words[3] != "crosshair" && p.words[3] != "vicinity") ||
        (p.words[4] != "enemy" && p.words[4] != "player")) {
        console02_result("spawn request arguments refused");
        return true;
    }
    return spawnfix140_menu_place(p.words[1], count, p.words[3] == "vicinity", p.words[4] == "player", p.words[5]);
}
bool spawnui02_key_free() {
    if (!spawnui02 || !spawnui02_hotkey || spawnui02_key < 8 || spawnui02_key > 254) return false;
    std::string why;
    if (!console02_binding_free(spawnui02_key, why)) return false;
    if (spawnui02_key >= VK_F1 && spawnui02_key <= VK_F12 && !console02_bindings[spawnui02_key - VK_F1].empty())
        return false;
    for (auto key : spawnpick.key)
        if (key == spawnui02_key) return false;
    return true;
}
void testmap02_cleanup(const devcon_native::Position& p) {
    if (!testmap02::foundry(p.module)) return;
    testmap02::prune(p.area, console01_native::identity);
    const uint64_t now = GetTickCount64();
    for (auto& e : testmap02::spawns) {
        if (!e.id || e.removal_requested || e.row->role == testmap02::Role::calo) continue;
        kja_enemy_native::Facts f{};
        if (!kja_enemy_native::facts(e.id, f, false) || f.area != e.area) continue;
        if (f.hp > 0) {
            e.defeat_at = 0;
            continue;
        }
        if (!e.defeat_at) {
            e.defeat_at = now;
            log("TESTMAP02 defeat id=%08x alias=%s hp=%d", e.id, e.row->tag, f.hp);
            continue;
        }
        if (now - e.defeat_at < 3500) continue;
        devcon_native::Position stable{};
        kja_testkit_native::Vm v{};
        if (!spawnpick_gate(stable) || stable.area != p.area ||
            kja_testkit_native::open(v) != kja_testkit_native::Open::ok)
            continue;
        if (console01_native::identity(e.id) != e.identity) continue;
        e.removal_requested = console01_native::erase_created(v, e.id);
        log("TESTMAP02 cleanup id=%08x alias=%s requested=%d", e.id, e.row->tag, int(e.removal_requested));
    }
}
void spawnui02_tick() {
    if (!spawnui02) return;
    if (!console02_active()) {
        spawnui02_ai_on = true;
        kja_su02_allies::clear();
        spawnui02_last_batch.clear();
        for (auto& h : spawnui02_held) h = {};
        return;
    }
    spawnui_build();
    const auto scene = kja_script::read();
    devcon_native::Position p{};
    const bool world = devcon_native::position(p);
    static uint32_t area = 0;
    static uintptr_t actor = 0;
    const uintptr_t identity = world ? console01_native::identity(p.actor) : 0;
    const bool valid = world && identity && !scene.loading && !scene.no_world && !scene.fault;
    const bool left = !valid && actor;
    if (left || (valid && (area != p.area || actor != identity))) {
        if (!spawnui02_ai_on)
            log("SPAWNUI02 ai state=on reason=load_area_or_actor_change release=temporary_effect_expiry");
        InterlockedIncrement(&spawnui02_epoch);
        spawnui02_last_batch.clear();
        spawnui02_ai_on = true;
        kja_su02_allies::clear();
        for (auto& h : spawnui02_held) h = {};
        area = valid ? p.area : 0;
        actor = valid ? identity : 0;
    }
    if (spawnui02_hotkey && spawnui02_key >= 8 && spawnui02_key <= 254) {
        const bool down = (GetAsyncKeyState(int(spawnui02_key)) & 0x8000) != 0;
        const bool edge = down && !spawnui02_keyheld;
        spawnui02_keyheld = down;
        if (edge && foreground() &&
            !((GetAsyncKeyState(VK_MENU) | GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_SHIFT)) & 0x8000)) {
            std::string why;
            bool free = console02_binding_free(spawnui02_key, why);
            if (spawnui02_key >= VK_F1 && spawnui02_key <= VK_F12 &&
                !console02_bindings[spawnui02_key - VK_F1].empty()) {
                free = false;
                why = "console binding";
            }
            for (auto k : spawnpick.key)
                if (k == spawnui02_key) {
                    free = false;
                    why = "spawn placement binding";
                }
            if (free && world && !scene.loading && !scene.no_world) {
                if (InterlockedCompareExchange(&devcon_open, 0, 0) && console02_tab == 3)
                    devcon_toggle(false);
                else
                    spawnui_open("");
                log("SPAWNUI02 hotkey vk=%u admitted=1 conflicts=resolved_K2_JKA_KJA_bindings", spawnui02_key);
            } else
                log("SPAWNUI02 hotkey vk=%u admitted=0 reason=%s", spawnui02_key,
                    free ? "no_stable_world" : why.c_str());
        }
    }
    for (auto& e : kja_su02_allies::entries)
        if (e.id && console01_native::identity(e.id) != e.identity) e = {};
    if (!InterlockedCompareExchange(&devcon_open, 0, 0)) {
        spawnui02_dragging = false;
        spawnui02_quantity_focus = false;
    }
    if (!world || scene.loading || scene.no_world || !devcon_native::idle()) return;
    if (!scene.pause && !scene.fault) testmap02_cleanup(p);
    for (auto& h : spawnui02_held) {
        if (!h.id) continue;
        if (console01_native::identity(h.id) != h.identity || h.area != p.area) {
            h = {};
            continue;
        }
        if (spawnui02_ai_on) {
            h = {};
            continue;
        }
        if (GetTickCount64() >= h.due) {
            spawnui02_hold(h.id);
            h.due = GetTickCount64() + 250;
        }
    }
    static uint64_t next = 0;
    if (GetTickCount64() < next) return;
    next = GetTickCount64() + 500;
    kja_testkit_native::Vm vm{};
    spawnui02_left = 0;
    spawnui02_large_left = 0;
    spawnui02_capacity = "capacity read pending";
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) return;
    unsigned shared = 0, total = 0, big = 0;
    bool ended = false;
    for (unsigned n = 0; n < 4096; ++n) {
        uint32_t id = 0;
        if (!devcon_native::enumerate(vm, p.area, n == 0, id)) break;
        if (id == kja_testkit_native::invalid_object) {
            ended = true;
            break;
        }
        if (id == p.actor || !console01_native::alive(id, p.area)) continue;
        bool tracked = false;
        if (console363_reserved(id, p.area, tracked)) ++shared;
        if (tracked) ++total;
        bool large = false;
        char tag[32]{};
        kja_companion_native::tag(id, tag);
        large = !_stricmp(tag, "KJA_S2_OWNED") && kja_dm01_k2::appearance_row(console01_native::identity(id)) != 21664;
        for (const auto& s : consolefix3_spawns)
            if (s.id == id && s.identity == console01_native::identity(id) && s.large) large = true;
        big += large;
    }
    if (ended) {
        spawnui02_left = std::max(
            0, std::min({7 - int(shared), 24 - int(total), int(kja_enemy::runtime.s.max_owned) - int(shared)}));
        spawnui02_large_left = std::max(0, 2 - int(big));
        spawnui02_capacity = "shared 7 / area 24 / large 2";
    }
}
