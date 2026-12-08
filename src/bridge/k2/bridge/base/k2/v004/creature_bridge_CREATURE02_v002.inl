// New [kja] switches (default 1), one config line each.
// creature_knockdown02 KNOCK02: kja_kd02_20/25/30.ncs (nwnnsscomp) behind an install-time VM static check of the bytes
// (kja_ncs02::check); a failing script turns the KNOCK route off (fallback = the RANCOR01 kja_sr_knock
// kja_kd01_* (a KOTOR file reader) fail that check.
// creature_rows13m rows file kja_souls04_oberongrab_v002.ini (JA: kja_cr02_ini must name the SAME file; hash handshake).
// creature_red13m failed red evasion = automatic K2 heavy hit + knockdown, no d20.
// creature_ride13m rows rider_ms per creature, buck red tell, evasion / cooldown on the throw-off.
// crsound13m CRSOUND01 per-bank readiness (with creature_sound01=1): a bank is live when its own files exist.
// Included ONCE by bridge_v004.cpp at global scope right after the ENEMY01/MELEE01/GRIP02 headers (rebase hook H-K2-1).
// Binds kja_cr02_native::Layer (offline-tested core, creature_native_CREATURE02_v001.h) to the real engine. Game thread only.
// Off unless kja_bridge.ini [kja] creature02=<rows file> names a readable file.
//
// Native routes (every one reuses a qualified project primitive; no new detour).
// ownership ENEMY01 owner slot i (OWNED/HOLD) + profile match (label, tag KJA_AT_OWNED, exact model) -> Layer slot i
// gates the LIVE kja_attack_gate::refuse (0x568540 site) and kja_cb_gate::suppress (0x6E0B10 combat round gate)
// predicates must both answer true for the creature before it is armed (ENEMY01 ownership feeds both)
// clips DROID01 kja_droid_native::play/stop (owned 0x4B run, 0x4DCF50 lookup, no DEFAULT substitution)
// phase cursor the owned AnimRun's own time float at run+0x10 (Gob::FindAnimationPlayback 0x004E3A20 returns run[4].
// AnimRun::AnimRun 0x004DCDD0 zeroes it) and the clip length at anim+0x50: CODE-READ, live L1 qualifies it
// claw item CSWInventory::GetItemInSlot 0x6D0620: ordinary hands 0x10/0x20 empty and the left creature weapon 0x4000
// present = 0x591FD0 category 3 -> 0x591E10(0) selects that item (FEASIBILITY point 6); id at item+0x14
// d20 kja_cb_native::damage with DamageOptions.creature (hook H-K2-2/3): isolated native round, 0x6E0B10 roll.
// 0x6E1540 damage, hand 0, never the unarmed/kick path; one call per accepted strike
// rider MELEE01 kja_ml_effect via RunScript 0x6FD8D0 with scoped KJA_ML_DC / KJA_ML_FX (per strike, 100-2500 ms)
// cues kja_cr_cue NSS via RunScript 0x6FD8D0 with scoped KJA_CR_* globals, sounds via
// VFX01 sound 0x70BA90 (creature rows' sounds= list = the derived-audio allowlist, resref format checked)
// special ENEMY01 pending-cast route (L3 gate passes exactly this caster+spell) + AddCastSpellActions 0x565310
// locals SetLocalNumber = nwscript routine 682


#include "creature_native_CREATURE02_v002.h"
#include "ncs_static_KNOCK02_v001.h" // KNOCK02 install check
#include "../../protocol/kja_epochkeep_EPOCHKEEP01_v001.h"
#include "../../protocol/kja_creature_win_CREATURE02_v001.h"
#include "kja_creature_cues_CREATURE02_v003.h"
namespace kja_cr02_bridge {
namespace nat=kja_enemy_native;namespace tn=kja_testkit_native;namespace sg=kja_sabergui_native;namespace N=kja_cr02_native;
inline N::Layer layer;inline kja_cr_win::Mapping mapping;inline kja_cr_ja ja_copy{};
inline kja_cr02::Table cr05_inactive_rows;
inline uint32_t cr05_candidate_hash = 0;
inline void cr05_read_candidate(const wchar_t* directory, const std::string& baseline) {
    cr05_candidate_hash = 0;
    cr05_inactive_rows = {};
    if (kja_cr_fnv1a(baseline.c_str(), 0) != 0x6a5a98f5u) return;
    wchar_t path[MAX_PATH]{};
    if (swprintf_s(path, L"%ls\\kja_creature_rows_CREATUREAI05_v001.ini", directory) <= 0) return;
    char utf8[MAX_PATH * 2]{};
    if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, sizeof utf8, nullptr, nullptr)) return;
    std::string text;
    if (!kja_cr02::load_file(utf8, text)) return;
    auto& rows = cr05_inactive_rows;
    if (kja_cr_fnv1a(text.c_str(), 0) != 0xbec69debu ||
        !kja_cr02::parse_table(text, rows) || !kja_cr02::check_contract(rows).empty() ||
        !rows.g.enabled || rows.hash == layer.T.hash) return;
    cr05_candidate_hash = rows.hash;
}
inline void cr05_select_rows(bool fresh) {
    if (!fresh || !cr05_candidate_hash || cr05_inactive_rows.hash != ja_copy.rows_hash ||
        !kja_cr_peer_ok(ja_copy.version, ja_copy.caps)) return;
    for (const auto& slot : layer.s) if (slot.st != N::St::Free) return;
    std::swap(layer.T, cr05_inactive_rows);
    layer.log("CREATUREAI05 table=%s rows_hash=%08x",
              layer.T.hash == cr05_candidate_hash ? "new" : "old", layer.T.hash);
}

inline bool souls_global=false,souls_arena=false;
inline bool tamefeel=false; // [kja] creature_tamefeel, default OFF
inline bool klor01=false; // KLOR01 compiled-root INI switch
inline bool sound01=false; // Read only by compiled native root
namespace r2 {extern bool requested,on,control_ok;const char* resolve(int,const char*);const char* cursor_name(int,const char*);float length(int,const char*);uint32_t play_ms(int,uint32_t);void cursor(int,float*,float*);void bind(int,const char*,const char*);void configure(const std::string&);void frame(bool,bool,uint64_t,uint64_t);}
inline bool rancor01=false;inline uint32_t rider_ms=0; // native root reads the INI
inline bool enabled=false,faulted=false,logs=true;inline uint32_t frames=0,torn=0,map_failures=0,seh=0;
inline void (*logf)(const char*,...)=nullptr;
inline kja_droid_native::Clip lease[KJA_CR_SLOTS],blend_from[KJA_CR_SLOTS];
inline double blend_until[KJA_CR_SLOTS]{};
inline void retire_blend(int i,uintptr_t gob){
    if(blend_from[i].active&&layer.unpaused_ms>=blend_until[i])kja_droid_native::stop(gob,blend_from[i]);
}
inline bool transition_raw(int i,uintptr_t gob,const char* name,uint32_t ms){
    __try{
        retire_blend(i,gob);
        auto& l=lease[i];
        if(!rancor01||!l.active||!_stricmp(l.name,name)||!kja_droid_native::owned_run(gob,l))
            return kja_droid_native::play(gob,name,ms,GetTickCount64(),l);
        if(blend_from[i].active)kja_droid_native::stop(gob,blend_from[i]);
        const uintptr_t model=kja_droid_native::at<uintptr_t>(gob,0x84);if(!model)return false;
        const uintptr_t clip=reinterpret_cast<uintptr_t(__cdecl*)(uintptr_t,const char*)>(0x4dcf50)(model,name);
        if(!clip||_stricmp(reinterpret_cast<const char*>(clip+8),name))return false;
        const float length=kja_droid_native::at<float>(clip,0x50);if(!std::isfinite(length)||length<=.01f||length>60.f)return false;
        if(!ms)ms=uint32_t(length*1000.f);
        blend_from[i]=l;blend_until[i]=layer.unpaused_ms+100.0;
        const uintptr_t vt=kja_droid_native::at<uintptr_t>(gob);
        reinterpret_cast<void(__thiscall*)(uintptr_t,const char*,float,unsigned,float)>(kja_droid_native::at<uintptr_t>(vt,0x18))
            (gob,name,length/(float(ms)*.001f),0x4b,.10f);
        strncpy_s(l.name,name,_TRUNCATE);memcpy(l.model,reinterpret_cast<const void*>(model+8),32);l.model[32]=0;
        l.until=GetTickCount64()+ms;l.active=true;l.active=kja_droid_native::owned_run(gob,l)!=0;
        if(!l.active){kja_droid_native::stop(gob,blend_from[i]);return false;}return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){++seh;return false;}
}
inline uint32_t refused_epoch[KJA_CR_SLOTS]{};
inline uint64_t last_qpc=0;
inline kja_creature_cues::Resolved vfx_ids=kja_creature_cues::preferred();
constexpr int ROUTINE_SET_LOCAL_NUMBER=682;
constexpr uint16_t SPELL_BEAST_CONFUSION=184,SPELL_BEAST_TRICK=182; // (FINAL_SPECS): confusion freezes new commits

