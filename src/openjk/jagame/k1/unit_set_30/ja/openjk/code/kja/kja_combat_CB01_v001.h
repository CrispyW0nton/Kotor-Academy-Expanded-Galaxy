// GPL-2.0-only. Include after g_local.h.
#pragma once
#include "../../../../protocol/kja_combat_CB01_v001.h"
void KJA_CombatFrame(const kja_k2_block& input,float scale);
void KJA_CombatClose();
bool KJA_CombatPlayerDead();
void KJA_CombatInput(gentity_t* ent,const usercmd_t* cmd);
bool KJA_CombatFeedbackOwnsImpact(gentity_t* target);
bool KJA_CombatProxy(gentity_t* ent);
// Action target predicate for in-hand, native throw and native Force lanes.
bool KJA_CombatArmedTransformTarget(gentity_t* attacker,gentity_t* target);
bool KJA_CombatDamage(gentity_t* target,gentity_t* attacker,const vec3_t point,
    int damage,int flags,int mod,int hitLoc,int hand=0,gentity_t* missile=nullptr,int blade=0);
void KJA_CombatBlock(gentity_t* defender,gentity_t* attacker,const vec3_t point,int hand);
void KJA_CombatShot(gentity_t* missile,gentity_t* owner);

void KJA_CombatTraceBegin();
bool KJA_CombatTraceProxyOnly();
void KJA_CombatHitSound();
