#pragma once
// SCREAMANIM13O v001 (Claude lane, 2026-11-15). Director, Nov 15 (13n session): "I'd also like for the force scream animation to
// play in jka mode".
// Cause (13n live log): the player cast Master Force Scream (spells.2da 161) four times in JKA mode; every cast logged
//   "CASTOBS01 event=state ... spell=161 ... phase=ended reason=unsupported" (CASTOBS01 serves only Lightning castout* and the
//   saber throw clips) and RAGEANIM01 stayed silent because its player trigger accepts Wookiee Rage 271-273 only. So the JA pose
//   stream kept writing the whole visible K2 body at blend 1 and K2's own cast animation never showed.
// K2 facts:
//   spells.2da 159/160/161 FORCE_POWER_FORCE_SCREAM / _IMPROVED_ / _MASTER_: castanim "fury" (the same string as Wookiee Rage
//   271-273 and Force Fury 164-166), conjanim "hand", conjtime 170, casttime 1330, casthandvisual v_con_dark, castsound v_useforce,
//   impact m_imp_fpaligned. CSWSCreature::AIActionCastSpell 0x005B96F0 sets SetAnimationState (server vtable +0x7C) 0x28AE for
//   castanim index 10 (spell +0xB2) with no spell-id special case; CSWCAnimBase::ResolveAnimationRow 0x00863650 maps 0x28AE to
//   animations.2da 461 "forcerage" (Perform_Force_Rage, fire-and-forget). That chain is in-game proven by RAGEANIM01 (Nov 9:
//   "RAGEANIM01 start actor=7fffffff player spell=271 state=28ae row=461 name=forcerage"). Every humanoid PC body inherits
//   forcerage (1.6667 s, no events) from S_Male02 (13n body PMBOM -> S_Female02 -> S_Male02).
// Fix: the RAGEANIM01 player half also accepts Force Scream 159-161 (server state 0x28AE + a cast action of that row at the head of
//   the player's server action queue), so K2's own forcerage plays on the visible K2 body in third person with RAGEANIM01's
//   crossfade (rage_anim_in_ms / rage_anim_out_ms), JA input hold and root-yaw latch. First person is unchanged (RAGEANIM01
//   refuses first_person). K2 keeps the whole cast: rolls, saves, damage, FP, the v_useforce sound, the v_con_dark hand visual
//   (FORCEFX01 still pins the handconjure socket on the final composed pose) and the m_imp_fpaligned impact.
//   Force Fury 164-166 keeps JA's FP_RAGE presentation. NPCs: unowned (native) NPCs already play K2's forcerage themselves; ENEMY01-
//   owned NPCs never cast Force Scream (L3 refuses their native casts; JA requests map Scream nowhere: FP02 route K2Only, gesture_map
//   grip:29 only), so the NPC side needs no change.
// [kja] scream_anim=0 restores 13n exactly (RAGEANIM01 accepts 271-273 only again). Needs rage_anim=1 (the RAGEANIM01 master switch).
// Included from rage_present_RAGEANIM01_v001.h (native half, game thread only).
#include <cstdint>
#include <windows.h>

namespace kja_screamanim {
inline bool enabled=true;
inline uint64_t starts=0;
inline bool scream_spell(uint32_t s){return s>=159u&&s<=161u;} // spells.2da FORCE_POWER_FORCE_SCREAM / IMPROVED_ / MASTER_
inline bool accepts(uint32_t s){return enabled&&scream_spell(s);}
inline void configure(const wchar_t* ini,void (*diag)(const char*,...),bool rage_anim){
    enabled=GetPrivateProfileIntW(L"kja",L"scream_anim",1,ini)!=0;
    if(diag)diag("SCREAMANIM13O v001 config scream_anim=%d rage_anim=%d rows=159,160,161 castanim=fury state=0x28AE clip=forcerage "
        "(player body in JKA mode, third person; first person unchanged; via RAGEANIM01)",int(enabled),int(rage_anim));
}
// One line per presented Force Scream (RAGEANIM01::start succeeded on the player body).
inline void started(void (*diag)(const char*,...),uint32_t actor,uint32_t spell,unsigned row,const char* clip,const char* model,float length){
    ++starts;
    if(diag)diag("SCREAMANIM13O start actor=%08x spell=%u row=%u clip=%s model=%s length=%.3f count=%llu (K2 Force Scream cast: native "
        "forcerage on the K2 body)",actor,spell,row,clip,model,double(length),static_cast<unsigned long long>(starts));
}
} // namespace kja_screamanim
