#pragma once
#include "throwfix02_wire_v001.h"

bool KJA_PaidThrowReady(gentity_t*);
void KJA_PaidThrowCancel(gentity_t*);
bool KJA_PaidThrowActive(const gentity_t*);
bool KJA_PaidThrowStart(gentity_t*);
bool KJA_PaidThrowAim(gentity_t*, const float*, float*, float);
void KJA_PaidThrowEnd(kja_throwfix02::End);
void KJA_PaidThrowWall();
void KJA_PaidThrowContact(gentity_t*, const float*, const float*, const float*, const float*, const float*, bool);

unsigned KJA_HeldThrowRank();
bool KJA_HeldThrowDown();
bool KJA_HeldThrowStopped();
void KJA_HeldThrowPhase(bool outbound);
void KJA_HeldThrowTrace(gentity_t* self, bool launch, bool outbound, bool held, bool stop);

void KJA_HeldThrowSweep(gentity_t*, unsigned, const float*, const float*, bool, bool);
void KJA_HeldThrowFlush(const gentity_t*);
