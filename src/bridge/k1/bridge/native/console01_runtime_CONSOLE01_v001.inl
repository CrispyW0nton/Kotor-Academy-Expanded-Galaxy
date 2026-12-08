// One result record for each of the eight requested commands.
#include "console01_policy_CONSOLE01_v001.h"
#include "../base/protocol/k1newgame_policy_v002.h"
#include "console01_wire_CONSOLE01_v001.h"
#include "console01_native_CONSOLE01_v001.inl"
#include "consolefix3_policy_v001.h"
#include "consolefix3_native_v001.inl"
#include "consolefix3_template_v001.inl"
bool consolefix3_enabled = true;
namespace CW = kja_console_wire;
bool console01_ready = false, console01_enabled = false, console01_restricted = false;
CW::Channel console01_channel;
CW::Request console01_request{};
CW::Response console01_response{};
devcon_native::Position console01_scope, console01_god_scope;
uintptr_t console01_identity = 0, console01_god_identity = 0;
bool console01_god = false, console01_noclip_latched = false;
int console01_old_plot = 0;
bool console01_persistent_god = true; // Desired state is independent of a console/JA scope
uint64_t console01_session = 0, console01_pending_until = 0;
uint32_t console01_epoch = 0, console01_serial = 0;
std::string console01_pending;
bool console01_same(const devcon_native::Position& a, const devcon_native::Position& b) {
    return a.valid && b.valid && a.actor == b.actor && a.area == b.area && !strcmp(a.module, b.module);
}
void console01_result(const std::string& s) {
    // One logical record, also one bridge-log line; visual wrapping is DEVCON's existing 110-character display rule.
    std::string clean = s;
    for (char& c : clean)
        if (static_cast<unsigned char>(c) < 32) c = ' ';
    devcon_print("CONSOLE01 " + clean);
}
void console01_noclip_stopped(const char* why) {
    console01_noclip_latched = false;
    console01_response.noclip = 0;
    const std::string notice = std::string("Noclip stopped: ") + why;
    console01_result(notice);
    auto& banner = kja_doorbash::banner;
    strncpy_s(banner.text, notice.c_str(), _TRUNCATE);
    banner.until = GetTickCount64() + 4500;
}
void console01_configure() {
    if (console01_ready) return;
    console01_ready = true;
    wchar_t ini[MAX_PATH]{}, flag[MAX_PATH]{};
    path(ini, L"kja_bridge.ini");
    path(flag, L"ENABLE_CONSOLE01.flag");
    const bool opt = GetPrivateProfileIntW(L"kja", L"console01", 0, ini) != 0;
    console01_restricted = opt;
    kja_spawnall::enabled = GetPrivateProfileIntW(L"kja", L"spawnall01", 1, ini) != 0;
    log("SPAWNALL01 config v001 enabled=%d default=1 rows=%u source=v060 arena=plcaa,kja_foundry native_fallback=standard_K2",
        int(kja_spawnall::enabled), unsigned(std::size(kja_spawnall::rows)));
    consolefix3_enabled = GetPrivateProfileIntW(L"kja", L"consolefix3", 1, ini) != 0;
    kja_consolefix3_bind::enabled = consolefix3_enabled;
    log("CONSOLEFIX3 config source_v001 enabled=%d default=1 floor_delta_m=6 raw=1 route=ENEMYAI09 cleanup=placement_only save_ops=0",
        int(consolefix3_enabled));
    console01_persistent_god = GetPrivateProfileIntW(L"kja", L"console_god_persistent", 1, ini) != 0;
    log("TESTFIX12L console_god_persistent=%d default=1", int(console01_persistent_god));
    console01_enabled = opt && GetFileAttributesW(flag) != INVALID_FILE_ATTRIBUTES && console01_native::qualified();
    console01_session = CW::now() ^ (uint64_t(GetCurrentProcessId()) << 32);
    if (!console01_session) console01_session = 1;
    log("CONSOLE01 config v001 enabled=%d ini=%d flag=%d ABI=1 result=single-record save_ops=0 module_ops=0",
        int(console01_enabled), int(opt), int(GetFileAttributesW(flag) != INVALID_FILE_ATTRIBUTES));
}
bool console01_noclip_active() {
    return console01_enabled && console01_channel.data && console01_noclip_latched && console01_response.noclip &&
           CW::fresh(console01_response.qpc) && console01_response.session == console01_session &&
           console01_response.actor == console01_scope.actor && console01_response.area == console01_scope.area &&
           console01_response.epoch == console01_epoch && console01_request.enabled && console01_request.requested &&
           []() {
               devcon_native::Position now{};
               return devcon_native::idle() && devcon_native::position(now) && console01_same(now, console01_scope) &&
                      console01_native::identity(now.actor) == console01_identity;
           }();
}
#include "console_god_TESTFIX12L_v001.inl"
bool console01_peer(kja_ja_block& j) {
    return shared && kja::header(*shared) && kja::read(shared->ja, j) && CW::fresh(j.qpc) &&
           (j.flags & KJA_JA_RUNNING) &&
           (module_rt.engaged_ok(j.map_name) ||
            (module_rt.kind == kja_modrt::Kind::legacy && peer05_state == kja_peer05::State::healthy));
}
void console01_tick() {
    console01_configure();
    if (!console01_enabled) return;
    wchar_t flag[MAX_PATH]{};
    path(flag, L"ENABLE_CONSOLE01.flag");
    const bool armed = GetFileAttributesW(flag) != INVALID_FILE_ATTRIBUTES;
    const auto scene = kja_script::read();
    const bool world_safe = !scene.fault && !scene.loading && !scene.no_world;
    devcon_native::Position p{};
    const bool positioned = world_safe && devcon_native::position(p);
    const auto identity = positioned ? console01_native::identity(p.actor) : 0;
    const bool world = positioned && devcon_native::idle();
    const bool same = positioned && console01_same(console01_scope, p) && identity && console01_identity == identity;
    const bool scope_missing_during_ui =
        !positioned && (scene.gui || scene.pause || scene.party || scene.server_dialogue || scene.client_dialogue ||
                        scene.approach || scene.cutscene || scene.stunt || scene.movie);
    const bool actor_alive = world_safe && console01_noclip_latched && console01_scope.valid &&
                             console01_native::alive(console01_scope.actor, console01_scope.area);
    const bool keep = kja_k1newgame::keep_noclip(armed, console01_noclip_latched, world_safe && actor_alive,
                                                 same || scope_missing_during_ui);
    const bool command_ready = armed && world && control.requested && control.combat_mode == KJA_COMBAT_ACTION;
    if (console01_noclip_latched && !keep) {
        console01_noclip_stopped(!armed         ? "console feature was disabled"
                                 : !world_safe  ? "the world is loading, unavailable or faulted"
                                 : !actor_alive ? "the controlled actor is unavailable"
                                                : "the actor, area or module changed");
    }
    // A paused console may remain open indefinitely after spawn. Keep its JA name until the matching entity is granted,
    // released, destroyed or leaves the current area; never expire it on a different clock or a wall-time delay.
    if (scene.loading || scene.no_world) {
        // These records lease native incarnations from the outgoing save.
        for (auto& b : kja_console_spawn::bindings) b = {};
        if (!console01_persistent_god && !scene.fault && !scene.loading) {
            console01_god = false;
            console01_god_identity = 0;
            console01_god_scope = {};
        }
    } else if (positioned) {
        for (auto& b : kja_console_spawn::bindings)
            if (b.id && (b.area != p.area || console01_native::identity(b.id) != b.identity ||
                         !console01_native::alive(b.id, b.area)))
                b = {};
    }
    if ((!world || !console01_same(console01_scope, p) || console01_identity != identity) && !keep) {
        if (kja_enemy::testfix12l_diagnostics && console01_scope.valid) {
            const auto s = kja_script::read();
            log("TESTFIX12L console_scope actor=%08x next=%08x world=%d god_wanted=%d lease=%d mode=%u panels=%u modal=%d loading=%d no_world=%d fault=%d",
                console01_scope.actor, p.actor, int(world), int(console01_god_wanted), int(console01_god), s.mode,
                s.panel_count, int(s.gui), int(s.loading), int(s.no_world), int(s.fault));
        }
        if (console01_god && !console01_persistent_god) console01_restore_god();
        if (console01_scope.valid) {
            ++console01_epoch;
            if (!console01_epoch) ++console01_epoch;
            console01_scope = {};
            console01_response = {};
            console01_request.serial = 0;
            console01_request.deadline = 0;
        }
        if (world) {
            console01_scope = p;
            console01_identity = identity;
            if (!console01_epoch) console01_epoch = 1;
        }
    }
    if (!armed && !console01_persistent_god) console01_restore_god();
    if (!console01_channel.open(true)) return;
    auto& r = console01_request;
    r.qpc = CW::now();
    r.session = console01_session;
    if (!command_ready && !console01_pending.empty()) {
        console01_result(console01_pending + " refused: scope/feature/JA ownership changed");
        console01_pending.clear();
        r.deadline = 0;
    }
    const auto& wire_scope = keep ? console01_scope : p;
    r.enabled = command_ready ? 1u : (keep ? kja_k1newgame::HeldNoclip : 0u);
    r.requested = command_ready || keep;
    r.actor = wire_scope.actor;
    r.area = wire_scope.area;
    r.epoch = console01_epoch;
    strncpy_s(r.module, wire_scope.module, _TRUNCATE);
    CW::write(console01_channel.data->k2, r);
    CW::Response reply{};
    if (r.enabled && CW::read(console01_channel.data->ja, reply) && CW::fresh(reply.qpc) &&
        reply.session == console01_session && reply.actor == wire_scope.actor && reply.area == wire_scope.area &&
        reply.epoch == console01_epoch) {
        console01_response = reply;
        const bool explicit_reply = !console01_pending.empty() && reply.serial == r.serial && r.op == CW::Noclip;
        if (console01_noclip_latched && !reply.noclip && !explicit_reply)
            console01_noclip_stopped("the JA movement lease was lost");
        else if (reply.noclip || explicit_reply)
            console01_noclip_latched = reply.noclip != 0;
    }
    if (console01_pending.empty()) return;
    if (console01_response.serial != r.serial) {
        if (CW::now() < console01_pending_until) return;
        console01_result(console01_pending + " timed out; outcome unknown, no automatic replay");
        console01_pending.clear();
        r.deadline = 0;
        return;
    }
    const auto replyNow = console01_response;
    std::string message = console01_pending;
    console01_pending.clear();
    r.deadline = 0;
    if (replyNow.code == CW::Target) {
        bool identity_ok = false;
        auto& rt = kja_enemy::runtime;
        for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i) {
            const auto& s = rt.owner.slot[i];
            if (s.object_id == replyNow.target && s.generation == replyNow.generation &&
                (s.state == KJA_NPC_OWNED || s.state == KJA_NPC_HOLD))
                identity_ok = true;
        }
        kja_testkit_native::Vm v{};
        int hp = 0;
        if (identity_ok && replyNow.target != p.actor && console01_native::alive(replyNow.target, p.area) &&
            kja_testkit_native::open(v) == kja_testkit_native::Open::ok &&
            console01_native::death(v, replyNow.target, p.actor)) {
            console01_native::alive(replyNow.target, p.area, &hp);
            char b[160];
            snprintf(b, sizeof b, "kill target=%08x generation=%u K2_hp=%d %s", replyNow.target, replyNow.generation,
                     hp, hp <= 0 ? "dead" : "native death resisted");
            console01_result(b);
        } else
            console01_result("kill refused: target identity changed, unowned target, or K2 VM unavailable");
    } else if (replyNow.code == CW::Ok) {
        if (r.op == CW::Noclip)
            console01_result(std::string("noclip ") + (replyNow.noclip
                                                           ? "ON (JA Pmove + K2 body follow; triggers suppressed)"
                                                           : "OFF (JA hull and K2 ground checked)"));
        else
            console01_result(message +
                             " applied to JA simulation levels; K2 known spells, costs and damage gates retained");
    } else if (replyNow.code == CW::UnsafeExit)
        console01_result("noclip remains ON: move to clear ground, then toggle again");
    else if (replyNow.code == CW::NoTarget)
        console01_result("kill refused: no K2 creature under the crosshair (first solid ray hit)");
    else
        console01_result(message + " refused by JA: stale request, unsafe state or unsupported arguments");
}
bool console01_send(CW::Op op, int a = 0, int b = 0) {
    if (!console01_pending.empty()) {
        console01_result("refused: previous JA console request is still pending");
        return false;
    }
    kja_ja_block j{};
    if (console01_request.enabled != 1 || !console01_request.requested || !console01_peer(j) || handoff.enabled) {
        console01_result("refused: JA Action mode with the production plain handoff is required");
        return false;
    }
    if (!console01_channel.data) {
        console01_result("refused: CONSOLE01 control mapping unavailable");
        return false;
    }
    auto& r = console01_request;
    if (!++console01_serial) ++console01_serial;
    r.serial = console01_serial;
    r.op = op;
    r.a = a;
    r.b = b;
    r.qpc = CW::now();
    r.deadline = r.qpc + CW::frequency() * 2;
    console01_pending_until = r.deadline;
    CW::write(console01_channel.data->k2, r);
    return true;
}
void console01_spawn_published(const kja_console01::Spawn& row, int count, const devcon_native::Position& p) {
    auto& rt = kja_enemy::runtime;
    if (!rt.live() || !rt.module_ok() || !control.requested) {
        console01_result("spawn refused: ENEMY01 ownership is not available in this module");
        return;
    }
    if (row.foundry && _stricmp(p.module, "plcaa") && _stricmp(p.module, "kja_foundry")) {
        console01_result("spawn refused: creature aliases require the Foundry");
        return;
    }
    if (row.foundry && row.npc[0] == 0 && !kja_cr02_bridge::enabled && strcmp(row.name, "nydak") &&
        strncmp(row.name, "klor", 4) && !kja_spawnall::arena_template(row.utc)) {
        console01_result("spawn refused: CREATURE02 is disabled");
        return;
    }
    if (!devcon_native::resource(row.utc, 2027)) {
        console01_result("spawn refused: visible K2 creature template is missing");
        return;
    }
    kja_testkit_native::Vm v{};
    if (kja_testkit_native::open(v) != kja_testkit_native::Open::ok) {
        console01_result("spawn refused: K2 VM is busy/unqualified");
        return;
    }
    unsigned sharedCount = 0, total = 0, big = 0;
    uint32_t id = 0;
    bool ended = false;
    for (unsigned i = 0; i < 4096; ++i) {
        if (!devcon_native::enumerate(v, p.area, i == 0, id)) {
            console01_result("spawn refused: area enumeration failed");
            return;
        }
        if (id == kja_testkit_native::invalid_object) {
            ended = true;
            break;
        }
        if (id == p.actor || !console01_native::alive(id, p.area)) continue;
        const bool ally = kja_companion_native::member(id);
        if (!ally) ++total;
        if (ally || kja_enemy_native::is_enemy(id, p.actor)) ++sharedCount;
        char tag[32]{};
        kja_companion_native::tag(id, tag);
        if (!_stricmp(tag, "KJA_S2_OWNED") && kja_dm01_k2::appearance_row(console01_native::identity(id)) != 21664)
            ++big;
    }
    if (!ended || !kja_console01::capacity(sharedCount, total, big, unsigned(count), row.big) ||
        sharedCount + count > rt.s.max_owned) {
        console01_result("spawn refused: shared ownership/area/large-creature cap (7 / 24 / 2) would be exceeded");
        return;
    }
    kja_ja_block j{};
    const bool peer = console01_peer(j);
    const float yaw = peer ? j.view_yaw_k2 : atan2f(p.facing.y, p.facing.x);
    kja_vec3 places[7]{};
    kja_consolefix2::SearchStats search{};
    float probeRadius = 0, probeHeight = 0;
    consolefix2_native::probe_dimensions(p.actor, probeRadius, probeHeight);
    auto ground = [&](kja_vec3 point, kja_vec3& out, const char*& why) {
        kja_vert_native::Query q{game_thread, p.actor, p.area};
        kja_vert::Surface surface{};
        if (!q.project(point, .35f, surface)) {
            why = "project_walkmesh";
            return false;
        }
        if (fabsf(surface.point.z - point.z) > .6f) {
            why = "floor_delta_gt_0.6m";
            return false;
        }
        if (!q.clear(surface.point)) {
            why = "player_capsule_clear";
            return false;
        }
        out = surface.point;
        return true;
    };
    for (int i = 0; i < count; ++i) {
        if (!kja_consolefix2::find_place(p.point, yaw, row.radius, places, i, ground, places[i], search)) {
            char b[768];
            snprintf(
                b, sizeof b,
                "spawn refused: no clear footprint; searched=front_rings max=25m candidates=%u origin=(%.2f,%.2f,%.2f) yaw=%.3f radius=%.2fm probe_actor=%08x capsule_radius=%.2fm capsule_height=%.2fm probe_z=floor last_ring=%d distance=%.2fm angle=%d rim=%d point=(%.2f,%.2f,%.2f) failed=%s",
                search.candidates, p.point.x, p.point.y, p.point.z, yaw, row.radius, p.actor, probeRadius, probeHeight,
                search.ring, search.distance, search.angle, search.rim, search.point.x, search.point.y, search.point.z,
                search.probe);
            console01_result(b);
            return;
        }
        log("CONSOLEFIX2 spawn_place name=%s index=%d candidates=%u radius=%.2f probe_actor=%08x capsule_radius=%.2f capsule_height=%.2f ring=%d distance=%.2f angle=%d point=(%.3f,%.3f,%.3f)",
            row.name, i, search.candidates, row.radius, p.actor, probeRadius, probeHeight, search.ring, search.distance,
            search.angle, places[i].x, places[i].y, places[i].z);
    }
    for (auto& b : kja_console_spawn::bindings)
        if (b.id && (!console01_native::alive(b.id, b.area) || console01_native::identity(b.id) != b.identity)) b = {};
    unsigned made = 0, ready = 0, cleanupRequested = 0, cleanupPending = 0;
    std::string ids, pendingIds, reason = "none";
    int cut = 0;
    if (row.foundry && strncmp(row.name, "klor", 4) && strcmp(row.name, "nydak") &&
        !kja_spawnall::arena_template(row.utc))
        cut = (!strcmp(row.name, "rancor") || !strcmp(row.name, "oberon"))    ? 22
              : (!strcmp(row.name, "drexl") || !strcmp(row.name, "drxalpha")) ? 6
                                                                              : 12;
    for (int i = 0; i < count; ++i) {
        uint32_t created = kja_testkit_native::invalid_object;
        const float facingPlayer = atan2f(p.point.y - places[i].y, p.point.x - places[i].x);
        const bool callOk = console01_native::spawn(v, row.utc, places[i], facingPlayer, created);
        const auto incarnation =
            created != kja_testkit_native::invalid_object ? console01_native::identity(created) : 0;
        if (created == kja_testkit_native::invalid_object || (!callOk && !incarnation)) {
            reason = "native_create_failed_or_id_unknown";
            break;
        }
        // A qualified native CreateObject return ID acknowledges creation, independently of grant/readback.
        ++made;
        char b[32];
        snprintf(b, sizeof b, "%s%08x", ids.empty() ? "" : ",", created);
        ids += b;
        if (!incarnation) {
            reason = "created_id_returned_readback_pending";
            break;
        }
        console02_track_spawn(created, p.area, incarnation);
        kja_vec3 actual{}, facing{};
        kja_vert_native::Query query{game_thread, created, p.area};
        const bool located = devcon_native::object_position(created, p.area, actual, facing);
        const bool clear = located && query.clear(actual);
        const bool placed = clear && hypotf(actual.x - places[i].x, actual.y - places[i].y) <= .5f &&
                            fabsf(actual.z - places[i].z) <= .6f;
        const bool defense = callOk && placed && console01_native::defense_cut(v, created, cut, p.actor);
        const bool bound = defense && (!row.npc[0] || kja_console_spawn::bind(created, p.area, incarnation, row.npc));
        if (!bound) {
            reason = !callOk    ? "native_create_transaction_partial"
                     : !located ? "created_position_readback"
                     : !clear   ? "created_capsule_clear"
                     : !placed  ? "created_position_displaced"
                     : !defense ? "defense_cut_transaction"
                                : "archetype_binding";
            const bool requested = console01_native::erase_created(v, created);
            cleanupRequested += requested;
            if (console01_native::identity(created) == incarnation) {
                ++cleanupPending;
                snprintf(b, sizeof b, "%s%08x", pendingIds.empty() ? "" : ",", created);
                pendingIds += b;
            }
            log("CONSOLEFIX2 spawn_post id=%08x failure=%s cleanup_requested=%d cleanup_pending=%d requested=(%.3f,%.3f,%.3f) actual=(%.3f,%.3f,%.3f)",
                created, reason.c_str(), int(requested), int(console01_native::identity(created) == incarnation),
                places[i].x, places[i].y, places[i].z, actual.x, actual.y, actual.z);
            break;
        }
        ++ready;
    }
    console01_result("spawn " + std::string(row.name) + " created=" + std::to_string(made) + "/" +
                     std::to_string(count) + " body=" + row.utc + " ids=" + ids + " ready=" + std::to_string(ready) +
                     " defense_cut=" + std::to_string(cut) + " cleanup_requested=" + std::to_string(cleanupRequested) +
                     " cleanup_pending=" + std::to_string(cleanupPending) + " cleanup_pending_ids=" + pendingIds +
                     " failure=" + reason + "; ENEMY01/CREATURE02 grant_pending=" + std::to_string(ready) +
                     " until Live resumes; creation is not a grant acknowledgement");
}
#include "consolefix3_spawn_v001.inl"
bool console355_exec() {
    static const bool on = []() {
        wchar_t ini[MAX_PATH]{};
        path(ini, L"kja_bridge.ini");
        return GetPrivateProfileIntW(L"kja", L"console_exec", 1, ini) != 0;
    }();
    return on;
}
bool console01_legacy_allowed(const std::string& text) {
    if (!console01_restricted) return true;
    const auto* c = kja_devcon::identify(text);
    const auto p = kja_devcon::parse(text);
    if (!c || !p.error.empty() || (c->id == kja_devcon::Id::warp && !console05_warp_allowed()) ||
        (c->id == kja_devcon::Id::exec && !console355_exec()) ||
        (c->id == kja_devcon::Id::global && (p.words.size() < 2 || kja_devcon::lower(p.words[1]) != "get"))) {
        console01_result(console05_refusal(text));
        return false;
    }
    return true;
}
bool console01_execute(const std::string& text) {
    using namespace kja_console01;
    const auto parsed = kja_devcon::parse(text);
    const auto* native = kja_devcon::identify(text);
    const Row* row = nullptr;
    if (!parsed.words.empty()) row = find(parsed.words[0]);
    if (!row && native) row = find(native->name);
    if (!row) return false;
    const auto error = validate(*row, parsed);
    if (!error.empty()) {
        console01_result(error);
        return true;
    }
    const auto& a = parsed.words;
    const auto n = a.size() - 1;
    if (row->id == Cmd::Help) {
        std::string result;
        if (n) {
            const auto* r = find(a[1]);
            const auto* legacy = kja_devcon::find(kja_devcon::lower(a[1]));
            result = r ? r->usage : legacy ? legacy->usage : "unknown command";
        } else
            result =
                "help; where; noclip; spawn <name> [1..7]; god [on|off]; kill (crosshair); give <item> [1..99]; setforce <power|all> <0..3>|reset";
        console01_result(result);
        return true;
    }
    devcon_native::Position p{};
    if (!devcon_native::position(p)) {
        console01_result("refused: " + console01_gate_reason());
        return true;
    }
    if (row->id == Cmd::Where) {
        kja_ja_block j{};
        char b[512];
        if (console01_peer(j)) {
            const float scale = shared->units_per_metre, offset = shared->feet_offset_units;
            snprintf(
                b, sizeof b,
                "where module=%s actor=%08x K2_m=(%.4f %.4f %.4f) JA_feet_u=(%.3f %.3f %.3f) JA_origin_u=(%.3f %.3f %.3f) scale=%.4f u/m",
                p.module, p.actor, p.point.x, p.point.y, p.point.z, j.feet_k2.x * scale, j.feet_k2.y * scale,
                j.feet_k2.z * scale, j.feet_k2.x * scale, j.feet_k2.y * scale, j.feet_k2.z * scale + offset, scale);
        } else
            snprintf(b, sizeof b, "where module=%s actor=%08x K2_m=(%.4f %.4f %.4f) JA=unavailable/stale", p.module,
                     p.actor, p.point.x, p.point.y, p.point.z);
        console01_result(b);
        return true;
    }
    wchar_t flag[MAX_PATH]{};
    path(flag, L"ENABLE_CONSOLE01.flag");
    if (!console01_enabled || GetFileAttributesW(flag) == INVALID_FILE_ATTRIBUTES || !devcon_native::idle()) {
        console01_result("refused: " + console01_gate_reason());
        return true;
    }
    if (row->id == Cmd::Noclip) {
        // Switched off away from the floor, it lands the player instead of refusing
        int la = 0, lb = 0;
        if (console01_noclip_active()) {
            kja_vec3 floor{};
            if (!console01_native::ground(p, p.point, floor) || fabs(floor.z - p.point.z) > .12f) {
                kja_vec3 land{};
                const char* how = "";
                if (!console01_native::landing(p, p.point, land, how)) {
                    console01_result("noclip remains ON: no K2 floor within 64 m to land on");
                    return true;
                }
                kja_console_wire::pack_landing(land.x, land.y, land.z, la, lb);
                char line[160];
                snprintf(line, sizeof line, "noclip off: landing on %s, K2_m=(%.2f %.2f %.2f)", how, land.x, land.y,
                         land.z);
                console01_result(line);
            }
        }
        if (console01_send(CW::Noclip, la, lb)) console01_pending = "noclip";
        return true;
    }
    if (row->id == Cmd::Kill) {
        if (console01_send(CW::Kill)) console01_pending = "kill";
        return true;
    }
    if (row->id == Cmd::Setforce) {
        int power = -1, level = 0;
        const auto name = kja_devcon::lower(a[1]);
        if (name == "reset")
            power = -2;
        else {
            power = name == "all" ? -1 : force(name);
            kja_devcon::integer(a[2], 0, 3, level);
        }
        if (console01_send(CW::SetForce, power, level))
            console01_pending = "setforce " + name + (power == -2 ? "" : " " + std::to_string(level));
        return true;
    }
    kja_testkit_native::Vm v{};
    if (kja_testkit_native::open(v) != kja_testkit_native::Open::ok) {
        console01_result("refused: K2 VM busy/unqualified");
        return true;
    }
    if (row->id == Cmd::God) {
        if (console01_persistent_god) {
            console01_god_wanted = n ? kja_devcon::lower(a[1]) == "on" : !console01_god_wanted;
            console01_god_frame();
            int plot = -1;
            const bool readback = console01_native::plot(v, p.actor, false, plot);
            const bool set = console01_god_wanted;
            const bool applied = readback && (set ? (console01_god && console01_god_scope.actor == p.actor && plot == 1)
                                                  : !console01_god);
            console01_result(std::string("god ") + (set ? "ON" : "OFF") + " wanted=" + std::to_string(int(set)) +
                             " plot=" + std::to_string(plot) +
                             (applied ? " (K2 state verified)" : " PENDING: native state not confirmed"));
            return true;
        }
        int current = -1;
        if (!console01_native::plot(v, p.actor, false, current)) {
            console01_result("god refused: plot API unavailable");
            return true;
        }
        const bool off = n ? kja_devcon::lower(a[1]) == "off" : console01_god && console01_same(console01_god_scope, p);
        int value = off ? (console01_god ? console01_old_plot : current) : 1;
        if (!console01_native::plot(v, p.actor, true, value)) {
            console01_result("god failed: native plot write/readback");
            return true;
        }
        if (!off && !console01_god) {
            console01_old_plot = current;
            console01_god_scope = p;
            console01_god_identity = console01_native::identity(p.actor);
        }
        console01_god = !off;
        console01_result(std::string("god ") +
                         (off ? "OFF (prior K2 plot state restored)" : "ON (K2 authoritative invulnerability)"));
        return true;
    }
    int count = 1;
    if (n == 2) kja_devcon::integer(a[2], 1, row->id == Cmd::Spawn ? 7 : 99, count);
    if (row->id == Cmd::Give) {
        const auto name = kja_devcon::lower(a[1]);
        if (!devcon_native::resource(name.c_str(), 2025)) {
            console01_result("give refused: unknown K2 item resource");
            return true;
        }
        kja_testkit_native::ItemInfo info{};
        const bool ok = kja_testkit_native::create(v, name.c_str(), p.actor, count, true, info) && info.valid;
        char b[180];
        snprintf(b, sizeof b, "give %s count=%d ok=%d id=%08x stack=%d feedback=quiet_HideMessage", name.c_str(), count,
                 int(ok), info.id, info.stack);
        console01_result(b);
        return true;
    }
    if (row->id == Cmd::Spawn) {
        const auto* s = spawn(a[1]);
        if (!s)
            console01_result(
                "spawn refused: unknown/unmapped JA name; supported: stormtrooper imperial reborn RebornAcrobat RebornForceUser RebornFencer RebornBoss reborn_new Desann Tavion zakkeg boma bomayng rancor oberon drexl drxalpha borhek nydak klorpack klor klorlarva klorqueen klorkillik klorpet");
        else
            console01_spawn(*s, count, p);
        return true;
    }
    return true;
}
