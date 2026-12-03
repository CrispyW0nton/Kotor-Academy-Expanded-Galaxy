// GPL-2.0-only. COMPANION13N v001 (Claude 2026-11-14): party companions keep up with the player in JKA mode.
//
// Director (Nov 14 ~20:10): "Can we also make sure companions are working appropriately?"
// Measured cause (LANES13N/COMPANION13N report): KJA maps carry no JKA nav nodes, so STEER::SafeToGoTo (g_navigator.cpp)
// returns false for every target farther than 400 u (10.2 m), FOLLOW02's breadcrumb needs a leader trail sample within
// 100 u of the ally, and NAV::GoTo has no graph: the ally got STEER::Stop for good. Showcase 13 / 13b / 13c (Nov 12):
// Atton and Kreia logged "branch=nav(stuck) ally_mps=0.00 trail=1/0.0m" at 10.3-19.2 m for up to 4.5 minutes. The same
// SafeToGoTo gates NPC_MoveToGoal (STEER::GoTo), so an ally chasing an enemy farther than 10 m also stood idle.
//
// Included once at the end of kja_follow_FOLLOW02_v001.cpp (unit 183). Two pieces, allies only (KJA_CompAlly):
//  1. KJA_Comp13nLongSafe: called by STEER::SafeToGoTo beyond 400 u. The same box trace the stock 110-400 u branch uses
//     (MoveTrace: mins raised by STEPSIZE, NPC solid + botclip, bodies ignored) plus floor samples every 96 u along the
//     line (no walking into a pit or off a ledge), checked at most once per second and trusted for 1.5 s like the stock
//     timers. Switch kja_comp13n_longsafe (default 1). Log on change: "COMP13N longsafe ent=.. ok=0|1 ...".
//  2. KJA_Comp13nStuck: FOLLOW02 reports a follow that stays stuck (every fallback failed) for kja_comp13n_stuck_ms
//     (default 1500) as bit 0x40 of the follow branch byte (npc status reserved[2] bits 8-15; no bridge consumer before
//     COMPANION13N, which then moves the companion next to the player through K2 placement). Log on change:
//     "COMP13N follow stuck id=.. on=0|1 ...".
#include <algorithm>

extern bool KJA_CompAlly(const gentity_t* e);   // kja_npc_ENEMY01_v002_STEALTH01_v005.cpp: owned grant with the Ally flag

namespace kja_comp13n_ja {
constexpr unsigned StuckFlag = 0x40u;   // = kja_comp13n::StuckFlag (bridge companion_rejoin_COMP13N_v001.h)
cvar_t *longOn = nullptr, *stuckMs = nullptr, *logOn = nullptr;
void cfg() {
    if (longOn) return;
    longOn = gi.cvar("kja_comp13n_longsafe", "1", CVAR_ARCHIVE);
    stuckMs = gi.cvar("kja_comp13n_stuck_ms", "1500", CVAR_ARCHIVE);
    logOn = gi.cvar("kja_comp13n_log", "1", 0);
}
struct Long { int checkAt = 0, okUntil = 0, logAt = 0; signed char last = -1; };
Long longs[MAX_GENTITIES];
struct Stuck { uint32_t id = 0; int since = 0, lastCall = 0; bool flagged = false; };
Stuck stucks[7];   // = FOLLOW02 kSlots
bool floorAt(const gentity_t* a, const vec3_t p) {
    vec3_t from = {p[0], p[1], p[2] + STEPSIZE}, to = {p[0], p[1], p[2] - (STEPSIZE + 48)};
    trace_t t; gi.trace(&t, from, vec3_origin, vec3_origin, to, a->s.number, MASK_PLAYERSOLID, G2_NOCOLLIDE, 0);
    return !t.startsolid && !t.allsolid && t.fraction < 1.f && t.plane.normal[2] >= 0.7f;
}
}  // namespace kja_comp13n_ja

bool KJA_Comp13nLongSafe(gentity_t* a, const float* target) {
    using namespace kja_comp13n_ja;
    cfg();
    if (!longOn->integer || !a || !a->client || !target || a->s.number <= 0 || a->s.number >= MAX_GENTITIES || !KJA_CompAlly(a))
        return false;
    Long& L = longs[a->s.number];
    // level.time restarts on a map load: a stamp more than its own window ahead is stale and ignored.
    if (level.time < L.okUntil && L.okUntil - level.time <= 1500) return true;
    if (level.time < L.checkAt && L.checkAt - level.time <= 1000) return false;
    L.checkAt = level.time + 1000;
    const float d = Distance(a->currentOrigin, target);
    bool ok = d > 1.f && d < 3000.f && fabsf(target[2] - a->currentOrigin[2]) <= d * 0.6f + STEPSIZE;
    if (ok) {
        vec3_t mins = {a->mins[0], a->mins[1], a->mins[2] + STEPSIZE};
        trace_t t;
        gi.trace(&t, a->currentOrigin, mins, a->maxs, target, a->s.number, (MASK_NPCSOLID | CONTENTS_BOTCLIP) & ~CONTENTS_BODY,
            G2_NOCOLLIDE, 0);
        ok = !t.startsolid && !t.allsolid && t.fraction >= 1.f;
    }
    int samples = 0;
    if (ok) {
        const int n = std::min(20, int(d / 96.f));
        for (int k = 1; k <= n && ok; ++k) {
            const float f = float(k) / float(n + 1);
            vec3_t p;
            for (int j = 0; j < 3; ++j) p[j] = a->currentOrigin[j] + (target[j] - a->currentOrigin[j]) * f;
            ok = floorAt(a, p); ++samples;
        }
    }
    if (ok) L.okUntil = level.time + 1500;
    const signed char now = ok ? 1 : 0;
    if (logOn->integer && now != L.last && (level.time >= L.logAt || L.logAt - level.time > 2000)) {
        L.last = now; L.logAt = level.time + 2000;
        gi.Printf("COMP13N longsafe ent=%d ok=%d dist_u=%.0f floor_samples=%d (stock SafeToGoTo stops at 400 u without nav nodes)\n",
            a->s.number, int(now), d, samples);
    }
    return ok;
}

// FOLLOW02 calls this once per follow think with stuck = every steering fallback failed this think while it wants to move.
unsigned KJA_Comp13nStuck(int slot, uint32_t id, bool stuck, float dist_m) {
    using namespace kja_comp13n_ja;
    cfg();
    if (slot < 0 || slot >= 7) return 0;
    Stuck& s = stucks[slot];
    if (s.id != id || level.time < s.lastCall || level.time - s.lastCall > 500) {   // new ally, map reload or a pause in following
        const bool was = s.flagged && s.id == id;
        s = Stuck{}; s.id = id;
        if (was && logOn->integer) gi.Printf("COMP13N follow stuck id=%08x on=0 dist_m=%.1f reason=gap\n", id, dist_m);
    }
    s.lastCall = level.time;
    if (!stuck) {
        if (s.flagged && logOn->integer) gi.Printf("COMP13N follow stuck id=%08x on=0 dist_m=%.1f reason=moving\n", id, dist_m);
        s.flagged = false; s.since = 0; return 0;
    }
    if (!s.since) s.since = level.time ? level.time : 1;
    const int hold = std::max(0, std::min(10000, stuckMs ? stuckMs->integer : 1500));
    if (!s.flagged && level.time - s.since >= hold) {
        s.flagged = true;
        if (logOn->integer) gi.Printf("COMP13N follow stuck id=%08x on=1 dist_m=%.1f held_ms=%d\n", id, dist_m, level.time - s.since);
    }
    return s.flagged ? StuckFlag : 0u;
}
