//  OpenJK integration, GPL-2.0-only.
#pragma once
#include "../../../../protocol/kja_items_IT01_v001.h"
struct gentity_s;
void KJA_ItemsPulse(const kja_k2_block& input,kja_shared& shared,bool live);
void KJA_ItemsStatus(kja_shared& shared);
void KJA_ItemsClose();
bool KJA_ItemsDetonate(gentity_s* ent);
void KJA_ItemsFree(gentity_s* ent);
bool KJA_ItemsLaunching();
bool KJA_ItemsOwns(gentity_s* ent);
