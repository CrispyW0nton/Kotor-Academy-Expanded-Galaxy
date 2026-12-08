#pragma once
#include "fp_handling_FP9_v001.h"
namespace kja_fp18 {
using Family = kja_fprun::Family;
using Action = kja_fpauthored::Action;
// A presentation failure may never indefinitely suppress gameplay input. This clock is sampled by the input producer,
// independently of HUD traversal.
class DrawGate {
    uint64_t owner_ = 0, start_ = 0;
    bool drawn_ = false, complete_ = false;

public:
    bool step(uint64_t owner, uint64_t now, bool drawn, bool drawing, bool ready, unsigned draw_ms) {
        if (!owner || !drawn) {
            owner_ = owner;
            drawn_ = false;
            complete_ = false;
            return false;
        }
        if (owner_ != owner || !drawn_) {
            owner_ = owner;
            start_ = now;
            drawn_ = true;
            complete_ = false;
        }
        if (ready) complete_ = true;
        if (now < start_ || now - start_ >= uint64_t(draw_ms) + 200) complete_ = true;
        return drawing && !complete_;
    }
};
// INPUT02 deliberately latches a press begun during the 1 toggle until release. A mapped blaster draw is the narrow
// exception: release only that draw-owned latch at ready/watchdog, keeping menu/Force/stun/holster suppression intact.
class DrawLatch {
    uint64_t owner_ = 0;
    bool drawn_ = false, pending_ = false;

public:
    bool step(uint64_t owner, bool drawn, bool down, bool toggle, bool blocked, bool drawing, bool active, bool busy) {
        if (owner_ != owner) {
            owner_ = owner;
            drawn_ = drawn;
            pending_ = false;
        }
        if (!active || busy || !down || !drawn) {
            drawn_ = drawn;
            pending_ = false;
            return false;
        }
        if ((!drawn_ || toggle) && blocked) pending_ = true;
        drawn_ = drawn;
        if (pending_ && !drawing && !toggle) {
            pending_ = false;
            return true;
        }
        return false;
    }
};
enum class Cue { draw, holster, spin, catch_weapon, mode, arch_spin, arch_stop };
using Sink = bool (*)(Cue, Family);
inline Sink sink = nullptr;
inline bool foley = true;
inline bool emit(Cue cue, Family f) {
    return foley && sink ? sink(cue, f) : false;
}
inline bool blaster_dispatch(bool first, bool ranged, bool enabled, bool drawn, bool admitted) {
    return first && ranged && enabled && drawn && admitted;
}
inline const char* sound(Cue c, Family f) {
    if (c == Cue::arch_spin) return "k26_harchspin";
    if (c == Cue::arch_stop) return "k26_harchstop";
    const unsigned n = f == Family::single || f == Family::dual ? 0 : f == Family::heavy ? 2 : 1;
    static const char* names[3][5] = {{"k18_pdraw", "k18_pholster", "k18_pspin", "k18_pcatch", "k18_click"},
                                      {"k18_rdraw", "k18_rholster", "k18_rspin", "k18_rcatch", "k18_click"},
                                      {"k18_hdraw", "k18_hholster", "k18_hspin", "k18_hcatch", "k18_click"}};
    return names[n][unsigned(c)];
}
class Foley {
    uint64_t owner_ = 0, frame_ = 0;
    kja_fp9::Phase phase_ = kja_fp9::Phase::hidden;
    Action action_ = Action::none;
    bool caught_ = false, gesture_ = false;

public:
    void reset() { *this = {}; }
    void step(uint64_t owner, uint64_t frame, Family family, kja_fp9::Phase phase, Action action, double cursor,
              double duration, bool paused, bool gesture = false) {
        if (!owner || !frame || paused) return;
        if (owner_ != owner) {
            reset();
            owner_ = owner;
        }
        if (frame_ == frame) return;
        frame_ = frame;
        if (phase != phase_) {
            if (phase == kja_fp9::Phase::draw)
                emit(Cue::draw, family);
            else if (phase == kja_fp9::Phase::holster)
                emit(Cue::holster, family);
            phase_ = phase;
        }
        const bool spin = action == Action::spin || action == Action::inspect || gesture;
        const bool was = action_ == Action::spin || action_ == Action::inspect || gesture_;
        if (spin && (!was || action != action_)) {
            caught_ = false;
            emit(Cue::spin, family);
        }
        if (spin && !caught_ && duration > 0 && cursor >= duration * .82) {
            caught_ = true;
            emit(Cue::catch_weapon, family);
        }
        if (!spin) caught_ = false;
        action_ = action;
        gesture_ = gesture;
    }
};
}
