//  GPL-2.0-only. Include after g_local.h.
#pragma once
#include "kja_protocol.h"
void KJA_ForceFrame(const kja_k2_block& input,usercmd_t* cmd,float units_per_metre);
void KJA_ForcePublish();
void KJA_ForceClose();
bool KJA_ForceManaged(gentity_t* self);
bool KJA_ForceAllowed(gentity_t* self,int power);
void KJA_ForceStarted(gentity_t* self,int power);
bool KJA_ForceTarget(gentity_t* self,gentity_t* target,int power);
bool KJA_ForceNoDamage(gentity_t* target,gentity_t* attacker);
bool KJA_ForceHeal(gentity_t* self);
// CB01 owns entity allocation, identity generations and its position writer.
// Register after creation; unbind BEFORE freeing/recycling an entity.
bool KJA_ForceBind(gentity_t* ent,uint32_t object_id,uint32_t generation,uint32_t epoch);
void KJA_ForceUnbind(gentity_t* ent);
bool KJA_ForceMotionOwned(gentity_t* ent);
