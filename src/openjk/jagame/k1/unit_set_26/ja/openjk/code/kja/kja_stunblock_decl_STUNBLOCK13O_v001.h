// GPL-2.0-only. STUNBLOCK13O v001 (Claude 2026-11-15, build 13o). Include after g_local.h.
// True while K2 holds this body helpless (owned NPC: stun / paralysis / stasis / sleep, choke, fear / horror, knockdown, Force
// Whirlwind, a grip, a STASIS13K freeze or a JA knockdown; the player: a K2 hold or knockdown). Definition belongs to the NPC
// owner (kja_npc_ENEMY01_v002_STEALTH01_v005.cpp, guard state in kja_stunblock_body_STUNBLOCK13O_v001.h). cvar kja_stunblock13o.
#pragma once
bool KJA_StunBlock13O(const gentity_t* ent);
