//  GPL-2.0-only, Kotor Academy VFX01. Include after g_local.h.
#pragma once
void KJA_VfxPulse(const kja_k2_block& input,float scale);
void KJA_VfxClose();
void KJA_VfxCreated(gentity_t* ent);
void KJA_VfxMove(gentity_t* ent);
void KJA_VfxImpact(gentity_t* ent,const float* position,const float* normal,unsigned material=0);
bool KJA_VfxPrefire(gentity_t* ent,const float* position);
void KJA_VfxDeflect(gentity_t* ent);
void KJA_VfxEnd(gentity_t* ent);
void KJA_VfxTankBeam(gentity_t* owner,const float* start,const float* end,unsigned hand);
void KJA_VfxBeam(gentity_t* owner,const float* start,const float* end,const float* normal,bool alt,bool impact);
bool KJA_VfxTankCreated(gentity_t* missile,const float* landing,unsigned hand);
bool KJA_VfxTankLive(const gentity_t* missile);
