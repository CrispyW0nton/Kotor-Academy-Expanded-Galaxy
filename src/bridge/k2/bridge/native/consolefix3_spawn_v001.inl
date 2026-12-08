#include "testmap01_rows_v001.h"
#include "testmap02_arena_v001.h"
// Included after the published spawn implementation. The public wrapper selects it only with consolefix3=1.
struct Consolefix3Spawn {
    uint32_t id = 0, area = 0, actor = 0;
    uintptr_t identity = 0, actor_identity = 0;
    std::string resref, label, module;
    bool stunLoadAttempted = false;
    uint32_t stunLoadRejected = 0;
    bool player_team = false;
    bool neutral = false, large = false, placed = false, bound = false, defense = true, reported = false,
         test_scope = false, classic = false;
    unsigned grant_polls = 0;
    int appearance = -1, faction = -1, cut = 0;
    uint64_t poll_at = 0;
    std::string pending;
};
std::array<Consolefix3Spawn, 24> consolefix3_spawns{};
bool console363_reserved(uint32_t id, uint32_t area, bool& tracked) {
    const auto identity = console01_native::identity(id);
    tracked = identity && std::any_of(consolefix3_spawns.begin(), consolefix3_spawns.end(), [&](const auto& s) {
                  return s.id == id && s.area == area && s.identity == identity;
              });
    return tracked || kja_companion_native::member(id) || kja_enemy::runtime.owner.find_owning(id) >= 0;
}
bool console363_attack(const kja_testkit_native::Vm&, uint32_t, uint32_t);
bool console363_mark_ready(const kja_testkit_native::Vm&, std::string&);
bool console363_mark(const kja_testkit_native::Vm&, const devcon_native::Position&, uint32_t, uintptr_t, std::string&);
std::string consolefix3_route(uint32_t id, const devcon_native::Position& p, bool& live) {
    live = false;
    const auto c = console01_native::identity(id);
    if (!c) return "not_covered:identity_pending";
    auto& rt = kja_enemy::runtime;
    const int slot = rt.owner.find_owning(id);
    if (slot >= 0 && rt.owner.slot[slot].state == KJA_NPC_OWNED && rt.slot[slot].active_echo) {
        const auto& g = rt.slot[slot].grant;
        live = true;
        if (kja_e09::native_round(g)) return "native_round:ENEMYAI09";
        if (kja_e09::flyer(g)) return "flyer:ENEMYAI09";
        if (kja_cr02_bridge::slot_of(id) >= 0) return "measured_row:CREATURE02";
        const auto& brain = kja_eai05_k2::rt.slot[slot];
        if (brain.active) {
            if (brain.pick.brain == kja_eai05::B_STANDOFF || brain.pick.brain == kja_eai05::B_NONCOMBATANT) {
                live = false;
                return "not_covered:ENEMYAI08_hold";
            }
            if (brain.pick.fallback) return "archetype_default:ENEMYAI08";
            return "measured_row:ENEMYAI05";
        }
        return "archetype_default:ENEMY01_profile";
    }
    char model[33]{}, tag[32]{};
    kja_dm01_k2::model_of(c, model);
    _strlwr_s(model);
    kja_companion_native::tag(id, tag);
    const unsigned app = unsigned(kja_dm01_k2::appearance_row(c));
    const auto& cfg = kja_e09_k2::cfg;
    if (kja_e09::match(cfg, p.module, app, model, tag)) return "native_round:ENEMYAI09_table_grant_pending";
    if (kja_consolefix3_bind::match(cfg.rows, id, p.area, c, false, app, model, tag))
        return "native_round:ENEMYAI09_test_scope_grant_pending";
    if (kja_e09::flyer_match(cfg, p.module, app, model, tag)) return "flyer:ENEMYAI09_table_grant_pending";
    if (kja_consolefix3_bind::match(cfg.flyer_rows, id, p.area, c, true, app, model, tag))
        return "flyer:ENEMYAI09_test_scope_grant_pending";
    if (kja_consolefix3::identity_match(cfg.rows, app, model, tag) ||
        kja_consolefix3::identity_match(cfg.flyer_rows, app, model, tag))
        return "not_covered:ENEMYAI09_module_or_switch_gate";
    // Ask the existing selector and ENEMYAI08 defaults using actual live equipment/appearance facts.
    kja_loadout load{};
    kja_enemy_native::Facts f{};
    char label[128]{};
    uint32_t classes[8]{};
    if (!kja_enemy_native::facts(id, f, false) || !kja_enemy_native::loadout(id, load) ||
        !kja_droid_native::appearance_label(c, label))
        return "not_covered:facts_pending";
    if (kja_klork2::native_identity(app, label, model, tag)) {
        live = true;
        return "stock_K2:KLORK2";
    }
    bool arenaNative = false;
    if (kja_spawnall::enabled)
        for (const auto& s : consolefix3_spawns)
            if (s.id == id && s.identity == c && s.area == p.area && kja_spawnall::arena_template(s.resref.c_str())) {
                arenaNative = true;
                break;
            }
    if (arenaNative && f.combat_state != 0 && f.head != 0) {
        live = true;
        return "stock_K2:SPAWNALL01_combat_queue";
    }
    const int nc = kja_enemy_native::classes(id, classes, 8);
    int profile = kja_eai06::select_profile(rt.cfg, kja_eai05_k2::rt.cfg, app, load.right.weapon_class,
                                            load.left.weapon_class, tag, classes, nc, label);
    if (kja_eai05_k2::rt.enabled) {
        const auto d = kja_eai05_k2::rt.decide(id, label, tag, load, rt.combat_context, rt.cfg, profile, f.feet.x,
                                               f.feet.y, f.feet.z, 0, true);
        if (d.kind == kja_eai05_cfg::D_KEEP_K2)
            return arenaNative ? "stock_K2:SPAWNALL01_combat_pending" : "not_covered:keep_K2";
        if (d.kind == kja_eai05_cfg::D_BRAIN &&
            (d.pick.brain == kja_eai05::B_STANDOFF || d.pick.brain == kja_eai05::B_NONCOMBATANT))
            return "not_covered:ENEMYAI08_hold";
        if (d.kind == kja_eai05_cfg::D_BRAIN || d.kind == kja_eai05_cfg::D_RANGED)
            return d.pick.fallback ? "archetype_default:ENEMYAI08_grant_pending"
                                   : "measured_row:ENEMYAI05_grant_pending";
    }
    if (profile < 0 && kja_spawnall::enabled)
        for (const auto& s : consolefix3_spawns)
            if (s.id == id && s.identity == c && s.area == p.area && kja_spawnall::arena_template(s.resref.c_str())) {
                live = f.combat_state != 0 && f.head != 0;
                return live ? "stock_K2:SPAWNALL01_combat_queue" : "stock_K2:SPAWNALL01_combat_pending";
            }
    return profile >= 0 ? "archetype_default:ENEMY01_grant_pending" : "not_covered:no_profile";
}
bool consolefix3_floor(const devcon_native::Position& p, uint32_t probe, kja_vec3 point, kja_vec3& out,
                       const char*& why) {
    kja_vert_native::Query q{game_thread, probe, p.area};
    if (spawnpick_batch.active) {
        kja_vert::Surface s{};
        if (!q.project({point.x, point.y, point.z + .35f}, .35f, s) || fabsf(s.point.z - point.z) > .35f ||
            !q.clear(s.point)) {
            why = "aimed_walkmesh_or_capsule";
            return false;
        }
        out = s.point;
        why = "clear";
        return true;
    }
    return kja_consolefix3::candidate_floor(
        p.point.z, point, [&](kja_vec3 a, kja_vert::Surface& s) { return q.project(a, .35f, s); },
        [&](kja_vec3 a) { return q.clear(a); }, out, why);
}
bool consolefix3_footprint(const devcon_native::Position& p, uint32_t probe, kja_vec3 at, float radius,
                           const char*& why) {
    kja_vec3 floor{};
    if (!consolefix3_floor(p, probe, at, floor, why) || fabsf(floor.z - at.z) > .35f) {
        why = "created_not_on_candidate_floor";
        return false;
    }
    for (int k = 0; k < 16; ++k) {
        const float a = float(k) * float(kja_pose::pi) * .125f;
        kja_vec3 rim{at.x + cosf(a) * radius, at.y + sinf(a) * radius, at.z}, g{};
        if (!consolefix3_floor(p, probe, rim, g, why)) return false;
        if (fabsf(g.z - at.z) > .35f) {
            why = "rim_height_delta_gt_0.35m";
            return false;
        }
    }
    return true;
}
void consolefix3_spawn(const kja_console01::Spawn& row, int count, const devcon_native::Position& p,
                       bool neutral = false, const kja_e09::Row* test = nullptr, bool flyer = false,
                       unsigned ordinal = 0, bool close53 = false) {
    auto& rt = kja_enemy::runtime;
    if (spawnui02 && spawnui02_ai && !spawnui02_ai_on && !devcon_native::resource("kjsu_hold01", 2010)) {
        console01_result("spawn refused: session AI is off but kjsu_hold01 is not registered; no body created");
        return;
    }
    const auto* preset = testmap01_row(row.utc);
    const bool hunter = preset && !strcmp(preset->category, "Bounty Hunters") && testmap02::foundry(p.module);
    const bool classic = !spawnfix140_action_requested();
    if (const char* why = spawnfix140_admission(p, classic, test != nullptr)) {
        log("NATIVECOMBAT140 refused module=%s resref=%s mode=%s reason=%s requested=%d active=%d owner=%u", p.module,
            row.utc, classic ? "classic" : "jka", why, int(control.requested), int(control.active),
            unsigned(output.player_owner));
        console01_result("spawn refused: " + std::string(why));
        return;
    }
    const auto* arena = testmap02::by_tag(row.utc);
    const bool bendak = arena && arena->role == testmap02::Role::bendak;
    if (bendak && (!testmap02::foundry(p.module) || neutral)) {
        const char* reason = neutral ? "neutral_team" : "foundry_module";
        log("BENDPLACE147 refused alias=%s module=%s reason=%s created=0", row.utc, p.module, reason);
        console01_result("Foundry Bendak requires the Foundry and an explicit team");
        return;
    }
    if (row.foundry && !spawnui02_arena(row.utc) && _stricmp(p.module, "plcaa") && _stricmp(p.module, "kja_foundry")) {
        console01_result("spawn refused: creature aliases require the Foundry");
        return;
    }
    if (row.foundry && !row.npc[0] && !kja_cr02_bridge::enabled && strcmp(row.name, "nydak") &&
        strncmp(row.name, "klor", 4) && !kja_spawnall::arena_template(row.utc)) {
        console01_result("spawn refused: CREATURE02 is disabled");
        return;
    }
    if (!devcon_native::resource(row.utc, 2027)) {
        console01_result(
            "spawn refused: creature template missing in current native resource scope resref=" + std::string(row.utc) +
            " module=" + p.module + " action=use_template_module_on_test_save route_binding_does_not_load_resources=1");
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
    if (free < unsigned(count)) {
        console01_result("spawn refused: tracked creation ledger full; clear current spawns first");
        return;
    }
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok || !consolefix3_native::qualified()) {
        console01_result("spawn refused: qualified idle native VM required");
        return;
    }
    std::string marker_reason;
    if (!console363_mark_ready(vm, marker_reason)) {
        console01_result("Cannot mark this spawn. " + marker_reason);
        return;
    }
    unsigned sharedCount = 0, total = 0, big = 0;
    uint32_t id = 0;
    bool ended = false;
    for (unsigned n = 0; n < 4096; ++n) {
        if (!devcon_native::enumerate(vm, p.area, n == 0, id)) {
            console01_result("spawn refused: area enumeration failed");
            return;
        }
        if (id == kja_testkit_native::invalid_object) {
            ended = true;
            break;
        }
        if (id == p.actor || !console01_native::alive(id, p.area)) continue;
        bool tracked = false;
        if (console363_reserved(id, p.area, tracked)) ++sharedCount;
        if (tracked) ++total;
        char tag[32]{};
        kja_companion_native::tag(id, tag);
        bool large =
            !_stricmp(tag, "KJA_S2_OWNED") && kja_dm01_k2::appearance_row(console01_native::identity(id)) != 21664;
        for (const auto& s : consolefix3_spawns)
            if (s.id == id && s.identity == console01_native::identity(id) && s.large) large = true;
        big += large;
    }
    if (!ended || !kja_console01::capacity(sharedCount, total, big, unsigned(count), row.big) ||
        sharedCount + count > rt.s.max_owned) {
        console01_result("spawn refused: shared ownership/area/large-creature cap (7 / 24 / 2) would be exceeded");
        return;
    }
    kja_ja_block j{};
    const float yaw = console01_peer(j) ? j.view_yaw_k2 : atan2f(p.facing.y, p.facing.x);
    kja_vec3 places[7]{};
    kja_consolefix2::SearchStats search{};
    if (close53) {
        const kja_vec3 wanted{p.point.x + 1.50f * cosf(yaw), p.point.y + 1.50f * sinf(yaw), p.point.z};
        const char* why = "close53_scope";
        float radius = 0.f, height = 0.f;
        consolefix2_native::probe_dimensions(p.actor, radius, height);
        if (classic || (spawnui02 && spawnui02_teams && spawnui02_player) || spawnpick_batch.active ||
            !std::isfinite(radius) || radius <= 0.f || row.radius + radius > 1.50f ||
            !consolefix3_floor(p, p.actor, wanted, places[0], why) || fabsf(places[0].z - p.point.z) > .10f ||
            !consolefix3_footprint(p, p.actor, places[0], row.radius, why)) {
            console01_result(
                "DROIDCLOSE53 test refused: 1.50 m needs a flat clear floor, room for both bodies, and JKA mode");
            return;
        }
    } else if (spawnpick_batch.active) {
        if (count != spawnpick_batch.count) {
            console01_result("The group size changed. Select the creature again.");
            return;
        }
        for (int n = 0; n < count; ++n) places[n] = spawnpick_batch.points[n];
    } else
        for (int n = 0; n < count; ++n) {
            auto ground = [&](kja_vec3 a, kja_vec3& out, const char*& why) {
                return consolefix3_floor(p, p.actor, a, out, why);
            };
            if (!kja_consolefix2::find_place(p.point, yaw, row.radius, places, n, ground, places[n], search)) {
                char text[640];
                snprintf(
                    text, sizeof text,
                    "spawn refused: no clear footprint; searched=front_rings max=25m candidates=%u origin=(%.2f,%.2f,%.2f) yaw=%.3f radius=%.2fm floor_band=+/-6m candidate_floor=walkmesh LOS_required=0 path_required=0 last_ring=%d angle=%d rim=%d point=(%.2f,%.2f,%.2f) failed=%s",
                    search.candidates, p.point.x, p.point.y, p.point.z, yaw, row.radius, search.ring, search.angle,
                    search.rim, search.point.x, search.point.y, search.point.z, search.probe);
                console01_result(text);
                return;
            }
            log("CONSOLEFIX3 spawn_place resref=%s index=%d candidates=%u radius=%.2f player_z=%.3f floor_z=%.3f delta=%.3f ring=%d angle=%d candidate_floor=walkmesh",
                row.utc, n, search.candidates, row.radius, p.point.z, places[n].z, places[n].z - p.point.z, search.ring,
                search.angle);
        }
    int cut = 0;
    if (row.foundry && strncmp(row.name, "klor", 4) && strcmp(row.name, "nydak") &&
        !kja_spawnall::arena_template(row.utc))
        cut = (!strcmp(row.name, "rancor") || !strcmp(row.name, "oberon"))    ? 22
              : (!strcmp(row.name, "drexl") || !strcmp(row.name, "drxalpha")) ? 6
                                                                              : 12;
    log("NATIVECOMBAT140 admitted module=%s resref=%s mode=%s placement=%s team=%s count=%d", p.module, row.utc,
        classic ? "classic" : "jka",
        !spawnpick_batch.active ? "front_rings"
        : spawnnear_use()       ? "vicinity"
                                : "crosshair",
        neutral                                            ? "unchanged"
        : spawnui02 && spawnui02_teams && spawnui02_player ? "player"
                                                           : "enemy",
        count);
    for (int n = 0; n < count; ++n) {
        const uintptr_t creator_identity = bendak ? console01_native::identity(p.actor) : 0;
        const uint32_t placement_epoch = handoff.epoch;
        if (bendak && !creator_identity) {
            log("BENDPLACE147 refused alias=%s module=%s reason=creator_identity created=0", row.utc, p.module);
            console01_result("Foundry Bendak creator identity unavailable");
            break;
        }
        uint32_t created = kja_testkit_native::invalid_object;
        const bool call = console01_native::spawn(
            vm, row.utc, places[n],
            spawnpick_batch.active ? spawnpick_batch.yaw[n] : atan2f(p.point.y - places[n].y, p.point.x - places[n].x),
            created);
        if (!created || created == kja_testkit_native::invalid_object) {
            console01_result("spawn resref=" + std::string(row.utc) + " created=0 pending=native_CreateObject_failed");
            break;
        }
        auto* entry = &consolefix3_spawns[0];
        for (auto& s : consolefix3_spawns)
            if (!s.id) {
                entry = &s;
                break;
            }
        auto& s = *entry;
        s = {};
        s.id = created;
        s.area = p.area;
        s.actor = p.actor;
        s.identity = console01_native::identity(created);
        s.actor_identity = console01_native::identity(p.actor);
        s.resref = row.utc;
        s.label = test ? kja_consolefix3::label(*test) : row.name;
        s.module = p.module;
        s.neutral = neutral;
        s.large = row.big;
        s.classic = classic;
        s.cut = cut;
        // Preserve every native-returned ID, including delayed identity readback. Never create a replacement automatically.
        if (!s.identity) {
            s.pending = "created_identity_readback";
            console01_result("spawn resref=" + s.resref + " id=" + std::to_string(created) +
                             " created=1 pending=" + s.pending);
            if (spawnpick_batch.active && spawnnear_use()) {
                const bool cleanup = console01_native::erase_created(vm, created);
                spawnnear_failed(p, created, n, cleanup);
            }
            break;
        }
        console02_track_spawn(created, p.area, s.identity);
        kja_vec3 actual{}, face{};
        float radius = 0, height = 0;
        const char* why = "none";
        const bool located = devcon_native::object_position(created, p.area, actual, face);
        consolefix2_native::probe_dimensions(created, radius, height);
        const bool dimensions =
            std::isfinite(radius) && radius > 0 && radius <= 10 && std::isfinite(height) && height > 0 && height <= 30;
        const bool position_matches = located && hypotf(actual.x - places[n].x, actual.y - places[n].y) <= .5f &&
                                      fabsf(actual.z - places[n].z) <= .6f;
        if (bendak)
            why = !located            ? "native_area_position"
                  : !dimensions       ? "native_dimensions"
                  : !position_matches ? "native_position_displacement"
                                      : "none";
        const float actualRange = located ? std::hypot(actual.x - p.point.x, actual.y - p.point.y) : 0.f;
        const bool exactClose = !close53 || (fabsf(actualRange - 1.50f) <= .05f && fabsf(actual.z - p.point.z) <= .10f);
        s.placed =
            located && dimensions && exactClose && position_matches &&
            spawnnear_confirm(p, created, n, actual, std::max(row.radius, radius), why) &&
            (spawnnear_relaxed355 || (spawnpick_confirm(n, actual, std::max(row.radius, radius), why) &&
                                      consolefix3_footprint(p, created, actual, std::max(row.radius, radius), why)));
        if (close53 && s.placed)
            log("DROIDCLOSE53 test_place id=%08x dist=%dcm", created, int(actualRange * 100.f + .5f));
        if (!s.placed) {
            const bool requested = console01_native::erase_created(vm, created);
            s.pending = "invalid_native_placement_cleanup";
            if (bendak)
                log("BENDPLACE147 refused alias=%s id=%08x module=%s area=%08x mode=%s placement=%s "
                    "reason=%s requested=(%.2f %.2f %.2f) actual=(%.2f %.2f %.2f) located=%d dimensions=%d cleanup_requested=%d",
                    row.utc, created, p.module, p.area, classic ? "classic" : "jka",
                    !spawnpick_batch.active ? "front_rings"
                    : spawnnear_use()       ? "vicinity"
                                            : "crosshair",
                    why, places[n].x, places[n].y, places[n].z, actual.x, actual.y, actual.z, int(located),
                    int(dimensions), int(requested));
            char text[512];
            snprintf(
                text, sizeof text,
                "spawn resref=%s id=%08x created=1 placement=invalid reason=%s located=%d dimensions=%d actual_radius=%.2f cleanup_requested=%d pending=invalid_native_placement_cleanup",
                row.utc, created, why, int(located), int(dimensions), radius, int(requested));
            console01_result(text);
            spawnnear_failed(p, created, n, requested);
            break;
        }
        if (hunter) {
            kja_loadout load{};
            const bool main_ok = kja_enemy_native::loadout(created, load) && load.right.weapon_class != KJA_W_NONE;
            const bool dual_ok = !arena || !testmap02::flyer(arena->role) ||
                                 (load.right.base_item == 13 && load.left.base_item == 13 &&
                                  load.right.weapon_class == KJA_W_PISTOL && load.left.weapon_class == KJA_W_PISTOL);
            log("BENDAKFIX01 hands id=%08x alias=%s right=%u left=%u armed=%d classic=%d", created, row.utc,
                unsigned(load.right.base_item), unsigned(load.left.base_item), int(main_ok && dual_ok), int(classic));
            if (!main_ok || !dual_ok) {
                const bool requested = console01_native::erase_created(vm, created);
                s.pending = "foundry_weapon_readback_cleanup";
                console01_result("Foundry opponent failed native weapon readback");
                if (spawnpick_batch.active && spawnnear_use()) spawnnear_failed(p, created, n, requested);
                break;
            }
        }
        if (spawnpick_batch.active && !bendak) spawnpick_created(row.name, n, created, actual);
        s.player_team = spawnui02 && spawnui02_teams && spawnui02_player;
        auto same_bendak_scene = [&] {
            devcon_native::Position now{};
            return handoff.epoch == placement_epoch && foreground() && devcon_native::idle() &&
                   devcon_native::position(now) && console01_same(p, now) &&
                   console01_native::identity(p.actor) == creator_identity &&
                   console01_native::identity(created) == s.identity;
        };
        const bool hostile = (!bendak || (call && same_bendak_scene())) &&
                             (neutral ? consolefix3_native::read_int(vm, 713, created, s.faction)
                                      : spawnui02_ally(vm, created, p.actor, s.faction));
        const bool marked = call && hostile && s.placed && console363_mark(vm, p, created, s.identity, marker_reason);
        const bool attack = marked && (!classic || neutral || s.player_team || !spawnui02_ai_on ||
                                       console363_attack(vm, created, p.actor));
        if (!call || !hostile || !attack) {
            const bool removed =
                console01_native::identity(created) == s.identity && console01_native::erase_created(vm, created);
            s.pending = "team_or_creation_cleanup";
            if (!marker_reason.empty()) console01_result("Ownership marker failed. " + marker_reason);
            console01_result(std::string("Could not verify the new creature, faction or native attack order. ") +
                             (removed ? "Removal requested." : "Use spawn remove to clean up."));
            break;
        }

        if (arena) {
            char tag[32]{}, model[33]{};
            const bool same_scene = !bendak || same_bendak_scene();
            if (same_scene) {
                kja_companion_native::tag(created, tag);
                testmap02::prune(p.area, console01_native::identity);
            }
            const bool model_read = same_scene && kja_dm01_k2::model_of(s.identity, model);
            const int appearance = model_read ? kja_dm01_k2::appearance_row(s.identity) : -1;
            const bool qualified = call && hostile && !neutral && testmap02::foundry(p.module) &&
                                   !_stricmp(tag, arena->tag) && model_read && !_stricmp(model, arena->model) &&
                                   unsigned(appearance) == arena->appearance;
            const char* refusal =
                bendak      ? testmap02::bendak_dev_refusal(*arena, {call, s.placed, same_scene, hostile, neutral, tag,
                                                                model_read ? model : nullptr, appearance})
                : qualified ? nullptr
                            : "native_identity_or_team";
            if (!refusal && !testmap02::record(created, p.area, s.identity, *arena, s.player_team))
                refusal = "native_spawn_ledger";
            if (refusal) {
                const bool requested = (!bendak || same_scene) && console01_native::erase_created(vm, created);
                s.pending =
                    "foundry_" + std::string(refusal) + (requested ? "_cleanup_requested" : "_cleanup_unavailable");
                log("TESTMAP02 spawn refused id=%08x alias=%s identity_ok=%d cleanup_requested=%d reason=%s", created,
                    arena->tag, int(qualified), int(requested), refusal);
                if (bendak) {
                    log("BENDPLACE147 refused alias=%s id=%08x module=%s area=%08x mode=%s placement=%s "
                        "reason=%s requested=(%.2f %.2f %.2f) actual=(%.2f %.2f %.2f) "
                        "placed=%d same_scene=%d faction=%d cleanup_requested=%d",
                        row.utc, created, p.module, p.area, classic ? "classic" : "jka",
                        !spawnpick_batch.active ? "front_rings"
                        : spawnnear_use()       ? "vicinity"
                                                : "crosshair",
                        refusal, places[n].x, places[n].y, places[n].z, actual.x, actual.y, actual.z, int(s.placed),
                        int(same_scene), s.faction, int(requested));
                    console01_result("Foundry Bendak refused: " + std::string(refusal));
                } else {
                    console01_result("Foundry opponent failed native identity or team readback");
                    if (spawnpick_batch.active && spawnnear_use()) spawnnear_failed(p, created, n, requested);
                }
                break;
            }
            if (bendak) {
                if (spawnpick_batch.active) spawnpick_created(row.name, n, created, actual);
                log("BENDPLACE147 retained alias=%s id=%08x module=%s area=%08x mode=%s placement=%s "
                    "requested=(%.2f %.2f %.2f) actual=(%.2f %.2f %.2f) tag=%s model=%s "
                    "appearance=%d faction=%d team=%s placed=1 same_scene=1",
                    row.utc, created, p.module, p.area, classic ? "classic" : "jka",
                    !spawnpick_batch.active ? "front_rings"
                    : spawnnear_use()       ? "vicinity"
                                            : "crosshair",
                    places[n].x, places[n].y, places[n].z, actual.x, actual.y, actual.z, tag, model, appearance,
                    s.faction, s.player_team ? "player" : "enemy");
            }
            log("TESTMAP02 spawn id=%08x area=%08x alias=%s model=%s team=%s", created, p.area, arena->tag, model,
                s.player_team ? "player" : "enemy");
        }
        if (call && hostile && !neutral && !s.player_team && testmap02::foundry(p.module) &&
            !_stricmp(row.utc, testmap02::campaign_hk_resref)) {
            char tag[32]{}, model[33]{};
            kja_companion_native::tag(created, tag);
            testmap02::prune(p.area, console01_native::identity);
            const bool registered = kja_dm01_k2::appearance_row(s.identity) == 538 &&
                                    kja_dm01_k2::model_of(s.identity, model) && !_stricmp(model, "p_hk47") &&
                                    testmap02::record_campaign_hk(created, p.area, s.identity, tag);
            log("HUNTERNATIVE146 hk_scope actor=%08x area=%08x utc=%s tag=%s model=%s registered=%d", created, p.area,
                row.utc, tag, model, int(registered));
        }
        spawnui02_spawned(created, p.area, s.identity, s.placed && hostile);
        if (s.placed && hostile && !neutral && !s.player_team)
            kja_sion13q_native::track_spawn(created, p.actor, p.module); // exact Sion body only
        int before = -1, after = -1;
        consolefix3_native::read_int(vm, 116, created, before);
        s.defense = consolefix3_native::defense_cut(vm, created, cut, p.actor);
        consolefix3_native::read_int(vm, 116, created, after);
        s.bound = !row.npc[0] || kja_console_spawn::bind(created, p.area, s.identity, row.npc);
        s.appearance = kja_dm01_k2::appearance_row(s.identity);
        if (kja_spawnall::enabled && kja_spawnall::arena_template(row.utc) && !test) {
            char arenaModel[33]{}, arenaTag[32]{};
            kja_dm01_k2::model_of(s.identity, arenaModel);
            _strlwr_s(arenaModel);
            kja_companion_native::tag(created, arenaTag);
            const auto& arenaCfg = kja_e09_k2::cfg;
            if (arenaCfg.enabled) {
                if (arenaCfg.native)
                    for (const auto& r : arenaCfg.rows)
                        if (r.appearance == unsigned(s.appearance) && r.model == arenaModel && r.tag == arenaTag) {
                            s.test_scope = kja_consolefix3_bind::bind(created, p.area, s.identity, r.index, false);
                            break;
                        }
                if (!s.test_scope && arenaCfg.flyers)
                    for (const auto& r : arenaCfg.flyer_rows)
                        if (r.appearance == unsigned(s.appearance) && r.model == arenaModel && r.tag == arenaTag) {
                            s.test_scope = kja_consolefix3_bind::bind(created, p.area, s.identity, r.index, true);
                            break;
                        }
            }
        }
        if (test) {
            char model[33]{}, tag[32]{};
            kja_dm01_k2::model_of(s.identity, model);
            _strlwr_s(model);
            kja_companion_native::tag(created, tag);
            if (s.appearance == int(test->appearance) && test->model == model && test->tag == tag)
                s.test_scope = kja_consolefix3_bind::bind(created, p.area, s.identity, test->index, flyer);
        }
        bool live = classic && call && hostile;
        const auto route =
            classic ? std::string("stock_K2:NATIVECOMBAT140_classic") : consolefix3_route(created, p, live);
        s.pending = !call                        ? "native_create_transaction_readback"
                    : !s.bound                   ? "archetype_binding"
                    : test && !s.test_scope      ? "requested_route_identity_mismatch"
                    : !hostile                   ? "faction_or_hostility_readback"
                    : (neutral || s.player_team) ? "none"
                    : live                       ? "none"
                                                 : "ENEMY01_CREATURE02_live_grant";
        char text[1200];
        snprintf(
            text, sizeof text,
            "spawn %s%s resref=%s id=%08x appearance=%d faction=%d hostile=%d created=1 batch_index=%d retained=1 defense_cut=%d defense=%s AC_before=%d AC_after=%d AI_route=%s test_scope=%s label=%s %s",
            test ? (flyer ? "route flyer " : "route native ") : "",
            test ? (std::to_string(ordinal) + "/" +
                    std::to_string(flyer ? kja_e09_k2::cfg.flyer_rows.size() : kja_e09_k2::cfg.rows.size()))
                       .c_str()
                 : row.name,
            row.utc, created, s.appearance, s.faction,
            int(kja_enemy_native::is_enemy(created, p.actor) || kja_enemy_native::is_enemy(p.actor, created)), n + 1,
            cut, s.defense ? (cut ? "applied" : "not_requested") : "skipped_native_effect_failed_body_retained", before,
            after, route.c_str(), s.test_scope ? "console_only" : "none", s.label.c_str(),
            s.pending == "none" ? "ready=1" : ("pending=" + s.pending).c_str());
        console01_result(text);
        s.reported = s.pending == "none";
        if (!hostile || !s.bound || !call) break;
    }
}
#include "console_klork2_pack_v001.inl"
void console01_spawn(const kja_console01::Spawn& row, int count, const devcon_native::Position& p) {
    if ((kja_spawnall::arena_template(row.utc) || !strncmp(row.name, "klor", 4)) && !kja_spawnall::enabled) {
        console01_result("SPAWNALL01 refused: spawnall01=0");
        return;
    }
    if (consolefix3_enabled && !spawnpick_batch.active) {
        const std::string name = row.name, utc = row.utc, npc = row.npc;
        const float radius = row.radius;
        const bool big = row.big, foundry = row.foundry;
        const bool player = spawnui02_player;
        if (spawnfix140_defer(p, [=] {
                devcon_native::Position now{};
                if (!devcon_native::position(now)) return;
                if (player != spawnui02_player) {
                    console01_result("spawn cancelled: team changed");
                    return;
                }
                console01_spawn({name.c_str(), utc.c_str(), npc.c_str(), radius, big, foundry}, count, now);
            }))
            return;
    }
    if (!strcmp(row.name, "klorpack")) {
        console_klork2_pack(count, p);
        return;
    }
    if (!consolefix3_enabled) {
        console01_spawn_published(row, count, p);
        return;
    }
    consolefix3_spawn(row, count, p);
}
