// GPL-2.0-only. ENEMY01 v002, JA side: owned-NPC follower API. Include after g_local.h.
// The K2 bridge grants a hostile K2 creature; JA spawns a stock JKA archetype NPC with its own AI for it, publishes its
// status and pose, and routes its contacts to K2's d20 (see kja_npc_logic_ENEMY01_v002.h for the authority model).
#pragma once
#include "kja_protocol.h"
#include "kja_equipment_v001.h"
#include "../../../../protocol/kja_npc_ENEMY01_v002.h" // frozen ABI: KJA_NPC_SLOTS, enums

struct kja_npc_attack {            // what the combat module needs to emit an owned NPC's contact (design 4.4)
    int slot;
    uint32_t id, generation, revision, flags;
    kja_equipped_weapon right, left;
    uint32_t owner_epoch; uint32_t ranged_policy[4];
};
enum kja_npc_counter { KJA_NPC_CNT_NATURAL_BLOCK, KJA_NPC_CNT_BLOCKED_BY_PLAYER, KJA_NPC_CNT_CONTACT,
    KJA_NPC_CNT_KICK };
struct kja_npc_pose_info { gentity_t* ent; uint32_t id, epoch; };

// Frame (kja_game.cpp): read k2 -> KJA_NpcFrame -> KJA_CombatFrame; render: pose slots -> KJA_NpcPublish.
void KJA_NpcFrame(const kja_k2_block& input, float unitsPerMetre);
void KJA_NpcClose();
void KJA_NpcPublish(uint32_t frame, uint64_t qpc);
void KJA_NpcPlayerCmd(gentity_t* player, usercmd_t* cmd);      // K2 HELPLESS/FEARED hold on the player

// Identity and state.
bool KJA_NpcOwned(const gentity_t* ent);                         // live ACTIVE owned NPC
bool KJA_NpcBody(const gentity_t* ent);                          // SPAWNING or ACTIVE body: JA damage never applies
bool KJA_NpcClaims(uint32_t k2Id);                               // no kinematic proxy may exist for this id
bool KJA_NpcHeld(const gentity_t* ent);                          // K2 HELPLESS/FEARED hold (STUN01: also player entity 0)
bool KJA_NpcFrozen(const gentity_t* ent);                        // G_RunFrame skips its think (hold or stale)
bool KJA_SaberNonBlocking(const gentity_t* ent);                 // held NPC, held or yielding player
int  KJA_NpcSlotOf(const gentity_t* ent);
int  KJA_NpcSlotOfNumber(int number);
bool KJA_NpcTargetSlot(int slot, gentity_t*& ent, uint32_t& id, uint32_t& generation);
bool KJA_NpcAttackInfo(const gentity_t* ent, kja_npc_attack& out);
void KJA_NpcCount(int slot, int counter);
void KJA_NpcCountPlayerBlock();
void KJA_NpcKilled(uint32_t id, uint32_t generation);           // KILLED verdict: remove the JA body now

// Force (design 6.8). Non-owned casters pass through unchanged.
bool KJA_NpcForceAllowed(gentity_t* self, int power);
void KJA_NpcForceStarted(gentity_t* self, int power);
bool KJA_NpcForceTarget(gentity_t* self, gentity_t* target, int power);
bool KJA_NpcDeferPush(gentity_t* self, gentity_t* target, bool pull);
bool KJA_NpcDeferGrip(gentity_t* self, gentity_t* target);
bool KJA_NpcClampStyle(gentity_t* self, int newLevel);
bool KJA_NpcProfileForceJump(gentity_t* self, bool allow);
bool KJA_NpcLedgeJump(gentity_t* self);   // NPCJUMP v002: owned NPC jumps to an enemy on another level (AI_Jedi.cpp Jedi_Combat)

// Pose v2 slots 1..7 (kja_pose.cpp).
bool KJA_NpcPoseInfo(int slot, kja_npc_pose_info& out);
void KJA_NpcPosePublished(int slot, const float feet[3], float yaw, bool valid, uint32_t frame, uint64_t qpc);

// Combat module exports (kja_combat_impl_CB01_v001.cpp).
uint32_t KJA_CombatHostEpoch();
uint32_t KJA_CombatPlayerId();
bool KJA_CombatActive();
void KJA_CombatDropProxy(uint32_t k2Id);
const char* KJA_CombatPainBusy(gentity_t* player);
bool KJA_CombatParryHook(gentity_t* victim, gentity_t* attacker, const vec3_t loc, int saberNum);
void KJA_SaberBoxGate(gentity_t* self, gentity_t* saberent);
bool KJA_KickDefer(gentity_t* kicker, gentity_t* victim, const vec3_t dir, float push, int branch);

// ENEMY02: real trooper behavior and native K2 movement scale.
// COMP01a: resolve combat bodies through current identity tables, never cached across a handoff.
gentity_t* KJA_CompEnemyFor(gentity_t* actor);
bool KJA_CompIdentity(gentity_t* ent,uint32_t& id,uint32_t& generation);
bool KJA_CompOpponents(gentity_t* a,gentity_t* b);
bool KJA_CompAlly(const gentity_t* e);
bool KJA_CompFollow(gentity_t* e);
void KJA_CompCmd(gentity_t* e,usercmd_t* cmd);
bool KJA_NpcTrooper(const gentity_t* ent);
bool KJA_CaloOwned(const gentity_t*);
bool KJA_Testmap02Malak(const gentity_t*);
bool KJA_CaloModes(gentity_t*,usercmd_t*,bool);
bool KJA_CaloShotAllowed(gentity_t*);
void KJA_CaloShot(gentity_t*);
void KJA_CaloPlayerCmd(gentity_t*,usercmd_t*);
void KJA_NpcTrooperCmd(gentity_t* ent,usercmd_t* cmd);
float KJA_NpcSpeedScale(const gentity_t* ent);

// ENEMY03: owned non-Jedi melee command policy.
bool KJA_NpcBrawler(const gentity_t* ent);
void KJA_NpcMeleeCmd(gentity_t* ent,usercmd_t* cmd);

// Restored ENEMYAI05 public hooks; source-only successor.
bool KJA_NpcBrain(const gentity_t* ent);                  // a brain grant owns this NPC's think (NPC_RunBehavior)
void KJA_NpcBrainCmd(gentity_t* ent,usercmd_t* cmd);      // movement, facing and strike timing of a brain NPC
bool KJA_CombatBrainStrike(gentity_t* npc,uint32_t seq,gentity_t* victim); // one attack event per committed strike (v002: player or party target)
bool KJA_T3AimHull(const gentity_t* target);              // ENEMYAI05 v002 Q4 aim policy (cvar kja_eai05_t3aim)
