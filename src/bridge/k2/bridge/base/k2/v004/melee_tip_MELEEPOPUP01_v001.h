#pragma once
// Cause: MELEE01 tick showed the banner on EVERY change of the sampled tier. A failed feat query returns tier 1, and
// the shared GetHasFeat guard fails for 1-2 frames about once a second in live play (FEATS02 src=fail/feat flips in the
// 20:18 log). So a tier-2/3 player flipped 2->1->2 every second, and each flip re-armed the 2.5 s banner. Every load
// and area change also reset the tier to 0, so the banner came back after each one. Fix: only a successful sample can
// show a tip; each tier's tip shows once. The "seen" bits live in the K2 global number KJA_ML_TIP (bit0 = I, bit1 = II,
// bit2 = III; values 0..7, inside the -128..127 global range), so they are saved with the game and survive loads. A
// process latch also keeps a tip from showing twice in one game session, even when the global is missing (no globalcat
// row) or an older save is loaded. Pure logic (no Windows/K2 types), so tests_MELEEPOPUP01_v001.cpp can run it on its
// own.
#include <cstdint>
namespace kja_meleetip {
enum Mode : int { Off = 0, Once = 1, Legacy = 2 }; // [melee] tip_mode in kja_melee.ini;
inline constexpr const char* global_name = "KJA_ML_TIP";
inline constexpr int all_bits = 7;
// Successful-sample frames on which KJA_ML_TIP could not be read before the tip falls back to the session latch alone.
inline constexpr int unreadable_limit = 300;
inline int bit(unsigned tier) {
    return tier >= 1 && tier <= 3 ? 1 << (tier - 1) : 0;
}
inline int upto(unsigned tier) {
    return tier >= 1 && tier <= 3 ? (1 << tier) - 1 : 0;
} // the tier III text covers I and II
// A value outside 0..127 cannot be one this code wrote (illegal or foreign), so treat it as "nothing seen".
inline int sanitize(int stored) {
    return stored >= 0 && stored <= 127 ? (stored & all_bits) : 0;
}
inline const char* text(unsigned tier) {
    return tier == 3   ? "Unarmed III: attack punches, alt kicks, both grabs; forward/back throws"
           : tier == 2 ? "Unarmed II: attack punches, alt kicks"
                       : "Unarmed I: attack punches; select Unarmed Combat at level-up for kicks";
}
struct State {
    int process_seen = 0; // tips already shown in this game session (never cleared by loads)
    bool global_broken =
        false;          // a KJA_ML_TIP write failed or did not read back (or it stayed unreadable); stop using it
    int unreadable = 0; // consecutive decision frames with an unreadable KJA_ML_TIP
    unsigned legacy_tier = 0;
};
struct Frame {
    bool loading = false;    // ein.loading (tick resets and returns before the tip in this case)
    bool presentable = true; // gameplay is on screen: no GUI (level-up), pause or dialogue. A tip waits until then.
    bool sample_ok = false;  // MELEE02 GetHasFeat queries all succeeded this frame
    unsigned tier = 0;       // 1..3 when sample_ok
    bool global_ok = false;  // KJA_ML_TIP read succeeded
    int global_value = 0;
};
struct Decision {
    unsigned show = 0;
    bool write = false;
    int value = 0;
};
inline Decision step(State& s, Mode mode, const Frame& f) {
    Decision d{};
    if (mode == Legacy) {
        // Every change of the sampled tier (failed samples count as tier 1) shows; loading resets to 0.
        if (f.loading) {
            s.legacy_tier = 0;
            return d;
        }
        const unsigned t = f.sample_ok ? f.tier : 1u;
        if (t != s.legacy_tier) d.show = t;
        s.legacy_tier = t;
        return d;
    }
    if (mode != Once || f.loading || !f.sample_ok || f.tier < 1 || f.tier > 3) return d;
    // Never decide from a failed read: a just-loaded save may already hold the bit. Wait for a readable frame; only a
    // global that stays unreadable for unreadable_limit frames falls back to the once-per-session latch.
    if (f.global_ok)
        s.unreadable = 0;
    else if (!s.global_broken) {
        if (++s.unreadable < unreadable_limit) return d;
        s.global_broken = true;
    }
    const int stored = f.global_ok ? sanitize(f.global_value) : 0;
    const int seen = stored | s.process_seen;
    const int want = upto(f.tier);
    if (seen & bit(f.tier)) {
        // Already shown (this save or this session). Persist it into this save if the save lacks it. No banner.
        if (f.global_ok && !s.global_broken && (stored | want) != stored) {
            d.write = true;
            d.value = stored | want;
        }
        s.process_seen |= want;
        return d;
    }
    if (!f.presentable) return d; // defer: never spend the one showing behind the level-up screen or a dialogue
    d.show = f.tier;
    s.process_seen |= want;
    if (f.global_ok && !s.global_broken) {
        d.write = true;
        d.value = stored | want;
    }
    return d;
}
// After the caller's write + read-back: a failed or non-round-tripping write disables further writes this session.
inline void wrote(State& s, bool ok) {
    if (!ok) s.global_broken = true;
}
}
