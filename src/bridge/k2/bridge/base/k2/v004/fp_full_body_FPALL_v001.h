#pragma once
// FPALL source-only: a visibility policy, never pose/asset admission.
#include "../../protocol/kja_equipment_v001.h"
namespace kja_fpall {
inline bool full_body_enabled = true;       // [kja] first_person_full_body_blades; 0 rolls back this layer.
inline bool blade_arms_only_enabled = true; // [kja] first_person_blade_arms_only;
constexpr bool one(unsigned c) {
    return c == KJA_W_SABER || c == KJA_W_SHORT || c == KJA_W_MELEE;
}
constexpr bool staff(unsigned c) {
    return c == KJA_W_STAFF || c == KJA_W_MELEE_STAFF;
}
constexpr bool blade_loadout(unsigned r, unsigned l) {
    return (one(r) && (l == KJA_W_NONE || one(l))) || (r == KJA_W_NONE && one(l)) || (staff(r) && l == KJA_W_NONE) ||
           (r == KJA_W_NONE && staff(l));
}
// Equipment-only policy; never changes with attack/block/Force animation state.
constexpr bool arms_only(bool enabled, bool valid, unsigned r, unsigned l) {
    return enabled && valid && blade_loadout(r, l);
}
constexpr bool select(bool enabled, bool first, bool valid, unsigned r, unsigned l, bool presenting) {
    return enabled && first && valid && !presenting && blade_loadout(r, l);
}
constexpr char lower(char c) {
    return c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : c;
}
constexpr bool eq(const char* a, const char* b) {
    if (!a || !b) return false;
    for (unsigned i = 0; i < 65; ++i) {
        if (lower(a[i]) != lower(b[i])) return false;
        if (!a[i]) return true;
    }
    return false;
}
// Names come from the exact FP1 native-layout table. Keep known body leaves; integrated head/eyes/mouth, neck/cuff caps
// and unidentified meshes retain their previous mask. This list cannot admit a model or bypass the live walk.
constexpr bool keep_body_leaf(const char* n) {
    return eq(n, "torso") || eq(n, "torso_geo") || eq(n, "torso_in") || eq(n, "kf_shl_torso") || eq(n, "legs") ||
           eq(n, "robe") || eq(n, "robe01") || eq(n, "robe_geo") || eq(n, "flap") || eq(n, "cape") ||
           eq(n, "robefront") || eq(n, "robeback") || eq(n, "skirtthing") || eq(n, "skirt_geo") || eq(n, "apron_geo") ||
           eq(n, "rshoulder_geo") || eq(n, "lshoulder_geo") || eq(n, "trnm_footl") || eq(n, "trnm_footr") ||
           eq(n, "fm_boots") || eq(n, "rfrarmfur") || eq(n, "rbcpfur") || eq(n, "lfrarmfur") || eq(n, "lbcpfur") ||
           eq(n, "rlegfur") || eq(n, "llegfur") || eq(n, "rfur") || eq(n, "lfurn") || eq(n, "jacketflapnew") ||
           eq(n, "shirtflapnew");
}
constexpr bool hidden(bool legacy_hidden, const char* name, bool full_body) {
    return legacy_hidden && (!full_body || !keep_body_leaf(name));
}
}
