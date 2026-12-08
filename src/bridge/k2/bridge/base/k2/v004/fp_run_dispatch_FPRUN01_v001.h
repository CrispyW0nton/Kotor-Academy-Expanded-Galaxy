#pragma once
#include <initializer_list>
#include "fp_run_motion_FPRUN01_v001.h"
#include "fp_actions_motion_FPACTION02_v001.h"
namespace kja_fprun {
inline bool run_transport(const char* clip, unsigned flags) {
    if (!clip || flags != 0x42u) return false;
    for (auto f : {Family::rifle, Family::single, Family::dual, Family::heavy})
        if (eq(clip, run_name(f))) return true;
    return false;
}
// Combines presentation selection without evaluating a second native clock. Caller retains exact asset binding,
// existing gameplay events, and pose owner.
class Dispatch {
    Selector selector_{};

public:
    void reset() { selector_.reset(); }
    bool running() const { return selector_.running(); }
    kja_fpactions::Command step(const Equipment& e, const Binding& b, const Movement& m, bool visible, bool armed,
                                bool paused, bool busy, bool fired, bool ready, kja_fpactions::Command base) {
        const auto s = selector_.step(e, b, m, visible, armed, paused, busy, fired, ready);
        if (s.run) return {s.clip, s.flags, s.changed};
        if (s.changed && !paused && !base.play && visible && armed && ready) base.play = true;
        return base;
    }
};
}
