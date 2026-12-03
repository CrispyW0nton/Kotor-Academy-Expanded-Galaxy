// INT03 (c008 wave A: A1 INT03a + INT03d pause adoption, Claude lane 2026-10-06): holstered-interaction policy.
// Pure and pointer-free: no native calls, no Windows headers. The native adapter is interact_native_INT03_v001.h,
// the INPUT02 selection glue is target_INPUT02b_INT03_v001.h and the prompt is hud_target_INT03_v001.h.
//
// Root cause it fixes (RC1, research/c008_round14_v001/holstered-interaction/vtable_audit_R14_v001.json): INPUT01/
// INPUT02b required vtable slot +0x138 to be non-zero for a target to be eligible. +0x138 is IsHostile (creature
// 00765150, placeable 00841180, trigger 0087d860); CSWCDoor and CSWCObject point it at the shared ret0 stub 004558a0,
// so no door, friendly NPC or container could ever be selected or used. Here eligibility comes ONLY from the native
// focus-candidate list (client internal +0x2A8/+0x2AC, built by CSWSCreature::IsFocusCandidate 0057bb90) plus the
// real As* casts of the retail vtables (tools/int03_cast_matrix_R14_v001.py):
//   +0x2C AsSWCCreature   +0x14 AsSWCDoor   +0x4C AsSWCPlaceable     (+0x3C AsSWCTrigger: never eligible in v001)
// IsHostile is a routing attribute only (director decision 2: a holstered click on a hostile never attacks).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kja_int03 {
constexpr uint32_t none=0x7f000000u; // OBJECT_INVALID, as kja_input02::none
constexpr int max_candidates=64;

enum class Kind:uint8_t {none,creature,door,placeable,mine}; // MINES01 v001: mine = a detected trap trigger (appended)
inline const char* kind_name(Kind k){
    switch(k){case Kind::creature:return "creature";case Kind::door:return "door";case Kind::placeable:return "placeable";
    case Kind::mine:return "mine";default:return "none";} // MINES01 v001
}
// Results of the three As* casts (non-zero pointer = the object is that class). The retail casts are exclusive.
struct Casts {bool creature=false,door=false,placeable=false,mine=false;}; // MINES01 v001: mine = AsSWCTrigger +0x3C while [kja] mines01
inline Kind classify(const Casts& c){
    if(c.creature)return Kind::creature;
    if(c.door)return Kind::door;
    if(c.placeable)return Kind::placeable;
    if(c.mine)return Kind::mine; // MINES01 v001
    return Kind::none;
}
// Eligibility predicate: on the native list, a usable kind, same area. IsHostile is deliberately not a parameter.
inline bool eligible(bool listed,Kind kind,bool same_area){return listed&&kind!=Kind::none&&same_area;}
// Routing (decision 2): hostiles may be selected (aim, Q/E) but a holstered click on one is refused, never an attack.
enum class Route:uint8_t {interact,refuse_hostile};
inline Route route(bool hostile){return hostile?Route::refuse_hostile:Route::interact;}

enum class Refuse:uint8_t {ok,context,drawn,toggling,blocked,busy,faulted,no_target,hostile,range,los,focus,menu,callback,native};
inline const char* refuse_name(Refuse r){
    static const char* names[]={"ok","context","drawn","toggling","blocked","busy","faulted","no_target","hostile","range",
        "los","focus_changed","menu","callback","native"};
    return unsigned(r)<sizeof(names)/sizeof(*names)?names[unsigned(r)]:"?";
}
enum class Verb:uint8_t {none,talk,open,use,disarm}; // MINES01 v001: disarm
inline Verb verb(Kind k,bool hostile){
    if(hostile)return Verb::none;
    return k==Kind::creature?Verb::talk:k==Kind::door?Verb::open:k==Kind::placeable?Verb::use:
        k==Kind::mine?Verb::disarm:Verb::none; // MINES01 v001
}
inline const char* verb_name(Verb v){
    switch(v){case Verb::talk:return "Talk";case Verb::open:return "Open";case Verb::use:return "Use";
    case Verb::disarm:return "Disarm";default:return "";} // MINES01 v001
}

