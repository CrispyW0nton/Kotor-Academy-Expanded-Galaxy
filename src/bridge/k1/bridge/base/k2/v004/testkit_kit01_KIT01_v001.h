// KIT01 v001 (c007 fixes, FIX_PLAN_c007 section 9 / F8; Claude worker 2026-10-06). TEST ONLY: armed only when TESTKIT01
// is armed ([kja] testkit_vk, default 0 = off). Fills the plan's gaps on top of TESTKIT01 v001:
//  1. One-press semantics. The kit counts as "already given" when the stealth field generator (tag a_belt_03) is possessed
//     or a Stealth_Unit (baseitems row 88, itemtype 44) sits in the belt slot. Then nothing is granted or topped up and the
//     director gets "already given".
//  2. Decision S1 (default yes): after a first grant, +1 Stealth rank (skills.2da row 2, untrained=0) only when the base
//     rank is 0. [kja] testkit_stealth_rank=0 disables it.
//  3. Director-facing K2 messages through K2's own SendMessageToPC (native feedback, no TLK) for the grant, "already
//     given" and the refusals the director can act on (dialogue/cutscene, menu, pause, Classic, droid). Refusals that leave
//     the VM unusable (busy, unqualified) are logged only. [kja] testkit_messages=0 keeps everything in the bridge log.
// Native: NWScript action handlers called exactly the TESTKIT01 way (push args in reverse declaration order through the
// CVirtualMachine stack API, table[id](cmds,id,argc), pop the return, restore the stack size). Handlers (vm_actions_v001.tsv,
// live_exe_first8_match=True; analysed engine analysis; tools/check_kit01_abi_v001.py proves the bytes):
//   374 SendMessageToPC(object oPlayer, string szMessage)               0x00690A90: pops object, string; void
//   869 AdjustCreatureSkills(object oObject, int nSkill, int nAmount)   0x00686EE0: pops object, int, int; creature (type 5)
//       only: CSWSCreatureStats::SetSkillRank(skill, GetSkillRank(skill,0,1)+amount); void
//   870 GetSkillRankBase(int nSkill, object oObject)                    0x00687FE0 (shared with 315; id 0x366 -> base rank):
//       pops int, object; pushes int (-1 for a non-creature)
//   CVirtualMachine::StackPopInteger 0x006FD9A0 (thiscall, ret 4)
// Each table slot must still hold the stock handler (qualified()) or messages and the rank add are skipped; the TESTKIT01
// grant itself keeps its own qualification.
#pragma once
#include "testkit_core_TESTKIT01_v001.h"
#include "testkit_native_TESTKIT01_v001.h"
#include <cstdio>
#include <string>

namespace kja_kit01 {
constexpr int skill_stealth=2;          // skills.2da row 2 Stealth
constexpr int base_stealth_unit=88;     // baseitems.2da row 88 Stealth_Unit (itemtype 44, belt slot)
constexpr const char* belt_tag="a_belt_03";
constexpr size_t max_message=255;
struct Config { bool stealth_rank=true; bool messages=true; };

// belt_slot_base: base item of the item in the belt slot, -1 when the slot is empty or unreadable.
inline bool already_given(bool belt_possessed,int belt_slot_base){return belt_possessed||belt_slot_base==base_stealth_unit;}
// S1: exactly one rank, and only from 0. A negative (unreadable / non-creature) rank never adds.
inline int stealth_ranks_to_add(bool enabled,int base_rank){return enabled&&base_rank==0?1:0;}
// Refusals the director can act on get an in-game message; the others are bridge-log only (no VM access).
inline bool tell(kja_testkit::Refusal r){
    using R=kja_testkit::Refusal;
    return r==R::dialogue||r==R::menu||r==R::paused||r==R::classic||r==R::droid;
}
// TESTKIT01 folds bridge pause / Classic hand-back reasons (host.scripted_reason) into Refusal::dialogue. Pick the text the
// player can act on: a real dialogue/cutscene (scene) keeps "dialogue".
inline kja_testkit::Refusal message_reason(kja_testkit::Refusal r,bool scene,bool paused,bool classic){
    using R=kja_testkit::Refusal;
    if(r!=R::dialogue||scene)return r;
    if(paused)return R::paused;
    if(classic)return R::classic;
    return r;
}
inline std::string key_label(unsigned vk){
    if(vk>=0x70&&vk<=0x7B){char b[8];std::snprintf(b,sizeof b,"F%u",vk-0x6F);return b;}
    return "the kit key";
}
inline std::string refusal_text(kja_testkit::Refusal r,unsigned vk){
    using R=kja_testkit::Refusal;const std::string k=key_label(vk);
    switch(r){
    case R::dialogue:return "Kotor Academy test kit: not during dialogue or cutscenes. Press "+k+" again when it ends.";
    case R::menu:return "Kotor Academy test kit: close the menu first, then press "+k+" again.";
    case R::paused:return "Kotor Academy test kit: unpause first, then press "+k+" again.";
    case R::classic:return "Kotor Academy test kit: only in JKA mode (Live Combat on). Press "+k+" again there.";
    case R::droid:return "Kotor Academy test kit: not while controlling a droid.";
    default:return "";
    }
}
inline const char* already_text(){return "Kotor Academy test kit: already given (the stealth field generator is in your inventory or Belt slot).";}
// granted = CreateItemOnObject calls that returned an item; present = rows already held; faults = rows that failed.
inline std::string grant_text(unsigned granted,unsigned present,unsigned faults,int ranks_added){
    std::string s;
    if(faults)s="Kotor Academy test kit: incomplete ("+std::to_string(faults)+" item failed; see the bridge log).";
    else if(!granted)s="Kotor Academy test kit: nothing to add, you already carry every item.";
    else s="Kotor Academy test kit given: stealth field generator, 2 energy shields, 5 medpacs, stims and clothing are in your inventory.";
    if(!faults&&(granted||present))s+=" Equip the generator in the Belt slot; press G out of combat to stealth.";
    if(ranks_added>0)s+=" Stealth +1 rank (test character).";
    if(s.size()>max_message)s.resize(max_message);
    return s;
}
} // namespace kja_kit01

