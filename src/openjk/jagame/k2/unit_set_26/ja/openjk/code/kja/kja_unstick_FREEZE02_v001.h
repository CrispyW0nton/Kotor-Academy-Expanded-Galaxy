// GPL-2.0-only. FREEZE02 v001 JA game side (candidate009 v003 fix build, Claude 2026-10-06). Included once in kja_game.cpp
// after its statics (mapping, input, live/follow/frozen) and kja_handoff_ja.
// Director R16 item 1: frozen after doors, the morgue slab, a footlocker and the Kreia conversation; F10 off/on (and in E6/E7
// a 2.37 m K2 walk) cured it. Root causes on this side (research/c010_round16_v001/freeze/FINDINGS_v001.md RC1): every
// freeze started at a K2-produced hand-back pose, and JA's own recovery (Unstick, ReleaseFollow's one-unit clearance) is
// switched off for the whole session once the VERT05 live-on latches kja_handoff_ja::safe().
// Everything here is OFF unless the K2 bridge publishes the FREEZE02 link with cfg_enabled ([kja] freeze02=1):
//  - KJA_Freeze02Handback (every K2->JA hand-back = the first live frame after following): SP's one-unit clearance again,
//    then validate the hull (solid, walkable ground within 2 units, at least 2 of 8 directions free); a bad hull is nudged
//    to the nearest free, grounded, mobile spot (kja_unstick::search: bounded, never through walls, away from DOOR08 door
//    brushes and from the last interaction target). One "FREEZE02 JA handback" line per hand-back (F0).
//  - KJA_Freeze02Think (every live ClientThink): inside the grace window after a hand-back (cfg_grace, grace_ms, at most
//    max_nudges) a solid hull, a hull with no ground entity that is not falling for 150 ms, or a hull that ignores 400 ms of
//    movement/jump input while it has no ground or at most one free direction is nudged; bridge requests (its watchdog, its
//    own Live cycle, the director's F10 near the stuck spot) are forced nudges of at least min_cm. "FREEZE02 JA hull" lines
//    at 1 Hz while the body ignores input (F0: solid/touch entity, ground entity and normal, free directions, pm state,
//    usercmd); "FREEZE02 JA nudge" / "nudge failed" per nudge. The latch keeps its meaning for VERT02-managed moves:
//    nothing runs while following, frozen or during a VERT02 move.
#pragma once
#include "../../../../protocol/kja_unstick_FREEZE02_v001.h"
namespace kja_freeze02_ja {
namespace w=kja_freeze02_wire;
static HANDLE handle=nullptr;static w::Shared* shared=nullptr;static uint64_t attempted=0;static bool announced=false;
static w::Request req{};static bool have=false;static w::Status st{};
static int hbTime=-1,lastTime=-1,hullLogTime=-100000,wedgeChecked=-100000,reqSeen=-1;
static unsigned hbCount=0,hbNudges=0;static uint32_t acked=0;
static vec3_t ref{};static bool haveRef=false;static int intentMs=0,groundlessMs=0;static float lastZ=0;
inline void close(){if(shared)UnmapViewOfFile(shared);if(handle)CloseHandle(handle);shared=nullptr;handle=nullptr;}
inline void read(){
    const uint64_t now=kja::now();
    if(!shared&&(!attempted||1000.0*double(now-attempted)/double(kja::frequency())>250.0)){
        attempted=now;char suffix[48]{};const DWORD n=GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX",suffix,sizeof(suffix));
        char name[160]{};
        if(n<sizeof(suffix)&&w::name(name,suffix,n)){
            handle=OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,name);
            if(handle){shared=(w::Shared*)MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(w::Shared));if(!shared)close();}
        }
    }
    have=false;
    if(!shared)return;
    if(shared->magic!=w::magic||shared->version!=w::version||shared->size!=sizeof(w::Shared)){
        if(shared->magic)close();return;} // magic 0: the bridge is still initialising
    w::Request r{};
    if(w::get(shared->k2,r)&&r.qpc&&now>=r.qpc&&1000.0*double(now-r.qpc)/double(kja::frequency())<=double(w::stale_ms)){req=r;have=true;}
    if(have&&!announced){announced=true;
        gi.Printf("FREEZE02 JA link open flags=0x%x grace_ms=%u radius_cm=%u min_cm=%u max_nudges=%u seq=%u\n",req.flags,
            req.grace_ms,req.radius_cm,req.min_cm,req.max_nudges,req.nudge_seq);
        acked=st.ack_seq?st.ack_seq:req.nudge_seq;} // never replay a request older than this DLL
}
inline bool enabled(){return have&&(req.flags&w::cfg_enabled);}
inline float Upm(){return mapping.data?mapping.data->units_per_metre:36.f;}
inline float FeetOffset(){return mapping.data?mapping.data->feet_offset_units:24.f;}
inline void Publish(gentity_t* e){
    if(!shared||shared->magic!=w::magic)return;
    st.frame=input.frame;st.qpc=kja::now();
    if(e&&e->client){const auto& o=e->client->ps.origin;st.feet[0]=o[0]/Upm();st.feet[1]=o[1]/Upm();st.feet[2]=(o[2]-FeetOffset())/Upm();}
    w::put(shared->ja,st);
}
inline const char* EntName(int n){
    if(n==ENTITYNUM_WORLD)return "world";
    if(n<0||n>=ENTITYNUM_WORLD)return "none";
    const gentity_t& g=g_entities[n];return g.targetname?g.targetname:g.classname?g.classname:"?";
}
// The player box against the world as Pmove sees it (MASK_PLAYERSOLID); the "never through walls" lines use brush solids.
struct World {
    gentity_t* e;
    static void V(const kja_unstick::V3& a,vec3_t out){out[0]=a.x;out[1]=a.y;out[2]=a.z;}
    bool solid(const kja_unstick::V3& p){vec3_t q;V(p,q);trace_t t;
        gi.trace(&t,q,e->mins,e->maxs,q,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);return t.startsolid||t.allsolid;}
    bool crossing(const kja_unstick::V3& a,const kja_unstick::V3& b){
        const float heights[2]={e->mins[2]+18.f,e->maxs[2]-12.f};
        for(float h:heights){vec3_t s={a.x,a.y,a.z+h},f={b.x,b.y,b.z+h};trace_t t;
            gi.trace(&t,s,nullptr,nullptr,f,e->s.number,MASK_SOLID,G2_NOCOLLIDE,0);
            if(t.allsolid||t.fraction<1.f)return true;}
        return false;
    }
    kja_unstick::Ground down(const kja_unstick::V3& p,float depth){vec3_t s,f;V(p,s);V(p,f);f[2]-=depth;trace_t t;
        gi.trace(&t,s,e->mins,e->maxs,f,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);kja_unstick::Ground g;
        g.hit=!t.startsolid&&!t.allsolid&&t.fraction<1.f;g.normal_z=t.plane.normal[2];g.end={t.endpos[0],t.endpos[1],t.endpos[2]};
        g.entity=t.entityNum;return g;}
    float sweep(const kja_unstick::V3& a,const kja_unstick::V3& b){vec3_t s,f;V(a,s);V(b,f);trace_t t;
        gi.trace(&t,s,e->mins,e->maxs,f,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
        return t.startsolid||t.allsolid?0.f:t.fraction;}
};
struct Hull {bool solid=false,ground=false,door=false;int solidEnt=-1,touch=-1,groundEnt=-1,open=0,openMask=0;float nz=0,gap=-1;};
inline int Doors(gentity_t* e,kja_unstick::Box* out,int max){
    vec3_t lo,hi;for(int i=0;i<3;++i){lo[i]=e->client->ps.origin[i]-160.f;hi[i]=e->client->ps.origin[i]+160.f;}
    gentity_t* list[64];const int n=gi.EntitiesInBox(lo,hi,list,64);int k=0;
    for(int i=0;i<n&&k<max;++i){const gentity_t* g=list[i];
        if(!g||!g->inuse||!g->targetname||strncmp(g->targetname,"kja_d",5))continue;
        out[k++]={{g->absmin[0],g->absmin[1],g->absmin[2]},{g->absmax[0],g->absmax[1],g->absmax[2]}};}
    return k;
}
inline Hull Probe(gentity_t* e){
    Hull h;World wd{e};const float* o=e->client->ps.origin;trace_t t;
    gi.trace(&t,o,e->mins,e->maxs,o,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    h.solid=t.startsolid||t.allsolid;if(h.solid)h.solidEnt=t.entityNum;
    vec3_t lo={e->mins[0]-1.f,e->mins[1]-1.f,e->mins[2]},hi={e->maxs[0]+1.f,e->maxs[1]+1.f,e->maxs[2]+1.f};
    gi.trace(&t,o,lo,hi,o,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);if(t.startsolid||t.allsolid)h.touch=t.entityNum;
    vec3_t below={o[0],o[1],o[2]-2.f};gi.trace(&t,o,e->mins,e->maxs,below,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    if(!t.startsolid&&!t.allsolid&&t.fraction<1.f){h.groundEnt=t.entityNum;h.nz=t.plane.normal[2];h.gap=2.f*t.fraction;
        h.ground=h.nz>=.7f;}
    int traces=0;h.openMask=kja_unstick::open_dirs(wd,{o[0],o[1],o[2]},8.f,traces);h.open=kja_unstick::popcount8(h.openMask);
    kja_unstick::Box doors[8];const int n=Doors(e,doors,8);
    for(int i=0;i<n&&!h.door;++i)h.door=kja_unstick::overlaps(doors[i],{o[0],o[1],o[2]},{e->mins[0],e->mins[1],e->mins[2]},
        {e->maxs[0],e->maxs[1],e->maxs[2]},2.f);
    st.hull=(h.solid?w::hull_solid:0u)|(h.ground?w::hull_grounded:0u)|(h.open<=1?w::hull_wedged:0u)|(h.door?w::hull_door:0u);
    st.ground=h.groundEnt;st.touch=h.solid?h.solidEnt:h.touch;++st.checks;
    return h;
}
inline void LogHull(gentity_t* e,const usercmd_t* cmd,const char* why,const Hull& h){
    const auto& ps=e->client->ps;const float u=Upm();
    gi.Printf("FREEZE02 JA hull why=%s hb=%u since_hb_ms=%d solid=%d(%s) touch=%s ground=%s nz=%.2f gap=%.2f open=0x%02x "
        "door=%d pm_type=%d pm_flags=0x%x pm_time=%d speed=%d gent=%d legs=%d/%d torso=%d/%d wt=%d vel=(%.0f,%.0f,%.0f) "
        "feet=(%.3f,%.3f,%.3f) cmd=(%d,%d,%d) btn=0x%x intent_ms=%d groundless_ms=%d\n",why,hbCount,hbTime>=0?level.time-hbTime:-1,
        int(h.solid),EntName(h.solidEnt),EntName(h.touch),EntName(h.groundEnt),double(h.nz),double(h.gap),h.openMask,int(h.door),
        ps.pm_type,ps.pm_flags,ps.pm_time,ps.speed,ps.groundEntityNum==ENTITYNUM_NONE?-1:ps.groundEntityNum,ps.legsAnim,
        ps.legsAnimTimer,ps.torsoAnim,ps.torsoAnimTimer,ps.weaponTime,double(ps.velocity[0]),double(ps.velocity[1]),
        double(ps.velocity[2]),double(ps.origin[0]/u),double(ps.origin[1]/u),double((ps.origin[2]-FeetOffset())/u),
        cmd?int(cmd->forwardmove):0,cmd?int(cmd->rightmove):0,cmd?int(cmd->upmove):0,cmd?unsigned(cmd->buttons):0u,intentMs,groundlessMs);
}
// The nudge: the bounded search, then move the box there like TeleportPlayer (no lerp, no velocity, no knockback timer).
inline bool Nudge(gentity_t* e,w::Why why,bool force,uint32_t minCm,const char* kind,uint32_t seq){
    auto& ps=e->client->ps;const float u=Upm();
    kja_unstick::Config c;c.max_radius=float(req.radius_cm?req.radius_cm:150u)/100.f*u;
    c.min_radius=force?float(minCm)/100.f*u:0.f;if(c.max_radius<c.min_radius+16.f)c.max_radius=c.min_radius+16.f;
    kja_unstick::Box doors[8];const int n=Doors(e,doors,8);
    kja_unstick::V3 avoid{req.avoid[0]*u,req.avoid[1]*u,req.avoid[2]*u+FeetOffset()};
    const kja_unstick::V3 from{ps.origin[0],ps.origin[1],ps.origin[2]};
    World wd{e};
    const auto r=kja_unstick::search(wd,from,{e->mins[0],e->mins[1],e->mins[2]},{e->maxs[0],e->maxs[1],e->maxs[2]},c,doors,n,
        req.have_avoid?&avoid:nullptr);
    if(seq)st.ack_seq=seq;
    if(!r.ok){
        ++st.failures;st.result=w::Result::failed;st.moved_m=0;
        gi.Printf("FREEZE02 JA nudge failed kind=%s why=%s force=%d min_cm=%u seq=%u tried=%d traces=%d budget=%d doors=%d "
            "feet=(%.3f,%.3f,%.3f)\n",kind,w::why_name(why),int(force),force?minCm:0u,seq,r.tried,r.traces,int(r.budget),n,
            double(from.x/u),double(from.y/u),double((from.z-FeetOffset())/u));
        Publish(e);return false;
    }
    const float dz=r.at.z-from.z,moved=std::sqrt(r.distance*r.distance+dz*dz);
    gi.unlinkentity(e);
    ps.origin[0]=r.at.x;ps.origin[1]=r.at.y;ps.origin[2]=r.at.z;VectorCopy(ps.origin,e->currentOrigin);
    VectorClear(ps.velocity);ps.groundEntityNum=r.ground>=0?r.ground:ENTITYNUM_NONE;
    ps.pm_time=0;ps.pm_flags&=~(PMF_TIME_KNOCKBACK|PMF_JUMP_HELD);ps.forceJumpZStart=0;
    if(moved>=1.f)ps.eFlags^=EF_TELEPORT_BIT;
    PlayerStateToEntityState(&ps,&e->s);gi.linkentity(e);
    haveRef=false;intentMs=0;groundlessMs=0;
    ++st.nudges;st.result=moved>=.5f?w::Result::moved:w::Result::clear;st.moved_m=moved/u;
    gi.Printf("FREEZE02 JA nudge kind=%s why=%s force=%d min_cm=%u seq=%u d=%.2fm dz=%.2fm from=(%.3f,%.3f,%.3f) "
        "to=(%.3f,%.3f,%.3f) ground=%s open=%d door=%d avoid=%d tried=%d traces=%d hb=%u\n",kind,w::why_name(why),int(force),
        force?minCm:0u,seq,double(moved/u),double(dz/u),double(from.x/u),double(from.y/u),double((from.z-FeetOffset())/u),
        double(r.at.x/u),double(r.at.y/u),double((r.at.z-FeetOffset())/u),EntName(r.ground),r.open,int(r.in_door),
        int(req.have_avoid!=0),r.tried,r.traces,hbCount);
    Publish(e);return true;
}
}

// Every K2->JA hand-back (ReleaseFollow: the first live frame after following).
static void KJA_Freeze02Handback(gentity_t* ent){
    using namespace kja_freeze02_ja;
    if(!ent||!ent->client)return;
    read();if(!enabled())return;
    hbTime=level.time;++hbCount;hbNudges=0;haveRef=false;intentMs=0;groundlessMs=0;st.handbacks=hbCount;
    auto& ps=ent->client->ps;
    // SP's one-unit brush-plane clearance (ReleaseFollow skips it once safe() latched): only when the exact pose is solid,
    // and only with the grace self-check on (without it this is the v002 behaviour plus the F0 line).
    bool lifted=false;trace_t t;
    gi.trace(&t,ps.origin,ent->mins,ent->maxs,ps.origin,ent->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    const int exactSolid=t.startsolid||t.allsolid?t.entityNum:-1;
    if(exactSolid>=0&&(req.flags&w::cfg_grace)){vec3_t up={ps.origin[0],ps.origin[1],ps.origin[2]+1.f};
        gi.trace(&t,up,ent->mins,ent->maxs,up,ent->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
        if(!t.startsolid&&!t.allsolid){gi.unlinkentity(ent);VectorCopy(up,ps.origin);VectorCopy(up,ent->currentOrigin);
            gi.linkentity(ent);lifted=true;}}
    const Hull h=Probe(ent);
    if(req.flags&w::cfg_hull_log){char why[64];
        Com_sprintf(why,sizeof(why),"handback exact_solid=%d(%s) lifted=%d",int(exactSolid>=0),EntName(exactSolid),int(lifted));
        LogHull(ent,nullptr,why,h);}
    if((req.flags&w::cfg_grace)&&(h.solid||!h.ground||h.open<=1)){++hbNudges;
        Nudge(ent,w::Why::handback,false,0,h.solid?"solid":!h.ground?"groundless":"wedged",0);}
    else Publish(ent);
}
// Every live ClientThink (before Pmove).
static void KJA_Freeze02Think(gentity_t* ent,usercmd_t* cmd){
    using namespace kja_freeze02_ja;
    if(!ent||!ent->client)return;
    read();
    const int now=level.time,dt=lastTime<0?0:std::min(std::max(now-lastTime,0),250);lastTime=now;
    if(!enabled()){haveRef=false;intentMs=groundlessMs=0;return;}
    const bool active=live&&!follow&&!frozen&&!kja_handoff_ja::moving();
    // Bridge requests (forced): watchdog / cycle / f10. Wait up to 3 s for JA to own the body again.
    if(req.nudge_seq&&req.nudge_seq!=acked){
        if(reqSeen<0)reqSeen=now;
        if(active){const uint32_t seq=req.nudge_seq;acked=seq;reqSeen=-1;
            Nudge(ent,req.why,req.force!=0,req.min_cm,"request",seq);}
        else if(now-reqSeen>3000){acked=req.nudge_seq;reqSeen=-1;st.ack_seq=acked;st.result=w::Result::expired;st.moved_m=0;
            gi.Printf("FREEZE02 JA request expired seq=%u why=%s (JA never owned the body)\n",acked,w::why_name(req.why));Publish(ent);}
    }
    if(!active){haveRef=false;intentMs=groundlessMs=0;return;}
    auto& ps=ent->client->ps;
    const bool intent=cmd&&(cmd->forwardmove||cmd->rightmove||cmd->upmove>0);
    if(!haveRef||Distance(ps.origin,ref)>=2.f){VectorCopy(ps.origin,ref);haveRef=true;intentMs=0;}
    else if(intent)intentMs+=dt;
    if(ps.groundEntityNum==ENTITYNUM_NONE&&std::fabs(ps.origin[2]-lastZ)<.5f)groundlessMs+=dt;else groundlessMs=0;
    lastZ=ps.origin[2];
    const bool grace=hbTime>=0&&now-hbTime<=int(req.grace_ms);
    const bool recent=hbTime>=0&&now-hbTime<=10000;
    if((req.flags&w::cfg_hull_log)&&intentMs>=500&&now-hullLogTime>=1000&&(recent||groundlessMs>=150)){
        hullLogTime=now;LogHull(ent,cmd,"immobile",Probe(ent));}
    if(!(req.flags&w::cfg_grace)||!grace||hbNudges>=req.max_nudges)return;
    const char* kind=nullptr;
    trace_t t;gi.trace(&t,ps.origin,ent->mins,ent->maxs,ps.origin,ent->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    if(t.startsolid||t.allsolid)kind="solid";
    else if(groundlessMs>=150)kind="groundless";
    else if(intentMs>=400&&now-wedgeChecked>=200){wedgeChecked=now;const Hull h=Probe(ent);if(!h.ground||h.open<=1)kind="wedged";}
    if(kind){++hbNudges;Nudge(ent,w::Why::grace,false,0,kind,0);}
}
