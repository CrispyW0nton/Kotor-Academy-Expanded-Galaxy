#pragma once
#include "../../../../protocol/kja_baton_BATON01_runtime_v001.h"
struct gentity_s;struct usercmd_s;
bool KJA_BatonWasDenied();
void KJA_BatonReset();
void KJA_BatonInput(gentity_s*,usercmd_s*,bool denied,bool physical_attack);
