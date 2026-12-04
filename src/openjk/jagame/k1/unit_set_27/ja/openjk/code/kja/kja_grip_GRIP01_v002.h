#pragma once
#include "../../../../protocol/kja_grip_GRIP01_v001.h"
struct gentity_s;typedef struct gentity_s gentity_t;
namespace kja_stun_body {struct State;}
struct KJA_GripNpcSample {bool usable,copied;uint32_t combatEpoch,controlledPlayer;};
void KJA_GripFrame(const kja_k2_block&,const kja_npc_k2&,KJA_GripNpcSample);
bool KJA_GripBody(int,gentity_t*,const kja_npc_grant&,kja_stun_body::State&);
void KJA_GripForget(int);
bool KJA_GripGesture();
bool KJA_GripKilled(gentity_t*);
void KJA_GripClose();

void KJA_GripNpcGesture(gentity_t*);
