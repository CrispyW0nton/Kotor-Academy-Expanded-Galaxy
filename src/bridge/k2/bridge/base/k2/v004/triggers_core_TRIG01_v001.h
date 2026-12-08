#pragma once
// K2's native trigger enter/exit while JA drives a creature (Live).
//
// K2 never polls triggers. Membership changes (ON_OBJECT_ENTER 0x0C, ON_OBJECT_EXIT 0x0D, door ON_CLICKED 0x1E) are
// queued only when a movement routine calls CSWSCreature::UpdateSubareasOnMoveTo 0x005C25E0, which diffs
// CSWSArea::InSubAreas
// 0x0054D180 at the destination (plus CollectSubAreasCrossedBySegment 0x0054CFB0 when it builds the crossed list itself)
// against the creature's list at +0x370/+0x374 (DispatchSubareaStateChanges 0x005C2930). The Live takeover's raw +0x94
// write never did, so transitions, OnEnter/OnExit, traps, encounters and walk-through doors were all dead in Live.
//
// This core decides, per committed JA position, whether and how to make that same native call with the keyboard path's
// flags (click=0, as CSWCCreature::UpdateClientPosition 0x00775AA0 -> 0x0051CAE0 -> 0x00539E30).
//   segment = have_list 0: K2 builds the crossed list from the step itself (a thin trigger cannot be skipped).
//   destination = have_list 1, crossed NULL: only the destination counts (first move after a gap, a new area, an id
//                 change, a guard, or a step longer than max_step_m). A long from->to segment is never passed, so a
//                 transition trigger lying between a resync's two points cannot start a module change.
// Exactly-once is K2's own: the diff only queues for objects absent from / missing in the creature's list, and K2
// replaces the list only when Dispatch returns 1. This core adds: at most one call per creature per frame, no call
// while a transition or module load is pending, while K2 is paused / blocked, or while the script VM is running. Pure:
// no Windows, no retail addresses. Retail adapter: triggers_native_TRIG01_v001.h. Tests: tests_TRIG01_v001.cpp.
#include <cstdint>
#include <cmath>
#include <cstddef>

