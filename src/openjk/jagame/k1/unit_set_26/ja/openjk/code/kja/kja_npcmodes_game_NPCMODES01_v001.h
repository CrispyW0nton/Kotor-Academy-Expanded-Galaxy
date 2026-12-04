#pragma once
struct gentity_s;typedef struct gentity_s gentity_t;
struct usercmd_s;typedef struct usercmd_s usercmd_t;
void KJA_NpcModesFrame();
void KJA_NpcModesCmd(gentity_t*,usercmd_t*);
void KJA_RangedAI02ModesCmd(gentity_t*,usercmd_t*);
bool KJA_NpcModeAllow(gentity_t*);
unsigned KJA_NpcModeFamily(gentity_t*,unsigned);
unsigned KJA_NpcModeCharge(gentity_t*);
void KJA_NpcModeShot(gentity_t*);
bool KJA_NpcGrenadeOwns(gentity_t*);
bool KJA_NpcGrenadeDetonate(gentity_t*);
void KJA_NpcGrenadeFree(gentity_t*);

int KJA_NpcModeCadenceMs(gentity_t*);