// K2 metres. pos = object position (client object +0x24), dist = PC to object (3D).
struct Candidate {uint32_t id=none;Kind kind=Kind::none;bool hostile=false;float pos[3]{};float dist=0;};
// JA camera (refdef) in K2 axes plus the body facing (K2 creature +0xA0 = cos/sin of body_yaw_k2).
struct Aim {float eye[3]{},forward[3]{},feet[3]{};float facing=NAN;bool valid=false;};
struct Config {
    float cone_deg=20.f;          // [kja] interact_cone_deg: camera cone half-angle (the INPUT01 cone_score cone)
    float facing_deg=30.f;        // [kja] interact_facing_deg: facing fallback half-angle around the body facing
    float range_m=10.f;           // [kja] interact_range_dm: selection range
    float approach_m=4.f;         // [kja] interact_approach_max_dm: interact_approach=k2 cap (decision 1)
    float near_m=.65f;            // a target this close to the camera ray is inside the cone (cone_score)
    float lift_m=.8f;             // aim point above the object position (aimed() since INPUT02b)
    float facing_dz_m=2.f;        // facing fallback ignores objects more than this above/below the feet
    float dist_weight=.015f;      // radians per metre: the nearer of two equally aimed objects wins
    float hostile_penalty=.035f;  // radians (~2 deg): non-hostiles win ties (decision 2)
    float manual_release_deg=35.f;// [kja] interact_manual_release_deg: a holstered Q/E pick ends when you look away
    uint32_t settle_ms=500;       // the native request may queue asynchronously; hold at least this long
    uint32_t timeout_ms=10000;    // [kja] interact_timeout_ms: interrupt through 0x51cb10, never handoff_off
    uint32_t adopt_window_ms=750; // INT03d: after a pause ends, adopt a queued native interaction within this window
    float mine_reach_m=4.f;       // MINES01 v001 [kja] mines01_reach_dm: reach for a mine (K2's own Disable/Recover walks up)
};
// MINES01 v001: the reach a kind uses (mines have their own; every other kind keeps approach_m).
inline float reach_m(Kind k,const Config& cfg){return k==Kind::mine?cfg.mine_reach_m:cfg.approach_m;}
inline bool finite3(const float* v){return std::isfinite(v[0])&&std::isfinite(v[1])&&std::isfinite(v[2]);}
inline float deg(float d){return d*0.017453292519943295f;}
inline float wrap_pi(float a){
    if(!std::isfinite(a))return a;
    a=std::fmod(a+3.14159265358979f,6.28318530717959f);if(a<0)a+=6.28318530717959f;return a-3.14159265358979f;
}
// Angle (radians) between the camera ray and the aim point, or -1 outside the cone, behind, or beyond range.
inline float cone_offset(const Aim& a,const Candidate& c,const Config& cfg){
    if(!a.valid||!finite3(a.eye)||!finite3(a.forward)||!finite3(c.pos)||!std::isfinite(c.dist))return -1;
    if(c.dist<0||c.dist>cfg.range_m)return -1;
    const float n2=a.forward[0]*a.forward[0]+a.forward[1]*a.forward[1]+a.forward[2]*a.forward[2];
    if(n2<.25f||n2>4.f)return -1;
    const float inv=1.f/std::sqrt(n2);
    const float v[3]={c.pos[0]-a.eye[0],c.pos[1]-a.eye[1],c.pos[2]+cfg.lift_m-a.eye[2]};
    const float along=(v[0]*a.forward[0]+v[1]*a.forward[1]+v[2]*a.forward[2])*inv;
    if(!(along>0))return -1;
    const float len2=v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
    const float perp=std::sqrt(std::max(0.f,len2-along*along));
    const float angle=std::atan2(perp,along);
    if(angle>deg(cfg.cone_deg)&&perp>cfg.near_m)return -1;
    return angle;
}
// Facing fallback: horizontal angle from the body facing, measured at the feet (camera pitch and 3P offset ignored).
inline float facing_offset(const Aim& a,const Candidate& c,const Config& cfg){
    if(!a.valid||!std::isfinite(a.facing)||!finite3(a.feet)||!finite3(c.pos)||!std::isfinite(c.dist))return -1;
    if(c.dist<0||c.dist>cfg.range_m)return -1;
    const float dx=c.pos[0]-a.feet[0],dy=c.pos[1]-a.feet[1],dz=c.pos[2]-a.feet[2];
    if(std::fabs(dz)>cfg.facing_dz_m)return -1;
    const float h=std::sqrt(dx*dx+dy*dy);if(h<.05f)return 0;
    const float off=std::fabs(wrap_pi(std::atan2(dy,dx)-a.facing));
    return off<=deg(cfg.facing_deg)?off:-1;
}
inline float score(float off,const Candidate& c,const Config& cfg){return off+cfg.dist_weight*c.dist+(c.hostile?cfg.hostile_penalty:0.f);}
enum class Source:uint8_t {none,aim,facing,manual};
inline const char* source_name(Source s){
    switch(s){case Source::aim:return "aim";case Source::facing:return "facing";case Source::manual:return "manual";default:return "none";}
}
struct Pick {uint32_t id=none;int index=-1;Source source=Source::none;float score=0;};
// Camera cone first; only if nothing there is accepted, the facing fallback. accept(i) is the native line-of-sight test,
// run lazily in score order (best first) so a frame traces only until the first visible candidate.
template<class Accept> Pick pick(const Candidate* c,int n,const Aim& a,const Config& cfg,Accept accept){
    Pick out;if(!c||n<=0)return out;n=std::min(n,max_candidates);
    struct Ranked {float s;int i;};
    for(int pass=0;pass<2;++pass){
        Ranked r[max_candidates];int m=0;
        for(int i=0;i<n;++i){if(c[i].id==none||c[i].kind==Kind::none)continue;
            const float off=pass?facing_offset(a,c[i],cfg):cone_offset(a,c[i],cfg);
            if(off>=0)r[m++]={score(off,c[i],cfg),i};}
        std::sort(r,r+m,[&](const Ranked& x,const Ranked& y){return x.s!=y.s?x.s<y.s:c[x.i].id<c[y.i].id;});
        for(int k=0;k<m;++k)if(accept(r[k].i)){out.id=c[r[k].i].id;out.index=r[k].i;out.score=r[k].s;
            out.source=pass?Source::facing:Source::aim;return out;}
    }
    return out;
}
inline Pick pick(const Candidate* c,int n,const Aim& a,const Config& cfg){return pick(c,n,a,cfg,[](int){return true;});}

