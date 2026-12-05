#pragma once
#include "kja_npc_ENEMY01_v002.h"
struct gentity_s;typedef struct gentity_s gentity_t;
struct usercmd_s;typedef struct usercmd_s usercmd_t;
void KJA_StealthFrame(const kja_npc_k2&,bool usable);
bool KJA_StealthAllows(gentity_t* observer,gentity_t* target);
bool KJA_StealthBehavior(gentity_t* observer,usercmd_t* cmd);
void KJA_StealthCmd(gentity_t* observer,usercmd_t* cmd);
void KJA_StealthClose();
bool KJA_NpcStealthKey(const gentity_t*,uint32_t& id,uint32_t& generation,uint32_t& epoch);

uint32_t KJA_StealthFlights(uint32_t id,uint32_t generation,uint32_t owner);
void KJA_StealthContactFence(uint32_t& session,uint32_t& head);

float KJA_StealthSpeed(gentity_t* actor,float requested);

bool KJA_StealthPlayerMotion();
