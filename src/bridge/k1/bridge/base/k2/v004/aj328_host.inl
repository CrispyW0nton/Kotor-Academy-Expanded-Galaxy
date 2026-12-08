// Runs on the host game thread, inside aj308_observe.
struct TargetBody {
    aj328::Target key{};
    uintptr_t body = 0;
    uint64_t since = 0;
};
inline TargetBody targetBodies[aj328::maxTargets]{};
inline aj328::Spend spent;
inline void forgetVictim(uintptr_t body) {
    bool changed = false;
    for (unsigned i = 0; i < aj328::maxTargets; ++i)
        if (targetBodies[i].body == body) {
            targetBodies[i] = {};
            visuals.allowed[i] = {};
            changed = true;
        }
    if (changed && channel.data) aj328::publish(channel.data->host, visuals);
}
inline uint32_t peerSession() {
    kja_cb_ja p{};
    return combat_stream.mapping.data && kja_cb::read(combat_stream.mapping.data->ja, p) &&
                   kja_cb::fresh(p.qpc, kja_cb::now(), kja_cb::frequency())
               ? p.producer_session
               : 0;
}
inline bool eligible(uintptr_t srv, uintptr_t body, uint32_t id, const aj308::Creation& r) {
    if (!srv || !body || !aj308::object(id) || id == r.actor || id == r.caster.id || get<uint32_t>(body, 4) != id ||
        get<uint32_t>(body, 0x90) != r.caster.area || kja_cb_native::hp(body) <= 0 ||
        !kja_companion_native::party_manager() || kja_companion_native::member(id))
        return false;
    for (int i = 0; i < 3; ++i)
        if (kja_companion_native::member_raw(i) == id) return false;
    auto vt = get<uintptr_t>(body, 0);
    auto object = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(get<uintptr_t>(vt, 0x10))(body);
    return object && !get<uint32_t>(object, 0xfc) && kja_cb_native::is_enemy(srv, id, r.caster.id);
}
inline void collect(const aj308::Creation& r) {
    static_assert(KJA_CB_ENTITIES == aj328::maxTargets, "same census size");
    const auto& s = combat_stream.state;
    auto srv = kja_cb_native::server();
    auto now = kja_cb::now();
    visuals.incoming[0] = visuals.incoming[1] = 0;
    TargetBody next[aj328::maxTargets]{};
    for (unsigned i = 0; i < aj328::maxTargets; ++i) {
        visuals.allowed[i] = {};
        if (i >= s.entity_count) continue;
        const auto& e = s.entities[i];
        if (!kja_cb::valid(e) || (e.flags & kja_companion::Party)) continue;
        auto b = kja_cb_native::creature(srv, e.object_id);
        if (!eligible(srv, b, e.object_id, r)) continue;
        next[i] = {{e.object_id, e.generation}, b, now};
        for (const auto& old : targetBodies)
            if (old.key.id == e.object_id && old.key.generation == e.generation && old.body == b) {
                next[i].since = old.since;
                break;
            }
        visuals.allowed[i] = next[i].key;
        if (kja_cb_native::is_enemy(srv, r.caster.id, e.object_id)) visuals.incoming[i / 32] |= 1u << (i % 32);
    }
    std::memcpy(targetBodies, next, sizeof(next));
}
inline bool validateClaim(aj328::Claim& hit, aj328::Stage stage, uintptr_t attacker, uintptr_t victim) {
    __try {
        auto c = context(hit.caster);
        auto* r = observations.match(c, hit.ticket);
        const auto& h = combat_stream.state;
        if (!r || !r->bound() || !r->armed || !boundaryInstalled || !channel.data || h.player_id != c.id ||
            hit.epoch != c.world || !combat_stream.current_identity() || kja_heal01::creature(r->actor) != r->body ||
            get<uint32_t>(r->body, 4) != r->actor || get<uint32_t>(r->body, 0x90) != c.area ||
            get<int>(r->body, 0xec) != 0 || kja_cb_native::hp(r->body) <= 0 || kja_cb_native::hp(c.body) <= 0)
            return false;
        const auto& row = visuals.rows[r - observations.rows];
        aj328::Echo echo{};
        auto now = GetTickCount();
        if (row.actor != r->actor || row.ticket != r->ticket || !aj328::current(row, hit.session, c.world, c.id, now) ||
            !aj328::read(channel.data->peer, echo) || !aj328::matches(row, echo) || echo.alive != 1 ||
            now - echo.stamp > 700 || peerSession() != hit.session)
            return false;
        const auto* e = kja_npc_core::snapshot_entity(h, hit.target);
        if (!e || e->generation != hit.generation || !kja_cb::valid(*e) || (e->flags & kja_companion::Party))
            return false;
        auto srv = kja_cb_native::server();
        auto b = kja_cb_native::creature(srv, hit.target);
        if (!eligible(srv, b, hit.target, *r) || (attacker && c.body != attacker) || (victim && b != victim) ||
            (hit.victim && hit.victim != b))
            return false;
        bool current = false;
        for (const auto& t : targetBodies)
            if (t.key.id == hit.target && t.key.generation == hit.generation && t.body == b && hit.qpc >= t.since) {
                current = true;
                break;
            }
        if (!current) return false;
        hit.victim = b;
        if (stage == aj328::dispatch || stage == aj328::effect)
            return spent.ticket == hit.ticket && spent.high == hit.token;
        return spent.accept(hit.ticket, hit.token, stage == aj328::spend);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
