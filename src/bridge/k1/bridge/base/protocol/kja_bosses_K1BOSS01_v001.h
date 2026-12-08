#pragma once
#include "kja_malak_MALAKAI01_v001.h"

namespace kja_k1boss {
enum class Fight { none, calo_hangar, calo_final, bandon };
constexpr char CaloCarrier[] = "calo_hunter01";
constexpr char BandonCarrier[] = "bandon_tact01";

inline bool foundry_calo(const char* module, const char* tag, unsigned appearance) {
    return appearance == 13 && kja_e08b::equal(module, "kja_foundry") && kja_e08b::equal(tag, "tm02_calo");
}

inline Fight match(const char* module, const char* tag, unsigned appearance) {
    using kja_e08b::equal;
    if (appearance == 13) {
        if (equal(module, "tar_m08aa") && equal(tag, "Calo082")) return Fight::calo_hangar;
        if (foundry_calo(module, tag, appearance) || (equal(module, "tat_m18ac") && equal(tag, "bp_calo_ambush_2")) ||
            (equal(module, "kas_m24aa") && equal(tag, "kas_calo")) ||
            (equal(module, "korr_m36aa") && (equal(tag, "kor_calo") || equal(tag, "CaloNord"))) ||
            ((equal(module, "manm28aa") || equal(module, "tat_m18ab")) && equal(tag, "CaloNord")))
            return Fight::calo_final;
    }
    if (appearance == 184 && ((equal(module, "tat_m18ac") && equal(tag, "tat_bandon")) ||
                              (equal(module, "kas_m24aa") && equal(tag, "kas_bandon")) ||
                              (equal(module, "korr_m36aa") && equal(tag, "kor_bandon")) ||
                              (equal(module, "manm28aa") && equal(tag, "g_bandon"))))
        return Fight::bandon;
    return Fight::none;
}

inline bool hands(Fight fight, const kja_loadout& load) {
    if (fight == Fight::bandon) return load.right.weapon_class == KJA_W_STAFF && load.left.weapon_class == KJA_W_NONE;
    return (fight == Fight::calo_final || fight == Fight::calo_hangar) && load.right.weapon_class == KJA_W_PISTOL &&
           load.left.weapon_class == KJA_W_PISTOL && load.right.base_item == 13 && load.left.base_item == 13;
}

inline void tune(Fight fight, kja_enemy_cfg::Profile& p) {
    p.template_floor = false;
    if (fight == Fight::bandon) {
        p.force_auto = true;
        p.force_allow = kja_malak::ForceMask;
        p.ngest = 1;
        p.gestures[0] = kja_malak::Choke;
    } else {
        p.regular_jumps = false;
        p.kicks = false;
    }
}

inline void apply(Fight fight, kja_enemy_cfg::Plan& plan) {
    using namespace kja_npc_core;
    const bool bandon = fight == Fight::bandon;
    kja_enemy_cfg::set_type(plan.npc_type, bandon ? BandonCarrier : CaloCarrier);
    if (bandon) {
        plan.rank = RANK_CAPTAIN;
        plan.style = SS_STAFF;
        plan.styles_known = uint8_t(1u << SS_STAFF);
        plan.stats[0] = 5;
        plan.stats[1] = 5;
    }
}
} // namespace kja_k1boss
