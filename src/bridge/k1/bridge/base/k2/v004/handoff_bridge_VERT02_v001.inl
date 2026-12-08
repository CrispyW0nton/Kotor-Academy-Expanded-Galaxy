#include "story_ownership_K1INTRO01_v001.h"
namespace {
using HandoffReason=kja_handoff::Reason;
#include "story_handoff_K1INTRO01_v001.inl"
#include "scene_bridge_SCENESAFE01_v001.inl"
bool handoff_boundary(HandoffReason why,bool forced){
    if(scene352_passive()) return true;
    // Native consumers must see the seats revoked before their original call.
    if(GetCurrentThreadId()==game_thread){
        switch(why){
        case HandoffReason::load:
            kja_enemy::runtime.release_all_scene_safe(KJA_NPC_R_LOAD);break;
        case HandoffReason::area_exit:
            kja_enemy::runtime.release_all_scene_safe(KJA_NPC_R_AREA);break;
        case HandoffReason::off:
            kja_enemy::runtime.release_all_scene_safe(KJA_NPC_R_LIVE_OFF);break;
        case HandoffReason::save:case HandoffReason::dialogue:
        case HandoffReason::cutscene:case HandoffReason::stunt:
            kja_enemy::runtime.release_all_scene_safe(KJA_NPC_R_SCRIPTED,
                {"handoff_reason,forced",static_cast<unsigned>(why),forced},
                kja_enemy::DroidChurnSite::here(),"native_handoff");break;
        default:break;
        }
    }
    if(!handoff.enabled)return true;
    if(GetCurrentThreadId()!=game_thread)return false;
    const bool story=kja_handoff_hooks::k1intro_story_consumer;
    if(story)scene_safe_sample(kja_script::read(),true);
    if(!handoff.qualified&&handoff.managed&&!story)return false;
    // The Endar opening uses an authored PC stunt and camera. Do not commit a
    // JA position to that PC while the stock dialogue consumer acquires it.
    if(story&&handoff.managed&&
       (why==HandoffReason::dialogue||why==HandoffReason::stunt)&&
       (_strnicmp(output.module_name,"001ebo",sizeof output.module_name)==0||
        _strnicmp(output.module_name,"end_m01aa",sizeof output.module_name)==0)){
        k1intro_native_scene(why,host,output);
        return true;
    }
    kja_ja_block j{};const bool have=shared&&kja::header(*shared)&&kja::read(shared->ja,j);
    kja_vec3 committed=host.feet;
    const bool was=handoff.managed;
    const bool done=handoff.to_k2(why,forced,frame,host.yaw,have?&j:nullptr,committed);
    if(!done&&was&&story){
        k1intro_native_scene(why,host,output);
        return true;
    }
    if(done&&was){
        handoff_visible(committed);
        host.feet=committed;output.player_feet_k2=committed;output.player_owner=KJA_OWNER_K2;
        output.command=KJA_CMD_NONE;output.flags|=KJA_K2_GUI_OPEN;output.qpc=kja::now();
        control.active=false;control.script_hold=true;control.resume_wait=false;control.next_epoch();
        kja_script_state s{KJA_SCRIPT_TAG,KJA_SCRIPT_BLOCKED|KJA_SCRIPT_FOLLOW_VALID,KJA_SCRIPT_RESUME,control.script_epoch};
        kja_put_script(&output,&s);memset(output.keys_down,0,sizeof(output.keys_down));output.mouse_buttons=0;
        release_visuals();release_camera();if(shared)kja::write(shared->k2,output);
    }
    // to_k2 logs the placement decision, including direction and elapsed time.
    if(!done&&forced)log("VERT native-consumer=%s reason=%s",why==HandoffReason::death?"death-preserved-UNSAFE":"blocked",kja_handoff::name(why));
    if(!done&&why==HandoffReason::death){
        // No geometry-safe solution exists in the queried world/anchor. Preserve
        // native death, stop JA pose ownership, and expose the failed acceptance.
        control.off();handoff.managed=false;output.player_owner=KJA_OWNER_K2;
        output.flags|=KJA_K2_GUI_OPEN;release_visuals();release_camera();
        if(shared)kja::write(shared->k2,output);
    }
    if(done&&(why==HandoffReason::load||why==HandoffReason::area_exit)){
        // Runs at native entry before teardown, even same-module/same-ID reload.
        release_visuals();handoff.invalidate();control.synced=false;control.need_sync=true;
    }
    return done;
}
void handoff_off(){
    if(GetCurrentThreadId()==game_thread)scene_safe_release_npcs(KJA_NPC_R_LIVE_OFF);
#ifdef KJA_VERT05_BOUNDARY
    kja_boundary05::bus.emit({kja_boundary05::Boundary::off,kja_boundary05::Phase::pre,handoff.epoch,handoff.tx.request.token},GetCurrentThreadId());
#endif
    if(handoff.enabled&&handoff.managed&&!handoff_boundary(HandoffReason::off,false)){handoff.off_pending=true;return;}
    handoff.cancel_resume();control.off();
#ifdef KJA_VERT05_BOUNDARY
    kja_boundary05::bus.emit({kja_boundary05::Boundary::off,kja_boundary05::Phase::commit,handoff.epoch,handoff.tx.request.token},GetCurrentThreadId());
#endif
}
// Publish native follow during resume, peer grace or cooldown. The legacy
// authority must not start a teleport/claim JA while the safe runtime is waiting.
void handoff_native_wait(const kja::HostState& h,kja_k2_block& k){
    control.active=false;control.synced=false;control.need_sync=true;
    memset(k.keys_down,0,sizeof(k.keys_down));k.mouse_buttons=0;
    k.combat_mode=control.combat_mode;k.command=KJA_CMD_NONE;k.player_owner=KJA_OWNER_K2;k.player_feet_k2=h.feet;k.player_yaw_k2=h.yaw;
    k.flags=KJA_K2_RUNNING|KJA_K2_PASSTHROUGH|KJA_K2_GUI_OPEN|(h.foreground?KJA_K2_FOREGROUND:0);
    kja_script_state s{KJA_SCRIPT_TAG,KJA_SCRIPT_FOLLOW_VALID|KJA_SCRIPT_BLOCKED|KJA_SCRIPT_RESUMING,KJA_SCRIPT_RESUME,control.script_epoch};
    kja_put_script(&k,&s);handoff.publish(frame,h.yaw);
}
// The KOTOR I new-game opening (module 001ebo) keeps JKA live mode off until
// Trask's first line (end_trask01's first node sets End_TraskTalk to 1). A laptop new game with JKA mode on showed the player standing
// before the bunk wake-up and Trask never starting his scripted talk (he had to be clicked); the opening only works with the classic
// player. Read through the stock GetGlobalNumber on the idle VM, at most 4 times a second and only in 001ebo; a busy VM keeps the
// last answer. Once the talk has started, JKA mode switches on as usual (dialogue / scene gates still apply).
bool trask52_held=false; // last answer; the render path (LIVEKEEP note) reads only this flag, never the VM
inline bool trask52_hold(){
#ifdef KJA_LEVELPICK_K1
    static uint64_t next=0;static bool seen=false;bool& held=trask52_held;
    if(_stricmp(module_rt.module,"001ebo")){if(held)log("TRASK52 opening hold=0 reason=left_module");held=false;seen=false;return false;}
    const uint64_t t=GetTickCount64();
    if(seen&&t<next)return held;
    next=t+250;
    kja_testkit_native::Vm v{};int n=-1;
    if(kja_testkit_native::open(v)!=kja_testkit_native::Open::ok||!kja_sabergui_native::globals_handlers(v)
        ||!kja_sabergui_native::vm_get_number(v,"End_TraskTalk",n))return held;
    const bool now_held=n==0;
    if(!seen||now_held!=held)log("TRASK52 opening hold=%d End_TraskTalk=%d",int(now_held),n);
    held=now_held;seen=true;return held;
#else
    return false;
#endif
}
// Early-engage / party-switch stale grace (patch_playfix57b_v002 docstring).
struct Playfix57B{bool loaded=false,managed=false;uint32_t stale_ms=750,window_ms=3000,player=0;uint64_t engaged=0,switched=0,grace_bad=0;unsigned graces=0;};
Playfix57B pf57b;
bool pf57b_valid_id(uint32_t id){return id!=0&&id<0x7f000000u;}
void pf57b_config(){
    pf57b.loaded=true;wchar_t ini[MAX_PATH];path(ini,L"kja_bridge.ini");
    pf57b.stale_ms=uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja",L"playfix57_stale_ms",750,ini)),0,3000));
    pf57b.window_ms=uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja",L"playfix57_stale_window_ms",3000,ini)),0,10000));
    log("PLAYFIX57B config v002 stale_ms=%u window_ms=%u handoff_stale_ms=%u (stale grace after JKA engage or a party switch; 0 = off)",
        pf57b.stale_ms,pf57b.window_ms,handoff.health.stale_ms);
}
void pf57b_track(uint64_t ticks){
    if(!pf57b.loaded)pf57b_config();
    const uint32_t id=polled_equipment.player_id;
    if(handoff.managed!=pf57b.managed){
        pf57b.managed=handoff.managed;
        if(handoff.managed){pf57b.engaged=ticks;pf57b.switched=0;pf57b.grace_bad=0;pf57b.player=id;}
    }else if(handoff.managed&&pf57b_valid_id(id)&&id!=pf57b.player){
        if(pf57b_valid_id(pf57b.player))pf57b.switched=ticks;
        pf57b.player=id;
    }
}
bool pf57b_stale_grace(uint64_t ticks){
    if(!pf57b.stale_ms||pf57b.stale_ms<=handoff.health.stale_ms||!handoff.managed||!pf57b.managed)return false;
    const uint64_t since=ticks>=pf57b.engaged?ticks-pf57b.engaged:~0ull;
    const uint64_t party=pf57b.switched&&ticks>=pf57b.switched?ticks-pf57b.switched:~0ull;
    const uint64_t age=handoff.health.bad_ms(ticks);
    if((since>=pf57b.window_ms&&party>=pf57b.window_ms)||age>=pf57b.stale_ms)return false;
    if(pf57b.grace_bad!=handoff.health.bad_since){
        pf57b.grace_bad=handoff.health.bad_since;++pf57b.graces;
        log("PLAYFIX57 stale_grace age=%llu engaged_ms=%llu party_ms=%lld key=%s player=%08x stale_ms=%u window_ms=%u #%u",
            (unsigned long long)age,(unsigned long long)since,party==~0ull?-1ll:(long long)party,
            since<pf57b.window_ms?"engage":"party",pf57b.player,pf57b.stale_ms,pf57b.window_ms,pf57b.graces);
    }
    return true;
}
// Managed-mode twin of the INT04 grace (authority_INT04): no stale hand-back while
// the JA heartbeat is younger than sg61_ms and K2's own frame was slow within sg61_window_ms.
uint64_t sg61_mgd_bad=0;uint32_t sg61_mgd=0;
bool sg61_managed_grace(){
    if(!control.sg61_on||!handoff.managed||!control.sg61_slow_at)return false;
    const auto& s=handoff.health.sample;
    if(!s.header||!s.have||!s.run||!s.pose||s.dead||!std::isfinite(double(s.age))||double(s.age)>=double(control.sg61_ms))return false;
    const uint64_t q=kja::now();
    if(q<control.sg61_slow_at||kja::age_ms(control.sg61_slow_at,q,kja::frequency())>=double(control.sg61_window_ms))return false;
    if(sg61_mgd_bad!=handoff.health.bad_since){sg61_mgd_bad=handoff.health.bad_since;++sg61_mgd;
        if(sg61_mgd<=200||sg61_mgd%50==0)log("STALEGRACE61 v001 managed grace #%u age=%.1fms slow_frame_ms=%.1f grace_ms=%u",
            sg61_mgd,double(s.age),control.sg61_slow_frame_ms,control.sg61_ms);}
    return true;
}
void handoff_step(kja::HostState& h,bool header,const kja_ja_block* j,uint64_t now,uint64_t freq,kja_k2_block& k,kja::Pose& p){
    if(!pf57b.loaded){pf57b_config();control.pf57_stale_ms=pf57b.stale_ms;control.pf57_window_ms=pf57b.window_ms;
        log("PLAYFIX57B v003 config int04 stale_ms=%u window_ms=%u (plain-mode peer grace after JKA engage or a K2 player id change; 0 = off)",
            control.pf57_stale_ms,control.pf57_window_ms);}
    control.pf57_party=polled_equipment.player_id;
    {static uint32_t pf57_logged=0,pf57_held_logged=0;
     if(control.pf57_graces!=pf57_logged){pf57_logged=control.pf57_graces;
        log("PLAYFIX57 stale_grace int04 age=%.1f engaged_ms=%.0f party_ms=%.0f key=%s player=%08x stale_ms=%u window_ms=%u #%u",
            control.pf57_age,control.pf57_since,control.pf57_party_ms,
            control.pf57_since>=0&&control.pf57_since<double(control.pf57_window_ms)?"engage":"party",
            control.pf57_player,control.pf57_stale_ms,control.pf57_window_ms,control.pf57_graces);}
     if(control.pf57_held!=pf57_held_logged){pf57_held_logged=control.pf57_held;
        log("PLAYFIX57 stale_grace held #%u (heartbeat back inside the grace: no drop)",control.pf57_held);}}
    if(control.requested&&((!scene_safe_guard.decision.allows()&&!handoff.managed)||trask52_hold())){
        handoff_native_wait(h,k);return;
    }
    if(!handoff.enabled){control.step(h,header,j,now,freq,k,p);return;}
    if(!handoff.qualified){handoff.resume_gate("unqualified");control.off();control.step(h,header,j,now,freq,k,p);return;}
    kja_ja_block current{};
    if(!j&&shared&&header&&kja::read(shared->ja,current))j=&current;
    HandoffReason reason=HandoffReason::none;bool forced=false;
    const uint64_t ticks=handoff.clock_ms();
    handoff.health.observe(kja_handoff::inspect_peer(header,j,now,freq),ticks);
    const bool peer=handoff.health.sample.good();
    pf57b_track(ticks);
    const bool dead=header&&j&&handoff.health.sample.dead;
    if(peer&&!handoff.health.retake_hold(ticks))handoff.suppressed_logged=false;
    if(!h.player_valid){
        handoff.resume_gate("no-player");
        control.active=false;
        if(handoff.managed){
            handoff.read_hold=true;handoff.tx.request.reason=HandoffReason::fault;handoff.tx.request.mode=kja_handoff::Mode::refused;
            k.player_owner=KJA_OWNER_JA;k.flags=KJA_K2_RUNNING|KJA_K2_GUI_OPEN;
            handoff.decision(handoff.last_feet);handoff.publish(frame,0);return;
        }
        control.step(h,header,j,now,freq,k,p);return;
    }
    if(handoff.read_hold){handoff.read_hold=false;if(!handoff.tx.pending)handoff.tx.request.mode=kja_handoff::Mode::idle;}
    // Native intent/death has priority even when this same sample is bad.
    if(dead){reason=HandoffReason::death;forced=true;}
    else if(h.classic_round)reason=HandoffReason::classic_round;
    else if(control.combat_mode!=handoff.last_mode&&control.combat_mode==KJA_COMBAT_CLASSIC)reason=HandoffReason::classic_switch;
    else if(h.scripted_reason){
        reason=h.scripted_reason==KJA_SCRIPT_STUNT?HandoffReason::stunt:
            h.scripted_reason==KJA_SCRIPT_CUTSCENE?HandoffReason::cutscene:
            h.scripted_reason==KJA_SCRIPT_PAUSE?HandoffReason::pause:
            h.scripted_reason==KJA_SCRIPT_GUI?HandoffReason::menu:HandoffReason::dialogue;
        forced=reason!=HandoffReason::pause&&reason!=HandoffReason::menu;
    }else if(h.dialogue||h.cutscene){reason=h.cutscene?HandoffReason::cutscene:HandoffReason::dialogue;forced=true;}
    else if(h.gui)reason=HandoffReason::menu;
    else if(h.paused||!h.foreground)reason=HandoffReason::pause;
    if((handoff.off_pending||!control.requested)&&!dead){reason=HandoffReason::off;forced=false;}
    if(reason==HandoffReason::none&&!peer&&handoff.health.expired(ticks)&&!pf57b_stale_grace(ticks)&&!sg61_managed_grace()){reason=HandoffReason::stale;forced=true;}
    if(handoff.tx.pending&&reason==HandoffReason::none)reason=handoff.tx.request.reason;
    if(handoff.managed&&h.native_qualified&&reason==HandoffReason::none&&!peer){
        // Keep ownership/input alive; never send a bad pose through Authority's
        // independent freshness gates or its legacy 100 ms cache.
        handoff.suppression("managed",ticks);
        control.active=control.motion.active=true;control.synced=true;control.need_sync=false;
        k.combat_mode=control.combat_mode;k.command=KJA_CMD_NONE;k.player_owner=KJA_OWNER_JA;
        k.player_feet_k2=h.feet;k.player_yaw_k2=h.yaw;
        k.flags=KJA_K2_RUNNING|KJA_K2_PASSTHROUGH|KJA_K2_FOREGROUND|(h.in_combat?KJA_K2_IN_COMBAT:0);
        kja_script_state state{KJA_SCRIPT_TAG,KJA_SCRIPT_FOLLOW_VALID,KJA_SCRIPT_NONE,control.script_epoch};
        kja_put_script(&k,&state);handoff.publish(frame,h.yaw);return;
    }
    if(handoff.managed&&reason!=HandoffReason::none){
        kja_vec3 point=h.feet;
        if(!handoff.to_k2(reason,forced,frame,h.yaw,peer?j:nullptr,point)){
            if(kja_intro::scene(h.scripted_reason)&&reason!=HandoffReason::death){
                k1intro_native_scene(reason,h,k);
                return;
            }
            // The transaction, not a menu/focus freeze, owns the JA physics tick.
            auto moving=h;moving.gui=moving.paused=moving.dialogue=moving.cutscene=moving.classic_round=false;
            moving.scripted_reason=0;moving.foreground=true;
            control.script_hold=control.resume_wait=false;control.synced=true;control.need_sync=false;
            control.motion.requested=true;control.motion.waiting=false;
            control.step(moving,header,j,now,freq,k,p);
            k.player_owner=KJA_OWNER_JA;k.flags|=KJA_K2_PASSTHROUGH|KJA_K2_FOREGROUND;k.flags&=~KJA_K2_GUI_OPEN;
            memset(k.keys_down,0,sizeof(k.keys_down));k.mouse_buttons=0;
            return;
        }
        handoff_visible(point);h.feet=point;handoff.last_mode=control.combat_mode;
        if(handoff.off_pending){handoff.off_pending=false;control.off();
#ifdef KJA_VERT05_BOUNDARY
            kja_boundary05::bus.emit({kja_boundary05::Boundary::off,kja_boundary05::Phase::commit,handoff.epoch,handoff.tx.request.token},GetCurrentThreadId());
#endif
        }
        // A mode switch alone takes one native-follow frame before Classic JA
        // locomotion resumes. Active rounds retain K2 through CM01's policy.
        if(reason==HandoffReason::classic_switch){h.scripted_reason=KJA_SCRIPT_PAUSE;h.gui=true;}
        release_visuals();
    }
    const bool native_allows=control.requested&&!h.gui&&!h.paused&&!h.scripted_reason&&!h.dialogue&&!h.cutscene
        &&!h.classic_round&&h.foreground&&h.native_qualified&&!dead;
    if(!handoff.managed&&native_allows){
        if(handoff.health.retake_hold(ticks)){
            handoff.suppression("retake",ticks);handoff_native_wait(h,k);return;
        }
        if(!peer){
            // A blip cannot cancel the token/deadline of an in-progress follow.
            // Nor may an old ack/watchdog retake from an unhealthy main peer.
            if(handoff.health.expired(ticks))handoff.resume_gate("peer-unavailable");
            else handoff.suppression("resume",ticks);
            handoff_native_wait(h,k);return;
        }
        if(!handoff.to_ja(frame,h.feet,h.yaw,shared?1.f/shared->units_per_metre:0.f)){
            handoff_native_wait(h,k);return;
        }
        // Ownership is handed live immediately. Rendering rejects old paused/
        // following packets; this guard does not gate JA input or physics.
        handoff.release_frame=j->frame;handoff.release_filter=true;
        control.script_hold=control.resume_wait=control.classic_hold=control.classic_releasing=false;
        control.synced=true;control.need_sync=false;control.motion.requested=true;control.motion.waiting=false;control.motion.was_air=false;
        k.command=KJA_CMD_NONE;
    }
    if(!handoff.managed&&!native_allows){
        handoff.resume_gate(!control.requested?"off":!h.native_qualified?"native-unqualified":
            (h.scripted_reason||h.dialogue||h.cutscene)?"native-script":h.gui?"native-menu":h.paused?"native-pause":
            !h.foreground?"background":h.classic_round?"native-round":"peer-dead");
    }
    // Safe-mode native ownership also applies to focus-only pause and callers
    // that supply gui without a DL13 reason; stale synced cannot claim JA here.
    if(!handoff.managed)control.synced=false;
    control.step(h,header,j,now,freq,k,p);handoff.publish(frame,h.yaw);
}
}
