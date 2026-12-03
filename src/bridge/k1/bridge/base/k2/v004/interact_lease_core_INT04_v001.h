// INT04 (c009 round 15, Claude 2026-10-06): holstered-interaction hand-off policy. Pure and pointer-free (no native calls,
// no Windows headers), so every rule here is tested offline (tests_INT04_v001.cpp).
//
// Director (Peragus commentary, candidate008): "after using the computer I'm frozen in JKA and have to toggle F10";
// "every interaction pulls me out of JKA". Live log facts (20261006T142811_candidate008_v001): every INT03 issue
// injected KJA_SCRIPT_APPROACH, so the DL13 Authority took the script hold (BLOCKED: the JA world paused, LIVEDROP,
// FPV01 hand-off) and handed back through the strict acknowledgement or its 1.5 s fallback. The fallback forced the
// resume even when JA said its hull was not clear (miss 0x90 = yaw 0x80 + not RESUME_SAFE 0x10): the JA player then
// started inside the placeable it had been parked against and could not move until F10.
//
// INT04 replaces that with:
//  - Hold04: when the interaction is finished (queue seen and drained, settle without a queue, stall, timeout);
//  - Lease: while the hold runs K2 owns the body with JA FOLLOWING and NO script block (the CM01 classic-hold path,
//    authority_INT04_v001.h), so the JA world keeps running and the release is the 1-2 frame follow-ack;
//  - Stuck: the F10 workaround automated (JA owns, movement held, feet still, within 10 s of a hand-back, no knockdown/
//    pain/saber-lock anim) -> a short heal lease whose release re-syncs JA with a TELEPORT; still stuck -> F10 off/on;
//  - Retreat: the K2-side step back when JA reports "not clear" (0x10) during a hand-back, never a forced resume.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kja_int04 {
// ---------------------------------------------------------------- the interaction hold ----
struct HoldConfig {
    uint32_t settle_ms=500;      // INT03 value: with nothing ever queued, the click is finished after this long
    uint32_t drained_ms=120;     // a queue that was seen and is now empty: finished after this long from the begin...
    uint32_t drained_frames=2;   // ...and this many consecutive empty frames (K2 queues a group at once; one frame of slack)
    uint32_t stall_ms=3000;      // [kja] interact_stall_ms: no progress (feet, queue head, combat roll) for this long
    uint32_t timeout_ms=10000;   // INT03 [kja] interact_timeout_ms: total time outside scenes
    float progress_m=.05f;       // feet movement that counts as progress (K2 approach walk)
};
enum class HoldEnd:uint8_t {idle,holding,done,stall,timeout,lost};
inline const char* hold_end_name(HoldEnd e){
    switch(e){case HoldEnd::idle:return "idle";case HoldEnd::holding:return "holding";case HoldEnd::done:return "done";
    case HoldEnd::stall:return "stall";case HoldEnd::timeout:return "timeout";default:return "lost";}
}
// Per-frame observation of the K2 player while the hold runs.
struct HoldSample {
    bool same_actor=true;   // controlled player and area unchanged
    bool queue_valid=true;  // the queue walk succeeded (an unreadable queue counts as queued: authority stays native)
    uint32_t op=0;          // queue head op, 0 = empty
    bool scene=false;       // dialogue/cutscene/GUI/pause: time frozen, counts as progress
    float feet[3]{NAN,NAN,NAN};
    uint32_t rolls=0;       // bash waiver roll counter (a combat round is progress)
    bool keep=false;        // INTERACT01: keep the hold open (queued + progress) while a container rescue settles
};
struct Hold04 {
    bool held=false;uint32_t player=0,area=0,target=0,op=0;uint8_t origin=0;
    uint64_t since=0,last=0,frozen=0,ended_ms=0,progress_at=0;
    bool seen_queued=false;uint32_t empty_frames=0,last_op=0,last_rolls=0;float mark[3]{NAN,NAN,NAN};
    void begin(uint8_t o,uint32_t p,uint32_t a,uint32_t t,uint32_t queue_op,uint64_t now){
        *this=Hold04{};held=true;origin=o;player=p;area=a;target=t;op=queue_op;since=last=progress_at=now;
        seen_queued=queue_op!=0;last_op=queue_op;
    }
    uint64_t elapsed(uint64_t now)const{const uint64_t total=now>=since?now-since:0;return total>frozen?total-frozen:0;}
    HoldEnd step(uint64_t now,const HoldSample& s,const HoldConfig& c){
        if(!held)return HoldEnd::idle;
        const uint64_t dt=now>=last?now-last:0;last=now;
        if(s.scene){frozen+=dt;progress_at=now;}
        const bool queued=!s.queue_valid||s.op!=0||s.keep;
        if(queued){seen_queued=true;empty_frames=0;}else ++empty_frames;
        // Progress: the queue head changed, the feet moved, a combat round rolled.
        bool moved=false;
        if(std::isfinite(s.feet[0])&&std::isfinite(s.feet[1])&&std::isfinite(s.feet[2])){
            if(!std::isfinite(mark[0])){for(int i=0;i<3;++i)mark[i]=s.feet[i];}
            else{const float dx=s.feet[0]-mark[0],dy=s.feet[1]-mark[1],dz=s.feet[2]-mark[2];
                if(dx*dx+dy*dy+dz*dz>=c.progress_m*c.progress_m){moved=true;for(int i=0;i<3;++i)mark[i]=s.feet[i];}}
        }
        if(s.op!=last_op||s.rolls!=last_rolls||moved||s.keep)progress_at=now;
        last_op=s.op;last_rolls=s.rolls;
        const uint64_t ms=elapsed(now);
        HoldEnd r=HoldEnd::holding;
        if(!s.same_actor)r=HoldEnd::lost;
        // drained_ms is wall time from the click (it only guards the asynchronous queueing at the start); settle_ms and the
        // timeout are scene-free time, as INT03.
        else if(!s.scene&&!queued&&(seen_queued?(now-since>=c.drained_ms&&empty_frames>=c.drained_frames):ms>=c.settle_ms))r=HoldEnd::done;
        else if(!s.scene&&ms>c.timeout_ms)r=HoldEnd::timeout;
        else if(!s.scene&&queued&&c.stall_ms&&now-progress_at>=c.stall_ms)r=HoldEnd::stall;
        if(r!=HoldEnd::holding){held=false;ended_ms=ms;}
        return r;
    }
    void release(){held=false;}
};

