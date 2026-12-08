#pragma once
//  GPL-2.0-only. Shared inside the SP game/cgame DLL, not the engine DLL.
#include "kja_blaster02_BLASTER02_v002.h"
#include "kja_mapping.h"
#include "../game/g_local.h"
#include "../cgame/cg_local.h"
namespace kja_blaster02_ja {
extern kja_blaster02::Frames frames;
extern kja_blaster02::Hands hands;
extern bool fire_context;extern unsigned shot_hand;
inline int weapon(kja_blaster02::CacheClass c){switch(c){
    case kja_blaster02::pistol:return WP_BLASTER_PISTOL;
    case kja_blaster02::rifle:return WP_BLASTER;
    case kja_blaster02::repeater:return WP_REPEATER;
    case kja_blaster02::disruptor:return WP_DISRUPTOR;
    case kja_blaster02::legacy_rocket:return WP_ROCKET_LAUNCHER;
    default:return WP_THERMAL;}}
inline void register_items(){
    for(auto c:kja_blaster02::precache)RegisterItem(FindItemForWeapon(static_cast<weapon_t>(weapon(c))));
}
inline void cache_weapon(int w){if(w>WP_NONE&&w<WP_NUM_WEAPONS){
    RegisterItem(FindItemForWeapon(static_cast<weapon_t>(w)));CG_RegisterWeapon(w);}}
inline void cache_all(){
    for(auto c:kja_blaster02::precache)cache_weapon(weapon(c));
    gi.Printf("BLASTER02 precache side=ja classes=6 complete=1\n");
}
inline void frame(){
    if(!gi.cvar("kja_enable","0",0)->integer){frames={};return;}
    kja_blaster02::Sample s;const double now=double(kja::now())/double(kja::frequency());
    if(frames.step(now,s))gi.Printf("BLASTER02 slow_frame side=ja ms=%.2f phase=%s weapon=%u suppressed=%u over100=%u\n",
        s.ms,kja_blaster02::phase_name(s.phase),s.weapon,s.suppressed,s.over100);
}
}
