// Included inside the existing Force world-overlay owner.
namespace judgment_native = kja_forcepwr13::offence01;
namespace judgment_policy = kja_forcepwr13::castvis141;
inline unsigned collect_judgment(Slot* active, uint32_t now) {
    using namespace judgment_native;
    const auto& j = judgment_cast;
    const auto& cb = combat_stream.state;
    const judgment_policy::Scope current{GetCurrentProcessId(), cb.area_id,   cb.player_id,
                                         cb.host_epoch,         current_cast, j.scope.spell};
    if (!j.count || !judgment_policy::same_scope(j.scope, current)) return 0;
    const auto caster = physical_body(cb.player_id);
    if (!judgment_policy::same_body(j.caster, caster) || caster.hp <= 0) return 0;

    using kja_bhabil_classic::cable_node;
    Point source{};
    bool hand_ready = false;
    unsigned count = 0;
    for (unsigned i = 0; i < j.count; ++i) {
        const auto& candidate = j.candidates[i];
        const auto& permit = candidate.visual;
        if (!permit.serial || now - permit.born >= 410u) continue;
        if (!hand_ready) {
            float hand[3]{};
            if (!cable_node(cb.player_id, "lhand_g", hand) && !cable_node(cb.player_id, "lhand", hand)) return 0;
            source = {hand[0], hand[1], hand[2]};
            hand_ready = true;
        }
        const auto body = physical_body(permit.target);
        if (!judgment_policy::victim_current(candidate.body, body, permit.generation,
                                             listed_generation(cb, permit.target), permit.actor, candidate.lethal))
            continue;
        float chest[3]{};
        if (!cable_node(permit.target, "torsoUpr_g", chest) && !cable_node(permit.target, "torso_g", chest)) {
            // At the live victim only, the current physical Gob plus its measured body height covers models lacking the
            // humanoid nodes.
            if (body.hp <= 0 || !std::isfinite(candidate.height) || candidate.height <= 0.f) continue;
            if (!kja_holster01_native::world_pos(body.root, chest)) continue;
            chest[2] += .55f * candidate.height;
        }
        const Point destination{chest[0], chest[1], chest[2]};
        const auto delta = destination - source;
        if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z < .0001f) continue;
        const Slot slot{permit, {judgment, permit.born, source, destination, float(permit.payload - 16u)}};
        if (sample_ok(slot, now)) active[count++] = slot;
    }
    return count;
}
inline bool log_judgment(const Slot& slot) {
    auto& j = judgment_native::judgment_cast;
    for (unsigned i = 0; i < j.count; ++i) {
        auto& target = j.candidates[i];
        const auto& p = slot.permit;
        if (target.visual.serial != p.serial) continue;
        if (target.logged) return false;
        target.logged = true;
        const auto& a = slot.sample.a;
        const auto& b = slot.sample.b;
        log("CASTVIS141 judgment cast=%u serial=%u spell=%u target=%08x gen=%u dispatch_target=%08x lethal=%d hand=left from=%.3f,%.3f,%.3f to=%.3f,%.3f,%.3f",
            p.cast, p.serial, j.scope.spell, p.target, p.generation, j.direct, int(target.lethal), a.x, a.y, a.z, b.x,
            b.y, b.z);
        return true;
    }
    return false;
}
