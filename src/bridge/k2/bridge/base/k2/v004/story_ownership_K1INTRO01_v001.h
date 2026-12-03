#pragma once
#include "../../protocol/kja_scripted_DLG01_v001.h"

namespace kja_intro {
inline bool dialogue(unsigned reason) {
    return reason == KJA_SCRIPT_SERVER_DIALOGUE || reason == KJA_SCRIPT_CLIENT_DIALOGUE ||
           reason == KJA_SCRIPT_STUNT;
}

inline bool lead_in(unsigned reason) {
    return reason == KJA_SCRIPT_MOVIE || reason == KJA_SCRIPT_CUTSCENE ||
           reason == KJA_SCRIPT_APPROACH;
}

inline bool scene(unsigned reason) {
    return reason != KJA_SCRIPT_APPROACH && (dialogue(reason) || lead_in(reason));
}

struct Entry {
    unsigned long long quiet_since = 0;
    unsigned active = 0;
    unsigned completed = 0;

    void reset(unsigned long long now) {
        quiet_since = now;
        active = completed = 0;
    }

    void observe(unsigned reason, unsigned long long now) {
        if (dialogue(reason)) {
            active = reason;
        } else if (reason == KJA_SCRIPT_MOVIE || (lead_in(reason) && !active)) {
            active = 0;
            completed = 0;
        } else if (!reason && active) {
            completed = active;
            active = 0;
        }
        if (reason) quiet_since = now;
    }

    bool may_release(unsigned reason, unsigned long long now, unsigned quiet_ms) const {
        return !reason && (completed || (now >= quiet_since && now - quiet_since >= quiet_ms));
    }
};
}
