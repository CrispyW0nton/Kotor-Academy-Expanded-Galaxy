// INT03 (c008 wave A: A1 INT03a + INT03d, Claude lane 2026-10-06): holstered interaction, retail adapter.
// SUPERSEDES interact_INPUT01_v001.h: never include both (duplicate kja_interact definitions fail the build loudly).
// The INPUT01 helpers other code uses (kja_interact::field/vcast/dispatch/client_object/focus) are kept verbatim; the
// INPUT01 attempt()/tick() with their vcast(obj,0x138) eligibility test are gone (RC1). Policy: interact_core_INT03_v001.h.
//
// What changed against INPUT01/INTERACT02 (C008_PLAN section 3, A1 details):
//  - eligibility = native focus-candidate list + As* casts (+0x2C creature, +0x14 door, +0x4C placeable); IsHostile
//    (+0x138) is called only by hostile_route() and only routes (a holstered click on a hostile is refused);
//  - click-time target: a live Q/E pick, else the 20-degree camera cone, else the facing fallback, within 10 m;
//  - edge-only click; every refusal logs "INT03 refuse reason=..." (callback address included);
//  - UpdateFocusFeedback (0x798d70) only on a selection edge (Q/E, or a click on a new target), never per frame;
//  - interact_approach=k2: K2's own pathing approaches the target, capped at 4 m;
//  - timeout: ClearCreatureActionsAndTargets (0x51cb10) on the player; never handoff_off, nothing latched;
//  - INT03d: after a pause, a queued native MoveToPoint/OpenDoor/DialogObject/UseObject is adopted (K2 runs it).
// All engine pointers are frame-local; every entry point is game-thread and SEH guarded.
#pragma once
#ifdef KJA_INTERACT_INT03
#error "interact_native_INT03_v001.h included twice through different paths"
#endif
#define KJA_INTERACT_INT03 1
#include "keymap_INPUT01_v001.h"
#include "../../protocol/kja_protocol.h"
#include "interact_core_INT03_v001.h"
#include "pick_view_CAM03_v001.h" // CAM03: 3P aim from the K2-match camera
#include <windows.h>
#include <cmath>
#include <cstdarg>