// Q/E (events 204 prev / 205 next). Candidates are ordered left to right by bearing around the view heading; E steps
// right, Q steps left, both wrap. With no current selection (or one that left the list) both keys take the candidate
// nearest the crosshair. Returns none only when the list is empty.
inline float heading(const Aim& a){
    if(a.valid&&std::isfinite(a.forward[0])&&std::isfinite(a.forward[1])&&a.forward[0]*a.forward[0]+a.forward[1]*a.forward[1]>1e-4f)
        return std::atan2(a.forward[1],a.forward[0]);
    return a.valid&&std::isfinite(a.facing)?a.facing:0.f;
}
inline float rightness(const Aim& a,const Candidate& c){
    const float* o=a.valid&&finite3(a.feet)?a.feet:nullptr;
    const float dx=c.pos[0]-(o?o[0]:0.f),dy=c.pos[1]-(o?o[1]:0.f);
    if(dx*dx+dy*dy<1e-6f)return 0;
    return -wrap_pi(std::atan2(dy,dx)-heading(a)); // atan2 grows counter-clockwise (left); negate: right is positive
}
inline uint32_t cycle(const Candidate* c,int n,const Aim& a,uint32_t current,bool next){
    if(!c||n<=0)return none;n=std::min(n,max_candidates);
    struct Ordered {float r;float d;uint32_t id;};
    Ordered o[max_candidates];int m=0;
    for(int i=0;i<n;++i)if(c[i].id!=none&&c[i].kind!=Kind::none){
        bool dup=false;for(int k=0;k<m;++k)dup=dup||o[k].id==c[i].id;
        if(!dup)o[m++]={rightness(a,c[i]),c[i].dist,c[i].id};}
    if(!m)return none;
    std::sort(o,o+m,[](const Ordered& x,const Ordered& y){return x.r!=y.r?x.r<y.r:x.d!=y.d?x.d<y.d:x.id<y.id;});
    int at=-1;for(int k=0;k<m;++k)if(o[k].id==current)at=k;
    if(at<0){int best=0;for(int k=1;k<m;++k)if(std::fabs(o[k].r)<std::fabs(o[best].r))best=k;return o[best].id;}
    return o[(at+(next?1:m-1))%m].id;
}
// A holstered Q/E pick stays until it leaves the list or the camera turns more than manual_release_deg away from it.
inline bool manual_keep(const Aim& a,const Candidate& c,const Config& cfg){
    if(!a.valid)return true;
    Config wide=cfg;wide.cone_deg=cfg.manual_release_deg;wide.near_m=0;wide.range_m=1e9f;
    return cone_offset(a,c,wide)>=0;
}

// Edge-only click: one press, one attempt. Holding never repeats; entering the context with the button down never fires.
struct ClickEdge {
    bool was=false,armed=false;
    bool step(bool down,bool eligible){const bool fire=eligible&&armed&&down&&!was;was=down;armed=eligible;return fire;}
    void reset(){was=false;armed=false;}
};
struct ClickInput {bool drawn=false,toggling=false,blocked=false,busy=false,faulted=false;};
// The order of the gates for a click edge. A drawn click is an attack (JA owns it): no INT03 decision, no log.
inline Refuse click_gate(const ClickInput& in){
    if(in.drawn)return Refuse::drawn;
    if(in.toggling)return Refuse::toggling;
    if(in.blocked)return Refuse::blocked;
    if(in.faulted)return Refuse::faulted;
    if(in.busy)return Refuse::busy;
    return Refuse::ok;
}
// Decision 1: interact_approach=k2 lets K2's own pathing approach the target, capped at approach_m.
inline Refuse target_gate(const Candidate& t,const Config& cfg){
    if(t.id==none||t.kind==Kind::none)return Refuse::no_target;
    if(route(t.hostile)==Route::refuse_hostile)return Refuse::hostile;
    if(!std::isfinite(t.dist)||t.dist>reach_m(t.kind,cfg))return Refuse::range; // MINES01 v001: reach_m (was approach_m)
    return Refuse::ok;
}
inline bool in_reach(const Candidate& t,const Config& cfg){return std::isfinite(t.dist)&&t.dist<=reach_m(t.kind,cfg);} // MINES01 v001

