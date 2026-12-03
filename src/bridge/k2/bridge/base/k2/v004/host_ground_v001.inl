// The ordinary status reader stays dominant-only. This exception needs the exact
// pre-press native knockdown, same native actor and same acknowledged NPC seat.
inline bool dominion_ground_sample(unsigned i, const kja_npc_grant& g,
                                   const kja_grasp241::Candidate& candidate, Applied& effect,
                                   bool accepting) {
    auto& rt = kja_enemy::runtime;
    const auto actor = kja_enemy_native::creature(g.object_id);
    if (!candidate.knockdown || candidate.rebind.retired || candidate.slot != int(i) ||
        candidate.owner != g.owner_epoch || kja_companion::ally(g) || !rt.frame_ok ||
        !kja_enemy_ownership::seat_live(g, rt.slot[i].status, g.object_id, g.generation,
                                       kja_npc::now(), kja_npc::frequency())) return false;
    kja_enemy_native::Facts facts{};
    if (!kja_enemy_native::facts(g.object_id, facts, false) ||
        !dominion_lease_identity(candidate, actor, facts)) return false;
    const auto mask = rt.read_effects(actor);
    const bool down = (mask & KJA_NPC_E_KNOCKDOWN) != 0;
    if ((accepting && !down) || (mask & (DominionHardEffects & ~KJA_NPC_E_KNOCKDOWN))) return false;
    GroundEffects ground{};
    Applied sampled{};
    if (!read_applied(actor, sampled, true, &ground) || !ground.knock.matches(candidate.knockdown, down) ||
        (ground.dominant != 0 && ground.dominant != 7) ||
        !sampled.valid || sampled.ambiguous || sampled.status != 7 || !candidate.fresh(sampled.id)) return false;
    effect = sampled;
    return true;
}

inline bool dominion_ground_grant(const Grant& grant) {
    return grant.spell == 32 && grant.status == 7 && grant.values.reserved[1] == GripCtrlView &&
        (grant.values.reserved[0] & kja_dominion_ground::GroundLift) != 0;
}

inline bool dominion_ground_active(unsigned i, const kja_npc_grant& g, Applied& effect) {
    const auto* candidate = dominion_candidates.find(g.object_id, g.generation);
    return candidate && cast_input_matches() &&
        dominion_ground_sample(i, g, *candidate, effect, false);
}
