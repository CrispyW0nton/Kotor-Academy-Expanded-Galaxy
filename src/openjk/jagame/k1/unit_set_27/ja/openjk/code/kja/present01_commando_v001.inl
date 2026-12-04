// Included in the ENEMYAI05 accepted-action owner. Held until the exact
// Foundry template and matching native clip evidence are admitted in playtest.
void present01Commando(int i, const Slot& slot, gentity_t* actor, const kja_eai05::In& in,
                       const kja_eai05::Out& out, const kja_eai05::State& state) {
    using namespace kja_eai05;
    using present01::Clear;
    const int source = MAX_GENTITIES + i;
    const auto* admitted = gi.cvar("kja_present01_commando_type", "", 0);
    const auto* map = gi.cvar("mapname", "", 0);
    if (!admitted->string[0] || Q_stricmp(map->string, "kja_foundry") ||
        !std::memchr(slot.grant.npc_type, 0, sizeof(slot.grant.npc_type)) ||
        Q_stricmp(slot.grant.npc_type, admitted->string) || actor->client->ps.weapon != WP_SABER ||
        !slot.id || !slot.generation || !slot.epoch || !in.native_required) {
        PRESENT01_Clear(source, Clear::Cancel);
        return;
    }
    if (in.hp <= 0) {
        PRESENT01_Clear(source, Clear::Death);
        return;
    }
    if (in.held || state.atk == A_STAGGER) {
        PRESENT01_Clear(source, Clear::Stagger);
        return;
    }
    if (state.kind != K_HEAVY || !in.has_target || !committed(state.atk)) {
        PRESENT01_Clear(source, state.atk == A_RECOVER ? Clear::Window : Clear::Cancel);
        return;
    }
    auto& edge = present01CommandoEdges[i];
    const present01::Attack move{slot.id, slot.generation, slot.epoch,
        (static_cast<present01::Tick>(state.seq) << 32) | (static_cast<std::uint32_t>(state.restarts) + 1u)};
    if (state.atk == A_TELL && out.atk_changed == A_TELL && out.planned_contact >= level.time) {
        edge.move = move;
        edge.start = level.time;
        edge.lead = out.planned_contact - level.time;
    }
    if (move == edge.move && level.time >= edge.start) {
        const int difficulty = g_spskill ? g_spskill->integer : 1;
        PRESENT01_Observe(source, move, actor, static_cast<present01::Tick>(edge.lead),
                          static_cast<present01::Tick>(level.time - edge.start),
                          static_cast<unsigned>(difficulty), "foundry_commando/saber_heavy");
    } else {
        PRESENT01_Clear(source, Clear::Cancel);
    }
}
