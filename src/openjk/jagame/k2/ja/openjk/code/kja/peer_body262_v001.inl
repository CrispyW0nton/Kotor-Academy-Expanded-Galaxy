// Local acquisition proof. This is separate from the host's GroundLift flag.
#include "push_body262_decl_v001.h"
extern body262::PushProof KJA_DominionPushBody(int, gentity_t*, const kja_npc_grant&);

namespace body262 {
// Run after the normal sight check. An acknowledged transport still needs current support and hull clearance.
const char* liftBlock(gentity_t* ent, float lift) {
    if (!std::isfinite(lift) || lift<=0.f) return "invalid_lift";
    if (!returnRootClear(ent)) return "root_solid";
    const auto& root=ent->client->ps.origin;
    vec3_t end={root[0],root[1],root[2]-2.f};
    trace_t hit{};
    gi.trace(&hit,root,ent->mins,ent->maxs,end,ent->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    if (hit.startsolid || hit.allsolid || hit.fraction>=1.f || hit.plane.normal[2]<.7f)
        return "no_floor_support";
    end[2]=root[2]+lift;
    gi.trace(&hit,root,ent->mins,ent->maxs,end,ent->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    return hit.startsolid || hit.allsolid || hit.fraction!=1.f ? "lift_obstructed" : nullptr;
}

struct Wait {
    recovery::Episode key;
    uint64_t began=0, push=0;
};
Wait waits[kja_grip::Slots];

struct Trace {
    uint32_t epoch=0, id=0, gen=0, owner=0, revision=0;
    uint64_t effect=0;
    const char* reason=nullptr;
    unsigned rows=0;
};
Trace traces[kja_grip::Slots];

void trace(int slot, const kja_grip::Host& host, const kja_grip::Grant* grant, const kja_npc_grant& g,
           gentity_t* ent, const char* reason, unsigned issues, unsigned consumed, bool localDown, uint64_t push) {
    if (!reason) return;
    auto& t=traces[slot];
    const unsigned rev=grant?grant->revision:0;
    const uint64_t effect=grant?grant->effect_id:0;
    if (t.epoch!=host.host_epoch || t.id!=g.object_id || t.gen!=g.generation ||
        t.owner!=g.owner_epoch || t.revision!=rev || t.effect!=effect)
        t={host.host_epoch,g.object_id,g.generation,g.owner_epoch,rev,effect};
    if (t.rows>=16 || (t.reason && !strcmp(t.reason,reason))) return;
    t.reason=reason;
    ++t.rows;
    const auto& ps=ent->client->ps;
    gi.Printf("DOMINIONBODY262 acquire state=%s first=%d host=%u player=%08x area=%08x slot=%d target=%08x "
              "gen=%u owner=%u rev=%u effect=%016llx edge=%08x cached_rev=%u npc_fxrev=%u grant_fxrev=%u "
              "grant_id=%08x grant_owner=%u caster=%08x status=%u mode=%u issues=%x mask=%08x "
              "push=%016llx down=%d legs=%d timer=%d ground=%d ent=%d sim=%d grip_qpc=%llu\n",
              reason,int(t.rows==1),host.host_epoch,host.player_id,host.area_id,slot,g.object_id,g.generation,
              g.owner_epoch,rev,static_cast<unsigned long long>(effect),grant?grant->values.reserved[2]:0,
              consumed,g.effects_revision,grant?grant->effects_revision:0,grant?grant->id:0,
              grant?grant->owner_epoch:0,grant?grant->caster:0,grant?grant->status:0,
              grant?unsigned(grant->values.mode):0,issues,g.effects,static_cast<unsigned long long>(push),
              int(localDown),ps.legsAnim,ps.legsAnimTimer,ps.groundEntityNum,ent->s.number,
              level.time,static_cast<unsigned long long>(host.qpc));
}
}
