#pragma once
// Shared pure header: k2/v004/enemy_brain_ENEMYAI05_v003.h resolves a chain per slot and role (cached per model) and
// k2/v004/tests_ENEMYAI05_v003.cpp checks every chain against the measured model animation lists. No engine, no
// globals.
//
// Measured by tools/verify_presentation_ENEMYAI05_v003.py: ctaunt2 exists on 1 of 69 models, g0a1/g0a2 are missing on
// 23, creadyr on 15, ctaunt on 25, cspasm on 23, cdodgeg on 21. The party-style droid models (p_t3m4, p_g0t0,
// c_senball, c_minefloating -> c_senball) use player clip names (pause1, walk, run, taunt, spasm, g8a1/g8a2, g5r1,
// walkback); c_drdminelg has `cready` instead of `creadyr`. The JA bodies cannot help: the hidden JA bodies
// (runtime/ja/base: assassin_droid -> its own 41-entry GLA, weequay -> _humanoid) contain none of these names; the
// clips play on the K2 body. Want (INI) -> measured role substitutes -> INI fallback -> its substitutes; first name the
// model has wins, cached.
#include "kja_brain_ENEMYAI05_v002.h"
#include <cstring>

namespace kja_clips3 {
enum Role : int {
    R_HOLD = 0,
    R_WALK,
    R_RUN,
    R_TELL,
    R_TELL_GAP,
    R_TELL_HEAVY,
    R_TELL_BASH,
    R_STRIKE_A,
    R_STRIKE_B,
    R_CAST,
    R_BACKSTEP,
    R_INJURED,
    R_STAGGER,
    R_STAGGER_B,
    R_CUE,
    R_AIM,
    R_COUNT,
    R_NONE = -1
};
inline const char* role_name(int r) {
    static const char* n[] = {"hold",      "walk",      "run",      "tell", "tell_gap", "tell_heavy",
                              "tell_bash", "strike_a",  "strike_b", "cast", "backstep", "injured",
                              "stagger",   "stagger_b", "cue",      "aim"};
    return r >= 0 && r < R_COUNT ? n[r] : "none";
}
constexpr int MaxAlt = 8, MaxChain = 12;
// Measured substitutes per role, most specific first (names exist on at least one brain model; see the header comment).
inline const char* const* alternates(int role, int& n) {
    static const char* const hold[] = {"pause1", "cpause2", "pause2"};
    static const char* const walk[] = {"walk"};
    static const char* const run[] = {"run", "cwalk", "walk"};
    static const char* const tell[] = {"cready", "g8r1", "g5r1", "ctaunt", "taunt", "cpause2", "pause2"};
    static const char* const gap[] = {"creadyr", "cready", "g8r1", "g5r1", "taunt"};
    static const char* const heavy[] = {"taunt", "creadyr", "cready", "g8r1", "g5r1"};
    static const char* const bash[] = {"ctaunt", "taunt", "creadyr", "cready"};
    static const char* const sa[] = {"g0a2", "b0a1", "b0a2", "g8a1", "g8a2", "b5a1", "ctaunt", "taunt"};
    static const char* const sb[] = {"g0a1", "b0a2", "b0a1", "g8a2", "g8a1", "b5a2", "ctaunt", "taunt"};
    static const char* const cast[] = {"castout2", "creadyr", "cready", "taunt"};
    static const char* const back[] = {"walkback", "cwalk", "walk"};
    static const char* const inj[] = {"walkinj", "cwalk", "walk"};
    static const char* const stag[] = {"spasm", "cdamages"};
    static const char* const stagb[] = {"cspasm", "spasm"};
    static const char* const cue[] = {"taunt", "creadyr", "cready", "g8r1", "g5r1"};
    static const char* const aim[] = {"cready", "g8r1", "g5r1", "creadyrtw"};
    switch (role) {
        case R_HOLD: n = 3; return hold;
        case R_WALK: n = 1; return walk;
        case R_RUN: n = 3; return run;
        case R_TELL: n = 7; return tell;
        case R_TELL_GAP: n = 5; return gap;
        case R_TELL_HEAVY: n = 5; return heavy;
        case R_TELL_BASH: n = 4; return bash;
        case R_STRIKE_A: n = 8; return sa;
        case R_STRIKE_B: n = 8; return sb;
        case R_CAST: n = 4; return cast;
        case R_BACKSTEP: n = 3; return back;
        case R_INJURED: n = 3; return inj;
        case R_STAGGER: n = 2; return stag;
        case R_STAGGER_B: n = 2; return stagb;
        case R_CUE: n = 5; return cue;
        case R_AIM: n = 4; return aim;
        default: n = 0; return nullptr;
    }
}
inline const char* configured(const kja_eai05::Clips& c, int role) {
    switch (role) {
        case R_HOLD: return c.hold;
        case R_WALK: return c.walk;
        case R_RUN: return c.run;
        case R_TELL: return c.tell;
        case R_TELL_GAP: return c.tell_gap;
        case R_TELL_HEAVY: return c.tell_heavy;
        case R_TELL_BASH: return c.tell_bash;
        case R_STRIKE_A: return c.strike_a;
        case R_STRIKE_B: return c.strike_b;
        case R_CAST: return c.cast;
        case R_BACKSTEP: return c.backstep;
        case R_INJURED: return c.injured;
        case R_STAGGER: return c.stagger;
        case R_STAGGER_B: return c.stagger_b;
        case R_CUE: return c.cue;
        case R_AIM: return c.aim;
        default: return nullptr;
    }
}
// The same decisions as kja_eai05::clip_for, expressed as roles (tests check both agree on every word).
inline void roles_for(const kja_eai05::Word& w, float speed_mps, float run_mps, bool injured, int& want, int& fallback,
                      bool& strike) {
    using namespace kja_eai05;
    strike = false;
    fallback = R_HOLD;
    if (!w.ok) {
        want = R_HOLD;
        return;
    }
    switch (w.atk) {
        case A_TELL:
        case A_LOCK:
            switch (w.kind) {
                case K_GAP:
                case K_FEINT:
                    want = R_TELL_GAP;
                    fallback = R_TELL;
                    return;
                case K_HEAVY:
                case K_CHARGE:
                case K_RING:
                case K_HOWL:
                    want = R_TELL_HEAVY;
                    fallback = R_TELL;
                    return;
                case K_BASH:
                    want = R_TELL_BASH;
                    fallback = R_TELL_HEAVY;
                    return;
                case K_SPECIAL:
                    want = R_CAST;
                    fallback = R_TELL;
                    return;
                case K_AIM:
                    want = R_AIM;
                    fallback = R_HOLD;
                    return;
                default:
                    want = R_TELL;
                    fallback = R_HOLD;
                    return;
            }
        case A_ACTIVE:
        case A_RECOVER:
            if (w.kind == K_HOWL || w.kind == K_FEINT) {
                want = w.kind == K_FEINT ? R_TELL_GAP : R_HOLD;
                fallback = R_HOLD;
                return;
            }
            want = (w.seq & 1u) ? R_STRIKE_A : R_STRIKE_B;
            fallback = R_STRIKE_A;
            strike = true;
            return;
        case A_STAGGER:
            want = R_STAGGER;
            fallback = R_STAGGER_B;
            return;
        default: break;
    }
    if (w.cue) {
        want = R_CUE;
        fallback = R_TELL;
        return;
    }
    switch (w.loco) {
        case L_BACKSTEP:
            want = R_BACKSTEP;
            fallback = R_WALK;
            return;
        case L_APPROACH:
        case L_CIRCLE:
        case L_RETREAT:
        case L_FLEE:
        case L_HOOK:
            if (speed_mps < .05f) {
                want = R_HOLD;
                return;
            }
            if (injured) {
                want = R_INJURED;
                fallback = R_WALK;
                return;
            }
            want = speed_mps > .6f * run_mps && run_mps > 0.f && speed_mps > 1.6f ? R_RUN : R_WALK;
            fallback = R_WALK;
            return;
        default: want = R_HOLD; return;
    }
}
struct Chain {
    const char* name[MaxChain]{};
    int n = 0;
    int want = R_NONE, fallback = R_NONE;
};
inline void add(Chain& c, const char* s) {
    if (!s || !*s || c.n >= MaxChain) return;
    for (int k = 0; k < c.n; ++k)
        if (!std::strcmp(c.name[k], s)) return;
    c.name[c.n++] = s;
}
inline void add_role(Chain& c, const kja_eai05::Clips& clips, int role) {
    add(c, configured(clips, role));
    int n = 0;
    const char* const* a = alternates(role, n);
    for (int k = 0; k < n; ++k) add(c, a[k]);
}
// The ordered candidates: INI want, its measured substitutes, INI fallback, its substitutes (duplicates dropped).
inline Chain chain_for_roles(const kja_eai05::Clips& clips, int want, int fallback) {
    Chain c;
    c.want = want;
    c.fallback = fallback;
    add_role(c, clips, want);
    if (fallback != want) add_role(c, clips, fallback);
    return c;
}
// First candidate the model has (has(name) -> bool); -1 = none (keep the current pose).
template <class HasFn> inline int resolve(const Chain& c, HasFn&& has) {
    for (int k = 0; k < c.n; ++k)
        if (has(c.name[k])) return k;
    return -1;
}
// Per-slot cache: resolved candidate index per (want,fallback) role pair for one model.
struct Cache {
    char model[33]{};
    signed char idx[R_COUNT][R_COUNT];
    Cache() { clear(); }
    void clear() {
        model[0] = 0;
        std::memset(idx, -2, sizeof(idx));
    } // 2 unknown, -1 none, >= 0 chain index
};
}
