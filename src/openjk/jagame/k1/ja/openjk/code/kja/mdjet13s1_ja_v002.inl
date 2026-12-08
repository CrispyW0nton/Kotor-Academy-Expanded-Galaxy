// Original MDJET13S1; included by kja_game.cpp after jump13r_ja_v004.inl.
// Source candidate, default closed at the K2 producer. Does not change engine/mode ownership.
#include "mdjet13s1_wire_v002.h"
namespace mdjet13s1_ja {
namespace mc=mdjet13s1_core;namespace mw=mdjet13s1_wire;
mw::Channel channel;mc::Flight flight;uint64_t retry=0;mc::Receiver receiver;
mc::Phase logged=mc::Idle;vec3_t base{};
void status(const mw::Request& p,bool thrust){
    if(!channel.data)return;mw::Status s;s.qpc=kja::now();s.session=p.session;s.actor=p.actor;s.area=p.area;s.epoch=p.epoch;s.serial=p.serial;
    s.phase=uint32_t(flight.phase);s.thrust=thrust;mw::write(channel.data->ja,s);
    if(logged!=flight.phase){logged=flight.phase;gi.Printf("MDJET13S1 actor=%08x burst=%u phase=%u thrust=%d\n",p.actor,p.serial,unsigned(logged),int(thrust));}
}
bool landing(pmove_t* pm,const vec3_t origin,float units,trace_t& tr){
    vec3_t top,down;VectorCopy(origin,top);VectorCopy(origin,down);top[2]+=.025f*units;down[2]-=.10f*units;
    gi.trace(&tr,top,pm->mins,pm->maxs,down,pm->gent->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    return !tr.startsolid&&!tr.allsolid&&tr.fraction<1&&tr.plane.normal[2]>=MIN_WALK_NORMAL&&std::fabs(tr.endpos[2]-origin[2])<=.02f*units;
}
bool corridor(pmove_t* pm,const vec3_t origin,float units){
    vec3_t apex;VectorCopy(origin,apex);apex[2]+=mc::RiseM*units;trace_t tr;
    gi.trace(&tr,origin,pm->mins,pm->maxs,apex,pm->gent->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    return !tr.startsolid&&!tr.allsolid&&tr.fraction==1;
}
}
bool MDJet13S1_Move(pmove_t* pm,bool duel){
    using namespace mdjet13s1_ja;
    if(!pm||!pm->gent||!pm->ps||pm->gent->s.number||!pm->gent->client)return false;
    const auto now=GetTickCount64();mw::Request p{};
    if(!channel.data&&now>=retry){retry=now+250;channel.open(false);}
    const bool have=channel.data&&mw::read(channel.data->k2,p)&&mw::fresh(p.qpc,kja::now(),kja::frequency());
    kja_loadout load{};kja_get_loadout(&input,&load);auto ent=pm->gent;
    const float units=mapping.data?mapping.data->units_per_metre:0;
    mc::Context c;c.now=now;c.session=p.session;c.actor=p.actor;c.area=p.area;c.epoch=p.epoch;c.serial=p.serial;c.anchor=p.anchor;
    c.enabled=have&&p.enabled;c.feat=p.feat!=0;c.landing=p.landing!=0;
    c.ground=pm->ps->groundEntityNum!=ENTITYNUM_NONE;
    c.world=have&&KJA_GameEnabled()&&live&&!frozen&&!follow&&!duel&&kja::fresh(input)&&kja::live(input)&&
        input.combat_mode==KJA_COMBAT_ACTION&&kja_valid_loadout(&load)&&p.actor==load.player_id&&
        KJA_VertRankAuthorized(p.actor,p.epoch)&&!kja_handoff_ja::moving()&&ent->health>0&&!KJA_CombatPlayerDead()&&
        !KJA_NpcHeld(ent)&&!KJA_NpcFrozen(ent)&&!KJA_RancorHeld(ent)&&!PM_InKnockDown(pm->ps)&&
        pm->ps->pm_type==PM_NORMAL&&std::isfinite(units)&&units>0&&uint32_t(uint32_t(now)-p.issued_ms)<mc::TimeoutMs;
    bool offer=false;if(have){auto previous=receiver.session;offer=receiver.offer(p.session,p.serial,c.enabled&&c.world&&c.feat&&c.landing,p.issued_ms,uint32_t(now));
        if(previous!=receiver.session)flight.abort();}
    if(!c.world||!c.enabled||!c.feat||!c.landing){if(flight.active())flight.abort();status(p,false);return false;}
    if(!flight.active()&&offer){
        mc::Vec feet{pm->ps->origin[0]/units,pm->ps->origin[1]/units,(pm->ps->origin[2]+pm->mins[2])/units};
        base[0]=p.anchor.x*units;base[1]=p.anchor.y*units;base[2]=p.anchor.z*units-pm->mins[2];
        trace_t floor;usercmd_t check=pm->cmd;check.upmove=127;
        c.clear=mc::same(feet,p.anchor)&&landing(pm,base,units,floor)&&corridor(pm,base,units)&&KJA_VertCanJump(ent,&check);
        if(!flight.begin(c)){status(p,false);return false;}
    }
    if(!flight.active()){status(p,false);return false;}
    trace_t floor;c.clear=landing(pm,base,units,floor); // revalidate actual JA walkable floor, in addition to K2's fresh anchor
    auto plan=flight.step(c);
    if(plan.phase==mc::Aborted){status(p,false);return false;} // native gravity resumes; no unvalidated teleport
    vec3_t next;VectorCopy(base,next);next[2]+=plan.height*units;
    trace_t tr;gi.trace(&tr,pm->ps->origin,pm->mins,pm->maxs,next,ent->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    if(tr.startsolid||tr.allsolid||tr.fraction<1){flight.abort();status(p,false);return false;}
    if(plan.land){
        if(!landing(pm,base,units,floor)){flight.abort();status(p,false);return false;}
        VectorCopy(floor.endpos,next);pm->ps->groundEntityNum=floor.entityNum;pm->ps->pm_flags&=~PMF_JUMPING;
    }else {pm->ps->groundEntityNum=ENTITYNUM_NONE;pm->ps->pm_flags|=PMF_JUMPING;}
    // The whole path was hull swept, with fixed x/y. No air steering or arbitrary destination is accepted.
    VectorCopy(next,pm->ps->origin);VectorClear(pm->ps->velocity);
    pm->ps->commandTime=pm->cmd.serverTime;pm->cmd.forwardmove=pm->cmd.rightmove=pm->cmd.upmove=0;
    pm->cmd.buttons&=~(BUTTON_ATTACK|BUTTON_ALT_ATTACK);pm->cmd.generic_cmd=0;
    status(p,plan.thrust);return true;
}
