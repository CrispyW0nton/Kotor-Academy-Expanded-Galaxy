#pragma once

#include <cstdint>

namespace kja_classic_passive {
constexpr uint64_t quiet_ms = 350;

struct Sample {
    bool original_ready = false;
    bool native_travel = false;
    bool focused = false;
    bool ordinary_world = false;
    bool valid_actor = false;
    bool real_hostile_combat = false;
    bool queue_busy = false;
    bool raw_input_held = false;
    bool native_axes_idle = false;
    uint32_t actor = 0;
    uint32_t visit = 0;
    uint64_t now_ms = 0;
};

struct QuietWindow {
    bool tracking = false;
    uint32_t actor = 0;
    uint32_t visit = 0;
    uint64_t begin_ms = 0;

    bool allows(const Sample& sample) {
        if (!sample.native_travel) {
            tracking = false;
            return sample.original_ready;
        }
        if (!sample.original_ready || !sample.focused || !sample.ordinary_world || !sample.valid_actor) {
            tracking = false;
            return false;
        }
        // Real native combat keeps the prior trait heartbeat path.
        if (sample.real_hostile_combat) {
            tracking = false;
            return true;
        }
        if (sample.queue_busy || sample.raw_input_held || !sample.native_axes_idle) {
            tracking = false;
            return false;
        }
        if (!tracking || sample.actor != actor || sample.visit != visit || sample.now_ms < begin_ms) {
            tracking = true;
            actor = sample.actor;
            visit = sample.visit;
            begin_ms = sample.now_ms;
        }
        return sample.now_ms - begin_ms >= quiet_ms;
    }
};
} // namespace kja_classic_passive