inline uint64_t now_ms(){return GetTickCount64();}
inline int slot_of(uint32_t id){return layer.slot_of(id);}
inline uintptr_t gob_for(uint32_t id){const uintptr_t c=nat::creature(id);return c?nat::gob_of(nat::client_creature(c)):0;}
template<class T> inline T rd(uintptr_t p,unsigned o){return *reinterpret_cast<T*>(p+o);}
inline bool resref_ok(const char* s){if(!s)return false;size_t n=0;for(;s[n];++n){const char c=s[n];
    if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'))return false;}return n>0&&n<=16;}

// raw SEH bodies (POD only) ------------------------------------------------------------------------------------
inline bool model_name_raw(uintptr_t gob,char* out,size_t n){
    __try{const uintptr_t model=gob?rd<uintptr_t>(gob,0x84):0;if(!model)return false;
        const char* s=reinterpret_cast<const char*>(model+8);size_t i=0;for(;i+1<n&&i<32&&s[i];++i)out[i]=s[i];out[i]=0;return i>0;}
    __except(EXCEPTION_EXECUTE_HANDLER){++seh;return false;}
}
inline float clip_length_raw(uintptr_t gob,const char* name){
    __try{const uintptr_t model=gob?rd<uintptr_t>(gob,0x84):0;if(!model)return 0.f;
        const uintptr_t clip=reinterpret_cast<uintptr_t(__cdecl*)(uintptr_t,const char*)>(0x4dcf50)(model,name);
        if(!clip||_stricmp(reinterpret_cast<const char*>(clip+8),name))return 0.f; // never the DEFAULT substitution
        const float l=rd<float>(clip,0x50);return std::isfinite(l)&&l>.01f&&l<60.f?l:0.f;}
    __except(EXCEPTION_EXECUTE_HANDLER){++seh;return 0.f;}
}
inline int cursor_raw(uintptr_t gob,const kja_droid_native::Clip& l,const char* name,float* t,float* len){
    __try{if(!l.active||_stricmp(l.name,name))return N::CUR_NONE;const uintptr_t run=kja_droid_native::owned_run(gob,l);if(!run)return N::CUR_NONE;
        const uintptr_t anim=rd<uintptr_t>(run,0);const float tt=rd<float>(run,0x10),ll=anim?rd<float>(anim,0x50):0.f;
        if(!std::isfinite(tt)||tt<0.f||tt>120.f)return N::CUR_FAULT;*t=tt;*len=std::isfinite(ll)?ll:0.f;return N::CUR_PLAYING;}
    __except(EXCEPTION_EXECUTE_HANDLER){++seh;return N::CUR_FAULT;}
}
inline bool creature_item_raw(uintptr_t c,uint32_t* item){
    __try{const uintptr_t inv=c?rd<uintptr_t>(c,0x1150):0;if(!inv)return false;
        using Slot=uintptr_t(__thiscall*)(uintptr_t,uint32_t);const Slot get=reinterpret_cast<Slot>(0x6d0620);
        if(get(inv,0x10)||get(inv,0x20)){*item=KJA_ITEM_NONE;return true;} // ordinary hands: not a claw attacker
        const uintptr_t claw=get(inv,0x4000);*item=claw?rd<uint32_t>(claw,0x14):KJA_ITEM_NONE;return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){++seh;return false;}
}
inline bool set_local_raw(uint32_t id,int index,int value){
    tn::Vm v{};if(tn::open(v)!=tn::Open::ok)return false;const int size=tn::depth(v);bool ok=false;
    __try{const uintptr_t h=reinterpret_cast<const uintptr_t*>(v.table)[ROUTINE_SET_LOCAL_NUMBER];
        if(h>=0x401000&&h<0x9a0000) // handler inside swkotor2.exe .text (ASSUMED bound; the exact-EXE gate is the bridge's)
            ok=tn::push_int(v,value)&&tn::push_int(v,index)&&tn::push_object(v,id)&&tn::run(v,ROUTINE_SET_LOCAL_NUMBER,3)>=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){++seh;ok=false;}
    tn::restore(v,size);return ok;
}
inline bool run_script_raw(uintptr_t vm,char* name,uint32_t len,uint32_t on){
    tn::ExoStr es{name,len};
    __try{reinterpret_cast<int(__thiscall*)(uintptr_t,tn::ExoStr*,uint32_t,int)>(0x6fd8d0)(vm,&es,on,1);return true;}
    __except(EXCEPTION_EXECUTE_HANDLER){++seh;return false;}
}

// Ops ----------------------------------------------------------------------------------------------------------
inline uint32_t status_of(uint32_t id){
    uint32_t st=0;auto& rt=kja_enemy::runtime;const int i=rt.owner.find_owning(id);
    const uintptr_t c=nat::creature(id);
    if(c){const uint32_t m=i>=0?rt.slot[i].effects.mask:rt.read_effects(c);
        if(m&KJA_NPC_E_KNOCKDOWN)st|=KJA_CR_ST_KNOCKDOWN;if(m&KJA_NPC_E_HELPLESS)st|=KJA_CR_ST_STUN|KJA_CR_ST_PARALYSIS;
        if(m&KJA_NPC_E_FEARED)st|=KJA_CR_ST_HORROR;if(m&KJA_NPC_E_CHOKED_STUN01)st|=KJA_CR_ST_HELD;}
    if(layer.knock01&&rt.peer_fresh){
        if(id==rt.player&&rt.peer.player.reserved==rt.combat_context.host_epoch&&
           (rt.peer.player.flags&KJA_NPC_JP_KNOCKDOWN))st|=KJA_CR_ST_KNOCKDOWN;
        if(i>=0&&rt.slot[i].active_echo&&kja_npc::echoes(rt.slot[i].status,rt.slot[i].grant)&&
           (rt.slot[i].status.flags&KJA_NPC_S_KNOCKDOWN))st|=KJA_CR_ST_KNOCKDOWN;
    }
    if(nat::has_spell_effect(id,SPELL_BEAST_CONFUSION)||nat::has_spell_effect(id,SPELL_BEAST_TRICK))st|=KJA_CR_ST_CONFUSION;
    if(rt.player!=KJA_ITEM_NONE&&nat::is_enemy(rt.player,id))st|=KJA_CR_ST_HOSTILE;
    if(kja_tame_native::member(id))st|=kja_tame::StatusTamed;
    return st;
}
inline bool pt1_ground(uint32_t,kja_vec3&); // installed only by this owned-creature layer
inline bool op_facts(void*,uint32_t id,N::Facts& F){
    nat::Facts f{};if(!nat::facts(id,f,false)||!f.valid)return false;
    F.valid=true;F.area=f.area;F.hp=f.hp;F.max_hp=f.max_hp;F.feet=kja_cr02::V3{f.feet.x,f.feet.y,f.feet.z};F.yaw=f.yaw;
    F.status=status_of(id)|(f.hp<=0?uint32_t(KJA_CR_ST_DEAD):0u);return true;
}
// floor-large slot of this arena at the creature's own z. Slot positions are plcaa.wok metres = world (ASSUMED: one room at
// the LYT origin). False = unknown, which never refuses (spawn_refusal).

inline bool op_above_floor(void*,uint32_t id,float* h){
    nat::Facts f{};if(!h||!nat::facts(id,f,false)||!f.valid)return false;const kja_cr02::SpawnSlot* best=nullptr;float bd=1e30f;
    for(const auto& z:layer.T.spawn){if((z.kind!="floor_large"&&z.kind!="floor")||kja_cr02::Creature::_stricmp_portable(z.arena.c_str(),layer.arena))continue;
        const float ex=f.feet.x-z.x,ey=f.feet.y-z.y,d=ex*ex+ey*ey;if(d<bd){bd=d;best=&z;}}
    if(!best)return false;float wz=0.f;const kja_vec3 q{best->x,best->y,f.feet.z};
    if(!nat::walk_height(id,q,wz)||!std::isfinite(wz))return false;*h=f.feet.z-wz;return true;
}
inline bool op_identity(void*,uint32_t id,char* label,size_t nl,char* tag,size_t nt,char* model,size_t nm){
    const uintptr_t c=nat::creature(id);if(!c)return false;char l[128]{};if(!kja_droid_native::appearance_label(c,l))return false;
    char t[32]{};kja_companion_native::tag(id,t);const uintptr_t gob=gob_for(id);if(!gob||!model_name_raw(gob,model,nm))return false;
    _snprintf_s(label,nl,_TRUNCATE,"%s",l);_snprintf_s(tag,nt,_TRUNCATE,"%s",t);return true;
}
#include "creature_toughness_native_TOUGH01_v002.inl" // Object id at +4, one log line per decision
inline float op_length(void*,uint32_t id,const char* clip){return r2::length(slot_of(id),clip);}
inline bool op_play(void*,uint32_t id,const char* clip,uint32_t ms){
    const int i=slot_of(id);const uintptr_t gob=gob_for(id);if(i<0||!gob)return false;
    const char* actual=r2::resolve(i,clip);r2::bind(i,clip,actual);
    uint32_t duration=r2::play_ms(i,ms);
    if(kja_forcejka::world<1.f){if(!duration)duration=uint32_t(clip_length_raw(gob,actual)*1000.f);
        duration=uint32_t(double(duration)/kja_forcejka::world);}
    return transition_raw(i,gob,actual,duration);
}
inline bool op_stop(void*,uint32_t id){const int i=slot_of(id);const uintptr_t gob=gob_for(id);if(i<0)return false;
    if(!gob){lease[i]=blend_from[i]=kja_droid_native::Clip{};return true;}
    const bool old=kja_droid_native::stop(gob,blend_from[i]);return kja_droid_native::stop(gob,lease[i])&&old;}
inline int op_cursor(void*,uint32_t id,const char* clip,float* t,float* len){
    const int i=slot_of(id);const uintptr_t gob=gob_for(id);if(i<0||!gob)return N::CUR_FAULT;retire_blend(i,gob);const int result=cursor_raw(gob,lease[i],r2::cursor_name(i,clip),t,len);if(result==N::CUR_PLAYING)r2::cursor(i,t,len);return result;
}
inline bool tank_profile(uint32_t id){
    const int i=slot_of(id);
    return i>=0&&layer.s[i].cr>=0&&layer.T.cr[size_t(layer.s[i].cr)].tank();
}
inline bool tank_weapon(uint32_t id,uint32_t* item){
    kja_loadout equipped{};
    if(!nat::loadout(id,equipped)||!kja_blaster::ranged(equipped.right.weapon_class)||
       equipped.right.object_id==KJA_ITEM_NONE)return false;
    *item=equipped.right.object_id;
    return true;
}
inline bool op_tank_ready(void*,uint32_t id){
    uint32_t item=KJA_ITEM_NONE;
    if(!(status_of(id)&KJA_CR_ST_HOSTILE)||!tank_weapon(id,&item))return false;
    const uintptr_t gob=gob_for(id);
    if(!gob)return false;
    const int row=layer.T.find_profile(KJA_CR_P_TANKDROID);
    if(row<0)return false;
    for(const auto& clip:layer.T.cr[size_t(row)].clips)
        if(clip_length_raw(gob,clip.c_str())<=0.f)return false;
    return true;
}
inline bool op_item(void*,uint32_t id,uint32_t* item){
    if(tank_profile(id))return tank_weapon(id,item);
    const uintptr_t c=nat::creature(id);return c&&creature_item_raw(c,item);
}
// K2 nwscript.nss: racial type 107 (HUMAN=6), subrace 497 (beast=2 in TAME01).
inline bool actor_integer(uint32_t id,int routine,int& out){
    tn::Vm v{};if(tn::open(v)!=tn::Open::ok)return false;const int depth=tn::depth(v);bool ok=false;
    __try{const uintptr_t h=reinterpret_cast<const uintptr_t*>(v.table)[routine];
        if(h>=0x401000&&h<0x9a0000&&tn::push_object(v,id)&&tn::run(v,routine,1)>=0)
            ok=reinterpret_cast<int(__thiscall*)(uintptr_t,int*)>(0x6fd9a0)(v.vm,&out)!=0;}
    __except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    tn::restore(v,depth);return ok;
}
// Include unarmed humanoids; natural-weapon beasts do not become troops merely by lacking a hand weapon.
inline bool troop(uint32_t id){
    if(id==kja_enemy::runtime.player||kja_companion_native::member(id)||layer.slot_of(id)>=0)return false;
    kja_loadout w{};if(!nat::loadout(id,w))return false;
    if(w.right.object_id!=KJA_ITEM_NONE||w.left.object_id!=KJA_ITEM_NONE)return true;
    int race=-1,subrace=-1;return actor_integer(id,107,race)&&race==6&&actor_integer(id,497,subrace)&&subrace!=2;
}
inline int op_roll(void*,const kja_cr_strike& st,uint8_t* result,uint8_t* natural,int16_t* damage,bool* killed){
    kja_cb::DamageRequest req{};req.attacker=st.attacker;req.target=st.target;req.item_id=st.expected_item;req.hand=0;req.kind=KJA_CB_MELEE;
    req.point=st.contact;req.source=KJA_ITEM_NONE;req.location=0;
    kja_cb_native::DamageOptions opt{};opt.incoming=true;opt.target_posed=kja_enemy::runtime.owner.find_owning(st.target)>=0||st.target==kja_enemy::runtime.player;opt.creature=true;
    const int slot=layer.slot_of(st.attacker);
    if(tank_profile(st.attacker)){req.kind=KJA_CB_BLASTER;opt.creature=false;}
    const bool is_tank=tank_profile(st.attacker);
    if(is_tank&&st.flags==kja_tank02::Impact){
        if(st.attack_id>=layer.T.at.size()||st.target!=layer.player_id)return -1;
        const auto fire=layer.T.at[st.attack_id].tank_fire();
        if(fire==kja_tank02::Fire::None)return -1;
        const int difficulty=kja_mdcomp13s1::difficulty&&kja_mdcomp13s1::difficulty_raw>=0?
            kja_mdcomp13s1::difficulty_raw:layer.T.g.difficulty;
        opt.tank_projectile_cap=kja_tank02::damage_cap(fire,difficulty);
        opt.tank_projectile_bomb=kja_tank02::bomb(fire);
    }
    if(opt.creature&&layer.tamefeel&&slot>=0&&layer.tame_allied[slot]&&kja_tame_native::member(st.attacker)&&troop(st.target))
        opt.tame_troop_damage_milli=layer.T.cr[size_t(layer.s[slot].cr)].tame_troop_damage_milli;
    nat::Facts a{};if(!nat::facts(st.attacker,a,false))return -1;
    kja_cb::NativeVerdict v{};bool fault=false;const int r=kja_cb_native::damage(req,a.area,fault,v,opt);
    if(fault){faulted=true;if(logf)logf("CREATURE02 native roll fault: creature layer latched off");return -1;}
    *result=v.result;*natural=v.natural;*damage=v.damage;*killed=(v.flags&KJA_CB_VF_KILLED)!=0;
    if(is_tank&&!opt.tank_projectile_bomb&&r==0&&v.result==KJA_CB_REFLECT){
        // K2 has already decided deflection. The reflected attack uses the producing blaster and its native roll.
        kja_cb::DamageRequest back=req;
        back.attacker=st.target;back.target=st.attacker;back.source=st.attacker;
        kja_cb_native::DamageOptions back_opt{};back_opt.target_posed=true;
        kja_cb::NativeVerdict returned{};
        const int outcome=kja_cb_native::damage(back,a.area,fault,returned,back_opt);
        if(fault){faulted=true;return -1;}
        if(logf)logf("TANKDROID01 return source=%08x defender=%08x outcome=%d d20=%u damage=%d",
                     st.attacker,st.target,outcome,unsigned(returned.natural),int(returned.damage));
    }
    if(layer.tamefeel&&slot>=0&&layer.tame_allied[slot]&&logf)logf("TAMEFEEL hit attacker=%08x target=%08x d20=%u result=%u damage=%d hp=%d scale=%d killed=%d",
        st.attacker,st.target,unsigned(v.natural),unsigned(v.result),int(v.damage),int(v.target_hp),opt.tame_troop_damage_milli,int(*killed));return r;
}
inline int op_red_roll(void*,const kja_cr_strike& st,int scale,uint8_t* result,uint8_t* natural,int16_t* damage,bool* killed){
    if(!layer.souls_enabled||!layer.T.g.souls01)return -1;
    kja_cb::DamageRequest req{};req.attacker=st.attacker;req.target=st.target;req.item_id=st.expected_item;req.hand=0;req.kind=KJA_CB_MELEE;
    req.point=st.contact;req.source=KJA_ITEM_NONE;req.location=0;
    kja_cb_native::DamageOptions opt{};opt.incoming=true;opt.target_posed=true;opt.creature=true;
    opt.souls01_red=true;opt.souls01_damage_milli=scale;
    if(tank_profile(st.attacker)){req.kind=KJA_CB_BLASTER;opt.creature=false;opt.tank_red_blaster=true;}
    nat::Facts a{};if(!nat::facts(st.attacker,a,false))return -1;
    kja_cb::NativeVerdict v{};bool fault=false;const int r=kja_cb_native::damage(req,a.area,fault,v,opt);
    if(fault){faulted=true;if(logf)logf("SOULS01 automatic damage fault: creature layer latched off");return -1;}
    *result=v.result;*natural=v.natural;*damage=v.damage;*killed=(v.flags&KJA_CB_VF_KILLED)!=0;return r;
}
inline bool op_red_effect(void*,uint32_t target){
    tn::Vm v{};if(tn::open(v)!=tn::Open::ok)return false;
    char name[]="kja_sr_knock";
    if(!run_script_raw(v.vm,name,uint32_t(sizeof(name)-1),target))return false;
    const uintptr_t c=nat::creature(target); // re-resolve after the script; report a native effect, not just a dispatch
    return c&&(kja_enemy::runtime.read_effects(c)&KJA_NPC_E_KNOCKDOWN)!=0;
}
inline bool op_knock01(void*,uint32_t target,unsigned ms){
    if(ms!=2000&&ms!=2500&&ms!=3000)return false;
    tn::Vm v{};if(tn::open(v)!=tn::Open::ok)return false;
    char n2[]="kja_kd01_20",n25[]="kja_kd01_25",n3[]="kja_kd01_30";
    char* name=ms==2000?n2:ms==2500?n25:n3;
    if(!run_script_raw(v.vm,name,uint32_t(strlen(name)),target))return false;
    const uintptr_t c=nat::creature(target);
    return c&&(kja_enemy::runtime.read_effects(c)&KJA_NPC_E_KNOCKDOWN)!=0;
}
// (CREATURE13M): the same rule and verification as op_knock01 on the nwnnsscomp-built scripts.
inline bool knock02=false;
inline bool op_knock02(void*,uint32_t target,unsigned ms){
    if(ms!=2000&&ms!=2500&&ms!=3000)return false;
    tn::Vm v{};if(tn::open(v)!=tn::Open::ok)return false;
    char n2[]="kja_kd02_20",n25[]="kja_kd02_25",n3[]="kja_kd02_30";
    char* name=ms==2000?n2:ms==2500?n25:n3;
    if(!run_script_raw(v.vm,name,uint32_t(strlen(name)),target))return false;
    const uintptr_t c=nat::creature(target); // re-resolve after the script; report a native effect, not just a dispatch
    return c&&(kja_enemy::runtime.read_effects(c)&KJA_NPC_E_KNOCKDOWN)!=0;
}
// Install check of one knockdown script: read the bytes that will run and type-check them (kja_ncs02, a port of the project's
// retail-faithful VM model static_check). 1 = pass, 0 = present but failing (logged), -1 = missing.
inline int knock_script_check(const wchar_t* dir,const wchar_t* name,void (*log)(const char*,...),uint32_t* fnv){
    wchar_t p[MAX_PATH]{};swprintf_s(p,L"%s\\..\\Override\\%s",dir,name);
    FILE* f=nullptr;if(_wfopen_s(&f,p,L"rb")||!f)return -1;
    uint8_t b[4097];const size_t n=fread(b,1,sizeof b,f);fclose(f);
    uint32_t h=2166136261u;for(size_t i=0;i<n;++i)h=(h^b[i])*16777619u;if(fnv)*fnv=h;
    const kja_ncs02::Result r=kja_ncs02::check(b,n);
    if(!r.ok&&log)log("KNOCK02 refused script=%ls reason=%s pc=%d routine=%s param=%d want=%c top=%c bytes=%u fnv=%08x",name,r.why,r.pc,
        r.routine,r.param,r.want?r.want:'-',r.top?r.top:'-',unsigned(n),h);
    return r.ok?1:0;
}
inline bool op_stagger(void*,uint32_t target){
    tn::Vm v{};if(tn::open(v)!=tn::Open::ok)return false;char name[]="kja_r1_stag";
    if(!run_script_raw(v.vm,name,uint32_t(sizeof(name)-1),target))return false;
    const uintptr_t c=nat::creature(target);return c&&(kja_enemy::runtime.read_effects(c)&KJA_NPC_E_HELPLESS)!=0;
}
inline bool op_effect(void*,uint32_t,uint32_t target,int dc,int fx_ms){ // MELEE01 kja_ml_effect, per-strike DC/FX (C10)
    tn::Vm v{};if(tn::open(v)!=tn::Open::ok||!sg::globals_handlers(v))return false;
    int oldDC=0,oldMS=0;sg::vm_get_number(v,"KJA_ML_DC",oldDC);sg::vm_get_number(v,"KJA_ML_FX",oldMS);
    const bool set=sg::vm_set_number(v,"KJA_ML_DC",dc)&&sg::vm_set_number(v,"KJA_ML_FX",fx_ms/100);
    char name[]="kja_ml_effect";const bool ran=set&&run_script_raw(v.vm,name,13,target);
    sg::vm_set_number(v,"KJA_ML_DC",oldDC);sg::vm_set_number(v,"KJA_ML_FX",oldMS);return ran;
}
inline bool feelbook_native_red_flash = true;
inline bool feelbook_native_shake = true;

inline bool op_cue(void*,uint32_t id,int mode,int vfx,int ms,int fwd_cm){
    // A suppressed presentation cue is consumed. Calo still owes its separate launch sound.
    if ((mode == N::CUE_RED_ON && !feelbook_native_red_flash) ||
        (mode == N::CUE_SHAKE && !feelbook_native_shake)) return true;
    if(layer.souls_enabled&&mode!=N::CUE_RED_ON)return true; // recovery is shown by the native clip; no shared effect purge
    using namespace kja_creature_cues;Request rq{Mode(mode),vfx,0.f,0.f,0.f,0.f};
    if(mode==N::CUE_RED_ON){rq.vfx_id=vfx_ids.id[0];rq.seconds_or_range=float(ms)*.001f;}
    else if(mode==N::CUE_OPEN_ON){rq.vfx_id=vfx_ids.id[1];rq.seconds_or_range=float(ms)*.001f;}
    else if(mode==N::CUE_SHAKE)rq.seconds_or_range=float(ms)*.001f; // the layer passes the range in mm
    else if(mode==N::CUE_VFX_AT)rq.fwd_m=float(fwd_cm)*.01f;
    else if(mode==N::CUE_TREMOR){rq.fwd_m=float(fwd_cm)*.01f;rq.yaw_deg=(float(ms)-1800.f)*.1f;}
    Globals g{};if(!encode(rq,vfx_ids,g))return false;
    tn::Vm v{};if(tn::open(v)!=tn::Open::ok||!sg::globals_handlers(v))return false;
    static const char* names[7]={"KJA_CR_MODE","KJA_CR_VHI","KJA_CR_VLO","KJA_CR_MS","KJA_CR_FWD","KJA_CR_SIDE","KJA_CR_YAW"};
    const int vals[7]={g.mode,g.vhi,g.vlo,g.ms,g.fwd,g.side,g.yaw};int old[7]{};bool ok=true;
    for(int k=0;k<7;++k)sg::vm_get_number(v,names[k],old[k]);
    for(int k=0;k<7&&ok;++k)ok=sg::vm_set_number(v,names[k],vals[k]);
    char name[17]{};strcpy_s(name,layer.souls_enabled?(layer.T.g.souls04?"kja_s4_cue":"kja_sr_cue"):"kja_cr_cue");
    const bool ran=ok&&run_script_raw(v.vm,name,uint32_t(strlen(name)),id);
    for(int k=0;k<7;++k)sg::vm_set_number(v,names[k],old[k]);return ran;
}
inline bool op_sound(void*,const char* resref,kja_cr02::V3 at){
    return resref_ok(resref)&&kja_vfx_native::sound(resref,kja_vec3{at.x,at.y,at.z});
}
inline int op_add_cast(void*,int,uint32_t caster,uint32_t spell,uint32_t target){
    auto& rt=kja_enemy::runtime;const int i=rt.suppression_slot02(caster);if(i<0||rt.slot[i].cast.active)return 0;
    nat::Facts f{};if(!nat::facts(caster,f,true))return 0;
    kja_npc_core::Pending p{};p.active=true;p.caster=caster;p.target=target;p.spell=spell;p.slot=uint32_t(i);p.sequence=0; // seq 0 = bridge special
    p.epoch=rt.owner.slot[i].owner_epoch;p.cls=nat::castable_class(caster,spell);if(p.cls<0)p.cls=0; // ASSUMED: monster ability class 0
    p.t_queued=rt.ms();p.fp_at_queue=f.fp;p.window_ms=nat::window_ms(spell)+500;
    const uintptr_t c=nat::creature(caster);nat::flush_round(c);
    rt.slot[i].cast=p; // pending BEFORE the native call: L3 (cast gate) passes exactly this (caster, spell)
    const int r=nat::add_cast(caster,spell,p.cls,target,rt.s.cast_direct);
    if(r<=0){rt.slot[i].cast.active=false;if(rt.suppression_slot02(caster,c)==i&&rt.audit_suppression02(i,caster,"creature_cast_failed"))nat::flush_round(c);}
    return r;
}
#include "borhek_death_GP1110_v001.h"
#define KJA_BH02_BRIDGE 1
#include "borhek_death_GP1110_v002.h" // Client-corpse follow, owned-run clock
inline bool hold_v002=true;
inline bool op_borhek_retime(void*,uint32_t id,const char* name,uint32_t ms){
    const int i=slot_of(id);const uintptr_t gob=gob_for(id);if(i<0||!gob)return false;
    float cursor=0,length=0;
    if(cursor_raw(gob,lease[i],name,&cursor,&length)!=N::CUR_PLAYING||length<=0||cursor>=length)return false;
    // Gob's existing qualified play API receives the new speed. Preserve the current pose cursor before rendering.
    // This never changes an attack clip's sequence or phase and never restarts the gait at frame zero.
    return kja_droid_native::play(gob,name,ms,now_ms(),lease[i])&&borhek_seek(gob,lease[i],cursor);
}
inline void speed_retime(bool teardown){
    static uint32_t ids[KJA_CR_SLOTS]{},owners[KJA_CR_SLOTS]{};static float scales[KJA_CR_SLOTS]{};
    for(int i=0;i<int(KJA_CR_SLOTS);++i){const auto& x=layer.s[i];
        if(teardown||x.st==N::St::Free){ids[i]=owners[i]=0;scales[i]=1.f;continue;}
        if(ids[i]!=x.id||owners[i]!=x.owner_epoch){ids[i]=x.id;owners[i]=x.owner_epoch;scales[i]=kja_forcejka::world;continue;}
        if(scales[i]==kja_forcejka::world)continue;
        const uintptr_t gob=gob_for(x.id);float cursor=0,length=0;
        if(lease[i].active&&cursor_raw(gob,lease[i],lease[i].name,&cursor,&length)==N::CUR_PLAYING&&length>0){
            const uint32_t duration=uint32_t(double(length)*1000.0/kja_forcejka::world);
            if(op_borhek_retime(nullptr,x.id,lease[i].name,duration)&&logf)
                logf("FORCEJKA speed native_clip id=%08x clip=%s scale=%.2f cursor=%.3f",x.id,lease[i].name,double(kja_forcejka::world),double(cursor));
        }scales[i]=kja_forcejka::world;
    }
}
inline bool op_set_local(void*,uint32_t id,int index,int value){
    if(index<0||index>31||value<0||value>127)return false; // engine-faithful locals only
    return set_local_raw(id,index,value);
}
inline bool op_near(void*,uint32_t id,float range){
    nat::Facts a{},b{};auto& rt=kja_enemy::runtime;if(rt.player==KJA_ITEM_NONE||!nat::facts(id,a,false)||!nat::facts(rt.player,b,false))return false;
    const float ex=a.feet.x-b.feet.x,ey=a.feet.y-b.feet.y;return ex*ex+ey*ey<=range*range;
}
inline bool op_suppress(void*,uint32_t id){
    auto& rt=kja_enemy::runtime;
    const uintptr_t c=nat::creature(id);
    const int i=rt.suppression_slot02(id,c);
    return i>=0&&rt.audit_suppression02(i,id,"creature_queue")&&
        nat::clear_actions(c)&&nat::flush_round(c);
}
inline bool op_gates(void*){return kja_attack_gate::original&&kja_cb_gate::original&&kja_attack_gate::refuse&&kja_cb_gate::suppress;}
inline bool op_probe(void*,uint32_t id,bool* refuse,bool* suppress){
    const uintptr_t c=nat::creature(id);if(!c)return false;
    // Probe admission without exercising a veto or counting a native event.
    auto& rt=kja_enemy::runtime;
    const bool owns=rt.suppression_slot02(id,c)>=0;
    *refuse=kja_attack_gate::refuse&&owns;*suppress=kja_cb_gate::suppress&&owns;
    return true;
}
inline uint32_t op_player(void*,uint32_t* status){
    auto& rt=kja_enemy::runtime;const uint32_t m=rt.player_effects.mask;
    *status=((m&KJA_NPC_E_KNOCKDOWN)?uint32_t(KJA_CR_PS_KNOCKDOWN):0u)|(kja_stun::held(m)?uint32_t(KJA_CR_PS_HELD):0u);
    return rt.player==KJA_ITEM_NONE?0u:rt.player;
}
inline void op_log(void*,const char* s){if(logf&&logs)logf("%s",s);}


inline bool op_opposition(void*,const kja_cr_strike& st){
    auto& r=kja_enemy::runtime;const bool a=st.attacker==r.player||kja_companion_native::member(st.attacker);
    const bool b=st.target==r.player||kja_companion_native::member(st.target);
    nat::Facts f{};return kja_tame::opponents(a,b,nat::is_enemy(st.target,st.attacker)||nat::is_enemy(st.attacker,st.target))
        &&nat::facts(st.target,f,false)&&f.valid&&f.hp>0&&f.area==r.area;
}
inline void legacy_tame_targets(){
    auto& r=kja_enemy::runtime;layer.tame_override=kja_tame_native::enabled;if(!layer.tame_override)return;
    for(unsigned i=0;i<KJA_CR_SLOTS;++i){const uint32_t id=r.owner.slot[i].object_id;
        layer.tame_allied[i]=kja_tame_native::member(id);nat::Facts af{};if(!nat::facts(id,af,false)){layer.tame_targets[i]={};continue;}
        kja_tame::Target best{};float bestd=900.f;
        auto consider=[&](uint32_t target,uint32_t gen,float radius,float height,bool prefer){
            if(target==id)return;const bool ally=target==r.player||kja_companion_native::member(target);
            if(ally==layer.tame_allied[i])return;
            if(!nat::is_enemy(target,id)&&!nat::is_enemy(id,target))return;
            nat::Facts f{};if(!nat::facts(target,f,false)||!f.valid||f.hp<=0||f.area!=af.area)return;
            const float x=f.feet.x-af.feet.x,y=f.feet.y-af.feet.y,z=f.feet.z-af.feet.z,d=x*x+y*y+z*z;
            if(d>900.f||(!prefer&&d>=bestd))return;
            best={target,gen,f.feet.x,f.feet.y,f.feet.z,radius,height,true,ally,false};bestd=prefer?-1.f:d;
        };
        const auto& old=layer.tame_targets[i];
        const uint32_t pgen=layer.player_gen+(layer.player_id!=r.player?1u:0u);
        consider(r.player,pgen,.35f,1.8f,old.valid&&!old.follow&&old.id==r.player&&old.generation==pgen);
        const auto& cb=r.combat_context;
        for(unsigned j=0;j<cb.entity_count&&j<KJA_CB_ENTITIES;++j){const auto& e=cb.entities[j];
            consider(e.object_id,e.generation,e.radius,e.height,old.valid&&!old.follow&&old.id==e.object_id&&old.generation==e.generation);}
        if(!best.valid&&layer.tame_allied[i]){nat::Facts f{};if(nat::facts(r.player,f,false)&&f.valid&&f.hp>0)
            best={r.player,pgen,f.feet.x,f.feet.y,f.feet.z,.35f,1.8f,true,true,true};}
        layer.tame_targets[i]=best;
    }
}

// K2 nwscript.nss routine 316, GetAttackTarget(object), through the existing exact-EXE VM.
inline uint32_t attack_target(uint32_t id){
    tn::Vm v{};if(tn::open(v)!=tn::Open::ok)return KJA_ITEM_NONE;const int depth=tn::depth(v);uint32_t target=KJA_ITEM_NONE;
    __try{const uintptr_t h=reinterpret_cast<const uintptr_t*>(v.table)[316];
        if(h>=0x401000&&h<0x9a0000&&tn::push_object(v,id)&&tn::run(v,316,1)>=0)tn::pop_object(v,&target);}
    __except(EXCEPTION_EXECUTE_HANDLER){target=KJA_ITEM_NONE;}
    tn::restore(v,depth);return target;
}
inline void tame_targets(bool fresh){
    kja_tame::Target previous[KJA_CR_SLOTS];for(unsigned i=0;i<KJA_CR_SLOTS;++i)previous[i]=layer.tame_targets[i];
    legacy_tame_targets();if(!layer.tamefeel||!layer.tame_override)return;
    auto& r=kja_enemy::runtime;const auto& cb=r.combat_context;
    for(unsigned i=0;i<KJA_CR_SLOTS;++i){
        if(!layer.tame_allied[i])continue;const auto& x=layer.s[i];
        nat::Facts af{};if(x.st==N::St::Free||!nat::facts(x.id,af,false)||!af.valid||af.hp<=0){layer.tame_targets[i]={};continue;}
        kja_tame::Target best{};bool bt=false,ba=false;float bd=900.f;
        const auto& in=ja_copy.intents[i];const auto& prior=previous[i];
        const bool committed=fresh&&in.object_id==x.id&&in.generation==x.generation&&in.owner_epoch==x.owner_epoch
            &&kja_tamefeel::attack_committed(in.attack_state);
        for(unsigned j=0;j<cb.entity_count&&j<KJA_CB_ENTITIES;++j){const auto& e=cb.entities[j];
            if(e.object_id==x.id||kja_companion_native::member(e.object_id))continue;
            nat::Facts tf{};if(!nat::facts(e.object_id,tf,false)||!tf.valid||tf.hp<=0||tf.area!=af.area
                ||(!nat::is_enemy(e.object_id,x.id)&&!nat::is_enemy(x.id,e.object_id)))continue;
            const float dx=tf.feet.x-af.feet.x,dy=tf.feet.y-af.feet.y,dz=tf.feet.z-af.feet.z,d=dx*dx+dy*dy+dz*dz;if(d>900.f)continue;
            const bool isTroop=troop(e.object_id);
            const bool tied=best.valid&&isTroop==bt&&d==bd;
            const bool attacking=tied&&attack_target(e.object_id)==r.player;
            if(tied)ba=attack_target(best.id)==r.player;
            const bool hold=committed&&prior.valid&&!prior.follow&&prior.id==e.object_id&&prior.generation==e.generation;
            if(hold||kja_tamefeel::better(isTroop,d,attacking,e.object_id,best.valid,bt,bd,ba,best.id)){
                best={e.object_id,e.generation,tf.feet.x,tf.feet.y,tf.feet.z,e.radius,e.height,true,false,false};bt=isTroop;ba=attacking;bd=d;
                if(hold)break;
            }
        }
        if(best.valid)layer.tame_targets[i]=best; // legacy follow target remains when there are no hostiles
        else {const uint32_t pgen=layer.player_gen+(layer.player_id!=r.player?1u:0u);nat::Facts pf{};
            layer.tame_targets[i]={};if(nat::facts(r.player,pf,false)&&pf.valid&&pf.hp>0&&pf.area==af.area)
                layer.tame_targets[i]={r.player,pgen,pf.feet.x,pf.feet.y,pf.feet.z,.35f,1.8f,true,true,true};}
        const auto& t=layer.tame_targets[i];if(logf&&(t.id!=prior.id||t.generation!=prior.generation||t.follow!=prior.follow))
            logf("TAMEFEEL target beast=%08x target=%08x gen=%u troop=%d attacking_player=%d follow=%d",x.id,t.id,t.generation,int(bt),int(!t.follow&&attack_target(t.id)==r.player),int(t.follow));
    }
}
#include "epochkeep_bridge_EPOCHKEEP01_v001.inl"
#include "rancor_native_RANCOR02_v001.h"

// configure / frame --------------------------------------------------------------------------------------------
// [kja] creature02=<rows file> (relative = beside kja_bridge.ini), creature02_log=1. VFX row IDs resolved at install.
// patches/kja_creature_cues.ini [vfx] LABEL=ID.
inline void configure(const wchar_t* ini,const wchar_t* dir,void (*log)(const char*,...)){
    kja_cb_native::tank_roof_target=&tank_profile;
    kja_enemy::external_clip_owner=[](uint32_t id){return enabled&&layer.owns(id);}; // CRINT01 ownership admission
    tough01::configure(ini,log);
    feelbook_native_red_flash = GetPrivateProfileIntW(L"kja", L"feelbook_native_red_flash", 1, ini) != 0;
    feelbook_native_shake = GetPrivateProfileIntW(L"kja", L"feelbook_native_shake", 0, ini) != 0;
    layer.feelbook_hammerfall = GetPrivateProfileIntW(L"kja", L"feelbook_hammerfall", 0, ini) != 0;
    if (log) log("FEELBOOK01 native red_flash=%d shake=%d hammerfall=%d", int(feelbook_native_red_flash),
                 int(feelbook_native_shake), int(layer.feelbook_hammerfall));
    logf=log;enabled=false;wchar_t w[MAX_PATH]{};GetPrivateProfileStringW(L"kja",L"creature02",L"",w,MAX_PATH,ini);
    // The authoritative gate lives in the requested patch_config.toml, never in the renderer block or saved cvars.
    wchar_t cfg[MAX_PATH]{};swprintf_s(cfg,L"%s\\..\\patch_config.toml",dir);char cfg8[MAX_PATH*2]{};
    WideCharToMultiByte(CP_UTF8,0,cfg,-1,cfg8,sizeof cfg8,nullptr,nullptr);std::string gate_text;
    const bool gate_read=kja_cr02::load_file(cfg8,gate_text);
    souls_global=gate_read&&kja_souls01::enabled(gate_text);
    souls_arena=gate_read&&kja_souls01::arena_enabled(gate_text);
    layer.souls_enabled=souls_global||souls_arena;
    const bool rows13m=GetPrivateProfileIntW(L"kja",L"creature_rows13m",1,ini)!=0;
    if(layer.souls_enabled)wcscpy_s(w,rancor01?(r2::requested?(rows13m?L"kja_souls04_oberongrab_v002.ini":L"kja_souls04_oberongrab_v001.ini"):L"kja_souls04_rancor01_v001.ini"):L"kja_souls04_v002.ini");
    // Optional paired rows on an isolated coordinator candidate. Empty leaves the selected roster alone.
    wchar_t tank_rows[MAX_PATH]{};
    GetPrivateProfileStringW(L"kja",L"creature_tankdroid_rows",L"",tank_rows,MAX_PATH,ini);
    if(tank_rows[0]&&layer.souls_enabled&&rancor01)wcscpy_s(w,tank_rows);
    // Explicit test profile. No fallback on a missing or mismatched rows file.
    wchar_t test_rows[MAX_PATH]{};
    GetPrivateProfileStringW(L"kja",L"creatureai03_rows",L"",test_rows,MAX_PATH,ini);
    if(test_rows[0]&&layer.souls_enabled)wcsncpy_s(w,test_rows,_TRUNCATE);
    // An additive closed-game overlay selects the same table passed to both JA peers.
    // Presence selects the candidate; bad content follows the existing rows refusal path.
    wchar_t cr04[MAX_PATH]{};
    const int cr04_length=swprintf_s(cr04,L"%s\\%s",dir,L"kja_creature_rows_CREATUREAI04_v001.ini");
    if(cr04_length>0&&layer.souls_enabled&&rancor01){
        const DWORD attrs=GetFileAttributesW(cr04);
        if(attrs!=INVALID_FILE_ATTRIBUTES&&!(attrs&FILE_ATTRIBUTE_DIRECTORY))
            wcsncpy_s(w,cr04,_TRUNCATE);
    }
    logs=GetPrivateProfileIntW(L"kja",L"creature02_log",1,ini)!=0;
    if(!w[0]){if(log)log("CREATURE02 off ([kja] creature02 empty): v015 behaviour");return;}
    wchar_t path[MAX_PATH]{};if(w[1]==L':'||w[0]==L'\\'||w[0]==L'/')wcsncpy_s(path,w,_TRUNCATE);else swprintf_s(path,L"%s\\%s",dir,w);
    char a[MAX_PATH*2]{};WideCharToMultiByte(CP_UTF8,0,path,-1,a,sizeof a,nullptr,nullptr);
    std::string text,err;if(!kja_cr02::load_file(a,text)){if(log)log("CREATURE02 rows unreadable: %s (off)",a);return;}
    if(!layer.configure(text,err)){if(log)log("CREATURE02 rows refused (%s): every creature stays native/ENEMY01",err.c_str());return;}
    layer.ops.tank_ready=tank_rows[0]?op_tank_ready:nullptr;
    if(layer.T.g.klor01!=klor01){layer.enabled=false;if(log)log("KLOR01 refused: host switch/rows mismatch");return;}
    if(layer.T.g.rancor01!=rancor01){layer.enabled=false;if(log)log("RANCOR01 refused: host switch/rows mismatch");return;}
    layer.knock01=GetPrivateProfileIntW(L"kja",L"creature_knockdown01",1,ini)!=0;
    knock02=layer.knock01&&GetPrivateProfileIntW(L"kja",L"creature_knockdown02",1,ini)!=0;
    if(layer.knock01){ // The existence check stays; the bytes must also type-check
        static const wchar_t* k1[3]={L"kja_kd01_20.ncs",L"kja_kd01_25.ncs",L"kja_kd01_30.ncs"};
        static const wchar_t* k2[3]={L"kja_kd02_20.ncs",L"kja_kd02_25.ncs",L"kja_kd02_30.ncs"};
        const wchar_t* const* names=knock02?k2:k1;int pass=0;uint32_t fnv[3]{};
        for(int k=0;k<3;++k){const int r=knock_script_check(dir,names[k],log,&fnv[k]);
            if(r<0){layer.enabled=false;if(log)log("%s refused missing=%ls",knock02?"KNOCK02":"KNOCK01",names[k]);return;}pass+=r;}
        if(log)log("KNOCK02 install_check scripts=%s vm_static=%d/3 fnv=%08x,%08x,%08x route=%s",knock02?"kja_kd02_20,25,30":"kja_kd01_20,25,30",pass,
            fnv[0],fnv[1],fnv[2],pass==3?"knock":"off_fallback_rancor01_sr_knock");
        if(pass!=3){layer.knock01=false;knock02=false;} // never run a script that aborts in retail.
    }
    if(log)log("KNOCK01 config enabled=%d hold_ms=2000,2500,3000 cooldown_ms=6000 immunity_ms=1500 native=EffectKnockdown script=%s",int(layer.knock01),
        knock02?"kja_kd02":"kja_kd01");
    layer.rider_ms=rider_ms;
    if(layer.T.g.sound01!=sound01){layer.enabled=false;if(log)log("CRSOUND01 refused: host switch/rows mismatch");return;}
    layer.sound_enabled=false;for(auto& r:kja_crsound::ready)r=false;
    const bool crsound13m=GetPrivateProfileIntW(L"kja",L"crsound13m",1,ini)!=0;
    if(sound01&&crsound13m){ // A bank is live only when every file it names is installed; the others keep kjs cues
        char ready[160]{};
        for(int b=0;b<kja_crsound::kBanks;++b){const auto* bank=kja_crsound::bank_at(b);bool all=true;
            for(const char* file:bank->file){if(!file)continue;wchar_t path[MAX_PATH]{};swprintf_s(path,L"%s\\..\\Override\\%hs.wav",dir,file);
                if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES){all=false;if(log)log("CRSOUND13M bank=%s missing=%s.wav",bank->id,file);break;}}
            kja_crsound::ready[b]=all;if(all){if(ready[0])strcat_s(ready,",");strcat_s(ready,bank->id);}}
        layer.sound_enabled=ready[0]!=0;
        if(log)log("CRSOUND13M ready banks=%s enabled=%d playback=VFX01_70ba90 others=generic_kjs_cues",ready[0]?ready:"none",int(layer.sound_enabled));
    }
    else if(sound01){bool resources=true;
        for(const wchar_t* name:{L"kjac_bm_roar.wav",L"kjac_bm_tell.wav",L"kjac_bm_pain.wav",L"kjac_bm_death.wav",L"kjac_bm_idle.wav",L"kjac_dx_roar.wav",L"kjac_dx_tell.wav",L"kjac_dx_pain.wav",L"kjac_dx_death.wav",L"kjac_dx_idle.wav",L"kjac_fx_step.wav",L"kjac_fx_swing.wav",L"kjac_fx_hit.wav",L"kjac_zk_roar.wav",L"kjac_zk_tell.wav",L"kjac_zk_pain.wav",L"kjac_zk_death.wav",L"kjac_zk_idle.wav",L"kjac_rc_roar.wav",L"kjac_rc_tell.wav",L"kjac_rc_pain.wav",L"kjac_rc_death.wav",L"kjac_rc_step.wav",L"kjac_rc_swing.wav",L"kjac_rc_hit.wav",L"kjac_rc_chomp.wav",L"kjac_rc_idle1.wav",L"kjac_rc_idle2.wav",L"kjac_rc_idle3.wav",L"kjac_rc_idle4.wav",L"kjac_rc_bstart.wav",L"kjac_rc_breath.wav",L"kjac_bh_roar.wav",L"kjac_bh_tell.wav",L"kjac_bh_pain.wav",L"kjac_bh_death.wav",L"kjac_bh_idle.wav",L"kjac_bh_wall.wav"}){
            wchar_t path[MAX_PATH]{};swprintf_s(path,L"%s\\..\\Override\\%s",dir,name);
            if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES){resources=false;if(log)log("CRSOUND01 resource_missing file=%ls",name);}}
        if(!resources){layer.enabled=false;if(log)log("CRSOUND01 refused: required WAV missing");return;}
        layer.sound_enabled=resources;for(auto& r:kja_crsound::ready)r=resources;
        if(log)log("CRSOUND01 ready source_v001 enabled=%d banks=8 playback=VFX01_70ba90 templates=mute_ssf_required nydak=unbound klor=unbound",int(layer.sound_enabled));
    }

    layer.tamefeel=tamefeel&&rancor01&&kja_tame_native::enabled;
    if(log)log("TAMEFEEL config source_v001 enabled=%d player_share_pct=%d engagement_m=%.1f damage=own_k2_claw reactions=RANCOR01",
        int(layer.tamefeel),layer.T.g.tame_player_share_pct,layer.T.g.tame_engagement_m);
    if(rancor01){wchar_t stag[MAX_PATH]{};swprintf_s(stag,L"%s\\..\\Override\\kja_r1_stag.ncs",dir);
        if(GetFileAttributesW(stag)==INVALID_FILE_ATTRIBUTES){layer.enabled=false;if(log)log("RANCOR01 refused: kja_r1_stag.ncs missing");return;}}
    if(layer.T.g.souls01&&!layer.souls_enabled){layer.enabled=false;if(log)log("SOULS01 rows refused: [kja] souls01 is OFF in patch_config.toml");return;}
    if(layer.souls_enabled){
        wchar_t knock[MAX_PATH]{};swprintf_s(knock,L"%s\\..\\Override\\kja_sr_knock.ncs",dir);
        if(GetFileAttributesW(knock)==INVALID_FILE_ATTRIBUTES){layer.enabled=false;if(log)log("SOULS01 refused: namespaced knockdown script missing");return;}
    }
    wchar_t cues[MAX_PATH]{};swprintf_s(cues,L"%s\\kja_creature_cues.ini",dir);
    for(int k=0;k<kja_creature_cues::kKjaRowCount;++k){wchar_t lbl[64]{};MultiByteToWideChar(CP_UTF8,0,kja_creature_cues::kKjaRows[k].label,-1,lbl,64);
        const UINT id=GetPrivateProfileIntW(L"vfx",lbl,kja_creature_cues::kKjaRows[k].preferred_id,cues);if(id>0&&id<16384)vfx_ids.id[k]=uint16_t(id);}
    if(layer.souls_enabled){
        const UINT red=GetPrivateProfileIntW(L"vfx",L"KJA_DUR_RED_TELL",0,cues);
        if(!red||red>=16384){layer.enabled=false;if(log)log("SOULS01 refused: RED VFX label not resolved in kja_creature_cues.ini");return;}
        for(const wchar_t* resource:{L"kja_sr_cue.ncs",L"kja_s4_cue.ncs",L"kjs_red01.wav",L"kjs_atk01.wav"}){
            wchar_t resource_path[MAX_PATH]{};swprintf_s(resource_path,L"%s\\..\\Override\\%s",dir,resource);
            if(GetFileAttributesW(resource_path)==INVALID_FILE_ATTRIBUTES){layer.enabled=false;if(log)log("SOULS01 refused: required cue resource missing");return;}
        }
    }
    // CREATURE13M switches and the per-creature rider dwell (rows key rider_ms; both peers parse the same hashed rows file).
    layer.red13m=GetPrivateProfileIntW(L"kja",L"creature_red13m",1,ini)!=0;
    layer.ride13m=GetPrivateProfileIntW(L"kja",L"creature_ride13m",1,ini)!=0;
    {
        const int floor_ms=GetPrivateProfileIntW(L"kja",L"creature_buck_tell_floor_ms",1000,ini);
        layer.buck_tell_floor_ms=floor_ms<=0?0u:uint32_t(floor_ms>60000?60000:floor_ms);}
    hold_v002=GetPrivateProfileIntW(L"kja",L"borhek_hold_v002",1,ini)!=0;borhek_hold_bind();
    for(auto& m:layer.rider_row_ms)m=0;
    {char rides[192]{};
        for(const auto& sec:kja_cr02::parse_ini(text)){if(sec.name.rfind("creature.",0)!=0)continue;
            const int ci=layer.T.find_creature(sec.name.substr(9));const char* v=sec.get("rider_ms");float f=0;
            if(ci<0||ci>=64||!v||!kja_cr02::num(v,f)||f<1000.f||f>60000.f)continue;
            layer.rider_row_ms[ci]=uint32_t(f);char one[40];_snprintf_s(one,_TRUNCATE,"%s%s:%u",rides[0]?",":"",sec.name.c_str()+9,unsigned(f));strcat_s(rides,one);}
        if(log)log("CREATURE13M config red13m=%d ride13m=%d rows13m=%d hold_v002=%d knock02=%d rider_rows=%s default_rider_ms=%u buck_tell_floor_ms=%u red_capture=1 delivery=v002",int(layer.red13m),
            int(layer.ride13m),int(rows13m),int(hold_v002),int(knock02),rides[0]?rides:"none",unsigned(rider_ms),unsigned(layer.buck_tell_floor_ms));}
    N::Ops& o=layer.ops;o.ctx=nullptr;o.facts=op_facts;o.identity=op_identity;o.length=op_length;o.play=op_play;o.stop=op_stop;
    o.cursor=op_cursor;o.creature_item=op_item;o.roll=op_roll;o.effect=op_effect;o.cue=op_cue;o.sound=op_sound;o.add_cast=op_add_cast;
    o.set_local=op_set_local;o.near_player=op_near;o.suppress_native=op_suppress;o.gates_installed=op_gates;o.gate_probe=op_probe;
    o.knock=knock02?op_knock02:op_knock01;
    o.red_roll=op_red_roll;o.red_effect=op_red_effect;o.opposition=op_opposition;o.present_death=hold_v002?borhek_death2:borhek_death;o.retime_loop=op_borhek_retime;o.stagger=op_stagger;
    o.toughness=tough01::apply;
    o.player=op_player;o.log=op_log;o.above_floor=op_above_floor;
    o.seed_pose=epochkeep_seed;layer.epochkeep01=epochkeep01;
    kja_enemy::runtime.epochkeep01_queue=epochkeep_queue;
    enabled=layer.enabled;r2::configure(text);
    if (enabled && layer.souls_enabled && rancor01) cr05_read_candidate(dir, text);
    kja_groundclip13q::creature_support=pt1_ground;
    if(log)log("CREATURE02 config v001 rows=%s creatures=%zu attacks=%zu hash=%08x enabled=%d damage_disabled=%d phase_qualified=%d ichor_spell=%u red_vfx=%u open_vfx=%u",
        a,layer.T.cr.size(),layer.T.at.size(),layer.T.hash,int(enabled),int(layer.T.g.damage_disabled),int(layer.T.g.phase_qualified),
        unsigned(layer.T.g.ichor_spell),unsigned(vfx_ids.id[0]),unsigned(vfx_ids.id[1]));
}
// Once per KjaFrame on the game thread, after kja_enemy::runtime.tick (H-K2-4). ENEMY01 owns the slot; this layer only
// attaches to ENEMY01-owned creatures whose identity matches a creature row, and releases (tokens + cues first) when
// ENEMY01 lets go, the epoch changes, the creature dies/leaves/stops being hostile, or the game loads.
// everywhere else): the first ARM load after the process starts opens the window; when it closes the original rel32 goes back at all
// 7 sites, so every later load takes the stock call.
// loads (load menu, quick load) or a NEW GAME starts, the load screen shows the key art (texture load_ka57ld_v001); travel keeps the
// per-module pictures. CClientExoApp::SetLoadingScreenImage 0x00740540 (thiscall, const CExoString& module, ret 4) picks the picture
// by module name (row label, else load_<module>, else 'DEFAULT'); 7 of its 10 call sites are rewritten (rel32 only, all-or-none, 11
// bytes checked each) to pass "ka57ld_v001": ARM sites always (and open a window), KEEP sites only inside the window (no switch
// mid-load). The window closes when loading was seen and ended, or after 120 s. [kja] keyart57b=1 (0 = nothing rewritten).

