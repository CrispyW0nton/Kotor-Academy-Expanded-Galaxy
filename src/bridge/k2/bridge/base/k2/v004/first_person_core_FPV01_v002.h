#pragma once
//  HOLSTER01 holster Gobs: a child Gob owned by HOLSTER01 (identity from its registry) that hangs at one of the kjk stow
// nodes is hidden in first person, so first person looks exactly as in 13l.
//  Stow nodes from the kjk engine's holster system (https://github.com/kjk-engine/kjk, commit 878bf7c8, crates/game/src/
//  holster_core_HOLSTER01_v001.h, LICENSE_KJK_v001.txt), used with permission.
#include "first_person_core_FPV01_v001.h"
namespace kja_fpv01 {
inline bool holster_node(const char* name) {
    return name && (!_stricmp(name, "pelvis_g") || !_stricmp(name, "rthigh_g") || !_stricmp(name, "lthigh_g") ||
                    !_stricmp(name, "torso_g") || !_stricmp(name, "torsoupr_g") || !_stricmp(name, "pelvis") ||
                    !_stricmp(name, "fore_body") || !_stricmp(name, "r_thigh") || !_stricmp(name, "l_thigh"));
}
// owned = HOLSTER01's registry owns this exact child Gob. A K2 or mod attachment at the same node is never hidden by
// this rule.
inline bool holster_socket(const char* name, bool owned) {
    return owned && holster_node(name);
}
}
