// KJA bridge, GPL-2.0-only. Include after g_local/cg_local.
#pragma once
bool KJA_GameEnabled();
bool KJA_DroidActive(gentity_t* ent);
bool KJA_DroidCanJump(gentity_t* ent);
float KJA_DroidSpeed(gentity_t* ent,usercmd_t* cmd,float original);
bool KJA_DroidBounds(gentity_t* ent,vec3_t mins,vec3_t maxs,int* viewheight);
bool KJA_ClientThink(gentity_t* ent, usercmd_t* cmd);
void KJA_PrepareView();
void KJA_PublishView();
void KJA_FreeLook02Frame();
bool KJA_FreeLook02Angles(vec3_t angles);
bool KJA_FreeLook02Aim(vec3_t angles);
unsigned KJA_FreeLook02Serial();
float KJA_PlayerSpeedScale(gentity_t* ent); // SPEED01 v001: K2 movement factor for the player (1 when off)

#ifdef KJA_BRIDGE
// Incidental defense presentation only; never changes physical reflection or damage.
bool KJA_CastGuardDefense(gentity_t* ent,const char* writer,bool consume);
#endif
