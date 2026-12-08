// Existing exact-image, safe-point adapters only. No transform, save or module writes.
namespace SN = kja_spawnnear;
struct SpawnnearState {
    bool active = false;
    SN::Mesh mesh;
    std::vector<SN::Body> bodies;
    devcon_native::Position player{};
    float radius = 0, player_radius = 0, yaw = 0;
    unsigned tries = 0;
};
SpawnnearState spawnnear;
struct SpawnnearRetry {
    unsigned id = 0;
    uintptr_t identity = 0, actor_identity = 0;
    devcon_native::Position scope{};
    int row = -1, remaining = 0, attempts = 0;
    uint64_t deadline = 0;
    bool quarantine = false;
    std::vector<std::pair<unsigned, uintptr_t>> cleanup;
    std::vector<SN::Body> rejected;
};
SpawnnearRetry spawnnear_retry;
bool spawnnear_use() {
    if (spawnui02 && spawnui02_direct && spawnui02_mode) return spawnui02_mode == 2;
    return spawnpick_enabled && spawnnear_enabled && !console01_noclip_active();
}
SN::V snv(kja_vec3 p) {
    return {p.x, p.y, p.z};
}
bool spawnnear_mesh(const devcon_native::Position& p, SN::Mesh& out) {
    if (GetCurrentThreadId() != game_thread || strcmp(measured_exe_sha, EXPECTED_SHA)) return false;
    __try {
        const auto c = console01_native::identity(p.actor);
        if (!c) return false;
        const auto area = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(c);
        int face = -1, index = -1;
        kja_vec3 probe = p.point;
        probe.z += .1f;
        const auto room = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, const kja_vec3*, int*, int*)>(0x54b1d0)(
            area, &probe, &face, &index);
        const auto mesh = room ? kja_vert_native::field<uintptr_t>(room, 0x3c) : 0;
        if (!mesh || face < 0) return false;
        // Source layouts: CSWSRoom K2-M-W275; CSWCollisionMesh K2-M-W266; CSWRoomSurfaceMesh K2-M-W317.
        const unsigned nv = kja_vert_native::field<unsigned>(mesh, 0x50),
                       nf = kja_vert_native::field<unsigned>(mesh, 0x58);
        if (!nv || nv > 65536 || !nf || nf > 65536) return false;
        const auto v = kja_vert_native::field<uintptr_t>(mesh, 0x54), f = kja_vert_native::field<uintptr_t>(mesh, 0x60),
                   m = kja_vert_native::field<uintptr_t>(mesh, 0x64);
        if (!v || !f || !m) return false;
        const auto vt = kja_vert_native::field<uintptr_t>(mesh, 0);
        if (!vt || kja_vert_native::field<uintptr_t>(vt, 7 * 4) != 0x64e4d0) return false;
        const unsigned mask = reinterpret_cast<unsigned(__thiscall*)(uintptr_t)>(0x64e4d0)(mesh);
        if (!mask) return false;
        out.vertices.resize(nv);
        out.faces.resize(nf);
        const bool world = kja_vert_native::field<int>(mesh, 4) != 0;
        const auto origin = kja_vert_native::field<SN::V>(mesh, 0x2c),
                   translation = kja_vert_native::field<SN::V>(mesh, 0x20);
        const float w = kja_vert_native::field<float>(mesh, 0x38), x = kja_vert_native::field<float>(mesh, 0x3c),
                    y = kja_vert_native::field<float>(mesh, 0x40), z = kja_vert_native::field<float>(mesh, 0x44);
        if (!world && (!std::isfinite(w + x + y + z) || fabsf(w * w + x * x + y * y + z * z - 1.f) > .01f))
            return false;
        for (unsigned i = 0; i < nv; ++i) {
            auto a = kja_vert_native::field<SN::V>(v, i * 12);
            if (!world) {
                a.x += origin.x;
                a.y += origin.y;
                a.z += origin.z;
                float tx = 2 * (y * a.z - z * a.y), ty = 2 * (z * a.x - x * a.z), tz = 2 * (x * a.y - y * a.x);
                a = {a.x + w * tx + y * tz - z * ty + translation.x, a.y + w * ty + z * tx - x * tz + translation.y,
                     a.z + w * tz + x * ty - y * tx + translation.z};
            }
            out.vertices[i] = a;
        }
        for (unsigned i = 0; i < nf; ++i) {
            auto& face = out.faces[i];
            for (unsigned k = 0; k < 3; ++k) face.v[k] = kja_vert_native::field<unsigned>(f, i * 12 + k * 4);
            unsigned material = kja_vert_native::field<unsigned>(m, i * 4);
            face.walk = material < 32 && (mask & (1u << material));
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool spawnnear_bodies(const devcon_native::Position& p, std::vector<SN::Body>& out, unsigned ignore = 0) {
    kja_testkit_native::Vm vm{};
    if (kja_testkit_native::open(vm) != kja_testkit_native::Open::ok) return false;
    out.clear();
    for (unsigned n = 0; n < 4096; ++n) {
        uint32_t id = 0;
        if (!devcon_native::enumerate(vm, p.area, n == 0, id)) return false;
        if (id == kja_testkit_native::invalid_object) return true;
        if (id == ignore) continue;
        const auto c = console01_native::identity(id);
        if (!c) continue; // Native GetCreatureByGameObjectID; other object classes are checked by trace/capsule.
        kja_vec3 at{}, facing{};
        float radius = 0, height = 0;
        if (!devcon_native::object_position(id, p.area, at, facing)) return false;
        consolefix2_native::probe_dimensions(id, radius, height);
        if (!std::isfinite(radius) || !std::isfinite(height) || radius < 0 || radius > 10 || height < 0 || height > 30)
            return false;
        if (radius == 0 || height == 0)
            radius = 10.f; // Exclude the whole supported footprint around an unreadable actor.
        out.push_back({snv(at), radius, id});
    }
    return false;
}
bool spawnnear_static(const devcon_native::Position& p, SN::V a) {
    kja_vert_native::Query q{game_thread, p.actor, p.area};
    if (!q.clear({a.x, a.y, a.z})) return false;
    const auto area = spawnpick_area(p);
    for (float z : {.12f, .8f, 1.6f}) {
        const auto hit =
            kja_fpmuzzle_native::trace(area, p.actor, {p.point.x, p.point.y, p.point.z + z}, {a.x, a.y, a.z + z});
        if (hit.state != kja_fpmuzzle::Clearance::clear) return false;
    }
    return true;
}
bool spawnnear_relaxed355 = false; // The last placement came from the relaxed passes
bool spawnnear_prepare(const devcon_native::Position& p, float radius, int count, kja_vec3* points, float* yaw) {
    spawnnear = {};
    spawnnear.player = p;
    spawnnear.radius = radius;
    if (!spawnnear_mesh(p, spawnnear.mesh) || !spawnnear.mesh.build() || !spawnnear.mesh.select(snv(p.point)) ||
        !spawnnear_bodies(p, spawnnear.bodies)) {
        log("SPAWNPICK near row=%d n=%d player=(%.2f %.2f %.2f) pos=(0 0 0) gap=%.2f tries=0 reason=walkmesh_region_or_area_collision_readback_unavailable",
            spawnpick.armed + 1, count, p.point.x, p.point.y, p.point.z, SN::gap(radius));
        return false;
    }
    float height = 0;
    consolefix2_native::probe_dimensions(p.actor, spawnnear.player_radius, height);
    if (spawnnear.player_radius <= 0) return false;
    spawnnear.yaw = atan2f(p.facing.y, p.facing.x);
    if (hypotf(p.facing.x, p.facing.y) < .01f) return false;
    auto bodies = spawnnear.bodies;
    for (const auto& b : spawnnear_retry.rejected) bodies.push_back(b);
    const char* reason = "no_candidate";
    SN::V arc[7]{};
    if (!SN::find_arc(
            spawnnear.mesh, snv(p.point), spawnnear.yaw, spawnnear.player_radius, radius, spawnnear_max, count, bodies,
            [&](SN::V v) { return spawnnear_static(p, v); }, arc, spawnnear.tries, reason)) {
        log("SPAWNPICK near row=%d n=%d player=(%.2f %.2f %.2f) pos=(0 0 0) gap=%.2f tries=%u reason=%s",
            spawnpick.armed + 1, count, p.point.x, p.point.y, p.point.z, SN::gap(radius), spawnnear.tries, reason);
        return false;
    }
    for (int i = 0; i < count; ++i) {
        const auto at = arc[i];
        points[i] = {at.x, at.y, at.z};
        yaw[i] = atan2f(p.point.y - at.y, p.point.x - at.x);
    }
    spawnnear_relaxed355 = !strcmp(reason, "clear_relaxed");
    spawnnear.active = true;
    return true;
}
bool spawnnear_confirm(const devcon_native::Position& p, unsigned id, int n, kja_vec3 at, float radius,
                       const char*& reason) {
    if (!spawnnear.active || !spawnpick_batch.active || !spawnnear_use()) {
        spawnnear_relaxed355 = false;
        return true;
    }
    SN::V floor{};
    reason = "near_actual_displaced";
    if (spawnnear_relaxed355 && n >= 0 && n < spawnpick_batch.count &&
        hypotf(at.x - spawnpick_batch.points[n].x, at.y - spawnpick_batch.points[n].y) < 1.5f) {
        reason = "clear_relaxed";
        log("SPAWNPICK near relaxed row=%d n=%d pos=(%.2f %.2f %.2f) tries=%u", spawnpick.armed + 1,
            spawnpick_batch.count, at.x, at.y, at.z, spawnnear.tries);
        return true;
    }
    if (n < 0 || n >= spawnpick_batch.count ||
        hypotf(at.x - spawnpick_batch.points[n].x, at.y - spawnpick_batch.points[n].y) > .1f ||
        fabsf(at.z - spawnpick_batch.points[n].z) > .1f)
        return false;
    reason = "near_actual_footprint";
    if (!spawnnear.mesh.disc(snv(at), radius, floor) || fabsf(floor.z - at.z) > .1f ||
        !spawnnear.mesh.path(snv(p.point), snv(at), spawnnear.player_radius))
        return false;
    std::vector<SN::Body> bodies;
    reason = "near_actual_creature_overlap";
    if (!spawnnear_bodies(p, bodies, id) || !SN::free_bodies(snv(at), radius, bodies)) return false;
    reason = "near_actual_native_capsule";
    kja_vert_native::Query q{game_thread, id, p.area};
    if (!q.clear(at)) return false;
    reason = "clear";
    log("SPAWNPICK near row=%d n=%d player=(%.2f %.2f %.2f) pos=(%.2f %.2f %.2f) gap=%.2f tries=%u reason=clear",
        spawnpick.armed + 1, spawnpick_batch.count, p.point.x, p.point.y, p.point.z, at.x, at.y, at.z,
        hypotf(at.x - p.point.x, at.y - p.point.y) - radius - spawnnear.player_radius, spawnnear.tries);
    return true;
}

void spawnnear_place(const devcon_native::Position& p) {
    if (spawnnear_retry.id && GetTickCount64() > spawnnear_retry.deadline)
        spawnnear_retry = SpawnnearRetry{}; // 355: never stuck
    if (spawnnear_retry.id) {
        console02_result("spawn near refused: previous native cleanup is pending");
        return;
    }
    const auto& r = console02_spawn_rows[size_t(spawnpick.armed)];
    consolefix3_native::TemplateInfo metadata{};
    spawnnear.active = false;
    if (!consolefix3_native::template_info(r.utc.c_str(), metadata)) {
        spawnpick.reason = "appearance footprint unavailable";
        console02_notice = spawnpick.reason;
        console02_result("spawn near refused: " + spawnpick.reason);
        return;
    }
    char category[32]{};
    const auto appearance = kja_dm01_k2::appearance_table();
    if (appearance)
        kja_playdroid_native::cell(appearance, metadata.appearance, "sizecategory", category, sizeof category);
    const int placement_count = r.name == "klorpack" ? 4 : spawnpick.count;
    if (r.name == "klorpack" && spawnpick.count != 1) {
        console02_result("KLORK2 pack refused: omit the count; the alias means exactly four adults");
        return;
    }
    const float radius = std::max(r.radius, metadata.radius);
    log("SPAWNPICK near footprint appearance=%d radius=%.3f source=max(row,hitradius,creperspace,perspace,0.35) sizecategory=%s category_is_not_metres=1",
        metadata.appearance, radius, category);
    spawnpick_batch = {};
    if (!spawnnear_prepare(p, radius, placement_count, spawnpick_batch.points, spawnpick_batch.yaw)) {
        char text[256];
        snprintf(text, sizeof text, "no free ground within %.0f m: face an open part of this room or reduce quantity",
                 spawnnear_max);
        spawnpick.reason = text;
        spawnpick.cam = "near player";
        console02_notice = text;
        console02_result(text);
        return;
    }
    spawnpick_batch.count = placement_count;
    spawnpick_batch.eye = p.point;
    spawnpick_batch.range = spawnnear_max + .1f;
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
        kja_console01::Spawn row{r.name.c_str(), r.utc.c_str(),           r.npc.c_str(),
                                 radius,         r.big || metadata.large, r.foundry};
        console01_spawn(row, spawnpick.count, p);
    }
    spawnpick_batch.active = false;
    spawnnear.active = false;
    spawnpick.cam = "near player";
}

void spawnnear_failed(const devcon_native::Position& p, unsigned id, int n, bool requested) {
    if (!spawnnear.active) return;
    auto& r = spawnnear_retry;
    r.scope = p;
    r.actor_identity = console01_native::identity(p.actor);
    r.row = spawnpick.armed;
    r.remaining = spawnpick_batch.count - n;
    r.id = id;
    r.identity = console01_native::identity(id);
    r.deadline = GetTickCount64() + 3000;
    ++r.attempts;
    r.quarantine = !requested || !r.identity;
    r.cleanup.clear();
    r.cleanup.push_back({id, r.identity});
    r.rejected.push_back({snv(spawnpick_batch.points[n]), .2f, 0});
    spawnpick.reason = r.quarantine ? "native placement cleanup unqualified; no replacement"
                                    : "native placement cleanup pending; retry after removal";
    console02_notice = spawnpick.reason;
    console02_result(spawnpick.reason);
}
void spawnnear_retry_tick() {
    auto& r = spawnnear_retry;
    if (!r.id) return;
    const auto scene = kja_script::read();
    devcon_native::Position p{};
    if (scene.loading || scene.no_world || !devcon_native::position(p) || !console01_same(p, r.scope) ||
        console01_native::identity(p.actor) != r.actor_identity || spawnpick.armed != r.row || !spawnnear_use()) {
        log("SPAWNPICK near retry cancelled reason=scope_actor_row_or_mode_changed");
        r = {};
        return;
    }
    if (r.quarantine) return;
    bool waiting = false;
    for (const auto& body : r.cleanup)
        if (console01_native::identity(body.first) == body.second) waiting = true;
    if (waiting) {
        if (GetTickCount64() > r.deadline) {
            r.quarantine = true;
            spawnpick.reason = "native cleanup not acknowledged; no replacement";
            console02_notice = spawnpick.reason;
            console02_result(spawnpick.reason);
        }
        return;
    }
    // An actual identity disappearance is required. DestroyObject returning success only queues removal.
    r.id = 0;
    r.identity = 0;
    if (r.attempts >= 64) {
        spawnpick.reason = "native placement retry bound reached; use an open area";
        console02_notice = spawnpick.reason;
        console02_result(spawnpick.reason);
        r = {};
        return;
    }
    if (!spawnpick_gate(p)) {
        r = {};
        return;
    }
    const int requestedCount = spawnpick.count;
    spawnpick.count = r.remaining;
    log("SPAWNPICK near retry remaining=%d removed_identity_ack=1 tries=%d", r.remaining, r.attempts);
    spawnnear_place(p);
    spawnpick.count = requestedCount;
    if (!r.id) r = {};
}

void spawnnear_pack_failed(const devcon_native::Position& p, const uint32_t* ids, const uintptr_t* identities,
                           unsigned made, unsigned requested) {
    if (!spawnnear.active || !made) return;
    spawnnear_failed(p, ids[made - 1], int(made - 1), requested == made);
    auto& r = spawnnear_retry;
    r.remaining = 1;
    r.cleanup.clear();
    for (unsigned n = 0; n < made; ++n) {
        r.cleanup.push_back({ids[n], identities[n]});
        if (!identities[n]) r.quarantine = true;
    }
    log("SPAWNPICK near pack cleanup created=%u requested=%u all_identity_removals_required=1", made, requested);
}