// ---------------------------------------------------------------- the stuck watchdog (F10 automated) ----
// Review fix D1 (2026-10-06): the JA SP animations during which a held movement key legitimately does not move the player:
// knockdown/get-up (PM_InKnockDown, PM_InGetUp, PM_InForceGetUp), pain (PM_PainAnim), saber lock and super-break (every
// BOTH_LK_*, PM_SaberLockAnim) and the locked/grabbed/hang anims (PM_LockedAnim). Values of the project's own
// ja/openjk/code/game/anims.h (generated by research/c009_round15_v001/int04/ja_anim_exempt_INT04_v001.py: 163 values from
// 163 names); tests_INT04_v001.cpp re-derives every one from anims.h itself, so a changed enum fails the test build.
struct AnimRange {int32_t lo,hi;};
constexpr AnimRange ja_exempt_ranges[]={{95,112},{740,835},{838,838},{841,841},{848,849},{1219,1246},{1277,1281},
    {1284,1287},{1289,1291},{1300,1304}};
inline bool ja_exempt_anim(int32_t a){
    for(const auto& r:ja_exempt_ranges)if(a>=r.lo&&a<=r.hi)return true;
    return false;
}
struct StuckConfig {
    bool enabled=true;           // [kja] interact_unstick
    uint32_t window_ms=600;      // [kja] unstick_ms: movement held this long...
    float move_m=.02f;           // ...while the feet moved less than this
    uint32_t cooldown_ms=3000;   // [kja] unstick_cooldown_ms: at most one heal per cooldown
    // Review fix D1: armed only this long after a K2->JA hand-back (every reported freeze followed one; 0 = always armed).
    uint32_t handback_ms=10000;  // [kja] unstick_handback_ms
    // Review fix D2: still stuck window_ms after the heal (same episode, within check_ms) -> the director's F10 off/on.
    bool toggle=true;            // [kja] unstick_toggle
    // ...only when the intended move heading changed by >= this while stuck (a true freeze blocks every direction; a
    // head-on wall/closed door/NPC blocks one, and any other heading slides): [kja] unstick_toggle_deg (0 = no condition).
    float toggle_spread_rad=1.0471976f;
    uint32_t check_ms=3000;      // the heal's episode
};
struct StuckInput {
    bool owned=false;        // JA owns the player (control.active, owner JA, Action mode)
    bool keys=false;         // JA locomotion keys held (W/A/S/D, up/down/left/right; not jump: D1)
    bool excluded=false;     // stunned, airborne, yielding, wall move/acrobatic, scene, JA paused/following/dead
    float feet[3]{NAN,NAN,NAN};
    int32_t legs_anim=-1,torso_anim=-1; // D1: JA's raw anims (ja_exempt_anim)
    float heading=NAN;       // D2: intended world move heading (view yaw + held keys), NaN = none
};
enum class StuckAction:uint8_t {none,heal,toggle};
inline const char* stuck_action_name(StuckAction a){return a==StuckAction::heal?"heal":a==StuckAction::toggle?"toggle":"none";}
struct Stuck {
    bool armed=false,check=false;uint64_t since=0,last_heal=0,handback_at=0,healed_at=0;float origin[3]{},healed_feet[3]{};
    unsigned heals=0,toggles=0,handbacks=0;float moved=0,ref=NAN,spread=0;
    // The bridge reports each real K2->JA hand-back (C009-FIX A1: Live rising after a non-heal lease release, a DL13 resume
    // accept (strict/yaw/forced) or Live on (F10/VERT05); never a pause, a plain GUI, alt-tab or a LIVEDROP blip).
    void handback(uint64_t now){handback_at=now?now:1;++handbacks;}
    void track(float h){
        if(!std::isfinite(h))return;
        if(!std::isfinite(ref)){ref=h;return;}
        spread=std::max(spread,std::fabs(std::remainder(h-ref,6.2831853f)));
    }
    // heal = run one heal now (the bridge logs "INT04 stuck" with JA's state and leases the body for 3 frames; the release
    // re-syncs JA with a TELEPORT). toggle = the heal did not help: run F10 off/on (bridge, one frame apart).
    StuckAction step(uint64_t now,const StuckInput& in,const StuckConfig& c){
        const bool finite=std::isfinite(in.feet[0])&&std::isfinite(in.feet[1])&&std::isfinite(in.feet[2]);
        if(check){
            bool over=now-healed_at>c.check_ms;
            if(finite){const float dx=in.feet[0]-healed_feet[0],dy=in.feet[1]-healed_feet[1],dz=in.feet[2]-healed_feet[2];
                over=over||dx*dx+dy*dy+dz*dz>=c.move_m*c.move_m;}
            if(over)check=false;
        }
        const bool recent=!c.handback_ms||(handback_at&&now-handback_at<=c.handback_ms);
        const bool anim=ja_exempt_anim(in.legs_anim)||ja_exempt_anim(in.torso_anim);
        if(!c.enabled||!in.owned||!in.keys||in.excluded||anim||!finite||!(recent||check)){armed=false;return StuckAction::none;}
        if(!armed){armed=true;since=now;for(int i=0;i<3;++i)origin[i]=in.feet[i];moved=0;
            if(!check){ref=NAN;spread=0;}
            track(in.heading);return StuckAction::none;}
        track(in.heading);
        const float dx=in.feet[0]-origin[0],dy=in.feet[1]-origin[1],dz=in.feet[2]-origin[2];
        moved=std::sqrt(dx*dx+dy*dy+dz*dz);
        // C009-FIX (review A1/B2): JA moved the body under its own keys since the hand-back, so this hand-back did not freeze
        // it: the window closes (a later push into a wall/door/NPC is not a freeze). The next real hand-back re-arms it.
        if(moved>=c.move_m){since=now;for(int i=0;i<3;++i)origin[i]=in.feet[i];ref=NAN;spread=0;track(in.heading);handback_at=0;return StuckAction::none;}
        if(now-since<c.window_ms)return StuckAction::none;
        if(check){
            if(!c.toggle||spread<c.toggle_spread_rad)return StuckAction::none;
            check=false;last_heal=now;++toggles;armed=false;return StuckAction::toggle;
        }
        if(last_heal&&now-last_heal<c.cooldown_ms)return StuckAction::none;
        last_heal=now;++heals;armed=false;check=true;healed_at=now;for(int i=0;i<3;++i)healed_feet[i]=in.feet[i];
        return StuckAction::heal;
    }
};

