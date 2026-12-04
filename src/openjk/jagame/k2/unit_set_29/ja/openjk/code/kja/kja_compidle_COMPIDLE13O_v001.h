#pragma once
// GPL-2.0-only. COMPIDLE13O v001 (Claude 2026-11-15, build 13o): calm companions near the player, pure and offline-testable.
//
// Director (13n): "the companions don't stay idle well when they are nearby, they are constantly running around me".
// Cause (LANES13O/COMPIDLE13O report): FOLLOW02's idle preset slot and its "acceptable spot" shoulder test are rotated by the
// leader's facing on every think, so turning the camera while standing still moves the slot or puts the ally "in front":
// it leaves STOP for IDLE/SIDESTEP at the K2 run rate (6-8 m/s) 1-3 m from the player.
//
// This layer runs AFTER kja_follow::step (the trail keeps recording) and decides per think:
//   FOLLOW       - FOLLOW02 unchanged (player far, or no settled spot yet)
//   FOLLOW_WALK  - FOLLOW02 target, but walking pace (player idle and within far_m: never run when close)
//   HOLD         - stand on a world-space spot chosen ONCE per stop; facing = the player's general heading, re-chosen only
//                  after the player has looked more than turn_deg away for turn_ms (small turn in place)
//   SHIFT        - walk to a new spot chosen once: out of the player's path, out of his line of fire, or out of his
//                  personal space; then HOLD again
// HOLD/SHIFT end when the player leaves far_m (hysteresis against enter_m), on combat, solo, or a trail reset of type
// init/area/leader/teleport/solo. No engine, no globals, no allocation. Units: metres, m/s, ms, radians (FOLLOW02 axes).
#include <cstdint>
#include <cmath>

