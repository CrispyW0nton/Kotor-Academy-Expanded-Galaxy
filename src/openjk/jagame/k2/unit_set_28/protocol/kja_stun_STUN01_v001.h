#pragma once
// STUN01 additive effect flag and pure policy. Frozen npc.v2 headers/layout remain unchanged.
#include "kja_npc_shared_ENEMY01_v002.h"

#define KJA_NPC_E_CHOKED_STUN01 32u // Always accompanies HELPLESS; old JA still holds.
// PLAYERFX01 (Claude 2026-10-10, v018 live fix): PLAYER mask only, never in an NPC grant. Always accompanies
// HELPLESS|CHOKED, so every JA build presents K2's Force Crush on the player as the lifted Choke reaction
// (traced kja_stun_choke_lift_units + BOTH_CHOKE1 under PM_FREEZE for the native effect's life) instead of v017's
// FrozenIdle BOTH_STAND1. The bit only names the effect ("crush") in the K2 and JA logs.
#define KJA_NPC_E_CRUSHED_PLAYERFX01 64u

namespace kja_stun {
constexpr uint32_t hold_bits = KJA_NPC_E_HELPLESS | KJA_NPC_E_FEARED;
inline bool held(uint32_t mask) { return (mask & hold_bits) != 0; }
inline bool contains(const uint16_t* list, int count, uint16_t value) {
    for (int i=0; i<count; ++i) if (list[i]==value) return true;
    return false;
}
// Native status types 8/9 carry integer[0]; creature +0xFF5 is their applied dominant subtype.
// Do not OR every type-8 entry: a suppressed lower-priority effect is not the current native state.
inline uint32_t classify(uint16_t status, const uint16_t* helpless, int nh, const uint16_t* fear, int nf) {
    uint32_t mask=0;
    if (contains(helpless,nh,status)) mask |= KJA_NPC_E_HELPLESS;
    if (contains(fear,nf,status)) mask |= KJA_NPC_E_FEARED;
    if (status==7 && (mask & KJA_NPC_E_HELPLESS)) mask |= KJA_NPC_E_CHOKED_STUN01;
    return mask;
}
// PLAYERFX01: the player's applied dominant status equal to crush_status (K2 EffectCrush = 15, 00672830) is a lifted
// victim hold whatever helpless_types lists. crush_status 0 = v017 exactly (rollback). NPC masks never pass through here.
inline uint32_t player_mask(uint32_t mask, uint16_t status, uint16_t crush_status) {
    if (crush_status && status==crush_status)
        mask |= KJA_NPC_E_HELPLESS | KJA_NPC_E_CHOKED_STUN01 | KJA_NPC_E_CRUSHED_PLAYERFX01;
    return mask;
}
enum Reaction { Free, FrozenIdle, Cower, Choke };
inline Reaction reaction(uint32_t mask) {
    if (!held(mask)) return Free;
    if (mask & KJA_NPC_E_CHOKED_STUN01) return Choke;
    if (mask & KJA_NPC_E_HELPLESS) return FrozenIdle;
    return Cower;
}
inline const char* name(uint32_t mask) {
    if (reaction(mask)==Choke && (mask & KJA_NPC_E_CRUSHED_PLAYERFX01)) return "crush"; // PLAYERFX01: log name only
    switch(reaction(mask)) {
    case Choke:return "choke"; case Cower:return "fear/horror";
    case FrozenIdle:return "stun/paralysis/stasis/sleep"; default:return "none";
    }
}
struct Track {
    uint32_t mask=0,revision=0;
    void reset(){mask=revision=0;}
    void update(uint32_t next) { if(next!=mask)revision=kja_npc::next_epoch(revision); mask=next; }
};
// A still-present effect can last indefinitely; timeout is based on the producer heartbeat, never revision.
inline uint32_t fresh_effects(uint32_t mask, uint64_t stamp, uint64_t now, uint64_t freq,
                             uint32_t epoch, uint32_t expected, bool live) {
    return live && epoch && epoch==expected && kja_npc::fresh(stamp,now,freq) ? mask : 0;
}
template<class Cmd> inline void hold_input(Cmd& cmd) {
    cmd.buttons=0;cmd.generic_cmd=0;cmd.forwardmove=cmd.rightmove=cmd.upmove=0;
    // angles, serverTime and weapon selection survive. Menus/pause belong to K2.
}
}
