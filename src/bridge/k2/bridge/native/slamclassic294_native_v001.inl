// Included in each hosted K2 root, on the native Classic game thread.
#include "slamclassic294_contact_v001.h"
namespace classic_slam294 {
namespace mesh = kja_mesh_native;
namespace motion = kja_slam270b;
namespace native = kja_enemy_native;
using slam294_contact::Point;
using kja_cb_native::field;
#include "slamclassic294_pins_v001.inl"
bool hk322Composition = false;

struct Body {
    uintptr_t caster{}, server{}, stats{}, area{}, client{}, gob{}, model{}, root{};
    bool same(const Body& b) const {
        return caster && server && stats && area && client && gob && model && root && caster == b.caster &&
               server == b.server && stats == b.stats && area == b.area && client == b.client && gob == b.gob &&
               model == b.model && root == b.root;
    }
};
Body body(uint32_t caster, uint32_t victim) {
    Body b{};
    b.caster = native::creature(caster);
    b.server = native::creature(victim);
    if (!b.caster || !b.server) return {};
    b.stats = field<uintptr_t>(b.server, 0x1198);
    b.area = rag01_visible::room_area(game_thread, victim, combat_stream.state.area_id);
    b.client = native::client_creature(b.server);
    b.gob = native::gob_of(b.client);
    if (b.gob) {
        b.model = field<uintptr_t>(b.gob, 0x84);
        b.root = field<uintptr_t>(b.gob, 0x98);
    }
    return b;
}

enum class Phase { idle, offered, flying, landed };
struct Cast {
    Phase phase = Phase::idle;
    slam294_contact::Flight flight{};
    Body body{};
    unsigned ticket{};
    const motion::Variant* variant{};
    const motion::Rig* rig{};
    motion::native::Run run{};
    mesh::Actor skin{};
    kja_vec3 anchor{};
    float radius{}, cursor{};
    uint64_t knock{}, started{}, runGeneration{};
    bool dispatching{};
};
Cast active;
uint32_t serial{};
uint32_t bodyGeneration = 0x80000000u; // Native Classic has no owned JA seat.
bool enabled{}, setterInstalled{};

// Resolve the temporary post-save VM effect on this creature. Require exactly one spell-stamped marker. Its full effect
// ID witnesses the acquired skin generation independently of the seven-bit offer token. Action marker readers ignore
// this payload.
bool marker(uintptr_t actor, const slam294_contact::Key& k, unsigned token, uint64_t& result) {
    result = 0;
    const int count = field<int>(actor, 0x14c);
    const auto list = field<uintptr_t>(actor, 0x148);
    if (count < 0 || count > 4096 || (count && !list)) return false;
    for (int i = 0; i < count; ++i) {
        const auto e = field<uintptr_t>(list, i * sizeof(uintptr_t));
        if (!e || field<uint16_t>(e, 8) != 30 || field<uint32_t>(e, 0x18) != k.caster ||
            field<uint32_t>(e, 0x1c) != k.row)
            continue;
        const int n = field<int>(e, 0x30);
        const auto args = field<uintptr_t>(e, 0x34);
        if (n < 3 || n > 4096 || !args) return false;
        if (field<unsigned>(args, 0) != 2399 || field<unsigned>(args, 8) != 29400000 + token) continue;
        const auto id = field<uint64_t>(e, 0);
        if (!id || result) return false;
        result = id;
    }
    return true;
}
uintptr_t owned_run(const Cast& c) {
    const auto node = c.run.current(c.body.gob);
    return node && c.runGeneration && kja_run_generation_native::generation(node, c.run.clip) == c.runGeneration ? node
                                                                                                                 : 0;
}
bool current(const Cast& c) {
    const auto& k = c.flight.key;
    return combat_stream.state.host_epoch == k.epoch && combat_stream.state.area_id == k.area &&
           combat_stream.state.player_id == k.caster && combat_stream.current_identity() &&
           body(k.caster, k.victim).same(c.body);
}
void stop_run(const char* reason) {
    auto& c = active;
    c.phase = Phase::idle; // invalidate before any native callback
    __try {
        const auto& k = c.flight.key;
        uint64_t generation{};
        if (c.run.node && current(c) && marker(c.body.server, k, c.ticket, generation) && generation == k.effect &&
            c.skin.generation == k.generation && owned_run(c))
            c.run.stop(c.body.gob);
        log("EGTEST01_v002 slamclassic retire cast=%u victim=%08x gen=%u reason=%s", k.cast, k.victim, k.generation,
            reason);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void retire(const char* reason) {
    if (active.phase == Phase::idle) return;
    stop_run(reason);
    active = Cast{};
}
void boundary() {
    retire("native_boundary");
}
void died(uintptr_t actor) {
    if (actor && (actor == active.body.caster || actor == active.body.server)) retire("native_death");
}
bool world() {
    if (!enabled || !initialized || failed || !native_enabled || !rag01_visible::saveObserver || !setterInstalled ||
        kja_dism4_native::runtime.backend.thread != game_thread || !kja_slamheld_vm::ready ||
        !kja_slamheld_vm::live_selected || kja_slamheld_vm::live_selected() || GetCurrentThreadId() != game_thread ||
        control.combat_mode != KJA_COMBAT_CLASSIC || output.combat_mode != KJA_COMBAT_CLASSIC ||
        output.player_owner != KJA_OWNER_K2 || control.active || control.requested || handoff.off_pending ||
        handoff.tx.pending || (gui03_enabled && gui03_preference.live) || !host.player_valid || !host.foreground ||
        !foreground() || !mouse_hooked || mouse_hooked != game_window || host.paused || host.gui ||
        host.scripted_reason || control.script_hold || devcon_capture() || module_rt.held() ||
        !classic_impact::world_clear() || !mesh::allowed() || native::faulted || !combat_stream.current_identity())
        return false;
    const auto s = kja_script::read();
    return kja_script::reason(s, host.player_valid) == KJA_SCRIPT_NONE;
}
bool viable(const Cast& c, native::Facts& f) {
    const auto& k = c.flight.key;
    return current(c) && !kja_enemy::runtime.owner.owns(k.victim) && kja_cb_native::hp(c.body.caster) > 0 &&
           native::facts(k.victim, f, false) && f.valid && f.hp > 0 && f.area == k.area && !f.scripted_queue &&
           f.dialog_owner == kja_enemy::DIALOG_NONE && kja_cb::finite(f.feet) &&
           !kja_throwfix02_host::protected_target(c.body.server, k.victim) && native::is_enemy(k.victim, k.caster);
}
struct World {
    uintptr_t area;
    uint32_t victim;
    bool floor(Point p, float& z) const { return native::walk_height(victim, {p.x, p.y, p.z}, z); }
    bool hit(Point a, Point b, Point& point) const {
        const auto r = kja_fpmuzzle_native::trace(area, victim, {a.x, a.y, a.z}, {b.x, b.y, b.z});
        if (r.state != kja_fpmuzzle::Clearance::blocked) return false;
        point = {float(r.hit.x), float(r.hit.y), float(r.hit.z)};
        return true;
    }
    bool clearance(kja_vec3 p, float radius, float height) const {
        if (!(radius >= .08f && radius <= 2.f && height > 0.f && std::isfinite(height))) return false;
        for (int x = -1; x <= 1; ++x)
            for (int y = -1; y <= 1; ++y) {
                const double xx = p.x + x * radius, yy = p.y + y * radius;
                if (kja_fpmuzzle_native::trace(area, victim, {xx, yy, p.z + .05}, {xx, yy, p.z + height}).state !=
                    kja_fpmuzzle::Clearance::clear)
                    return false;
            }
        return true;
    }
};
float required(const motion::Rig& rig, const motion::Variant& v) {
    return v.headroom * rig.inheritedScale + .10f;
}
bool providers(const motion::Rig& rig) {
    if (_stricmp(rig.model, rig.provider) && !kja_enemy::runtime.slam270b_inherited) return false;
    for (const auto& row : pins) {
        if (_stricmp(row.provider, rig.provider)) continue;
        if (!row.matched) return false;
        if (!hk322Composition || std::strcmp(rig.provider, "p_hk47")) return true;
        for (const auto& receiver : kja_slam294::receivers)
            if (!receiver.k1 && !std::strcmp(receiver.name, rig.provider))
                return kja_slam294::verify_effective_pair(receiver, game_thread);
        return false;
    }
    return false;
}
bool reserve(unsigned tier, uint32_t caster, uint32_t victim) {
    if (active.phase != Phase::idle || !world() || caster == victim || !victim || victim == KJA_ITEM_NONE ||
        caster != combat_stream.state.player_id || !combat_stream.state.host_epoch)
        return false;
    auto& c = active;
    if (++serial == 0) ++serial;
    c.flight.key = {serial, victim, caster, combat_stream.state.area_id, combat_stream.state.host_epoch, 309 + tier, 0};
    c.ticket = 1 + serial % 100;
    c.body = body(caster, victim);
    native::Facts f{};
    if (!viable(c, f)) return false;
    uint64_t prior{};
    if (!marker(c.body.server, c.flight.key, c.ticket, prior) || prior) return false;
    const auto before = kja_forcepwr13::offence01::held_slam::scene_knock(c.body.server, caster);
    if (!before.readable || before.effect) return false;
    uintptr_t model{};
    float scale{};
    char name[33]{};
    if (!motion::native::body(c.body.gob, model, name, scale) || model != c.body.model ||
        std::fabs(scale - 1.f) > .001f)
        return false;
    c.rig = motion::profile(name, kja_enemy::Runtime::slam270b_k1);
    if (!c.rig || !providers(*c.rig)) return false;
    c.anchor = f.feet;
    c.radius = f.personal;
    World w{c.body.area, victim};
    float support{};
    if (!w.floor({f.feet.x, f.feet.y, f.feet.z}, support) || std::fabs(support - f.feet.z) > .10f) return false;
    for (const auto& v : c.rig->variants) {
        if (v.enabled && motion::valid(v.continuous) && w.clearance(f.feet, c.radius, required(*c.rig, v))) {
            c.variant = &v;
            break;
        }
    }
    if (!c.variant || !motion::native::find(c.body.gob, model, c.variant->continuous)) return false;
    c.skin = mesh::Actor{};
    if (++bodyGeneration == 0) ++bodyGeneration;
    if (!mesh::classic_actor(victim, bodyGeneration, c.skin) || c.skin.cc != c.body.client ||
        c.skin.parts[0].gob != c.body.gob || c.skin.parts[0].model != c.body.model ||
        c.skin.parts[0].root != c.body.root || c.skin.parts[0].surface.triangles.empty())
        return false;
    if (c.skin.id != victim || c.skin.generation != bodyGeneration) return false;
    c.flight.key.generation = bodyGeneration;
    c.started = GetTickCount64();
    c.phase = Phase::offered;
    return true;
}
int bind(unsigned tier, uint32_t caster, uint32_t victim) {
    auto& c = active;
    auto& k = c.flight.key;
    if (c.phase != Phase::offered || k.row != 309 + tier || k.caster != caster || k.victim != victim) return 2;
    native::Facts f{};
    if (!world() || !viable(c, f)) {
        retire("offer_interrupted");
        return 2;
    }
    uint64_t effect{};
    if (!marker(c.body.server, k, c.ticket, effect) || !effect) {
        retire("no_new_native_effect");
        return 0;
    }
    k.effect = effect;
    const auto clip = c.variant->continuous;
    const auto exact = motion::native::find(c.body.gob, c.body.model, clip);
    if (!exact || !c.run.start(c.body.gob, c.body.model, exact, {clip, motion::Clock::once, 0.f}, 1.f)) {
        retire("clip_refused");
        return 0;
    }
    c.runGeneration = kja_run_generation_native::generation(c.run.node, c.run.clip);
    if (!c.runGeneration) {
        retire("run_generation_absent");
        return 2;
    }
    c.phase = Phase::flying;
    log("EGTEST01_v002 slamclassic admitted cast=%u row=%u caster=%08x victim=%08x gen=%u effect=%llu area=%08x epoch=%u clip=%s",
        k.cast, k.row, k.caster, k.victim, k.generation, k.effect, k.area, k.epoch, clip.name);
    return 1;
}
bool hexId(const char*& p, uint32_t& id) {
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
    unsigned digits = 0;
    while (*p && *p != ':') {
        const int d = *p >= '0' && *p <= '9'   ? *p - '0'
                      : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10
                      : *p >= 'A' && *p <= 'F' ? *p - 'A' + 10
                                               : -1;
        if (d < 0 || ++digits > 8) return false;
        id = (id << 4) | unsigned(d);
        ++p;
    }
    return digits > 0;
}
int query_impl(const char* p) {
    const char op = *p++;
    if ((op != 'Q' && op != 'B') || (*p != '1' && *p != '2')) return 0;
    const unsigned tier = unsigned(*p++ - '0');
    uint32_t caster{}, victim{};
    if (*p++ != ':' || !hexId(p, caster) || *p++ != ':' || !hexId(p, victim) || *p) return 0;
    if (op == 'B') return bind(tier, caster, victim);
    if (active.phase != Phase::idle && active.flight.key.caster == caster && active.flight.key.victim == victim &&
        world())
        retire("same_victim_recast");
    if (active.phase != Phase::idle) return 0;
    active = Cast{};
    if (reserve(tier, caster, victim)) return int(active.ticket);
    active = Cast{};
    return 0;
}
int query(const char* p) {
    __try {
        return query_impl(p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        retire("offer_fault");
        return *p == 'B' ? 2 : 0;
    }
}
bool protect(uintptr_t client, uint16_t animation) {
    auto& c = active;
    if (c.phase != Phase::landed || client != c.body.client || (animation != 10005 && animation != 10007) || !world() ||
        !current(c) || kja_cb_native::hp(c.body.server) <= 0 || !owned_run(c))
        return false;
    uint64_t effect{};
    if (!marker(c.body.server, c.flight.key, c.ticket, effect) || effect != c.flight.key.effect ||
        c.skin.generation != c.flight.key.generation || c.skin.id != c.flight.key.victim)
        return false;
    if (c.dispatching) return true;
    const auto knock = kja_forcepwr13::offence01::held_slam::scene_knock(c.body.server, c.flight.key.caster);
    return c.knock && knock.readable && knock.effect == c.knock;
}
Point pt(mesh::V v) {
    return {v.x, v.y, v.z};
}
void advance() {
    auto& c = active;
    if (c.phase == Phase::idle) return;
    native::Facts f{};
    if (c.phase == Phase::offered || !world() || !viable(c, f)) {
        retire("context_or_body");
        return;
    }
    const auto key = c.flight.key;
    uint64_t gen{};
    if (!marker(c.body.server, key, c.ticket, gen)) {
        retire("marker_unreadable");
        return;
    }
    const slam294_contact::Key live{
        key.cast,          c.skin.id, combat_stream.state.player_id, f.area, combat_stream.state.host_epoch, key.row,
        c.skin.generation, gen};
    if (!key.same(live)) {
        retire("generation");
        return;
    }
    const auto node = owned_run(c);
    if (!node || GetTickCount64() - c.started > 2800) {
        retire("run_ended");
        return;
    }
    const float cursor = field<float>(node, 0x10);
    if (!std::isfinite(cursor) || cursor < c.cursor || cursor > c.variant->continuous.seconds) {
        retire("run_clock");
        return;
    }
    if (c.phase == Phase::landed) return; // let the single native-rate clip finish
    const Point delta{f.feet.x - c.anchor.x, f.feet.y - c.anchor.y, f.feet.z - c.anchor.z};
    World w{c.body.area, key.victim};
    if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z > .01f ||
        !w.clearance(f.feet, c.radius, required(*c.rig, *c.variant))) {
        retire("placement_or_ceiling");
        return;
    }
    auto& part = c.skin.parts[0];
    const auto scene = field<uintptr_t>(c.body.gob, 0x94);
    if (!scene) {
        retire("scene");
        return;
    }
    const auto stamp = field<uint32_t>(scene, 0x50);
    if (stamp == part.stamp || cursor == c.cursor) return;
    if (cursor - c.cursor > .25f) {
        retire("pose_gap");
        return;
    }
    // The visible index set must survive to this sample. Disappearing skin, a different renderer incarnation or a
    // hidden mesh cannot invent a crossing.
    const auto previous = part.surface.vertices;
    const auto triangles = part.surface.triangles;
    std::string why;
    if (!mesh::capture_component(c.skin, part, why) || part.stamp != stamp ||
        previous.size() != part.surface.vertices.size() || triangles.empty() ||
        triangles.size() != part.surface.triangles.size()) {
        retire("skin");
        return;
    }
    unsigned lowest = triangles[0].a;
    for (size_t i = 0; i < triangles.size(); ++i) {
        const auto& a = triangles[i];
        const auto& b = part.surface.triangles[i];
        if (a.a != b.a || a.b != b.b || a.c != b.c || a.node != b.node) {
            retire("topology");
            return;
        }
        for (unsigned j : {b.a, b.b, b.c})
            if (part.surface.vertices[j].z < part.surface.vertices[lowest].z) lowest = j;
    }
    slam294_contact::Receipt receipt{};
    const float dropStart = c.variant->continuous.hit - c.variant->slam.hit;
    const auto contacted = c.flight.observe(live, stamp, cursor, c.cursor, c.variant->lift.seconds, dropStart,
                                            pt(previous[lowest]), pt(part.surface.vertices[lowest]), w, receipt);
    c.cursor = cursor;
    if (c.flight.invalid) {
        retire("walkmesh_missing");
        return;
    }
    if (!contacted || !c.flight.take(receipt)) return;
    const auto before = kja_forcepwr13::offence01::held_slam::scene_knock(c.body.server, key.caster);
    if (!before.readable || before.effect) {
        retire("competing_knockdown");
        return;
    }
    c.phase = Phase::landed;
    c.dispatching = true;
    const bool done = kja_slamheld_vm::native_land(key.caster, key.victim, key.row - 309, c.ticket);
    log("EGTEST01_v002 slamclassic floor cast=%u row=%u victim=%08x gen=%u effect=%llu frame=%u hit=%.3f,%.3f,%.3f done=%d",
        key.cast, key.row, key.victim, key.generation, key.effect, stamp, receipt.hit.x, receipt.hit.y, receipt.hit.z,
        int(done));
    if (c.phase != Phase::landed || !c.flight.key.same(key)) return;
    c.dispatching = false;
    if (!done || !current(c)) {
        retire("native_handback");
        return;
    }
    const auto after = kja_forcepwr13::offence01::held_slam::scene_knock(c.body.server, key.caster);
    if (after.readable) c.knock = after.effect;
}
void tick() {
    if (active.phase == Phase::idle || GetCurrentThreadId() != game_thread) return;
    __try {
        advance();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        retire("sample_fault");
    }
}
void configure(const wchar_t* ini, bool vmReady) {
    if (!vmReady || !rag01_visible::saveObserver || !setterInstalled ||
        !GetPrivateProfileIntW(L"kja", L"slamclassic294", 1, ini))
        return;
    std::wstring dir(ini);
    const auto slash = dir.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return;
    dir.resize(slash);
    dir += L"\\..\\Override\\";
    const auto matches = [&](const std::wstring& file, const char* expected) {
        std::string hash;
        uint64_t bytes{};
        return kja_modrt::sha256_file((dir + file).c_str(), hash, bytes) && bytes && hash == expected;
    };
    if (!matches(L"kjf_cast.ncs", scriptPin)) { // A stale pin used to switch this off silently
        log("EGTEST01_v002 slamclassic disabled reason=kjf_cast_pin (Override/kjf_cast.ncs is not the pinned script)");
        return;
    }
    if (!kja_run_generation_native::bind()) return;
    for (auto& p : pins) {
        const std::wstring name(p.provider, p.provider + std::strlen(p.provider));
        p.matched = matches(name + L".mdl", p.mdl) && matches(name + L".mdx", p.mdx);
        if (name == L"p_hk47") {
            hk322Composition =
                !p.matched &&
                matches(name + L".mdl", "1c85941b0aee2eb2f7d214723c47268c688c588d2a66b6441e3dffb67bdfd2d7") &&
                matches(name + L".mdx", p.mdx);
            p.matched = p.matched || hk322Composition;
        }
    }
    kja_slamheld_vm::classic_query = query;
    log("EGTEST01_v002 slamclassic config script_pin=ok FXOBJ57PIN");
    rag01_visible::death_play::classic_slam = protect;
    kja_handoff_hooks::classic_death = died;
    enabled = true;
}
}