struct Ka57Str{char* c;uint32_t len;}; // CExoString {char*, length}
inline char ka57_text[]="ka57ld_v001";inline Ka57Str ka57_name{ka57_text,11};
struct Ka57Site{uintptr_t call;bool arms;const char* what;uint8_t before[6];};
inline const Ka57Site ka57_sites[7]={
    {0x853cbe,true,"save",{0x00,0x00,0x50,0x8b,0x4d,0xf0}}, // CSWGuiSaveLoad::LoadGame
    {0x853ebf,true,"save",{0x00,0x00,0x52,0x8b,0x4d,0xf0}}, // CSWGuiSaveLoad::LoadGame
    {0x854206,true,"save",{0x00,0x00,0x51,0x8b,0x4d,0xc4}}, // CSWGuiSaveLoad::LoadGame
    {0x7d12c3,true,"quick",{0x00,0x00,0x52,0x8b,0x4d,0xd4}}, // CGuiInGame::DoQuickLoad
    {0x8fb087,true,"new",{0x00,0x00,0x52,0x8b,0x4d,0xe8}}, // CSWGuiClassSelection::StartNewGame
    {0x534731,false,"loader",{0x8b,0x8d,0xd4,0xfe,0xff,0xff}}, // CServerExoAppInternal::ProcessLoaderState
    {0x7f3593,false,"area",{0x8b,0x8d,0x34,0xff,0xff,0xff}}}; // CSWCModule::CreateWorldCamera
