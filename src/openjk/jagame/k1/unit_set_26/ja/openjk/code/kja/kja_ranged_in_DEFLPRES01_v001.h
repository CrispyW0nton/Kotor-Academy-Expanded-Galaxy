// GPL-2.0-only. DEFLPRES01 (M1 offline combat-gaps lane, 2026-10-06): presentation only, default off.
#pragma once
// K2's own roll on an INCOMING ranged contact against the player can return DEFLECT (8) or REFLECT (9) through the
// player's native Deflect skill (live: v008 live.log r9 x52, r8 x16 on the player). JA had already let that bolt through
// (BLASTER01's percentage gate failed), so the player's body showed nothing while K2 swallowed the damage. Director
// round 1 (PROGRAM.md "Blocking and deflection"): K2's rolls decide deflect and "JA plays the matching animation".
// With kja_ranged_in_parry 1 the player plays JKA's stock projectile block when the blade is lit and the body is free.
// Unchanged: outcomes, damage, K2's native reflect, BLASTER01's percentage gate (Tier C2 / DEFL01 stays a director
// decision), and a busy body (swing, cast, force channel, held torso clip, throw) is never overridden (CASTGUARD rule).
// No JA game types here so the plan is unit-testable on its own (k2/v004/tests_DEFLPRES01_v001.cpp).
namespace kja_deflpres {
enum Plan { None=0, Parry=1, Busy=2, Unlit=3, Off=4 };
constexpr unsigned kDeflect=8u, kReflect=9u; // kja_cb_native_result KJA_CB_DEFLECT / KJA_CB_REFLECT
inline bool k2_deflect(unsigned result){return result==kDeflect||result==kReflect;}
// rolled: verdict status ROLLED; incoming: the pending record is an NPC->player contact; target_is_player: verdict
// target equals the current K2 player id (the controlled character after a Tab).
inline Plan plan(bool rolled,bool incoming,bool target_is_player,unsigned result,bool enabled,bool lit,bool free){
    if(!rolled||!incoming||!target_is_player||!k2_deflect(result))return None;
    if(!enabled)return Off;
    if(!lit)return Unlit;
    if(!free)return Busy;
    return Parry;
}
inline const char* name(Plan p){
    switch(p){case Parry:return "parry";case Busy:return "busy";case Unlit:return "unlit";case Off:return "off";
    default:return "none";}
}
}
