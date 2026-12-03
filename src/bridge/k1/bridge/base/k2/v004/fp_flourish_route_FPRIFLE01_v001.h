#pragma once
// FPRIFLE01 v002 (Claude 2026-11-07): first-person X (flourish) routing helpers. Pure, no includes, no native state.
// XQueue: an X press while the player is firing (attack button held / JA weapon_time > 0 / Force yield) is HELD and delivered
//   when the attack ends, at most max_s later (default 2 s), instead of being dropped (h26e dropped it: the director's Nov 7 press
//   at frame 1383263 came mid-fire and nothing played). Third person keeps the h26e behaviour (fp=false passes the edge through).
// clip_route: true = a real clip exists for this blaster family on the body-arm path, so X must reach FLOURISH04 instead of the
//   FP10 procedural wiggle: single pistol -> the director's custom kpm_pistol_flourish_upper (S_Female02, running variant too),
//   dual -> stock g6w1, rifle/sniper (incl. bowcaster/disruptor) -> stock g7w1 (S_Male02). Repeater/heavy have no K2 flourish row
//   (no g8w1 in the supermodel chain; FLOURISH04 excludes wield 8) -> the wiggle stays their fallback.
namespace kja_fprifle01 {
struct XQueue {
    double pending = -1; unsigned queued = 0, delivered = 0, expired = 0;
    void reset() { pending = -1; }
    // Returns the X edge to use this frame.
    bool step(double t, bool edge, bool active, bool attacking, bool first_person, double max_s) {
        if (!active || !first_person) { pending = -1; return edge; }   // third person / inactive: h26e behaviour
        if (edge && attacking) { pending = t; ++queued; return false; }
        if (pending >= 0) {
            if (t - pending > max_s || t < pending) { pending = -1; ++expired; return edge; }
            if (!attacking) { pending = -1; ++delivered; return true; }
            return false;
        }
        return edge;
    }
};
// family index = kja_fpweap02::Family (none, pistol, dual, rifle, repeater, heavy, sniper, ...)
inline bool clip_route(bool on, unsigned family) { return on && (family == 1 || family == 2 || family == 3 || family == 6); }
inline bool route_enabled = true;      // [kja] fp_flourish_clip_route (1)
inline bool moving_ok = true;          // [kja] fp_flourish_while_moving (1): X is not refused because the player moves
inline double queue_s = 2.0;           // [kja] fp_flourish_queue_ms (2000)
}
