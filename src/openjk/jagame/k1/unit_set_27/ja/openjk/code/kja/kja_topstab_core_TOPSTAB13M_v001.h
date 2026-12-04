#pragma once
// GPL-2.0-only. TOPSTAB13M v001 (Claude 2026-11-14): pure policy of the 13m creature top-stab / ride lane. No engine calls, no globals;
// offline-tested by tests_TOPSTAB13M_v001.cpp. Director after showcase 13l: "Jumping on top of larger creatures and stabbing them on the
// back still doesn't feel as smooth as it could be." Users: kja_creature_CREATURE02_v002.inl, kja_mesh_surface_game_MESHCOLL02_v002.inl,
// kja_mesh_recovery_MESHCOLLF_v002.inl (JA unit NPC185) and kja_camera_CAM01_v002.h (JA unit kja_game.cpp). Positions in K2 metres.
#include "mesh_collision_core_MESHCOLL01_v001.h"
#include <cstdint>
#include <cmath>
#include <algorithm>
namespace kja_ts13 {
using kja_mesh::V;
// ---- E: clip clock --------------------------------------------------------------------------------------------------
// Fraction of a creature top-stab clip that has played (start = level time of the start, dur = torsoAnimTimer at the start).
inline float fraction(int now,int start,int dur){if(dur<=0||now<=start)return 0.f;return std::min(1.f,float(now-start)/float(dur));}
inline bool in_window(float f,float lo,float hi){return f>=lo&&f<=hi;}
// Retimed clip length (ms) for a speed factor k: PM_SetAnimFinal uses (numFrames-1)*frameLerp/timeScaleMod.
inline int retimed_ms(int frames,int frame_ms,float k){return k>0?int(float((frames-1)*frame_ms)/k):0;}
// ---- F: chained stabs -----------------------------------------------------------------------------------------------
// A press at >= queue_at of a running stab queues the next one; it starts at start_at (100 ms blend) while support holds.
// After max_chain stabs the rider recovers for recover_ms before a new stab can start.
enum Press:int{Start=0,Queued=1,Ignored=2,Recovering=3};
struct Chain{int count=0;bool queued=false;int recover_until=0;};
inline Press press(Chain& c,bool running,float f,int now,int max_chain=3,float queue_at=.5f){
    if(!running)return now<c.recover_until?Recovering:Start;
    if(c.queued)return Ignored;
    if(f>=queue_at&&c.count<max_chain){c.queued=true;return Queued;}
    return Ignored;
}
inline bool next_due(const Chain& c,bool running,float f,float start_at=.85f){return running&&c.queued&&f>=start_at;}
inline void started(Chain& c,bool chained){c.count=chained?c.count+1:1;c.queued=false;}
// The clip ended (or was interrupted): a full chain earns the recovery; a broken chain just resets.
inline void ended(Chain& c,int now,int max_chain=3,int recover_ms=600){if(c.count>=max_chain)c.recover_until=now+recover_ms;c.count=0;c.queued=false;}
// ---- A1: support under the player's support polygon -------------------------------------------------------------------
// Clip triangle (a,b,c) to the axis-aligned footprint [cx-hx,cx+hx] x [cy-hy,cy+hy] (the bottom face of the player's box) and
// return its highest point with barycentrics (u for b, v for c, as kja_mesh::barycentric / kja_ms::anchor). False = the
// triangle does not reach under the footprint. This is where Pmove's box rests on that triangle, never an expanded corner.
struct Top{bool hit=false;V p{};float u=0,v=0;};
inline Top footprint_top(V a,V b,V c,float cx,float cy,float hx,float hy){
    V poly[16];int n=3;poly[0]=a;poly[1]=b;poly[2]=c;
    const float lim[4]={cx-hx,cx+hx,cy-hy,cy+hy};
    for(int side=0;side<4;++side){V out[16];int m=0;const bool ax=side<2;const bool lower=(side&1)==0;const float L=lim[side];
        auto inside=[&](const V& p){const float q=ax?p.x:p.y;return lower?q>=L:q<=L;};
        for(int i=0;i<n&&m<14;++i){const V& s=poly[i];const V& e=poly[(i+1)%n];const bool si=inside(s),ei=inside(e);
            if(si)out[m++]=s;
            if(si!=ei){const float qs=ax?s.x:s.y,qe=ax?e.x:e.y;const float t=(L-qs)/(qe-qs);out[m++]=s+(e-s)*t;}}
        n=m;for(int i=0;i<n;++i)poly[i]=out[i];if(!n)return {};}
    Top best;for(int i=0;i<n;++i)if(!best.hit||poly[i].z>best.p.z){best.hit=true;best.p=poly[i];}
    kja_mesh::Hit h;h.point=best.p;kja_mesh::barycentric(h,a,b,c);best.u=std::max(0.f,std::min(1.f,h.u));best.v=std::max(0.f,std::min(1.f-best.u,h.v));
    return best;
}
// Back floor: a support contact must be at least this high above the creature root (a back, never a foot or a tail on the floor).
// Proof 1 (bind pose): refuses 1.3 % borhek / 1.1 % zakkeg / 0 % boma / 2.1 % rancor of the walkable resting spots (legs, tail).
inline float back_floor_m(float hull_h_m){return std::max(.5f,.30f*hull_h_m);}
// ---- D: creature-limb push on a grounded player ------------------------------------------------------------------------
// The skin displacement of one native sample becomes: no raw position step (the exit search resolves the overlap, sideways first,
// at most lift_cap up), plus a horizontal shove velocity of at most shove_cap m/s along the push.
struct Shove{float vx=0,vy=0,speed=0;};
inline Shove limb_shove(V delta,float dt,V away,float shove_cap=6.f){
    float hx=delta.x,hy=delta.y,h=std::sqrt(hx*hx+hy*hy);
    if(h<.01f){hx=away.x;hy=away.y;h=std::sqrt(hx*hx+hy*hy);if(h<1e-4f)return {};}
    const float len=std::sqrt(kja_mesh::dot(delta,delta));const float speed=std::min(shove_cap,len/std::max(.02f,dt));
    return {hx/h*speed,hy/h*speed,speed};
}
// Raise the velocity component along the shove to the shove speed (never slows the player, never adds a vertical part).
inline void apply_shove(float* vel_xy,const Shove& s,float units_per_metre){
    if(s.speed<=0)return;const float dx=s.vx/s.speed,dy=s.vy/s.speed,want=s.speed*units_per_metre,along=vel_xy[0]*dx+vel_xy[1]*dy;
    if(along<want){vel_xy[0]+=dx*(want-along);vel_xy[1]+=dy*(want-along);}
}
// ---- C: ride hold re-snap reach --------------------------------------------------------------------------------------
inline float resnap_reach(float f_z,float push_m){return std::max(f_z,std::min(push_m+.10f,.60f));}
// ---- B: landing settle -----------------------------------------------------------------------------------------------
constexpr float SettleVelocity=.35f;constexpr int SettleMs=250;constexpr float SettleMove=.5f;
// ---- H: stamped stabs hasten the warned shake ------------------------------------------------------------------------
inline double hasten(double due,double now,int stamped,int threshold=2,double in_s=2.0){return stamped>=threshold?std::min(due,now+in_s):due;}
// ---- G: camera kick (degrees) after a stamped hit; attack 30 ms then linear decay to 0 at ms ----------------------------
inline float kick_deg(float t_ms,float deg=1.2f,float ms=180.f){
    if(t_ms<0||t_ms>=ms||deg<=0)return 0.f;const float attack=std::min(30.f,ms*.5f);
    return t_ms<attack?deg*t_ms/attack:deg*(1.f-(t_ms-attack)/(ms-attack));
}
// ---- I: riding camera ------------------------------------------------------------------------------------------------
// w eases 0..1 over ease_s while supported on a creature, back to 0 when not. Boom: focus + lift, pitch raised by pitch_deg,
// length + extra. Returns the new boom endpoint for an original focus->camera vector (z up).
inline float ride_weight(float w,bool riding,float dt,float ease_s=.4f){
    if(!(dt>0))return w;const float step=dt/std::max(.05f,ease_s);return riding?std::min(1.f,w+step):std::max(0.f,w-step);
}
inline float smooth(float w){return w*w*(3.f-2.f*w);}
inline V ride_boom(V boom,float w,float pitch_deg=10.f,float extra_m=.6f){
    const float h=std::sqrt(boom.x*boom.x+boom.y*boom.y),len=std::sqrt(kja_mesh::dot(boom,boom));
    if(len<1e-4f||w<=0)return boom;
    const float pitch=std::atan2(boom.z,std::max(1e-4f,h))+smooth(w)*pitch_deg*3.14159265f/180.f;
    const float L=len+smooth(w)*extra_m;const float hx=h>1e-4f?boom.x/h:1.f,hy=h>1e-4f?boom.y/h:0.f;
    const float pc=std::cos(std::min(1.45f,pitch)),ps=std::sin(std::min(1.45f,pitch));
    return {hx*L*pc,hy*L*pc,L*ps};
}
}
// Cross-unit entry points (SP game and cgame live in one DLL). Defined in NPC185 (creature / mesh glue) and kja_game.cpp (camera).
bool KJA_MeshRideView();                                     // supported on a creature mesh (riding camera)
bool KJA_MeshSupportPoint(uint32_t id,float* point_units,float* normal); // current support anchor on the live skin, JA units
void KJA_MeshShakeHaste(uint32_t id);                        // H: waive the minimum ride before the warned shake of this support
float KJA_TopStabKickDeg();                                  // G: current camera kick (third person only)
int KJA_TopStabCgTime();                                     // cgame clock for Ghoul2 pauses (defined in kja_camera_CAM01_v002.h)
