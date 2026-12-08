#pragma once
#include "kja_enemy_config_ENEMY01_v002.h"
#include "kja_module_core_MOD01b_v001.h"
#include "kja_enemy_bosses_ENEMYAI08B_v002.h"

namespace kja_malak {
enum class Fight { none, leviathan, viewing_platform };
constexpr char Carrier[] = "desann_malak01";
constexpr unsigned Appearance = 21;
constexpr uint32_t ForceMask = (1u << kja_npc_core::FP_PUSH) | (1u << kja_npc_core::FP_PULL) |
                               (1u << kja_npc_core::FP_SPEED) | (1u << kja_npc_core::FP_GRIP) |
                               (1u << kja_npc_core::FP_LIGHTNING) | (1u << kja_npc_core::FP_DRAIN);
constexpr kja_npc_core::Gesture Choke{kja_npc_core::FP_GRIP, 9u};

// The powers he is given when the fight starts, and what one request of the carrier turns into (a row's entries
// alternate). 335 is his own Force destruction row (kja_malakfd): the player's row 320 never strikes the party.
constexpr uint32_t Destruction357 = 335u;
constexpr uint32_t Powers357[] = {25u /*storm*/, 26u /*wave*/,   11u /*death field*/, 15u /*drain life*/,
                                  9u /*choke*/,  177u /*crush*/, Destruction357,      23u /*push*/};
inline const uint32_t* row357(uint32_t ja_power, int& n) {
    static const uint32_t grip[] = {177u, 9u}, push[] = {Destruction357, 26u}, lightning[] = {25u},
                          drain[] = {11u, 15u};
    switch (ja_power) {
        case kja_npc_core::FP_GRIP: n = 2; return grip;
        case kja_npc_core::FP_PUSH:
        case kja_npc_core::FP_PULL: n = 2; return push;
        case kja_npc_core::FP_LIGHTNING: n = 1; return lightning;
        case kja_npc_core::FP_DRAIN: n = 2; return drain;
        default: n = 0; return nullptr;
    }
}

inline Fight match(const kja_modb::CampaignSession& campaign, const char* module, const char* tag,
                   unsigned appearance) {
    if (!campaign.bound || campaign.campaign != kja_modb::Campaign::k1 || appearance != Appearance) return Fight::none;
    if (kja_e08b::equal(module, "lev_m40ac") && kja_e08b::equal(tag, "DarthMalak400")) return Fight::leviathan;
    if (kja_e08b::equal(module, "sta_m45ad") && kja_e08b::equal(tag, "sta_45darthMalak"))
        return Fight::viewing_platform;
    return Fight::none;
}

// Yield to the native OnDamaged paths before Min1HP. The native callback alone decides which branch runs, whether to
// heal, and when to resume.
inline bool native_hp_window(Fight fight, int hp, int max_hp) {
    if (fight == Fight::none) return false;
    if (hp <= 1 || max_hp <= 1) return true;
    if (fight == Fight::leviathan) return hp < max_hp / 2;
    return hp <= 100;
}

inline void tune(kja_enemy_cfg::Profile& profile) {
    profile.template_floor = false;
    profile.force_auto = true;
    profile.force_allow = ForceMask;
    profile.ngest = 1;
    profile.gestures[0] = Choke;
}

inline void apply(kja_enemy_cfg::Plan& plan) {
    using namespace kja_npc_core;
    kja_enemy_cfg::set_type(plan.npc_type, Carrier);
    plan.rank = RANK_CAPTAIN;
    plan.style = SS_DESANN;
    plan.styles_known = uint8_t(1u << SS_DESANN);
    plan.stats[0] = 5;
    plan.stats[1] = 5;
    plan.stats[2] = 5;
    plan.stats[3] = 3;
    plan.stats[4] = 5;
    plan.boss = true;
    plan.kicks = true;
}
} // namespace kja_malak
