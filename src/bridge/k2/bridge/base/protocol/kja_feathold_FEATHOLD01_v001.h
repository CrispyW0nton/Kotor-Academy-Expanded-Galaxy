#pragma once
// Pure header: no Windows/K2 types, C++14-safe.
//
// Problem: the shared GetHasFeat query (kja_melee_feat_native::has: VM ACTION 285, idle-VM / depth / byte guards) fails
// for 1-2 frames about every 1.1 s in live play (186 and 101 failed bursts per session). Every caller turned a failed
// frame into "no feats": MELEE02's unarmed tier fell to 1 (kicks/grabs refused for that frame) and FEATS02's acrobatics
// feats fell to Feats{ok=false} (VERT01 acrobatics level back to the base, strikes/evasive/advanced bits dropped).
// MELEEPOPUP01 fixed only the banner.
//
// Rule: a frame whose query failed keeps the LAST GOOD sample of the SAME actor, for at most max_hold consecutive
// failed frames ([kja] feat_hold_frames, default 120 = about 2 s). Beyond that, or with no good sample yet, or after an
// actor change / reset (loading, player swap, area epoch). A successful frame always publishes its own sample at once,
// so a real feat change propagates on the first successful frame (bounded by the failure burst length + 1 frames).
#include <cstdint>

namespace kja_feathold {
constexpr unsigned DefaultMaxHold = 120u; // frames; the measured live bursts are 1-2 frames
constexpr unsigned MaxHoldLimit = 600u;   // [kja] feat_hold_frames is clamped to 0..600
inline unsigned clamp_hold(long long v) {
    return v<0 ? 0u : v>(long long) MaxHoldLimit ? MaxHoldLimit : unsigned(v);
}
struct Stats {
    uint32_t held = 0;    // failed frames answered with the last good sample
    uint32_t bursts = 0;  // runs of consecutive failed frames
    uint32_t longest = 0; // longest run seen
    uint32_t expired = 0; // runs that outlasted max_hold (fell back to the fail-closed value)
    uint32_t cold = 0;    // failed frames with no good sample to hold (fail closed)
    uint32_t resets = 0;  // resets/actor changes that dropped a held sample
};
template <class T> struct Hold {
    T last{};
    bool have = false;
    uint32_t key = 0;
    unsigned run = 0;
    unsigned max_hold = DefaultMaxHold;
    Stats stats{};
    void reset() {
        if (have) ++stats.resets;
        have = false;
        run = 0;
    }
    // One decision per frame. Ok: every query of this frame succeeded; value: this frame's sample (meaningful when ok);
    // k: identity of the sampled actor; fail_value: what the caller used for a failed frame before FEATHOLD01. Returns
    // the value to use this frame; *held_out (optional) says whether the last good sample was substituted.
    T step(bool ok, const T& value, uint32_t k, const T& fail_value, bool* held_out = nullptr) {
        if (held_out) *held_out = false;
        if (have && k != key) {
            ++stats.resets;
            have = false;
            run = 0;
        }
        if (ok) {
            run = 0;
            last = value;
            have = true;
            key = k;
            return value;
        }
        ++run;
        if (run == 1) ++stats.bursts;
        if (run > stats.longest) stats.longest = run;
        if (have && max_hold && run <= max_hold) {
            ++stats.held;
            if (held_out) *held_out = true;
            return last;
        }
        if (!have)
            ++stats.cold;
        else if (run == max_hold + 1u)
            ++stats.expired;
        return fail_value;
    }
};
} // namespace kja_feathold
