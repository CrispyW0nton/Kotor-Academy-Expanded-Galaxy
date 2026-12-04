// Include from JA SP game sources only. Requires the canonical g_local.h first.
#pragma once
#include "bh_gear.hpp"
#include "bh_view.hpp"
#include "wristair163_wire_v001.h"
#ifdef KJA_BRIDGE
#include "../kja/kja_jetfall_game_v001.h"
#include "../kja/kja_npc_game_ENEMY01_v002.h"
#include "../kja/kja_mesh_surface_game_MESHCOLL02_v001.h"
#endif
#include "surfaceflags.h"

#ifdef KJA_BRIDGE
extern qboolean PM_LockedAnim(int);
extern qboolean PM_InKnockDown(playerState_t*);
#endif
namespace bhgear {
struct SpPort {
    virtual ~SpPort()=default;
    // Valid only for an active, qualified campaign actor in the current epoch.
    virtual bool beginFrame(gentity_t*){return true;}
    virtual void endFrame(){}
    virtual void cancelFrameInput(){}
    virtual void afterMove(gentity_t*,int){}
    virtual void interrupt(gentity_t* actor){
        if(auto* state=stateFor(actor))state->interrupt();
    }
    virtual bool view(gentity_t*,GearView&){return false;}
    virtual Runtime* stateFor(gentity_t* actor)=0;
    virtual Host& hostFor(gentity_t* actor)=0;
    virtual Target identity(int jaEntity)=0; // entity=-1 on stale/unmapped IDs
    virtual bool hostile(gentity_t* actor,Target t)=0;
    virtual void present(gentity_t* actor,Cue k,Vec from,Vec to)=0;
    virtual Input controls(gentity_t* actor)=0; // owns pause, duel/cutscene/vehicle/AI suppression
    virtual void command(gentity_t* actor,const char* verb,const char* value)=0;
    virtual bool pickerHit(Target) {return false;}
};
inline SpPort*& provider(){static SpPort* p=nullptr;return p;}
inline Vec xyz(const vec3_t v){return {v[0],v[1],v[2]};}
inline void store(const Vec& v,vec3_t x){x[0]=v.x;x[1]=v.y;x[2]=v.z;}
#include "wristair163_player_v001.inl"
struct SpWorld final:World{
    gentity_t* actor; SpPort& io;
    SpWorld(gentity_t* who,SpPort& port):actor(who),io(port){}
    bool pickerHit(Target t) override {return io.pickerHit(t);}
    Trace trace(Vec a,Vec b) override{
        vec3_t start,end;store(a,start);store(b,end);trace_t tr{};
        gi.trace(&tr,start,NULL,NULL,end,actor->s.number,MASK_SHOT,(EG2_Collision)0,0);
        Trace h;h.end=xyz(tr.endpos);h.normal=xyz(tr.plane.normal);
        h.hit=tr.fraction<1.0f; h.staticWorld=tr.entityNum==ENTITYNUM_WORLD;
        h.sky=(tr.surfaceFlags&SURF_NOIMPACT)!=0;h.solidStart=tr.startsolid || tr.allsolid;
        if(h.hit && tr.entityNum>=0 && tr.entityNum<ENTITYNUM_WORLD) h.target=io.identity(tr.entityNum);
        return h;
    }
    trace_t hull(Vec a,Vec b,int mask) {
        vec3_t from,to;store(a,from);store(b,to);trace_t tr{};
#ifdef KJA_BRIDGE
        KJA_MeshTrace(&tr,from,actor->mins,actor->maxs,to,actor->s.number,mask,G2_NOCOLLIDE,0);
#else
        gi.trace(&tr,from,actor->mins,actor->maxs,to,actor->s.number,mask,G2_NOCOLLIDE,0);
#endif
        return tr;
    }
    bool tetherStep(Vec from,Vec to) override {
        const auto tr=hull(from,to,CONTENTS_TRIGGER|CONTENTS_LAVA|CONTENTS_SLIME);
        return !tr.startsolid && !tr.allsolid && tr.fraction>=1.f;
    }
    bool ledge(Vec from,Vec at,Vec normal,float units,Vec& up,Vec& over) override {
        if (std::abs(normal.z)>.35f || dot(at-from,normal)>=0) return false;
        up=from; up.z+=1.05f*units;
        over=at-unit(Vec{normal.x,normal.y,0})*(.55f*units); over.z=up.z;
        const int mask=actor->clipmask|CONTENTS_TRIGGER|CONTENTS_LAVA|CONTENTS_SLIME;
        const auto rise=hull(from,up,mask), across=hull(up,over,mask);
        if (rise.startsolid || rise.allsolid || rise.fraction<1 || across.startsolid || across.allsolid || across.fraction<1) return false;
        Vec below=over;below.z=from.z-.12f*units;
        const auto floor=hull(over,below,mask);
        return !floor.startsolid && !floor.allsolid && floor.fraction<1 && floor.plane.normal[2]>=.70f &&
            !(floor.contents&(CONTENTS_TRIGGER|CONTENTS_LAVA|CONTENTS_SLIME)) && floor.endpos[2]>=from.z+.12f*units;
    }
    Trace tetherTrace(Vec a,Vec b) override {
        vec3_t start,end;store(a,start);store(b,end);trace_t tr{};
#ifdef KJA_BRIDGE
        KJA_MeshTrace(&tr,start,nullptr,nullptr,end,actor->s.number,MASK_SHOT|CONTENTS_TRIGGER,G2_NOCOLLIDE,0);
#else
        gi.trace(&tr,start,nullptr,nullptr,end,actor->s.number,MASK_SHOT|CONTENTS_TRIGGER,G2_NOCOLLIDE,0);
#endif
        Trace h{}; h.end=xyz(tr.endpos);h.normal=xyz(tr.plane.normal);h.hit=tr.fraction<1.f;
        h.sky=(tr.surfaceFlags&SURF_NOIMPACT)!=0 || (tr.contents&(CONTENTS_TRIGGER|CONTENTS_LAVA|CONTENTS_SLIME))!=0;
        h.solidStart=tr.startsolid || tr.allsolid;h.support=tr.entityNum;
        h.staticWorld=tr.entityNum==ENTITYNUM_WORLD;
        if (h.hit && tr.entityNum>0 && tr.entityNum<ENTITYNUM_WORLD) {
            const auto& ent=g_entities[tr.entityNum];
            if (ent.inuse && ent.client) h.target=io.identity(tr.entityNum);
            else if (ent.inuse && !(ent.contents&CONTENTS_TRIGGER) && (ent.contents&CONTENTS_SOLID))
                h.staticWorld=ent.s.pos.trType==TR_STATIONARY && ent.s.apos.trType==TR_STATIONARY;
        }
        return h;
    }
    std::vector<Target> nearby(Vec p,float radius) override{
        const Vec d={radius,radius,radius};vec3_t mins,maxs;
        store(p-d,mins);store(p+d,maxs);
        gentity_t* entities[MAX_GENTITIES]; const int n=gi.EntitiesInBox(mins,maxs,entities,MAX_GENTITIES);
        std::vector<Target> result;
        for(int i=0;i<n;++i){
            const auto* e=entities[i];
            if(e!=actor && e->inuse && e->client) result.push_back(io.identity(e->s.number));
        }
        return result;
    }
    Vec center(Target t) override{
        if(t.entity<0 || t.entity>=ENTITYNUM_WORLD || !(io.identity(t.entity)==t)) return {};
        const auto& e=g_entities[t.entity];
        return (xyz(e.absmin)+xyz(e.absmax))*0.5f;
    }
    #include "bhgear02_grapple_v001.inl"
    bool hostile(Target t) override{
        return t.entity>=0 && t.entity<ENTITYNUM_WORLD && io.identity(t.entity)==t && io.hostile(actor,t);
    }
    bool visible(Vec from,Target t) override{
        if(!hostile(t)) return false;
        const Trace h=trace(from,center(t));return !h.solidStart && (!h.hit || h.target==t);
    }
    void effect(Cue k,Vec a,Vec b) override{io.present(actor,k,a,b);}
};
inline bool jetGroundEntity(int index) {
    return index==ENTITYNUM_WORLD ||
        (index>0 && index<ENTITYNUM_WORLD && g_entities[index].inuse && g_entities[index].bmodel);
}
inline bool clearForJet(gentity_t* ent,float units) {
#ifdef KJA_BRIDGE
    const auto& ps=ent->client->ps;
    vec3_t below,above;
    VectorCopy(ps.origin,below); VectorCopy(ps.origin,above);
    below[2]-=(ps.groundEntityNum==ENTITYNUM_NONE ? 11.f : .20f)*units;
    above[2]+=.28f*units;
    const int mask=ent->clipmask|CONTENTS_BODY|CONTENTS_LAVA|CONTENTS_SLIME;
    trace_t floor{},roof{};
    KJA_MeshTrace(&floor,ps.origin,ent->mins,ent->maxs,below,ent->s.number,mask,G2_NOCOLLIDE,0);
    KJA_MeshTrace(&roof,ps.origin,ent->mins,ent->maxs,above,ent->s.number,mask,G2_NOCOLLIDE,0);
    const float clearance=ps.origin[2]-floor.endpos[2];
    const bool supported=!floor.startsolid && !floor.allsolid && std::isfinite(floor.fraction) &&
        floor.fraction>=0.f && floor.fraction<1.f && floor.plane.normal[2]>=.70f &&
        !(floor.contents&(CONTENTS_LAVA|CONTENTS_SLIME)) && jetGroundEntity(floor.entityNum) &&
        std::isfinite(clearance) && clearance>=-.01f*units;
    return jettravel243::ignitionClear(supported,!roof.startsolid && !roof.allsolid && roof.fraction==1.f,
        ps.groundEntityNum==ENTITYNUM_NONE && ps.velocity[2]<0.f && clearance<.20f*units);
#else
    return false;
#endif
}
inline bool jetActorReady(gentity_t* e) {
#ifdef KJA_BRIDGE
    if(!e || !e->client || e->s.number!=0 || !e->inuse || e->health<=0 ||
       e->waterlevel || e->client->noclip || e->s.m_iVehicleNum) return false;
    auto& ps=e->client->ps;
    if(ps.pm_type!=PM_NORMAL || PM_InKnockDown(&ps) || PM_LockedAnim(ps.legsAnim) ||
       (ps.pm_flags&PMF_TIME_KNOCKBACK) || e->forcePushTime>level.time ||
       (ps.eFlags&(EF_HELD_BY_RANCOR|EF_HELD_BY_WAMPA|EF_HELD_BY_SAND_CREATURE|EF_LOCKED_TO_WEAPON)))
        return false;
    for(int i=0;i<3;++i) if(!std::isfinite(ps.origin[i]) || !std::isfinite(ps.velocity[i])) return false;
    return true;
#else
    return false;
#endif
}
// JETFLIGHT50: structural motion eligibility. Damage and weapon animation are
// takeoff guards only. A temporary control owner leaves the motor latched.
inline bool jetCanIntegrate50(gentity_t* e) {
#ifdef KJA_BRIDGE
    if(!e || !e->client || e->s.number!=0 || !e->inuse || e->health<=0 ||
       e->client->noclip || e->s.m_iVehicleNum) return false;
    const auto& ps=e->client->ps;
    if(ps.pm_type!=PM_NORMAL || (ps.eFlags&(EF_HELD_BY_RANCOR|EF_HELD_BY_WAMPA|EF_HELD_BY_SAND_CREATURE|EF_LOCKED_TO_WEAPON))) return false;
    for(int i=0;i<3;++i) if(!std::isfinite(ps.origin[i]) || !std::isfinite(ps.velocity[i])) return false;
    return true;
#else
    return false;
#endif
}
inline void spAfterMove(gentity_t* ent,int waterlevel){
    if(auto* p=provider()) p->afterMove(ent,waterlevel);
}
inline void spMove(gentity_t* ent,usercmd_t& cmd){
    SpPort* p=provider(); if(!p || !ent || !ent->client) return;
    if(!p->beginFrame(ent))return;
    struct Lease { SpPort* port; ~Lease(){port->endFrame();} } lease{p};
    Runtime* state=p->stateFor(ent); if(!state) return;
    auto& ps=ent->client->ps;
    const int ms=cmd.serverTime-ps.commandTime;
    if(ms<=0) return;
    // Drop interrupted commands before taking input or asking for a native round.
    // ROUND39: a frame hitch no longer drops a running jet (the motor is kept; everything else is interrupted as before).
    if(ms>200){p->cancelFrameInput();const auto keep39=state->motor;state->interrupt();if(keep39.running&&ent->health>0){state->motor=keep39;state->jetActive=jetCanIntegrate50(ent);}return;}
    Input in=p->controls(ent);
    if(!in.allowed || ent->health<=0 || (in.separateMotor && (ps.pm_type!=PM_NORMAL ||
        !std::isfinite(ps.origin[0]) || !std::isfinite(ps.origin[1]) ||
        !std::isfinite(ps.origin[2])))){p->cancelFrameInput();const auto keep39=state->motor;state->interrupt();
        if(in.separateMotor&&keep39.running&&ent->health>0){state->motor=keep39;state->jetActive=jetCanIntegrate50(ent);}return;} // ROUND39
    if(in.paused)return; // ROUND39: a pause keeps the jet (was: interruptFlight)
    if(in.separateMotor) PM_UpdateViewAngles(&ps,&cmd,ent);
    in.position=xyz(ps.origin);in.eye=in.position;in.eye.z+=ps.viewheight;
    vec3_t forward,right,flat={0,ps.viewangles[YAW],0};
    AngleVectors(ps.viewangles,forward,NULL,NULL);in.aim=xyz(forward);
    if (in.aimedRocket) in.aim=in.selectedRocketAim;
    AngleVectors(flat,forward,right,NULL);
    in.wish=xyz(forward)*(float(cmd.forwardmove)/127)+xyz(right)*(float(cmd.rightmove)/127);
    if (!in.pickerHook) playerWrist::adapt(in,*state);
    // The mounted pose admits the origin and proves the corridor. Keep the
    // captured sight vector for the requested physical missile.
    if (in.aimedRocket) in.aim=in.selectedRocketAim;
    in.grounded=ps.groundEntityNum!=ENTITYNUM_NONE;
    in.gravity=std::clamp(float(ps.gravity),0.f,1600.f);
    if(in.separateMotor) in.grounded=jetGroundEntity(ps.groundEntityNum);
    if(in.separateMotor && state->motor.running){
        if(!jetCanIntegrate50(ent))return;
        cmd.upmove=0;
    }
    SpWorld world(ent,*p);Vec vel=xyz(ps.velocity);
    // Pmove consumes this same command interval. No origin/teleport writes.
    const bool ropeWasAttached=state->line;
    for(int left=ms;left>0;){
        const int step=std::min(50,left);
        state->step(step*0.001f,in,vel,world,p->hostFor(ent));left-=step;
    }
    playerWrist::extraPulse(ent,*p,world,in);
    if(ropeWasAttached && !state->line)G_SoundOnEnt(ent,CHAN_AUTO,"sound/kja/bhgear/grapple_release.wav");
    store(vel,ps.velocity);
}
inline bool spCommand(gentity_t* ent,const char* cmd){
    if(Q_stricmp(cmd,"bhgear")) return false;
    SpPort* p=provider();
    if(p && ent && ent->client && p->stateFor(ent) && gi.argc()>=2 && gi.argc()<=3){
        const char* verb=gi.argv(1);
        if(!Q_stricmp(verb,"select") || !Q_stricmp(verb,"down") || !Q_stricmp(verb,"up") ||
           !Q_stricmp(verb,"reel") || !Q_stricmp(verb,"next") || !Q_stricmp(verb,"menu"))
            p->command(ent,verb,gi.argc()==3?gi.argv(2):"");
    }
    return true;
}
} // namespace bhgear
