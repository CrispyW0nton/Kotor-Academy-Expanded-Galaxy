#pragma once
// FOUNDRYAI01 v001 (Claude lane, 2026-11-07): NPC grenade lob planning, pure math (offline-tested). Used by
// kja_npcmodes_impl_NPCMODES01_v001.inl plan(). Director Nov 7: throw "when the target is in cover, clumped or out of line of
// sight". NPCMODES01 v003 refused every throw without a straight weapon->eye line and only tried one 1.2 s arc aimed at the
// target's current feet (the live Nov 7 log: 2 offers, both "consumed=0 reason=JA_rejected"). Now: no straight-LOS
// requirement (a clear ARC is the safety gate: never through walls), up to four arc heights, the landing led by the target's
// velocity (clamped), and every rejection reports why. The projectile/effect path is unchanged (GRENADE01 owns it).
#include <cmath>

namespace kja_fai01_gren {
enum Why : int { W_OK=0,W_IDENTITY,W_RANGE,W_START,W_ARC,W_FRIENDS,W_SELF,W_COUNT };
inline const char* why_name(int w){static const char* n[]={"ok","identity","range","start_solid","arc_blocked","friendly_in_blast","self_in_blast"};
    return w>=0&&w<W_COUNT?n[w]:"?";}
// Flight times tried, base first, then higher and flatter arcs (ms, clamped 800..2500).
inline int flights(int base_ms,int out[4]){
    const int c[4]={base_ms,base_ms*3/2,base_ms*4/5,base_ms*2};int n=0;
    for(int k=0;k<4;++k){int v=c[k]<800?800:c[k]>2500?2500:c[k];bool dup=false;for(int j=0;j<n;++j)if(out[j]==v)dup=true;if(!dup)out[n++]=v;}
    return n;
}
// Lead the landing by the target's horizontal velocity over the flight, capped (units = the caller's).
inline void lead(const float target[3],const float vel[3],float flight_s,float cap,float out[3]){
    float dx=vel[0]*flight_s,dy=vel[1]*flight_s;const float l=std::sqrt(dx*dx+dy*dy);
    if(l>cap&&l>1e-3f){dx*=cap/l;dy*=cap/l;}
    out[0]=target[0]+dx;out[1]=target[1]+dy;out[2]=target[2];
}
// Initial velocity that lands at 'end' after flight_s under gravity g (z up).
inline void velocity(const float start[3],const float end[3],float flight_s,float g,float v[3]){
    for(int a=0;a<3;++a)v[a]=(end[a]-start[a])/flight_s;v[2]+=.5f*g*flight_s;
}
// Apex height above the start (for the log / tests).
inline float apex(const float v[3],float g){return v[2]>0.f?v[2]*v[2]/(2.f*g):0.f;}
}
