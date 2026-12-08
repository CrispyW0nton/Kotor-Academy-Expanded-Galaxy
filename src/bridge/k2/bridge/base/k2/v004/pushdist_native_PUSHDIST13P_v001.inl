//  GPL-2.0-only. Included inside kja_forcepwr13 after host/logger declarations.
inline bool pushdist = true;
inline unsigned pushdist_accept = 0, pushdist_block = 0, pushdist_land = 0;
inline uint64_t pushdist_last_effect[8]{};
inline uint32_t pushdist_key_epoch[8]{}, pushdist_key_id[8]{}, pushdist_key_gen[8]{}, pushdist_key_owner[8]{};
inline bool pushdist_launched[8]{};
inline bool pushdist_saw_air[8]{}, pushdist_done[8]{};
// Match the physical JA radius only while the exact seat advertises that hull.
inline float pushdist_hull50_radius(const kja_cb_entity& body, float fallback) {
    const unsigned cm = (body.flags >> KJA_CB_CREATUREHULL50_SHIFT) & 0xffu;
    if (cm < KJA_CB_CREATUREHULL50_MIN_CM || cm > KJA_CB_CREATUREHULL50_MAX_CM) return fallback;
    const auto& rt = kja_enemy::runtime;
    for (unsigned i = 0; i < KJA_NPC_SLOTS; ++i) {
        const auto& seat = rt.owner.slot[i];
        const auto& npc = rt.slot[i];
        if (seat.state == KJA_NPC_OWNED && seat.object_id == body.object_id &&
            npc.grant.generation == body.generation && npc.active_echo && npc.status.owner_epoch == seat.owner_epoch &&
            (npc.status.flags & KJA_NPC_S_CREATUREHULL50))
            return float(cm) * .01f;
    }
    return fallback;
}
inline float pushdist_radius(uint32_t id) {
    const auto& cb = kja_enemy::runtime.combat_context;
    for (unsigned i = 0; i < cb.entity_count && i < KJA_CB_ENTITIES; ++i)
        if (cb.entities[i].object_id == id)
            return pushdist_hull50_radius(cb.entities[i], std::max(.35f, std::min(4.f, cb.entities[i].radius)));
    return .5f;
}
struct PushDistEnv {
    uint32_t id;
    float height = 1.8f;
    explicit PushDistEnv(uint32_t victim) : id(victim) {
        const auto& cb = kja_enemy::runtime.combat_context;
        for (unsigned i = 0; i < cb.entity_count && i < KJA_CB_ENTITIES; ++i)
            if (cb.entities[i].object_id == id) {
                height = cb.entities[i].height;
                break;
            }
    }
    bool floor(kja_push13::V p, float& z) { return kja_enemy_native::walk_height(id, {p.x, p.y, p.z}, z); }
    bool free(kja_push13::V p, float radius) {
        const auto& cb = kja_enemy::runtime.combat_context;
        if (!kja_push13::finite(p) || !std::isfinite(radius) || radius <= 0 || !std::isfinite(height) || height <= 0)
            return false;
        for (unsigned j = 0; j < cb.entity_count && j < KJA_CB_ENTITIES; ++j) {
            const auto& b = cb.entities[j];
            if (b.object_id == id) continue;
            if (!kja_cb::finite(b.feet) || !std::isfinite(b.radius) || b.radius < 0 || !std::isfinite(b.height) ||
                b.height <= 0)
                return false;
            const float dx = p.x - b.feet.x, dy = p.y - b.feet.y,
                        rr = radius + pushdist_hull50_radius(b, b.radius) + .08f;
            if (dx * dx + dy * dy < rr * rr && p.z < b.feet.z + b.height && p.z + height > b.feet.z) return false;
        }
        if (id != cb.player_id) {
            kja_enemy_native::Facts pf{};
            if (!kja_enemy_native::facts(cb.player_id, pf, false) || !pf.valid) return false;
            const float dx = p.x - pf.feet.x, dy = p.y - pf.feet.y;
            if (dx * dx + dy * dy < (radius + .58f) * (radius + .58f) && std::fabs(p.z - pf.feet.z) < height)
                return false;
        }
        return true;
    }
};
inline void pushdist_corridor(Record& r, const kja_enemy_native::Facts& dst, float separation) {
    r.separation_m = separation;
    const float n = std::sqrt(r.direction[0] * r.direction[0] + r.direction[1] * r.direction[1]);
    if (!(n > .0001f)) return;
    PushDistEnv env{r.target};
    const kja_push13::V start{dst.feet.x, dst.feet.y, dst.feet.z};
    if (!kja_push13::corridor(r.corridor, start, {r.direction[0] / n, r.direction[1] / n, 0}, pushdist_radius(r.target),
                              env))
        r.corridor = {};
    if (logger)
        logger("PUSHDIST13P admitted victim=%08x power=%u walk_samples=%u safe_m=%.3f", r.target, r.kind,
               r.corridor.count, double(r.corridor.count ? float(r.corridor.count - 1) * kja_push13::Spacing : 0.f));
}
// Called BEFORE either player's or NPC's normal server/client/Gob transport. Does not widen ENEMY01's 3m/frame gate.
// Native SetPosition only on a checked, grounded endpoint.
inline bool pushdist_transport(uint32_t id, kja_vec3& feet, bool ground, float yaw) {
    if (!pushdist || !host.enabled) return true;
    const auto now = kja_npc::now(), freq = kja_npc::frequency();
    for (unsigned i = 0; i < 8; ++i) {
        auto& r = host.records[i];
        if (r.target != id || !r.effect || !freq || r.qpc > now) continue;
        auto& rt = kja_enemy::runtime;
        if (host.epoch != rt.out.host_epoch || host.area != rt.area || host.player != rt.player) return true;
        if (i < 7 && (rt.owner.slot[i].object_id != r.target || rt.owner.slot[i].owner_epoch != r.owner ||
                      rt.slot[i].grant.generation != r.generation))
            return true;
        if (i == 7 && (r.target != rt.player || r.generation != host.epoch || r.owner != host.epoch)) return true;
        if (pushdist_last_effect[i] != r.effect || pushdist_key_epoch[i] != host.epoch ||
            pushdist_key_id[i] != r.target || pushdist_key_gen[i] != r.generation || pushdist_key_owner[i] != r.owner) {
            pushdist_last_effect[i] = r.effect;
            pushdist_key_epoch[i] = host.epoch;
            pushdist_key_id[i] = r.target;
            pushdist_key_gen[i] = r.generation;
            pushdist_key_owner[i] = r.owner;
            pushdist_launched[i] = pushdist_saw_air[i] = pushdist_done[i] = false;
        }
        if (pushdist_done[i]) return true;
        Landing landed{};
        const bool reported = read_landing(mapping.data, i, landed) && landed.epoch == host.epoch &&
                              landed.id == r.target && landed.gen == r.generation && landed.owner == r.owner &&
                              landed.effect == r.effect && landed.phase >= 1 && landed.phase <= 2;
        if (reported) pushdist_launched[i] = true;
        if (!pushdist_launched[i] && !reported && now - r.qpc > freq * 600 / 1000)
            return true;                    // never-launched receipt, not an active flight timeout
        if (!r.corridor.count) return true; // no throw was admitted; leave the K2 knockdown at its original position
        float z = 0;
        PushDistEnv env{id};
        const kja_push13::V p{feet.x, feet.y, feet.z};
        const bool ok = kja_push13::support(r.corridor, p, z) && env.floor(p, z) && env.free(p, pushdist_radius(id)) &&
                        feet.z >= z - .12f;
        if (!ok) {
            if (!r.transport_stop && logger)
                logger("PUSHDIST13P transport victim=%08x accepted=0 reason=walkmesh_or_crowd", id);
            r.transport_stop = 1;
            ++pushdist_block;
            return false;
        }
        if (!ground) pushdist_saw_air[i] = true;
        if (ground && reported && landed.phase == 2 && std::fabs(feet.x - landed.feet[0]) < .05f &&
            std::fabs(feet.y - landed.feet[1]) < .05f && std::fabs(feet.z - landed.feet[2]) < .05f) {
            if (std::fabs(feet.z - z) > .15f) return false;
            kja_vec3 hint{feet.x, feet.y, z}, placed{};
            if (!kja_enemy_native::place(id, hint, yaw, false, placed)) return false;
            feet = placed;
            r.transport_landed = 1;
            pushdist_done[i] = true;
            ++pushdist_land;
            if (logger)
                logger(
                    "PUSHDIST13P transport victim=%08x accepted=1 landed=1 walkmesh_z=%.3f native=SetPosition effect=%llu spell=%u caster=%08x area=%08x epoch=%u gen=%u owner=%u travel_m=%.3f",
                    id, double(z), (unsigned long long)r.effect, r.kind == Wave ? wave_row : push_row, r.caster,
                    host.area, host.epoch, r.generation, r.owner,
                    double(std::hypot(placed.x - r.corridor.start.x, placed.y - r.corridor.start.y)));
        }
        ++pushdist_accept;
        return true;
    }
    return true;
}