// INT03d pause adoption: native queue opcodes (0x005d56b0 dispatcher; known_functions: AIActionMoveToPoint 005bfc00,
// AIActionOpenDoor 005db0a0, AIActionDialogObject 005d75b0, AIActionUseObject 005dfbe0).
constexpr uint32_t op_move_to_point=1,op_open_door=0x14,op_dialog_object=0x18,op_use_object=0x28;
inline bool adoptable(uint32_t op){return op==op_move_to_point||op==op_open_door||op==op_dialog_object||op==op_use_object;}
inline const char* op_name(uint32_t op){
    switch(op){case op_move_to_point:return "MoveToPoint";case op_open_door:return "OpenDoor";
    case op_dialog_object:return "DialogObject";case op_use_object:return "UseObject";default:return "other";}
}
// Native queue head as CM01 reads it (first action group; combat = any of 0xC/0x3F/0xF/0x2E in that group).
struct Queue {bool valid=false,dead=false,combat=false;uint32_t op=0;bool empty()const{return op==0;}
    uint32_t ops[6]{};int n=0; // INTERACT01: first 6 ops of the whole queue (any group), filled when collect_ops
    uint32_t use_target=0x7f000000u;}; // INTERACT01 v002: object (+0x38) of the first UseObject 0x28 queued (any group)
inline bool adopt(bool window,bool held,bool requested,bool player_valid,const Queue& q){
    return window&&!held&&requested&&player_valid&&q.valid&&!q.dead&&!q.combat&&adoptable(q.op);
}
// Opens adopt_window_ms when a pause ends (falling edge of the K2 client pause mask).
struct AdoptWindow {
    bool was=false;uint64_t opened=0,until=0;
    bool step(bool paused,uint64_t now,const Config& cfg){
        if(was&&!paused){opened=now;until=now+cfg.adopt_window_ms;}
        was=paused;
        return !paused&&until&&now<=until;
    }
    void close(){until=0;}
};

// Native authority while K2 runs the interaction (click or adoption). Time spent in a scene (dialogue, cutscene, GUI,
// pause) is not counted, so the timeout can never cut into a conversation the interaction started.
enum class Origin:uint8_t {none,click,adopt,key}; // INTERACT01: key = the R interact key
inline const char* origin_name(Origin o){return o==Origin::click?"click":o==Origin::adopt?"adopt":o==Origin::key?"key":"none";}
enum class HoldStep:uint8_t {idle,holding,done,timeout,lost};
struct Hold {
    bool held=false;Origin origin=Origin::none;uint32_t player=none,area=none,target=none,op=0;
    uint64_t since=0,last=0,frozen=0,ended_ms=0;
    void begin(Origin o,uint32_t p,uint32_t a,uint32_t t,uint32_t queue_op,uint64_t now){
        held=true;origin=o;player=p;area=a;target=t;op=queue_op;since=last=now;frozen=0;ended_ms=0;
    }
    uint64_t elapsed(uint64_t now)const{const uint64_t total=now>=since?now-since:0;return total>frozen?total-frozen:0;}
    // same_actor: the controlled player and its area are unchanged. queued: the native queue is not empty.
    HoldStep step(uint64_t now,bool same_actor,bool queued,bool scene,const Config& cfg){
        if(!held)return HoldStep::idle;
        const uint64_t dt=now>=last?now-last:0;last=now;if(scene)frozen+=dt;
        const uint64_t ms=elapsed(now);
        HoldStep r=HoldStep::holding;
        if(!same_actor)r=HoldStep::lost;
        else if(!scene&&ms>=cfg.settle_ms&&!queued)r=HoldStep::done;
        else if(!scene&&ms>cfg.timeout_ms)r=HoldStep::timeout;
        if(r!=HoldStep::holding){held=false;ended_ms=ms;}
        return r;
    }
    void release(){held=false;}
};
// What the prompt shows for the current holstered selection (filled by the INPUT02 glue each HUD frame).
struct Shown {uint32_t id=none;Kind kind=Kind::none;bool hostile=false,in_reach=false;float dist=0;Source source=Source::none;};
}