namespace kja_trig01 {

struct P3 {
    float x, y, z;
};
static_assert(sizeof(P3) == 12, "K2 Vector layout");

enum class Mode : uint8_t { skip, segment, destination };
enum class Why : uint8_t {
    none,
    disabled,
    thread,
    creature,
    area,
    same_frame,
    transition_pending,
    load_pending,
    server_paused,
    host_blocked,
    vm_busy,
    bad_position,
    not_moved,
    count_
};
inline const char* why_name(Why w) {
    switch (w) {
        case Why::none: return "none";
        case Why::disabled: return "disabled";
        case Why::thread: return "thread";
        case Why::creature: return "creature";
        case Why::area: return "area";
        case Why::same_frame: return "same_frame";
        case Why::transition_pending: return "transition_pending";
        case Why::load_pending: return "load_pending";
        case Why::server_paused: return "server_paused";
        case Why::host_blocked: return "host_blocked";
        case Why::vm_busy: return "vm_busy";
        case Why::bad_position: return "bad_position";
        case Why::not_moved: return "not_moved";
        default: return "?";
    }
}
inline const char* mode_name(Mode m) {
    return m == Mode::segment ? "segment" : m == Mode::destination ? "destination" : "skip";
}

struct Config {
    bool enabled = true;      // [kja] native_triggers (kill switch)
    int npcs = 1;             // [kja] native_triggers_npcs: 0 off, 1 owned allies (companions), 2 every owned NPC
    float max_step_m = 2.f;   // [kja] native_triggers_max_step_cm / 100: longer steps are destination-only
    float min_move_m = .005f; // [kja] native_triggers_min_move_mm / 1000: K2 calls only when the creature moved
    unsigned log_limit = 400; // [kja] native_triggers_log_limit: change lines per session
};

// Frame facts the adapter reads (retail) or the test model supplies.
struct Gates {
    bool game_thread = false, creature = false, area = false;
    bool transition_pending = false; // area+0x2F8 (CSWSArea::SetTransitionPending 0x0052E110)
    bool load_pending = false;       // server internal +0x10080 (CServerExoApp::GetPendingModuleLoad 0x0051BE80)
    bool server_paused = false; // server internal +0x10078 pause bits (CServerExoAppInternal::GetPauseState 0x00538CD0)
    bool host_blocked = false;  // bridge: K2 client pause mask, GUI, script/dialogue block, load, not JA-owned
    bool vm_idle = false;       // CVirtualMachineInternal +0x28 recursion level == -1
};

struct Track {
    uint32_t id = 0, area = 0, frame = 0;
    bool used = false, reseed = true;
    Why last = Why::none;
};
struct Decision {
    Mode mode = Mode::skip;
    Why why = Why::none;
    bool reseed = false;
    float step = 0.f;
};

inline bool finite(const P3& p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}

// One decision per committed position. Any frame gap, id or area change, or guard re-arms "reseed" (destination-only on
// the next real move); "not_moved" keeps it armed, because K2 itself only updates subareas when the creature moves.
inline Decision decide(Track& t, const Config& c, const Gates& g, uint32_t id, uint32_t area, uint32_t frame,
                       const P3& from, const P3& to) {
    Decision d;
    if (!c.enabled) {
        t.reseed = true;
        d.why = Why::disabled;
        return d;
    }
    if (!g.game_thread) {
        d.why = Why::thread;
        return d;
    }
    if (!g.creature) {
        t.reseed = true;
        d.why = Why::creature;
        return d;
    }
    if (!g.area) {
        t.reseed = true;
        d.why = Why::area;
        return d;
    }
    if (t.used && t.id == id && t.frame == frame) {
        d.why = Why::same_frame;
        return d;
    }
    const bool contiguous = t.used && t.id == id && t.area == area && t.frame + 1u == frame;
    if (!contiguous) t.reseed = true;
    t.used = true;
    t.id = id;
    t.area = area;
    t.frame = frame;
    Why block = Why::none;
    if (g.transition_pending)
        block = Why::transition_pending;
    else if (g.load_pending)
        block = Why::load_pending;
    else if (g.server_paused)
        block = Why::server_paused;
    else if (g.host_blocked)
        block = Why::host_blocked;
    else if (!g.vm_idle)
        block = Why::vm_busy;
    else if (!finite(from) || !finite(to))
        block = Why::bad_position;
    if (block != Why::none) {
        t.reseed = true;
        d.why = block;
        return d;
    }
    const float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
    d.step = std::sqrt(dx * dx + dy * dy);
    if (std::sqrt(dx * dx + dy * dy + dz * dz) < c.min_move_m) {
        d.why = Why::not_moved;
        return d;
    }
    d.reseed = t.reseed;
    d.mode = (t.reseed || d.step > c.max_step_m) ? Mode::destination : Mode::segment;
    t.reseed = false;
    return d;
}

// Small id-keyed table for owned NPCs (the player has its own Track). A slot unused for the longest time is reused.
template <int N> struct Table {
    Track t[N];
    Track& get(uint32_t id) {
        int free_slot = -1, oldest = 0;
        for (int i = 0; i < N; ++i) {
            if (t[i].used && t[i].id == id) return t[i];
            if (!t[i].used && free_slot < 0) free_slot = i;
            if (t[i].frame < t[oldest].frame) oldest = i;
        }
        Track& r = t[free_slot >= 0 ? free_slot : oldest];
        r = Track{};
        return r;
    }
    void reseed_all() {
        for (auto& x : t) x.reseed = true;
    }
};

constexpr int list_cap = 64;
struct Change {
    uint32_t enter[16]{}, exit[16]{};
    int enters = 0, exits = 0;
    bool truncated = false;
};
struct Result {
    Decision d;
    int native = -2; // 2 not called, -1 fault, else UpdateSubareasOnMoveTo's return (1 = membership replaced)
    bool changed = false;
    Change ch;
    P3 from{NAN, NAN, NAN};
    uint32_t area = 0;
};
struct Stats {
    uint64_t calls = 0, segment = 0, destination = 0, changes = 0, enters = 0, exits = 0, faults = 0;
    uint64_t skips[static_cast<int>(Why::count_)]{};
};

inline bool contains(const uint32_t* v, int n, uint32_t x) {
    for (int i = 0; i < n; ++i)
        if (v[i] == x) return true;
    return false;
}

// The natives interface (retail adapter or test model), all game-thread reads.
//   bool game_thread; bool area(uintptr_t c, uintptr_t& area, uint32_t& area_id); bool transition_pending(uintptr_t a).
//   bool load_pending; bool server_paused; bool vm_idle; bool position(uintptr_t c, P3& p).
//   int members(uintptr_t c, uint32_t* out, int cap); // count (may exceed cap) or -1
//   int move_to(uintptr_t c, const P3* from, const P3* to, int have_list, int click); // -1 = fault
// "to" is the position about to be committed; the native call precedes the commit (native keyboard order).
template <class Natives>
Result step(Natives& n, Track& t, const Config& cfg, Stats& st, uint32_t id, uintptr_t creature, uint32_t frame,
            const P3& to, bool host_blocked) {
    Result r;
    Gates g;
    g.game_thread = n.game_thread();
    g.creature = creature != 0;
    g.host_blocked = host_blocked;
    uintptr_t area = 0;
    if (g.game_thread && g.creature) {
        g.area = n.area(creature, area, r.area) && area != 0;
        if (g.area) {
            g.transition_pending = n.transition_pending(area);
            g.load_pending = n.load_pending();
            g.server_paused = n.server_paused();
            g.vm_idle = n.vm_idle();
            if (!n.position(creature, r.from)) r.from = P3{NAN, NAN, NAN};
        }
    }
    r.d = decide(t, cfg, g, id, r.area, frame, r.from, to);
    t.last = r.d.why;
    if (r.d.mode == Mode::skip) {
        ++st.skips[static_cast<int>(r.d.why)];
        return r;
    }
    uint32_t before[list_cap]{}, after[list_cap]{};
    const int nb = n.members(creature, before, list_cap);
    const P3 from_copy = r.from, to_copy = to; // the native reads both through pointers
    r.native = n.move_to(creature, &from_copy, &to_copy, r.d.mode == Mode::destination ? 1 : 0, /*click*/ 0);
    ++st.calls;
    ++(r.d.mode == Mode::destination ? st.destination : st.segment);
    if (r.native < 0) {
        ++st.faults;
        t.reseed = true;
        return r;
    }
    if (r.native == 1) {
        r.changed = true;
        ++st.changes;
        const int na = n.members(creature, after, list_cap);
        const int kb = nb < 0 ? 0 : (nb < list_cap ? nb : list_cap), ka = na < 0 ? 0 : (na < list_cap ? na : list_cap);
        r.ch.truncated = nb < 0 || na < 0 || nb > list_cap || na > list_cap;
        for (int i = 0; i < ka; ++i)
            if (!contains(before, kb, after[i])) {
                if (r.ch.enters < 16)
                    r.ch.enter[r.ch.enters++] = after[i];
                else
                    r.ch.truncated = true;
            }
        for (int i = 0; i < kb; ++i)
            if (!contains(after, ka, before[i])) {
                if (r.ch.exits < 16)
                    r.ch.exit[r.ch.exits++] = before[i];
                else
                    r.ch.truncated = true;
            }
        st.enters += uint64_t(r.ch.enters);
        st.exits += uint64_t(r.ch.exits);
    }
    return r;
}

} // namespace kja_trig01
