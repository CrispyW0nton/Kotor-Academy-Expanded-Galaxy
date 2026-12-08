// Included inside the JA NPC TU after g_local.h. No damage/entity ownership mutation.
#include "mdrag13s1_wire_v004.h"
namespace mdrag13s1_ja {
inline mdrag13s1::Mapping mapping;
inline mdrag13s1::Host host;
inline mdrag13s1::Peer peer;
inline mdrag13s1::State state[mdrag13s1::Bodies];
inline int lastTime=-1;inline uint64_t nextOpen=0;
inline mdrag13s1::V collide(mdrag13s1::V a,mdrag13s1::V b,float radius,float units){
    const vec3_t start={a.x*units,a.y*units,a.z*units},end={b.x*units,b.y*units,b.z*units};
    const float r=radius*units;const vec3_t mins={-r,-r,-r},maxs={r,r,r};trace_t tr{};
    gi.trace(&tr,start,mins,maxs,end,ENTITYNUM_NONE,MASK_SOLID,G2_NOCOLLIDE,0);
    if(tr.startsolid||tr.allsolid)return a;
    return {tr.endpos[0]/units,tr.endpos[1]/units,tr.endpos[2]/units};
}
inline void frame(bool usable,float units){
    using namespace mdrag13s1;
    if(!mapping.data){const auto t=mdrag13s1::now();if(t<nextOpen)return;nextOpen=t+mdrag13s1::frequency();if(!mapping.open(false))return;}
    if(!std::isfinite(units)||units<=0)return;
    Host next{};if(!read(mapping.data->host,next))return;
    const uint64_t t=now(),f=frequency();
    const bool scope=usable&&next.mode&&fresh(next.qpc,t,f);
    const float dt=lastTime>=0&&level.time>=lastTime?float(level.time-lastTime)*.001f:0.f;
    const bool reset=lastTime>=0&&level.time<lastTime;lastTime=level.time;
    if(!peer.session){peer.session=uint32_t(t)^GetCurrentProcessId();if(!peer.session)peer.session=1;}
    for(unsigned i=0;i<Bodies;++i){auto& s=state[i];const auto& seed=next.slots[i];
        if(!scope||reset||!seed.active||seed.key.host!=next.epoch||seed.key.area!=next.area){s.clear();peer.slots[i]={};continue;}
        const bool started=!same(seed.key,s.seed.key);
        if(started&&!s.begin(seed)){peer.slots[i]={};continue;}
        if(started)gi.Printf("MDRAG13S1 JA begin target=%08x serial=%u points=15 K2_death=1\n",seed.key.target,seed.key.serial);
        const unsigned old=s.out.state;
        s.advance(seed,dt,next.mode==2,[&](V a,V b,float r){return collide(a,b,r,units);});
        peer.slots[i]=s.out;
        if(old!=s.out.state)gi.Printf("MDRAG13S1 JA end target=%08x serial=%u state=%u simulation_ms=%.0f\n",seed.key.target,seed.key.serial,s.out.state,double(s.out.elapsed*1000));
    }
    host=next;peer.qpc=t;write(mapping.data->peer,peer);
}
}
