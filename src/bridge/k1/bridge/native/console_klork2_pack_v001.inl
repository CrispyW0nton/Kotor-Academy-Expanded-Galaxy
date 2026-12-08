// One atomic four-adult footprint. Included just before console01_spawn.
void console_klork2_pack(int requested, const devcon_native::Position& p) {
    if (requested != 1) {
        console01_result("KLORK2 pack refused: klorpack is exactly four adults; omit the count");
        return;
    }
    auto& rt = kja_enemy::runtime;
    if (const char* why = spawnfix140_admission(p, !spawnfix140_action_requested(), false)) {
        console01_result("KLORK2 pack refused: " + std::string(why));
        return;
    }
    if (_stricmp(p.module, "plcaa") && _stricmp(p.module, "kja_foundry")) {
        console01_result("spawn refused: creature aliases require the Foundry");
        return;
    }
    if (!devcon_native::resource("kja_s4_klor", 2027)) {
        console01_result("KLORK2 pack refused: kja_s4_klor template missing");
        return;
    }
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok || !consolefix3_native::qualified()) {
        console01_result("KLORK2 pack refused: qualified idle native VM required");
        return;
    }
    unsigned free = 0;
    for (auto& s : consolefix3_spawns) {
        if (s.id && s.identity && console01_native::identity(s.id) != s.identity) {
            kja_consolefix3_bind::erase(s.id);
            s = {};
        }
        free += !s.id;
    }
    if (free < 4) {
        console01_result("KLORK2 pack refused: four free creation-ledger entries required");
        return;
    }
    unsigned shared = 0, total = 0, big = 0;
    bool ended = false;
    uint32_t id = 0;
    for (unsigned n = 0; n < 4096; ++n) {
        if (!devcon_native::enumerate(vm, p.area, n == 0, id)) {
            console01_result("KLORK2 pack refused: area enumeration failed");
            return;
        }
        if (id == kja_testkit_native::invalid_object) {
            ended = true;
            break;
        }
        if (id == p.actor || !console01_native::alive(id, p.area)) continue;
        const bool ally = kja_companion_native::member(id);
        if (!ally) ++total;
        if (ally || kja_enemy_native::is_enemy(id, p.actor) || kja_enemy_native::is_enemy(p.actor, id)) ++shared;
        char tag[32]{};
        kja_companion_native::tag(id, tag);
        const uintptr_t c = console01_native::identity(id);
        if (!_stricmp(tag, "KJA_S2_OWNED") && kja_dm01_k2::appearance_row(c) == 21664) {
            console01_result("KLORK2 pack refused: an owned K'lor pack is already alive");
            return;
        }
        bool large = !_stricmp(tag, "KJA_S2_OWNED");
        for (const auto& s : consolefix3_spawns)
            if (s.id == id && s.identity == c && s.large) large = true;
        big += large;
    }
    if (!ended || !kja_console01::capacity(shared, total, big, 4, false) || shared + 4 > rt.s.max_owned) {
        console01_result("KLORK2 pack refused: shared ownership/area/large-creature cap (7 / 24 / 2)");
        return;
    }
    kja_ja_block j{};
    const float yaw = console01_peer(j) ? j.view_yaw_k2 : atan2f(p.facing.y, p.facing.x);
    kja_vec3 centre{}, places[4]{}, prior[7]{};
    kja_consolefix2::SearchStats search{};
    if (spawnpick_batch.active && spawnnear_use()) {
        if (spawnpick_batch.count != 4) {
            console01_result("KLORK2 pack refused: near batch must contain four adults");
            return;
        }
        for (int n = 0; n < 4; ++n) places[n] = spawnpick_batch.points[n];
        centre = places[0];
    } else {
        auto ground = [&](kja_vec3 a, kja_vec3& out, const char*& why) {
            return consolefix3_floor(p, p.actor, a, out, why);
        };
        if (!kja_consolefix2::find_place(p.point, yaw, 4.4f, prior, 0, ground, centre, search)) {
            console01_result("KLORK2 pack refused: no clear 4.4m pack footprint");
            return;
        }
        const float dx[4] = {-1.8f, 1.8f, 1.8f, -1.8f}, dy[4] = {-1.8f, -1.8f, 1.8f, 1.8f};
        for (int n = 0; n < 4; ++n) {
            const char* why = "none";
            kja_vec3 candidate{centre.x + dx[n], centre.y + dy[n], centre.z};
            if (!ground(candidate, places[n], why) || fabsf(places[n].z - centre.z) > .35f ||
                !consolefix3_footprint(p, p.actor, places[n], .85f, why)) {
                console01_result("KLORK2 pack refused: a member footprint is blocked");
                return;
            }
        }
    }
    uint32_t ids[4]{};
    uintptr_t identities[4]{};
    unsigned made = 0;
    const char* failure = nullptr;
    for (int n = 0; n < 4; ++n) {
        uint32_t created = kja_testkit_native::invalid_object;
        const bool call = console01_native::spawn(vm, "kja_s4_klor", places[n],
                                                  atan2f(p.point.y - places[n].y, p.point.x - places[n].x), created);
        if (created && created != kja_testkit_native::invalid_object) {
            ids[made] = created;
            identities[made] = console01_native::identity(created);
            ++made;
        }
        if (!call || made != unsigned(n + 1) || !identities[n]) {
            failure = "native_create_or_identity";
            break;
        }
        char tag[32]{}, model[33]{}, label[128]{};
        kja_companion_native::tag(created, tag);
        kja_dm01_k2::model_of(identities[n], model);
        kja_droid_native::appearance_label(identities[n], label);
        if (!kja_klork2::native_identity(unsigned(kja_dm01_k2::appearance_row(identities[n])), label, model, tag) ||
            _stricmp(tag, "KJA_S2_OWNED")) {
            failure = "template_identity";
            break;
        }
        int faction = -1;
        kja_vec3 actual{}, facing{};
        const char* why = "none";
        if (!consolefix3_native::hostile(vm, created, p.actor, faction) ||
            !devcon_native::object_position(created, p.area, actual, facing) ||
            hypotf(actual.x - places[n].x, actual.y - places[n].y) > .5f || fabsf(actual.z - places[n].z) > .6f ||
            !consolefix3_footprint(p, created, actual, .85f, why)) {
            failure = "hostility_or_placement";
            break;
        }
        if (spawnpick_batch.active && spawnnear_use()) {
            float radius = 0, height = 0;
            consolefix2_native::probe_dimensions(created, radius, height);
            if (!std::isfinite(radius) || radius <= 0 || radius > 10 || !std::isfinite(height) || height <= 0 ||
                height > 30 || !spawnnear_confirm(p, created, n, actual, std::max(.85f, radius), why)) {
                failure = "near_actual_footprint_or_native_position";
                break;
            }
        }
    }
    if (failure || made != 4) {
        unsigned cleanup = 0;
        for (unsigned n = 0; n < made; ++n) {
            // IDs belong only to this synchronous transaction. Never erase a recycled identity.
            if (!identities[n] || console01_native::identity(ids[n]) == identities[n])
                cleanup += console01_native::erase_created(vm, ids[n]);
        }
        spawnnear_pack_failed(p, ids, identities, made, cleanup);
        char text[320];
        snprintf(text, sizeof text, "KLORK2 pack rollback created=%u cleanup_requested=%u reason=%s ready=0", made,
                 cleanup, failure ? failure : "incomplete");
        console01_result(text);
        return;
    }
    for (unsigned n = 0; n < 4; ++n) {
        for (auto& s : consolefix3_spawns)
            if (!s.id) {
                s = {};
                s.id = ids[n];
                s.area = p.area;
                s.actor = p.actor;
                s.identity = identities[n];
                s.actor_identity = console01_native::identity(p.actor);
                s.resref = "kja_s4_klor";
                s.label = "klorpack";
                s.module = p.module;
                s.large = false;
                s.placed = true;
                s.bound = true;
                s.reported = true;
                s.appearance = 21664;
                s.faction = 1;
                s.pending = "none";
                break;
            }
        console02_track_spawn(ids[n], p.area, identities[n]);
    }
    char text[512];
    snprintf(
        text, sizeof text,
        "KLORK2 pack_spawn count=4 appearance=21664 centre=(%.3f,%.3f,%.3f) ids=%08x,%08x,%08x,%08x AI_route=stock_K2 ready=1",
        centre.x, centre.y, centre.z, ids[0], ids[1], ids[2], ids[3]);
    console01_result(text);
}
