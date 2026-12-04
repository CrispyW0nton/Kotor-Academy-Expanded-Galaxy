#pragma once

#include "present01_warning_v001.h"

struct gentity_s;
struct centity_s;

void PRESENT01_Observe(int slot, const present01::Attack& move, const gentity_s* actor,
                       present01::Tick lead, present01::Tick age, unsigned difficulty,
                       const char* row);
void PRESENT01_Clear(int slot, present01::Clear reason);
void PRESENT01_Reset();
void PRESENT01_RegisterCue();
void PRESENT01_PumpCue();
