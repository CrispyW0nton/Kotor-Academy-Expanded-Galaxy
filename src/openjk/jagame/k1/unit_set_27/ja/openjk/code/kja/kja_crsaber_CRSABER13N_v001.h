#pragma once
#include <cstdint>
// GPL-2.0-only. CRSABER13N v001 (Claude 2026-11-14). Implementation: kja_crsaber_game_CRSABER13N_v001.inl
// (included once by NPC185 right after kja_mesh_surface_game_MESHCOLL02_v001.inl).
// Saber blade (previous base/tip -> current base/tip, JA units) against the LIVE streamed visible K2 mesh of
// creature `id`. Returns 1 = contact (point = on the visible surface, JA units), 0 = the visible mesh says no
// contact, -1 = no usable surface or [kja] crsaber13n / crsaber13n_mesh_gate off (caller keeps its legacy route).
int KJA_Crsaber13nBlade(uint32_t id,const float* oldBase,const float* oldTip,const float* base,const float* tip,float* point);
