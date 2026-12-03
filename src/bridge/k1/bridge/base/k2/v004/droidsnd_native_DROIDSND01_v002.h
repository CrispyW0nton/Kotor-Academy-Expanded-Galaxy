#pragma once
// DROIDSND01 v002 native adapter (Claude 2026-10-07; supersedes v001). K2 plays its own droid servo for the JA-driven Live player.
//
// Call-site rewrites inside CSWCCreature::Update 0x007664B0, each `8B 8D B8 FE FF FF` (mov ecx,[ebp-0x148]) + `E8 rel32`;
// install() verifies all 11 bytes and the rel32 target before rewriting ONLY the 4 rel32 bytes; restore() writes them back:
//   0x007672C2 -> UpdateRollingSound 0x0077FB10 (thiscall, ret)                 = rolling_hook  (always, the fix)
//   0x00766A8F -> UpdateDirectMovementAnimation 0x00776FE0 (thiscall, ret)      = anim_hook     (ONLY with [kja] droidsnd01_anim=1)
// Both hooks are __fastcall(ecx=creature, edx unused): same register/stack contract as the thiscall callees.
//
// v002 changes (workflow verifier, 2026-10-07):
//  1. Hand-back restore. Every disarm (F10 off, dialogue/cutscene owner change, area/body change on the same body, stale frame
//     state, fault-free kill switch) zeroes a fed velocity, replays the animator's own stand transition (+0x4C = 1.0,
//     SelectIdleAnimation, +0x3D4, SetAnimation(idle,0,0)) when a fed walk/run ID is still on the body, and stops the servo.
//     If SetAnimation refuses, a per-body guard keeps the native servo off until K2 moves the body itself. A re-arm re-reads
//     the body, the plan and the patched sites.
//  2. K2 state gates (droidsnd_DROIDSND01_v002.h gate_of): pause, menus, dialogue/cutscene, JA dead/stale/paused, K2 dead,
//     debilitated (stun/paralysis/sleep/choke/dying), ENEMY01 stun-family and knockdown effects, a dialogue animation, or any
//     client animation that is not locomotion/stand/pause: the servo stops at once and the animator is fed 0. Native stealth
//     keeps pitch 1.0. JA airborne/acrobatic speed counts as standing (with the stop hold).
//  3. The animator feed (HK-47/step droids, K2 walk/run animation) is OFF by default; its call site is patched only when
//     [kja] droidsnd01_anim=1. Whether that site runs for the Live player is not proven offline (live check 2.x).
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include "droidsnd_DROIDSND01_v002.h"
namespace kja_droidsnd2_native {
using namespace kja_droidsnd2;
template<class T> inline T at(uintptr_t base,uintptr_t off){return *reinterpret_cast<const T*>(base+off);}
template<class T> inline void put(uintptr_t base,uintptr_t off,T v){*reinterpret_cast<T*>(base+off)=v;}
using Update=void(__thiscall*)(uintptr_t);
using Play=void(__thiscall*)(uintptr_t,int);
using SetVelocities=void(__thiscall*)(uintptr_t,float,float);
using Select=uint32_t(__thiscall*)(uintptr_t);
using Classify=int(__thiscall*)(uintptr_t,uint32_t);
using Server=uintptr_t(__thiscall*)(uintptr_t);
using Predicate=int(__thiscall*)(uintptr_t);
using Debilitated=int(__thiscall*)(uintptr_t,int);
using SetAnimation=int(__thiscall*)(uintptr_t,uint32_t,int,int);
struct Natives{
    Update update_rolling=reinterpret_cast<Update>(0x77fb10);  // CSWCCreature::UpdateRollingSound
    Update update_anim=reinterpret_cast<Update>(0x776fe0);     // CSWCCreature::UpdateDirectMovementAnimation
    Update stop=reinterpret_cast<Update>(0x77fac0);            // CSWCCreature::StopRollingSound
    Play play=reinterpret_cast<Play>(0x77fa00);                // CSWCCreature::PlayRollingSound(int rate_mode), ret 4
    SetVelocities set_velocities=reinterpret_cast<SetVelocities>(0x776e10); // forward, lateral; ret 8
    Select select_idle=reinterpret_cast<Select>(0x7759b0);     // CSWCCreature::SelectIdleAnimation, ret (word in ax)
    Classify anim_pause=reinterpret_cast<Classify>(0x7ef350);  // CSWCObject::AnimationPause(ushort), ret 4
    Classify anim_dialog=reinterpret_cast<Classify>(0x7ef780); // CSWCObject::AnimationDialog(ushort), ret 4 (ecx unused)
    Server player_server=reinterpret_cast<Server>(0x77d800);   // GetPlayerServerObject (callers pass ecx = client creature), ret
    Debilitated debilitated=reinterpret_cast<Debilitated>(0x6daa00); // CSWSCreature::GetIsDebilitated(int), ret 4
    Classify has_feat=reinterpret_cast<Classify>(0x84a1d0);    // CSWCCreatureStats::HasFeat(ushort), ret 4
    Predicate server_dead=nullptr;      // null = virtual server +0x94 (CSWSObject::IsDead family), as the animator calls it
    SetAnimation set_animation=nullptr; // null = virtual client +0x9C (CSWCCreature vftable 0x0099EE14 -> 0x007ED9A0, ret 0xC)
};
inline Natives natives{};
struct Site{uintptr_t call,target;void* hook;uint32_t original_rel=0;bool patched=false;};
constexpr uintptr_t k_rolling_site=0x7672c2,k_rolling_target=0x77fb10,k_anim_site=0x766a8f,k_anim_target=0x776fe0;
// CSWCCreature fields (K2-P3-S007/S008 tables + decomp v013 + disasm_v004).
constexpr uintptr_t off_id=0x4,off_anim=0x48,off_anim_speed=0x4c,off_appearance=0x224,off_drive_max=0x5c,off_flags=0x2ec,off_stats=0x310,
                    off_forward=0x3c8,off_lateral=0x3cc,off_selected=0x3d4,off_rolling=0x448,off_pitch=0x44c,off_playing=0x450,off_rate=0x454;
constexpr uint32_t k_feat_stealth_run=0xc5;
struct Info{int footsteptype=-1;char rolling[32]{};unsigned row=0xffffffffu;};
struct K2{uint16_t anim=0,idle=10000;bool pause=false,dialog=false,dead=false,debilitated=false,stealth=false;};
struct State{
    uintptr_t cc=0;uint32_t id=0;bool armed=false,loop=false,feed=false,released=false,fed_moving=false;
    Mode mode=Mode::stop;Gate gate=Gate::none;float speed=0.f,run_at=0.f,feed_v=0.f,pitch_offset=0.f;uint64_t stamp_ms=0;Gait gait;Info info;
    Kind kind=Kind::none;K2 k2;Counters loop_counts;
    uint32_t frames=0,moving=0,hooked_rolling=0,hooked_anim=0,fed=0,anim_moving=0,anim_loco=0,logged=0,gated=0,gate_logs=0;
};
// After a hand-back: keep the native servo off while the walk/run ID DROIDSND01 fed is still on this body (restore refused).
struct Guard{uintptr_t cc=0;uint32_t id=0;bool active=false;};
inline Config cfg{};
inline State st{};
inline Guard guard{};
inline DWORD thread=0;
inline bool faulted=false,foreign=false;
inline uint32_t faults=0,episodes=0,restores=0,restore_fail=0,guard_stops=0,suspends=0;
inline Site rolling_site{k_rolling_site,k_rolling_target,nullptr},anim_site{k_anim_site,k_anim_target,nullptr};
inline void (*log)(const char*,...)=nullptr;
inline bool (*describe)(uintptr_t cc,Info& out)=nullptr;
inline uint64_t default_clock(){return GetTickCount64();}
inline uint64_t (*clock_ms)()=default_clock;

inline int call_server_dead(uintptr_t s){
    if(natives.server_dead)return natives.server_dead(s);
    return reinterpret_cast<Predicate>(at<uintptr_t>(at<uintptr_t>(s,0),0x94))(s);
}
inline int call_set_animation(uintptr_t c,uint32_t anim){
    if(natives.set_animation)return natives.set_animation(c,anim,0,0);
    return reinterpret_cast<SetAnimation>(at<uintptr_t>(at<uintptr_t>(c,0),0x9c))(c,anim,0,0);
}
inline bool same_thread(){return GetCurrentThreadId()==thread;}
inline bool body_of(uintptr_t c){return c&&st.armed&&c==st.cc&&!faulted&&same_thread()&&at<uint32_t>(c,off_id)==st.id;}
inline bool fresh(){return clock_ms()-st.stamp_ms<=uint64_t(cfg.stale_ms);}
inline bool stop_loop(uintptr_t c){ // native StopRollingSound with bookkeeping; caller holds SEH
    if(!at<uintptr_t>(c,off_rolling))return false;
    const int pb=at<int>(c,off_playing),mb=at<int>(c,off_rate);natives.stop(c);
    count(st.loop_counts,pb,mb,at<int>(c,off_playing),at<int>(c,off_rate));return true;
}
// The animator's own stand transition at zero speed (0x007778DD..0x0077799x). Returns whether +0x48 left the walk/run family.
inline bool restore_anim(uintptr_t c){
    put<float>(c,off_anim_speed,1.f);
    const uint32_t idle=natives.select_idle(c)&0xffffu;
    put<uint32_t>(c,off_selected,idle);
    call_set_animation(c,idle);
    ++restores;const bool ok=!locomotion(at<uint16_t>(c,off_anim));if(!ok)++restore_fail;
    return ok;
}
// Hand the body back to K2: zero a fed velocity, give back K2's stand animation if a fed walk/run is still on it, stop the servo.
// Caller checked body_of-equivalent identity. Returns false on a fault.
inline bool restore_body(uintptr_t c,const char* reason){
    bool ok=true,guard_on=false;
    __try{
        if(st.fed)natives.set_velocities(c,0.f,0.f);
        const uint16_t before=at<uint16_t>(c,off_anim);
        if(restore_needed(st.fed_moving,before)){
            const bool back=restore_anim(c);guard_on=!back;
            if(log)log("DROIDSND01 restore id=%08x reason=%s anim=0x%04x -> 0x%04x %s",st.id,reason,unsigned(before),
                       unsigned(at<uint16_t>(c,off_anim)),back?"ok":"REFUSED(guard)");
        }
        if(st.loop)stop_loop(c);
        st.fed_moving=false;
    }__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;++faults;ok=false;}
    if(guard_on){guard.cc=c;guard.id=st.id;guard.active=true;}
    return ok;
}
inline void say_summary(const char* reason){
    if(!log)return;
    log("DROIDSND01 disarm id=%08x reason=%s kind=%s frames=%u moving=%u gated=%u servo_starts=%u servo_stops=%u servo_switches=%u hooked=%u "
        "fed=%u anim_loco=%u/%u restores=%u restore_fail=%u guard_stops=%u faults=%u",st.id,reason,kind_name(st.kind),st.frames,st.moving,st.gated,
        st.loop_counts.starts,st.loop_counts.stops,st.loop_counts.switches,st.hooked_rolling,st.fed,st.anim_loco,st.anim_moving,restores,restore_fail,
        guard_stops,faults);
}
// current: the client player creature this frame (0 if none). Only that body is touched; a body that changed (area load,
// SwitchPlayerCharacter) may already be freed and is never dereferenced.
inline void disarm(uintptr_t current,const char* reason){
    if(!st.armed)return;
    if(st.cc&&st.cc==current&&!faulted){
        bool same=false;
        __try{same=at<uint32_t>(current,off_id)==st.id;}__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;++faults;}
        if(same)restore_body(current,reason);
    }
    say_summary(reason);
    st=State{};
}
// ---- hooks (inside CSWCCreature::Update, game thread) ----
inline bool guard_for(uintptr_t c){
    if(!guard.active||c!=guard.cc||!same_thread())return false;
    __try{if(at<uint32_t>(c,off_id)!=guard.id){guard=Guard{};return false;}}__except(EXCEPTION_EXECUTE_HANDLER){guard=Guard{};return false;}
    return true;
}
// The hook saw the armed body with frame state older than cfg.stale_ms (KjaFrame stopped): hand it back here.
inline bool (*stale_timer_begin)()=nullptr;
inline void (*stale_timer_end)()=nullptr;
inline void suspend(uintptr_t c){
    const bool measured=stale_timer_begin && stale_timer_end && stale_timer_begin();
    ++suspends;
    disarm(c,"stale");
    if(measured)stale_timer_end();
}
inline bool rolling_override(uintptr_t c){
    __try{
        if(!at<uintptr_t>(c,off_rolling))return false; // no source (appearance changed): native decides
        const int pb=at<int>(c,off_playing),mb=at<int>(c,off_rate);
        if(st.mode==Mode::stop)natives.stop(c);else natives.play(c,int(st.mode));
        count(st.loop_counts,pb,mb,at<int>(c,off_playing),at<int>(c,off_rate));++st.hooked_rolling;return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;++faults;return false;}
}
inline void __fastcall rolling_hook(uintptr_t c,uintptr_t){
    if(body_of(c)){
        if(!fresh())suspend(c); // hands the body back (may arm the guard below), then K2 decides
        else if(st.loop&&rolling_override(c))return;
    }
    if(guard_for(c)){
        bool hold=false;
        __try{hold=guard_holds(at<uint16_t>(c,off_anim),at<float>(c,off_forward));if(hold&&at<uintptr_t>(c,off_rolling)){natives.stop(c);++guard_stops;}}
        __except(EXCEPTION_EXECUTE_HANDLER){hold=false;}
        if(hold)return;
        guard=Guard{};
    }
    natives.update_rolling(c);
}
inline void feed(uintptr_t c){
    __try{natives.set_velocities(c,st.feed_v,0.f);++st.fed;st.released=false;if(st.feed_v>0.f)st.fed_moving=true;}
    __except(EXCEPTION_EXECUTE_HANDLER){faulted=true;++faults;}
}
inline void release(uintptr_t c){
    __try{natives.set_velocities(c,0.f,0.f);st.released=true;}__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;++faults;}
}
inline void observe(uintptr_t c){
    __try{++st.hooked_anim;if(st.mode!=Mode::stop){++st.anim_moving;if(locomotion(at<uint16_t>(c,off_anim)))++st.anim_loco;}}
    __except(EXCEPTION_EXECUTE_HANDLER){}
}
inline void __fastcall anim_hook(uintptr_t c,uintptr_t){
    bool mine=false;
    if(body_of(c)){
        if(!fresh())suspend(c);
        else if(st.feed)mine=true;
        else if(st.fed&&!st.released)release(c);
    }
    if(!mine&&guard_for(c))guard=Guard{}; // K2's own animator re-picks from K2's own velocity: the guard is no longer needed
    if(mine)feed(c);
    natives.update_anim(c);
    if(mine)observe(c);
}
// ---- call-site patching (11-byte signature, rel32 only) ----
inline bool site_ok(const Site& s){
    static const uint8_t mov[6]={0x8b,0x8d,0xb8,0xfe,0xff,0xff};
    const uint8_t* p=reinterpret_cast<const uint8_t*>(s.call);
    if(memcmp(p-6,mov,6)||p[0]!=0xe8)return false;
    int32_t rel=0;memcpy(&rel,p+1,4);return s.call+5+uint32_t(rel)==s.target;
}
// Still ours: the rel32 at a patched site targets our hook (another patch may have rewritten it since install).
inline bool site_intact(const Site& s){
    if(!s.patched)return false;
    __try{
        const uint8_t* p=reinterpret_cast<const uint8_t*>(s.call);if(p[0]!=0xe8)return false;
        int32_t rel=0;memcpy(&rel,p+1,4);return s.call+5+uint32_t(rel)==reinterpret_cast<uintptr_t>(s.hook);
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool write_rel(uintptr_t call,uint32_t rel){
    DWORD old=0;if(!VirtualProtect(reinterpret_cast<void*>(call+1),4,PAGE_EXECUTE_READWRITE,&old))return false;
    memcpy(reinterpret_cast<void*>(call+1),&rel,4);
    DWORD ignored=0;VirtualProtect(reinterpret_cast<void*>(call+1),4,old,&ignored);
    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(call+1),4);return true;
}
inline bool patch(Site& s){
    if(s.patched)return true;if(!s.hook||!site_ok(s))return false;
    memcpy(&s.original_rel,reinterpret_cast<void*>(s.call+1),4);
    if(!write_rel(s.call,uint32_t(reinterpret_cast<uintptr_t>(s.hook)-(s.call+5))))return false;
    s.patched=true;return true;
}
inline void unpatch(Site& s){
    if(!s.patched)return;int32_t rel=0;memcpy(&rel,reinterpret_cast<void*>(s.call+1),4);
    if(s.call+5+uint32_t(rel)==reinterpret_cast<uintptr_t>(s.hook)&&write_rel(s.call,s.original_rel))s.patched=false;
}
inline bool install(DWORD game_thread){
    thread=game_thread;if(!cfg.enabled)return false;
    rolling_site.hook=reinterpret_cast<void*>(&rolling_hook);anim_site.hook=reinterpret_cast<void*>(&anim_hook);
    natives.update_rolling=reinterpret_cast<Update>(rolling_site.target);natives.update_anim=reinterpret_cast<Update>(anim_site.target);
    const bool r=patch(rolling_site);if(r&&cfg.anim_feed)patch(anim_site);
    return r;
}
inline void restore(){unpatch(anim_site);unpatch(rolling_site);}
inline bool live(){return !foreign&&(rolling_site.patched||anim_site.patched);}

// ---- frame state (bridge KjaFrame, game thread) ----
struct Input{
    uintptr_t cc=0;          // client player creature (CClientExoApp 0x0073F450)
    bool live=false;         // Live, JA owns the player (control.active && player_owner == JA)
    bool peer=false;         // fresh JA link (bridge `peer`: RUNNING, age <= KJA_STALE_MS, not dead, valid pose)
    bool paused=false;       // host.paused
    bool menu=false;         // host.gui
    bool scene=false;        // k2_scripted_scene
    bool ja_dead=false;      // j.flags & KJA_JA_DEAD
    bool ja_idle=false;      // j.flags & (KJA_JA_PAUSED | KJA_JA_FOLLOWING)
    bool ja_air=false;       // j.flags & (KJA_JA_IN_AIR | KJA_JA_FORCE_JUMP | KJA_JA_WALL_MOVE | KJA_JA_ACROBATIC)
    bool k2_held=false;      // stun_player_held (ENEMY01/STUN01)
    bool k2_knockdown=false; // ENEMY01 player effect mask & KJA_NPC_E_KNOCKDOWN
    float vx=0.f,vy=0.f;     // JA velocity_k2 (m/s)
    bool droid=false;        // PLAYDROID01 controlled()
    bool pose_mapped=false;  // JA pose map on this body (humans): never fed
    float fallback_run=0.f;  // PLAYDROID01 sample.run (m/s) when DriveMaxSpeed is unreadable
};
inline bool read_body(uintptr_t cc,uint32_t& id,float& drive_max,bool& rolling,float& pitch_offset){
    __try{
        id=at<uint32_t>(cc,off_id);const uintptr_t app=at<uintptr_t>(cc,off_appearance);
        drive_max=app?at<float>(app,off_drive_max):0.f;rolling=at<uintptr_t>(cc,off_rolling)!=0;pitch_offset=at<float>(cc,off_pitch);
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
// K2's own view of the player this frame, from the same natives the animator/idle code consults.
inline bool sample_k2(uintptr_t cc,K2& k){
    __try{
        k=K2{};k.anim=at<uint16_t>(cc,off_anim);k.idle=uint16_t(natives.select_idle(cc)&0xffffu);
        k.pause=natives.anim_pause(cc,k.anim)!=0;k.dialog=natives.anim_dialog(cc,k.anim)!=0;
        const uintptr_t s=natives.player_server(cc);
        if(s){k.dead=call_server_dead(s)!=0;k.debilitated=natives.debilitated(s,0)!=0;}
        if(at<uint16_t>(cc,off_flags)&1){const uintptr_t stats=at<uintptr_t>(cc,off_stats);k.stealth=!stats||!natives.has_feat(stats,k_feat_stealth_run);}
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline void frame(const Input& in,double dt_ms){
    if(!cfg.enabled||faulted||!live()){if(st.armed)disarm(in.cc,faulted?"fault":foreign?"foreign_patch":"off");return;}
    if(!in.live||!in.cc){if(st.armed)disarm(in.cc,in.live?"no_body":"live_off");return;}
    uint32_t id=0;float drive_max=0.f,pitch_offset=0.f;bool rolling=false;
    if(!read_body(in.cc,id,drive_max,rolling,pitch_offset)){if(st.armed)disarm(0,"read_fault");return;}
    if(st.armed&&(st.cc!=in.cc||st.id!=id))disarm(in.cc,"body");
    if(!st.armed){
        // Re-arm re-validates everything: the patched sites are still ours, the body, its appearance and the plan.
        if(!site_intact(rolling_site)||(anim_site.patched&&!site_intact(anim_site))){
            foreign=true;if(log)log("DROIDSND01 refuse: a call site no longer targets DROIDSND01 (rolling=%d anim=%d); native behaviour",
                                    int(site_intact(rolling_site)),int(site_intact(anim_site)));
            return;
        }
        if(guard.active&&guard.cc==in.cc&&guard.id==id)guard=Guard{};
        st.armed=true;st.cc=in.cc;st.id=id;++episodes;
        st.run_at=run_threshold(drive_max,in.fallback_run,cfg);st.pitch_offset=std::isfinite(pitch_offset)?pitch_offset:0.f;
        Info info;if(describe)describe(in.cc,info);st.info=info;st.kind=rolling?Kind::loop:classify(info.footsteptype,info.rolling);
        const Plan first=plan(rolling,in.droid,in.pose_mapped,cfg);
        if(log)log("DROIDSND01 arm id=%08x episode=%u row=%d footsteptype=%d kind=%s rolling=%s loop_override=%d anim_feed=%d droid=%d "
                   "pose_mapped=%d run_at=%.2f pitch_walk=%.2f pitch_run=%.2f",id,episodes,info.row==0xffffffffu?-1:int(info.row),
                   info.footsteptype,kind_name(st.kind),info.rolling[0]?info.rolling:"-",int(first.override_loop),
                   int(first.feed_anim&&anim_site.patched),int(in.droid),int(in.pose_mapped),double(st.run_at),
                   double(pitch(Mode::walk,st.pitch_offset)),double(pitch(Mode::run,st.pitch_offset)));
    }
    const Plan p=plan(rolling,in.droid,in.pose_mapped,cfg);
    const bool was_feed=st.feed;
    st.loop=p.override_loop;st.feed=p.feed_anim&&anim_site.patched;
    if(was_feed&&!st.feed&&st.fed&&!st.released){
        release(in.cc);
        __try{if(restore_needed(st.fed_moving,at<uint16_t>(in.cc,off_anim)))restore_anim(in.cc);st.fed_moving=false;}
        __except(EXCEPTION_EXECUTE_HANDLER){faulted=true;++faults;}
    }
    // K2 state: only bodies DROIDSND01 acts on need it (humans: nothing overridden, nothing sampled).
    GateInput g;g.paused=in.paused;g.menu=in.menu;g.scene=in.scene;g.ja_dead=in.ja_dead;g.peer=in.peer;g.ja_idle=in.ja_idle;
    g.k2_held=in.k2_held;g.k2_knockdown=in.k2_knockdown;
    if(st.loop||st.feed){
        K2 k;if(!sample_k2(in.cc,k)){faulted=true;++faults;disarm(in.cc,"k2_fault");return;} // faulted: no further native calls
        st.k2=k;g.k2_sampled=true;g.k2_dead=k.dead;g.k2_debilitated=k.debilitated;g.k2_dialog_anim=k.dialog;
        g.k2_free_anim=free_anim(k.anim,k.idle,k.pause);
    }
    const Gate before_gate=st.gate,gate=gate_of(g,cfg);st.gate=gate;
    const float speed=gate==Gate::none&&!in.ja_air?planar_speed(in.vx,in.vy):0.f;
    const Mode before=st.mode;
    st.mode=st.gait.update(speed,float(dt_ms),st.run_at,gate!=Gate::none,cfg,st.k2.stealth);
    st.feed_v=feed_velocity(st.mode,speed,st.run_at,cfg);st.speed=speed;st.stamp_ms=clock_ms();
    ++st.frames;if(st.mode!=Mode::stop)++st.moving;if(gate!=Gate::none)++st.gated;
    if(gate!=before_gate&&(st.loop||st.feed)){
        if(log&&st.gate_logs<32){++st.gate_logs;
            log("DROIDSND01 gate %s anim=0x%04x idle=0x%04x pause=%d stealth=%d",gate==Gate::none?"clear":gate_name(gate),unsigned(st.k2.anim),
                unsigned(st.k2.idle),int(st.k2.pause),int(st.k2.stealth));}
        if(gate!=Gate::none){
            // Applied now as well: K2 may skip the creature update (pause), and a scene/handback must not inherit a fed walk.
            __try{
                if(restores_on_gate(gate)&&restore_needed(st.fed_moving,at<uint16_t>(in.cc,off_anim))){
                    const uint16_t a=at<uint16_t>(in.cc,off_anim);const bool back=restore_anim(in.cc);st.fed_moving=false;
                    if(log)log("DROIDSND01 restore id=%08x reason=gate_%s anim=0x%04x -> 0x%04x %s",st.id,gate_name(gate),unsigned(a),
                               unsigned(at<uint16_t>(in.cc,off_anim)),back?"ok":"REFUSED");
                }
                if(st.loop)stop_loop(in.cc);
            }__except(EXCEPTION_EXECUTE_HANDLER){faulted=true;++faults;}
        }
    }
    if(before!=st.mode&&log&&(st.loop||st.feed)&&st.logged<24){++st.logged;
        log("DROIDSND01 %s %s speed=%.2f run_at=%.2f pitch=%.2f reason=%s",st.loop?"servo":"gait",mode_name(st.mode),double(speed),double(st.run_at),
            double(st.loop&&st.mode!=Mode::stop?pitch(st.mode,st.pitch_offset):0.f),st.mode!=Mode::stop?"moving":gate!=Gate::none?gate_name(gate):"speed");}
}
inline void status(){
    if(!log)return;
    log("DROIDSND01 status v002 enabled=%d anim_feed=%d anim_gate=%d rolling_site=%d anim_site=%d foreign=%d faulted=%d faults=%u episodes=%u "
        "armed=%d id=%08x kind=%s mode=%s gate=%s anim=0x%04x speed=%.2f run_at=%.2f feed_v=%.2f servo_starts=%u servo_stops=%u fed=%u "
        "anim_loco=%u/%u restores=%u restore_fail=%u guard=%d guard_stops=%u suspends=%u",
        int(cfg.enabled),int(cfg.anim_feed),int(cfg.anim_gate),int(rolling_site.patched),int(anim_site.patched),int(foreign),int(faulted),faults,
        episodes,int(st.armed),st.id,kind_name(st.kind),mode_name(st.mode),gate_name(st.gate),unsigned(st.k2.anim),double(st.speed),double(st.run_at),
        double(st.feed_v),st.loop_counts.starts,st.loop_counts.stops,st.fed,st.anim_loco,st.anim_moving,restores,restore_fail,int(guard.active),
        guard_stops,suspends);
}
} // namespace kja_droidsnd2_native
