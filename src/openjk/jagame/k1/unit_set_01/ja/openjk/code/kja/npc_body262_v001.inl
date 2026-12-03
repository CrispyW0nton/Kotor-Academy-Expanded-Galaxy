// Included in the NPC owner after the Ground261 presentation hooks.
body262::PushProof KJA_DominionPushBody(int slot, gentity_t* e, const kja_npc_grant& g) {
    using body262::PushBody;
    if (!e || slot<0 || slot>=int(KJA_NPC_SLOTS)) return {};
    const auto& p=push13state[slot];
    const auto& k=knock01lease[slot];
    const bool busy=push13Flying(e);
    const bool same=p.host==k2.host_epoch && p.entity==e->s.number && p.id==g.object_id &&
        p.gen==g.generation && p.owner==g.owner_epoch && p.effect && p.effect==k.playerPushEffect &&
        k.host==p.host && k.entity==p.entity && k.id==p.id && k.gen==p.gen && k.owner==p.owner &&
        k.active && e->client && e->client->ps.legsAnim==k.pose;
    if (!same || !force13cv || !force13cv->integer || !push13cv || !push13cv->integer ||
        !knock01cv || !knock01cv->integer || !force13host.enabled || !force13host.pushdist ||
        force13host.epoch!=p.host || force13host.area!=k2.area_id || force13host.player!=k2.player_id ||
        !kja_npc::fresh(force13host.qpc,kja_npc::now(),kja_npc::frequency()) ||
        (g.effects&(KJA_NPC_E_KNOCKDOWN|KJA_NPC_E_FEARED|kja_forcepwr13_wire::Whirl)))
        return {busy?PushBody::busy:PushBody::none,0};
    if (KJA_DominionGroundOwner(slot,e,g)==kja_dominion_ground::Body::protected_owner ||
        slots[slot].reaction.knockdown.phase)
        return {PushBody::busy,p.effect};
    if (busy) return {PushBody::landing,p.effect};
    return {p.f.landed&&p.acknowledged?PushBody::settled:PushBody::busy,p.effect};
}
