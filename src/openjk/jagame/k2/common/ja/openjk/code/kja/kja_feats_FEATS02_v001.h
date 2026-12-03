// GPL-2.0-only. FEATS02 v001 (Claude 2026-10-08): JA consumer of the acrobatics feat bits (protocol/kja_feats_FEATS02_v001.h).
// Implemented in kja_force_FP02_v002.cpp beside WALLACRO01 (FP02 stays the only Force level writer).
#pragma once
#include <stdint.h>
#include "../../../../protocol/kja_feats_FEATS02_v001.h"
struct gentity_s;
// Level for the bg_panimate saber jump specials (stock gate: FP_LEVITATION > FORCE_LEVEL_1): flip-over strike, DFA,
// dual/staff jump attacks and the staff back-flip attack. Managed player with a FEATS02 bridge: max(FP_LEVITATION,
// strikes ? acrobatics level : 0); 0 without Force jump. NPCs and older bridges: FP_LEVITATION (stock).
int KJA_AcroStrikeLevel(gentity_s* ent,int levitation);
// DODGE01 eligibility for the K2-controlled player, from this frame's FEATS02 bits (all false with an older bridge).
struct KJA_DodgeFeats { bool present=false,evasive=false,advanced=false,force_user=false;uint32_t acro=0; };
KJA_DodgeFeats KJA_PlayerDodgeFeats();
#define KJA_ACRO_STRIKE_LEV(pm_) KJA_AcroStrikeLevel((pm_)->gent,(pm_)->ps->forcePowerLevel[FP_LEVITATION])
