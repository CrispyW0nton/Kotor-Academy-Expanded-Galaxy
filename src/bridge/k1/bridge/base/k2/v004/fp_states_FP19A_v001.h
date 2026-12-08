#pragma once
#include "fp_states_FP18_v001.h"
namespace kja_fp19 {
using Family = kja_fprun::Family;
using Action = kja_fpauthored::Action;
using HeatSink = bool (*)(bool, Family);
inline HeatSink heat_sink = nullptr;
using Trace = void (*)(const char*, ...);
inline Trace trace = nullptr;
// Authored accent seconds; pistol/dual catch markers are measured separately.
inline double catch_seconds(Family f, Action a) {
    if (a == Action::flourish_disruptor) return 2.6 * .53;
    if (a == Action::flourish_bowcaster) return 2.8 * .52;
    return f == Family::single  ? 4.933333333
           : f == Family::dual  ? 4.933333333
           : f == Family::heavy ? 3.0 * .52
                                : 2.4 * .53;
}
inline bool flourish(Action a) {
    return a == Action::spin || a == Action::flourish_disruptor || a == Action::flourish_bowcaster;
}

// Profiles are explicit source contracts, never inferred from a weapon family. 1=P01 fast two-turn release/catch;
// 2=DD02 independent hand releases; 3=RI01 receiver check. These are presentation events, not damage authority.
struct Marker {
    double seconds;
    kja_fp18::Cue cue;
};
inline bool source_profile(unsigned p, Family f) {
    return (p == 1 && f == Family::single) || (p == 2 && f == Family::dual) || (p == 3 && f == Family::rifle);
}
inline unsigned source_markers(unsigned p, const Marker*& out) {
    using C = kja_fp18::Cue;
    static constexpr Marker p01[] = {{46. / 24., C::spin}, {58. / 24., C::spin}, {78. / 24., C::catch_weapon}};
    static constexpr Marker dd02[] = {{1.25, C::spin},  {1.70, C::spin},         {1.975, C::spin},
                                      {2.425, C::spin}, {2.85, C::catch_weapon}, {3.30, C::catch_weapon}};
    static constexpr Marker ri01[] = {
        {.65, C::spin}, {1.25, C::catch_weapon}, {4.35, C::spin}, {5.05, C::catch_weapon}};
    if (p == 1) {
        out = p01;
        return 3;
    }
    if (p == 2) {
        out = dd02;
        return 6;
    }
    if (p == 3) {
        out = ri01;
        return 4;
    }
    out = nullptr;
    return 0;
}

class Foley {
    uint64_t owner_ = 0, frame_ = 0, serial_ = 0;
    Family family_ = Family::rifle;
    Action action_ = Action::none;
    kja_fp9::Phase phase_ = kja_fp9::Phase::hidden;
    double cursor_ = 0;
    bool caught_ = false;
    unsigned pulse_ = ~0u, marker_mask_ = 0, profile_ = 0;

public:
    void reset() { *this = {}; }
    void step(uint64_t owner, uint64_t frame, Family family, kja_fp9::Phase phase, Action action, double cursor,
              bool paused, uint64_t serial = 0, bool authored_clock = false, bool heavy_arch = false,
              unsigned foley_profile = 0) {
        if (!owner || !frame || paused) return;
        if (owner_ != owner || family_ != family) {
            reset();
            owner_ = owner;
            family_ = family;
        }
        if (frame_ == frame) return;
        frame_ = frame;
        if (phase != phase_) {
            if (phase == kja_fp9::Phase::draw) kja_fp18::emit(kja_fp18::Cue::draw, family);
            if (phase == kja_fp9::Phase::holster) kja_fp18::emit(kja_fp18::Cue::holster, family);
            if (trace && (phase == kja_fp9::Phase::draw || phase == kja_fp9::Phase::holster))
                trace("FP19A phase=%u family=%u", unsigned(phase), unsigned(family));
            phase_ = phase;
        }
        const bool start =
            action != action_ || cursor + 1e-6 < cursor_ || (serial && serial != serial_) || foley_profile != profile_;
        serial_ = serial;
        profile_ = foley_profile;
        const bool timed = authored_clock && source_profile(foley_profile, family) && action == Action::spin;
        const bool arch = heavy_arch && authored_clock && family == Family::heavy && action == Action::spin;

        if (timed) {
            if (start) marker_mask_ = 0;
            const Marker* markers = nullptr;
            const unsigned count = source_markers(foley_profile, markers);
            int current = -1;
            for (unsigned n = 0; n < count; ++n) {
                const unsigned bit = 1u << n;
                if (!(marker_mask_ & bit) && cursor + 1e-7 >= markers[n].seconds) {
                    marker_mask_ |= bit;
                    // A stalled/mid-action renderer consumes stale events. Emit only the newest current accent, never a burst of
                    // historical catches or spins.
                    if (cursor - markers[n].seconds <= .1000001) current = int(n);
                }
            }
            if (current >= 0) kja_fp18::emit(markers[current].cue, family);
        } else {
            if (flourish(action) && start) {
                caught_ = false;
                pulse_ = ~0u;
                if (!arch) kja_fp18::emit(kja_fp18::Cue::spin, family);
            }
            // Exact approved frame30 onset and frame77 stop in a 24fps, 4s action.
            if (arch && cursor >= 29. / 24. && cursor < 76. / 24.) {
                const unsigned pulse = unsigned((cursor - 29. / 24.) / .25 + 1e-7);
                // At most one current grain: never catch up missed sound bursts on a hitch.
                if (pulse != pulse_) {
                    pulse_ = pulse;
                    kja_fp18::emit(kja_fp18::Cue::arch_spin, family);
                }
            }
            if (flourish(action) && !caught_ && cursor >= (arch ? 76. / 24. : catch_seconds(family, action))) {
                caught_ = true;
                kja_fp18::emit(arch ? kja_fp18::Cue::arch_stop : kja_fp18::Cue::catch_weapon, family);
            }
            if (!flourish(action)) {
                caught_ = false;
                pulse_ = ~0u;
            }
        }
        if (!timed) marker_mask_ = 0;
        // Out is entered only on verified HEAT01 recovery; stale/foreign heat yields idle.
        if (start && kja_fp18::foley && heat_sink) {
            if (action == Action::heat_in) heat_sink(false, family);
            if (action == Action::heat_out) heat_sink(true, family);
        }
        action_ = action;
        cursor_ = cursor;
    }
};
}
