#pragma once
#include "fp_weapon_actions_FPACTION01_v001.h"
namespace kja_tpaction {
inline const char* name(kja_fpaction::Action a) {
    using A = kja_fpaction::Action;
    switch (a) {
        case A::inspect: return "kja_tp_inspect";
        case A::heat_in: return "kja_tp_heat_in";
        case A::heat_hold: return "kja_tp_heat";
        case A::heat_out: return "kja_tp_heat_out";
        default: return nullptr;
    }
}
inline bool lower_priority(unsigned group, float blend, float flourish, float cast, float firing, float fp) {
    return group >= 1 && group <= 3 && blend == 1.f && flourish <= 0 && cast <= 0 && firing <= 0 && fp <= 0;
}
inline bool play_target(uintptr_t target) {
    return target == uintptr_t(0x004e3270);
}
inline bool may_start(unsigned existing_named_runs) {
    return existing_named_runs == 0;
}
struct RunLease {
    uintptr_t gob = 0, model = 0, root = 0, run = 0, clip = 0;
    uint32_t frame = 0;
    bool matches(uintptr_t g, uintptr_t m, uintptr_t rt, uintptr_t r, uintptr_t c, unsigned count) const {
        return gob && run && gob == g && model == m && root == rt && run == r && clip == c && count == 1;
    }
    void clear() { *this = {}; }
};
}
