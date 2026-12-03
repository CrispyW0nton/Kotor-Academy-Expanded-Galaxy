#pragma once
#include "blastfeel02_policy_v002.h"

namespace blastfeel02_camera {
inline kja_blastfeel02::CameraPulse pulse;
inline float visual_pitch() {
    if (host.gui || host.paused || !control.active || control.combat_mode != KJA_COMBAT_ACTION) {
        pulse.clear();
        return 0.f;
    }
    return float(pulse.sample(GetTickCount64()));
}
}
