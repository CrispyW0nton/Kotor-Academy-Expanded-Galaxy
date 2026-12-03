// EQUIP01, GPL-2.0-only.
#pragma once
#include "../../../../protocol/kja_equipment_v001.h"
struct gentity_s;
struct usercmd_s;
void KJA_EquipmentForget();
void KJA_EquipmentApply(gentity_s* ent, const kja_k2_block& input, usercmd_s* cmd);
void KJA_EquipmentStatus(kja_ja_block& output);
void KJA_EquipmentConfigureBlade(gentity_s* ent, int slot, const kja_equipped_weapon& w); // ENEMY01 v002
