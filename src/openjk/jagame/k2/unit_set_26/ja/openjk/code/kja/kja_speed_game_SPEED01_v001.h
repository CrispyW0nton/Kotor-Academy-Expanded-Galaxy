#pragma once
// SPEED01 v001 (Claude 2026-10-04, research/force_speed_wf_v001/DESIGN.md + CHALLENGE corrections). JA consumer of the K2
// player movement word in kja_throw_state.flags (protocol/kja_speed_SPEED01_v001.h). Include once, from kja_game.cpp only.
// v1 = MOVEMENT MULTIPLIER ONLY: ClientAlterSpeed multiplies the player's ps.speed and PM_SetAnimFinal lifts the
// noFootSlide playback cap by the same scale. No FP_SPEED activation, no JKA timescale/FOV/camera effects (FP02 keeps sole
// write access to forcePowerLevel[FP_SPEED]); kja_speed_fx is reserved (default 0, unused in v1).
// K2 decides the factor (GetMovementRateFactor 0x00576610: Force Speed, Haste, slows, mods) and the Force Speed tier.
#include "kja_speed_SPEED01_v001.h"
namespace kja_speed_ja {
static bool enabled = false;       // cached in KJA_ClientThink: the ClientAlterSpeed/PM_SetAnimFinal hooks never call KJA_GameEnabled()
static float scale = 1.f;          // read by KJA_PlayerSpeedScale
static float logged = 1.f; static uint32_t loggedTier = 0;
static cvar_t *cvOn, *cvSlow, *cvFx, *cvTier[4];
static void Cvars() {
    if (cvOn) return;
    cvOn = gi.cvar("kja_speed", "1", CVAR_ARCHIVE);          // 0: ignore K2 movement effects (pre-SPEED01 behaviour)
    cvSlow = gi.cvar("kja_speed_slow", "1", CVAR_ARCHIVE);   // 0: ignore K2 slows (factor < 1)
    cvFx = gi.cvar("kja_speed_fx", "0", CVAR_ARCHIVE);       // reserved for v2 (JKA Force Speed presentation); v1 ignores it
    cvTier[0] = nullptr;
    cvTier[1] = gi.cvar("kja_speed_t1", "0", CVAR_ARCHIVE);  // >0: Burst of Speed scale x (K2 factor / 1.5), so slows still apply
    cvTier[2] = gi.cvar("kja_speed_t2", "0", CVAR_ARCHIVE);  // ... Knight Speed
    cvTier[3] = gi.cvar("kja_speed_t3", "0", CVAR_ARCHIVE);  // ... Master Speed (K2 clamps all three to 1.5)
}
static void Set(float m, float k2, uint32_t tier, const char* why) {
    scale = m;
    if (fabsf(m - logged) > .005f || tier != loggedTier) {
        gi.Printf("SPEED01 ja scale=%.3f k2_factor=%.3f tier=%u (%s)\n", m, k2, tier, why);
        logged = m; loggedTier = tier;
    }
}
static void Disable() { enabled = false; Set(1.f, 1.f, 0, "disabled"); }
// Every think from KJA_ClientThink, after CancelActions and before the STUN01 hold block. held: STUN01 (the hold also
// skips Pmove); moving: VERT02 safe-handoff steer compensates through ps.speed (capped), so it must run unscaled.
static void Frame(gentity_t* ent, const kja_k2_block& in, bool live, bool frozen, bool held, bool moving) {
    Cvars(); enabled = true;
    if (!ent || !ent->client) { Set(1.f, 1.f, 0, "no client"); return; }
    const kja_throw_state t = kja_get_throw(&in);
    const float k2 = kja_speed_factor(&t); const uint32_t tier = kja_speed_tier(&t);
    if (!cvOn->integer || !kja_speed_present(&t)) { Set(1.f, k2, tier, !cvOn->integer ? "kja_speed 0" : "no K2 word"); return; }
    if (!live || frozen || ent->health <= 0) { Set(1.f, k2, tier, "not live"); return; }
    if (held) { Set(1.f, k2, tier, "STUN01 hold"); return; }
    if (moving) { Set(1.f, k2, tier, "VERT02 safe move"); return; }
    float m = k2;
    if (tier && cvTier[tier]->value > 0.f) m = cvTier[tier]->value * (k2 / 1.5f);   // CHALLENGE: tN multiplies, never hides slows
    if (m < 1.f && !cvSlow->integer) m = 1.f;
    m = m < .125f ? .125f : m > 3.f ? 3.f : m;
    Set(m, k2, tier, tier ? "force speed" : m < 1.f ? "slow" : m > 1.f ? "haste" : "normal");
}
} // namespace kja_speed_ja
float KJA_MdMobilityScale(gentity_t* ent); // MDFEATURES; also read by the existing run-cycle playback cap
float KJA_PlayerSpeedScale(gentity_t* ent) {
    if(!ent||ent->s.number!=0)return 1.f;
    const float m=(kja_speed_ja::enabled?kja_speed_ja::scale:1.f)*KJA_MdMobilityScale(ent);
    return m<.125f?.125f:m>3.f?3.f:m; // preserve K2 slows/haste, cap the combined scale
}
