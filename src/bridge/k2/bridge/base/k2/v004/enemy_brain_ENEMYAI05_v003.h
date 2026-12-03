#pragma once
// ENEMYAI05 v003 (Claude 2026-10-08, behaviour-lens repair): successor of enemy_brain_ENEMYAI05_v002.h (enemy_runtime_ENEMY01_v002.h
// includes this file instead). Only the K2 body clip channel changed: every clip request resolves a measured chain
// (protocol/kja_clips_ENEMYAI05_v003.h: INI want -> measured substitutes -> INI fallback -> substitutes), the first name the
// body's model (supermodel chain included) has wins, and the answer is cached per slot, model and role pair, so a missing clip
// costs its lookups once per grant and the chosen clip is never re-started every frame (v002 re-played its fallback each
// frame whenever the wanted clip was missing). The aim clip of ENEMYAI05 ranged grants uses the same chain (aim -> cready ->
// g8r1 -> g5r1 -> creadyrtw -> hold). Status lines gain `clip_miss=<n>` (requests no candidate could serve: the pose is kept).
// v002 header follows.
// ENEMYAI05 v002 (Claude 2026-10-08), K2 bridge side. Included by enemy_runtime_ENEMY01_v002.h; game thread only (the runtime
// checks the thread before every call). Owns: the behaviour INI ([kja] enemy_behaviour), label-first selection for
// non-humanoids (kja_eai05_cfg::decide), the brain grant pack + extension word, the per-frame kit/shield/poison refresh, the
// brain contact request with the stale-event guard (player AND party targets), the K2 body clip channel (brains: tells,
// strikes, cues; ENEMYAI05 ranged grants: the aim-settle clip), the brain regrant backoff and the perf counters.
// Native reads (all under SEH, nothing cached across frames except the 2 s decision cache):
//   inventory GetSlot 0x006D0620 (item+0xC base row, item+0x14 object id): belt 0x400, arms 0x80/0x100, creature weapons
//     0x4000/0x8000/0x10000 (equipment_v001.h reads only 0x10/0x20/0x40000/0x80000) (C, same calls as kja_equip::weapon)
//   appearance.2da cell 0x0071B1D0 on rules(0xA1B4D0)+0x130 -> +0x10, row creature+0x1184 (C, DROID01 label / PLAYDROID01)
//   GetWalkRate 0x00575DF0 / GetRunRate 0x00576100 (x0.001 m/s, movement factor included) (C, PLAYDROID01)
//   HasEffectType 0x0058BBE0: type 107 = ForceShield (OnApplyForceShield 0x00594810, K2-P3-R028 high), type 35 = poison
//     (OnApplyPoison 0x0059fd20, K2-P3-R029 medium) (C/I)
// Q1 (code read, engine analysis): CSWSCombatRound::GetWeaponAttackType 0x00591fd0 returns 3 only for empty hands + an item
// in slot 0x4000; GetCurrentAttackWeapon 0x00591e10 then yields that item and CSWSCreatureStats::GetDamageRoll 0x006adec0
// rolls it; with natural weapons only in 0x8000/0x10000 the same functions roll RollUnarmedDamage 0x006a9100. The brain roll
// constructs a fresh round at attack index 0, so it rolls exactly what K2's native first attack would roll. The grant line
// logs roll=creature_weapon|unarmed|hand so the live check can compare the dice.
#include "../../protocol/kja_enemy_behaviour_ENEMYAI05_v002.h"
#include "enemy_native_ENEMY01_v002.h"
#include "droid_native_DROID01_v001.h"
#include "playdroid_native_DROIDWHEEL01_v001.h" // v004 (v015 stage): DROIDWHEEL01 supersedes playdroid_native_PLAYDROID01_v001.h in the bridge (never include both)
#include "../../protocol/kja_follow_FOLLOW02_v001.h"
#include "../../protocol/kja_clips_ENEMYAI05_v003.h"
#include "capability_DROIDMELEE01_v002.h" /* CREATURE13M DM13M: exact Creature_Borhek+KJA_S2_OWNED+c_borhek exemption */ // DROIDMELEE01 v001: [kja] capability (melee_live, grant bits, G3 native gate, G2 clamp)
#include <cstdio>
#include "brain_motion_native_BRAINMOTION01_v001.h"
#include "enemy_defaults_native_ENEMYAI06_v003.h"
#include "enemy_native_round_ENEMYAI09_v001.h"

