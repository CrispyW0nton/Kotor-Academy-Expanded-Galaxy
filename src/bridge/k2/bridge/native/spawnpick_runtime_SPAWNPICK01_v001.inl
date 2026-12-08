// CPU game-thread workflow over the live CONSOLE02 table; compiled before devcon_execute.
namespace SP = kja_spawnpick;
struct SpawnpickState {
    bool ready = false, marker = true, admitted = false;
    int armed = -1, count = 1, face = 0;
    float range = 40.f;
    unsigned key[5]{VK_OEM_1, 0, 0, VK_OEM_MINUS, VK_OEM_PLUS};
    bool held[5]{};
    devcon_native::Position scope{};
    uintptr_t actor_identity = 0;
    bool aim_ok = false;
    SP::V eye{}, forward{}, left{}, up{}, aim{};
    float fov = 55, aspect = 1.7778f;
    uint64_t aim_at = 0;
    std::string cam = "unavailable", reason = "not aimed";
} spawnpick;
SP::V spv(kja_vec3 p) {
    return {p.x, p.y, p.z};
}
kja_vec3 spk(SP::V p) {
    return {p.x, p.y, p.z};
}
bool spawnpick_gate(devcon_native::Position& p) {
    return spawnpick_enabled && console02_active() && consolefix3_enabled && GetCurrentThreadId() == game_thread &&
           !strcmp(measured_exe_sha, EXPECTED_SHA) && devcon_native::idle() && devcon_native::position(p);
}
void spawnpick_configure() {
    if (spawnpick.ready) return;
    spawnpick.ready = true;
    wchar_t ini[MAX_PATH]{};
    path(ini, L"kja_bridge.ini");
    spawnpick_enabled = GetPrivateProfileIntW(L"kja", L"spawnpick", 1, ini) != 0;
    spawnpick.marker = GetPrivateProfileIntW(L"kja", L"spawnpick_marker", 1, ini) != 0;
    spawnnear_enabled = GetPrivateProfileIntW(L"kja", L"spawnpick_near_player", 1, ini) != 0;
    wchar_t nearMax[64]{};
    GetPrivateProfileStringW(L"kja", L"spawnpick_near_max_m", L"12", nearMax, 64, ini);
    const float nm = float(_wtof(nearMax));
    spawnnear_max = std::isfinite(nm) ? std::clamp(nm, 3.f, 25.f) : 12.f;
    log("SPAWNPICK near config enabled=%d max_m=%.2f", int(spawnnear_enabled), spawnnear_max);
    wchar_t range[64]{};
    GetPrivateProfileStringW(L"kja", L"spawnpick_range_m", L"40", range, 64, ini);
    const float r = float(_wtof(range));
    spawnpick.range = std::isfinite(r) ? std::clamp(r, 2.f, 100.f) : 40.f;
    const wchar_t* names[] = {L"spawnpick_place_vk", L"spawnpick_prev_vk", L"spawnpick_next_vk", L"spawnpick_less_vk",
                              L"spawnpick_more_vk"};
    for (int i = 0; i < 5; ++i) {
        const unsigned key = GetPrivateProfileIntW(L"kja", names[i], int(spawnpick.key[i]), ini);
        std::string why;
        const unsigned scan = MapVirtualKeyW(key, MAPVK_VK_TO_VSC);
        bool free = key >= 8 && key <= 254 && scan > 1 && scan < 128 && key != VK_OEM_3 && key != VK_SHIFT &&
                    key != VK_CONTROL && key != VK_MENU && key != VK_LSHIFT && key != VK_RSHIFT && key != VK_LCONTROL &&
                    key != VK_RCONTROL && key != VK_LMENU && key != VK_RMENU && console02_binding_free(key, why);
        if (scan && GetPrivateProfileIntW(L"kja", L"saberforms_keys", 1, ini)) {
            const auto formPrev = GetPrivateProfileIntW(L"kja", L"saberforms_prev_dik", 0x1a, ini);
            const auto formNext = GetPrivateProfileIntW(L"kja", L"saberforms_next_dik", 0x1b, ini);
            const UINT extended = MapVirtualKeyW(key, MAPVK_VK_TO_VSC_EX);
            const UINT dik = (extended & 0xffu) | ((extended & 0xff00u) == 0xe000u ? 0x80u : 0u);
            if (dik == formPrev || dik == formNext) {
                free = false;
                why = "saber form key";
            }
        }
        if (key >= VK_F1 && key <= VK_F12 && !console02_bindings[key - VK_F1].empty()) {
            free = false;
            why = "console bind";
        }
        for (int j = 0; j < i; ++j)
            if (key == spawnpick.key[j]) {
                free = false;
                why = "duplicate SPAWNPICK key";
            }
        spawnpick.key[i] = free ? key : 0;
        log("SPAWNPICK key action=%d vk=%u admitted=%d reason=%s", i, key, int(free),
            free ? "resolved_K2_JKA_KJA_free" : why.c_str());
    }
    log("SPAWNPICK config v001 enabled=%d range_m=%.2f marker=%d place_vk=%u prev_vk=%u next_vk=%u less_vk=%u more_vk=%u battle=not_implemented",
        int(spawnpick_enabled), spawnpick.range, int(spawnpick.marker), spawnpick.key[0], spawnpick.key[1],
        spawnpick.key[2], spawnpick.key[3], spawnpick.key[4]);
}
bool spawnpick_available(size_t n, const devcon_native::Position& p) {
    if (n >= console02_spawn_rows.size()) return false;
    const auto& r = console02_spawn_rows[n];
    if (testmap01_row(r.utc) && !testmap02::foundry(p.module)) return false;
    if (!devcon_native::resource(r.utc.c_str(), 2027) || n >= console02_spawn_admitted.size() ||
        !console02_spawn_admitted[n])
        return false;
    if (r.group.compare(0, 11, "Test bodies") == 0) {
        auto a = kja_devcon::parse(r.name);
        int ordinal = 0;
        if (a.words.size() != 3 || !kja_devcon::integer(a.words[2], 1, 32, ordinal) || !kja_e09_k2::cfg.enabled)
            return false;
        const bool flyer = a.words[1] == "flyer";
        return (flyer ? kja_e09_k2::cfg.flyers : kja_e09_k2::cfg.native) &&
               kja_consolefix3::route_at(kja_e09_k2::cfg, a.words[1], unsigned(ordinal));
    }
    if (!r.campaign && !spawnui02_arena(r.utc.c_str()) &&
        !kja_testfix12l::module_scope(r.modules, kja_devcon::lower(p.module), r.foundry))
        return false;
    if (r.foundry && r.npc.empty() && r.name != "nydak" && !kja_cr02_bridge::enabled) {
        // SPAWNALL may explicitly admit these aliases when CREATURE02 is disabled.
        return console02_spawn_visible(n);
    }
    return true;
}
std::vector<SP::Entry> spawnpick_rows(const devcon_native::Position& p) {
    std::vector<SP::Entry> out;
    for (size_t n = 0; n < console02_spawn_rows.size(); ++n)
        if (spawnpick_available(n, p)) {
            const auto& r = console02_spawn_rows[n];
            out.push_back({int(n + 1), r.name, r.utc, r.group});
        }
    return out;
}
std::string spawnpick_key_label(unsigned key) {
    if (!key) return "unbound";
    char label[64]{};
    const unsigned scan = MapVirtualKeyW(key, MAPVK_VK_TO_VSC);
    if (!GetKeyNameTextA(LONG(scan << 16), label, 64)) return "vk=" + std::to_string(key);
    return label;
}
std::string spawnpick_controls() {
    const auto rows = (!spawnpick.key[1] && !spawnpick.key[2]) ? std::string("Spawn tab: Up / Down")
                                                               : spawnpick_key_label(spawnpick.key[1]) + " / " +
                                                                     spawnpick_key_label(spawnpick.key[2]) + " row";
    return spawnpick_key_label(spawnpick.key[0]) + " place | " + rows + " | " + spawnpick_key_label(spawnpick.key[3]) +
           " / " + spawnpick_key_label(spawnpick.key[4]) + " count";
}
std::string spawnpick_status() {
    if (spawnpick.armed < 0 || size_t(spawnpick.armed) >= console02_spawn_rows.size()) return "armed: none";
    return "armed: " + console02_spawn_rows[size_t(spawnpick.armed)].name + " x" + std::to_string(spawnpick.count) +
           " hostile | " + spawnpick.cam + " | " + (spawnpick.aim_ok ? "ground ready" : spawnpick.reason);
}
void spawnpick_count(int n) {
    const auto* row = spawnpick.armed >= 0 && size_t(spawnpick.armed) < console02_spawn_rows.size()
                          ? testmap01_row(console02_spawn_rows[size_t(spawnpick.armed)].utc)
                          : nullptr;
    spawnpick.count = row ? row->count : std::clamp(n, 1, 7);
    console02_spawn_count = spawnpick.count;
    console02_notice = spawnpick_status();
}
bool spawnpick_browser_arm(size_t n) {
    if (!spawnpick_enabled) return false;
    // WndProc follows the original browser queue contract; no native resource/actor calls here.
    if (n < console02_spawn_rows.size())
        console02_queue("spawn arm " + std::to_string(n + 1) + " " + std::to_string(console02_spawn_count));
    return true;
}
bool spawnpick_arm(size_t n) {
    spawnpick_configure();
    if (!spawnpick_enabled) return false;
    devcon_native::Position p{};
    if (!spawnpick_gate(p) || !spawnpick_available(n, p)) {
        spawnpick.armed = -1;
        console02_result("Cannot arm this template in the current area. Check the Spawn tab for its availability.");
        return true;
    }
    spawnpick.armed = int(n);
    spawnpick.scope = p;
    spawnpick.actor_identity = console01_native::identity(p.actor);
    spawnpick.aim_ok = false;
    spawnpick_count(console02_spawn_count);
    console02_notice = spawnpick_status();
    console02_result(console02_notice);
    return true;
}
// Current native rendered camera, including CAM03 chase and FP offsets; never player-facing approximation. Same
// exact-image camera fields already used by KjaBeforeRender and camera_native_FPV01.
bool spawnpick_camera(const devcon_native::Position& p) {
    if (GetCurrentThreadId() != game_thread || strcmp(measured_exe_sha, EXPECTED_SHA)) return false;
    __try {
        const uintptr_t mod = cam_module(), camera = mod ? *reinterpret_cast<uintptr_t*>(mod + 0x40) : 0;
        if (!camera || *reinterpret_cast<uintptr_t*>(camera) != 0x98c45c) return false;
        const auto c = kja_vert_native::creature(kja_vert_native::server(), p.actor);
        if (!c || kja_vert_native::field<uint32_t>(c, 0x90) != p.area) return false;
        spawnpick.eye = spv(*reinterpret_cast<kja_vec3*>(camera + 0xa8));
        const float* q = reinterpret_cast<const float*>(camera + 0xb4);
        if (!SP::finite(spawnpick.eye) || !SP::forward(q[0], q[1], q[2], q[3], spawnpick.forward)) return false;
        const float w = q[0], x = q[1], y = q[2], z = q[3], n = w * w + x * x + y * y + z * z;
        spawnpick.left = {-1 + 2 * (y * y + z * z) / n, -2 * (x * y + w * z) / n, -2 * (x * z - w * y) / n};
        spawnpick.up = {2 * (x * y - w * z) / n, 1 - 2 * (x * x + z * z) / n, 2 * (y * z + w * x) / n};
        spawnpick.fov = *reinterpret_cast<float*>(camera + 0x204);
        const int width = *reinterpret_cast<int*>(camera + 0x220), height = *reinterpret_cast<int*>(camera + 0x224);
        if (width < 1 || height < 1 || !std::isfinite(spawnpick.fov) || spawnpick.fov < 10 || spawnpick.fov > 170)
            return false;
        spawnpick.aspect = float(width) / height;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
uintptr_t spawnpick_area(const devcon_native::Position& p) {
    __try {
        const auto c = kja_vert_native::creature(kja_vert_native::server(), p.actor);
        return c && kja_vert_native::field<uint32_t>(c, 0x90) == p.area
                   ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c)
                   : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
#include "spawnnear_runtime_SPAWNPICK2_v001.inl"
bool spawnpick_aim(const devcon_native::Position& p) {
    spawnpick.aim_ok = false;
    spawnpick.reason = "camera unavailable";
    spawnpick.aim_at = GetTickCount64();
    if (!spawnpick_camera(p)) return false;
    kja_ja_block j{};
    spawnpick.cam = console01_noclip_active() ? "noclip"
                    : control.requested && console01_peer(j)
                        ? ((j.flags & KJA_JA_THIRD_PERSON) ? "JKA-third" : "JKA-first")
                        : "K2";
    const auto a = spawnpick.eye, d = spawnpick.forward;
    const float range = spawnpick.range;
    using namespace kja_fpmuzzle;
    const auto ray = kja_fpmuzzle_native::trace(spawnpick_area(p), p.actor, {a.x, a.y, a.z},
                                                {a.x + d.x * range, a.y + d.y * range, a.z + d.z * range});
    spawnpick.reason = ray.state == Clearance::clear ? "no surface within range" : "surface trace unavailable";
    if (ray.state != Clearance::blocked) return false;
    const SP::V hit{float(ray.hit.x), float(ray.hit.y), float(ray.hit.z)};
    if (!SP::finite(hit)) return false;
    const float hitDistance =
        std::sqrt((hit.x - a.x) * (hit.x - a.x) + (hit.y - a.y) * (hit.y - a.y) + (hit.z - a.z) * (hit.z - a.z));
    if (hitDistance < .02f || hitDistance > range + .01f) return false;
    kja_vert_native::Query query{game_thread, p.actor, p.area};
    float best = 1e9f;
    SP::V target{};
    // Bounded nearest walkmesh search around FIRST surface; no continuation through the wall/floor.
    for (int ring = 0; ring <= 3; ++ring)
        for (int k = 0; k < (ring ? 16 : 1); ++k) {
            const float ang = float(k) * 6.2831853f / 16.f;
            const kja_vec3 point{hit.x + cosf(ang) * ring * .25f, hit.y + sinf(ang) * ring * .25f, hit.z + .35f};
            kja_vert::Surface s{};
            if (!query.project(point, .35f, s) || fabsf(s.point.z - hit.z) > .75f || !query.clear(s.point)) continue;
            const float dx = s.point.x - hit.x, dy = s.point.y - hit.y, dz = s.point.z - hit.z,
                        dist = dx * dx + dy * dy + dz * dz;
            // Ensure the snapped ground is visible without selecting beyond the first obstruction.
            const auto sight = kja_fpmuzzle_native::trace(spawnpick_area(p), p.actor, {a.x, a.y, a.z},
                                                          {s.point.x, s.point.y, s.point.z + .08f});
            if (sight.state != Clearance::clear || dist >= best) continue;
            best = dist;
            target = spv(s.point);
        }
    spawnpick.reason = "no walkable ground at first surface";
    if (best == 1e9f) return false;
    spawnpick.aim = target;
    spawnpick.aim_ok = true;
    spawnpick.reason = "ground ready";
    return true;
}
void spawnpick_created(const char* row, int index, uint32_t id, kja_vec3 actual) {
    log("SPAWNPICK place row=%s n=%d side=%s pos=(%.2f %.2f %.2f) cam=%s id=%08x batch_index=%d actual=1 AI_grant=pending",
        row, spawnpick_batch.count, "hostile", actual.x, actual.y, actual.z, spawnpick.cam.c_str(), id, index + 1);
}
void spawnpick_place() {
    devcon_native::Position p{};
    if (!spawnpick_gate(p)) {
        console02_result("spawn here refused: stable world, console01/02 and consolefix3 required");
        return;
    }
    if (spawnpick.armed < 0 || !spawnpick_available(size_t(spawnpick.armed), p)) {
        console02_result("spawn here: arm an available row first");
        return;
    }
    if (!console02_campaign_available(console02_spawn_rows[size_t(spawnpick.armed)], kja_devcon::lower(p.module))) {
        console02_result("spawn refused: the effective campaign template changed");
        return;
    }
    const auto armed = spawnpick.armed, count = spawnpick.count, face = spawnpick.face;
    const auto utc = console02_spawn_rows[size_t(armed)].utc;
    const bool player = spawnui02_player;
    if (spawnfix140_defer(p, [=] {
            if (spawnpick.armed != armed || spawnpick.count != count || spawnpick.face != face ||
                size_t(armed) >= console02_spawn_rows.size() || console02_spawn_rows[size_t(armed)].utc != utc ||
                spawnui02_player != player) {
                console02_result("spawn cancelled: armed request changed");
                return;
            }
            spawnpick_place();
        }))
        return;
    if (spawnnear_use()) {
        spawnnear_place(p);
        return;
    }
    if (!spawnpick_aim(p)) {
        console02_result("spawn here refused: " + spawnpick.reason + " (range " + std::to_string(spawnpick.range) +
                         " m)");
        return;
    }
    const auto& r = console02_spawn_rows[size_t(spawnpick.armed)];
    SP::V points[7]{};
    const char* why = "none";
    consolefix3_native::TemplateInfo metadata{};
    float radius = r.radius;
    if (consolefix3_native::template_info(r.utc.c_str(), metadata)) radius = std::max(radius, metadata.radius);
    auto ground = [&](SP::V a, SP::V& o) {
        kja_vert_native::Query q{game_thread, p.actor, p.area};
        kja_vert::Surface s{};
        if (!q.project({a.x, a.y, a.z + .35f}, .35f, s) || fabsf(s.point.z - a.z) > .35f || !q.clear(s.point)) {
            why = "walkmesh_or_capsule";
            return false;
        }
        for (int k = 0; k < 16; ++k) {
            float angle = k * 6.2831853f / 16.f;
            kja_vert::Surface rim{};
            if (!q.project({s.point.x + cosf(angle) * radius, s.point.y + sinf(angle) * radius, s.point.z + .35f}, .35f,
                           rim) ||
                fabsf(rim.point.z - s.point.z) > .35f || !q.clear(rim.point)) {
                why = "rim_clearance";
                return false;
            }
        }
        const auto eye = spawnpick.eye;
        float dx = s.point.x - eye.x, dy = s.point.y - eye.y, dz = s.point.z - eye.z;
        if (dx * dx + dy * dy + dz * dz > spawnpick.range * spawnpick.range) {
            why = "batch_exceeds_range";
            return false;
        }
        const auto sight = kja_fpmuzzle_native::trace(spawnpick_area(p), p.actor, {eye.x, eye.y, eye.z},
                                                      {s.point.x, s.point.y, s.point.z + .08f});
        if (sight.state != kja_fpmuzzle::Clearance::clear) {
            why = "batch_ground_occluded";
            return false;
        }
        o = spv(s.point);
        return true;
    };
    if (!SP::pack(spawnpick.aim, radius, spawnpick.count, ground, points)) {
        console02_result("spawn here refused: no non-overlapping walkable footprint for batch; " + std::string(why));
        return;
    }
    spawnpick_batch = {};
    spawnpick_batch.count = spawnpick.count;
    spawnpick_batch.eye = spk(spawnpick.eye);
    spawnpick_batch.range = spawnpick.range;
    for (int i = 0; i < spawnpick.count; ++i) {
        spawnpick_batch.points[i] = spk(points[i]);
        float yaw = atan2f(p.point.y - points[i].y, p.point.x - points[i].x);
        if (spawnpick.face == 1) yaw += 3.14159265f;
        if (spawnpick.face == 2) yaw = atan2f(spawnpick.forward.y, spawnpick.forward.x);
        spawnpick_batch.yaw[i] = yaw;
    }
    spawnpick_batch.active = true;
    if (r.group.compare(0, 11, "Test bodies") == 0) {
        const auto words = kja_devcon::parse(r.name);
        int ordinal = 0;
        kja_devcon::integer(words.words[2], 1, 32, ordinal);
        const bool flyer = words.words[1] == "flyer";
        const auto* test = kja_consolefix3::route_at(kja_e09_k2::cfg, words.words[1], unsigned(ordinal));
        if (test) {
            kja_consolefix3::RawArgs args{};
            args.resref = r.utc;
            args.count = spawnpick.count;
            consolefix3_raw(args, p, test, flyer, unsigned(ordinal));
        }
    } else {
        kja_console01::Spawn row{r.name.c_str(),
                                 r.utc.c_str(),
                                 r.npc.c_str(),
                                 spawnui02 ? radius : r.radius,
                                 r.big || (spawnui02 && metadata.large),
                                 r.foundry};
        console01_spawn(row, spawnpick.count, p);
    }
    spawnpick_batch.active = false;
    // Native CONSOLEFIX3 logs acknowledge actual body creation/position and delayed AI grants individually.
    log("SPAWNPICK request row=%s n=%d side=%s pos=(%.2f %.2f %.2f) cam=%s outcome=see_CONSOLEFIX3_readback battle_hold=unavailable",
        r.name.c_str(), spawnpick.count, "hostile", spawnpick.aim.x, spawnpick.aim.y, spawnpick.aim.z,
        spawnpick.cam.c_str());
}
bool spawnpick_execute(const std::string& text) {
    spawnpick_configure();
    if (!spawnpick_enabled) return false;
    const auto p = kja_devcon::parse(text);
    if (p.error.empty() && p.words.size() == 2 && kja_devcon::lower(p.words[0]) == "help" &&
        kja_devcon::lower(p.words[1]) == "spawn") {
        if (spawnui02) {
            console02_result(
                "F6 > Spawn (F7 is Camera). spawn list [search or planet suffix: tel/nar/dxn/dan/ond/kor]: K2-style NPC menu; direct crosshair/vicinity buttons; quantity 1..7; Enemy/Player; ai [on|off]; spawn undo (last menu batch); spawn remove (tracked session bodies). Caps and placement still apply.");
            return true;
        }
        console02_result(
            "spawn or spawn list [text]: numbered available rows; spawn [arm] <number|name|unique-prefix> [1..7] [hostile]; spawn here; spawn prev/next; spawn count <1..7|+|->; spawn face toward|away|camera; spawn marker on|off; spawn disarm. LIVE HOSTILE; battle staging not implemented.");
        return true;
    }
    if (!p.words.empty() && kja_devcon::lower(p.words[0]) == "battle") {
        console02_result(
            "battle unavailable: this source candidate covers picker/placement only; no hold/go, teams or layouts; placed NPCs are live hostile");
        return true;
    }
    if (p.words.empty() || kja_devcon::lower(p.words[0]) != "spawn") return false;
    const auto& a = p.words;
    const auto cmd = a.size() > 1 ? kja_devcon::lower(a[1]) : "list";
    if (cmd == "raw" || cmd == "route") return false;
    if (!p.error.empty()) {
        console02_result("spawn refused: " + p.error);
        return true;
    }
    devcon_native::Position world{};
    if (!spawnpick_gate(world)) {
        console02_result("spawn refused: stable world and console01/02/consolefix3 required");
        return true;
    }
    console02_refresh_spawns(world, true);
    const auto rows = spawnpick_rows(world);
    if (cmd == "list") {
        std::string filter;
        for (size_t i = 2; i < a.size(); ++i) {
            if (!filter.empty()) filter += ' ';
            filter += a[i];
        }
        if (spawnui_open(filter)) return true; // Use the existing console input/pause lease
        // Keep a full explicit listing reachable with PgUp/PgDn, beyond the normal 512 lines.
        devcon_editor.scrollback_limit =
            std::max(devcon_editor.scrollback_limit, std::min<size_t>(16384, rows.size() * 2 + 128));
        std::string group;
        unsigned shown = 0;
        for (const auto& r : rows)
            if (SP::match(r, filter)) {
                if (group != r.group) {
                    group = r.group;
                    console02_result("[" + group + "]");
                }
                console02_result(std::to_string(r.id) + ". " + r.name + " [" + r.utc + "]");
                ++shown;
            }
        console02_result("spawn list module=" + std::string(world.module) + " rows=" + std::to_string(shown) +
                         "; numbers stay fixed when filtering; F6 Spawn: type to search, click to arm");
        return true;
    }
    if (cmd == "disarm" && a.size() == 2) {
        spawnpick.armed = -1;
        spawnpick.aim_ok = false;
        console02_result("armed: none");
        return true;
    }
    if (cmd == "here" && a.size() == 2) {
        spawnpick_place();
        return true;
    }
    if ((cmd == "prev" || cmd == "next") && a.size() == 2) {
        if (rows.empty()) {
            console02_result("spawn: no available rows");
            return true;
        }
        int i = cmd == "next" ? -1 : 0;
        for (size_t n = 0; n < rows.size(); ++n)
            if (rows[n].id == spawnpick.armed + 1) i = int(n);
        i = (i + (cmd == "next" ? 1 : int(rows.size()) - 1)) % int(rows.size());
        spawnpick_arm(size_t(rows[size_t(i)].id - 1));
        return true;
    }
    if (cmd == "count" && a.size() == 3) {
        int n = 0;
        if (a[2] == "+")
            n = spawnpick.count + 1;
        else if (a[2] == "-")
            n = spawnpick.count - 1;
        else if (!kja_devcon::integer(a[2], 1, 7, n)) {
            console02_result("spawn count <1..7|+|->");
            return true;
        }
        spawnpick_count(n);
        console02_result(spawnpick_status());
        return true;
    }
    if (cmd == "face" && a.size() == 3) {
        const auto f = kja_devcon::lower(a[2]);
        if (f == "toward" || f == "away" || f == "camera") {
            spawnpick.face = f == "toward" ? 0 : f == "away" ? 1 : 2;
            console02_result("spawn facing=" + f);
        } else
            console02_result("spawn face <toward|away|camera>");
        return true;
    }
    if (cmd == "marker" && a.size() == 3) {
        if (a[2] == "on" || a[2] == "off") {
            spawnpick.marker = a[2] == "on";
            console02_result("spawn marker " + a[2]);
        } else
            console02_result("spawn marker <on|off>");
        return true;
    }
    if (cmd == "undo" || cmd == "remove" || cmd == "clear" || cmd == "side") {
        console02_result("spawn " + cmd +
                         " unavailable in this priority-1/2 lane; existing clear removes console-created objects");
        return true;
    }
    const size_t from = cmd == "arm" ? 2 : 1;
    int count = spawnpick.count;
    if (a.size() <= from || a.size() > from + 3) {
        console02_result("spawn [arm] <number|name|unique-prefix> [1..7] [hostile]; spawn list [text]; spawn here");
        return true;
    }
    size_t side = from + 1;
    if (a.size() > from + 1 && kja_devcon::integer(a[from + 1], 1, 7, count)) side = from + 2;
    if (a.size() > side + 1) {
        console02_result("spawn expects one count and one side");
        return true;
    }
    const auto team = a.size() > side ? kja_devcon::lower(a[side]) : "enemy";
    const bool ally = team == "ally" || team == "player";
    if (!ally && team != "hostile" && team != "enemy") {
        console02_result("Choose enemy or ally.");
        return true;
    }
    if (ally && !spawnui02_teams) {
        console02_result("Allied spawning is disabled in settings.");
        return true;
    }
    const auto choice = SP::resolve(rows, a[from]);
    if (choice.row < 0) {
        std::string message = "spawn: no unique available row";
        if (!choice.suggest.empty()) {
            message += "; closest names:";
            for (const auto& n : choice.suggest) message += ' ' + n;
        }
        console02_result(message);
        return true;
    }
    spawnui02_player = ally;
    console02_spawn_count = count;
    spawnpick_arm(size_t(choice.row - 1));
    if (spawnpick.armed != choice.row - 1) return true;
    if (cmd != "arm") spawnpick_place();
    return true;
}
bool spawnpick_scan(unsigned scan) {
    if (!spawnpick_enabled || !console02_active() || spawnpick.armed < 0 || !spawnpick.admitted || devcon_capture() ||
        kja_qs01_native::console_open())
        return false;
    for (unsigned key : spawnpick.key)
        if (key && MapVirtualKeyW(key, MAPVK_VK_TO_VSC) == scan) return true;
    return false;
}
void spawnpick_tick() {
    spawnpick_configure();
    if (!spawnpick_enabled) return;
    devcon_native::Position p{};
    const bool gate = spawnpick_gate(p);
    const auto scene = kja_script::read();
    if (scene.loading || scene.no_world || scene.fault ||
        (gate && spawnpick.scope.valid &&
         (!console01_same(spawnpick.scope, p) || console01_native::identity(p.actor) != spawnpick.actor_identity))) {
        spawnpick.armed = -1;
        spawnpick.aim_ok = false;
    }
    if (gate && spawnpick.armed >= 0 && !spawnpick_available(size_t(spawnpick.armed), p)) {
        spawnpick.armed = -1;
        spawnpick.aim_ok = false;
    }
    const bool ready = gate && spawnpick.armed >= 0 && foreground() && !devcon_capture() &&
                       !kja_qs01_native::console_open() && !host.paused;
    spawnpick.admitted = ready;
    if (!ready) spawnpick.aim_ok = false;
    spawnnear_retry_tick();
    if (ready && spawnnear_use()) {
        spawnpick.aim_ok = false;
        spawnpick.cam = "near player";
        if (spawnpick.reason == "ground ready" || spawnpick.reason == "not aimed")
            spawnpick.reason = "place near player";
    } else if (ready && GetTickCount64() - spawnpick.aim_at >= 100)
        spawnpick_aim(p);
    for (int i = 0; i < 5; ++i) {
        const bool down = spawnpick.key[i] && (GetAsyncKeyState(int(spawnpick.key[i])) & 0x8000) != 0;
        const bool edge = down && !spawnpick.held[i];
        spawnpick.held[i] = down;
        if (!ready || !edge ||
            ((GetAsyncKeyState(VK_MENU) | GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_SHIFT)) & 0x8000))
            continue;
        std::string why;
        if (!console02_binding_free(spawnpick.key[i], why)) continue;
        if (i == 0)
            spawnpick_place();
        else if (i < 3)
            spawnpick_execute(i == 1 ? "spawn prev" : "spawn next");
        else
            spawnpick_count(spawnpick.count + (i == 3 ? -1 : 1));
    }
}
