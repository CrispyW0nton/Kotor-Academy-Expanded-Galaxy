// GPL-2.0-only.
#pragma once
#include "kja_protocol.h"
struct gentity_s;struct usercmd_s;
void KJA_VertFrame(const kja_k2_block&,float);
void KJA_VertClose();
bool KJA_VertCanJump(gentity_s*,usercmd_s*);
float KJA_VertNormalVelocity(gentity_s*,float);
bool KJA_VertRankAuthorized(uint32_t actor,uint32_t epoch);
bool KJA_VertForceJumpAllowed(gentity_s*);
bool KJA_VertNpcJumpPointAllowed(gentity_s*,const float* origin);
// WALLACRO01: forceJumpHeightMax[min(global cap, module cap)] of the coherent rules; 0 when closed/incoherent.
float KJA_VertReachUnits();
// ENEMY01..03 must supply that NPC's OWN K2 feat bits. No player-rank copying.
unsigned KJA_VertNpcRank(bool feat101,bool feat102,bool feat103);