namespace kja_eai05_k2 {
namespace nat=kja_enemy_native;
using kja_cb_native::field;
// v003: does the body's model (supermodel chain included) have clip `name`? The same native lookup kja_droid_native::play
// uses (0x004DCF50), which can return "default" on a miss: only an exact name match counts. SEH: false on any fault.
inline bool has_clip(uintptr_t gob,const char* name){
    using kja_droid_native::at;
    __try{
        if(!gob||!name||!*name)return false;const uintptr_t model=at<uintptr_t>(gob,0x84);if(!model)return false;
        const uintptr_t clip=reinterpret_cast<uintptr_t(__cdecl*)(uintptr_t,const char*)>(KJA_DROID01_ADDRESS(0x4dcf50))(model,name);
        return clip&&!_stricmp(reinterpret_cast<const char*>(clip+8),name);
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool model_name(uintptr_t gob,char (&out)[33]){
    using kja_droid_native::at;out[0]=0;
    __try{const uintptr_t model=gob?at<uintptr_t>(gob,0x84):0;if(!model)return false;memcpy(out,reinterpret_cast<const void*>(model+8),32);out[32]=0;return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){out[0]=0;return false;}
}
// Resolve (and cache) the clip for a role pair on this body; nullptr = no candidate (keep the pose).
// DROIDMELEE01 v001 G5: with a capability verdict for a non-humanoid body, the strike roles accept only the model's legal strike
// clips (never b*a*, castout*, ctaunt, taunt or a placeholder); no legal clip = no strike clip (the pose is kept).
inline const char* resolve_clip(kja_clips3::Cache& cache,uintptr_t gob,const kja_eai05::Clips& clips,int want,int fallback,uint32_t& misses,
                                const kja_dm01::Verdict* legal=nullptr){
    char model[33];if(!model_name(gob,model))return nullptr;
    if(strcmp(model,cache.model)){cache.clear();memcpy(cache.model,model,sizeof(model));}
    const kja_clips3::Chain c=kja_clips3::chain_for_roles(clips,want,fallback);
    signed char& k=cache.idx[want][fallback<0?want:fallback];
    const bool strike=legal&&legal->gate&&legal->nonhumanoid&&(want==kja_clips3::R_STRIKE_A||want==kja_clips3::R_STRIKE_B);
    if(k==-2)k=static_cast<signed char>(kja_clips3::resolve(c,[gob,strike,legal](const char* n){
        return (!strike||kja_dm01::legal_strike(legal->cap,n))&&has_clip(gob,n);}));
    if(k<0){++misses;return nullptr;}
    return k<c.n?c.name[k]:nullptr;
}
struct SlotBrain {
    bool active=false;uint32_t id=0,epoch=0;kja_eai05_cfg::Pick pick{};kja_eai05::Params params{};
    unsigned shield=kja_eai05::SH_UNKNOWN,kit=kja_eai05::K1;uint64_t shield_at=0;bool poisoned=false;
    uint32_t seq_full=0,strike_clip_seq=0;bool cue_seen=false;char clip[33]{};uint64_t clip_until=0;bool clip_failed=false;
    uint32_t requests=0,rolled=0,stale=0,refused=0,clips=0,cues=0;uint64_t status_at=0;
    kja_clips3::Cache clip_cache{};uint32_t clip_miss=0;   // v003
    kja_dm01::Verdict cap{};                              // DROIDMELEE01 v001: capability verdict at grant (G5 strike filter)
};
struct RangedSlot { bool active=false;uint32_t id=0;unsigned ranged=kja_eai05::RB_NONE;uint32_t aim_clips=0;kja_clips3::Cache clip_cache{};uint32_t clip_miss=0; };
struct Rt {
    kja_bmotion_k2::Owner motion;
    bool(*cue_sound)(const char*,kja_vec3)=nullptr; // existing VFX01 spatial sound, installed by bridge owner
    bool motion_selected(int i)const{const auto& s=slot[i];return motion.enabled&&s.active&&s.cap.gate&&s.cap.nonhumanoid&&s.cap.cap&&
        (!_stricmp(s.cap.cap->model,"c_cannok")||(kja_eai06::cfg.enabled&&kja_eai06::cfg.enemyai07.enabled&&
          kja_e07::native_beast(s.cap.cap->model))||(kja_eai06::cfg.enabled&&kja_eai06::cfg.enemyai08.enabled&&
          kja_e08::native_model(s.cap.cap->model))||(kja_e09_k2::cfg.enabled&&kja_e09_k2::cfg.flyers&&!_stricmp(s.cap.cap->model,"c_verkaal")));} // ENEMYAI08: measured own strikes; flyer rows remain with ENEMYAI3B
    void motion_publish(const kja_npc_grant* g){bool selected[KJA_NPC_SLOTS]{};for(int i=0;i<int(KJA_NPC_SLOTS);++i)selected[i]=motion_selected(i);motion.publish(g,selected);}

    bool enabled=false;kja_eai05_cfg::Config cfg{};int brain_profile=-1;kja_eai05::Guard guard{};SlotBrain slot[KJA_NPC_SLOTS];
    RangedSlot ranged_slot[KJA_NPC_SLOTS];
    uint32_t ngrants=0,fallbacks=0,keep_k2=0,ranged=0,decisions=0,cache_hits=0,deferred=0,scans=0,backoffs=0;
    void(*log)(const char*,...)=nullptr;
    kja_eai05::Perf perf{};uint64_t perf_at=0;uint32_t frame_uncached=0;uint64_t frame_mark=0;
    struct Memo{uint32_t id=0;int kind=-1;};Memo memo[32]{};int memo_next=0;
    bool noted(uint32_t id,int kind){for(auto& m:memo)if(m.id==id){if(m.kind==kind)return true;m.kind=kind;return false;}
        memo[memo_next]={id,kind};memo_next=(memo_next+1)%32;return false;}
    // Decision cache: the inputs (LABEL, right hand, belt/arm items) change only with a loadout or appearance change.
    // v002: 128 entries, replacement of the oldest entry (v001: 32 round-robin entries thrashed past 32 candidates).
    static constexpr int CacheN=128;
    struct Cache{uint32_t id=0,right=0,left=0,area=0;uint64_t until=0;kja_eai05_cfg::Decision d{};};Cache cache[CacheN]{}; // v004: + left item
    void clear_memo(){for(auto& m:memo)m=Memo{};for(auto& c:cache)c=Cache{};}

    // [kja] enemy_behaviour=<path> (relative = beside kja_bridge.ini). Appends the internal brain profile to the ENEMY01
    // table (weapons=0: select_profile can never pick it; body_mode transform, native items, droid clips).
    void configure(const wchar_t* ini,const wchar_t* dir,kja_enemy_cfg::Config& ai,void(*logger)(const char*,...)){
        motion.configure(GetPrivateProfileIntW(L"kja",L"brain_native_clock",0,ini)!=0);
        log=logger;enabled=false;brain_profile=-1;cfg=kja_eai05_cfg::Config{};guard=kja_eai05::Guard{};
        for(auto& s:slot)s=SlotBrain{};for(auto& r:ranged_slot)r=RangedSlot{};clear_memo();perf.clear();
        // v002: default 0 = v013 behaviour (ENEMY03 humanoid melee contacts stay dropped at the BLASTER01 metadata gate)
        // until the director decides D8; it applies with or without enemy_behaviour.
        kja_eai05::enemy03_contact_rolls()=GetPrivateProfileIntW(L"kja",L"enemy03_contact_rolls",0,ini)!=0;
        wchar_t name[MAX_PATH]{},path[MAX_PATH]{};GetPrivateProfileStringW(L"kja",L"enemy_behaviour",L"",name,MAX_PATH,ini);
        const char* state="off";
        if(name[0]){
            const bool absolute=(name[0]&&name[1]==L':')||(name[0]==L'\\'&&name[1]==L'\\');
            if(absolute)wcsncpy_s(path,name,_TRUNCATE);else swprintf_s(path,L"%s\\%s",dir?dir:L".",name);
            FILE* f=nullptr;
            if(_wfopen_s(&f,path,L"rb")||!f)state="missing";
            else{static char text[49152];const size_t n=fread(text,1,sizeof(text)-1,f);fclose(f);text[n]=0;
                const bool ok=kja_eai05_cfg::parse(text,cfg);state=ok?"ok":"bad";
                if(ok&&cfg.enabled){ // v004: the reserved internal slot (never one of the 16 parsed slots: echani_duel keeps its slot)
                    brain_profile=kja_eai05_cfg::install_brain_profile(ai,cfg.clips);enabled=true;}
            }
        }
        if(log)log("ENEMYAI05 config enemy03_contact_rolls=%d",int(kja_eai05::enemy03_contact_rolls()));
        if(log)log("ENEMYAI05 config state=%s version=v004 enabled=%d creatures=%d rules=%d sets=%d brain_profile=%d npc_type=%s shield=%s fx=%u poison=%s fx=%u stagger_ms=%u tell_scale=%.2f regrant_ms=%u ranged_fallback=%s decide_budget=%u unknown=%u bad=%u file=%ls%s%s",
            state,int(enabled),int(cfg.creatures),cfg.nrules,cfg.nsets,brain_profile,cfg.npc_type,cfg.shield_read?"effect":"none",
            cfg.nshield_fx?unsigned(cfg.shield_effects[0]):0u,cfg.poison_read?"effect":"none",cfg.npoison_fx?unsigned(cfg.poison_effects[0]):0u,
            cfg.contact_stagger_ms,double(cfg.tell_scale),cfg.regrant_backoff_ms,cfg.ranged_fallback,cfg.decide_budget,cfg.unknown_keys,cfg.bad_values,
            path[0]?path:L"none",cfg.diag[0]?" diag: ":"",cfg.diag);
    }
    bool is_brain(int profile)const{return enabled&&brain_profile>=0&&profile==brain_profile;}
    // ---- native reads --------------------------------------------------------------------------------------------------
    static uint32_t slot_base(uintptr_t inv,uint32_t s){
        using GetSlot=uintptr_t(__thiscall*)(void*,uint32_t);
        const uintptr_t item=reinterpret_cast<GetSlot>(0x006d0620)(reinterpret_cast<void*>(inv),s);
        return item?*reinterpret_cast<uint32_t*>(item+0xc):kja_eai05_cfg::BaseNone;
    }
    static bool items(uintptr_t c,kja_eai05_cfg::Facts& f){
        __try{const uintptr_t inv=c?field<uintptr_t>(c,0x1150):0;if(!inv)return false;
            f.belt=slot_base(inv,0x400);f.arm[0]=slot_base(inv,0x80);f.arm[1]=slot_base(inv,0x100);
            f.claw1=slot_base(inv,0x4000)!=kja_eai05_cfg::BaseNone;
            f.natural=f.claw1||slot_base(inv,0x8000)!=kja_eai05_cfg::BaseNone||slot_base(inv,0x10000)!=kja_eai05_cfg::BaseNone;return true;}
        __except(EXCEPTION_EXECUTE_HANDLER){nat::fail("ENEMYAI05 items");return false;}
    }
    static float cellf(uintptr_t c,const char* column){
        char v[32]{};
        __try{const uintptr_t rules=*reinterpret_cast<uintptr_t*>(0xa1b4d0),arrays=rules?field<uintptr_t>(rules,0x130):0;
            const uintptr_t table=arrays?field<uintptr_t>(arrays,0x10):0;if(!c||!table)return 0.f;
            if(!kja_playdroid_native::cell(table,field<uint16_t>(c,0x1184),column,v,sizeof v))return 0.f;}
        __except(EXCEPTION_EXECUTE_HANDLER){return 0.f;}
        const float x=float(atof(v));return std::isfinite(x)&&x>0.f&&x<50.f?x:0.f;
    }
    static kja_eai05_cfg::Body body(uintptr_t c){
        kja_eai05_cfg::Body b;
        b.prefatck_m=cellf(c,"prefatckdist");b.walk_mps=cellf(c,"walkdist");b.run_mps=cellf(c,"rundist");
        __try{if(c){const float w=reinterpret_cast<float(__thiscall*)(uintptr_t)>(0x575df0)(c)*.001f,
                r=reinterpret_cast<float(__thiscall*)(uintptr_t)>(0x576100)(c)*.001f;
            if(std::isfinite(w)&&w>.05f&&w<20.f)b.walk_mps=w;if(std::isfinite(r)&&r>.05f&&r<30.f)b.run_mps=r;}}
        __except(EXCEPTION_EXECUTE_HANDLER){}
        return b;
    }
    unsigned shield_state(uintptr_t c)const{
        if(!cfg.shield_read||!cfg.nshield_fx||!c)return kja_eai05::SH_UNKNOWN;
        for(int k=0;k<cfg.nshield_fx;++k)if(nat::has_effect_type(c,cfg.shield_effects[k]))return kja_eai05::SH_UP;
        return kja_eai05::SH_DOWN;
    }
    bool poisoned(uint32_t who)const{
        if(!cfg.poison_read||!cfg.npoison_fx||who==KJA_ITEM_NONE)return false;const uintptr_t c=nat::creature(who);if(!c)return false;
        for(int k=0;k<cfg.npoison_fx;++k)if(nat::has_effect_type(c,cfg.poison_effects[k]))return true;
        return false;
    }
    static unsigned kit(uint32_t player,uint32_t level){
        kja_loadout pl{};const bool have=player!=KJA_ITEM_NONE&&nat::loadout(player,pl);
        auto blade=[](uint32_t w){return w==KJA_W_SABER||w==KJA_W_SHORT||w==KJA_W_STAFF;};
        return kja_eai05::kit_tier(kja_playdroid_native::controlled(),have&&(blade(pl.right.weapon_class)||blade(pl.left.weapon_class)),level);
    }
    static float us(uint64_t a,uint64_t b){const uint64_t f=kja_cb::frequency();return f?float(double(b-a)*1e6/double(f)):0.f;}
    // ---- candidate decision (consider) ----------------------------------------------------------------------------------
    // deferred (out): the per-frame budget of uncached decisions is spent; the caller skips the candidate this frame.
    kja_eai05_cfg::Decision decide(uint32_t id,const char* label,const char* tag,const kja_loadout& load,const kja_cb_k2& cb,
                                   const kja_enemy_cfg::Config& ai,int legacy,float x,float y,float z,uint64_t now_ms=0,bool fresh=false,bool* defer_out=nullptr){
        kja_eai05_cfg::Decision d;d.profile=legacy;if(defer_out)*defer_out=false;if(!enabled)return d;
        if(now_ms&&now_ms!=frame_mark){frame_mark=now_ms;frame_uncached=0;}
        if(!fresh&&now_ms)for(auto& m:cache)if(m.id==id&&m.right==load.right.object_id&&m.left==load.left.object_id&&m.area==cb.area_id&&now_ms<m.until){
            ++cache_hits;d=m.d;if(d.kind==kja_eai05_cfg::D_UNCHANGED||(d.kind==kja_eai05_cfg::D_RANGED&&d.reason&&!strcmp(d.reason,"ranged_profile")))d.profile=legacy;
            if(d.kind==kja_eai05_cfg::D_BRAIN)d.profile=brain_profile;return d;}
        if(!fresh&&now_ms&&defer_out&&frame_uncached>=cfg.decide_budget){*defer_out=true;++deferred;return d;}
        ++frame_uncached;
        const uint64_t t0=kja_cb::now();
        kja_eai05_cfg::Facts f;strncpy_s(f.label,label?label:"",_TRUNCATE);strncpy_s(f.tag,tag?tag:"",_TRUNCATE);
        kja_eai05_cfg::set_hands(f,load.right.weapon_class,load.left.weapon_class); // v004: a ranged LEFT-only weapon arms the droid
        const uintptr_t c=nat::creature(id);items(c,f);
        kja_eai06::prepare(unsigned(kja_dm01_k2::appearance_row(c)),f);
        f.melee_live=kja_dm01_k2::rt.melee_live(c,f.label,load); // DROIDMELEE01 G0 (-1 = gate off: v004 decision)
        // v002: the neighbour scan runs only when this candidate's rule depends on its group size (lazy).
        if(kja_eai05_cfg::group_sensitive(cfg,f)){++scans;
            for(uint32_t k=0;k<cb.entity_count&&k<KJA_CB_ENTITIES;++k){const auto& e=cb.entities[k];
                if(e.object_id==id||!kja_cb::valid(e)||e.hp<=0)continue;const float ex=e.feet.x-x,ey=e.feet.y-y,ez=e.feet.z-z;
                if(ex*ex+ey*ey+ez*ez>100.f)continue;char other[128]{};
                if(kja_droid_native::appearance_label(nat::creature(e.object_id),other)&&!strcmp(other,f.label))++f.same_label_near;}}
        d=kja_eai05_cfg::decide(cfg,ai,f,legacy);++decisions;
        d=kja_eai06::finish(unsigned(kja_dm01_k2::appearance_row(c)),f,ai,d,load.right.weapon_class,load.left.weapon_class);
        if(now_ms){int v=0;for(int k=1;k<CacheN;++k)if(cache[k].until<cache[v].until)v=k;Cache& m=cache[v];
            m.id=id;m.right=load.right.object_id;m.left=load.left.object_id;m.area=cb.area_id;m.until=now_ms+2000;m.d=d;}
        if(d.kind==kja_eai05_cfg::D_BRAIN)d.profile=brain_profile;
        perf.add(us(t0,kja_cb::now()));
        if(log&&d.kind!=kja_eai05_cfg::D_UNCHANGED&&!noted(id,d.kind*16+(d.pick.fallback?1:0))){
            char ov[64];kja_eai05_cfg::overlay_text(d.pick.overlays,ov,sizeof ov);
            if(d.kind==kja_eai05_cfg::D_KEEP_K2){++keep_k2;log("ENEMYAI05 keep_k2 id=%08x tag=%s label=%s reason=%s right=%s",id,f.tag,f.label,d.reason,kja_eai05_cfg::right_name(f.right));}
            else if(d.pick.fallback){++fallbacks;log("ENEMYAI05 select-fallback id=%08x tag=%s label=%s reason=%s brain=%s overlays=%s",id,f.tag,f.label,d.pick.reason,
                kja_eai05::brain_name(unsigned(d.pick.brain)),ov);}
            else if(d.kind==kja_eai05_cfg::D_RANGED){++ranged;log("ENEMYAI05 select id=%08x tag=%s label=%s brain=%s ranged=%s path=ranged profile=%s overlays=%s stationary=%d reason=%s",id,f.tag,f.label,
                kja_eai05::brain_name(unsigned(d.pick.brain)),kja_eai05::ranged_name(d.ranged),d.profile>=0&&d.profile<ai.nprofiles?ai.profiles[d.profile].name:"none",ov,int(d.pick.stationary),d.reason);}
        }
        return d;
    }
    // ---- grant / refresh / release -------------------------------------------------------------------------------------
    // The pick is recomputed from live K2 facts at every grant (deterministic rebuild: V1/V2/V3 of a module resolve alike).
    void grant(int i,uint32_t id,kja_npc_grant& g,const char* label,const char* tag,const kja_loadout& load,const kja_cb_k2& cb,
               const kja_enemy_cfg::Config& ai,uint32_t player,uint32_t player_level,const nat::Facts& f){
        SlotBrain& s=slot[i];s=SlotBrain{};ranged_slot[i]=RangedSlot{};
        const auto d=decide(id,label,tag,load,cb,ai,brain_profile,f.feet.x,f.feet.y,f.feet.z,0,true);
        const uintptr_t c=nat::creature(id);
        char model07[33]{};s.cap=kja_dm01_k2::rt.verdict(c,label,load,model07);
        s.active=true;s.id=id;s.epoch=g.owner_epoch;s.pick=d.pick;s.kit=kit(player,player_level);s.shield=shield_state(c);
        if(s.pick.brain<=0)s.pick.brain=kja_eai05::B_RAMMER;
        const kja_eai05_cfg::Body b=body(c);
        s.params=kja_eai05_cfg::params(cfg,s.pick,b,s.kit);s.params.shield=s.shield;
        if(s.cap.live&&s.cap.cap&&((kja_eai06::cfg.enabled&&kja_eai06::cfg.enemyai07.enabled&&kja_e07::native_beast(model07))||(kja_e09_k2::cfg.enabled&&kja_e09_k2::cfg.flyers&&!_stricmp(model07,"c_verkaal")))){
            const uintptr_t gob07=nat::gob_of(nat::client_creature(c));
            const char* strike07=resolve_clip(s.clip_cache,gob07,cfg.clips,kja_clips3::R_STRIKE_A,kja_clips3::R_STRIKE_B,s.clip_miss,&s.cap);
            float length07=0,cursor07=0,hit07=-1;
            if(strike07)for(int k=0;k<s.cap.cap->nstrike;++k)if(!strcmp(strike07,s.cap.cap->strike[k]))hit07=s.cap.cap->hit_s[k];
            if(strike07&&kja_bmotion_k2::clip_info(gob07,strike07,nullptr,length07,cursor07)&&hit07>0&&length07>hit07){
                const unsigned tell07=unsigned(hit07*1000.f+.5f),lengthMs07=unsigned(length07*1000.f+.5f);
                if(tell07>=100&&tell07<=2550&&lengthMs07>tell07+s.params.active_ms&&lengthMs07-tell07-s.params.active_ms<=2550){
                    s.params.tell_ms=tell07;s.params.recover_hit_ms=s.params.recover_whiff_ms=lengthMs07-tell07-s.params.active_ms;
                    s.params.strike_gap_ms=std::max(s.params.strike_gap_ms,lengthMs07);
                    if(b.prefatck_m>.2f&&b.prefatck_m<=5.f)s.params.reach_m=b.prefatck_m;
                    if(log)log("ENEMYAI07 native_attack id=%08x model=%s clip=%s windup=%u active=%u recovery=%u reach=%.2f source=mdl_hit_event",
                        id,model07,strike07,s.params.tell_ms,s.params.active_ms,s.params.recover_hit_ms,double(s.params.reach_m));
                }
            }
        }
        s.poisoned=(s.pick.overlays&kja_eai05::O_VENOM)&&poisoned(player);s.params.poisoned=s.poisoned;
        kja_eai05::Ext x;x.profile=unsigned(brain_profile)&255u;g.profile_id=kja_eai05::ext_pack(x);
        kja_eai05::pack(g,s.params);memcpy(g.npc_type,cfg.npc_type,KJA_NPC_TYPE_LEN);
        guard.reset(unsigned(i),g.owner_epoch);++ngrants;
        if(log){char ov[64];kja_eai05_cfg::overlay_text(s.pick.overlays,ov,sizeof ov);kja_eai05_cfg::Facts ff{};items(c,ff);
            const char* roll=load.right.weapon_class!=KJA_W_NONE?"hand":ff.claw1?"creature_weapon":"unarmed";
            log("ENEMYAI05 grant slot=%d id=%08x ep=%u tag=%s label=%s brain=%s overlays=%s kit=K%u shield=%s right=%s natural=%d claw1=%d roll=%s belt=%d arm=%d,%d rule=%d variant=%s fallback=%d guard=%d "
                "tell=%u lock=%u active=%u recover=%u/%u gap=%u reach=%.2f arc=%.0f walk=%.2f run=%.2f turn=%.0f backstep=%.2f hp=%d/%d npc=%s",
                i,id,g.owner_epoch,tag?tag:"",label?label:"",kja_eai05::brain_name(s.params.brain),ov,s.kit,kja_eai05::shield_name(s.shield),
                kja_eai05_cfg::right_name(kja_eai05_cfg::right_of(load.right.weapon_class)),int(ff.natural),int(ff.claw1),roll,int(ff.belt),int(ff.arm[0]),int(ff.arm[1]),
                s.pick.rule,s.pick.variant[0]?s.pick.variant:"-",int(s.pick.fallback),int(s.params.guard),s.params.tell_ms,s.params.lock_pct,s.params.active_ms,
                s.params.recover_hit_ms,s.params.recover_whiff_ms,s.params.strike_gap_ms,double(s.params.reach_m),double(s.params.arc_deg),
                double(s.params.walk_mps),double(s.params.run_mps),double(s.params.turn_dps),double(s.params.backstep_m),f.hp,f.max_hp,cfg.npc_type);}
    }
    // An ENEMYAI05-selected RANGED grant (D_RANGED): the extension word names its ranged brain so JA's AIDROID02 upgrades
    // (aim settle, fire tickets, sweep, darts, low-HP range, T3 aim) apply to it and never to HK/humanoid shooters.
    void ranged_grant(int i,uint32_t id,kja_npc_grant& g,unsigned profile,unsigned ranged_brain){
        slot[i]=SlotBrain{};ranged_slot[i]=RangedSlot{};
        if(!enabled||ranged_brain==kja_eai05::RB_NONE)return;
        kja_eai05::Ext x;x.profile=profile&255u;x.ranged=ranged_brain;g.profile_id=kja_eai05::ext_pack(x);
        ranged_slot[i].active=true;ranged_slot[i].id=id;ranged_slot[i].ranged=ranged_brain;
        if(log)log("ENEMYAI05 ranged grant slot=%d id=%08x ep=%u ranged=%s",i,id,g.owner_epoch,kja_eai05::ranged_name(ranged_brain));
    }
    // Every frame before the publish: kit follows the player's live loadout, the shield follows K2's effect list, the
    // VENOM bit follows the player's poison effect (both at 1 Hz).
    void refresh(int i,kja_npc_grant& g,uint64_t now_ms,uint32_t player,uint32_t player_level){
        SlotBrain& s=slot[i];if(!s.active||s.id!=g.object_id||!kja_eai05::tagged(g))return;
        if(s.epoch!=g.owner_epoch){s.epoch=g.owner_epoch;guard.reset(unsigned(i),g.owner_epoch);}
        if(now_ms-s.shield_at>=1000||!s.shield_at){s.shield_at=now_ms;
            const unsigned k=kit(player,player_level);if(k!=s.kit&&log)log("ENEMYAI05 kit slot=%d id=%08x K%u->K%u",i,s.id,s.kit,k);s.kit=k;
            if(s.pick.overlays&kja_eai05::O_SHIELD){const unsigned sh=shield_state(nat::creature(s.id));
                if(sh!=s.shield&&log)log("ENEMYAI05 shield id=%08x state=%s -> %s",s.id,kja_eai05::shield_name(sh),
                    sh==kja_eai05::SH_UP?"press":sh==kja_eai05::SH_DOWN&&s.shield==kja_eai05::SH_UP?"overload":"plain");
                s.shield=sh;}
            if(s.pick.overlays&kja_eai05::O_VENOM){const bool pz=poisoned(player);
                if(pz!=s.poisoned&&log)log("ENEMYAI05 venom id=%08x target_poisoned=%d",s.id,int(pz));s.poisoned=pz;}
        }
        kja_eai05::set_dynamic(g,s.kit,s.shield);kja_eai05::ext_set_poisoned(g,s.poisoned);
    }
    void release(int i){if(i>=0&&i<int(KJA_NPC_SLOTS)){slot[i].active=false;ranged_slot[i]=RangedSlot{};guard.reset(unsigned(i),0);}}
    // RELEASING -> FREE of an ENEMYAI05 slot: replace the 5 s ENEMY01 regrant backoff by [general] regrant_backoff_ms
    // (>= 1.5 s, design 6.8 / 10) so a scripted release or a native item handoff does not leave the droid on K2 combat AI.
    template<class Owner> void freed(int i,uint32_t id,uint32_t reason,Owner& owner,uint64_t now_ms){
        if(i<0||i>=int(KJA_NPC_SLOTS))return;
        const bool ours=(slot[i].active&&slot[i].id==id)||(ranged_slot[i].active&&ranged_slot[i].id==id);
        if(enabled&&ours&&id!=KJA_ITEM_NONE&&!kja_npc::terminal(reason)&&cfg.regrant_backoff_ms<owner.t.regrant_backoff_ms){
            owner.backoff.arm(id,now_ms+cfg.regrant_backoff_ms);++backoffs;
            if(log)log("ENEMYAI05 regrant backoff id=%08x reason=%u ms=%u",id,reason,cfg.regrant_backoff_ms);}
        release(i);
    }
    // ---- CB01 route(): the brain contact ---------------------------------------------------------------------------------
    int route(const kja_cb_event& e,const kja_cb_k2& h,const kja_npc_grant* current,uint64_t now,uint64_t f,kja_cb::DamageRequest& req){
        int i=-1;for(unsigned k=0;k<KJA_NPC_SLOTS;++k)if(current[k].object_id==e.attacker)i=int(k);
        if(i>=0&&motion_selected(i)&&!motion.permits(i,current[i],e.attack_token,e.qpc)){
            ++slot[i].refused;
            if(log)log("BRAINMOTION01 contact refused id=%08x ep=%u seq=%u no_native_window",e.attacker,e.loadout_revision,e.attack_token);
            return 0;
        }
        const int r=kja_eai05::request(e,h,current,now,f,guard,req);
        if(i>=0){++slot[i].requests;if(r==kja_eai05::R_OK)++slot[i].rolled;else if(r==kja_eai05::R_STALE)++slot[i].stale;else ++slot[i].refused;}
        if(log)log("ENEMYAI05 contact id=%08x ep=%u seq=%u target=%08x%s item=%s -> %s",e.attacker,e.loadout_revision,e.attack_token,e.target,
            e.target==h.player_id?"(player)":"(party)",e.item_id==KJA_ITEM_NONE?"none":"right",r==kja_eai05::R_OK?"to_k2_roll":kja_eai05::req_name(r));
        return r==kja_eai05::R_OK?2:0;
    }
    // ---- K2 body clip channel ------------------------------------------------------------------------------------------
    // Returns true when the brain chose the clip (the caller skips the DROID01 idle/move choice).
    bool clip(int i,uintptr_t gob,const kja_npc_status& st,uint64_t now_ms,kja_droid_native::Clip& lease,bool& anim_failed,uint32_t& plays){
        SlotBrain& s=slot[i];if(!s.active||st.object_id!=s.id||st.owner_epoch!=s.epoch)return false;
        const kja_eai05::Word w=kja_eai05::decode(st.saber_move);if(!w.ok)return false;
        s.seq_full=kja_eai05::widen(s.seq_full,w.seq);guard.observe(unsigned(i),s.epoch,s.seq_full);
        const float vx=kja_follow::bits_float(st.reserved[0]),vy=kja_follow::bits_float(st.reserved[1]);
        const float speed=std::isfinite(vx)&&std::isfinite(vy)?std::sqrt(vx*vx+vy*vy):0.f;
        int wantRole=kja_clips3::R_HOLD,fbRole=kja_clips3::R_HOLD;bool strike=false;
        kja_clips3::roles_for(w,speed,s.params.run_mps,false,wantRole,fbRole,strike);
        if(motion_selected(i)){
            if(!_stricmp(s.cap.cap->model,"c_cannok")&&w.cue&&(w.atk==kja_eai05::A_READY||w.atk==kja_eai05::A_COOLDOWN)){
                const char* cueClip=resolve_clip(s.clip_cache,gob,cfg.clips,kja_clips3::R_CUE,kja_clips3::R_TELL,s.clip_miss,&s.cap);
                const auto before=motion.cues[i];
                if(motion.cue(i,gob,st,cueClip,now_ms,lease,plays,cue_sound)){
                    const auto& c=motion.cues[i];
                    if(c.serial!=before.serial||c.result!=before.result||c.attempts!=before.attempts){
                        if(c.result==kja_bmotion::CueAccepted)++s.cues;
                        if(log)log("CANNOKCUE01 id=%08x gen=%u ep=%u serial=%u result=%u attempts=%u accepted_qpc=%llu",
                            st.object_id,st.generation,st.owner_epoch,c.serial,c.result,c.attempts,(unsigned long long)c.qpc);
                    }
                    return true;
                }
            }
            const int sr=(w.seq&1u)?kja_clips3::R_STRIKE_A:kja_clips3::R_STRIKE_B;
            const char* nativeStrike=resolve_clip(s.clip_cache,gob,cfg.clips,sr,kja_clips3::R_STRIKE_A,s.clip_miss,&s.cap);
            if(motion.clip(i,gob,st,s.cap.cap,nativeStrike,now_ms,lease,plays)){
                if(motion.lease[i].started)s.strike_clip_seq=s.seq_full;
                return true;
            }
        }
        const bool cue_edge=w.cue&&!s.cue_seen;s.cue_seen=w.cue;if(cue_edge)++s.cues;
        // v003: the measured chain resolves to ONE clip name for this body (cached); nullptr = keep the current pose.
        const char* want=resolve_clip(s.clip_cache,gob,cfg.clips,wantRole,fbRole,s.clip_miss,&s.cap); // DROIDMELEE01 G5
        if(strike){if(s.strike_clip_seq==s.seq_full)return true;} // only successful native play consumes the sequence
        else if(!cue_edge&&want&&lease.active&&now_ms<lease.until&&!strcmp(lease.name,want))return true;
        else if(!strike&&lease.active&&s.strike_clip_seq==s.seq_full&&now_ms<lease.until&&(w.atk==kja_eai05::A_COOLDOWN||w.atk==kja_eai05::A_READY)&&!w.cue)return true; // let the strike finish
        if(want&&kja_droid_native::play(gob,want,0,now_ms,lease)){
            if(strike)s.strike_clip_seq=s.seq_full;
            ++plays;++s.clips;return true;}  // natural clip length
        (void)anim_failed;return true; // no candidate on this model: keep the current pose (no default substitution)
    }
    // ENEMYAI05 ranged grants: while JA's aim-settle / spin-up / laser lock runs (status word TELL + K_AIM) the body holds the
    // aim clip; every other state returns false and DROID01 keeps its idle/move/fire choice.
    bool ranged_clip(int i,uintptr_t gob,const kja_npc_status& st,uint64_t now_ms,kja_droid_native::Clip& lease,uint32_t& plays){
        RangedSlot& r=ranged_slot[i];if(!r.active||st.object_id!=r.id)return false;
        const kja_eai05::Word w=kja_eai05::decode(st.saber_move);
        if(!w.ok||w.atk!=kja_eai05::A_TELL||w.kind!=kja_eai05::K_AIM)return false;
        const char* aim=resolve_clip(r.clip_cache,gob,cfg.clips,kja_clips3::R_AIM,kja_clips3::R_HOLD,r.clip_miss);   // v003 chain
        if(!aim)return true;   // no aim/ready/hold clip on this model: keep the pose
        if(lease.active&&now_ms<lease.until&&!strcmp(lease.name,aim))return true;
        if(kja_droid_native::play(gob,aim,0,now_ms,lease)){++plays;++r.aim_clips;}
        return true;
    }
    void status(int i,uint64_t now_ms){
        SlotBrain& s=slot[i];
        if(log&&now_ms-perf_at>=cfg.status_ms&&perf.n){perf_at=now_ms;float md=0,p95=0,mx=0;perf.summary(md,p95,mx);
            log("ENEMYAI05 k2 perf decides=%u cached=%u deferred=%u scans=%u median_us=%.1f p95_us=%.1f max_us=%.1f backoffs=%u",
                decisions,cache_hits,deferred,scans,double(md),double(p95),double(mx),backoffs);}
        if(!s.active||!log||now_ms-s.status_at<cfg.status_ms)return;s.status_at=now_ms;
        log("ENEMYAI05 k2 status slot=%d id=%08x brain=%s kit=K%u shield=%s requests=%u to_roll=%u stale=%u refused=%u clips=%u cues=%u clip_miss=%u model=%s",i,s.id,
            kja_eai05::brain_name(s.params.brain),s.kit,kja_eai05::shield_name(s.shield),s.requests,s.rolled,s.stale,s.refused,s.clips,s.cues,s.clip_miss,
            s.clip_cache.model[0]?s.clip_cache.model:"-");
    }
};
inline Rt rt;
} // namespace kja_eai05_k2
