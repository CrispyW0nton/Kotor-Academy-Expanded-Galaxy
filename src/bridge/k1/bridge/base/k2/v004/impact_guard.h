#pragma once
#include <cstring>

namespace kja_dism_impact {
// The retail instant visual expires on its original creature. It must never be
// copied onto a limb or detached from its native owner.
inline bool native_impact(const char* hook, const char* model, int children,
                          bool equipment_checked, bool equipped) {
    return equipment_checked && !equipped && children == 0 &&
           std::strcmp(hook, "impact") == 0 && std::strcmp(model, "v_blaster_imp") == 0;
}
}
