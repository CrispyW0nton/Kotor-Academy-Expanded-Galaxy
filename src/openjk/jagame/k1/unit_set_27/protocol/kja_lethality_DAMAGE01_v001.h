#pragma once
// DAMAGE01 v003/v004 (Claude 2026-10-09): the JA half of the [kja] kja_lethality preset. Pure (no JA, no Windows), shared by the
// K2 bridge (writer), the JA game DLL (reader) and CTest.
//
// Transport (no ABI change; kja_npc_ENEMY01_v002.h stays frozen): kja_npc_player.reserved8, byte 7 of the 32-byte player
// profile the bridge rewrites every frame. Every bridge before DAMAGE01 v003 writes 0 there, so an old bridge + new JA, and a
// new bridge + old JA (which never reads it), both run the v015 behaviour exactly. A byte with unknown bits is ignored (0).
//
//   bit 0   K2Parry   the player's natural JKA parry of an owned hostile NPC's swing is NOT final: the swing reaches the body,
//                     ENEMY01 emitIn sends the contact and K2's d20 decides. A K2 miss on a lit, free player still plays this
//                     same parry (kja_npc_in_parry, ENEMY01 plan_in InParry) and the NPC bounces; a K2 hit is PAIN01.
//                     MEASURED: 3 of 25 (v014) and 6 of 54 (all captures) Sith contacts were final JA blocks, never rolled.
//   bit 1   ExactAim  an owned hostile ranged NPC that fires this think aims exactly at the visible point of its target's hull
//                     (ENEMYAI05 v003 kja_blos), and its JA currentAim is pinned at stats.aim (no LOS-loss decay to -30).
//                     MEASURED: AIDROID02 v001 grants fire along their turn-capped facing (12 deg fire cone, 4 deg deadband)
//                     while the player hull spans +-2.7..3.4 deg at 7-9 m: 38 of 345 Peragus bolts (11 %) reached K2.
//   bits 2-3 Lead     0 none, 1 = 50 %, 2 = 75 %, 3 = 100 % of the target's horizontal velocity times the bolt flight time
//                     (one linear prediction; a reversal of direction during the flight still dodges it).
//   bit 4   K2Deflect (v004, repair of verifier issue 3) the bridge removed BLASTER01's JA pre-roll bolt deflection for the player
//                     ([kja] lethality_player_deflect=0), so K2's own Deflect/Reflect (results 8/9) is the only bolt defence. JA
//                     then presents those K2 verdicts as the stock projectile block (DEFLPRES01) even when the cvar
//                     kja_ranged_in_parry is still 0 (its code default): a K2 deflect never looks like a bolt entering the body.
//                     Rollback: [kja] lethality_player_deflect=1 (clears this bit and restores the pre-roll).
//   bit 5   Snap      (v004, repair of verifier issue 1) with ExactAim on, the AIDROID02 deliberate controller of an owned hostile
//                     v001 grant or ENEMYAI05 GUNNER may fire the first shot of a burst inside a 20 deg facing error (was 12) after
//                     at most 200 ms of aim settle (was 350): ExactAim points the bolt at the hull on the shot, so the facing gate
//                     only telegraphs. MEASURED (session 195153): the controller held 455 JKA presses against 289 shots; the CTest
//                     fire model (calibrated on that 1.57 ratio) attributes most holds to the aim settle and the 12 deg cone.
//                     HEAVY (spin-up tell), HOVER and turrets keep their gates. Without ExactAim the bit does nothing.
//   bits 6-7          reserved, 0.
#include <cstdint>
#include <cmath>
namespace kja_leth {
enum : uint8_t { K2Parry=1u, ExactAim=2u, LeadShift=2u, LeadMask=0x0cu, K2Deflect=0x10u, Snap=0x20u, Known=0x3fu };
constexpr float SnapConeDeg=20.f;constexpr int SnapSettleMs=200;
inline uint8_t sanitize(uint8_t b){return (b&~Known)?uint8_t(0):b;}
inline uint8_t pack(bool k2_parry,bool exact,unsigned lead,bool k2_deflect=false,bool snap=false){
    return uint8_t((k2_parry?K2Parry:0u)|(exact?ExactAim:0u)|((lead>3u?3u:lead)<<LeadShift)|(k2_deflect?K2Deflect:0u)|(snap?Snap:0u));
}
inline bool k2_parry(uint8_t b){return (sanitize(b)&K2Parry)!=0;}
inline bool exact(uint8_t b){return (sanitize(b)&ExactAim)!=0;}
inline unsigned lead(uint8_t b){return (sanitize(b)&LeadMask)>>LeadShift;}
inline bool k2_deflect(uint8_t b){return (sanitize(b)&K2Deflect)!=0;}
inline bool snap(uint8_t b){const uint8_t x=sanitize(b);return (x&Snap)&&(x&ExactAim);}
// AIDROID02 first-shot fire cone and aim settle under the byte (base = the grant's own values): v013 values unless Snap.
inline float fire_cone(uint8_t b,float base_deg){return snap(b)&&base_deg<SnapConeDeg?SnapConeDeg:base_deg;}
inline int settle_ms(uint8_t b,int base_ms){return snap(b)&&base_ms>SnapSettleMs?SnapSettleMs:base_ms;}
// DEFLPRES01 enable for a K2 deflect/reflect of an NPC bolt on the player: the cvar, or the bridge's K2Deflect bit.
inline bool ranged_in_parry(bool cvar_on,uint8_t b){return cvar_on||k2_deflect(b);}
inline float lead_fraction(unsigned code){static const float f[4]={0.f,.5f,.75f,1.f};return f[code&3u];}
// JA WP_SaberParry hook (KJA_CombatParryHook): true = this natural parry is not final, the swing continues to the d20.
// Only the PLAYER defending against an owned hostile NPC body changes; proxies (CB02) and held bodies keep their own rules.
inline bool parry_to_k2(uint8_t b,bool victim_is_player,bool attacker_owned_npc,bool opponents){
    return k2_parry(b)&&victim_is_player&&attacker_owned_npc&&opponents;
}
// Lead point: where to aim so a bolt leaving `muzzle` at `speed` (units/s, > 0) meets a target now at `aim` moving with the
// horizontal velocity `vel` (units/s), scaled by `frac` (0..1). Fixed-point iteration (3 steps, flight time capped at 1 s).
// speed <= 0 (hitscan or unknown weapon) or frac <= 0 returns `aim` unchanged. Returns the flight time used (s).
inline float lead_point(const float muzzle[3],const float aim[3],const float vel[3],float speed,float frac,float out[3]){
    out[0]=aim[0];out[1]=aim[1];out[2]=aim[2];
    if(!(speed>0.f)||!(frac>0.f))return 0.f;
    if(frac>1.f)frac=1.f;
    float t=0.f;
    for(int k=0;k<3;++k){
        const float dx=out[0]-muzzle[0],dy=out[1]-muzzle[1],dz=out[2]-muzzle[2];
        t=std::sqrt(dx*dx+dy*dy+dz*dz)/speed;if(t>1.f)t=1.f;
        out[0]=aim[0]+vel[0]*t*frac;out[1]=aim[1]+vel[1]*t*frac;
    }
    return t;
}
// Closest approach of a straight bolt (from `start`, unit direction `dir`, `speed`) to a target point moving linearly from
// `p0` with `vel`, over `max_s` seconds; returns the minimum horizontal miss distance (units). Used by CTest to reproduce the
// measured ranged loss and to prove the aim levers (a contact = miss distance inside the hull half-width).
inline float miss_distance(const float start[3],const float dir[3],float speed,const float p0[3],const float vel[3],float max_s){
    float best=1e30f;
    for(int i=0;i<=400;++i){
        const float t=max_s*float(i)/400.f;
        const float bx=start[0]+dir[0]*speed*t,by=start[1]+dir[1]*speed*t;
        const float tx=p0[0]+vel[0]*t,ty=p0[1]+vel[1]*t;
        const float d=std::sqrt((bx-tx)*(bx-tx)+(by-ty)*(by-ty));if(d<best)best=d;
    }
    return best;
}
}
