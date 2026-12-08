#pragma once
#include "kja_npc_core_ENEMY01_v002.h"
#include <cmath>
#include "kja_scripted_DLG01_v001.h"
namespace kja_comp_ability {
using namespace kja_npc_core;
// force_mask low16 remains request permission. High16 is additive native-active route metadata; never place it in
// forcePowersKnown or use it as permission.
static_assert(KJA_NPC_FORCE_POWERS == 16u, "COMPPOWER01 high16 requires exactly16 power permissions");
constexpr uint32_t PermissionMask = 0xffffu;
inline bool context(const kja_k2_block& input, bool usable, uint32_t npc_flags, bool combat, uint32_t player,
                    uint32_t epoch, uint32_t combat_player, uint32_t combat_epoch) {
    return usable && (npc_flags & KJA_NPC_K_FORCE) && (npc_flags & KJA_NPC_K_ACTIVE_BUFFS) &&
           !(npc_flags & KJA_NPC_K_FAULTED) && !kja_script_blocked(&input) && !(input.flags & KJA_K2_GUI_OPEN) &&
           (input.flags & KJA_K2_RUNNING) && (input.flags & KJA_K2_PASSTHROUGH) && input.player_owner == KJA_OWNER_JA &&
           input.combat_mode == KJA_COMBAT_ACTION && combat && player != KJA_ITEM_NONE && epoch &&
           combat_player == player && combat_epoch == epoch;
}
inline uint32_t active(uint32_t wire) {
    return wire >> 16;
}
inline uint32_t pack(uint32_t permissions, uint32_t effects) {
    return (permissions & PermissionMask) | ((effects & PermissionMask) << 16);
}
inline uint32_t publish(uint32_t permissions, uint32_t effects, uint32_t peer_flags, bool fresh) {
    return pack(permissions, fresh && (peer_flags & KJA_NPC_J_ACTIVE_BUFFS) ? effects : 0u);
}
inline bool buff(uint32_t p) {
    return p == FP_SPEED || p == FP_PROTECT || p == FP_ABSORB || p == FP_RAGE || p == FP_SEE;
}
template <class Has> inline uint32_t active_buffs(Has has) {
    uint32_t found = 0;
    for (uint32_t i = 0; i < kja_force::spell_count; ++i) {
        const auto& s = kja_force::spells[i];
        const int p = route_power(s.route);
        if (!s.disabled && s.self_target && p >= 0 && buff(uint32_t(p)) && !(found & (1u << p)) && has(s.id))
            found |= 1u << p;
    }
    return found;
}
struct Config {
    int heal_percent = 60, reserve_percent = 10;
    float range_m = 12.f, push_m = 6.f;
};
struct Input {
    bool ready = false, ally = false, opponent = false, los = false, enemy_force = false;
    int hp = 0, max_hp = 0, fp = 0, max_fp = 0;
    float distance_m = 0;
    uint32_t available = 0, active_mask = 0;
};
inline int choose(const Input& in, const Config& cfg) {
    if (!in.ready || !in.ally || in.hp <= 0 || in.max_hp <= 0 || in.fp <= 0 || in.max_fp <= 0) return -1;
    const auto has = [&](uint32_t p) { return (in.available & (1u << p)) && !(in.active_mask & (1u << p)); };
    if (has(FP_HEAL) && int64_t(in.hp) * 100 <= int64_t(in.max_hp) * cfg.heal_percent) return FP_HEAL;
    if (!in.opponent || !in.los || !std::isfinite(in.distance_m) || in.distance_m < 0 || in.distance_m > cfg.range_m ||
        int64_t(in.fp) * 100 < int64_t(in.max_fp) * cfg.reserve_percent)
        return -1;
    if (has(FP_PROTECT)) return FP_PROTECT;
    if (in.enemy_force && has(FP_ABSORB)) return FP_ABSORB;
    if (has(FP_SPEED)) return FP_SPEED;
    if (has(FP_SEE)) return FP_SEE;
    if (in.distance_m <= cfg.push_m && has(FP_PUSH)) return FP_PUSH;
    if (int64_t(in.hp) * 100 <= int64_t(in.max_hp) * 75 && has(FP_DRAIN)) return FP_DRAIN;
    if (has(FP_GRIP)) return FP_GRIP;
    if (has(FP_LIGHTNING)) return FP_LIGHTNING;
    if (in.distance_m > cfg.push_m && has(FP_PULL)) return FP_PULL;
    if (in.distance_m <= cfg.push_m && int64_t(in.hp) * 100 >= int64_t(in.max_hp) * 75 && has(FP_RAGE)) return FP_RAGE;
    return -1;
}
struct Target {
    uint32_t id = KJA_ITEM_NONE, generation = 0, host_epoch = 0;
};
inline bool target_matches(const Target& asked, uint32_t reply, uint32_t current_id, uint32_t generation,
                           uint32_t epoch, bool alive, bool opponent) {
    return alive && opponent && asked.id != KJA_ITEM_NONE && asked.id == reply && asked.id == current_id &&
           asked.generation == generation && asked.host_epoch && asked.host_epoch == epoch;
}
}