inline bool ka57_on=true,ka57_installed=false,ka57_armed=false,ka57_seen_loading=false,ka57_spent=false,ka57_restored=false;inline uint64_t ka57_until=0;
inline uint32_t ka57_original[7]{};inline bool ka57_kept[7]{};inline uintptr_t ka57_target=0x740540;
extern "C" inline const void* __cdecl kja_keyart57b_pick(uintptr_t ret,const void* module){
    auto& rt=kja_enemy::runtime;
    for(int i=0;i<7;++i){
        const Ka57Site& s=ka57_sites[i];if(ret!=s.call+5)continue;
        if(s.arms){
            if(ka57_armed)return &ka57_name; // Same startup window (one load can pass two LoadGame sites)
            if(ka57_spent){if(rt.log)rt.log("KEYART57B v002 stock load=%s site=%08x",s.what,unsigned(s.call));return module;}
            ka57_spent=true;ka57_armed=true;ka57_seen_loading=false;ka57_until=GetTickCount64()+120000;for(bool& k:ka57_kept)k=false;
            if(rt.log)rt.log("KEYART57B v002 startup load=%s site=%08x image=load_ka57ld_v001",s.what,unsigned(s.call));return &ka57_name;}
        if(!ka57_armed)return module;
        if(!ka57_kept[i]){ka57_kept[i]=true;if(rt.log)rt.log("KEYART57B keep site=%s",s.what);}
        return &ka57_name;
    }
    return module;
}
// Entry: ECX = client app, [esp] = return (site+5), [esp+4] = const CExoString* module. The picked string replaces the argument.
// then a tail jump to 0x00740540 with the caller's frame untouched (it returns to the site with ret 4).
__declspec(naked) inline void ka57_thunk(){
    __asm{
        push ecx
        push dword ptr [esp+8] // module (after push ecx: [esp+4]=ret, [esp+8]=module)
        push dword ptr [esp+8] // ret (after the previous push: [esp+8]=ret)
        call kja_keyart57b_pick
        add esp,8
        pop ecx
        mov dword ptr [esp+4],eax
        jmp dword ptr [ka57_target]
    }
}
inline bool ka57_site_ok(const Ka57Site& s){
    const uint8_t* p=reinterpret_cast<const uint8_t*>(s.call);
    if(memcmp(p-6,s.before,6)||p[0]!=0xe8)return false;
    int32_t rel=0;memcpy(&rel,p+1,4);return s.call+5+uint32_t(rel)==0x740540u;
}
inline bool ka57_write(uintptr_t call,uint32_t rel){
    DWORD old=0;if(!VirtualProtect(reinterpret_cast<void*>(call+1),4,PAGE_EXECUTE_READWRITE,&old))return false;
    memcpy(reinterpret_cast<void*>(call+1),&rel,4);
    DWORD ignored=0;VirtualProtect(reinterpret_cast<void*>(call+1),4,old,&ignored);
    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(call+1),4);return true;
}
inline bool keyart57b_install(){
    if(ka57_installed)return true;
    __try{for(const Ka57Site& s:ka57_sites)if(!ka57_site_ok(s))return false;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
    for(int i=0;i<7;++i){
        memcpy(&ka57_original[i],reinterpret_cast<void*>(ka57_sites[i].call+1),4);
        const uint32_t rel=uint32_t(reinterpret_cast<uintptr_t>(&ka57_thunk)-(ka57_sites[i].call+5));
        if(!ka57_write(ka57_sites[i].call,rel)){for(int j=0;j<i;++j)ka57_write(ka57_sites[j].call,ka57_original[j]);return false;}
    }
    return ka57_installed=true;
}
inline void keyart57b_tick(bool loading){
    if(!ka57_armed)return;
    if(loading){ka57_seen_loading=true;return;}
    const bool timeout=GetTickCount64()>ka57_until;if(!ka57_seen_loading&&!timeout)return;
    ka57_armed=false;auto& rt=kja_enemy::runtime;
    if(rt.log)rt.log("KEYART57B window closed why=%s",ka57_seen_loading?"area_live":"timeout");
    // The startup load is over - every later load gets the stock call (original rel32 back at all 7 sites; this runs in the
    // bridge frame on the host frame path, the thread that executes these load sites).
    bool ok=true;for(int i=0;i<7;++i)ok=ka57_write(ka57_sites[i].call,ka57_original[i])&&ok;
    ka57_restored=ok;if(rt.log)rt.log("KEYART57B v002 restored sites=7 ok=%d",int(ok));
}
inline void frame(bool paused,bool loading,uint64_t qpc,uint64_t freq,uint32_t host_epoch,uint32_t area){
    keyart57b_tick(loading);
    if(!enabled||faulted){r2::frame(paused,false,qpc,freq);return;}++frames;
    const double dt_ms=last_qpc&&freq&&qpc>last_qpc?double(qpc-last_qpc)*1000.0/double(freq):0.0;last_qpc=qpc;
    if(!mapping.open()){if(!(++map_failures%600)&&logf)logf("CREATURE02 mapping unavailable");r2::frame(paused,false,qpc,freq);return;}
    auto& rt=kja_enemy::runtime;
    _snprintf_s(layer.arena,sizeof layer.arena,_TRUNCATE,"%.32s",output.module_name);
    layer.souls_enabled=kja_souls01::allowed(souls_global,souls_arena,layer.arena);
    const bool scope_off=layer.T.g.souls01&&!layer.souls_enabled;
    if(epochkeep01){
        host_epoch=epochkeep_begin(paused,loading||scope_off,host_epoch,area);
        paused=paused||!epochkeep_scope.valid;
    }
    bool fresh=false;
    if(kja_cr_win::read(mapping.data->ja,ja_copy))fresh=kja_cr_win::fresh(ja_copy.qpc,qpc,freq)&&ja_copy.producer_session!=0;else ++torn;
    if (!paused && !loading && !scope_off && area && rt.live()) cr05_select_rows(fresh);
    layer.paused=paused||loading; // Release cannot emit a death cue during the entering pause/load frame
    if(loading||!rt.live()||scope_off){if(!epochkeep01)layer.release_all(scope_off?"souls02a_arena_scope_off":loading?"loading":"enemy01_off");}
    else if(!epochkeep01||epochkeep_scope.valid)for(int i=0;i<int(KJA_CR_SLOTS);++i){const auto& os=rt.owner.slot[i];N::Slot& x=layer.s[i];
        const bool active=rt.suppression_slot02(os.object_id)==i;
        const bool owned=active||os.state==KJA_NPC_HOLD;
        if(x.st!=N::St::Free&&(!owned||os.object_id!=x.id||os.owner_epoch!=x.owner_epoch)){layer.release(i,"enemy01");lease[i]=kja_droid_native::Clip{};}
        if(x.st==N::St::Free&&active&&refused_epoch[i]!=os.owner_epoch){
            if(!layer.attach(i,os.object_id,os.generation,os.owner_epoch))refused_epoch[i]=os.owner_epoch;
            else{ // Hand off the old clip lease BEFORE Layer::ladder starts a creature clip.
                if(kja_enemy::testfix12l_diagnostics&&logf)logf("TESTFIX12L creature_owner id=%08x profile=%s npc_carrier=%s controller=CREATURE02",os.object_id,layer.T.cr[size_t(layer.s[i].cr)].id.c_str(),rt.slot[i].grant.npc_type);
                auto& prior=rt.slot[i];if(prior.native_clip.active){
                    if(!kja_droid_native::stop(gob_for(os.object_id),prior.native_clip)&&logf)logf("CREATURE02 prior clip already replaced id=%08x",os.object_id);
                    prior.native_clip=kja_droid_native::Clip{};
                }prior.native_firing=false;
            }}} // unknown = ENEMY01/native
    tame_targets(fresh);
    if(hold_v002)borhek_corpse_frame2(loading,scope_off,area); // Every frame, its own run cursor is the clock
    else borhek_corpse_frame(loading||!rt.live()||scope_off,paused,dt_ms,host_epoch,area);
    layer.frame(&ja_copy,fresh,dt_ms,paused||loading,qpc,freq,host_epoch,area);
    speed_retime(loading||!rt.live()||scope_off);
    r2::frame(paused,r2::control_ok&&!loading&&rt.live()&&!scope_off,qpc,freq);
    epochkeep_publish();
    kja_cr_win::write(mapping.data->k2,layer.out);
    if(logs&&logf&&!(frames%1800)){const N::Counters& n=layer.n;
        logf("CREATURE02 status rolls=%u dry=%u tempo=%u rejects=%u plays=%u refused_clips=%u cues=%u sounds=%u casts=%u specials_refused=%u "
            "effects=%u attaches=%u releases=%u arm_refused=%u token_refunds=%u lost=%u rows_refused=%u torn=%u seh=%u spawn_refused=%u identity_refused=%u",n.rolls,n.dry,n.tempo,
            n.rejects,n.plays,n.refused_clips,n.cues,n.sounds,n.casts,n.specials_refused,n.effects,n.attaches,n.releases,n.arm_refused,
            n.token_refunds,n.lost_strikes,n.rows_refused,torn,seh,n.spawn_refused,n.identity_refused);}
}
inline void souls_observe(const kja_ja_block& j,bool fresh){layer.souls_target_flags=j.flags;layer.souls_target_fresh=fresh;}
// Exact K2 walkmesh, scoped to a live owned grounded rancor.
// Nine bounded queries once per object/position/frame; no new native addresses or combat calls.
inline bool pt1_ground(uint32_t id,kja_vec3& feet){
    const int i=layer.slot_of(id);if(i<0||layer.paused||faulted||!enabled)return false;
    const auto& x=layer.s[i];const auto& rt=kja_enemy::runtime;
    if(x.st!=N::St::Armed||x.cr<0||layer.T.cr[size_t(x.cr)].profile!=KJA_CR_P_RANCOR||
       (x.status&KJA_CR_ST_FREEZE)||r2::busy(id)||!rt.peer_fresh||!rt.slot[i].active_echo||
       !(rt.slot[i].status.flags&KJA_NPC_S_GROUND)||
       rt.owner.slot[i].object_id!=id||rt.owner.slot[i].generation!=x.generation||
       rt.owner.slot[i].owner_epoch!=x.owner_epoch)return false;
    struct Memo {uint32_t id=0,gen=0,epoch=0;uint64_t frame=0;float x=0,y=0,z=0,spread=0;bool ok=false;};
    static Memo memo[KJA_CR_SLOTS];auto& m=memo[i];
    if(m.id!=id||m.gen!=x.generation||m.epoch!=x.owner_epoch||m.frame!=frames||
       std::fabs(m.x-feet.x)>.001f||std::fabs(m.y-feet.y)>.001f){
        m=Memo{};m.id=id;m.gen=x.generation;m.epoch=x.owner_epoch;m.frame=frames;m.x=feet.x;m.y=feet.y;
        auto probe=[&](float px,float py,float hint,float& floor){return nat::walk_height(id,{px,py,hint},floor);};
        m.ok=kja_pt1cr::footprint(feet.x,feet.y,feet.z,layer.T.cr[size_t(x.cr)].hull_r,probe,m.z,m.spread);
        static uint32_t logged[KJA_CR_SLOTS]{};static uint64_t next[KJA_CR_SLOTS]{};
        if(logf&&(logged[i]!=id||frames>=next[i])){logged[i]=id;next[i]=frames+300;
            logf("PT1CREATURE01 ground id=%08x valid=%d z=%.3f support=%.3f spread=%.3f samples=9",
                 id,int(m.ok),double(feet.z),double(m.z),double(m.spread));}
    }
    if(!m.ok||std::fabs(m.z-feet.z)>.5f)return false;
    const bool changed=std::fabs(m.z-feet.z)>.0001f;feet.z=m.z;return changed;
}
inline bool owns(uint32_t id){return enabled&&layer.owns(id);}
} // namespace kja_cr02_bridge
