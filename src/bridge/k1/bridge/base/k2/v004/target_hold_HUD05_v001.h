// Steadier enemy target bar. Pure, pointer-free, no native calls. Root cause: with the weapon drawn, INPUT02 shows
// HUD02's automatic pick (aim_hostile). In melee the pick drops to none for a few hundred ms between swings and comes
// back to the SAME enemy (55 such gaps, median 480 ms, 34 under 600 ms), so the bar blinks. Policy: when the pick drops
// to none, keep the last hostile for hold_ms while it is the same entity generation, alive, still native-valid (focus
// list, LOS, area, hostility; checked by the adapter) and within 1.2x the range it was engaged at (max of its last
// picked distance and the weapon fallback range). A new pick replaces it at once (HUD02's own 120 ms challenger
// hysteresis already applies). Death, invalidity or range ends the hold immediately.
#pragma once
#include "hud_target_core_HUD02_v001.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kja_hud05 {
using kja_hud02::Key;
constexpr uint32_t none = kja_hud02::none;
enum class End : uint8_t { none, reacquired, replaced, expired, dead, invalid, range, reset };
inline const char* end_name(End e) {
    switch (e) {
        case End::reacquired: return "reacquired";
        case End::replaced: return "replaced";
        case End::expired: return "expired";
        case End::dead: return "dead";
        case End::invalid: return "invalid";
        case End::range: return "range";
        case End::reset: return "reset";
        default: return "none";
    }
}
// found: the key (id AND generation) is in this frame's CB01 entity list. Alive: KJA_CB_ALIVE and hp>0. Valid: the
// adapter's native checks pass. dist_m: player feet to target feet, K2 metres.
struct Probe {
    bool found = false, alive = false, valid = false;
    float dist_m = 0;
};
constexpr float range_slack = 1.2f;
struct Hold {
    Key held{};
    float seen_m = 0;
    uint64_t lost = 0;
    bool holding = false;
    // Set by step when an active hold ends (for the INPUT02 hold log line); cleared at the next step.
    End ended = End::none;
    uint32_t ended_id = none;
    uint64_t ended_ms = 0;
    void finish(End why, uint64_t ms) {
        if (holding) {
            ended = why;
            ended_id = held.id;
            ended_ms = ms >= lost ? ms - lost : 0;
        }
        holding = false;
        lost = 0;
    }
    // Reports End::reset (once) only when a hold was active; a repeated reset never re-reports.
    void reset(uint64_t ms = 0) {
        ended = End::none;
        ended_id = none;
        ended_ms = 0;
        finish(End::reset, ms);
        held = {};
        seen_m = 0;
    }
    // automatic: HUD02's pick this frame. look(Key,bool held) -> Probe; the adapter runs its native validity checks
    // only when held=true (the pick itself only needs found/dist_m). hold_ms 0 = c006 behaviour (no hold, no state
    // kept).
    template <class Look> Key step(Key automatic, uint32_t hold_ms, float fallback_m, uint64_t ms, Look look) {
        ended = End::none;
        ended_id = none;
        ended_ms = 0;
        if (automatic.id != none) {
            if (holding) finish(automatic == held ? End::reacquired : End::replaced, ms);
            const Probe p = look(automatic, false);
            held = automatic;
            seen_m = p.found && std::isfinite(p.dist_m) && p.dist_m > 0 ? p.dist_m : 0;
            return automatic;
        }
        if (!hold_ms || held.id == none) {
            reset(ms);
            return automatic;
        }
        const Probe p = look(held, true);
        End why = End::none;
        if (!p.found || !p.valid)
            why = End::invalid;
        else if (!p.alive)
            why = End::dead;
        else {
            const float limit =
                range_slack * std::max(seen_m, std::isfinite(fallback_m) && fallback_m > 0 ? fallback_m : 0.f);
            if (!std::isfinite(p.dist_m) || p.dist_m < 0 || p.dist_m > limit) why = End::range;
        }
        if (why == End::none) {
            if (!holding) {
                holding = true;
                lost = ms;
            }
            if (ms >= lost && ms - lost < hold_ms) return held;
            why = End::expired;
        }
        finish(why, ms);
        held = {};
        seen_m = 0;
        return automatic;
    }
};
// The INPUT02 selection (Force target, FTGT01 cone fallback, interaction focus) always takes the RAW pick; only the
// drawn enemy bar (HUD02 runtime.target) shows the held key, and only while the selection itself followed the automatic
// pick to none (drawn, not a manual selection). Selected = the key INPUT02 chose from the raw pick; raw = HUD02's pick;
// shown = Hold::step(raw,...).
inline Key present(Key selected, Key raw, Key shown, bool drawn, bool manual) {
    if (drawn && !manual && selected.id == none && raw.id == none && shown.id != none) return shown;
    return selected;
}
}
