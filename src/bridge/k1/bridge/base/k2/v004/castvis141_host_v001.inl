// Included inside the native offence owner. All retained addresses are identity tokens only. Every use re-resolves the
// current native creature and Gob.
using castvis141::Body;
using castvis141::Scope;
using forcevisible139::Permit;
struct JudgmentCandidate {
    Body body;
    uint32_t id, generation;
    float height;
    uint64_t prior[16];
    unsigned prior_count;
    Permit visual;
    bool lethal, logged;
};
struct JudgmentCast {
    Scope scope;
    Body caster;
    uint32_t direct;
    JudgmentCandidate candidates[KJA_CB_ENTITIES];
    unsigned count;
};
inline JudgmentCast judgment_cast{};

inline Body physical_body(uint32_t id) {
    __try {
        const auto c = kja_enemy_native::creature(id);
        if (!c) return {};
        using kja_cb_native::field;
        const auto gob = kja_enemy_native::gob_of(kja_enemy_native::client_creature(c));
        return {c,
                gob,
                gob ? field<uintptr_t>(gob, 0x98) : 0,
                field<uint32_t>(c, 0x90),
                field<uint32_t>(c, 0x184),
                kja_cb_native::hp(c)};
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}
inline uint32_t listed_generation(const kja_cb_k2& cb, uint32_t id) {
    for (unsigned i = 0; i < cb.entity_count && i < KJA_CB_ENTITIES; ++i)
        if (cb.entities[i].object_id == id) return cb.entities[i].generation;
    return 0;
}

inline unsigned judgment_rank(unsigned spell) {
    if (match(spell, 1302) != kjfp::judge) return 0;
    for (unsigned i = 0; i < rows.size(); ++i)
        if (rows[i] == spell && rules[i].kind == kjfp::judge) {
            const auto label = rules[i].label;
            return unsigned(label[strlen(label) - 1] - '0');
        }
    return 0;
}

// The wheel has queued the exact native target. Capture prior marker IDs before the native action reaches its impact
// script, including on a hard lock.
inline void remember_judgment(uint32_t cast, uint32_t spell, const kja_cb_k2& cb) {
    judgment_cast.count = 0;
    if (!resolved) resolve();
    const auto& dispatch = forcevisible139::dispatch_target;
    const unsigned rank = judgment_rank(spell);
    if (!rank || !dispatch.generation || dispatch.cast != cast || dispatch.epoch != cb.host_epoch ||
        dispatch.area != cb.area_id || dispatch.actor != cb.player_id)
        return;
    auto& j = judgment_cast;
    j.scope = {GetCurrentProcessId(), cb.area_id, cb.player_id, cb.host_epoch, cast, spell};
    j.direct = dispatch.target;
    j.caster = physical_body(cb.player_id);
    if (!j.caster.root || j.caster.hp <= 0 || j.caster.area != cb.area_id) return;
    const auto server = kja_cb_native::server();
    if (!server || !live_actor(server, j.direct)) return;
    for (unsigned i = 0; i < cb.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& a = cb.entities[i];
        if (!kja_cb::valid(a) || (rank == 1 && a.object_id != j.direct) || !live_actor(server, a.object_id)) continue;
        const auto native = physical_body(a.object_id);
        if (!native.root || native.hp <= 0 || native.area != cb.area_id) continue;
        auto& candidate = j.candidates[j.count++];
        candidate = {};
        candidate.body = native;
        candidate.id = a.object_id;
        candidate.generation = a.generation;
        candidate.height = a.height;
        Marker before[16]{};
        candidate.prior_count = markers(native.creature, cb.player_id, spell, before);
        for (unsigned k = 0; k < candidate.prior_count; ++k) candidate.prior[k] = before[k].effect;
    }
}

inline void observe_judgment(const kjfp::State& wire, const kja_cb_k2& cb) {
    auto& j = judgment_cast;
    const Scope current{wire.pid, wire.area, wire.player, cb.host_epoch, wire.cast, wire.castrow};
    if (!j.count || !castvis141::same_scope(j.scope, current)) return;
    const auto caster = physical_body(wire.player);
    if (!castvis141::same_body(j.caster, caster) || caster.hp <= 0) return;
    const unsigned payload = 16u + judgment_rank(wire.castrow);
    for (unsigned i = 0; i < j.count; ++i) {
        auto& target = j.candidates[i];
        if (target.visual.serial || !castvis141::marked_target(j.direct, target.id, payload)) continue;
        const auto body = physical_body(target.id);
        if (!castvis141::victim_current(target.body, body, target.generation, listed_generation(cb, target.id),
                                        wire.player, true))
            continue;
        Marker list[16]{};
        const unsigned count = markers(body.creature, wire.player, wire.castrow, list);
        for (unsigned k = 0; k < count; ++k) {
            const auto& m = list[k];
            if (m.kind != kjfp::judge || m.value != payload || seen_effect(m.effect) ||
                !castvis141::new_marker(m.effect, target.prior, target.prior_count))
                continue;
            if (!post_request(wire, target.id, target.generation, m, &target.visual)) return;
            target.lethal = body.hp <= 0;
            seen[seen_next++ % 256] = m.effect;
            ++sent;
            if (logger)
                logger("FORCEFIX01 phase=native_authorized cast=%u target=%08x gen=%u spell=%u kind=%u payload=%u",
                       unsigned(wire.cast), target.id, target.generation, unsigned(wire.castrow), m.kind, m.value);
            break;
        }
    }
}
