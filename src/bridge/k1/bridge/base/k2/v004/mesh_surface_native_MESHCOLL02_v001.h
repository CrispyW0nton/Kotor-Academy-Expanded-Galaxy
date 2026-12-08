#pragma once
//  GPL-2.0-only. Included AFTER creature_bridge in the compiled x86 root.
#include "kja_mesh_surface_wire_MESHCOLL02_v001.h"
namespace kja_ms_native {
namespace A = kja_mesh_native;
namespace W = kja_ms_wire;
inline W::Mapping map;
inline bool foot_support = true, route_keep = true, camera_escape = true;
inline W::Peer peer{};
inline W::Config config{};
struct Selected {
    uint32_t id = 0, gen = 0, owner = 0, last = 0, topology = 0, acked = 0, wait_serial = 0;
    uint64_t hash = 0, sent = 0, acked_at = 0;
    float radius = 0, height = 0;
    uintptr_t native_client = 0;
};
inline Selected selected[W::Actors];
inline uint64_t cookie = 0, log_at = 0, copy_ticks = 0, capture_ticks = 0, frame_capture = 0;
inline uint32_t sequence = 0, frames = 0, published = 0, refused = 0, waiting = 0, peer_session = 0;
struct LogRate {
    std::string reason;
    uint32_t id = 0;
    uint64_t next = 0;
};
inline LogRate rates[64];
inline W::Sample scratch{};
inline void fallback(const char* why, uint32_t id) {
    if (!id) {
        for (const auto& pick : selected)
            if (pick.id) {
                id = pick.id;
                break;
            }
    }
    if (!id) return;
    ++refused;
    const auto now = W::now();
    LogRate* free = nullptr;
    for (auto& r : rates) {
        if (r.reason == why && r.id == id) {
            if (now < r.next) return;
            r.next = now + W::frequency();
            if (A::diag) A::diag("MESHCOLL01 fallback v003 side=K2 target=%08x reason=%s", id, why);
            return;
        }
        if (r.reason.empty() || now >= r.next) free = &r;
    }
    if (!free) return;
    free->reason = why;
    free->id = id;
    free->next = now + W::frequency();
    if (A::diag) A::diag("MESHCOLL01 fallback v003 side=K2 target=%08x reason=%s", id, why);
}
inline uint32_t option_flags() {
    return (foot_support ? W::FootSupport : 0u) | (route_keep ? W::RouteKeep : 0u) |
           (camera_escape ? W::CameraEscape : 0u);
}
inline void configure() {
    cookie = W::now() ^ (uint64_t(GetCurrentProcessId()) << 32);
    if (!cookie) cookie = 1;
    const bool opened =
        A::enabled && A::native_ok && (A::hits || A::requested_stand || A::requested_camera) && map.open(true);
    if (opened) {
        config.cookie = cookie;
        config.qpc = W::now();
        config.flags = 0;
        W::write(map.data->config, config);
    }
    if (A::diag)
        A::diag(
            "MESHCOLL01 config v004 enabled=%d hits=%d stand_requested=%d camera_requested=%d stand_effective=%d camera_effective=%d stage=B native_ok=%d actors_cap=2 verts_cap=49152 tris_cap=32768 meshcoll_age_frames=%u meshcoll_enter=%u meshcoll_leave=%u hold_frames=%u capture_budget_ms=2 stream_bytes=%u ack=latest_wins identity=object_model agreement_hold_frames=%u carry_mps=120 carry_step_m=.10 carry_grace_ms=350 teleport_root_m=8 teleport_root_mps=60",
            int(A::enabled), int(A::hits), int(A::requested_stand), int(A::requested_camera),
            int(opened && A::requested_stand), int(opened && A::requested_camera), int(A::native_ok),
            A::mesh_policy.age_frames, A::mesh_policy.enter, A::mesh_policy.leave,
            A::mesh_policy.age_frames + A::mesh_policy.leave, unsigned(sizeof(W::Shared)), A::mesh_policy.age_frames);
}
inline void meshcolle_config_line() {
    if (A::diag)
        A::diag(
            "MESHCOLLE config v001 foot_support=%d route_keep=%d camera_escape=%d retire_frames=6 contact_grace_ms=200 contact_xy_m=.25 contact_z_m=.20 slope=.7",
            int(foot_support), int(route_keep), int(camera_escape));
}
inline void invalidate(unsigned i, bool hard = false) {
    selected[i] = Selected{};
    if (!map.data) return;
    memset(&scratch, 0, offsetof(W::Sample, vertices));
    scratch.cookie = cookie;
    scratch.qpc = W::now();
    scratch.epoch = config.epoch;
    scratch.area = config.area;
    scratch.serial = ++sequence;
    scratch.flags = hard ? W::HardRetire : 0u;
    W::write(map.data->actors[i], scratch);
}
inline void publish(unsigned slot) {
    if (!map.data || !(config.flags & W::Enabled)) return;
    auto& pick = selected[slot];
    if (!pick.id) return;
    A::Actor* actor = nullptr;
    for (auto& a : A::actors)
        if (a.id == pick.id && a.generation == pick.gen) actor = &a;
    if (!actor) {
        fallback("actor_capacity", pick.id);
        return;
    }
    const auto t = W::now(), f = W::frequency();
    const bool peer_ok =
        peer.cookie == cookie && (peer.epoch == config.epoch || A::meshcollf) && peer.area == config.area &&
        peer.session &&
        kja_mc3::fresh(peer.qpc, t, f, A::mesh_slow_us(), A::mesh_policy.age_frames + A::mesh_policy.leave);
    if (!peer_ok) {
        fallback("missing_or_stale_ack_session", pick.id);
        return;
    }
    if (!kja_mc3::publish_after_ack_loss()) return; // same producer rule exercised by host replay
    const auto ack = peer.ack[slot];
    if (pick.last && ack.serial && int32_t(pick.last - ack.serial) >= 0 && ack.serial != pick.acked) {
        pick.acked = ack.serial;
        pick.acked_at = t;
    }
    if (!pick.acked_at) pick.acked_at = t;
    if (pick.last && ack.serial != pick.last && (!A::meshcollf || pick.wait_serial != pick.last)) {
        pick.wait_serial = pick.last;
        ++waiting;
        if (t >= pick.acked_at && t - pick.acked_at > A::mesh_age_ticks())
            fallback("ack_lag_frames_publish_continues", pick.id);
    }
    if (pick.last && peer.ack[slot].status == W::Refused)
        fallback(kja_mc3::reason(kja_mc3::Reason(peer.ack[slot].reason)), pick.id);
    uint32_t stamp = 0, verts = 0, tris = 0;
    uint64_t oldest = t;
    for (auto& c : actor->parts)
        if (c.gob) {
            if (!c.ready || !c.asset || !kja_mc3::fresh(c.qpc, t, f, A::mesh_slow_us(), A::mesh_policy.age_frames)) {
                fallback(c.failure.empty() ? "no_fresh_native_draw" : c.failure.c_str(), pick.id);
                return;
            }
            if (c.model != A::field<uintptr_t>(c.gob, 0x84) || c.root != A::field<uintptr_t>(c.gob, 0x98)) {
                fallback("model_identity_changed", pick.id);
                return;
            }
            if (stamp && stamp != c.stamp) {
                fallback("component_frame_mismatch", pick.id);
                return;
            }
            stamp = c.stamp;
            verts += uint32_t(c.surface.vertices.size());
            tris += uint32_t(c.surface.triangles.size());
            oldest = std::min(oldest, c.qpc);
        }
    if (!actor->parts[0].gob || !verts || !tris || verts > W::Vertices || tris > W::Triangles) {
        fallback("whole_actor_stream_geometry_cap", pick.id);
        return;
    }
    // Do not publish the same native pose twice as a fabricated motion sample.
    if (pick.last && map.data->actors[slot].native_frame == stamp) return;
    const auto begin = W::now();
    memset(&scratch, 0, offsetof(W::Sample, vertices));
    scratch.cookie = cookie;
    scratch.qpc = oldest;
    scratch.epoch = config.epoch;
    scratch.area = config.area;
    scratch.session = peer.session;
    scratch.frame_us = A::mesh_cadence.period();
    const auto root = actor->parts[0].origin;
    scratch.origin = {root.x, root.y, root.z};
    scratch.id = pick.id;
    scratch.generation = pick.gen;
    scratch.owner = pick.owner;
    scratch.native_frame = stamp;
    scratch.flags = W::Ready;
    uint32_t model_token = 2166136261u;
    for (const auto& c : actor->parts)
        if (c.gob && c.asset) {
            for (unsigned char ch : c.asset->name) model_token = (model_token ^ ch) * 16777619u;
            model_token = (model_token ^ 0xffu) * 16777619u;
        }
    scratch.model = model_token ? model_token : 1;
    uint64_t hash = 1469598103934665603ull;
    auto mix = [&](uint64_t x) { hash = (hash ^ x) * 1099511628211ull; };
    for (auto& c : actor->parts)
        if (c.gob) {
            const uint32_t base = scratch.verts;
            mix(c.model);
            mix(c.root);
            mix(c.asset->root_node);
            for (const auto p : c.surface.vertices) scratch.vertices[scratch.verts++] = {p.x, p.y, p.z};
            for (const auto& tri : c.surface.triangles) {
                mix(tri.a);
                mix(tri.b);
                mix(tri.c);
                mix(tri.node);
                scratch.triangles[scratch.tris++] = {base + tri.a, base + tri.b, base + tri.c, tri.node};
            }
        }
    mix(verts);
    mix(tris);
    if (hash != pick.hash) {
        pick.hash = hash;
        if (!++pick.topology) ++pick.topology;
    }
    scratch.topology = pick.topology;
    scratch.serial = ++sequence;
    if (!scratch.serial) scratch.serial = ++sequence;
    W::write(map.data->actors[slot], scratch);
    pick.last = scratch.serial;
    pick.sent = t;
    ++published;
    copy_ticks += W::now() - begin;
}
inline void frame_impl(const kja_cb_k2& host) {
    // Combat proposals omit the player and may omit allied beasts. Add only current creature grants to the LOCAL
    // cache-maintenance identity view; the real combat packet and all contact/d20 validation stay untouched.
    kja_cb_k2 cache_host = host;
    for (const auto& x : kja_cr02_bridge::layer.s)
        if (x.st == kja_cr02_native::St::Armed) {
            bool found = false;
            for (unsigned j = 0; j < cache_host.entity_count && j < KJA_CB_ENTITIES; ++j)
                if (cache_host.entities[j].object_id == x.id && cache_host.entities[j].generation == x.generation)
                    found = true;
            if (!found && cache_host.entity_count < KJA_CB_ENTITIES) {
                auto& e = cache_host.entities[cache_host.entity_count++];
                e = {};
                e.object_id = x.id;
                e.generation = x.generation;
            }
        }
    auto& native_layer = kja_cr02_bridge::layer;
    for (auto& pick : selected)
        if (pick.id) {
            kja_cr02_native::Facts facts{};
            if (!native_layer.ops.facts || !native_layer.ops.facts(native_layer.ops.ctx, pick.id, facts) ||
                !facts.valid || facts.hp <= 0 || facts.area != host.area_id || A::client(pick.id) != pick.native_client)
                continue;
            bool found = false;
            for (unsigned j = 0; j < cache_host.entity_count && j < KJA_CB_ENTITIES; ++j)
                if (cache_host.entities[j].object_id == pick.id) {
                    found = true;
                    // Combat generations change when a hostile becomes an ally. The same living native client is still the same
                    // surface. Refresh metadata before A::frame / acquire; never change the real combat packet or its receipt
                    // validation.
                    if (kja_enemy::ride02 && pick.gen != cache_host.entities[j].generation) {
                        if (A::diag)
                            A::diag("RIDE02 physical_rebind target=%08x old_gen=%u gen=%u native_client=matched",
                                    pick.id, pick.gen, cache_host.entities[j].generation);
                        pick.gen = cache_host.entities[j].generation;
                    }
                }
            if (!found && cache_host.entity_count < KJA_CB_ENTITIES) {
                auto& e = cache_host.entities[cache_host.entity_count++];
                e = {};
                e.object_id = pick.id;
                e.generation = pick.gen;
            }
        }
    // This is physical object lifetime, independent of the combat epoch. Exact native client, life, area,
    // Gob/model/root checks remain below.
    auto& physical_layer = kja_cr02_bridge::layer;
    bool physical_selected = false;
    for (unsigned i = 0; i < W::Actors; ++i) {
        A::physical_ids[i] = selected[i].id;
        physical_selected = physical_selected || selected[i].id != 0;
    }
    A::physical_hold = A::meshcollf && physical_selected && route_keep && A::enabled && A::native_ok &&
                       physical_layer.enabled && host.area_id == physical_layer.area;
    A::frame(cache_host);
    frame_capture = 0;
    if (!map.data) return;
    auto& layer = kja_cr02_bridge::layer;
    const bool usable = A::enabled && A::native_ok && !A::suspended && layer.enabled && !layer.paused &&
                        host.area_id == layer.area && (host.flags & KJA_CB_ENABLED);
    // AI epochs/GUI suspension do not retire physical object/model selection. A::frame still owns combat scope,
    // receipts and exact contact validation.
    const bool pause_hold = route_keep && A::enabled && A::native_ok && layer.enabled && host.area_id == layer.area &&
                            (layer.paused || A::suspended || !(host.flags & KJA_CB_ENABLED));
    if (config.area != host.area_id || (!route_keep && (config.epoch != host.host_epoch || !usable)) ||
        (!usable && !pause_hold)) {
        for (unsigned i = 0; i < W::Actors; ++i)
            if (selected[i].id) invalidate(i, true);
    }
    config.epoch = host.host_epoch;
    config.area = host.area_id;
    config.qpc = W::now();
    config.cookie = cookie;
    config.frame_us = A::mesh_cadence.period();
    config.age_frames = A::mesh_policy.age_frames;
    config.enter = A::mesh_policy.enter;
    config.leave = A::mesh_policy.leave;
    config.flags = option_flags() | (usable ? (W::Enabled | (A::requested_stand ? W::Stand | W::Carry : 0u) |
                                               (A::requested_camera ? W::Camera : 0u) | (A::hits ? W::Hit : 0u))
                                            : (pause_hold ? W::Paused : 0u));
    W::write(map.data->config, config);
    if (!(config.flags & W::Enabled)) return;
    W::Peer next{};
    if (W::read(map.data->peer, next)) peer = next;
    if (peer.cookie == cookie && peer.session && peer.session != peer_session) {
        peer_session = peer.session;
        for (unsigned i = 0; i < W::Actors; ++i)
            if (selected[i].id) {
                selected[i].last = 0;
                selected[i].sent = 0;
                selected[i].acked = 0;
                selected[i].acked_at = 0;
            }
    }
    if (peer.cookie == cookie && peer.session) A::mesh_peer_us = peer.frame_us;
    const bool peer_ok = peer.cookie == cookie && (peer.epoch == config.epoch || A::meshcollf) &&
                         peer.area == config.area &&
                         kja_mc3::fresh(peer.qpc, config.qpc, W::frequency(), A::mesh_slow_us(),
                                        A::mesh_policy.age_frames + A::mesh_policy.leave);
    kja_cr02_native::Facts player{};
    if (!layer.ops.facts || !layer.ops.facts(layer.ops.ctx, host.player_id, player) || !player.valid) {
        fallback("no_player_position", 0);
        return;
    }
    struct Candidate {
        uint32_t id, gen, owner;
        float radius, height, score;
        uintptr_t cc;
    };
    Candidate candidates[KJA_CR_SLOTS + W::Actors]{};
    unsigned n = 0;
    auto candidate = [&](uint32_t id, uint32_t gen, uint32_t owner, float radius, float height, uintptr_t expected) {
        for (unsigned j = 0; j < n; ++j)
            if (candidates[j].id == id) return;
        kja_cr02_native::Facts facts{};
        const auto cc = A::client(id);
        if (!cc || (expected && cc != expected) || !layer.ops.facts(layer.ops.ctx, id, facts) || !facts.valid ||
            facts.hp <= 0 || facts.area != host.area_id)
            return;
        const float dx = facts.feet.x - player.feet.x, dy = facts.feet.y - player.feet.y,
                    dz = player.feet.z - facts.feet.z;
        const bool on = peer_ok && peer.support_id == id;
        if (!on && (dx * dx + dy * dy > (radius + 10) * (radius + 10) || dz < -5 || dz > height + 8)) return;
        candidates[n++] = {id, gen, owner, radius, height, on ? -1.f : dx * dx + dy * dy, cc};
    };
    for (int i = 0; i < int(KJA_CR_SLOTS); ++i) {
        const auto& x = layer.s[i];
        if (x.st != kja_cr02_native::St::Armed || x.cr < 0 || !layer.T.cr[size_t(x.cr)].rider_large() ||
            (x.status & KJA_CR_ST_DEAD))
            continue;
        const auto& cr = layer.T.cr[size_t(x.cr)];
        candidate(x.id, x.generation, x.owner_epoch, cr.hull_r, cr.hull_h, 0);
    }
    for (const auto& pick : selected)
        if (pick.id) candidate(pick.id, pick.gen, pick.owner, pick.radius, pick.height, pick.native_client);
    std::sort(candidates, candidates + n, [](const Candidate& a, const Candidate& b) { return a.score < b.score; });
    uint32_t ids[W::Actors]{};
    for (unsigned i = 0; i < std::min(n, W::Actors); ++i) ids[i] = candidates[i].id;
    for (unsigned i = 0; i < W::Actors; ++i)
        if (selected[i].id && std::find(ids, ids + W::Actors, selected[i].id) == ids + W::Actors) {
            kja_cr02_native::Facts f{};
            const bool got = layer.ops.facts(layer.ops.ctx, selected[i].id, f);
            const bool hard = !got || !f.valid || f.hp <= 0 || f.area != host.area_id ||
                              A::client(selected[i].id) != selected[i].native_client;
            invalidate(i, hard);
        }
    for (unsigned k = 0; k < std::min(n, W::Actors); ++k) {
        const auto& x = candidates[k];
        unsigned i = 0;
        for (; i < W::Actors; ++i)
            if (selected[i].id == x.id) break;
        if (i == W::Actors)
            for (i = 0; i < W::Actors && selected[i].id; ++i) {}
        if (i == W::Actors) continue;
        auto& pick = selected[i];
        if (pick.id != x.id || pick.native_client != x.cc) {
            invalidate(i, true);
            pick.id = x.id;
            pick.native_client = x.cc;
        }
        pick.gen = x.gen;
        pick.owner = x.owner;
        pick.radius = x.radius;
        pick.height = x.height;
        kja_cb_event request{};
        request.target = x.id;
        request.target_generation = x.gen;
        if (!A::acquire(cache_host, request)) fallback("actor_capacity", x.id);
        publish(i);
    }
    if (n > W::Actors) fallback("near_actor_cap", candidates[W::Actors].id);
    if (++frames >= 600) {
        if (A::diag)
            A::diag(
                "MESHCOLL01 cost v003 side=K2 frames=%u capture_ms_per_frame=%.4f stream_ms_per_frame=%.4f published=%u ack_wait=%u fallback=%u frame_capture_budget_ms=2 tris_per_actor_cap=32768",
                frames, double(capture_ticks) * 1000 / W::frequency() / frames,
                double(copy_ticks) * 1000 / W::frequency() / frames, published, waiting, refused);
        frames = published = waiting = refused = 0;
        capture_ticks = copy_ticks = 0;
    }
}
inline void frame(const kja_cb_k2& host) {
    __try {
        frame_impl(host);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        config.flags = 0;
        if (map.data) W::write(map.data->config, config);
        fallback("native_stream_fault", 0);
    }
}
inline void capture(uintptr_t gob) {
    bool chosen = false;
    for (const auto& pick : selected)
        for (const auto& a : A::actors)
            if (pick.id && pick.id == a.id)
                for (const auto& c : a.parts)
                    if (c.gob == gob) chosen = true;
    // Count-bounded work plus a cooperative wall-time admission check. An individual native call cannot be preempted:
    // log its overrun honestly.
    if (chosen && frame_capture >= W::frequency() / 500) {
        fallback("capture_budget_2ms", 0);
        return;
    }
    const auto begin = W::now();
    A::capture(gob);
    const auto elapsed = W::now() - begin;
    if (chosen) {
        frame_capture += elapsed;
        capture_ticks += elapsed;
        if (frame_capture > W::frequency() / 500) fallback("capture_budget_overrun_2ms", 0);
        for (unsigned i = 0; i < W::Actors; ++i) publish(i);
    }
}
}
