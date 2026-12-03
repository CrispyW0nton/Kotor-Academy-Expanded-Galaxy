// GPL-2.0-only. CHOKEAIR13O (Claude, Nov 15 2026). Include after the JKA game headers (kja_stun_body_GRIP01_v002.h does).
// Director (13n): "almost all of the time when choking an enemy and brining them to the air the ground choke animation still stays
// playing. We need to detect when they are held in the air and play the jka grip choke animation. When they are on the ground they
// play the kotor choke animation."
// Cause (13n live log, 5 lifts): JA already picked the JKA air choke for every held frame (GRIPOBS out=1322/1322 for the whole
// hold), but the bridge rejected the JA pose of a choke-held NPC on ~90 % of K2 frames ("ENEMY01 pose ... reject=transform"):
// STASIS13K's status() publishes ps.origin and the frozen view yaw, while the same frame's pose block carries the captured render
// origin and render yaw (kja_pose.cpp KJA_PublishNpcPoses); validate_npc (bridge npc_pose_core_ENEMY01_v002.h:24-26) demands
// agreement within 1e-4. With no JA pose on the K2 body, K2's own (grounded) choke clip drew on the lifted body, and CRUSH02 could
// not own the grounded case either (its Key needs a paired pose).
#pragma once
#include <cmath>
namespace kja_chokeair13o {
constexpr int MaxSlots=16;
constexpr float AirAbove=8.f,GroundBelow=2.f,Probe=64.f; // units; JKA grip and STUN01 lifts are 24 u
inline cvar_t* pose_switch(){static cvar_t* c=gi.cvar("kja_choke_pose_transform","1",CVAR_ARCHIVE);return c;}
inline cvar_t* trace_switch(){static cvar_t* c=gi.cvar("kja_choke_air_trace","1",CVAR_ARCHIVE);return c;}
inline void config_once(){
    static bool done=false;if(done)return;done=true;
    gi.Printf("CHOKEAIR13O JA config pose_transform=%d air_trace=%d air_above=%.0f ground_below=%.0f probe=%.0f\n",
        pose_switch()->integer,trace_switch()->integer,double(AirAbove),double(GroundBelow),double(Probe));
}
struct Air {int air=-1;float clearance=0;}; // -1 = not decided yet (reset with the reaction state on release)
// Box-traced height of the body above whatever is under it, in units: Probe when nothing is within Probe, 0 when embedded.
inline float clearance(gentity_t* e){
    const playerState_t& ps=e->client->ps;vec3_t start,end;VectorCopy(ps.origin,start);VectorCopy(ps.origin,end);end[2]-=Probe;
    trace_t tr;gi.trace(&tr,start,e->mins,e->maxs,end,e->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    if(tr.startsolid||tr.allsolid)return 0.f;
    return tr.fraction>=1.f?Probe:tr.fraction*Probe;
}
// The one air/ground truth for a choked NPC: its real height above the floor under it, with hysteresis (air above 8 u, ground
// again below 2 u), never ps.groundEntityNum. kja_choke_air_trace 0 = the 13n rule (groundEntityNum). Logged on change only.
inline bool airborne(gentity_t* e,Air& a){
    config_once();
    if(!e||!e->client)return false;
    const bool legacy=e->client->ps.groundEntityNum==ENTITYNUM_NONE;
    if(!trace_switch()->integer){a.air=-1;return legacy;}
    const float c=clearance(e);a.clearance=c;
    const int was=a.air;
    if(was<0)a.air=c>(AirAbove+GroundBelow)*.5f?1:0;
    else if(was&&c<GroundBelow)a.air=0;
    else if(!was&&c>AirAbove)a.air=1;
    if(a.air!=was)gi.Printf("CHOKEAIR13O JA air actor=%d air=%d clearance=%.1f ground_entity=%d\n",
        e->s.number,a.air,double(c),legacy?0:1);
    return a.air==1;
}
// The K2-visible transform of a choke-held NPC (called right after STASIS13K's status override): the same frame's published pose
// transform of this very body (render origin and render yaw), so the JA pose block and the status record agree by construction and
// the bridge draws the JA choke; plus the GROUND flag from airborne(), which the bridge's CRUSH02 standing rule reads. No pose this
// frame, not a choke, or kja_choke_pose_transform 0 keeps STASIS13K's server transform exactly. Logged on change per slot.
template<class Status>
inline void stasis_status(int slot,uint32_t id,bool choke,bool samePose,const float feet[3],float yaw,const Air& a,
                          uint32_t groundBit,Status& st){
    static int last[MaxSlots]={-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
    int source=0; // 0 not a choke hold, 1 server (STASIS13K), 2 pose
    if(choke){
        config_once();source=1;
        if(pose_switch()->integer&&samePose&&std::isfinite(feet[0])&&std::isfinite(feet[1])&&std::isfinite(feet[2])&&std::isfinite(yaw)){
            st.feet.x=feet[0];st.feet.y=feet[1];st.feet.z=feet[2];st.yaw=yaw;source=2;
        }
        if(trace_switch()->integer&&a.air>=0){if(a.air)st.flags&=~groundBit;else st.flags|=groundBit;}
    }
    if(slot<0||slot>=MaxSlots||last[slot]==source)return;
    if(source||last[slot]>0)gi.Printf("CHOKEAIR13O JA stasis_transform slot=%d id=%08x source=%s air=%d\n",slot,id,
        source==2?"pose":source==1?"server":"released",a.air);
    last[slot]=source;
}
} // namespace kja_chokeair13o
