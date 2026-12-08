// R interact key, native placeable rescue, KOTOR-mode observer. Pure and pointer-free: no native calls, no Windows
// headers. The native seams are interact01_native_INTERACT01_v001.h; the INT04 frame driver
// (interact_flow_INT04_v001.h) and the bridge call into these rules. Offline tests: tests_INTERACT01_v001.cpp (pure)
// and tests_native_INTERACT01_v001.cpp (synthetic placeable + seam call order).
//
// Measured: the Live click reached K2's own use dispatch (cb 0x841CE0, id 0x3F7) for all 5 placeables; K2's
// AIActionUseObject then stalled with no feet progress (the arena walkmesh has 0 perimeter loops and invalid AABB
// flags) and the 3 s stall rule cancelled it. INTERACT01 adds.
//  - R (K2's own DefaultAction key, DIK 0x13) as the Live interact key, holstered AND drawn (drawn: never a hostile,
//    always K2's native default entry), refused in a live fight unless [kja] interact_key_combat=1.
//  - a native RESCUE for placeables only: when K2's own use stalls for interact_rescue_ms within arm's reach, the
//    bridge performs exactly the side effects of K2's in-range branch (CSWSPlaceable::OpenInventory for containers,
//    then K2's own script event 0x19 which sets LastUsedBy and runs OnUsed). No script is run by the bridge.
//  - a KOTOR-mode (F10 off) observer of K2-native presses with the same rescue (no ownership change, ever).
//  - hex queue-op labels, a hold trace, a GUI-edge line and counters.
//
//  - a WORKING walk-up open is never rescued: K2's container first pass sets placeable +0x4A8 and queues the open-anim
//    Wait; the second pass (OpenInventory) clears it (AIActionUseObject 0x5E06F8 / 0x5E0563 [M disasm]). While +0x4A8
//    is set the rescue waits (verdict wait_native) up to pending_ms (< the INT04 stall). Because RunActions chains a
//    finished Wait into the next action in the same update, a sampled head stays 0x1E through approach-Wait +
//    anim-Wait, so head changes alone can not prove progress. rescue_ms default 1000 -> 1500.
//  - the rescue is for K2's OWN queued use only: the first queued UseObject (0x28) must name this object (action
//    +0x38). KOTOR mode follows that queued object instead of the press-time focus.
//  - reach default 2.0 -> 2.5 m;
//  - the container route copies the second pass exactly: OpenInventory(actor, anim) with anim=1 only when no first pass
//    ran (+0x4A8 clear; vanilla's first pass plays the same anim 0x275B), then +0x4A8=0 and +0xDC=1.0f
//    (0x5E0563/0x5E0572 [M]). The actor vtable +0xC0 call K2 makes before its in-range branch is the nullsub 0x40E770
//    for every server object class [M]; the rescue refuses if the actor's slot is anything else (skip_actor_c0).
//
//  - INTERACT01's own crash guards no longer use kja_int03::fault (the session-wide switch that turns off ALL holstered
//    interaction). An SEH fault in the R key path or the drawn "R: <verb>" prompt is counted here (FeatureFaults);
//    after max_faults the faulting feature alone turns off for the session (R refused with reason=faulted / no drawn
//    prompt).
//  - the KOTOR-mode observer/rescue counts its faults separately (Ledger::kotor_faults): they turn off only the
//    observer and the KOTOR rescue, never the Live rescue. A Live rescue fault still turns off both (same seams; the
//    safe direction).
//  - the KOTOR-mode rescue treats a K2 scripted scene like the Live rescue does: the bridge passes host.scripted_reason
//    != NONE/APPROACH as KInput::scripted, which is a scene (skip_scene).
//  - the drawn prompt is not computed in a live fight unless interact_key_combat=1 (R is refused there anyway).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace kja_interact01 {
constexpr uint32_t none = 0x7f000000u;
struct Config {
    bool enabled = false;      // [kja] interact01
    bool key_drawn = true;     // [kja] interact_key_drawn: R also with a weapon drawn (non-hostile targets only)
    bool key_combat = false;   // [kja] interact_key_combat: R allowed in a live fight (BASH03 assess.fight)
    bool rescue = true;        // [kja] interact_rescue: Live rescue on an in-reach stall (placeables only)
    bool rescue_kotor = true;  // [kja] interact_rescue_kotor: the same rescue for a K2-native use in KOTOR mode
    bool observe = true;       // [kja] interact_kotor_observe: KOTOR-mode press/hold/end lines
    bool trace = true;         // [kja] interact_trace: 4 Hz hold trace (max trace_max lines per hold)
    uint32_t rescue_ms = 1500; // [kja] interact_rescue_ms (clamp 500..2500, always < the INT04 stall_ms).
    uint32_t pending_ms =
        2750;             // [kja] interact_rescue_pending_ms: wait this long while K2's own open is pending (+0x4A8)
    float reach_m = 2.5f; // [kja] interact_rescue_reach_dm / 10 (clamp 1.0..3.0 m), horizontal.
    float dz_m = 1.2f;    // [kja] interact_rescue_dz_dm / 10 (clamp 0.5..2.0 m)
    uint32_t settle_ms = 750;    // [kja] interact_rescue_settle_ms: the hold stays open after a container rescue
    uint32_t cooldown_ms = 1500; // [kja] interact_rescue_cooldown_ms: per target
    unsigned per_minute = 10;    // global throttle
    unsigned max_faults = 2;     // SEH faults before the rescue is off for the session
    uint32_t trace_ms = 250;
    unsigned trace_max = 40;
    uint32_t kotor_window_ms = 300; // a K2-native press opens a K-hold only if a use-type op is queued this soon
    uint32_t kotor_stall_ms = 3000; // K-hold end "stall" (logged only: K2 keeps its own queue in KOTOR mode)
    uint32_t gui_window_ms = 5000;  // GUI edges within this long of a hold are logged
};
inline uint32_t clamp_u(uint32_t v, uint32_t lo, uint32_t hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
// rescue_ms must stay below the INT04 stall cancel, so the cancel remains the last resort.
inline uint32_t rescue_ms_for(uint32_t ini_ms, uint32_t stall_ms) {
    uint32_t v = clamp_u(ini_ms, 500, 2500);
    if (stall_ms && v + 250 > stall_ms) v = stall_ms > 750 ? stall_ms - 250 : 500;
    return v;
}
// The native-open wait is at least rescue_ms and also ends 250 ms before the INT04 stall cancel.
inline uint32_t pending_ms_for(uint32_t ini_ms, uint32_t rescue_ms, uint32_t stall_ms) {
    uint32_t v = clamp_u(ini_ms, rescue_ms, 5000);
    if (stall_ms && v + 250 > stall_ms) v = stall_ms > 750 ? stall_ms - 250 : 500;
    return v < rescue_ms ? rescue_ms : v;
}

// queue op labels ----
// K2 action opcodes (CSWSObject action dispatcher 0x005d56b0; RE known_functions + AIActionUseObject 0x5DFBE0 body).
inline const char* op_short(uint32_t op) {
    switch (op) {
        case 0x01: return "MoveToPoint";
        case 0x11: return "CheckMoveToObjectRadius";
        case 0x13: return "ChangeFacingObject";
        case 0x14: return "OpenDoor";
        case 0x18: return "DialogObject";
        case 0x1e: return "Wait";
        case 0x28: return "UseObject";
        case 0x0c: return "Attack";
        case 0x0f: return "AttackObject";
        case 0x2e: return "CombatRound";
        case 0x3f: return "Combat3F";
        default: return "?";
    }
}
// "0x28/UseObject", "0x00/empty", "0x5a/?"; an unreadable queue prints "invalid".
inline const char* op_label(uint32_t op, bool valid, char* out, size_t cap) {
    if (!out || !cap) return "";
    if (!valid)
        std::snprintf(out, cap, "invalid");
    else if (!op)
        std::snprintf(out, cap, "0x00/empty");
    else
        std::snprintf(out, cap, "0x%02x/%s", unsigned(op), op_short(op));
    return out;
}
// "[01,11,13,1e,28]" for the first n ops of the whole queue (any group).
inline const char* ops_list(const uint32_t* ops, int n, char* out, size_t cap) {
    if (!out || !cap) return "";
    size_t k = 0;
    out[0] = 0;
    k += size_t(std::snprintf(out, cap, "["));
    for (int i = 0; i < n && k < cap; ++i)
        k += size_t(std::snprintf(out + k, cap - k, "%s%02x", i ? "," : "", unsigned(ops[i])));
    if (k < cap) std::snprintf(out + k, cap - k, "]");
    return out;
}
inline bool has_op(const uint32_t* ops, int n, uint32_t op) {
    for (int i = 0; i < n; ++i)
        if (ops[i] == op) return true;
    return false;
}
// The ops that make up a K2 use/approach (INT03 adoptable + the approach helpers K2 queues in front of a use).
inline bool use_type(uint32_t op) {
    return op == 0x01 || op == 0x11 || op == 0x13 || op == 0x14 || op == 0x18 || op == 0x1e || op == 0x28;
}

// R key routing ----
enum class KeyRoute : uint8_t { none, interact, refuse_combat, refuse_drawn, refuse_gate, swallow, refuse_faulted };
inline const char* key_route_name(KeyRoute r) {
    static const char* n[] = {"none", "interact", "combat", "drawn_off", "gate", "swallowed", "faulted"};
    return unsigned(r) < sizeof(n) / sizeof(*n) ? n[unsigned(r)] : "?";
}
struct KeyInput {
    bool press = false;     // R rising edge this frame (physical)
    bool live = false;      // INT04 "active": JKA gameplay, JA owns the player, Action context (R is the bridge's here)
    bool drawn = false;     // a weapon is drawn (INPUT02)
    bool fight = false;     // BASH03 assess.fight: K2 +0x520 AND a live CB01 hostile within bash_threat_dm
    bool hold = false;      // an INT04 hold / lease / DOORBASH / SABERUNLOCK hold is published (BASH03 RC2 flag)
    bool requested = false; // Live wanted (control.requested); false = KOTOR mode: R is vanilla K2
    bool key_off = false;   // The R key path faulted max_faults times this session (FeatureFaults::key_off)
};
// What R does this frame. KOTOR mode, Classic and K2 GUIs never reach here with live=true; they keep R native.
inline KeyRoute route_key(const KeyInput& in, const Config& c) {
    if (!c.enabled || !in.press || !in.requested) return KeyRoute::none;
    if (in.hold) return KeyRoute::swallow;           // never re-queue K2's DefaultAction mid-hold
    if (!in.live) return KeyRoute::none;             // GUI/pause/scene/Classic: K2's own R
    if (in.key_off) return KeyRoute::refuse_faulted; // Only R is off; the click keeps working
    if (in.fight && !c.key_combat) return KeyRoute::refuse_combat;
    if (in.drawn && !c.key_drawn) return KeyRoute::refuse_drawn;
    return KeyRoute::interact;
}
// While a hold is published, a physical R press must not reach K2 (it is in its GUI context then).
inline bool swallow_native_r(bool enabled, bool requested, bool hold) {
    return enabled && requested && hold;
}

// the rescue decision ----
enum class Kind : uint8_t { none, creature, door, placeable }; // same order as kja_int03::Kind
enum class Verdict : uint8_t {
    wait,
    container,
    onused,
    skip_kind,
    skip_dispatch,
    skip_reach,
    skip_los,
    skip_trap,
    skip_locked,
    skip_unusable,
    skip_open,
    skip_nothing,
    skip_vm,
    skip_scene,
    skip_combat,
    skip_cooldown,
    skip_throttled,
    skip_sig,
    skip_faulted,
    skip_dead,
    skip_actor,
    skip_done,
    skip_disabled,
    skip_thread,
    skip_no_use,
    wait_native,
    skip_use_target,
    skip_actor_c0
};
inline const char* verdict_name(Verdict v) {
    static const char* n[] = {"wait",          "container",   "onused",     "kind",     "dispatch",  "reach",
                              "los",           "trap",        "locked",     "unusable", "open",      "nothing_native",
                              "vm_busy",       "scene",       "combat",     "cooldown", "throttled", "sig",
                              "faulted",       "dead",        "actor",      "once",     "disabled",  "thread",
                              "no_use_queued", "native_open", "use_target", "actor_c0"};
    return unsigned(v) < sizeof(n) / sizeof(*n) ? n[unsigned(v)] : "?";
}
inline bool is_skip(Verdict v) {
    return v != Verdict::wait && v != Verdict::wait_native && v != Verdict::container && v != Verdict::onused;
}
// The placeable as the native reader saw it at trigger time (server object fields, see the native header).
struct Placeable {
    bool valid = false;          // server placeable resolved (AsPlaceable vtable +0x48)
    bool useable = false;        // +0x380 Useable (the 0x19 handler's own test)
    bool locked = false;         // +0x2A0 Locked (AIActionUseObject's in-range else-branch)
    bool trapped = false;        // +0x2C8 armed trap flag (handler cases 0x18/0x1A clear it)
    bool has_inventory = false;  // +0x37C HasInventory
    bool inventory_open = false; // +0x390 inventory open latch
    bool has_onused = false;     // +0x344 OnUsed CExoString non-empty
    bool pending = false; // +0x4A8 K2's container first pass ran (open anim + Wait queued); its second pass clears it
    float pos[3]{NAN, NAN, NAN};
};
struct RescueInput {
    bool enabled = false; // cfg.rescue (Live) or cfg.rescue_kotor (KOTOR)
    bool kotor = false;   // a K-hold (KOTOR mode) rather than an INT04 Live hold
    Kind kind = Kind::none;
    bool dispatched_use = false; // Live: INT04 dispatch ok via cb 0x841CE0; KOTOR: a UseObject (0x28) is in the queue
    bool use_match = false;      // The first queued UseObject (0x28) names this object (action +0x38)
    bool actor_ok = false;  // The actor's vtable +0xC0 is the measured nullsub (K2's skipped pre-use call is a no-op)
    bool queued = false;    // queue non-empty or unreadable
    uint64_t idle_ms = 0;   // ms since the hold's last progress (feet >= 5 cm, head op change, bash roll)
    bool rescued = false;   // this hold already rescued (one per hold)
    bool cooldown = false;  // this target rescued less than cooldown_ms ago
    bool throttled = false; // per_minute rescues in the last 60 s
    bool sig_ok = false;    // the seam signature gate passed
    bool faulted = false;   // the rescue disabled itself after max_faults SEH faults
    bool game_thread = false;
    bool scene = false; // GUI, pause, dialogue, cutscene
    bool alive = false, same_actor = false;
    bool vm_idle = false; // VM internal +0x28 == -1
    bool combat = false;  // K2 +0x520 or a combat op queued (KOTOR) / BASH03 fight (Live)
    float feet[3]{NAN, NAN, NAN};
    bool los = false; // client HasLineOfSight(pc, object)
    Placeable p;
};
inline bool finite3(const float* v) {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}
inline float horizontal(const float* a, const float* b) {
    const float dx = a[0] - b[0], dy = a[1] - b[1];
    return std::sqrt(dx * dx + dy * dy);
}
// Order matters only for the reason that is logged: cheap/structural guards first, then position, then object state.
inline Verdict decide(const RescueInput& in, const Config& c) {
    if (!in.enabled || !c.enabled) return Verdict::skip_disabled;
    if (in.kind != Kind::placeable) return Verdict::skip_kind; // doors and creatures keep their native path
    if (!in.dispatched_use) return in.kotor ? Verdict::skip_no_use : Verdict::skip_dispatch;
    if (!in.queued) return Verdict::wait;               // drained: K2 finished on its own
    if (in.idle_ms < c.rescue_ms) return Verdict::wait; // recent progress: K2 keeps its chance
    if (in.rescued) return Verdict::skip_done;
    if (!in.use_match) return Verdict::skip_use_target; // only K2's own queued use of THIS object
    if (in.p.pending && in.idle_ms < c.pending_ms)
        return Verdict::wait_native; // K2's own open is running (first pass done)
    if (!in.sig_ok) return Verdict::skip_sig;
    if (in.faulted) return Verdict::skip_faulted;
    if (!in.game_thread) return Verdict::skip_thread;
    if (in.scene) return Verdict::skip_scene;
    if (!in.same_actor) return Verdict::skip_actor;
    if (!in.actor_ok) return Verdict::skip_actor_c0;
    if (!in.alive) return Verdict::skip_dead;
    if (in.combat) return Verdict::skip_combat;
    if (in.cooldown) return Verdict::skip_cooldown;
    if (in.throttled) return Verdict::skip_throttled;
    if (!in.p.valid || !finite3(in.p.pos) || !finite3(in.feet)) return Verdict::skip_nothing;
    if (horizontal(in.feet, in.p.pos) > c.reach_m) return Verdict::skip_reach;
    if (std::fabs(in.feet[2] - in.p.pos[2]) > c.dz_m) return Verdict::skip_reach;
    if (!in.los) return Verdict::skip_los;
    if (!in.p.useable) return Verdict::skip_unusable;
    if (in.p.trapped) return Verdict::skip_trap;  // never fire a trap on the player's behalf
    if (in.p.locked) return Verdict::skip_locked; // locks stay K2's (Security / Bash / key)
    if (!in.vm_idle) return Verdict::skip_vm;
    if (in.p.has_inventory) {
        if (in.p.inventory_open) return Verdict::skip_open;
        return Verdict::container; // OpenInventory, then the 0x19 used event
    }
    if (in.p.has_onused) return Verdict::onused; // the 0x19 used event only
    return Verdict::skip_nothing;                // conversation-only etc.: left to K2
}

// rescue bookkeeping ----
// One rescue per hold; per target once per cooldown; global <= per_minute in any 60 s; faults turn it off. KOTOR-mode
// faults (observer or KOTOR rescue) count in kotor_faults and set kotor_off only; Live rescue faults count in faults
// and set off, which stops both rescues (decide sees faulted for either mode).
struct Ledger {
    uint32_t target[8]{};
    uint64_t at[8]{};
    unsigned next = 0;
    uint64_t recent[16]{};
    unsigned recent_n = 0;
    unsigned rescues = 0, skips = 0, faults = 0, kotor_rescues = 0;
    bool off = false;
    unsigned kotor_faults = 0;
    bool kotor_off = false;
    bool off_for(bool kotor) const { return off || (kotor && kotor_off); }
    bool cooling(uint32_t t, uint64_t now, const Config& c) const {
        for (unsigned i = 0; i < 8; ++i)
            if (target[i] == t && at[i] && now - at[i] < c.cooldown_ms) return true;
        return false;
    }
    bool throttled(uint64_t now, const Config& c) const {
        unsigned n = 0;
        for (unsigned i = 0; i < 16; ++i)
            if (recent[i] && now - recent[i] < 60000) ++n;
        return n >= c.per_minute;
    }
    void record(uint32_t t, uint64_t now, bool kotor) {
        target[next % 8] = t;
        at[next % 8] = now ? now : 1;
        ++next;
        recent[recent_n++ % 16] = now ? now : 1;
        ++rescues;
        if (kotor) ++kotor_rescues;
    }
    bool fault(const Config& c) {
        ++faults;
        if (faults >= c.max_faults) off = true;
        return off;
    }
    // A KOTOR-mode fault; returns true when the KOTOR observer + rescue are now off. Never touches `off`.
    bool kotor_fault(const Config& c) {
        ++kotor_faults;
        if (kotor_faults >= c.max_faults) kotor_off = true;
        return kotor_off;
    }
};
// INTERACT01's own fault switch for its NEW per-frame paths (the R key and the drawn prompt).
enum class Feature : uint8_t { key, drawn };
struct FeatureFaults {
    unsigned key = 0, drawn = 0;
    bool key_off = false, drawn_off = false;
    // Returns true when this fault turned the feature off.
    bool fault(Feature f, const Config& c) {
        unsigned& n = f == Feature::key ? key : drawn;
        bool& off = f == Feature::key ? key_off : drawn_off;
        ++n;
        const bool was = off;
        if (n >= c.max_faults) off = true;
        return off && !was;
    }
};
// The hold stays open (counts as queued + progress) for settle_ms after a container rescue, so the loot GUI opens
// inside the hold (the hold then freezes in the scene and ends after the GUI closes) instead of a JA hand-back 0.2 s
// before it.
struct Settle {
    uint64_t until = 0;
    void arm(uint64_t now, const Config& c) { until = now + c.settle_ms; }
    bool keep(uint64_t now) const { return until && now < until; }
    void clear() { until = 0; }
};
// At most one trace line per trace_ms and trace_max per hold.
struct Trace {
    uint64_t last = 0;
    unsigned lines = 0;
    bool started = false;
    void reset() {
        last = 0;
        lines = 0;
        started = false;
    }
    bool due(uint64_t now, const Config& c) {
        if (!c.trace || lines >= c.trace_max) return false;
        if (started && now - last < c.trace_ms) return false;
        started = true;
        last = now;
        ++lines;
        return true;
    }
};

// KOTOR-mode observer (K-hold) ----
// F10 off: K2 owns everything. A press edge (world LMB or R) records K2's focus; if a use-type op is queued within
// kotor_window_ms, a passive K-hold follows that queue: head changes, progress, and how it ends. The bridge never takes
// ownership and never cancels in KOTOR mode; the only active step is the optional rescue (same guards as Live, plus a
// UseObject (0x28) must be queued, so a plain click-to-move next to a container never opens it).
enum class KEnd : uint8_t { none, done, stall, cancel, lost };
inline const char* kend_name(KEnd e) {
    static const char* n[] = {"none", "done", "stall", "cancel", "lost"};
    return n[unsigned(e)];
}
struct KSample {
    bool requested = false; // Live wanted: the observer is off
    bool usable = false;    // player valid, no GUI, no pause, game thread
    bool press = false;     // world LMB or R rising edge
    uint32_t focus = none;  // K2 focus (server id) at this frame
    Kind kind = Kind::none;
    uint32_t player = none, area = none;
    bool queue_valid = true;
    uint32_t head = 0;
    uint32_t ops[6]{};
    int n = 0;
    float feet[3]{NAN, NAN, NAN};
};
struct KHold {
    bool armed = false, held = false;
    uint32_t target = none, player = none, area = none;
    Kind kind = Kind::none;
    uint64_t pressed_at = 0, since = 0, progress_at = 0;
    uint32_t last_head = 0;
    float mark[3]{NAN, NAN, NAN};
    bool rescued = false, stall_logged = false;
    unsigned presses = 0, holds = 0, ends = 0;
    enum class Event : uint8_t { none, press, begin, head, stall, end };
    // Returns the most important event of this frame (the bridge logs it); `end` is filled for Event::end.
    Event step(const KSample& s, uint64_t now, const Config& c, KEnd& end, uint32_t& from_head) {
        end = KEnd::none;
        from_head = last_head;
        if (s.requested || !c.enabled || !c.observe) {
            if (held || armed) {
                armed = false;
                if (held) {
                    held = false;
                    end = KEnd::lost;
                    ++ends;
                    return Event::end;
                }
            }
            return Event::none;
        }
        if (held && (s.player != player || s.area != area)) {
            held = false;
            armed = false;
            end = KEnd::lost;
            ++ends;
            return Event::end;
        }
        if (s.press && s.usable) {
            const bool was = held;
            armed = true;
            pressed_at = now;
            target = s.focus;
            kind = s.kind;
            player = s.player;
            area = s.area;
            ++presses;
            if (was) {
                held = false;
                end = KEnd::cancel;
                ++ends;
                return Event::end;
            } // a new press supersedes the old K-hold
            return Event::press;
        }
        if (armed && !held) {
            if (now - pressed_at > c.kotor_window_ms) {
                armed = false;
                return Event::none;
            }
            if (s.queue_valid && use_type(s.head)) {
                held = true;
                armed = false;
                since = progress_at = now;
                last_head = s.head;
                rescued = false;
                stall_logged = false;
                ++holds;
                for (int i = 0; i < 3; ++i) mark[i] = s.feet[i];
                return Event::begin;
            }
            return Event::none;
        }
        if (!held) return Event::none;
        bool moved = false;
        if (finite3(s.feet)) {
            if (!finite3(mark)) {
                for (int i = 0; i < 3; ++i) mark[i] = s.feet[i];
            } else {
                const float dx = s.feet[0] - mark[0], dy = s.feet[1] - mark[1], dz = s.feet[2] - mark[2];
                if (dx * dx + dy * dy + dz * dz >= .05f * .05f) {
                    moved = true;
                    for (int i = 0; i < 3; ++i) mark[i] = s.feet[i];
                }
            }
        }
        if (moved) progress_at = now;
        if (s.queue_valid && s.head == 0) {
            held = false;
            end = KEnd::done;
            ++ends;
            return Event::end;
        }
        if (s.queue_valid && s.head != last_head) {
            from_head = last_head;
            last_head = s.head;
            progress_at = now;
            return Event::head;
        }
        if (!stall_logged && now - progress_at >= c.kotor_stall_ms) {
            stall_logged = true;
            end = KEnd::stall;
            return Event::stall;
        } // logged; K2 keeps going
        return Event::none;
    }
    uint64_t idle(uint64_t now) const { return held && now >= progress_at ? now - progress_at : 0; }
    uint64_t elapsed(uint64_t now) const { return held && now >= since ? now - since : 0; }
};

// GUI edges near a hold ----
struct GuiEdge {
    bool was = false;
    uint64_t hold_end = 0;
    bool holding = false;
    // Returns +1 (opened) / -1 (closed) when the edge is within window of a hold (or during it), else 0.
    int step(bool gui, bool hold_now, uint64_t now, const Config& c) {
        if (holding && !hold_now) hold_end = now;
        holding = hold_now;
        int r = 0;
        if (gui != was) {
            const bool close_by = hold_now || (hold_end && now - hold_end <= c.gui_window_ms);
            if (close_by) r = gui ? 1 : -1;
        }
        was = gui;
        return r;
    }
};
}
