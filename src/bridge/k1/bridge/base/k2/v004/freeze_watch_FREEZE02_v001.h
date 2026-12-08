// The "JA owns but the body is immobile" watchdog that
//  replaces kja_int04::Stuck when [kja] freeze02=1. Pure and pointer-free (no native calls, no Windows headers): every rule
//  is replayed offline against the 7 R16 freeze episodes in tests_FREEZE02_v001.cpp.
//
//   - it was vetoed by states a wedged JA hull reports: KJA_JA_IN_AIR with no vertical speed (a hull with no ground entity
//     that is not falling), K2 combat (E4) and a drawn weapon (E4, E5);
//   - a one-shot 2 cm disarm closed the window for the rest of the hand-back (render-interpolated feet settle by > 2 cm);
// it read only W/A/S/D;
//   - its F10 escalation needed the intended heading to turn by >= 60 degrees (pushing forward into a wedge never does);
//   - it logged nothing when it declined.
//  FREEZE02 rules:
//   - armed for window_ms after every real K2->JA hand-back (the bridge reports them with INT04's C009-FIX A1 rules);
//   - airborne is a veto only when the body really moves vertically (|vz| > air_vz) or flips/wall-runs; K2 combat and a
//     drawn weapon are not vetoes (a drawn-LMB press that makes the torso swing is a response, so a fight is not a freeze);
//   - immobility: held movement keys accumulate time while the feet stay within still_m of a reference (sub-still jitter
//     never resets it); a Space press or a drawn-LMB press with no response within edge_ms adds edge_ms, or confirms at once
//     when JA reports the body airborne with no vertical speed for edge_ms (a hull that cannot jump or act);
//   - the window closes only when the body has moved escape_m net from the hand-back spot (a working body), or expires;
//   - confirmed (confirm_ms of immobile attempts): request a JA nudge (FREEZE02 link, forced); confirmed again and at least
// cycle_ms later: cycle Live, whose Live-on hand-back nudges again with a larger minimum
//     distance; at most max_cycles per hand-back, cooldown_ms apart. No heading condition. A body move right after a nudge
//     request is the nudge (re-anchored), never an escape;
//   - outside the window, a body JA reports airborne-but-still (no ground entity, |vz| <= air_vz) for groundless_ms that
//     ignores confirm_ms of attempts is also a freeze (a wall push keeps its ground entity);
//   - every decision that declines a would-be action names its term (the bridge logs "FREEZE02 decline term=...");
// A Live-on within evidence_reach_m of that spot
//     within evidence_keep_ms gets a forced nudge (E6: the same-spot F10 did not cure; E7 walked 2.37 m first: no force).
//  CORRECTIONS, C010_FIX_PLAN_v001.md FZ-1): the verified freeze signature is STAND legs while a movement key is held. On the
//  ground a held movement key always gives run/walk legs, even into a wall or a locked door between bash swings (bg_pmove.cpp
//  PM_Footsteps ~8183); a missing ground entity freezes the legs cycle (~8028-8031). So held keys accumulate immobile time only
//  while JA's legs anim is in the STAND set (stand_legs) or the body has been airborne-still for edge_ms; legs leaving the set
//  with a key held reset the evidence (term "legs" when such a push lasts confirm_ms inside the window). Space/LMB edge credits
//  count only on STAND legs. Mere stillness is never a freeze.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "interact_lease_core_INT04_v001.h" // kja_int04::ja_exempt_anim (knockdown, pain, saber lock, locked anims)

