// Included in kja_grip_native after the scoped cast helpers.
namespace lease258 = kja_dominion_lease258;
inline bool (*dominion_lease_actor)(uintptr_t, uint32_t, bool) = nullptr;

inline bool dominion_lease_scope() {
    const auto& rt = kja_enemy::runtime;
    const auto& cb = rt.combat_context;
    return cast_proof.spell == 32 && cast_input_matches() && !failed && resolved && jka_grip && rt.live() &&
           rt.frame_ok && rt.peer_fresh && !rt.in.loading && !rt.in.scripted && rt.in.requested && rt.in.action &&
           !rt.in.gui && !rt.in.paused && rt.in.focus &&
           kja_enemy_ownership::peer_live(rt.peer, rt.seat_session02, out.host_epoch, kja_npc::now(),
                                          kja_npc::frequency()) &&
           cb.host_epoch == out.host_epoch && cb.area_id == out.area_id && cb.player_id == out.player_id &&
           kja_cb::fresh(cb.qpc, kja_npc::now(), kja_npc::frequency());
}

inline bool dominion_lease_identity(const kja_grasp241::Candidate& c, uintptr_t actor,
                                    const kja_enemy_native::Facts& f) {
    const auto* current = kja_npc_core::snapshot_entity(kja_enemy::runtime.combat_context, c.id);
    return c.readable && actor && actor == c.actor && current && kja_cb::valid(*current) &&
           current->generation == c.generation && current->hp > 0 && !(current->flags & kja_companion::Party) &&
           f.valid && f.hp > 0 && f.area == out.area_id && f.dialog_owner == kja_enemy::DIALOG_NONE &&
           !f.scripted_queue && dominion_lease_actor && dominion_lease_actor(kja_cb_native::server(), c.id, false);
}

inline constexpr uint32_t DominionHardEffects =
    KJA_NPC_E_KNOCKDOWN | KJA_NPC_E_FEARED | KJA_NPC_E_CRUSHED_PLAYERFX01 | kja_forcepwr13_wire::Whirl;

inline bool dominion_lease_active_allowed(const kja_npc_grant& g) {
    const auto* c = dominion_candidates.find(g.object_id, g.generation);
    if (!c || c->rebind.offered != g.owner_epoch) return true; // existing upkeep for an ordinary Dominion grant
    kja_enemy_native::Facts f{};
    const auto actor = kja_enemy_native::creature(g.object_id);
    return kja_enemy_native::facts(g.object_id, f, false) && dominion_lease_identity(*c, actor, f) &&
           !(kja_enemy::runtime.read_effects(actor) & DominionHardEffects);
}

inline lease258::Offer dominion_lease_sample(const kja_grasp241::Candidate& c, uintptr_t actor,
                                             const kja_enemy_native::Facts& f, uint64_t now) {
    if (!dominion_lease_identity(c, actor, f)) return lease258::Offer::ordinary;
    const auto mask = kja_enemy::runtime.read_effects(actor);
    if (mask & DominionHardEffects) return lease258::Offer::ordinary;
    Applied effect{};
    if (!read_applied(actor, effect) || effect.ambiguous) return lease258::Offer::ordinary;
    bool choke = false;
    if (effect.valid && effect.status == 7 && c.fresh(effect.id)) {
        uint32_t caster = effect.caster, spell = effect.spell;
        const bool named = (caster != ObjectInvalid || spell != ~0u) || read_cast_at(actor, caster, spell);
        // A new member needs the cast marker. An already authorized member can prove the exact still-live UID after the
        // short marker has expired.
        const bool marked = c.rebind.effect == effect.id || (dominion_marker && dominion_marker(caster, c.id));
        choke = named && caster == out.player_id && spell == 32 && marked;
    }
    return c.rebind.offer(grip_cast_current(now), f.commandable == 1, choke, effect.valid || kja_stun::held(mask),
                          effect.id);
}

inline bool dominion_lease_retire(int i, uintptr_t actor) {
    if (!dominion_lease_scope()) return false;
    auto& rt = kja_enemy::runtime;
    const auto& npc = rt.slot[i];
    const auto& g = npc.grant;
    const auto& a = out.grants[i];
    const uint64_t now = GetTickCount64();
    auto* c = dominion_candidates.find(g.object_id, g.generation);
    if (!c || c->rebind.retired || kja_companion::ally(g) || rt.live_slot02(g.object_id, actor) != i) return false;
    const bool active =
        a.authorized && a.spell == 32 && key(a, g, uint32_t(i)) && seen[i].hold_press == cast_proof.press;
    if (c->consumed != active || (!active && !grip_cast_current(now))) return false;
    kja_enemy_native::Facts f{};
    if (!kja_enemy_native::facts(g.object_id, f, false) || !dominion_lease_identity(*c, actor, f)) return false;
    // Set the active UID before sampling so a displaced or expired effect cannot reopen the seat.
    lease258::Ticket ticket;
    const uint32_t member = active ? a.values.reserved[0] >> GripCtrlFormationShift : 0;
    if (!ticket.begin(g.owner_epoch, rt.peer.producer_session, now, active ? a.effect_id : 0, member,
                      active ? a.revision : 0))
        return false;
    c->rebind = ticket;
    const auto source = dominion_lease_sample(*c, actor, f, now);
    if (source == lease258::Offer::ordinary) {
        c->rebind.close();
        return false;
    }
    return true;
}

inline lease258::Offer dominion_lease_offer(uint32_t id, uint32_t generation, const kja_enemy_native::Facts& f) {
    if (cast_proof.spell != 32) return lease258::Offer::ordinary;
    auto* c = dominion_candidates.find(id, generation);
    if (!c || !c->rebind.started || c->rebind.offered || !dominion_lease_scope()) return lease258::Offer::ordinary;
    const auto now = GetTickCount64();
    if (!c->rebind.open(kja_enemy::runtime.peer.producer_session, now)) return lease258::Offer::ordinary;
    const auto offer = dominion_lease_sample(*c, kja_enemy_native::creature(id), f, now);
    if (offer == lease258::Offer::ordinary) c->rebind.close();
    return offer;
}

inline void dominion_lease_offered(uint32_t id, uint32_t generation, uint32_t owner) {
    auto* c = dominion_candidates.find(id, generation);
    c->rebind.offered = owner;
    if (logger)
        logger("DOMINIONLEASE258 offer host=%u press=%u id=%08x gen=%u old_owner=%u owner=%u session=%08x",
               out.host_epoch, cast_proof.press, id, generation, c->rebind.retired, owner, c->rebind.session);
}

inline bool dominion_lease_choke(kja_grasp241::Candidate& c, uint32_t owner, uint64_t now) {
    if (!dominion_lease_scope() || !c.rebind.offered || c.rebind.offered != owner ||
        !c.rebind.open(kja_enemy::runtime.peer.producer_session, now))
        return false;
    kja_enemy_native::Facts f{};
    if (!kja_enemy_native::facts(c.id, f, false)) {
        c.rebind.close();
        return false;
    }
    const auto offer = dominion_lease_sample(c, kja_enemy_native::creature(c.id), f, now);
    if (offer == lease258::Offer::ordinary) c.rebind.close();
    return offer == lease258::Offer::choked;
}
