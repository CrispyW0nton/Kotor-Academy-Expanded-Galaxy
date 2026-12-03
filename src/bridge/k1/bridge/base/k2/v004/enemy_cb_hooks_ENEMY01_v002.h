#pragma once
// ENEMY01 v002: the narrow seam between CB01/CB02/FX01 and the ENEMY01 runtime (design 5.6, 5.7). Every hook is null
// unless [kja] npc_takeover=1 initialised ENEMY01, so CB01 behaves exactly as before with ENEMY01 off (T13).
#include "../../protocol/kja_combat_core_CB01_v001.h"
#include "../../protocol/kja_tamefeel_TAMEFEEL_v001.h"
#include "../../protocol/kja_npc_ENEMY01_v002.h" // KJA_NPC_HAND_KICK (frozen contract)
#include "aj308_sink_v001.h"
#include "aj328_contract.h"
namespace kja_cb_native {
// target_posed: the defender's body is JA-posed (owned NPC or the player): skip K2's reaction animation (vtable +0x7C)
//   and the aggro AddAttack call. incoming: NPC -> player (no aggro on the player). unarmed: a kick (hand=2): no hand
//   item check, the constructed round uses hand 0's attack bonus; with kick_damage=none (K-RE3 open) a hit applies no HP.
struct DamageOptions {
    aj328::Claim* summon=nullptr;
    aj308_sink::Request* aj308=nullptr;
    bool hk_punch=false; // Native HK unarmed round uses a scratch inventory with empty hands.
    unsigned manual_guard149=0; // Exact, paid peer contact. Zero for legacy and synthetic rolls.
    bool blaster13l_party=false; // validated outgoing player/party contact only
     bool target_posed=false,incoming=false,unarmed=false,unarmed_damage=false;
    int tame_troop_damage_milli=1000; // TAMEFEEL: own K2 claw channels, hit roll unchanged
    bool creature=false; bool souls01_red=false;int souls01_damage_milli=1000;
    int rancor02_damage_milli=1000;bool rancor02_escape=false; }; // scale accepted damage, never automatic // CREATURE02 v001 (H-K2-2): claw strike of an owned creature (validated creature weapon, hand 0, never unarmed)
struct EnemyHooks {
    // Routes an event CB01's request() rejected: 0 = reject, 1 = player kick, 2 = NPC -> player (saber or kick).
    int (*route)(const kja_cb_event&,const kja_cb_k2&,const kja_loadout&,uint64_t,uint64_t,kja_cb::DamageRequest&)=nullptr;
    bool (*k1_incoming)(uint32_t,uint32_t)=nullptr; // K1 active hostile body witness
    bool (*owns_id)(uint32_t)=nullptr;            // owned (GRANTING/OWNED/HOLD) creature id
    uint32_t (*generation)(uint32_t)=nullptr;     // stable combat generation for an owned id (0 = none)
    uint32_t (*base_item)(uint32_t attacker,uint32_t hand)=nullptr; // grant hand base item for incoming FX01
    bool (*kick_damage)()=nullptr;                // K2 unarmed damage qualified (K-RE3); false = kick_damage=none
    void (*verdict)(const kja_cb_verdict&)=nullptr; // after build_verdict: explained damage, KILLED -> release(DEATH)
    // ECHANI01 v001 (Claude 2026-10-07): duel rules/floors after routing, before dispatch; true = refuse (no roll, no damage).
    bool (*duel_veto)(const kja_cb_event&,const kja_cb::DamageRequest&,const kja_loadout&,bool incoming)=nullptr;
};
inline EnemyHooks enemy{};
inline unsigned (*manual_guard149_contact)(const kja_cb_k2&,uint32_t,const kja_cb_event&,bool)=nullptr;
inline void (*enemykit01_landed)(uint32_t,uint32_t,uint32_t,unsigned)=nullptr;
} // namespace kja_cb_native