namespace kja_compidle {

enum Mode : uint8_t { MODE_FOLLOW=0, MODE_HOLD=1, MODE_SHIFT=2, MODE_COUNT };
enum Act : uint8_t { ACT_FOLLOW=0, ACT_FOLLOW_WALK=1, ACT_HOLD=2, ACT_SHIFT=3 };
enum Why : uint8_t { WHY_NONE=0, WHY_SETTLE, WHY_FAR, WHY_PATH, WHY_LOS, WHY_PERSONAL, WHY_ARRIVED, WHY_TIMEOUT, WHY_COMBAT,
    WHY_RESET, WHY_SOLO, WHY_OFF, WHY_NO_SPOT, WHY_COUNT };

struct Config {                 // kja.cfg kja_compidle13o_* (defaults here = the cvar defaults)
    float near_m=1.4f;          // _near_m: a settled spot is never closer than this (FOLLOW02 accepts spots from 1.35 m)
    float enter_m=4.0f;         // _enter_m: the player idle and the ally within this -> stand where it is
    float far_m=6.0f;           // _far_m: the player beyond this (for leave_ms) -> FOLLOW02 again; walk cap applies inside
    float personal_m=1.0f;      // _personal_m: the player inside this for personal_ms while he is idle -> step out
    float los_m=0.6f;           // _los_m: lateral half-width of the player's line of fire
    float path_m=1.0f;          // _path_m: lateral half-width of the player's path
    float shift_margin_m=0.6f;  // a SHIFT spot clears the path / line of fire by this much
    float turn_deg=70.f;        // _turn_deg: re-face once the player's heading stayed this far away ...
    uint32_t turn_ms=1500;      // _turn_ms: ... for this long
    uint32_t settle_ms=250;     // player idle this long before a spot is chosen
    uint32_t leave_ms=300;      // player beyond far_m this long before following
    uint32_t los_ms=600;        // _los_ms: in the line of fire this long (ranged weapon or firing)
    uint32_t path_ms=150;       // in the moving player's path this long
    uint32_t personal_ms=600;
    uint32_t shift_ms=3000;     // a SHIFT that has not arrived by then holds where it is
    uint32_t retry_ms=1500;     // after a SHIFT found no clear spot
    float idle_mps=0.5f;        // player counts as idle below this
    float path_mps=1.0f;        // player counts as walking into the ally above this
    float path_ahead_m=3.0f;    // path corridor length ahead of the moving player
    float los_min_m=1.0f,los_max_m=12.f;
    float arrive_m=0.3f;        // SHIFT arrival
    float drift_m=0.6f;         // HOLD: pushed further than this from the spot -> the spot becomes where it stands (never walks back)
    bool los=true,path=true;    // _los, _path
};

using ClearFn=bool(*)(void* ctx,const float from[3],const float to[3]);   // engine: hull + ground trace; nullptr = always clear

struct In {
    Config cfg;
    uint32_t now_ms=0;
    bool enabled=true;          // kja_compidle13o
    bool combat=false;          // the ally has an enemy / is aiming this think
    bool solo=false;            // K2 solo/stay
    bool reset=false;           // FOLLOW02 reset of type init/area/leader/teleport/solo this think
    bool leader_ground=true;
    bool leader_ranged=false;   // player holds a ranged weapon or is firing
    float leader_pos[3]{},leader_vel[2]{};
    float leader_yaw=0.f;       // body facing (FOLLOW02's leader_yaw)
    float view_yaw=0.f;         // view direction (line of fire)
    float ally_pos[3]{};
    float ally_yaw=0.f;
    float walk_mps=1.5f;        // ally walking speed (template walk rate), capped by walk_cap_mps
    float walk_cap_mps=2.0f;    // FOLLOW02's clean walk ceiling (kja_comp_run_mps)
    ClearFn clear=nullptr;void* ctx=nullptr;
};

struct State {                  // one per ally slot; value-initialise to start fresh
    Mode mode=MODE_FOLLOW;
    float spot[3]{};float heading=0.f;
    uint32_t idle_since=0,far_since=0,los_since=0,path_since=0,near_since=0,turn_since=0,shift_until=0,retry_at=0;
    bool idle=false,have_idle=false,have_far=false,have_los=false,have_path=false,have_near=false,have_turn=false;
    uint32_t holds=0,shifts=0,turns=0,no_spot=0;
};

struct Out {
    Act act=ACT_FOLLOW;
    Mode from=MODE_FOLLOW,mode=MODE_FOLLOW;bool changed=false;Why why=WHY_NONE;
    float target[3]{};          // SHIFT: the spot
    float desired_yaw=0.f;      // HOLD: heading; SHIFT: travel direction
    float speed_mps=0.f;        // SHIFT / FOLLOW_WALK cap
    float dist_leader_m=0.f,lead_mps=0.f;
    bool turned=false;          // HOLD re-faced this think
};

inline const char* mode_name(unsigned m){static const char* n[]={"follow","hold","shift"};return m<MODE_COUNT?n[m]:"?";}
inline const char* why_name(unsigned w){
    static const char* n[]={"none","settle","far","path","los","personal","arrived","timeout","combat","reset","solo","off","no_spot"};
    return w<WHY_COUNT?n[w]:"?";
}

namespace detail {
constexpr double TWO_PI=6.283185307179586;
inline float wrap(float a){return std::isfinite(a)?float(std::remainder(double(a),TWO_PI)):0.f;}
inline float len2(float x,float y){return std::sqrt(x*x+y*y);}
// dwell timer: true once `cond` has held for `ms` (since/have keep the start)
inline bool dwell(bool cond,uint32_t now,uint32_t ms,uint32_t& since,bool& have){
    if(!cond){have=false;return false;}
    if(!have){have=true;since=now;}
    return uint32_t(now-since)>=ms;
}
// Lateral offset of p from the ray (o, unit d): ahead along d and signed lateral (> 0 = left of d).
inline void ray_coords(const float o[3],const float d[2],const float p[3],float& ahead,float& lat){
    const float x=p[0]-o[0],y=p[1]-o[1];ahead=x*d[0]+y*d[1];lat=d[0]*y-d[1]*x;
}
} // namespace detail

// SHIFT spot out of a corridor (ray o,d with half-width w): same side first (the shorter walk), then the other side.
inline bool corridor_spot(const In& in,const float o[3],const float d[2],float w,float out[3]){
    using namespace detail;
    float ahead=0.f,lat=0.f;ray_coords(o,d,in.ally_pos,ahead,lat);
    const float side=lat>=0.f?1.f:-1.f,need=w+in.cfg.shift_margin_m;
    const float left[2]={-d[1],d[0]};
    const float cand[2]={side*need-lat,-side*need-lat};          // lateral displacement for each candidate
    for(float dl:cand){
        float p[3]={in.ally_pos[0]+left[0]*dl,in.ally_pos[1]+left[1]*dl,in.ally_pos[2]};
        if(len2(p[0]-in.leader_pos[0],p[1]-in.leader_pos[1])<in.cfg.near_m)continue;   // never into his personal space
        if(!in.clear||in.clear(in.ctx,in.ally_pos,p)){out[0]=p[0];out[1]=p[1];out[2]=p[2];return true;}
    }
    return false;
}
// SHIFT spot out of personal space: along the ally's own bearing from the player, then +/-45 degrees.
inline bool personal_spot(const In& in,float out[3]){
    using namespace detail;
    float bx=in.ally_pos[0]-in.leader_pos[0],by=in.ally_pos[1]-in.leader_pos[1];float l=len2(bx,by);
    if(l<1e-3f){bx=-std::cos(in.leader_yaw);by=-std::sin(in.leader_yaw);l=1.f;}
    const float base=std::atan2(by,bx),r=in.cfg.near_m+.8f;
    const float offs[3]={0.f,.785398163f,-.785398163f};
    for(float a:offs){
        const float t=base+a;float p[3]={in.leader_pos[0]+std::cos(t)*r,in.leader_pos[1]+std::sin(t)*r,in.ally_pos[2]};
        if(!in.clear||in.clear(in.ctx,in.ally_pos,p)){out[0]=p[0];out[1]=p[1];out[2]=p[2];return true;}
    }
    return false;
}

inline Out step(State& s,const In& in){
    using namespace detail;
    const Config& c=in.cfg;Out o;o.from=s.mode;
    const float* L=in.leader_pos;const float* A=in.ally_pos;
    const float dL=len2(A[0]-L[0],A[1]-L[1]),vL=len2(in.leader_vel[0],in.leader_vel[1]);
    o.dist_leader_m=dL;o.lead_mps=vL;
    const uint32_t now=in.now_ms;
    auto go=[&](Mode m,Why w){if(s.mode!=m){o.changed=true;o.why=w;}s.mode=m;};
    auto hold_here=[&](Why w){s.spot[0]=A[0];s.spot[1]=A[1];s.spot[2]=A[2];
        // facing: keep the ally's own facing when it is already near the player's heading (no needless turn)
        s.heading=std::fabs(wrap(in.leader_yaw-in.ally_yaw))<c.turn_deg*float(TWO_PI/360.0)?in.ally_yaw:in.leader_yaw;
        s.have_turn=s.have_los=s.have_path=s.have_near=false;if(s.mode!=MODE_HOLD)++s.holds;go(MODE_HOLD,w);};
    auto start_shift=[&](const float p[3],Why w){s.spot[0]=p[0];s.spot[1]=p[1];s.spot[2]=p[2];s.shift_until=now+c.shift_ms;
        s.have_los=s.have_path=s.have_near=false;++s.shifts;go(MODE_SHIFT,w);};

    // player idle (with the settle dwell)
    s.idle=dwell(vL<c.idle_mps,now,c.settle_ms,s.idle_since,s.have_idle);
    const bool leader_far=dwell(dL>c.far_m,now,c.leave_ms,s.far_since,s.have_far);

    if(!in.enabled){go(MODE_FOLLOW,WHY_OFF);}
    else if(in.combat){go(MODE_FOLLOW,WHY_COMBAT);}
    else if(in.solo){go(MODE_FOLLOW,WHY_SOLO);}
    else if(in.reset){go(MODE_FOLLOW,WHY_RESET);}
    else if(s.mode==MODE_FOLLOW){
        if(s.idle&&in.leader_ground&&dL>=c.near_m&&dL<=c.enter_m)hold_here(WHY_SETTLE);
    }
    else if(leader_far){go(MODE_FOLLOW,WHY_FAR);}
    else if(s.mode==MODE_SHIFT){
        const float dS=len2(s.spot[0]-A[0],s.spot[1]-A[1]);
        if(dS<c.arrive_m)hold_here(WHY_ARRIVED);
        else if(int32_t(now-s.shift_until)>=0)hold_here(WHY_TIMEOUT);
    }
    // HOLD checks (also right after a SHIFT arrived: a spot that is in the way again shifts again on a later think)
    if(s.mode==MODE_HOLD&&!o.changed){
        const float vd[2]={vL>1e-3f?in.leader_vel[0]/vL:0.f,vL>1e-3f?in.leader_vel[1]/vL:0.f};
        const float fd[2]={std::cos(in.view_yaw),std::sin(in.view_yaw)};
        float ahead=0.f,lat=0.f;
        ray_coords(L,vd,A,ahead,lat);
        const bool in_path=c.path&&vL>c.path_mps&&ahead>0.f&&ahead<=c.path_ahead_m&&std::fabs(lat)<c.path_m;
        ray_coords(L,fd,A,ahead,lat);
        const bool in_los=c.los&&in.leader_ranged&&ahead>=c.los_min_m&&ahead<=c.los_max_m&&std::fabs(lat)<c.los_m;
        const bool too_close=s.idle&&dL<c.personal_m;
        const bool retry_ok=int32_t(now-s.retry_at)>=0;
        float p[3];Why w=WHY_NONE;bool want=false,found=false;
        if(dwell(in_path,now,c.path_ms,s.path_since,s.have_path)){want=true;w=WHY_PATH;found=corridor_spot(in,L,vd,c.path_m,p);}
        else if(dwell(in_los,now,c.los_ms,s.los_since,s.have_los)){want=true;w=WHY_LOS;found=corridor_spot(in,L,fd,c.los_m,p);}
        else if(dwell(too_close,now,c.personal_ms,s.near_since,s.have_near)){want=true;w=WHY_PERSONAL;found=personal_spot(in,p);}
        if(want&&retry_ok){
            if(found)start_shift(p,w);
            else{s.retry_at=now+c.retry_ms;++s.no_spot;o.why=WHY_NO_SPOT;}
        }
        if(s.mode==MODE_HOLD){
            if(len2(s.spot[0]-A[0],s.spot[1]-A[1])>c.drift_m){s.spot[0]=A[0];s.spot[1]=A[1];s.spot[2]=A[2];} // pushed: stay here
            const bool off=std::fabs(wrap(in.leader_yaw-s.heading))>c.turn_deg*float(TWO_PI/360.0);
            if(dwell(off,now,c.turn_ms,s.turn_since,s.have_turn)){s.heading=in.leader_yaw;s.have_turn=false;++s.turns;o.turned=true;}
        }
    }

    // output
    o.mode=s.mode;
    const float walk=in.walk_mps>.1f?(in.walk_mps<in.walk_cap_mps?in.walk_mps:in.walk_cap_mps):in.walk_cap_mps;
    if(s.mode==MODE_HOLD){o.act=ACT_HOLD;o.desired_yaw=wrap(s.heading);}
    else if(s.mode==MODE_SHIFT){o.act=ACT_SHIFT;o.target[0]=s.spot[0];o.target[1]=s.spot[1];o.target[2]=s.spot[2];
        o.desired_yaw=std::atan2(s.spot[1]-A[1],s.spot[0]-A[0]);o.speed_mps=walk;}
    else if(in.enabled&&!in.combat&&!in.solo&&vL<c.idle_mps&&dL<=c.far_m){o.act=ACT_FOLLOW_WALK;o.speed_mps=in.walk_cap_mps;}
    else o.act=ACT_FOLLOW;
    return o;
}

} // namespace kja_compidle