namespace kja_freeze02 {
enum class Term : uint8_t {
    none,
    disabled,
    owned,
    scene,
    peer,
    paused,
    following,
    dead,
    yield,
    anim,
    air,
    window,
    cooldown,
    max_cycles,
    no_cycle,
    waiting,
    legs
};
inline const char* term_name(Term t) {
    switch (t) {
        case Term::none: return "none";
        case Term::disabled: return "disabled";
        case Term::owned: return "owned";
        case Term::scene: return "scene";
        case Term::peer: return "peer";
        case Term::paused: return "ja_paused";
        case Term::following: return "ja_following";
        case Term::dead: return "dead";
        case Term::yield: return "yield";
        case Term::anim: return "anim";
        case Term::air: return "air";
        case Term::window: return "window";
        case Term::cooldown: return "cooldown";
        case Term::max_cycles: return "max_cycles";
        case Term::no_cycle: return "no_cycle";
        case Term::legs: return "legs";
        default: return "waiting";
    }
}
// JA SP legs anims of PM_Footsteps' stand branch plus the saber ready stances (the project's own
// ja/openjk/code/game/anims.h, BASE_SAVE_COMPAT undefined): BOTH_SABERFAST/SLOW/DUAL/STAFF_STANCE 850-853,
// BOTH_STAND1.. BOTH_STAND8 incl. Their IDLE variants 915-926, BOTH_STAND9 942, BOTH_STAND9IDLE1 943, BOTH_STAND10
// 1383. tests_FREEZE02 re-derives every value from anims.h with the compiler, so a changed enum fails the test
// build/run.
inline bool stand_legs(int32_t a) {
    return (a >= 850 && a <= 853) || (a >= 915 && a <= 926) || a == 942 || a == 943 || a == 1383;
}
// Hand-back kinds the bridge reports: a lease release / DL13 resume accept (normal), Live switched on by F10, VERT05 or
// a menu (live_on), or Live switched on by this watchdog's own cycle (cycle).
enum class Kind : uint8_t { normal, live_on, cycle };
inline const char* kind_name(Kind k) {
    return k == Kind::live_on ? "live_on" : k == Kind::cycle ? "cycle" : "normal";
}
struct Config {
    bool enabled = false;       // [kja] freeze02
    uint32_t window_ms = 10000; // [kja] freeze02_window_ms
    uint32_t confirm_ms = 600;  // [kja] freeze02_confirm_ms
    uint32_t edge_ms = 300;     // [kja] freeze02_edge_ms
    uint32_t evidence_ms = 300;
    uint32_t groundless_ms = 1200; // [kja] freeze02_groundless_ms (outside the window)
    float still_m = .05f;          // [kja] freeze02_still_cm
    float escape_m = .30f;         // [kja] freeze02_escape_cm
    float air_vz = .5f;
    uint32_t cycle_ms = 700;       // [kja] freeze02_cycle_ms
    bool cycle = true;             // [kja] freeze02_cycle
    uint32_t max_cycles = 2;       // [kja] freeze02_max_cycles
    uint32_t cooldown_ms = 1500;   // [kja] freeze02_cooldown_ms (between cycles)
    uint32_t cycle_wait_ms = 4000; // a requested cycle whose Live-on hand-back never came
    uint32_t evidence_keep_ms = 20000;
    float evidence_reach_m = .75f;
};
struct Input {
    bool owned = false;    // control.active, owner JA, Action mode
    bool scene = false;    // K2 GUI, pause or a script hold: the JA world is paused
    bool peer = false;     // fresh, running, valid JA block
    bool yielding = false; // STUN01 hold, Force/throw yield (JA input is withheld on purpose)
    bool paused = false, following = false, dead = false, in_air = false,
         acrobatic = false;                         // JA flags (acrobatic = wall move/flip)
    bool keys = false;                              // W/A/S/D or up/down routed to JA
    bool space = false, lmb = false, drawn = false; // held states; edges are derived here
    float feet[3]{NAN, NAN, NAN};
    float vz = 0;
    int32_t legs = -1, torso = -1;
};
enum class Act : uint8_t { none, nudge, cycle };
inline const char* act_name(Act a) {
    return a == Act::nudge ? "nudge" : a == Act::cycle ? "cycle" : "none";
}
struct Decision {
    Act act = Act::none;
    Term term = Term::none;
    bool attempt = false;
};
struct Watch {
    bool armed = false, have_anchor = false;
    uint64_t hb_at = 0;
    float anchor[3]{};
    Kind kind = Kind::normal;
    bool have_ref = false;
    float ref[3]{};
    uint32_t immobile_ms = 0, still_air_ms = 0;
    uint64_t last = 0;
    uint32_t push_ms = 0; // Keys held, feet still, legs NOT in the STAND set (a wall/door push): never evidence
    unsigned legs_resets = 0, edge_declines = 0;
    bool space_was = false, lmb_was = false;
    uint64_t space_at = 0, lmb_at = 0;
    int32_t lmb_torso = -1;
    // the escalation ladder of one hand-back episode (kept across this watchdog's own cycles): step 0 = JA nudge, then
    // Live cycles; every step needs a fresh confirm_ms of immobile attempts and cycle_ms since the previous step
    uint32_t steps = 0, cycles = 0;
    uint64_t step_at = 0, next_ok = 0;
    bool cycling = false;
    uint64_t nudge_until = 0; // a requested JA nudge may move the body until then: re-anchor, never an escape
    uint64_t evidence_at = 0;
    float evidence_pos[3]{};
    unsigned handbacks = 0, nudges = 0, cycles_total = 0, escapes = 0, expiries = 0, edge_credits = 0,
             groundless_acts = 0, nudge_moves = 0;
    float escaped_m = 0;
    static float dist(const float* a, const float* b) {
        const float ex = a[0] - b[0], ey = a[1] - b[1], ez = a[2] - b[2];
        return std::sqrt(ex * ex + ey * ey + ez * ez);
    }
    void handback(uint64_t now, Kind k) {
        ++handbacks;
        kind = k;
        armed = true;
        have_anchor = false;
        hb_at = now ? now : 1;
        immobile_ms = 0;
        still_air_ms = 0;
        push_ms = 0;
        space_at = lmb_at = 0;
        have_ref = false;
        cycling = false;
        if (k != Kind::cycle) {
            steps = 0;
            cycles = 0;
            next_ok = 0;
            step_at = 0;
        }
    }
    // The bridge asked JA for a nudge: a body move within ms is the nudge (re-anchor), not the player walking off.
    void expect_nudge(uint64_t now, uint32_t ms = 1500) { nudge_until = now + ms; }
    // A Live-on (F10) hand-back near unresolved immobility evidence: the bridge asks JA for a forced nudge.
    bool forced_f10(uint64_t now, const float* k2_feet, const Config& c) const {
        if (!evidence_at || now - evidence_at > c.evidence_keep_ms || !k2_feet) return false;
        const float ex = k2_feet[0] - evidence_pos[0], ey = k2_feet[1] - evidence_pos[1];
        return ex * ex + ey * ey <= c.evidence_reach_m * c.evidence_reach_m;
    }
    void clear_evidence() { evidence_at = 0; }
    Decision step(uint64_t now, const Input& in, const Config& c) {
        Decision d;
        const uint32_t dt = last && now > last ? uint32_t(std::min<uint64_t>(now - last, 250)) : 0u;
        last = now;
        if (!c.enabled) {
            d.term = Term::disabled;
            return d;
        }
        const bool space_edge = in.space && !space_was, lmb_edge = in.lmb && !lmb_was;
        space_was = in.space;
        lmb_was = in.lmb;
        const bool finite = std::isfinite(in.feet[0]) && std::isfinite(in.feet[1]) && std::isfinite(in.feet[2]);
        if (nudge_until && now > nudge_until) nudge_until = 0;
        // Motion: K2 walking the body (F10 off) counts too, so walking away clears the evidence.
        if (finite) {
            if (!have_ref) {
                have_ref = true;
                for (int i = 0; i < 3; ++i) ref[i] = in.feet[i];
            } else if (dist(in.feet, ref) >= c.still_m) {
                for (int i = 0; i < 3; ++i) ref[i] = in.feet[i];
                immobile_ms = 0;
                still_air_ms = 0;
                push_ms = 0;
                space_at = lmb_at = 0;
                if (nudge_until) {
                    nudge_until = 0;
                    have_anchor = false;
                    ++nudge_moves;
                }
            }
            if (evidence_at && !nudge_until && dist(in.feet, evidence_pos) >= c.escape_m) evidence_at = 0;
            if (armed && !cycling) {
                if (!have_anchor) {
                    have_anchor = true;
                    for (int i = 0; i < 3; ++i) anchor[i] = in.feet[i];
                } else if (dist(in.feet, anchor) >= c.escape_m) { // the body works: the episode ends
                    armed = false;
                    ++escapes;
                    escaped_m = dist(in.feet, anchor);
                    steps = 0;
                    cycles = 0;
                    next_ok = 0;
                }
            }
        }
        if (armed && !cycling && now - hb_at > c.window_ms) {
            armed = false;
            ++expiries;
        }
        if (cycling && now - step_at > c.cycle_wait_ms) cycling = false;
        Term veto = Term::none;
        if (!in.owned)
            veto = Term::owned;
        else if (in.scene)
            veto = Term::scene;
        else if (!in.peer || !finite)
            veto = Term::peer;
        else if (in.paused)
            veto = Term::paused;
        else if (in.following)
            veto = Term::following;
        else if (in.dead)
            veto = Term::dead;
        else if (in.yielding)
            veto = Term::yield;
        else if (kja_int04::ja_exempt_anim(in.legs) || kja_int04::ja_exempt_anim(in.torso))
            veto = Term::anim;
        else if (in.acrobatic || (in.in_air && std::fabs(in.vz) > c.air_vz))
            veto = Term::air;
        if (veto == Term::air) {
            immobile_ms = 0;
            still_air_ms = 0;
            push_ms = 0;
            space_at = lmb_at = 0;
        } // the body really moves (jump, fall, flip)
        if (veto != Term::none) {
            d.term = veto;
            d.attempt = in.keys;
            return d;
        }
        // Attempts. A drawn-LMB press that swings (torso anim changes) is a response, not an attempt.
        if (space_edge) space_at = now;
        if (lmb_edge && in.drawn) {
            lmb_at = now;
            lmb_torso = in.torso;
        }
        if (lmb_at && in.torso != lmb_torso) lmb_at = 0;
        // JA airborne with no vertical speed and no motion: a hull with no ground entity that is not falling
        // (E2/E3/E6/E7 [I]).
        if (in.in_air)
            still_air_ms += dt;
        else
            still_air_ms = 0;
        // Held keys are evidence only on the verified signature (STAND legs, or an airborne-still hull whose legs cycle
        // froze); run/walk/attack legs with a key held = the body responds (a wall or door push): reset, never
        // evidence.
        const bool stand = stand_legs(in.legs);
        if (in.keys) {
            if (stand || still_air_ms >= c.edge_ms) {
                immobile_ms += dt;
                push_ms = 0;
            } else {
                if (immobile_ms) ++legs_resets;
                immobile_ms = 0;
                push_ms += dt;
            }
        } else
            push_ms = 0;
        // An unanswered press (STAND legs only): edge_ms; on a still airborne body (it cannot jump or act) it confirms
        // at once.
        const uint32_t credit = still_air_ms >= c.edge_ms ? std::max(c.edge_ms, c.confirm_ms) : c.edge_ms;
        if (space_at && now - space_at >= c.edge_ms) {
            if (stand) {
                immobile_ms += credit;
                ++edge_credits;
            } else
                ++edge_declines;
            space_at = 0;
        }
        if (lmb_at && now - lmb_at >= c.edge_ms) {
            if (stand) {
                immobile_ms += credit;
                ++edge_credits;
            } else
                ++edge_declines;
            lmb_at = 0;
        }
        d.attempt = in.keys || space_at || lmb_at;
        if (immobile_ms >= c.evidence_ms) {
            evidence_at = now;
            for (int i = 0; i < 3; ++i) evidence_pos[i] = in.feet[i];
        }
        if (cycling) {
            d.term = Term::waiting;
            return d;
        }
        const bool groundless = in.in_air && c.groundless_ms && still_air_ms >= c.groundless_ms;
        if (!armed && !steps && !groundless) {
            d.term = Term::window;
            return d;
        }
        if (immobile_ms < c.confirm_ms) {
            if (push_ms >= c.confirm_ms) d.term = Term::legs;
            return d;
        }
        if (steps && now - step_at < c.cycle_ms) {
            d.term = Term::waiting;
            return d;
        }
        if (next_ok && now < next_ok) {
            d.term = Term::cooldown;
            return d;
        }
        if (steps == 0) {
            if (!armed) ++groundless_acts;
            ++steps;
            step_at = now;
            immobile_ms = 0;
            ++nudges;
            d.act = Act::nudge;
            return d;
        }
        if (!c.cycle) {
            d.term = Term::no_cycle;
            return d;
        }
        if (cycles >= c.max_cycles) {
            d.term = Term::max_cycles;
            return d;
        }
        ++steps;
        ++cycles;
        ++cycles_total;
        step_at = now;
        immobile_ms = 0;
        next_ok = now + c.cooldown_ms;
        cycling = true;
        d.act = Act::cycle;
        return d;
    }
};
}
