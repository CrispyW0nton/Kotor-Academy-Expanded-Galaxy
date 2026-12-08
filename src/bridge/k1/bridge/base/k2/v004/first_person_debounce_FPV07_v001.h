#pragma once
// The VERT02/05 render path already holds its cached camera block through such a blip (Runtime::render_sample:
// PeerHealth.stale_ms 250, cache age <= KJA_STALE_MS + 250), but fpv01_boundary required a fresh block, so FPV01 ran
// off and on: the body was restored, the full HUD drew and the 3P camera showed for two video frames. This core
// debounces only the freshness term of the FPV01 boundary.
//   - every other term (Live, active, Action, owner, focus, pause, GUI, script, alive, JA flags) releases at once.
//   - an invalid pose releases at once (never a staleness blip).
//   - a stale block holds FP only when FP was already on, for under hold_ms since the first stale observation and while
//     the block itself is at most KJA_STALE_MS + hold_ms old; past that it is a real loss and FPV01 restores as before.
//   - FP never starts on a stale block; hold_ms 0 is the c007 behaviour exactly.
// Pure: no Windows, no game memory. The bridge feeds QPC milliseconds; tests replay the logged frames.
#include <cstdint>
#include "first_person_core_FPV01_v001.h"
namespace kja_fpv07 {
constexpr double max_hold_ms = 250.0; // the render path's own stale hold; a longer FP hold could never render
inline double clamp_hold(int ms) {
    return ms <= 0 ? 0.0 : ms >= int(max_hold_ms) ? max_hold_ms : double(ms);
}
struct Debounce {
    double hold_ms = max_hold_ms; // [kja] first_person_stale_hold_ms (0..250, default 250; 0 = c007 behaviour)
    bool on = false;              // the boundary was true at the last evaluation (live or held)
    bool holding = false;         // inside a stale blip, FP held
    double stale_since = 0;       // ms clock of the first stale observation of this blip
    // Edge counters and the last values for the bridge's KjaFrame report (never logged from render paths).
    uint32_t holds = 0, recovered = 0, expired = 0, released = 0, refused = 0, torn = 0;
    double hold_age = 0, last_held_ms = 0, max_held_ms = 0, last_age = 0;
    void reset() {
        on = holding = false;
        stale_since = 0;
    }
    double held(double now) const { return holding && now > stale_since ? now - stale_since : 0.0; }
    // wanted: every FPV01 term except freshness. age_ms: JA block age. pose_ok: kja::valid_pose(block).
    bool step(bool wanted, double age_ms, bool pose_ok, double now_ms) {
        last_age = age_ms;
        if (!wanted || !pose_ok) {
            if (holding) {
                ++released;
                last_held_ms = held(now_ms);
            }
            reset();
            return false;
        }
        if (age_ms <= KJA_STALE_MS) {
            if (holding) {
                ++recovered;
                last_held_ms = held(now_ms);
                if (last_held_ms > max_held_ms) max_held_ms = last_held_ms;
            }
            holding = false;
            stale_since = 0;
            on = true;
            return true;
        }
        if (!on || hold_ms <= 0) {
            if (on) ++refused;
            reset();
            return false;
        } // never start FP on a stale block
        if (!holding) {
            holding = true;
            stale_since = now_ms;
            ++holds;
            hold_age = age_ms;
        }
        const double h = held(now_ms);
        if (h < hold_ms && age_ms <= KJA_STALE_MS + hold_ms) return true;
        ++expired;
        last_held_ms = h;
        reset();
        return false; // real loss: FPV01 restores body, HUD and camera
    }
};
// fpv01_boundary's final composition.
inline bool boundary(Debounce& d, bool live, bool active, bool action, bool owner, bool focus, bool paused, bool gui,
                     bool scripted, bool alive, double age_ms, bool pose_ok, uint32_t flags, double now_ms) {
    const bool wanted = kja_fpv01::wants(live, active, action, owner, focus, paused, gui, scripted, alive, true, flags);
    return d.step(wanted, age_ms, pose_ok, now_ms);
}
}
