// GPL-2.0-only. GRIP02 (c007 F5, 2026-10-06): versioned FCAST01/CASTGUARD01 gesture block of KJA_ClientThink.
// Include after g_local.h, kja_fcast_FCAST01_v001.h and kja_cast_guard_CASTGUARD01_v001.h. No gi/ent access, so the offline
// test (k2/v004/tests_gesture_GRIP02_v001.cpp) runs this exact code against doubles.
//
// Grip window (G_GRIP gestures only; lightning, drain, push and self keep the FCAST01 K2 cast window unchanged):
//  - "grip"  : the JA GRIP hold is Holding (F held, effect applied, no boundary).
//  - once a grip hold was seen in this castGuard episode, nothing else keeps the window open: F-up (victim Suspended),
//    the effect end or a boundary closes it and BOTH_FORCEGRIP_RELEASE plays once.
//  - "fheld" : before the hold (press -> K2 authorization, ~0.1-0.5 s) K2's cast window counts while F is held.
//  - "k2cast": no GRIP02 link (older bridge or stale mapping) keeps the FCAST01 rule. c007 review fix L-c (Claude
//    2026-10-06): so does a TAP (F up before any GRIP hold was seen in this K2 cast): a tapped Choke/Kill/Crush suspends
//    the victim at once (AutoHold, never Holding), a failed attribution falls back to STUN01 and K2-AI targets refuse the
//    grip, so the arm shows for K2's cast window exactly as in c006. Once a hold was seen in the cast, F-up closes it.
// Sustain (stock wp_saber.cpp ForceGrip hold, 13662-13668): every think, set BOTH_FORCEGRIP_HOLD only when another torso clip
// replaced it (never restart it on timer expiry) and floor torsoAnimTimer at 100; keep the saber out (LS_READY, BLOCKED_NONE,
// weaponTime >= 100). Sustain runs only while castGuard is active and not interrupted, so real interrupts keep their state.
#pragma once
#include <stdint.h>
namespace kja_cast_gesture02 {
enum Source:int { None=0, Grip=1, K2Cast=2, FHeld=3 };
inline const char* source_name(int s){
    switch(s){case Grip:return "grip";case K2Cast:return "k2cast";case FHeld:return "fheld";default:return "none";}
}
struct Window {
    uint32_t episode=0,woundCast=0xfffu;bool gripSeen=false;
    bool castSeen=false; // L-c: a GRIP hold was seen during the current K2 cast (cleared when K2's cast bit drops)
    // grip_hold: KJA_GripGesture(); k2cast: K2 FORCE_CAST bit; grip_row: K2's row maps to the grip gesture;
    // link: KJA_GripLinkValid(); fheld: KJA_GripFHeld(); grip_episode: castGuard active with gesture G_GRIP.
    int decide(bool grip_hold,bool k2cast,bool grip_row,bool link,bool fheld,bool grip_episode)const{
        if(grip_hold)return Grip;
        if(grip_episode&&gripSeen)return None;
        if(!k2cast)return None;
        if(!grip_row||!link)return K2Cast;
        if(fheld)return FHeld;
        return castSeen?None:K2Cast; // L-c: a tap keeps the c006 K2 cast window until a hold is seen
    }
    // After castGuard.update(): track whether this episode has seen a real grip hold. casting = K2's FORCE_CAST bit.
    void after(uint32_t guard_episode,bool active,int source,bool casting){
        if(source==Grip)castSeen=true;else if(!casting)castSeen=false;
        if(guard_episode!=episode){episode=guard_episode;gripSeen=false;}
        if(!active){gripSeen=false;return;}
        if(source==Grip)gripSeen=true;
    }
};
// Stock-style hold sustain. set(anim) issues the caller's NPC_SetAnim(TORSO, anim, OVERRIDE|HOLD).
template<class PS,class Set> inline void sustain(PS& ps,int hold,Set set){
    if(!hold)return;
    if(ps.torsoAnim!=hold)set(hold);
    if(ps.torsoAnimTimer<100)ps.torsoAnimTimer=100;
    ps.saberMove=ps.saberBounceMove=LS_READY;ps.saberBlocked=BLOCKED_NONE;
    if(ps.weaponTime<100)ps.weaponTime=100;
}
struct Inputs {bool grip_hold=false,k2cast=false,self=false,link=false,fheld=false,eligible=false,hard=false;
    uint32_t incomingRow=0xfffu,player=0,woundRow=0xfffu;
    bool dominion=false,dominionBlocked=false,dominionCaster=false;};
inline bool dominion_frame(const Inputs& in,bool previous) {
    return in.incomingRow==32||(in.incomingRow==0xfffu&&(in.dominion||previous));
}
inline int dominion_source(const Inputs& in) {
    if(!in.eligible||in.hard||in.dominionBlocked||!in.dominionCaster||!in.fheld)return None;
    if(in.dominion)return Grip;
    return in.k2cast&&in.incomingRow==32?FHeld:None;
}
inline bool uses_wound_pose(uint32_t incoming,uint32_t heldWound){
    return heldWound!=0xfffu&&(incoming==heldWound||incoming==0xfffu);
}
struct Result {int source=None;bool force_now=false,begin=false,release=false,ended=false;uint32_t row=0xfffu;
    int gesture=0,oldGesture=0;};
// One think of the gesture block. Same order and castGuard calls as the FCAST01 block it replaces.
template<class Guard,class PS,class Set>
inline Result run(Window& w,Guard& guard,PS& ps,const Inputs& in,Set set){
    Result r;
    const bool dominion=dominion_frame(in,guard.active&&guard.spell==32);
    const bool wound=uses_wound_pose(in.incomingRow,in.woundRow);
    // Keep the original cast tell. Promote its existing episode only after the
    // exact Wound body has entered Holding following the native save.
    if(wound&&guard.active&&!guard.interrupted&&in.eligible&&!in.hard&&
       guard.actor==in.player&&guard.spell==in.woundRow)guard.gesture=kja_fcast::G_GRIP;
    const bool grip_row=in.k2cast&&kja_fcast::gesture(in.incomingRow,in.self)==kja_fcast::G_GRIP;
    if(!in.k2cast)w.woundCast=0xfffu;
    if(wound&&in.k2cast)w.woundCast=in.woundRow;
    // The native cast flag can outlive F-up or expiry. Do not replay its tell
    // after the held Wound episode has already ended.
    const bool woundEnded=!wound&&in.k2cast&&w.woundCast!=0xfffu&&in.incomingRow==w.woundCast;
    r.source=dominion?dominion_source(in):
        woundEnded?None:w.decide(in.grip_hold,in.k2cast,grip_row,in.link,in.fheld,guard.active&&guard.gesture==kja_fcast::G_GRIP);
    r.force_now=r.source!=None;
    r.release=guard.active&&!guard.interrupted&&!r.force_now&&in.eligible&&!in.hard&&
        (!dominion||!in.dominionBlocked)&&guard.actor==in.player;
    const bool wasActive=guard.active;r.oldGesture=guard.gesture;
    r.row=dominion?32u:wound?in.woundRow:
        in.grip_hold&&in.incomingRow==0xfffu&&guard.active&&guard.gesture==kja_fcast::G_GRIP?guard.spell:in.incomingRow;
    r.gesture=(dominion||in.grip_hold)?int(kja_fcast::G_GRIP):kja_fcast::gesture(r.row,in.self);
    r.begin=guard.update(r.force_now,in.eligible,in.hard,in.player,r.row,r.gesture);
    if(r.begin)set(kja_fcast::start_anim(r.gesture));
    if(guard.active&&!guard.interrupted){const int hold=kja_fcast::hold_anim(guard.gesture);
        if(guard.gesture==kja_fcast::G_GRIP)sustain(ps,hold,set);
        else if(hold&&ps.torsoAnimTimer<=0)set(hold);}
    if(r.release){const int rel=kja_fcast::release_anim(r.oldGesture);if(rel)set(rel);}
    w.after(guard.episode,guard.active,r.source,in.k2cast);
    r.ended=wasActive&&!guard.active;
    return r;
}
// Log throttle: the first 400 begin/release/end lines, then every 50th.
struct Throttle {unsigned n=0;bool next(){++n;return n<=400||n%50==0;}};
}
