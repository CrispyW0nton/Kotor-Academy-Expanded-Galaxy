// Called from the existing GRIP body owner, after the NPC transport tick.
#include "../../../../protocol/dominion_ground_v001.h"

kja_dominion_ground::Body KJA_DominionGroundOwner(int i, gentity_t* e, const kja_npc_grant& g) {
    using kja_dominion_ground::Body;
    if (i<0 || i>=int(KJA_NPC_SLOTS) || !e || !e->inuse || !e->client || !e->NPC ||
        e->health<=0 || !live(slots[i]) || slots[i].ent!=e || slots[i].id!=g.object_id ||
        slots[i].generation!=g.generation || slots[i].epoch!=g.owner_epoch ||
        KJA_RancorHeld(e) || (e->client->ps.eFlags & (EF_HELD_BY_RANCOR|EF_HELD_BY_WAMPA|EF_HELD_BY_SAND_CREATURE)) ||
        slots[i].jetFlight.phase!=kja_jetfall::Phase::Idle ||
        (slots[i].stasis.active && kja_stun::reaction(slots[i].stasis.reason)!=kja_stun::Choke) ||
        !TIMER_Done(e,"noGetUpStraight")) return Body::protected_owner;
    if (push13Flying(e)) return Body::landing;
    const auto& ps=e->client->ps;
    if (ps.pm_type!=PM_NORMAL && !(ps.pm_type==PM_FREEZE && slots[i].reaction.active!=kja_stun::Free))
        return Body::protected_owner;
    if (ps.groundEntityNum==ENTITYNUM_NONE) return Body::protected_owner;
    return Body::clear;
}

void KJA_DominionGroundDetach(int i, const gentity_t* e, const kja_npc_grant& g) {
    // Keep KNOCK01's per-actor guard and force-transport consumed-effect record.
    // The shared grip body owns pose and ground contact from this point onward.
    auto& lease=knock01lease[i];
    if (lease.entity==e->s.number && lease.host==k2.host_epoch && lease.id==g.object_id &&
        lease.gen==g.generation && lease.owner==g.owner_epoch) lease.active=false;
}
