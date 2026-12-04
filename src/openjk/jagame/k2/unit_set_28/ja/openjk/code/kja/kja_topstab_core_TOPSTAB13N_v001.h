#pragma once
// GPL-2.0-only. TOPSTAB13N v001 (Claude 2026-11-14): pure policy of the 13n creature top-stab lane. No engine calls, no globals;
// offline-tested by proof/tests_TOPSTAB13N_v001.cpp. Director (13m session): "fighting creatures with lightsabers doesn't feel right
// still, its hard to slice them and the stab move on top of them doesn't work consistently enough"; addenda: "Make sure that while doing
// the top stab on creature's backs we can't fall off", "For top stabs we should be able to see it happen in first person too".
// Users: kja_mesh_surface_game_MESHCOLL02_v001.inl and kja_creature_CREATURE02_v001.inl (JA unit NPC185). Positions in K2 metres.
#include "mesh_collision_core_MESHCOLL01_v001.h"
#include <cstdint>
#include <cmath>
#include <algorithm>
namespace kja_ts13n {
using kja_mesh::V;
// ---- footprint landing (kja_footing13n) --------------------------------------------------------------------------------
// The player's box rests on the highest walkable point of the creature under its bottom face (TOPSTAB13M footprint_top). 13m: on the
// zakkeg the box hovered 0-15 cm above that point for seconds with Pmove airborne (MESHCOLLF moving-triangle pushes), so a landing is
// admitted from the geometry itself: feet within [top - Above, top + Below] and not rising faster than RiseUps (JA units / s).
constexpr float Below=.12f,Above=.10f,RiseUps=60.f;
// Support polygon over the actor (the RIDE13J intent "no support from a box corner over empty space"): of the 5 probes inside the
// footprint (centre and 4 points at ProbeFrac of the half width), at least NeedProbes must have skin of the same actor within
// max(f_z, DropM) below the feet. Proof 1 (bind pose, proof/mesh_support_result_13N_v001.json): zakkeg 86.5 % of the resting spots above
// the back floor (13m base 0.5 %, TOPSTAB13M centre-only 53.0 %), borhek 83.0 %, boma 94.0 %, rancor 90.5 %.
constexpr float ProbeFrac=.6f,DropM=.75f;constexpr int NeedProbes=1;
inline void probes(V centre,V half,V out[5]){
    out[0]=centre;const float x=half.x*ProbeFrac,y=half.y*ProbeFrac;
    out[1]=centre+V{-x,-y,0};out[2]=centre+V{x,-y,0};out[3]=centre+V{-x,y,0};out[4]=centre+V{x,y,0};
}
inline bool window(float feet_z,float top_z,float vz_ups){return vz_ups<=RiseUps&&feet_z>=top_z-Above&&feet_z<=top_z+Below;}
// ---- edge settle -------------------------------------------------------------------------------------------------------
// The box rests on the creature with every probe over a drop (only its rim touches): a short inward slide (SettleMps toward the
// creature root, at most SettleMs per landing) moves it onto the back where the support polygon qualifies. Never vertical.
constexpr float SettleMps=1.5f;constexpr int SettleMs=600;
inline V settle_dir(V box_centre,V root){V d{root.x-box_centre.x,root.y-box_centre.y,0};const float l=std::sqrt(d.x*d.x+d.y*d.y);return l<1e-3f?V{}:d*(1.f/l);}
// ---- air entry (kja_topstab13n_air) ------------------------------------------------------------------------------------
// A press while airborne over a creature (horizontal distance <= hull radius + AirMarginM, feet at least the back floor above its
// feet) stays pending AirMs instead of 300 ms, so jumping or dropping onto the back and attacking starts the stab on landing.
constexpr int AirMs=700;constexpr float AirMarginM=.5f;
inline bool air_over(float dx,float dy,float dz,float hull_r_m,float back_floor_m){return dx*dx+dy*dy<=(hull_r_m+AirMarginM)*(hull_r_m+AirMarginM)&&dz>=back_floor_m;}
// ---- stab lock (kja_topstab13n_lock) -----------------------------------------------------------------------------------
// From the start of a creature top-stab until its chain ends, the rider's origin is a fixed offset in the frame of the support
// triangle (edge e1 = b-a, normal n, e2 = n x e1) at the anchor (barycentric u, v); the frame turns and deforms with the skin.
struct Frame{V o{},e1{},e2{},n{};bool ok=false;};
inline Frame frame(V a,V b,V c,float u,float v){
    Frame f;f.o=a*(1-u-v)+b*u+c*v;V e1=b-a;const float l1=std::sqrt(kja_mesh::dot(e1,e1));V n=kja_mesh::cross(b-a,c-a);const float ln=std::sqrt(kja_mesh::dot(n,n));
    if(l1<1e-5f||ln<1e-8f||!kja_mesh::finite(f.o))return f;
    f.e1=e1*(1.f/l1);f.n=n*(1.f/ln);if(f.n.z<0)f.n=f.n*-1;f.e2=kja_mesh::cross(f.n,f.e1);f.ok=true;return f;
}
// Yaw of the frame (its edge projected on the floor; the second edge when the first is vertical).
inline float yaw(const Frame& f){const float h=std::sqrt(f.e1.x*f.e1.x+f.e1.y*f.e1.y);return h>1e-3f?std::atan2(f.e1.y,f.e1.x):std::atan2(f.e2.y,f.e2.x);}
// The rider stays upright: his feet keep their horizontal offset from the anchor, turned by the frame's yaw change since the lock
// began, and their height above the anchor.
inline V rider_feet(const Frame& f,float hx,float hy,float height,float yaw0){
    const float d=yaw(f)-yaw0,c=std::cos(d),s=std::sin(d);return {f.o.x+c*hx-s*hy,f.o.y+s*hx+c*hy,f.o.z+height};
}
struct Lock{bool on=false;uint32_t id=0,triangle=0;float u=0,v=0,hx=0,hy=0,height=0,yaw0=0,max_err=0;int slot=-1,clipped=0;uint64_t since=0;};
// Shake deferral: while locked, the warned shake cannot come due before the lock ends plus DeferS (then the 1.2 s tell still runs).
constexpr double DeferS=.30;
inline double defer_due(double due,double now){return std::max(due,now+DeferS);}
// ---- first-person view (kja_topstab13n_fp_view) ------------------------------------------------------------------------
// JA pitch is positive looking down. During the lock the view eases (smoothstep) from the player's pitch to max(own, target) in InMs,
// holds, and after the lock eases back to the player's own pitch in OutMs; yaw is never changed (the stock stab-down keeps it).
constexpr int InMs=150,OutMs=250;
inline float smooth01(float x){x=std::max(0.f,std::min(1.f,x));return x*x*(3.f-2.f*x);}
inline float pitch_in(int now,int start,float own,float target){const float to=std::max(own,target);return own+(to-own)*smooth01(float(now-start)/float(InMs));}
inline float pitch_out(int now,int end,float from,float own){return from+(own-from)*smooth01(float(now-end)/float(OutMs));}
inline bool out_done(int now,int end){return now-end>=OutMs;}
// Largest step of an eased curve per frame at dt ms (used by the offline test: the view is never snapped).
inline float max_step(float delta,int ms,int dt){float m=0,prev=0;for(int t=dt;t<=ms+dt;t+=dt){const float s=delta*smooth01(float(t)/float(ms));m=std::max(m,std::fabs(s-prev));prev=s;}return m;}
}
// Cross-unit entry points, defined in NPC185 (kja_mesh_surface_game_MESHCOLL02_v001.inl).
bool KJA_MeshLockBegin(uint32_t id,int slot);   // anchor the rider to the current support of creature id (false = no mesh support)
void KJA_MeshLockEnd(const char* why);          // end the stab lock (log once)
bool KJA_MeshLocked(uint32_t id);               // the rider is locked to creature id
