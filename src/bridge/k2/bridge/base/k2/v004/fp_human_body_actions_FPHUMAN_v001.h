#pragma once
#include "../../protocol/kja_equipment_v001.h"
namespace kja_fphuman {
// Enable only with FPALL's per-body exported clips. Native rows keep their real skin/sleeves/gloves; this never admits
// a private replacement scene.
inline bool body_clip_route = false;
inline bool heavy_flourish = true; // [kja] flourish_heavy13k, default on
inline bool heavy_tipup = true;    // flourish_heavy13l=0 restores13k
inline const char* flourish_clip(uint32_t right, uint32_t left) {
    if (right == KJA_W_PISTOL)
        return left == KJA_W_PISTOL ? "fp_dual_spin" : left == KJA_W_NONE ? "fp_pst_spin" : nullptr;
    if (left != KJA_W_NONE) {
        const bool r = right == KJA_W_SABER || right == KJA_W_SHORT;
        const bool l = left == KJA_W_SABER || left == KJA_W_SHORT;
        return r && l ? "fp_dualsbr_flr" : nullptr;
    }
    if (right == KJA_W_SABER || right == KJA_W_SHORT) return "fp_sbr_flr";
    if (right == KJA_W_STAFF) return "fp_staff_flr";
    if (right == KJA_W_RIFLE) return "fp_rfl_flr";
    if (right == KJA_W_SNIPER) return "fp_dsr_flr";
    if (right == KJA_W_HEAVY && heavy_flourish)
        return heavy_tipup ? "fp_hvy13l" : "fp_hvy_flr"; // Empty left hand already required above
    return nullptr;
}
}
