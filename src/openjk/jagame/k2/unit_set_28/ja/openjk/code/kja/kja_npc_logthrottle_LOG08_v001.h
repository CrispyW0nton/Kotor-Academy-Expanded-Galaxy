#pragma once
// GPL-2.0-only. LOG08 v001 (c008 wave A, card A6, Claude lane 2026-10-06): ENEMY01 debug-log throttle, JA side.
//
// c007 v002 evidence (C008_PLAN.md section 1, "Log volume"): 79 % of live.log was idle ENEMY01 lines. With
// kja_npc_debug 1, every 120th KJA_NpcPublish printed one "ENEMY01 status" line per slot with id != 0 (released slots keep
// id 7f000000, so all 7 printed) and one "ENEMY01 ring" line, about 8 JA lines per second with no NPC at all.
//
// The throttle is evaluated at exactly the same cadence tick as before (every 120th publish) and never formats a line itself;
// it only decides which of the v004 lines are printed:
//   - status, per slot (same id != 0 filter as v004):
//       * an occupied slot (SPAWNING or ACTIVE: a JA NPC exists) prints on every tick, so a fighting slot's lines are
//         byte-identical to v004 in format and cadence ("combat state lines unchanged");
//       * any other slot prints only when (id, state, reason, held, frozen) differs from the last tick (a state change).
//         A slot seen for the first time while unoccupied prints only if it is REFUSED/FAULT or has a reason: K2 publishes
//         its free slots as id 7f000000, and those plain RELEASED/OK echoes are not news (c007: 7 such lines per second).
//   - ring: prints only when one of its counters differs from the last printed ring line. While idle (no slot occupied)
//     ring changes are not printed on their own; they are carried by the next idle summary.
//   - idle summary: while no slot is occupied, one "ENEMY01 idle" line every idle_summary_ms (30 s), the first one 30 s after
//     idle began. It reports the ring counters and how many v004 lines were suppressed since the previous summary.
// Every line printed is therefore a line v004 would have printed on that tick, plus the idle summaries; idle produces at
// most one ENEMY01 line per 30 s in the steady state (slot state changes excepted, which are real events).
// Pure C++ (no game, Win32 or JA types) so the offline tests and the JA module share it.
#include <cstdint>

namespace kja_log08 {
constexpr uint64_t idle_summary_ms = 30000;
constexpr int max_slots = 8;
constexpr uint32_t state_spawning = 1, state_active = 2; // kja_npc_ja_state KJA_NPC_JA_SPAWNING / KJA_NPC_JA_ACTIVE

struct SlotView { uint32_t id = 0, state = 0, reason = 0; bool held = false, frozen = false; };
struct RingView {
    uint32_t torn = 0, cast_dropped = 0, reply_lost = 0, player_blocks = 0; int usable = 0;
    bool operator==(const RingView& o) const {
        return torn == o.torn && cast_dropped == o.cast_dropped && reply_lost == o.reply_lost &&
            player_blocks == o.player_blocks && usable == o.usable;
    }
    bool operator!=(const RingView& o) const { return !(*this == o); }
};
inline bool occupied(uint32_t state) { return state == state_spawning || state == state_active; }
constexpr uint32_t state_refused = 4, state_fault = 5;  // KJA_NPC_JA_REFUSED / KJA_NPC_JA_FAULT
inline bool notable_first(const SlotView& v) { return v.state == state_refused || v.state == state_fault || v.reason != 0; }
inline bool same(const SlotView& a, const SlotView& b) {
    return a.id == b.id && a.state == b.state && a.reason == b.reason && a.held == b.held && a.frozen == b.frozen;
}

struct Plan {
    bool slot[max_slots]{};     // print the v004 status line of slot i
    bool ring = false;          // print the v004 ring line
    bool idle = false;          // print the idle summary
    uint32_t idle_seconds = 0;  // idle duration reported by the summary
    uint32_t suppressed = 0;    // v004 lines not printed since the previous summary (reported by the summary)
    int lines() const { int n = (ring ? 1 : 0) + (idle ? 1 : 0); for (bool s : slot) n += s ? 1 : 0; return n; }
};

// What v004 printed on one cadence tick (the reference the throttle must stay a subset of).
inline Plan v004_plan(const SlotView* s, int n) {
    Plan p; for (int i = 0; i < n && i < max_slots; ++i) p.slot[i] = s[i].id != 0; p.ring = true; return p;
}

struct Throttle {
    SlotView memo[max_slots]{}; bool memo_valid[max_slots]{};
    RingView ring_printed{}; bool ring_valid = false;
    bool idle = false; uint64_t idle_since_ms = 0, idle_last_ms = 0;
    uint32_t suppressed = 0;
    void reset() { *this = Throttle{}; }

    // One cadence tick (every 120th publish with kja_npc_debug on). now_ms: any monotonic millisecond clock.
    Plan tick(const SlotView* s, int n, const RingView& ring, uint64_t now_ms) {
        Plan p; if (n > max_slots) n = max_slots;
        bool any = false;
        for (int i = 0; i < n; ++i) any = any || occupied(s[i].state);
        int v004_lines = 1; // ring
        for (int i = 0; i < n; ++i) {
            if (s[i].id == 0) { memo_valid[i] = false; continue; }   // v004 skipped id 0 too
            ++v004_lines;
            const bool changed = memo_valid[i] ? !same(memo[i], s[i]) : notable_first(s[i]);
            p.slot[i] = occupied(s[i].state) || changed;
            memo[i] = s[i]; memo_valid[i] = true;
        }
        if (any) {
            idle = false;
            p.ring = !ring_valid || ring != ring_printed;
        } else {
            if (!idle) { idle = true; idle_since_ms = idle_last_ms = now_ms; }
            p.ring = false; // idle: ring changes ride on the next summary (it prints the counters)
            if (now_ms - idle_last_ms >= idle_summary_ms) {
                p.idle = true; idle_last_ms = now_ms;
                p.idle_seconds = uint32_t((now_ms - idle_since_ms) / 1000);
            }
        }
        if (p.ring || p.idle) { ring_printed = ring; ring_valid = true; }
        int printed = 0; for (int i = 0; i < n; ++i) printed += p.slot[i] ? 1 : 0; printed += p.ring ? 1 : 0;
        suppressed += uint32_t(v004_lines - printed);
        if (p.idle) { p.suppressed = suppressed; suppressed = 0; }
        return p;
    }
};
} // namespace kja_log08
