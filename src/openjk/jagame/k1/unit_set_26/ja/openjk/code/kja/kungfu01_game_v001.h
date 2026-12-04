#pragma once
#include "kungfu01_policy_v001.h"
struct gentity_s;

int KJA_KungFuTier(const gentity_s*);
bool KJA_KungFuKick(const gentity_s*);
void KJA_KungFuMove(const gentity_s*, const char*, int);
int KJA_KungFuPunchRecovery(const gentity_s*, int);
bool KJA_KungFuTarget(gentity_s*, gentity_s*);
void KJA_KungFuKickStart(gentity_s*, int);
bool KJA_KungFuKickMarked(gentity_s*);
bool KJA_KungFuKickContact(gentity_s*, gentity_s*, const float*);
void KJA_KungFuGrabStart(gentity_s*, int);
bool KJA_KungFuGrabReaching(gentity_s*);
bool KJA_KungFuGrabTarget(gentity_s*, gentity_s*);
bool KJA_KungFuGrabContact(gentity_s*, gentity_s*);
void KJA_KungFuGrabTail(gentity_s*, int);
bool KJA_KungFuGrabVictim(const gentity_s*);
void KJA_KungFuPairFrame(bool forceRelease);
bool KJA_UnarmPairLive(const gentity_s*);
void KJA_UnarmPairHold(gentity_s*);
