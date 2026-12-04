#pragma once

namespace kja_ranged02 {
struct Close {
    bool committed = false;
    int clearAt = -1;
    int impactAt = 0;
    int strikeEnds = 0;
    int nextStrike = 0;

    bool update(int now, float distance, float enter, float margin, int clearMs, bool visible) {
        if (!committed && visible && distance <= enter) committed = true;
        if (!committed || distance <= enter + margin) {
            clearAt = -1;
        } else if (clearAt < 0) {
            clearAt = now;
        } else if (!strikeEnds && now - clearAt >= clearMs) {
            committed = false;
            clearAt = -1;
        }
        return committed;
    }

    bool begin(int now, int contactMs, int animationMs) {
        if (strikeEnds || now < nextStrike || animationMs <= contactMs) return false;
        impactAt = now + contactMs;
        strikeEnds = now + animationMs;
        return true;
    }

    bool contact(int now) {
        if (!impactAt || now < impactAt || now >= strikeEnds) return false;
        impactAt = 0;
        return true;
    }

    void finish(int now, int recoveryMs) {
        impactAt = strikeEnds = 0;
        nextStrike = now + recoveryMs;
    }
};

inline bool admits(int local, int localLimit, int global, int globalLimit) {
    return local < localLimit && global < globalLimit;
}

inline bool fresh(int now, int last) {
    return now >= last && now - last <= 250;
}
}