// ---------------------------------------------------------------- the K2-side retreat planner ----
// When JA refuses the hand-back spot (not RESUME_SAFE, miss bit 0x10) for retreat_ms, K2 (which still owns the body)
// steps the player back from the interaction target: straight back 0.15/0.30/0.45/0.60 m, then 0.30/0.60 m at +-30 deg.
// Every point is validated by the native walkmesh query before it is committed; one commit per settle period so JA
// can follow and report. If no point works K2 keeps control ("INT04 retreat refused"): JA is never handed a solid pose.
struct RetreatConfig {bool enabled=true;uint32_t settle_ms=150;float max_dz=.4f;};
constexpr int retreat_points=8;
inline void retreat_offset(int i,float& dist,float& turn){
    static const float d[retreat_points]={.15f,.30f,.45f,.60f,.30f,.30f,.60f,.60f};
    static const float t[retreat_points]={0,0,0,0,.5235988f,-.5235988f,.5235988f,-.5235988f};
    dist=i>=0&&i<retreat_points?d[i]:0;turn=i>=0&&i<retreat_points?t[i]:0;
}
// Away heading: from the target to the feet when the target is known and near, else opposite the body facing.
inline float away_yaw(const float* feet,const float* target,bool have_target,float facing){
    if(have_target&&std::isfinite(target[0])&&std::isfinite(target[1])){
        const float dx=feet[0]-target[0],dy=feet[1]-target[1];
        if(dx*dx+dy*dy>1e-4f&&dx*dx+dy*dy<36.f)return std::atan2(dy,dx);
    }
    return std::isfinite(facing)?facing+3.14159265f:0.f;
}
enum class RetreatStep:uint8_t {idle,wait,committed,refused,exhausted};
struct Retreat {
    bool active=false,refused=false;int next=0;uint64_t last_ms=0;float origin[3]{},yaw=0;unsigned commits=0,episodes=0,refusals=0;
    float last_point[3]{};
    void reset(){active=false;refused=false;next=0;last_ms=0;}
    // try_point(x,y,z,out) validates and commits one point (native: FindNearbyValidPosition + SetPosition); true = moved.
    template<class Try> RetreatStep step(uint64_t now,bool wanted,const float* feet,float away,const RetreatConfig& c,Try try_point){
        if(!c.enabled||!wanted){if(active)reset();return RetreatStep::idle;}
        if(refused)return RetreatStep::exhausted;
        if(!active){active=true;next=0;last_ms=0;for(int i=0;i<3;++i)origin[i]=feet[i];yaw=away;++episodes;}
        if(last_ms&&now-last_ms<c.settle_ms)return RetreatStep::wait;
        while(next<retreat_points){
            float d,t;retreat_offset(next++,d,t);
            const float p[3]={origin[0]+d*std::cos(yaw+t),origin[1]+d*std::sin(yaw+t),origin[2]};
            float out[3]{};
            if(try_point(p,out)){last_ms=now;++commits;for(int i=0;i<3;++i)last_point[i]=out[i];return RetreatStep::committed;}
        }
        refused=true;++refusals;return RetreatStep::refused;
    }
};
// Validation of the native walkmesh answer for one retreat point (the native adapter calls this).
inline bool retreat_accept(const float* want,const float* got,const float* origin,float max_dz){
    for(int i=0;i<3;++i)if(!std::isfinite(got[i]))return false;
    const float ex=got[0]-want[0],ey=got[1]-want[1];
    if(ex*ex+ey*ey>.12f*.12f)return false;               // the walkmesh moved the point: not this candidate
    if(std::fabs(got[2]-origin[2])>max_dz)return false;   // no ledge drops or climbs
    const float ox=got[0]-origin[0],oy=got[1]-origin[1];
    return ox*ox+oy*oy>=.08f*.08f;                        // it must actually move the body out
}
}
