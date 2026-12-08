#pragma once
#include "trackrocket243_wire_v001.h"

bool KJA_StealthAllows(gentity_t*,gentity_t*);
bool KJA_CombatProxy(gentity_t*);

namespace trackrocket243 {
#if defined(KJA_K1_CAMPAIGN) && KJA_K1_CAMPAIGN
constexpr bool k1Peer=true;
#else
constexpr bool k1Peer=false;
#endif
inline Vec point(const vec3_t p) {return {p[0],p[1],p[2]};}
inline void store(Vec p,vec3_t out) {VectorSet(out,p.x,p.y,p.z);}
inline void bodyCenter(const gentity_t* body,vec3_t center) {
    for (int i=0;i<3;++i) center[i]=body->currentOrigin[i]+.5f*(body->mins[i]+body->maxs[i]);
}
inline bool enabled() {
    return gi.cvar("kja_trackrocket243","0",CVAR_INIT)->integer!=0 && channel().open(false);
}
inline Identity identity(gentity_t* actor,bool allowProxy=false) {
    Identity id{};
    if (!actor || !actor->inuse || actor->health<=0 ||
        (!actor->client && !(allowProxy && KJA_CombatProxy(actor))) ||
        !KJA_CompIdentity(actor,id.id,id.generation)) return {};
    if (!actor->s.number) id.generation=0; // player incarnation is held by the host/area/owner key
    else if (!id.generation) return {};
    return id;
}
inline bool sight(gentity_t* observer,const vec3_t origin,const vec3_t end,int target,int mask) {
    trace_t tr{};
    gi.trace(&tr,origin,nullptr,nullptr,end,observer->s.number,mask,G2_NOCOLLIDE,0);
    return !tr.startsolid && !tr.allsolid && !(tr.surfaceFlags&SURF_NOIMPACT) &&
           (tr.fraction>=1.f || tr.entityNum==target);
}
inline void lock(Guidance& guide,gentity_t* owner,gentity_t* target,bool allowProxy=false) {
    const auto id=identity(target,allowProxy);
    if (id && KJA_CompOpponents(owner,target) && KJA_StealthAllows(owner,target)) {
        guide.target=id;
        guide.entity=target->s.number;
    }
}
inline void freeSight(Guidance& guide,gentity_t* owner,const vec3_t start,const vec3_t aim) {
    vec3_t end;
    VectorMA(start,4096.f,aim,end);
    trace_t tr{};
    gi.trace(&tr,start,nullptr,nullptr,end,owner->s.number,MASK_SHOT,G2_NOCOLLIDE,0);
    if (!tr.startsolid && !tr.allsolid && !(tr.surfaceFlags&SURF_NOIMPACT) &&
        tr.entityNum>=0 && tr.entityNum<ENTITYNUM_WORLD)
        lock(guide,owner,&g_entities[tr.entityNum]);
}
inline void run(Guidance& guide,gentity_t* m,gentity_t* owner,bool allowProxy=false) {
    if (m->owner!=owner) {guide.redirect();return;}
    if (!guide.target || guide.entity<0 || guide.entity>=ENTITYNUM_WORLD ||
        guide.lastStep==level.time || m->s.pos.trType!=TR_LINEAR) return;
    // The launch/reflect tick has zero elapsed flight at the new trajectory base.
    const int base=std::max(m->s.pos.trTime,level.previousTime);
    if (base>=level.time) return;
    guide.lastStep=level.time;
    auto* target=&g_entities[guide.entity];
    const auto observed=identity(target,allowProxy);
    if (!(observed==guide.target) ||
        !KJA_CompOpponents(owner,target) || !KJA_StealthAllows(owner,target)) {guide.clear();return;}
    vec3_t center;
    bodyCenter(target,center);
    const bool visible=sight(owner,m->currentOrigin,center,guide.entity,MASK_SHOT);
    Vec velocity{};
    const auto motion=target->client ? point(target->client->ps.velocity) : Vec{};
    if (steer(guide,observed,visible,point(m->currentOrigin),point(center),
              motion,point(m->s.pos.trDelta),
              float(level.time-base)*.001f,velocity)) {
        VectorCopy(m->currentOrigin,m->s.pos.trBase);
        m->s.pos.trTime=base;
        store(velocity,m->s.pos.trDelta);
    }
}
inline void publishBlast(unsigned slot,Blast event,gentity_t* m,gentity_t* direct,
                         const vec3_t hit,const vec3_t normal,float radius=blastRadius) {
    auto* owner=m->owner;
    event.source=identity(owner);
    event.impact=point(hit);
    event.when=GetTickCount();
    if (!event.source || !finite(event.impact)) return;
    vec3_t origin,lo,hi;
    VectorMA(hit,2.f,normal,origin); // probe from the open face of the actual impact
    for (int i=0;i<3;++i) {lo[i]=origin[i]-radius;hi[i]=origin[i]+radius;}
    const auto admit=[&](gentity_t* target,bool struck) {
        const auto id=identity(target);
        if (!id || id.id==event.source.id || !KJA_CompOpponents(owner,target)) return;
        vec3_t center;
        bodyCenter(target,center);
        const auto delta=point(center)-event.impact;
        const float distance=std::hypot(delta.x,delta.y)/radius;
        if (struck || (DistanceSquared(hit,center)<=radius*radius &&
                       sight(owner,origin,center,target->s.number,MASK_SOLID)))
            event.add(id,struck?0.f:distance);
    };
    admit(direct,true);
    gentity_t* nearby[MAX_GENTITIES];
    const int n=gi.EntitiesInBox(lo,hi,nearby,MAX_GENTITIES);
    for (int i=0;i<n;++i) admit(nearby[i],false);
    channel().post(slot,event);
    gi.Printf("TRACKROCKET243 terminal host=%u cue=%u serial=%u entity=%d source=%08x deflect=%u cast=%u count=%u point=%.2f,%.2f,%.2f\n",
        event.host,event.cue,event.serial,m->s.number,event.source.id,unsigned(event.deflection),event.cast,event.count,
        double(hit[0]),double(hit[1]),double(hit[2]));
}
}