namespace kja_kit01_native {
namespace tn=kja_testkit_native;
constexpr int id_message=374,id_adjust_skills=869,id_rank_base=870;
constexpr uintptr_t stock_message=0x690a90,stock_adjust_skills=0x686ee0,stock_rank=0x687fe0;
constexpr uintptr_t pop_int_fn=0x6fd9a0;

inline bool qualified(const tn::Vm& v){
    __try{
        if(!v.table)return false;
        const uintptr_t* t=reinterpret_cast<const uintptr_t*>(v.table);
        return t[id_message]==stock_message&&t[id_adjust_skills]==stock_adjust_skills&&t[id_rank_base]==stock_rank;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool pop_int(const tn::Vm& v,int* x){return reinterpret_cast<int(__thiscall*)(uintptr_t,int*)>(pop_int_fn)(v.vm,x)!=0;}
// Copies at most 255 characters; non-ASCII bytes become '?'.
inline void copy_text(char (&buf)[kja_kit01::max_message+1],const char* s,tn::ExoStr& e){
    size_t n=0;for(;s&&s[n]&&n<kja_kit01::max_message;++n){const unsigned char c=static_cast<unsigned char>(s[n]);buf[n]=c<128?char(c):'?';}
    buf[n]=0;e.c=buf;e.len=uint32_t(n);
}
inline bool message(const tn::Vm& v,uint32_t player,const char* text){
    char buf[kja_kit01::max_message+1];tn::ExoStr s{};copy_text(buf,text,s);
    const int size=tn::depth(v);bool ok=false;
    __try{
        // Pop order = declaration order: oPlayer first, so it is pushed last.
        if(tn::push_string(v,&s)&&tn::push_object(v,player)&&tn::run(v,id_message,2)>=0)ok=true;
    }__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    tn::restore(v,size);
    return ok;
}
inline bool rank_base(const tn::Vm& v,int skill,uint32_t creature,int& rank){
    rank=-1;const int size=tn::depth(v);bool ok=false;
    __try{
        if(tn::push_object(v,creature)&&tn::push_int(v,skill)&&tn::run(v,id_rank_base,2)>=0&&pop_int(v,&rank))ok=true;
    }__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    tn::restore(v,size);
    return ok;
}
inline bool adjust_skill(const tn::Vm& v,uint32_t creature,int skill,int amount){
    const int size=tn::depth(v);bool ok=false;
    __try{
        if(tn::push_int(v,amount)&&tn::push_int(v,skill)&&tn::push_object(v,creature)&&tn::run(v,id_adjust_skills,3)>=0)ok=true;
    }__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    tn::restore(v,size);
    return ok;
}
} // namespace kja_kit01_native
