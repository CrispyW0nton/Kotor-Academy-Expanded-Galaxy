// GPL-2.0-only. WALLACRO01 v004 (Claude 2026-10-08): JKA wall acrobatics for the K2-controlled player.
// Implemented in kja_force_FP02_v002.cpp (FP02 stays the only Force level writer). Replaces kja_acro_WALLACRO01_v003.h.
// v002: the reach guard uses the lowest flight gravity (slow-motion fall halves it) and reserves the stock mid-air crouch
// tuck and one step-up inside the reach; the take-off record survives non-live frames while airborne (fail closed);
// every vertical push of the player's acrobatics is clamped.
// v003 (protocol/kja_acro_guard_WALLACRO01_v003.h): the first-person exception applies to the K2-managed player only
// (NPCs, including an NPC the player controls, keep the stock cg.renderingThirdPerson test); Pmove re-clamps every frame
// of a guarded flight with its own gravity; only world ground refreshes the take-off record.
// v004 (protocol/kja_acro_guard_WALLACRO01_v004.h): a relocation outside Pmove drops the take-off record (Pmove reports where
// it left the player, FP02 compares at its next frame); KJA_ForceClose drops it too.
#pragma once
#include "../../../../protocol/kja_acro_guard_WALLACRO01_v004.h"
struct gentity_s;
// Level used by the JKA acrobatics gates (wall run/flips > 1; wall jump, run-up flip, butterfly > 2).
// Managed player: the WALLACRO01 level from the bridge (0 when there is no Force Jump this frame).
// NPCs, and a player driven by a pre-WALLACRO01 bridge: the stock value, FP_LEVITATION.
int KJA_AcroLevel(gentity_s* ent,int levitation);
// Stock JA forced third person while a saber or fists were out, so acrobatics always worked there.
// KJA first person (F7) clears cg.renderingThirdPerson; for the K2-managed player ONLY this restores the stock
// availability when kja_fp_acrobatics is 1 (default) and stock rules would have rendered third person.
// Every other entity (NPCs, a player-controlled NPC): false, so KJA_ACRO_3P reduces to the stock expression.
bool KJA_AcroViewAllowedFor(gentity_s* ent);
void KJA_AcroSetStockThirdPerson(bool stockThirdPerson);
// Reach guard for the managed player: true when an origin apex of apexZ keeps the reachable ledge within
// forceJumpHeightMax[VERT01 module jump cap] above the take-off world ground (tuck and step reserved). NPCs and
// pre-WALLACRO01 bridges: always true. WALLACRO01 bridge without a known take-off height: false.
bool KJA_AcroReachOk(gentity_s* ent,float apexZ);
// Upward velocity limit for the same rule; a positive request also guards the rest of this flight (KJA_AcroPmoveHold).
// baseGravity is the UNHALVED gravity of this frame: ps.gravity outside Pmove (G_CheckClampUcmd; a first cut only), the
// value captured at Pmove entry inside Pmove. Falling speeds pass unchanged.
float KJA_AcroClampUp(gentity_s* ent,float z,float vz,float baseGravity);
// Pmove entry, every frame: re-clamp the upward speed of a guarded flight with the gravity this Pmove uses (captured
// before the slow-motion halving). NPCs, unguarded flights and pre-WALLACRO01 bridges: unchanged.
float KJA_AcroPmoveHold(gentity_s* ent,float z,float vz,float baseGravity);
// Pmove end (v004): where Pmove left the K2-managed player. FP02 drops the take-off record at its next frame if the player
// is no longer there (moved outside Pmove). NPCs: no effect.
void KJA_AcroPmoveEnd(gentity_s* ent,const float* origin);
#define KJA_ACRO_LEV(pm_) KJA_AcroLevel((pm_)->gent,(pm_)->ps->forcePowerLevel[FP_LEVITATION])
#define KJA_ACRO_3P(pm_) (cg.renderingThirdPerson||KJA_AcroViewAllowedFor((pm_)->gent))
#define KJA_ACRO_REACH_OK(ent_,apexZ_) KJA_AcroReachOk((ent_),(apexZ_))
#define KJA_ACRO_CLAMP_UP(ent_,z_,vz_,gbase_) KJA_AcroClampUp((ent_),(z_),(vz_),(gbase_))
