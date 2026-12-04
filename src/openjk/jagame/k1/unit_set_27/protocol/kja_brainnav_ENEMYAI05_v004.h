#pragma once
// ENEMYAI05 v004 (Claude 2026-10-08, v017 lane; v002 behaviour-lens findings 4 and 9). Pure, engine-free, offline-tested by
// k2/v004/tests_ENEMYAI05_v004.cpp. Two small decisions the JA glue (kja_enemyai05_ENEMYAI05_v003.inl, AIDROID02 v002 glue)
// makes every think:
//
// 1. kja_bnav: obstacle detour for brain locomotion. v003 brains walked straight lines to their hook and only stopped when
//    the 2-trace step probe failed, so a rammer whose line crossed a crate or console pushed into it forever and never
//    attacked (v013's Grenadier path and K2 pathing did navigate). Steering (Game AI Uncovered vol. 1 p.142, "Fluid
//    Movement" 13.6.1: steer away from a detected obstacle rather than stop) inside the same <= 2 traces per think:
//    a failed probe rotates the wanted direction 45 -> 90 -> 135 degrees to one side (sticky for 2.5 s, so it does not
//    ping-pong), then the other side; a working detour is held 700 ms before the direct line is tried again; when all six
//    directions fail the brain is told `blocked` (ends gap closers / backsteps / retreats) and asks its coordinator for a
//    different hook (the pincer goes around the other way). The glue probes ONE direction per think (2 traces).
// 2. kja_bpool: one shared attack-token pool per target across the two coordinators (Game AI Uncovered vol. 1 p.47: a
//    limited token pool controls and balances a group's responses). v003 capped melee commits (2, heavy = 2) and gunner
//    fire tickets (3) separately, so one T3-M4 could take 3 bursting gunners plus 2 committed rammers at once. v004: at most
//    SharedAttackCap (4) attackers per target. A gunner takes a fire ticket only while fire holders + melee commits < 4; a
//    melee brain's commit cap shrinks to 4 - fire holders but never below 1 (a rammer in reach is never frozen by gunners).
#include "kja_brainfire_ENEMYAI05_v003.h"
#include <cmath>
#include <cstdint>

namespace kja_bnav {
constexpr int HoldMs=700,SideMemoryMs=2500,IdleResetMs=1000;
constexpr float StepDeg[3]={45.f,90.f,135.f};
struct State {
    int step=0;            // 0 = direct line; 1..3 = StepDeg[step-1] to `side`
    int side=1;bool flipped=false;int side_until=0;int hold_until=0;int last_move=-100000;
    uint32_t detours=0,stuck=0,fails=0,rehooks=0;
};
inline void rotate(float x,float y,float deg,float& ox,float& oy){
    const float a=deg*3.14159265f/180.f,c=std::cos(a),s=std::sin(a);ox=x*c-y*s;oy=x*s+y*c;
}
// The direction to probe (and walk) this think for the wanted unit direction (wx,wy). True = a detour is active.
inline bool choose(State& s,int now,float wx,float wy,float& px,float& py){
    if(now-s.last_move>IdleResetMs){s.step=0;s.flipped=false;s.hold_until=0;}   // a fresh walk starts on the direct line
    s.last_move=now;
    if(s.step>0&&s.hold_until>0&&now>=s.hold_until){s.step=0;s.flipped=false;s.hold_until=0;} // held long enough: retry direct
    if(s.step==0){px=wx;py=wy;return false;}
    rotate(wx,wy,float(s.side)*StepDeg[s.step-1],px,py);return true;
}
struct Result { bool move=false,blocked=false,rehook=false,started=false; };
// Report a FRESH probe of the direction choose() returned (never a cached one). pref_side: -1/+1 preferred first side
// (the brain's circle sign), 0 = keep the remembered side.
inline Result report(State& s,int now,bool ok,int pref_side){
    Result r;
    if(ok){r.move=true;if(s.step>0&&s.hold_until==0){s.hold_until=now+HoldMs;++s.detours;r.started=true;}return r;}
    ++s.fails;s.hold_until=0;
    if(s.step==0){
        if(now>=s.side_until&&pref_side)s.side=pref_side<0?-1:1;
        s.side_until=now+SideMemoryMs;s.step=1;s.flipped=false;return r;
    }
    if(s.step<3){++s.step;return r;}
    if(!s.flipped){s.flipped=true;s.side=-s.side;s.side_until=now+SideMemoryMs;s.step=1;return r;}
    s.step=0;s.flipped=false;++s.stuck;++s.rehooks;r.blocked=true;r.rehook=true;return r;
}
}

namespace kja_bpool {
using kja_bfire::SharedAttackCap;
// Melee commit cap on a target with `fire_holders` gunners holding fire tickets (kit cap = kja_eai05 KitKnobs.committed_cap).
inline unsigned melee_cap(unsigned kit_cap,int fire_holders){
    int room=SharedAttackCap-(fire_holders>0?fire_holders:0);if(room<1)room=1;
    return unsigned(room)<kit_cap?unsigned(room):kit_cap;
}
// May a gunner take a NEW fire ticket? (holders = other gunners' tickets, melee = committed melee weight on the target)
inline bool fire_room(int holders,int melee){return holders<kja_bfire::FireTickets&&holders+(melee>0?melee:0)<SharedAttackCap;}
}
