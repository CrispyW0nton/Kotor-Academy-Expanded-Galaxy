// Included after the Return 260 peer helpers. The retry uses the same press
// witness, but has its own short acquisition deadline and never resumes a hold.
extern kja_dominion_ground::Body KJA_DominionGroundOwner(int, gentity_t*, const kja_npc_grant&);
extern void KJA_DominionGroundDetach(int, const gentity_t*, const kja_npc_grant&);

namespace {
struct GroundWait {
    recovery::Episode key;
    uint64_t began=0;
};
GroundWait groundWait[kja_grip::Slots];

bool groundLiftClear(gentity_t* ent, float lift) {
    if (!std::isfinite(lift) || lift <= 0.f || !returnRootClear(ent)) return false;
    const auto& root=ent->client->ps.origin;
    vec3_t end={root[0],root[1],root[2]+lift};
    trace_t clearance{};
    gi.trace(&clearance,root,ent->mins,ent->maxs,end,ent->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    return !clearance.startsolid && !clearance.allsolid && clearance.fraction==1.f;
}

void groundTrace(const char* state, const kja_grip::Host& host, const kja_grip::Grant& a,
                 const kja_npc_grant& g, int entity) {
    gi.Printf("DOMINIONGROUND261 lift state=%s host=%u player=%08x target=%08x gen=%u owner=%u rev=%u "
              "effect=%016llx edge=%08x entity=%d sim=%d\n", state, host.host_epoch, host.player_id,
              g.object_id, g.generation, g.owner_epoch, a.revision,
              static_cast<unsigned long long>(a.effect_id), a.values.reserved[2], entity, level.time);
}
}