// ---- INPUT01 helpers (verbatim from interact_INPUT01_v001.h; shared with Force, HUD and the native key dispatcher) ----
namespace kja_interact {
template<class T>T& field(uintptr_t p,unsigned o){return *reinterpret_cast<T*>(p+o);}
inline uintptr_t vcast(uintptr_t p,unsigned slot){
    return p?reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(field<uintptr_t>(field<uintptr_t>(p,0),slot))(p):0;
}
inline bool dispatch(unsigned event){
    __try{
        const auto app=*reinterpret_cast<uintptr_t*>(0xa1b4a4),cl=app?field<uintptr_t>(app,4):0;
        const auto ci=cl?field<uintptr_t>(cl,4):0;if(!ci)return false;
        reinterpret_cast<uint32_t(__thiscall*)(uintptr_t,int,int)>(0x7b12c0)(ci,int(event),1);return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline uintptr_t client_object(uintptr_t client,uint32_t id){
    auto raw=reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t,uint32_t)>(0x73f4d0)(client,id);
    return vcast(raw,0xc);
}
inline void focus(uintptr_t ci,uintptr_t object,uint32_t id){
    field<uint32_t>(ci,0x2b4)=id;
    // ret 0x10 verified: target client object, update=1, extra=0, extra=0.
    reinterpret_cast<void(__thiscall*)(uintptr_t,uintptr_t,int,int,int)>(0x798d70)(ci,object,1,0,0);
}
}

namespace kja_int03 {
using kja_interact::field;
using kja_interact::vcast;
// Retail ABI (swkotor2 1.0.2, exact EXE gated by the bridge). Offline tests point these at synthetic fakes.
struct Api {
    using Id=uint32_t(__thiscall*)(uintptr_t);
    using Lookup=uintptr_t(__thiscall*)(uintptr_t,uint32_t);
    using Current=uintptr_t(__thiscall*)(uintptr_t);
    using Visible=bool(__thiscall*)(uintptr_t,uintptr_t);
    using Focus=void(__thiscall*)(uintptr_t,uintptr_t,int,int,int);
    using Build=void(__thiscall*)(uintptr_t);
    using Action=uint32_t(__thiscall*)(uintptr_t,int,int);
    using Interrupt=void(__thiscall*)(uintptr_t,uint32_t);
    uintptr_t app_global=0xa1b4a4;                              // CAppManager*: +4 client app, +8 server app
    Id player_id=reinterpret_cast<Id>(0x51c8f0);                // CServerExoApp: controlled player id
    Lookup server_creature=reinterpret_cast<Lookup>(0x51c100);  // CServerExoApp::GetCreatureByGameObjectID
    Lookup server_object=reinterpret_cast<Lookup>(0x51c0a0);    // CServerExoApp::GetGameObjectByGameObjectID
    Current client_player=reinterpret_cast<Current>(0x73f450);  // CClientExoApp::GetPlayerCreature
    Lookup client_lookup=reinterpret_cast<Lookup>(0x73f4d0);    // CClientExoApp::GetGameObjectById (client id)
    Visible los=reinterpret_cast<Visible>(0x778510);            // CSWCCreature::HasLineOfSight (excludes both models)
    Focus focus=reinterpret_cast<Focus>(0x798d70);              // CClientExoAppInternal::UpdateFocusFeedback, ret 0x10
    Build build_menu=reinterpret_cast<Build>(0x7b40f0);         // CSWGuiActionMenu::BuildTargetMenu
    Action handle_action=reinterpret_cast<Action>(0x7b12c0);    // CSWCInput::HandleAction; 239 = DefaultAction
    Interrupt interrupt=reinterpret_cast<Interrupt>(0x51cb10);  // CServerExoApp::ClearCreatureActionsAndTargets, ret 4
};
inline Api api;
inline Config cfg;
inline void (*report)(const char*,...)=nullptr;
#define INT03_LOG(...) do{if(::kja_int03::report)::kja_int03::report(__VA_ARGS__);}while(0)

constexpr unsigned slot_as_object=0xc,slot_as_creature=0x2c,slot_as_door=0x14,slot_as_placeable=0x4c;
constexpr unsigned slot_server_object=0x10,slot_is_hostile=0x138,slot_hp=0x9c;
// MINES01 v001: client AsSWCTrigger (CSWCTrigger vtable 0x9A565C slot 15 = 0x458940 'return this'; ret0 on the other client
// classes, INT03 cast matrix), server AsSWSTrigger (+0x40, DetonateMine 0x69BB60 / AIActionDisarmMine), CSWSTrigger IsTrap
// +0x2FC / IsTransition +0x2F4 (LoadTrigger 0x620250). mines=false ([kja] mines01=0) keeps v015 exactly.
constexpr unsigned slot_as_trigger=0x3c,slot_server_trigger=0x40,trigger_is_trap=0x2fc,trigger_is_transition=0x2f4;
inline bool mines=false;
constexpr uint32_t event_default_action=239,event_prev=204,event_next=205;
// The native target-menu callbacks a holstered click may run: CSWCCreature::OnDialogAction, CSWCDoor::OnOpenAction,
// CSWCPlaceable::OnUseAction (i_useplace and i_openplace). Security/bash and anything else is refused and logged.
inline bool mines_usable(uintptr_t fn); // MINES01 v001 (below: mines only)
inline bool usable_callback(uintptr_t fn){return fn==0x77cf70||fn==0x87bb20||fn==0x841ce0||mines_usable(fn);}
inline uint32_t server_id(uint32_t id){return id==none?id:id&0x7fffffffu;}
inline uint32_t client_id(uint32_t id){return id==none?id:id|0x80000000u;}

struct Native {uintptr_t cl=0,ci=0,srv=0,pc=0,player=0;uint32_t pid=none,area=none;};
inline bool native(Native& n){
    n=Native{};
    const auto app=field<uintptr_t>(api.app_global,0);if(!app)return false;
    n.cl=field<uintptr_t>(app,4);n.srv=field<uintptr_t>(app,8);n.ci=n.cl?field<uintptr_t>(n.cl,4):0;
    if(!n.cl||!n.ci||!n.srv)return false;
    n.pid=api.player_id(n.srv);n.player=api.server_creature(n.srv,n.pid);n.pc=api.client_player(n.cl);
    if(!n.player||!n.pc)return false;
    n.area=field<uint32_t>(n.player,0x90);return true;
}
inline uintptr_t client_object(const Native& n,uint32_t id){return vcast(api.client_lookup(n.cl,client_id(id)),slot_as_object);}
// Eligible kind from the real As* casts only.
inline Kind kind_of(uintptr_t obj){
    if(!obj)return Kind::none;
    Casts c;c.creature=vcast(obj,slot_as_creature)!=0;c.door=vcast(obj,slot_as_door)!=0;c.placeable=vcast(obj,slot_as_placeable)!=0;
    c.mine=mines&&vcast(obj,slot_as_trigger)!=0; // MINES01 v001: the native focus list holds triggers only for detected traps
    return classify(c);
}
// ROUTING ONLY (decision 2). IsHostile returns a byte in AL; read it as bool, never as a full register.
inline bool hostile_route(uintptr_t obj){
    using IsHostile=bool(__thiscall*)(uintptr_t);
    return obj&&reinterpret_cast<IsHostile>(field<uintptr_t>(field<uintptr_t>(obj,0),slot_is_hostile))(obj);
}
inline bool position(uintptr_t o,float* p){for(unsigned k=0;k<3;++k)p[k]=field<float>(o,0x24+4*k);return finite3(p);}
inline bool listed(const Native& n,uint32_t id){
    const auto list=field<uintptr_t>(n.ci,0x2a8);const int count=field<int>(n.ci,0x2ac);
    if(count<0||count>4096||(!list&&count))return false;
    for(int i=0;i<count;++i)if(server_id(field<uint32_t>(list,i*12))==id)return true;
    return false;
}
// One candidate: usable kind, same server area, within range. No line of sight here (lazy, see pick()).
inline uintptr_t candidate(const Native& n,uint32_t id,float range,Candidate& out){
    out=Candidate{};
    if(id==none||id==n.pid)return 0;
    const auto obj=client_object(n,id);if(!obj||obj==n.pc)return 0;
    const Kind kind=kind_of(obj);
    const auto raw_so=api.server_object(n.srv,id);const auto so=vcast(raw_so,slot_server_object);
    // Server area membership also protects a retained client list during an area load.
    if(!eligible(true,kind,so&&field<uint32_t>(so,0x90)==n.area))return 0;
    if(kind==Kind::mine){ // MINES01 v001: a trap trigger only (never a plain or transition trigger)
        const auto st=vcast(raw_so,slot_server_trigger);
        if(!st||field<int>(st,trigger_is_trap)==0||field<int>(st,trigger_is_transition)!=0)return 0;}
    float p[3],pc[3];if(!position(obj,p)||!position(n.pc,pc))return 0;
    const float dx=p[0]-pc[0],dy=p[1]-pc[1],dz=p[2]-pc[2],d=std::sqrt(dx*dx+dy*dy+dz*dz);
    if(!std::isfinite(d)||d>range)return 0;
    out.id=id;out.kind=kind;out.dist=d;for(unsigned k=0;k<3;++k)out.pos[k]=p[k];
    out.hostile=kind==Kind::mine?false:hostile_route(obj); // MINES01 v001: a hostile mine is K2's Disable target, never a refusal
    return obj;
}
struct List {Candidate c[max_candidates];uintptr_t obj[max_candidates]{};int n=0,listed=0;};
inline void gather(const Native& n,float range,List& out){
    out.n=0;out.listed=0;
    const auto list=field<uintptr_t>(n.ci,0x2a8);const int count=field<int>(n.ci,0x2ac);
    if(count<0||count>4096||(!list&&count))return;
    out.listed=count;
    for(int i=0;i<count&&out.n<max_candidates;++i){
        const uint32_t id=server_id(field<uint32_t>(list,i*12));
        bool dup=false;for(int k=0;k<out.n;++k)dup=dup||out.c[k].id==id;if(dup)continue;
        Candidate c;const auto obj=candidate(n,id,range,c);if(!obj)continue;
        out.c[out.n]=c;out.obj[out.n]=obj;++out.n;
    }
}
inline bool visible(const Native& n,uintptr_t obj){return obj&&api.los(n.pc,obj);}
// MINES01 v001: the native trigger mine callbacks (CSWCTrigger::OnDisableMineAction / OnRecoverMineAction) while mines are on.
inline bool mines_usable(uintptr_t fn){return mines&&(fn==0x87f2d0||fn==0x87f330);}
// INPUT02 resolve() core: listed + usable kind + area + range (+ line of sight).
inline uintptr_t lookup(const Native& n,uint32_t id,float range,bool los,Candidate* out){
    if(!listed(n,id))return 0;
    Candidate c;const auto obj=candidate(n,id,range,c);
    if(!obj||(los&&!visible(n,obj)))return 0;
    if(out)*out=c;return obj;
}
inline Aim aim_of(const kja_ja_block& j){
    Aim a;const kja_ja_block v=kja_cam03_pick::view(j); // CAM03 v001: {CAM03 camera, aim} in 3P; unchanged otherwise
    a.eye[0]=v.cam_pos_k2.x;a.eye[1]=v.cam_pos_k2.y;a.eye[2]=v.cam_pos_k2.z;
    a.forward[0]=v.cam_forward.x;a.forward[1]=v.cam_forward.y;a.forward[2]=v.cam_forward.z;
    a.feet[0]=j.feet_k2.x;a.feet[1]=j.feet_k2.y;a.feet[2]=j.feet_k2.z;a.facing=j.body_yaw_k2;
    a.valid=finite3(a.eye)&&finite3(a.forward)&&finite3(a.feet);return a;
}
// UpdateFocusFeedback (LookAt + camera focus + highlight) only on a selection edge. Returns true when it ran.
inline uint32_t focused_id=none;
inline bool focus_edge(const Native& n,uintptr_t obj,uint32_t id){
    if(focused_id==id&&field<uint32_t>(n.ci,0x2b4)==client_id(id))return false;
    field<uint32_t>(n.ci,0x2b4)=client_id(id);
    api.focus(n.ci,obj,1,0,0);focused_id=id;return true;
}
inline bool collect_ops=false; // INTERACT01 (interact01=1): also list the first 6 ops of the whole queue
// The native player queue head, CM01 layout (CSWSCreature +0x100 list: first node +0, next +4, payload +8; action op +0,
// group +0x6C). A bounded walk of the first group; a corrupt list reports valid=false.
inline Queue queue(const Native& n){
    Queue q;const auto c=n.player;if(!c)return q;
    using Hp=int16_t(__thiscall*)(uintptr_t,int);
    q.dead=reinterpret_cast<Hp>(field<uintptr_t>(field<uintptr_t>(c,0),slot_hp))(c,0)<=0;
    const auto list=field<uintptr_t>(c,0x100);auto node=list?field<uintptr_t>(list,0):0;
    uint16_t group=0;unsigned k=0;
    for(;node&&k<64;++k){
        const auto a=field<uintptr_t>(node,8);if(!a)return q;
        const auto g=field<uint16_t>(a,0x6c);if(k&&g!=group)break;group=g;
        const auto op=field<uint32_t>(a,0);if(!k)q.op=op;
        q.combat=q.combat||op==0xc||op==0x3f||op==0xf||op==0x2e;
        node=field<uintptr_t>(node,4);
    }
    if(node&&k==64)return q;
    q.valid=true;
    if(collect_ops){ // INTERACT01: the first-group walk above is unchanged; the list continues over later groups
        // v002: the walk covers up to 64 nodes (ops listed: the first 6) and records the object of the first UseObject 0x28:
        // the action's first parameter at +0x38 (AIActionUseObject 0x5DFBE0 memcpy(&target, action+0x38, 4); the other
        // object actions read the same slot).
        unsigned j=0;for(auto m=list?field<uintptr_t>(list,0):0;m&&j<64;++j){
            const auto a=field<uintptr_t>(m,8);if(!a)break;const auto op=field<uint32_t>(a,0);
            if(q.n<6)q.ops[q.n++]=op;
            if(op==op_use_object&&q.use_target==none)q.use_target=field<uint32_t>(a,0x38);
            m=field<uintptr_t>(m,4);}
    }
    return q;
}

struct Attempt {Refuse why=Refuse::ok;uint32_t target=none;Kind kind=Kind::none;float dist=0;uintptr_t callback=0;int actions=0;bool focused=false;};
// One native DefaultAction (239) per accepted click. Every refusal returns before any native side effect except the
// focus edge, which only selects (it never queues an action).
inline Attempt attempt(const Native& n,const Candidate& t,uintptr_t obj,const Config& c){
    Attempt r;r.target=t.id;r.kind=t.kind;r.dist=t.dist;
    r.why=target_gate(t,c);if(r.why!=Refuse::ok)return r;
    if(!visible(n,obj)){r.why=Refuse::los;return r;}
    r.focused=focus_edge(n,obj,t.id);
    api.build_menu(n.ci);
    // A menu rebuild may change focus; dispatch only if the exact ID is still current.
    if(field<uint32_t>(n.ci,0x2b4)!=client_id(t.id)){r.why=Refuse::focus;return r;}
    const auto menu=field<uintptr_t>(n.ci,0x4cc);r.actions=field<int>(n.ci,0x4d0);
    if(r.actions<1||r.actions>128||!menu){r.why=Refuse::menu;return r;}
    r.callback=field<uintptr_t>(menu,0xc);
    if(!usable_callback(r.callback)){r.why=Refuse::callback;return r;}
    api.handle_action(n.ci,int(event_default_action),1);
    return r;
}

// ---- per-frame driver (bridge glue) ----
struct Frame {
    bool requested=false;    // control.requested: JKA live wanted
    bool active=false;       // input02_active && party01_valid: JKA gameplay, JA owns the player
    bool drawn=false,toggling=false,blocked=false,click=false;
    bool paused=false;       // K2 client pause mask != 0
    bool scene=false;        // a scripted reason other than the INT03 approach (dialogue, cutscene, GUI, load)
    bool player_valid=false,fp=false;
    uint32_t selected=none;bool manual=false; // kja_target02::selection
    bool key=false;          // INTERACT01: the R interact key is down (Action context, bridge-owned)
    bool combat_click=false; // Combat owns this click independently of the weapon draw acknowledgement.
    bool fight=false;        // INTERACT01: BASH03 assess().fight (R refused unless interact_key_combat=1)
    const kja_ja_block* j=nullptr;uint64_t now=0;
};
struct State {
    Hold hold;ClickEdge edge,raw;AdoptWindow window;bool faulted=false;
    unsigned issued=0,adopted=0,refused=0,timeouts=0,done=0;uint32_t last_target=none;uint64_t context_logged=0;
};
inline State state;
inline void fault(const char* where){
    if(!state.faulted)INT03_LOG("INT03 fault where=%s: holstered interaction disabled until restart; JKA stays on",where);
    state.faulted=true;state.hold.release();focused_id=none;
}
inline void refuse(Refuse why,const Frame& f,uint32_t target,Kind kind,Source source,float dist,uintptr_t callback,int listed,int usable){
    ++state.refused;
    INT03_LOG("INT03 refuse reason=%s target=%08x kind=%s source=%s dist=%.2f cb=%08x listed=%d usable=%d mode=%s",
        refuse_name(why),target,kind_name(kind),source_name(source),double(dist),unsigned(callback),listed,usable,f.fp?"fp":"3p");
}
inline List click_list; // scratch: never holds a pointer across frames
inline void click_inner(const Frame& f,const Native& n){
    List& L=click_list;gather(n,cfg.range_m,L);
    int idx=-1;Source src=Source::none;
    if(f.manual&&f.selected!=none)for(int i=0;i<L.n;++i)if(L.c[i].id==f.selected){idx=i;src=Source::manual;}
    if(idx<0){
        const Aim a=f.j?aim_of(*f.j):Aim{};
        const Pick p=pick(L.c,L.n,a,cfg,[&](int i){return visible(n,L.obj[i]);});
        idx=p.index;src=p.source;
    }
    if(idx<0){refuse(Refuse::no_target,f,none,Kind::none,Source::none,0,0,L.listed,L.n);return;}
    const Attempt r=attempt(n,L.c[idx],L.obj[idx],cfg);
    if(r.why!=Refuse::ok){refuse(r.why,f,r.target,r.kind,src,r.dist,r.callback,L.listed,L.n);return;}
    state.hold.begin(Origin::click,n.pid,n.area,r.target,0,f.now);++state.issued;state.last_target=r.target;
    INT03_LOG("INT03 issue target=%08x kind=%s verb=%s source=%s dist=%.2f cb=%08x actions=%d focus_edge=%d approach=k2 mode=%s",
        r.target,kind_name(r.kind),verb_name(verb(r.kind,false)),source_name(src),double(r.dist),unsigned(r.callback),r.actions,
        int(r.focused),f.fp?"fp":"3p");
    INT03_LOG("INPUT01 Interact issued target=%08x count=%u",r.target,state.issued);
}
inline void hold_inner(const Frame& f,const Native* n){
    const bool same=n&&n->pid==state.hold.player&&n->area==state.hold.area;
    const Queue q=same?queue(*n):Queue{};
    const bool queued=!q.valid||!q.empty(); // an unreadable queue keeps native authority; the timeout still bounds it
    const Origin origin=state.hold.origin;const uint32_t target=state.hold.target,op=state.hold.op;
    const HoldStep s=state.hold.step(f.now,same,queued,f.scene,cfg);
    if(s==HoldStep::done){++state.done;
        INT03_LOG("INT03 done origin=%s target=%08x op=%s ms=%llu",origin_name(origin),target,op_name(op),state.hold.ended_ms);}
    else if(s==HoldStep::lost)
        INT03_LOG("INT03 release reason=actor_changed origin=%s target=%08x ms=%llu",origin_name(origin),target,state.hold.ended_ms);
    else if(s==HoldStep::timeout){++state.timeouts;
        // Never handoff_off: K2's queue is cleared the way vanilla movement cancels it, and JKA resumes.
        if(same)api.interrupt(n->srv,n->pid);
        INT03_LOG("INT03 timeout origin=%s target=%08x op=%s head=%s ms=%llu interrupt=0x51cb10 sent=%d jka=on",
            origin_name(origin),target,op_name(op),op_name(q.op),state.hold.ended_ms,int(same));}
    if(s!=HoldStep::holding&&s!=HoldStep::idle)focused_id=none;
}
inline bool native_safe(Native& n){__try{return native(n);}__except(EXCEPTION_EXECUTE_HANDLER){fault("native");return false;}}
inline void hold_safe(const Frame& f,const Native* n){__try{hold_inner(f,n);}__except(EXCEPTION_EXECUTE_HANDLER){fault("hold");}}
inline void click_safe(const Frame& f,const Native& n){__try{click_inner(f,n);}__except(EXCEPTION_EXECUTE_HANDLER){fault("click");}}
inline bool adopt_safe(const Frame& f,const Native& n){
    __try{
        const Queue q=queue(n);
        if(!adopt(true,state.hold.held,f.requested,f.player_valid,q))return false;
        const uint64_t after=f.now>=state.window.opened?f.now-state.window.opened:0;
        state.hold.begin(Origin::adopt,n.pid,n.area,none,q.op,f.now);++state.adopted;state.window.close();
        INT03_LOG("INT03 adopt op=%s(0x%x) after_pause_ms=%llu player=%08x",op_name(q.op),unsigned(q.op),after,n.pid);
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){fault("adopt");return false;}
}
// Returns true while INT03 holds native authority (the bridge then reports KJA_SCRIPT_APPROACH).
inline bool frame(const Frame& f){
    const bool window=state.window.step(f.paused,f.now,cfg);
    if(!f.requested){
        if(state.hold.held){INT03_LOG("INT03 release reason=kja_off origin=%s target=%08x",origin_name(state.hold.origin),state.hold.target);
            state.hold.release();focused_id=none;}
        state.edge.reset();state.raw.reset();state.window.close();return false;
    }
    Native n;const bool have=native_safe(n);
    if(state.hold.held)hold_safe(f,have?&n:nullptr);
    const bool fire=state.edge.step(f.click,f.active);
    const bool raw=state.raw.step(f.click,!f.paused&&!f.scene&&f.player_valid);
    if(fire){
        ClickInput in;in.drawn=f.drawn;in.toggling=f.toggling;in.blocked=f.blocked;in.busy=state.hold.held;in.faulted=state.faulted;
        const Refuse why=click_gate(in);
        if(why==Refuse::drawn){} // a drawn click is a JA attack: no INT03 decision, no log
        else if(why!=Refuse::ok)refuse(why,f,state.hold.held?state.hold.target:none,Kind::none,Source::none,0,0,-1,-1);
        else if(!have)refuse(Refuse::native,f,none,Kind::none,Source::none,0,0,-1,-1);
        else click_safe(f,n);
    }else if(raw&&!f.active&&!f.drawn&&f.now-state.context_logged>=1000){
        // C008A-FIX (review director-items L1): during an INT03 hold the Authority drops control.active (input02 inactive),
        // so a click reaches this branch, not the busy gate above: name it busy (with the held target), not context.
        state.context_logged=f.now;
        if(state.hold.held)refuse(Refuse::busy,f,state.hold.target,Kind::none,Source::none,0,0,-1,-1);
        else refuse(Refuse::context,f,none,Kind::none,Source::none,0,0,-1,-1);
    }
    if(window&&have&&!state.faulted&&!state.hold.held&&!f.scene)adopt_safe(f,n);
    return state.hold.held;
}
inline void status(){
    INT03_LOG("INT03 status issued=%u adopted=%u done=%u refused=%u timeouts=%u faulted=%d held=%d",state.issued,state.adopted,
        state.done,state.refused,state.timeouts,int(state.faulted),int(state.hold.held));
}
}
