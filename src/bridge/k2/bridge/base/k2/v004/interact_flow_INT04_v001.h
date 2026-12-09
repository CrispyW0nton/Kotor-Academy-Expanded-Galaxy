// INT04: the holstered-interaction frame driver. Replaces the CALL of
// kja_int03::frame in the bridge (the INT03 headers stay included and unchanged; this driver reuses their candidate
// gathering, aim pick, focus edge, queue walk, refusal logging, counters and pause-adoption window).
//
// What INT04 changes against INT03's frame.
// the click runs the action chosen on the wheel (actions_native_INT04_v001.h: Open/Use/Talk, Security, security
// tools, Bash (plasma torch on the 101PER Damaged Door), Use Lightsaber, item use, mines) through K2's own target-menu
// path. When the choice is the native default (entry 0) and the INT04 lists are unreadable, it falls back to INT03's
// DefaultAction exactly as c008. A disabled native entry is refused with K2's own reason ("INT04 refuse").
// the hold ends when the queue that was seen drains (2 empty frames, >= 120 ms), after 500 ms when nothing ever queued.
// on a 3 s stall (no feet/queue/round progress: the arena hold that never drained) or the INT03 10 s timeout; stall and
// timeout clear the queue through 0x51cb10 (never handoff_off).
// the bridge turns `held` into an Authority LEASE (K2 owns with JA following, no script block) instead of
// KJA_SCRIPT_APPROACH, unless [kja] interact_lease=0 (then the c008 APPROACH path is used unchanged).
// a Bash dispatch arms the target-scoped attack waiver (attack_gate_INT04_v001.h) for the hold's duration.
// that call) and disarmed ("refused") when the dispatch fails; D8 the interaction target used by the retreat's away
// heading expires target_grace_ms after its hold ends (end_hold clears it at once).
// Game thread only; every native entry is SEH guarded; no engine pointer is kept across frames.

#pragma once
#ifdef KJA_INTERACT_FLOW_INT04
#error "interact_flow_INT04_v001.h included twice through different paths"
#endif
#define KJA_INTERACT_FLOW_INT04 1
#include "interact_native_INT03_v001.h"
#include "actions_native_INT04_v001.h"
#include "interact_lease_core_INT04_v001.h"
#include "interact01_native_INTERACT01_v001.h" // (c010 r19): R key, placeable rescue, labels/trace
#include "lootlive61_v001.h" // Containers open and loot with no lease

