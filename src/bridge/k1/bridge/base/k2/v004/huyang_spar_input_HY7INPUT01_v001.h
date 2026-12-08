#pragma once
#include <cstdint>

namespace kja_hy7input {
struct Decision {
    bool combat_click = false, request_draw = false, release_attack_mask = false;
};

struct State {
    uint32_t opponent = 0;
    bool observed = false, button = false, previous_drawn = false, pending_draw = false, fresh_held_press = false;

    bool pressed(bool down) const { return observed && down && !button; }

    Decision step(uint32_t tutor, bool down, bool drawn, bool blocked) {
        const bool changed = tutor != opponent;
        const bool press = pressed(down);
        const bool just_drawn = drawn && !previous_drawn;
        observed = true;
        button = down;
        previous_drawn = drawn;
        if (changed) {
            opponent = tutor;
            pending_draw = tutor && !drawn;
            fresh_held_press = false;
        }
        if (!tutor) return {};
        if (!down || blocked) fresh_held_press = false;
        if (press && !drawn && !blocked) {
            pending_draw = true;
            fresh_held_press = true;
        }
        const bool forward = drawn && (fresh_held_press || (press && just_drawn && !blocked));
        if (drawn) {
            pending_draw = false;
            fresh_held_press = false;
        }
        return {true, pending_draw && !blocked, forward};
    }
};

inline bool native_click(bool pressed, bool combat_click) {
    return pressed && !combat_click;
}
}