namespace kja_int04_flow {
inline char drawn_key[16]="R"; // The bound interact key (drawn "E: Use" prompt)
inline uint32_t (*shown_target)()=nullptr; // INTERACT01 log glue: the prompt's target (bridge: kja_target02::shown.id)
inline uint32_t kja_target02_shown_or_none(){return shown_target?shown_target():kja_int03::none;}
using kja_int03::Kind;using kja_int03::Refuse;using kja_int03::Source;using kja_int03::Candidate;using kja_int03::Native;
using kja_int03::field;
constexpr uint32_t none=kja_int03::none;
struct Config {
    bool key_bound=true; // bridge publishes whether an Action-context interact key exists; not an INI option
    bool selector=true; // [kja] interact_selector: INT04 action dispatch (0 = INT03 DefaultAction only)
    bool lease=true; // [kja] interact_lease: the bridge leases the body instead of KJA_SCRIPT_APPROACH
    uint32_t rebuild_ms=250; // the action ring is re-read at most this often (plus selection edges and wheel steps)
    uint32_t bash_window_ms=8000;
    uint32_t target_grace_ms=2000; // D8: the retreat steps away from the last target only this long after its hold ended
    kja_int04::HoldConfig hold; // settle 500 (INT03), drained 120 ms / 2 frames, stall 3000, timeout = INT03 timeout
};
inline Config cfg;
// Per-class hold rules (a mine action holds K2's queue on its 4.5 s timing bar). Nullptr = cfg.hold.
inline const kja_int04::HoldConfig* (*hold_for)(kja_int04::Cls,const kja_int04::HoldConfig&)=nullptr;
struct Shown {uint32_t id=none;Kind kind=Kind::none;bool hostile=false,in_reach=false;};
struct State {
    kja_int04::Hold04 hold;
    unsigned issued=0,done=0,stalls=0,timeouts=0,refused=0,fallbacks=0,adopted=0,lost=0;
    uint32_t attempt_id=none;uint64_t rebuilt_at=0;bool rebuild_due=false;
    float target_pos[3]{NAN,NAN,NAN};bool have_target=false;uint64_t target_until=0; // D8
    kja_int04::Cls cls=kja_int04::Cls::other;
    Shown offered;bool armed_mine=false;uint32_t offer_actor=none,offer_area=none;
    kja_int03::ClickEdge key_edge; // R press edge (Action context only)
};
inline State state;
inline bool held(){return state.hold.held;}
inline const char* origin_name(uint8_t o){return kja_int03::origin_name(kja_int03::Origin(o));}
inline void clear_ring(){if(kja_int04::ring.target!=none)kja_int04::update(0,0,none,Kind::none,false,false);state.attempt_id=none;state.offered={};state.armed_mine=false;}
inline void end_hold(){state.hold.release();kja_int03::focused_id=none;kja_int04::disarm("hold_end");state.have_target=false;
    kja_interact01::live_end();}
inline void fault(const char* where){kja_int03::fault(where);end_hold();clear_ring();}
inline void begin(uint8_t origin,const Native& n,uint32_t target,uint32_t op,uint64_t now){
    state.hold.begin(origin,n.pid,n.area,target,op,now);
}
inline void remember_target(const Candidate& t){for(int k=0;k<3;++k)state.target_pos[k]=t.pos[k];state.have_target=true;}

// the action ring for the prompt's target (in reach, holstered, not hostile) ----
inline void select_inner04(const Native& n,const Shown& s,uint64_t now){
    const bool want=s.id!=none&&(s.in_reach||(kja_int04::cfg.mines&&s.kind==Kind::mine))&&!s.hostile&&s.kind!=Kind::none;
    if(!want){clear_ring();return;}
    state.offered=s;
    const bool edge=s.id!=state.attempt_id;
    if(edge||state.rebuild_due||now-state.rebuilt_at>=cfg.rebuild_ms){
        state.attempt_id=s.id;state.rebuilt_at=now;state.rebuild_due=false;
        kja_int04::update(n.ci,n.player,s.id,s.kind,s.hostile,true);
    }
}
// one click ----
inline void (*observe_dispatch)(const Native&, uint32_t, Kind, uintptr_t, uint64_t)=nullptr;
inline void issued_line(const kja_int03::Frame& f,const Native& n,const Candidate& t,Source src,const char* label,const char* cls,uintptr_t cb,bool focused){
    if (observe_dispatch) observe_dispatch(n, t.id, t.kind, cb, f.now);
    ++state.issued;++kja_int03::state.issued;kja_int03::state.last_target=t.id;remember_target(t);
    INT03_LOG("INT03 issue target=%08x kind=%s verb=%s source=%s dist=%.2f cb=%08x actions=%d focus_edge=%d approach=k2 mode=%s",
        t.id,kja_int03::kind_name(t.kind),label,kja_int03::source_name(src),double(t.dist),unsigned(cb),kja_int04::ring.n,int(focused),
        f.fp?"fp":"3p");
    INT04_LOG("INT04 issue target=%08x action=%s cls=%s lease=%d",t.id,label,cls,int(cfg.lease));
    INT03_LOG("INPUT01 Interact issued target=%08x count=%u",t.id,kja_int03::state.issued);
}
// Key=true is the R interact key. Holstered it is exactly the click; with a weapon drawn (decision: never an
// attack) hostiles are skipped in the pick, a (hostile-only) Q/E pick is ignored and K2's native default (entry 0) runs.
inline void click_inner04(const kja_int03::Frame& f,const Native& n,bool key=false){
    using namespace kja_int03;
    const bool drawn_key=key&&f.drawn;
    List& L=click_list;gather(n,kja_int03::cfg.range_m,L);
    int idx=-1;Source src=Source::none;
    if(f.manual&&f.selected!=none&&!drawn_key)for(int i=0;i<L.n;++i)if(L.c[i].id==f.selected){idx=i;src=Source::manual;}
    if(idx<0){
        const Aim a=f.j?aim_of(*f.j):Aim{};
        const Pick p=pick(L.c,L.n,a,kja_int03::cfg,[&](int i){return !(drawn_key&&L.c[i].hostile)&&visible(n,L.obj[i]);});
        idx=p.index;src=p.source;
    }
    if(idx<0){refuse(Refuse::no_target,f,none,Kind::none,Source::none,0,0,L.listed,L.n);
        if(key)INTERACT01_LOG("INTERACT01 refuse reason=no_target target=%08x drawn=%d source=key mode=%s",none,int(f.drawn),f.fp?"fp":"3p");
        return;}
    const Candidate t=L.c[idx];const uintptr_t obj=L.obj[idx];
    if(key)INTERACT01_LOG("INTERACT01 key press target=%08x kind=%s drawn=%d verb=%s dist=%.2f mode=%s",t.id,kind_name(t.kind),
        int(f.drawn),verb_name(verb(t.kind,t.hostile)),double(t.dist),f.fp?"fp":"3p");
    float feet[3];for(unsigned k=0;k<3;++k)feet[k]=field<float>(n.player,0x94+4*k);
    const uint8_t origin=uint8_t(key?Origin::key:Origin::click);
    auto int03_default=[&](){
        const auto veto=kja_intfix03::use_veto_serial;
        const Attempt r=attempt(n,t,obj,kja_int03::cfg);
        if(veto!=kja_intfix03::use_veto_serial){++state.refused;++kja_int03::state.refused;return;}
        if(r.why!=Refuse::ok){refuse(r.why,f,r.target,r.kind,src,r.dist,r.callback,L.listed,L.n);return;}
        begin(origin,n,t.id,0,f.now);state.cls=kja_int04::classify(r.callback);
        kja_interact01::live_begin(t.id,t.kind,r.callback,true,f.now,feet);
        issued_line(f,n,t,src,verb_name(verb(t.kind,false)),kja_int04::cls_name(state.cls),r.callback,r.focused);
    };
    if(!cfg.selector){int03_default();return;}
    // The INT03 gates first (range cap, hostile route, line of sight, the exact focus), then the INT04 dispatch.
    const Refuse why=target_gate(t,kja_int03::cfg);
    if(why!=Refuse::ok){refuse(why,f,t.id,t.kind,src,t.dist,0,L.listed,L.n);return;}
    if(!visible(n,obj)){refuse(Refuse::los,f,t.id,t.kind,src,t.dist,0,L.listed,L.n);return;}
    const bool focused=focus_edge(n,obj,t.id);
    if(field<uint32_t>(n.ci,0x2b4)!=client_id(t.id)){refuse(Refuse::focus,f,t.id,t.kind,src,t.dist,0,L.listed,L.n);return;}
    // A click on a target the prompt was not showing runs its native default (entry 0), never a remembered alternative.
    const bool chosen_mine=drawn_key&&!f.fight&&state.armed_mine&&state.offered.id==t.id
        &&t.kind==Kind::mine&&kja_int04::cfg.mines&&kja_int04::ring.target==t.id;
    if(drawn_key&&!chosen_mine)kja_int04::ring=kja_int04::Ring{}; // only the freshly matched mine keeps its R choice
    if(kja_int04::ring.target!=t.id){kja_int04::update(n.ci,n.player,t.id,t.kind,t.hostile,true);
        // A lock's unprompted default is Security, then a carried mine, and only then the native Bash.
        kja_int04::ring.sel=(t.kind==Kind::door||t.kind==Kind::placeable)&&kja_int04::ring.target==t.id?kja_int04::lock_default(kja_int04::ring):0;
        if(kja_int04::ring.sel>0)INT04_LOG("MINEPLACE53 default target=%08x sel=%d cls=%s drawn=%d",t.id,kja_int04::ring.sel,
            kja_int04::cls_name(kja_int04::ring.c[kja_int04::ring.sel].cls),int(f.drawn));
        state.attempt_id=t.id;}
    const kja_int04::Choice* want=kja_int04::ring.current();
    const bool default_choice=!want||(want->src==kja_int04::Src::deflt&&want->index==0);
    const kja_int04::Choice chosen=want?*want:kja_int04::Choice{};
    // A click during an open's wait cancels that open (another target) or is refused (the same container).
    if(kja_lootlive61::busy()){
        if(kja_lootlive61::pend.target==t.id){++state.refused;++kja_int03::state.refused;
            INT04_LOG("INT04 refuse reason=busy target=%08x route=lootlive61",t.id);return;}
        kja_lootlive61::cancel("target",f.now);
    }
    // Use on an unlocked, untrapped container in reach runs K2's own two passes with no lease (JA keeps the
    // body). Any skip (logged) takes the INT04 dispatch below exactly as before.
    if(want&&chosen.cls==kja_int04::Cls::use&&t.kind==Kind::placeable
        &&kja_lootlive61::try_begin(n,t.id,f.now,feet,f.drawn,f.fight)){
        ++state.issued;++kja_int03::state.issued;kja_int03::state.last_target=t.id;remember_target(t);
        INT04_LOG("INT04 issue target=%08x action=%s cls=%s lease=0 route=lootlive61",t.id,chosen.label,
            kja_int04::cls_name(chosen.cls));
        return;
    }
    // D7: arm the Bash waiver before the dispatch (CSWCDoor::OnAttackAction -> SendAttackRequest may reach
    // QueueAttackActions inside ExecuteTargetAction); disarmed below when the dispatch does not run.
    const bool is_bash=want&&chosen.cls==kja_int04::Cls::bash;
    if(is_bash)kja_int04::arm(n.pid,t.id,f.now,cfg.bash_window_ms);
    const kja_int04::Result r=want?kja_int04::dispatch(n.ci,n.player,t.id,t.kind,t.hostile):kja_int04::Result::empty;
    if(r==kja_int04::Result::ok){
        begin(origin,n,t.id,0,f.now);state.cls=chosen.cls;
        kja_interact01::live_begin(t.id,t.kind,chosen.cb,true,f.now,feet);
        issued_line(f,n,t,src,chosen.label,kja_int04::cls_name(chosen.cls),chosen.cb,focused);
        return;
    }
    if(is_bash)kja_int04::disarm("refused");
    if((r==kja_int04::Result::empty||r==kja_int04::Result::stale)&&default_choice){
        ++state.fallbacks;INT04_LOG("INT04 fallback int03_default target=%08x result=%s",t.id,kja_int04::result_name(r));
        int03_default();return;
    }
    ++state.refused;++kja_int03::state.refused;
    INT04_LOG("INT04 refuse reason=%s target=%08x kind=%s action=%s cls=%s why=%s mode=%s",kja_int04::result_name(r),t.id,
        kja_int03::kind_name(t.kind),chosen.label[0]?chosen.label:"-",kja_int04::cls_name(chosen.cls),
        r==kja_int04::Result::disabled?kja_int04::reason_text(chosen.reason):"-",f.fp?"fp":"3p");
}
// the hold ----
// The trace + rescue step runs under its own SEH guard (a fault there is INTERACT01's, see live_fault_seen).
// so it can no longer reach hold_safe04's fault("hold") -> kja_int03::fault.
inline void live_hold_safe04(const Native& n,const kja_int03::Queue& q,uint64_t now,uint64_t progress_at,uint64_t elapsed_ms,
                             bool scene,bool fight){
    __try{kja_interact01::live_hold_frame(n,q,now,progress_at,elapsed_ms,scene,fight);}
    __except(EXCEPTION_EXECUTE_HANDLER){kja_interact01::live_fault_seen();}
}
inline void hold_inner04(const kja_int03::Frame& f,const Native* n){
    using namespace kja_int03;
    const bool same=n&&n->pid==state.hold.player&&n->area==state.hold.area;
    const Queue q=same?queue(*n):Queue{};
    kja_int04::HoldSample s;s.same_actor=same;s.queue_valid=!same||q.valid;s.op=q.valid?q.op:0;s.scene=f.scene;
    s.rolls=kja_int04::bash.rolls;
    s.keep=kja_interact01::keep_open(f.now); // A container rescue settles inside the hold
    if(same)for(unsigned k=0;k<3;++k)s.feet[k]=field<float>(n->player,0x94+4*k);
    const uint8_t origin=state.hold.origin;const uint32_t target=state.hold.target,op=state.hold.op;
    const kja_int04::HoldConfig* hc=hold_for?hold_for(state.cls,cfg.hold):nullptr;
    const kja_int04::HoldConfig& hold_cfg=hc?*hc:cfg.hold;
    const kja_int04::HoldEnd e=state.hold.step(f.now,s,hold_cfg);
    const unsigned long long ms=state.hold.ended_ms;
    // Trace + the placeable rescue while the hold still runs (K2's own use stalled within arm's reach).
    if(e==kja_int04::HoldEnd::holding&&same&&kja_interact01::cfg.enabled)
        live_hold_safe04(*n,q,f.now,state.hold.progress_at,state.hold.elapsed(f.now),f.scene,f.fight);
    // (interact01=1): hex op labels and the whole-queue list instead of "other".
    const bool labels=kja_interact01::cfg.enabled;char lop[48],lhead[48],lops[64];
    const char* op_s=labels?kja_interact01::op_label(op,true,lop,sizeof lop):op_name(op);
    const char* head_s=labels?kja_interact01::op_label(q.op,q.valid,lhead,sizeof lhead):op_name(q.op);
    switch(e){
    case kja_int04::HoldEnd::done:++state.done;++kja_int03::state.done;
        INT03_LOG("INT03 done origin=%s target=%08x op=%s ms=%llu",origin_name(origin),target,op_s,ms);break;
    case kja_int04::HoldEnd::stall:case kja_int04::HoldEnd::timeout:{
        const bool stall=e==kja_int04::HoldEnd::stall;if(stall)++state.stalls;else{++state.timeouts;++kja_int03::state.timeouts;}
        if(same)api.interrupt(n->srv,n->pid); // ClearCreatureActionsAndTargets: the vanilla cancel; never handoff_off
        if(labels)INT03_LOG("INT03 timeout origin=%s target=%08x op=%s head=%s ops=%s valid=%d ms=%llu interrupt=0x51cb10 sent=%d jka=on why=%s",
            origin_name(origin),target,op_s,head_s,kja_interact01::ops_list(q.ops,q.n,lops,sizeof lops),int(q.valid),ms,int(same),
            stall?"stall":"timeout");
        else INT03_LOG("INT03 timeout origin=%s target=%08x op=%s head=%s ms=%llu interrupt=0x51cb10 sent=%d jka=on why=%s",
            origin_name(origin),target,op_name(op),op_name(q.op),ms,int(same),stall?"stall":"timeout");
        if(stall)INT04_LOG("INT04 stall target=%08x head=%s ms=%llu stall_ms=%u",target,head_s,ms,hold_cfg.stall_ms);
        break;}
    case kja_int04::HoldEnd::lost:++state.lost;
        INT03_LOG("INT03 release reason=actor_changed origin=%s target=%08x ms=%llu",origin_name(origin),target,ms);break;
    default:break;
    }
    if(e!=kja_int04::HoldEnd::holding&&e!=kja_int04::HoldEnd::idle){kja_int03::focused_id=none;kja_int04::disarm(kja_int04::hold_end_name(e));
        state.target_until=f.now+cfg.target_grace_ms;kja_interact01::live_end();}
}
inline bool adopt_inner04(const kja_int03::Frame& f,const Native& n){
    using namespace kja_int03;
    const Queue q=queue(n);
    if(!adopt(true,state.hold.held,f.requested,f.player_valid,q))return false;
    const uint64_t after=f.now>=kja_int03::state.window.opened?f.now-kja_int03::state.window.opened:0;
    begin(uint8_t(Origin::adopt),n,none,q.op,f.now);state.cls=kja_int04::Cls::other;++state.adopted;++kja_int03::state.adopted;kja_int03::state.window.close(); // Reset cls (no stale cut from a prior hold)
    state.have_target=false;
    INT03_LOG("INT03 adopt op=%s(0x%x) after_pause_ms=%llu player=%08x",op_name(q.op),unsigned(q.op),after,n.pid);
    return true;
}
inline void hold_safe04(const kja_int03::Frame& f,const Native* n){__try{hold_inner04(f,n);}__except(EXCEPTION_EXECUTE_HANDLER){fault("hold");}}
inline void click_safe04(const kja_int03::Frame& f,const Native& n){__try{click_inner04(f,n);}__except(EXCEPTION_EXECUTE_HANDLER){fault("click");}}
// A fault in the R key path ends this hold and clears the ring like fault, but is counted by INTERACT01
// (after max_faults only R is off). It never calls kja_int03::fault, which turns off all holstered interaction.
inline void interact01_key_fault(){end_hold();clear_ring();kja_interact01::feature_fault(kja_interact01::Feature::key,"key");}
inline void key_safe04(const kja_int03::Frame& f,const Native& n){__try{click_inner04(f,n,true);}__except(EXCEPTION_EXECUTE_HANDLER){interact01_key_fault();}}
// The drawn "R: <verb>" prompt target (non-hostile, in reach, visible), at most every 100 ms.
inline void drawn_inner04(const kja_int03::Frame& f,const Native& n){
    using namespace kja_int03;auto& d=kja_interact01::drawn;d.next=f.now+100;
    List& L=click_list;gather(n,kja_int03::cfg.range_m,L);
    const Aim a=f.j?aim_of(*f.j):Aim{};
    const Pick p=pick(L.c,L.n,a,kja_int03::cfg,[&](int i){return !L.c[i].hostile&&(in_reach(L.c[i],kja_int03::cfg)||(kja_int04::cfg.mines&&L.c[i].kind==Kind::mine))&&visible(n,L.obj[i]);});
    if(p.index<0){d.id=none;clear_ring();return;}
    const Candidate& c=L.c[p.index];
    if(d.id!=c.id)++kja_interact01::stats.drawn_prompts;
    d.id=c.id;d.kind=c.kind;d.at=f.now;_snprintf_s(d.text,sizeof d.text,_TRUNCATE,"%s: %s",drawn_key,verb_name(verb(c.kind,false)));
    if(cfg.selector&&kja_int04::cfg.mines&&c.kind==Kind::mine&&!f.fight&&p.source==Source::aim){
        // Explicit aimed, detected mine only; never redirect an armed combat target.
        focus_edge(n,L.obj[p.index],c.id);
        if(field<uint32_t>(n.ci,0x2b4)!=client_id(c.id)){clear_ring();return;}
        Shown mine;mine.id=c.id;mine.kind=c.kind;mine.in_reach=in_reach(c,kja_int03::cfg);
        select_inner04(n,mine,f.now);state.armed_mine=kja_int04::ring.target==c.id;
        if(state.armed_mine){kja_int04::prompt(kja_int04::ring,d.text,sizeof d.text,"R");
            if(!mine.in_reach)strcat_s(d.text," - move closer");}
    }else clear_ring();
}
// A drawn mine preview may own a ring; a prompt fault clears that ownership and is counted by INTERACT01.
inline void interact01_drawn_fault(){clear_ring();kja_interact01::drawn.id=none;kja_interact01::feature_fault(kja_interact01::Feature::drawn,"drawn");}
inline void drawn_safe04(const kja_int03::Frame& f,const Native& n){__try{drawn_inner04(f,n);}__except(EXCEPTION_EXECUTE_HANDLER){interact01_drawn_fault();}}
inline void select_safe04(const Native& n,const Shown& s,uint64_t now){__try{select_inner04(n,s,now);}__except(EXCEPTION_EXECUTE_HANDLER){fault("select");}}
inline void adopt_safe04(const kja_int03::Frame& f,const Native& n){__try{adopt_inner04(f,n);}__except(EXCEPTION_EXECUTE_HANDLER){fault("adopt");}}

// Per bridge frame, in place of kja_int03::frame. Returns true while the interaction hold runs (the bridge leases the
// body, or with interact_lease=0 reports KJA_SCRIPT_APPROACH as c008 did).
// One guarded step per frame (wait, cancels, pass 2, LastUsedBy evidence). A fault counts in LOOTLIVE61's own
// ledger (2 turn it off for the session), never in INT03's.
inline void lootlive61_safe04(const kja_int03::Frame& f,const Native* n){
    __try{kja_lootlive61::tick(n,f.now,f.requested,f.drawn,f.fight,f.click,f.scene,f.paused);}
    __except(EXCEPTION_EXECUTE_HANDLER){kja_lootlive61::fault("tick",kja_lootlive61::pend.target);}
}
inline bool frame(const kja_int03::Frame& f,const Shown& shown){
    auto& S=kja_int03::state;
    if(!state.hold.held&&state.have_target&&f.now>state.target_until)state.have_target=false; // D8
    const bool window=S.window.step(f.paused,f.now,kja_int03::cfg);
    if(!f.requested){
        kja_lootlive61::cancel("kja_off",f.now);
        if(state.hold.held){INT03_LOG("INT03 release reason=kja_off origin=%s target=%08x",origin_name(state.hold.origin),state.hold.target);end_hold();}
        S.edge.reset();S.raw.reset();S.window.close();clear_ring();state.key_edge.reset();kja_interact01::drawn.id=none;return false;
    }
    Native n;const bool have=kja_int03::native_safe(n);
    lootlive61_safe04(f,have?&n:nullptr);
    if(have&&(state.offer_actor!=n.pid||state.offer_area!=n.area)){
        clear_ring();kja_int04::memory=kja_int04::Memory{};state.offer_actor=n.pid;state.offer_area=n.area;
    }
    state.offered={};state.armed_mine=false;
    if(state.hold.held)hold_safe04(f,have?&n:nullptr);
    const bool context_live=have&&!S.faulted&&f.active&&!f.scene&&!f.paused&&!f.toggling&&!f.blocked&&!state.hold.held;
    const bool selector_live=context_live&&cfg.selector;
    if(selector_live&&!f.drawn&&!(f.fight&&shown.kind==Kind::mine))select_safe04(n,shown,f.now);
    else if(!state.hold.held&&(!selector_live||!f.drawn))clear_ring();
    // Refresh before R and wheel routing. Mine focus is sampled each frame, not from a 100 ms stale hint.
    const bool drawn_prompt=cfg.key_bound&&kja_interact01::cfg.enabled&&kja_interact01::cfg.key_drawn
        &&!kja_interact01::ffaults.key_off&&!kja_interact01::ffaults.drawn_off
        &&(!f.fight||kja_interact01::cfg.key_combat);
    if(context_live&&f.drawn&&drawn_prompt){
        if(kja_int04::cfg.mines||f.key||f.now>=kja_interact01::drawn.next)drawn_safe04(f,n);
    }else if(f.drawn){clear_ring();kja_interact01::drawn.id=none;}
    if(f.drawn&&!state.armed_mine)clear_ring();
    const bool fire=S.edge.step(f.click,f.active);
    const bool raw=S.raw.step(f.click,!f.paused&&!f.scene&&f.player_valid);
    if(fire){
        kja_int03::ClickInput in;in.drawn=f.drawn;in.toggling=f.toggling;in.blocked=f.blocked;in.busy=state.hold.held;in.faulted=S.faulted;
        const Refuse why=kja_int03::click_gate(in);
        if(why==Refuse::drawn){} // a drawn click is a JA attack: no INT03/INT04 decision, no log
        else if(why!=Refuse::ok)kja_int03::refuse(why,f,state.hold.held?state.hold.target:none,Kind::none,Source::none,0,0,-1,-1);
        else if(!have)kja_int03::refuse(Refuse::native,f,none,Kind::none,Source::none,0,0,-1,-1);
        else click_safe04(f,n);
    }else if(raw&&!f.active&&!f.drawn&&f.now-S.context_logged>=1000){
        S.context_logged=f.now;
        if(state.hold.held)kja_int03::refuse(Refuse::busy,f,state.hold.target,Kind::none,Source::none,0,0,-1,-1);
        else kja_int03::refuse(Refuse::context,f,none,Kind::none,Source::none,0,0,-1,-1);
    }
    // R through the same INT04 path (the bridge owns R only in the Action context, where Live is active).
    if(kja_interact01::cfg.enabled){
        const bool kfire=state.key_edge.step(f.key,f.active);
        if(kfire&&!fire){
            kja_interact01::KeyInput ki;ki.press=true;ki.live=f.active;ki.drawn=f.drawn;ki.fight=f.fight;ki.hold=state.hold.held;
            ki.requested=f.requested;ki.key_off=kja_interact01::ffaults.key_off;
            const auto route=kja_interact01::route_key(ki,kja_interact01::cfg);++kja_interact01::stats.keys;
            if(route==kja_interact01::KeyRoute::interact){
                kja_int03::ClickInput in;in.drawn=false;in.toggling=f.toggling;in.blocked=f.blocked;in.busy=state.hold.held;in.faulted=S.faulted;
                const Refuse why=kja_int03::click_gate(in);
                if(why!=Refuse::ok){++kja_interact01::stats.refusals;kja_int03::refuse(why,f,state.hold.held?state.hold.target:none,Kind::none,Source::none,0,0,-1,-1);}
                else if(!have)kja_int03::refuse(Refuse::native,f,none,Kind::none,Source::none,0,0,-1,-1);
                else key_safe04(f,n);
            }else if(route!=kja_interact01::KeyRoute::none){++kja_interact01::stats.refusals;
                INTERACT01_LOG("INTERACT01 refuse reason=%s target=%08x drawn=%d mode=%s",kja_interact01::key_route_name(route),
                    kja_target02_shown_or_none(),int(f.drawn),f.fp?"fp":"3p");}
        }
        const LONG sw=InterlockedCompareExchange(&kja_interact01::swallowed_raw,0,0);
        if(sw!=kja_interact01::swallowed_seen){kja_interact01::stats.swallowed+=unsigned(sw-kja_interact01::swallowed_seen);
            kja_interact01::swallowed_seen=sw;INTERACT01_LOG("INTERACT01 key swallowed why=hold count=%ld target=%08x",sw,state.hold.target);}
        if(!f.drawn||!f.active||!drawn_prompt)kja_interact01::drawn.id=none;
    }
    if(window&&have&&!S.faulted&&!state.hold.held&&!f.scene)adopt_safe04(f,n);
    return state.hold.held;
}
// Single bridge/test seam: consume mine/ring deltas before the Force selector sees its monotonic total.
inline uint32_t wheel_total(uint32_t raw,bool active,bool drawn,bool toggling,bool scene){
    const auto& offer=state.offered;
    const bool mine=offer.kind==Kind::mine&&(!drawn||state.armed_mine);
    const bool owns=kja_int04::claim(active,drawn,toggling,scene,
        offer.id!=none&&kja_int04::ring.target==offer.id,offer.in_reach,kja_int04::ring.n,kja_int04::cfg,mine);
    const uint32_t owner=owns?offer.id:none;
    if(kja_int04::wheel.owner!=owner)INT04_LOG("INT04 wheel owner=%08x drawn=%d mine=%d reach=%d",owner,int(drawn),int(mine),int(offer.in_reach));
    const int steps=kja_int04::wheel.step(raw,owns,owner);
    if(steps){kja_int04::scroll(steps);state.rebuild_due=true;
        if(state.armed_mine){auto& d=kja_interact01::drawn;kja_int04::prompt(kja_int04::ring,d.text,sizeof d.text,"R");
            if(!offer.in_reach)strcat_s(d.text," - move closer");}}
    return kja_int04::wheel.force_total(raw);
}
inline void status(){
    INT04_LOG("INT04 status issued=%u done=%u stalls=%u timeouts=%u refused=%u fallbacks=%u adopted=%u lost=%u held=%d ring=%d/%08x "
        "wheel_consumed=%u selector=%d lease=%d",state.issued,state.done,state.stalls,state.timeouts,state.refused,state.fallbacks,
        state.adopted,state.lost,int(state.hold.held),kja_int04::ring.n,kja_int04::ring.target,kja_int04::wheel.consumed,
        int(cfg.selector),int(cfg.lease));
}
}
