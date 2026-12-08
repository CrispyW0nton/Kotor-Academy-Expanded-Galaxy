// Native seams for the placeable rescue, the KOTOR-mode observer, the GUI-edge line and the drawn R prompt. Policy:
// interact01_core_INTERACT01_v001.h. Game thread only; every native entry is SEH guarded; no engine pointer is kept
// across frames.
//
//  - CSWSPlaceable::OpenInventory 0x5F5590: __thiscall(placeable, uint32 actor_oid, int play_anim), RET 8 [M disasm].
//    Body [M decomp 75096ff]: if(+0x390 open==0 && +0x37C HasInventory!=0 && client latch clear && the actor has a
//    player record){notify the client (loot GUI with the real inventory); post script event 0x16 (OnOpen);
//    if(play_anim) anim 0x275B; +0x390=1}. AIActionUseObject calls it as pass 2 of its in-range branch (play_anim=0
//    after its own anim + Wait).
//  - The used signal, exactly as AIActionUseObject's success tail LAB_005e0c7b [M decomp 63305-63322]:
//    ev=operator_new(0x34) 0x919723 (cdecl, the game CRT: the engine frees the event); CScriptEvent::CScriptEvent
//    0x5E1A60 (__thiscall, RET 0) [M disasm]; *(uint16*)ev=0x19; aim=CServerExoApp::GetServerAIMaster 0x51C280
//    (__thiscall(srv), RET 0; returns [[srv+4]+0x10044]) [M disasm]; CServerAIMaster::AddEventDeltaTime 0x51E170
//    (__thiscall(aim, days=0, time=0, caller=actor, object=placeable, event=10, ev), RET 0x18) [M disasm; THROWNATIVE02
//    detours the same site with the same prologue]. CSWSPlaceable::vfunc_30 0x5F2FE0 case 0x19 [M decomp 74482]:
//    if(+0x380 Useable){+0x3B0 LastUsedBy=caller; RunScript(+0x344 OnUsed, self)} -- on the AI master's own update,
//    never on the bridge's stack.
//  - Guards read from the placeable (AIActionUseObject in-range branch [M decomp]): +0x380 Useable (return 3 when 0);
//    +0x2C8 armed trap (posts 0x1A OnTrapTriggered); +0x37C HasInventory; +0x2A0 Locked (the else-branch runs the key
//    check); +0x390 inventory open. Server object type byte +8 == 9 = placeable; AsSWSPlaceable = vtable +0x48.
//  - ClearCreatureActionsAndTargets 0x51CB10 (RET 4): the vanilla cancel INT04 already uses.
//  - VM idle: [0xA1B4A8] -> +0x1C internal -> +0x28 recursion level == -1 (the TESTKIT01 open rule).
//  - GUI manager: client internal +0x274; live panels +0x88 (array) / +0x8C (count).
//  - container first pass: placeable vfunc +0x7C(0x275B) (SetAnimation: +0xD8 = anim) then +0x4A8=1
//    (0x5E06F8/0x5E0B6F); second pass: OpenInventory(actor,0); +0x4A8=0 (0x5E0563/0x5E09C1); fld1; fstp [+0xDC]
//    (0x5E0570/0x5E09CE) [M disasm].
//  - the actor call before the in-range branch, mov eax,[edx+0xC0]; call eax at 0x5E00DD: CSWSCreature, CSWSObject and
//    CSWSPlaceable vtables (0x994F5C / 0x99450C / 0x996A34) all hold 0x40E770 there = push ebp; mov ebp,esp; push ecx;
//    mov [ebp-4],ecx; mov esp,ebp; pop ebp; ret 4 (a nullsub) [M disasm].
//  - UseObject's target object = the action's first parameter at +0x38 (0x5DFBE0 memcpy(&id, action+0x38, 4);
//    RunActions
//    0x5D56B0 passes the same action struct CM01 reads: op +0, group +0x6C) [M decomp].
#pragma once
#include "interact01_core_INTERACT01_v001.h"
#include "interact_native_INT03_v001.h"
#include <windows.h>
#include <cstring>

namespace kja_interact01 {
inline Config cfg;
inline void (*report)(const char*, ...) = nullptr;
#define INTERACT01_LOG(...)                                                                                            \
    do {                                                                                                               \
        if (::kja_interact01::report) ::kja_interact01::report(__VA_ARGS__);                                           \
    } while (0)
inline DWORD game_thread = 0; // set by the bridge at configure time; 0 = tests (no thread test)
inline bool on_game_thread() {
    return !game_thread || GetCurrentThreadId() == game_thread;
}

// the seams ----
struct Api {
    using OpenInventory = void(__thiscall*)(uintptr_t, uint32_t, int);
    using EventCtor = uintptr_t(__thiscall*)(uintptr_t);
    using AiMaster = uintptr_t(__thiscall*)(uintptr_t);
    using AddEvent = int(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uintptr_t);
    using New = uintptr_t(__cdecl*)(size_t);
    using Interrupt = void(__thiscall*)(uintptr_t, uint32_t);
    using Lookup = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
    OpenInventory open_inventory = reinterpret_cast<OpenInventory>(0x5f5590);
    EventCtor event_ctor = reinterpret_cast<EventCtor>(0x5e1a60);
    AiMaster ai_master = reinterpret_cast<AiMaster>(0x51c280);
    AddEvent add_event = reinterpret_cast<AddEvent>(0x51e170);
    New op_new = reinterpret_cast<New>(0x919723);
    Interrupt interrupt = reinterpret_cast<Interrupt>(0x51cb10);
    Lookup server_object = reinterpret_cast<Lookup>(0x51c0a0);
    uintptr_t vm_global = 0xa1b4a8;
    uintptr_t actor_c0 = 0x40e770; // The nullsub every server object class has at vtable +0xC0 [M]
};
inline Api api;
struct Sig {
    uintptr_t at;
    uint8_t n;
    uint8_t b[10];
};
constexpr Sig sigs[] = {
    {0x5f5590, 10, {0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x1b, 0x46, 0x95, 0x00}}, // OpenInventory
    {0x5e1a60, 10, {0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68, 0x91, 0x3c, 0x95, 0x00}}, // CScriptEvent ctor
    {0x51c280, 8, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08, 0x89, 0x4d}},              // GetServerAIMaster
    {0x51e170, 6, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x24}},             // AddEventDeltaTime (THROWNATIVE02 site)
    {0x919723, 8, {0x8b, 0xff, 0x55, 0x8b, 0xec, 0x83, 0xec, 0x0c}}, // operator_new
    {0x51cb10, 8, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x10, 0x89, 0x4d}}, // ClearCreatureActionsAndTargets
    {0x40e770,
     10,
     {0x55, 0x8b, 0xec, 0x51, 0x89, 0x4d, 0xfc, 0x8b, 0xe5, 0x5d}}, // The vtable +0xC0 nullsub (then c2 04 00)
};
struct SigState {
    bool checked = false, ok = false;
    uintptr_t bad = 0;
};
inline SigState sig;
// detour_ok: THROWNATIVE02 is installed (throw_trace=1) and owns 0x51E170 with a forwarding JMP; calling the site then
// runs its forwarding wrapper, which calls the original through its trampoline (the same path K2's own callers take).
inline bool check_signatures(bool detour_ok) {
    sig = SigState{};
    sig.checked = true;
    __try {
        for (const auto& s : sigs) {
            const auto* p = reinterpret_cast<const uint8_t*>(s.at);
            if (!memcmp(p, s.b, s.n)) continue;
            if (s.at == 0x51e170 && detour_ok && p[0] == 0xe9) continue;
            sig.bad = s.at;
            return false;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        sig.bad = 1;
        return false;
    }
    sig.ok = true;
    return true;
}
inline bool vm_idle() {
    __try {
        const auto vm = *reinterpret_cast<uintptr_t*>(api.vm_global);
        if (!vm) return false;
        const auto in = *reinterpret_cast<uintptr_t*>(vm + 0x1c);
        if (!in) return false;
        return *reinterpret_cast<int*>(in + 0x28) == -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
template <class T> inline T rd(uintptr_t p, unsigned o) {
    return *reinterpret_cast<T*>(p + o);
}
constexpr unsigned pl_locked = 0x2a0, pl_trap = 0x2c8, pl_onused = 0x344, pl_has_inventory = 0x37c, pl_useable = 0x380,
                   pl_open = 0x390;
constexpr unsigned pl_pending = 0x4a8, pl_anim_dc = 0xdc; // First-pass flag; the float K2's second pass sets to 1.0f
// K2 calls actor->vfunc(+0xC0)(target) before its in-range branch; the rescue skips that call, so it requires the
// actor's slot to be the measured nullsub.
inline bool actor_c0_ok(uintptr_t actor) {
    __try {
        const auto vt = actor ? rd<uintptr_t>(actor, 0) : 0;
        return vt && rd<uintptr_t>(vt, 0xc0) == api.actor_c0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Server placeable for a server id (0 when the object is not a placeable). Type byte +8 == 9, AsSWSPlaceable vtable
// +0x48.
inline uintptr_t server_placeable(uintptr_t srv, uint32_t id) {
    const auto o = api.server_object(srv, id & 0x7fffffffu);
    if (!o) return 0;
    if (rd<uint8_t>(o, 8) != 9) return 0;
    return kja_interact::vcast(o, 0x48);
}
inline bool read_placeable(uintptr_t srv, uint32_t id, uint32_t area, Placeable& p, uintptr_t& pl) {
    p = Placeable{};
    pl = 0;
    __try {
        pl = server_placeable(srv, id);
        if (!pl) return false;
        if (rd<uint32_t>(pl, 0x90) != area) {
            pl = 0;
            return false;
        }
        p.useable = rd<int>(pl, pl_useable) != 0;
        p.locked = rd<int>(pl, pl_locked) != 0;
        p.trapped = rd<int>(pl, pl_trap) != 0;
        p.has_inventory = rd<int>(pl, pl_has_inventory) != 0;
        p.inventory_open = rd<int>(pl, pl_open) != 0;
        p.pending = rd<int>(pl, pl_pending) != 0;
        const char* s = rd<const char*>(pl, pl_onused);
        const uint32_t len = rd<uint32_t>(pl, pl_onused + 4);
        p.has_onused = s && len > 0 && len < 64 && s[0];
        for (unsigned k = 0; k < 3; ++k) p.pos[k] = rd<float>(pl, 0x94 + 4 * k);
        p.valid = finite3(p.pos);
        return p.valid;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        p = Placeable{};
        pl = 0;
        return false;
    }
}
struct Done {
    bool cleared = false, opened = false, posted = false;
    int add_result = 0;
    int anim = -1;
};
// The rescue itself: K2's vanilla cancel, then (container) K2's second pass exactly -- OpenInventory, +0x4A8=0,
// +0xDC=1.0f -- with the open animation only when no first pass played it (anim = !pending), then K2's own used event.
// Returns false on an SEH fault (the caller counts faults; 2 turn the rescue off for the session).
inline bool perform(uintptr_t srv, uint32_t pid, uintptr_t pl, uint32_t target, bool container, bool anim, Done& d) {
    d = Done{};
    __try {
        api.interrupt(srv, pid);
        d.cleared = true;
        if (container) {
            d.anim = anim ? 1 : 0;
            api.open_inventory(pl, pid, d.anim);
            d.opened = rd<int>(pl, pl_open) != 0;              // OpenInventory sets +0x390 = 1 when it ran
            *reinterpret_cast<int*>(pl + pl_pending) = 0;      // 0x5E0563: mov dword [eax+0x4a8], 0
            *reinterpret_cast<float*>(pl + pl_anim_dc) = 1.0f; // 0x5E0570: fld1; fstp dword [ecx+0xdc]
        }
        const uintptr_t ev = api.op_new(0x34);
        if (ev) {
            const uintptr_t e = api.event_ctor(ev);
            *reinterpret_cast<uint16_t*>(e ? e : ev) = 0x19;
            const uintptr_t aim = api.ai_master(srv);
            if (aim) {
                d.add_result = api.add_event(aim, 0, 0, pid, target & 0x7fffffffu, 10, e ? e : ev);
                d.posted = true;
            }
            // aim==0 cannot happen on a running server; the event then leaks (0x34 bytes), never double-frees.
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Live hold state (INT04 driver) ----
struct Live {
    uint32_t target = none;
    Kind kind = Kind::none;
    uintptr_t cb = 0;
    bool dispatched = false;
    uint64_t begun = 0;
    bool rescued = false;
    uint32_t skip_logged = 0;
    float start[3]{NAN, NAN, NAN};
    Settle settle;
    Trace trace;
};
inline Live live;
inline Ledger ledger;
inline FeatureFaults ffaults; // R key / drawn prompt faults (never kja_int03::fault)
// Called from the INT04 driver's SEH handlers for the R key and the drawn prompt. Logs every fault; after max_faults
// only that feature is off for the session. Holstered clicks, doors, dialogue and containers are not affected.
inline void feature_fault(Feature f, const char* where) {
    const bool now_off = ffaults.fault(f, cfg);
    const unsigned n = f == Feature::key ? ffaults.key : ffaults.drawn;
    INTERACT01_LOG("INTERACT01 fault where=%s count=%u max=%u (holstered interaction unaffected)%s", where, n,
                   cfg.max_faults,
                   now_off ? (f == Feature::key ? " -> INTERACT01 key disabled why=faults"
                                                : " -> INTERACT01 drawn prompt disabled why=faults")
                           : "");
}
struct Stats {
    unsigned keys = 0, refusals = 0, swallowed = 0, rescues = 0, skips = 0, kotor_presses = 0, kotor_holds = 0,
             kotor_rescues = 0, gui_edges = 0, drawn_prompts = 0;
};
inline Stats stats;
inline volatile LONG swallowed_raw = 0; // incremented by the keyboard filter (game thread), reported by the frame
inline LONG swallowed_seen = 0;
inline Kind kind_of(kja_int03::Kind k) {
    return Kind(uint8_t(k));
}
inline void live_begin(uint32_t target, kja_int03::Kind k, uintptr_t cb, bool dispatched, uint64_t now,
                       const float* feet) {
    live = Live{};
    live.target = target;
    live.kind = kind_of(k);
    live.cb = cb;
    live.dispatched = dispatched;
    live.begun = now;
    if (feet)
        for (int i = 0; i < 3; ++i) live.start[i] = feet[i];
}
inline void live_end() {
    live.settle.clear();
    live.target = none;
    live.kind = Kind::none;
    live.dispatched = false;
}
inline bool keep_open(uint64_t now) {
    return cfg.enabled && live.settle.keep(now);
}

// Native snapshot used by both rescues (frame-local).
struct Scene {
    bool scene = false, combat = false;
};
inline void log_skip(uint32_t target, Verdict v, uint32_t& logged, bool kotor) {
    const uint32_t bit = 1u << (unsigned(v) & 31);
    if (logged & bit) return;
    logged |= bit;
    ++stats.skips;
    ++ledger.skips;
    INTERACT01_LOG("INTERACT01 rescue skip target=%08x why=%s mode=%s", target, verdict_name(v),
                   kotor ? "kotor" : "live");
}
// Evaluate (and if due, run) the rescue for a hold. Q = the player's queue (kja_int03::queue). Returns the verdict.
inline Verdict rescue_step(const kja_int03::Native& n, const kja_int03::Queue& q, uint32_t target, Kind kind,
                           bool dispatched_use, bool use_match, uint64_t idle_ms, bool& rescued, uint32_t& skip_logged,
                           const Scene& sc, bool kotor, uint64_t now, Settle* settle) {
    RescueInput in;
    in.enabled = (kotor ? cfg.rescue_kotor : cfg.rescue) && !ledger.off_for(kotor);
    in.kotor = kotor;
    in.kind = kind;
    in.dispatched_use = dispatched_use;
    in.use_match = use_match;
    in.queued = !q.valid || q.op != 0;
    in.idle_ms = idle_ms;
    in.rescued = rescued;
    // Cheap exits first: no native reads until the hold is idle for rescue_ms.
    Verdict v = decide(in, cfg);
    if (v == Verdict::wait || v == Verdict::skip_disabled || v == Verdict::skip_kind || v == Verdict::skip_dispatch ||
        v == Verdict::skip_no_use)
        return v == Verdict::skip_disabled || v == Verdict::skip_kind ? Verdict::wait : v;
    in.cooldown = ledger.cooling(target, now, cfg);
    in.throttled = ledger.throttled(now, cfg);
    in.sig_ok = sig.ok;
    in.faulted = ledger.off_for(kotor);
    in.game_thread = on_game_thread();
    in.scene = sc.scene;
    in.combat = sc.combat || q.combat;
    in.same_actor = true;
    in.alive = !q.dead;
    in.vm_idle = vm_idle();
    in.actor_ok = actor_c0_ok(n.player);
    for (unsigned k = 0; k < 3; ++k) in.feet[k] = rd<float>(n.player, 0x94 + 4 * k);
    uintptr_t pl = 0;
    read_placeable(n.srv, target, n.area, in.p, pl);
    if (pl) {
        const auto co = kja_int03::client_object(n, target & 0x7fffffffu);
        in.los = co && kja_int03::visible(n, co);
    }
    v = decide(in, cfg);
    if (v ==
        Verdict::wait_native) { // K2's own container open is running: logged once per hold, re-evaluated every frame
        const uint32_t bit = 1u << (unsigned(v) & 31);
        if (!(skip_logged & bit)) {
            skip_logged |= bit;
            INTERACT01_LOG("INTERACT01 rescue wait target=%08x why=native_open idle_ms=%llu pending_ms=%u mode=%s",
                           target, static_cast<unsigned long long>(idle_ms), cfg.pending_ms, kotor ? "kotor" : "live");
        }
        return v;
    }
    if (is_skip(v)) {
        log_skip(target, v, skip_logged, kotor);
        return v;
    }
    if (v != Verdict::container && v != Verdict::onused) return v;
    Done d;
    const bool ok = perform(n.srv, n.pid, pl, target, v == Verdict::container, !in.p.pending, d);
    rescued = true;
    if (!ok) {
        // A KOTOR-mode rescue fault counts in the KOTOR ledger only (the Live rescue stays on).
        if (kotor) {
            const bool off = ledger.kotor_fault(cfg);
            INTERACT01_LOG("INTERACT01 rescue fault target=%08x route=%s kotor_faults=%u mode=kotor%s", target,
                           verdict_name(v), ledger.kotor_faults,
                           off ? " -> INTERACT01 kotor rescue disabled why=faults" : "");
            if (off) {
                cfg.rescue_kotor = false;
            }
            return Verdict::skip_faulted;
        }
        const bool off = ledger.fault(cfg);
        INTERACT01_LOG("INTERACT01 rescue fault target=%08x route=%s faults=%u%s", target, verdict_name(v),
                       ledger.faults, off ? " -> INTERACT01 rescue disabled why=faults" : "");
        return Verdict::skip_faulted;
    }
    ledger.record(target, now, kotor);
    ++stats.rescues;
    if (kotor) ++stats.kotor_rescues;
    if (v == Verdict::container && settle) settle->arm(now, cfg);
    char head[48];
    INTERACT01_LOG(
        "INTERACT01 rescue target=%08x route=%s dist=%.2f dz=%.2f head=%s after_ms=%llu cleared=%d open=%d anim=%d "
        "pending=%d post=%d add=%d use=%08x mode=%s result=ok",
        target, v == Verdict::container ? "container" : "onused", double(horizontal(in.feet, in.p.pos)),
        double(in.feet[2] - in.p.pos[2]), op_label(q.op, q.valid, head, sizeof head),
        static_cast<unsigned long long>(idle_ms), int(d.cleared), int(d.opened), d.anim, int(in.p.pending),
        int(d.posted), d.add_result, q.use_target, kotor ? "kotor" : "live");
    return v;
}
inline bool same_object(uint32_t a, uint32_t b) {
    return a != none && b != none && (a & 0x7fffffffu) == (b & 0x7fffffffu);
}
// The Live hold: trace + rescue. Called by the INT04 driver each frame while its hold is still running.
inline void live_hold_frame(const kja_int03::Native& n, const kja_int03::Queue& q, uint64_t now, uint64_t progress_at,
                            uint64_t elapsed_ms, bool scene, bool fight) {
    if (!cfg.enabled || live.target == none) return;
    const uint64_t idle = now >= progress_at ? now - progress_at : 0;
    if (live.trace.due(now, cfg)) {
        float feet[3];
        for (unsigned k = 0; k < 3; ++k) feet[k] = rd<float>(n.player, 0x94 + 4 * k);
        const float dx = feet[0] - live.start[0], dy = feet[1] - live.start[1], dz = feet[2] - live.start[2];
        const float moved = finite3(live.start) ? std::sqrt(dx * dx + dy * dy + dz * dz) * 100.f : -1.f;
        char head[48], ops[64];
        INTERACT01_LOG(
            "INTERACT01 trace target=%08x ms=%llu idle_ms=%llu head=%s ops=%s use=%08x valid=%d feet=(%.2f,%.2f,%.2f) moved_cm=%.1f scene=%d",
            live.target, static_cast<unsigned long long>(elapsed_ms), static_cast<unsigned long long>(idle),
            op_label(q.op, q.valid, head, sizeof head), ops_list(q.ops, q.n, ops, sizeof ops), q.use_target,
            int(q.valid), double(feet[0]), double(feet[1]), double(feet[2]), double(moved), int(scene));
    }
    if (live.rescued || scene) return;
    Scene sc;
    sc.scene = scene;
    sc.combat = fight;
    rescue_step(n, q, live.target, live.kind, live.dispatched && live.cb == 0x841ce0,
                same_object(q.use_target, live.target), idle, live.rescued, live.skip_logged, sc, false, now,
                &live.settle);
}

// The INT04 driver guards live_hold_frame with its own SEH (live_hold_safe04). A fault in the trace/rescue step counts
// in the Live ledger (max_faults -> rescue off) and ends rescue attempts for this hold; the INT03/INT04 hold keeps
// running and its stall cancel still bounds it. It never reaches kja_int03::fault.
inline void live_fault_seen() {
    live.rescued = true;
    const bool off = ledger.fault(cfg);
    INTERACT01_LOG("INTERACT01 rescue fault where=hold_frame target=%08x faults=%u%s", live.target, ledger.faults,
                   off ? " -> INTERACT01 rescue disabled why=faults" : "");
}

// KOTOR-mode observer ----
inline KHold khold;
struct KState {
    bool was_r = false, was_lmb = false;
    uint32_t skip_logged = 0;
    bool use_logged = false;
};
inline KState kstate;
// Scripted = the bridge's host.scripted_reason is a K2 scene (anything but NONE and APPROACH: dialogue, cutscene,
// stunt, movie, party GUI, loading, no player...). APPROACH is excluded exactly as the Live frame does
// (int03_frame.scene): K2 sets it for its own walk-up to a used object (ig+0xCC), i.e. during every normal KOTOR-mode
// use.
struct KInput {
    bool requested = false, player_valid = false, gui = false, paused = false, in_combat = false, r = false,
         lmb = false;
    bool scripted = false;
    uint64_t now = 0;
};
inline void kotor_inner(const KInput& in) {
    const bool r_edge = in.r && !kstate.was_r, l_edge = in.lmb && !kstate.was_lmb;
    kstate.was_r = in.r;
    kstate.was_lmb = in.lmb;
    KSample s;
    s.requested = in.requested;
    s.usable = in.player_valid && !in.gui && !in.paused && on_game_thread();
    s.press = (r_edge || l_edge);
    kja_int03::Native n;
    const bool have = !in.requested && s.usable && kja_int03::native(n);
    kja_int03::Queue q;
    if (have) {
        s.player = n.pid;
        s.area = n.area;
        const uint32_t cid = rd<uint32_t>(n.ci, 0x2b4);
        s.focus = cid == none || !cid ? none : (cid & 0x7fffffffu);
        if (s.focus != none) {
            const auto co = kja_int03::client_object(n, s.focus);
            s.kind = kind_of(kja_int03::kind_of(co));
        }
        q = kja_int03::queue(n);
        s.queue_valid = q.valid;
        s.head = q.op;
        s.n = q.n;
        for (int i = 0; i < q.n && i < 6; ++i) s.ops[i] = q.ops[i];
        for (unsigned k = 0; k < 3; ++k) s.feet[k] = rd<float>(n.player, 0x94 + 4 * k);
    } else if (!in.requested)
        s.usable = false;
    KEnd end = KEnd::none;
    uint32_t from = 0;
    const auto ev = khold.step(s, in.now, cfg, end, from);
    char a[48], b[48], ops[64];
    switch (ev) {
        case KHold::Event::press: {
            ++stats.kotor_presses;
            float d = -1;
            if (have && s.focus != none) {
                const auto co = kja_int03::client_object(n, s.focus);
                float p[3], pc[3];
                if (co && kja_int03::position(co, p) && kja_int03::position(n.pc, pc)) {
                    const float dx = p[0] - pc[0], dy = p[1] - pc[1], dz = p[2] - pc[2];
                    d = std::sqrt(dx * dx + dy * dy + dz * dz);
                }
            }
            INTERACT01_LOG("INTERACT01 kotor press src=%s target=%08x kind=%s dist=%.2f head=%s", r_edge ? "r" : "lmb",
                           s.focus, kja_int03::kind_name(kja_int03::Kind(uint8_t(s.kind))), double(d),
                           op_label(s.head, s.queue_valid, a, sizeof a));
            kstate.skip_logged = 0;
            kstate.use_logged = false;
            break;
        }
        case KHold::Event::begin:
            INTERACT01_LOG("INTERACT01 kotor hold target=%08x kind=%s head=-> %s ops=%s", khold.target,
                           kja_int03::kind_name(kja_int03::Kind(uint8_t(khold.kind))),
                           op_label(s.head, true, a, sizeof a), ops_list(s.ops, s.n, ops, sizeof ops));
            ++stats.kotor_holds;
            break;
        case KHold::Event::head:
            INTERACT01_LOG("INTERACT01 kotor hold target=%08x head=%s -> %s ms=%llu ops=%s", khold.target,
                           op_label(from, true, a, sizeof a), op_label(s.head, true, b, sizeof b),
                           static_cast<unsigned long long>(khold.elapsed(in.now)),
                           ops_list(s.ops, s.n, ops, sizeof ops));
            break;
        case KHold::Event::stall:
            INTERACT01_LOG("INTERACT01 kotor stall target=%08x head=%s ms=%llu ops=%s (K2 keeps its queue)",
                           khold.target, op_label(s.head, s.queue_valid, a, sizeof a),
                           static_cast<unsigned long long>(khold.elapsed(in.now)),
                           ops_list(s.ops, s.n, ops, sizeof ops));
            break;
        case KHold::Event::end:
            INTERACT01_LOG("INTERACT01 kotor end target=%08x why=%s ms=%llu rescue=%d", khold.target, kend_name(end),
                           static_cast<unsigned long long>(in.now >= khold.since ? in.now - khold.since : 0),
                           int(khold.rescued));
            break;
        default: break;
    }
    if (have && khold.held && !khold.rescued) {
        // The rescue finishes K2's OWN queued use, so its object is the first queued UseObject's (+0x38), not the
        // press-time focus. A different focus is logged once per K-hold.
        const uint32_t use = q.use_target == none ? none : (q.use_target & 0x7fffffffu);
        uint32_t target = khold.target;
        Kind kind = khold.kind;
        if (use != none && use != (khold.target & 0x7fffffffu)) {
            if (!kstate.use_logged) {
                kstate.use_logged = true;
                INTERACT01_LOG("INTERACT01 kotor use target=%08x focus=%08x (the rescue follows K2's queued UseObject)",
                               use, khold.target);
            }
            target = use;
            kind = kind_of(kja_int03::kind_of(kja_int03::client_object(n, use)));
        }
        Scene sc;
        sc.scene = in.gui || in.paused || in.scripted;
        sc.combat = in.in_combat; // Scripted scenes too (as Live)
        rescue_step(n, q, target, kind, use != none, same_object(use, target), khold.idle(in.now), khold.rescued,
                    kstate.skip_logged, sc, true, in.now, nullptr);
    }
}
inline void kotor_fault_seen() {
    khold.held = khold.armed = false;
    const bool off = ledger.kotor_fault(cfg);
    INTERACT01_LOG("INTERACT01 kotor observer fault kotor_faults=%u%s", ledger.kotor_faults,
                   off ? " -> observer and kotor rescue off for the session (Live rescue unaffected)" : "");
    if (off) {
        cfg.observe = false;
        cfg.rescue_kotor = false;
    }
}
inline void kotor_frame(const KInput& in) {
    if (!cfg.enabled || (!cfg.observe && !cfg.rescue_kotor)) return;
    // Observer faults use the KOTOR ledger (kotor_faults); the Live rescue is never switched off by them.
    __try {
        kotor_inner(in);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        kotor_fault_seen();
    }
}

// GUI edge near a hold ----
inline GuiEdge gui_edge;
inline uint32_t top_panel_vtable() {
    __try {
        const uintptr_t app = *reinterpret_cast<uintptr_t*>(kja_int03::api.app_global);
        const uintptr_t cl = app ? rd<uintptr_t>(app, 4) : 0, ci = cl ? rd<uintptr_t>(cl, 4) : 0,
                        manager = ci ? rd<uintptr_t>(ci, 0x274) : 0;
        if (!manager) return 0;
        const uintptr_t list = rd<uintptr_t>(manager, 0x88);
        const int n = rd<int>(manager, 0x8c);
        if (n <= 0 || n > 128 || !list) return 0;
        const uintptr_t panel = rd<uintptr_t>(list, 4 * unsigned(n - 1));
        return panel ? rd<uint32_t>(panel, 0) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
inline void gui_frame(bool gui, bool hold_now, uint64_t now) {
    if (!cfg.enabled) return;
    const int e = gui_edge.step(gui, hold_now, now, cfg);
    if (!e) return;
    ++stats.gui_edges;
    INTERACT01_LOG("INTERACT01 gui edge open=%d top=%08x(vtbl) during_hold=%d after_hold_ms=%lld", e > 0 ? 1 : 0,
                   e > 0 ? top_panel_vtable() : 0u, int(hold_now),
                   hold_now || !gui_edge.hold_end ? -1LL : static_cast<long long>(now - gui_edge.hold_end));
}

// drawn R prompt ----
struct Drawn {
    uint32_t id = none;
    kja_int03::Kind kind = kja_int03::Kind::none;
    uint64_t at = 0, next = 0;
    char text[96]{};
};
inline Drawn drawn;
inline const char* drawn_text(uint64_t now) {
    return cfg.enabled && cfg.key_drawn && !ffaults.drawn_off && drawn.id != none && now - drawn.at <= 300 ? drawn.text
                                                                                                           : nullptr;
}

inline void status() {
    INTERACT01_LOG(
        "INTERACT01 status enabled=%d keys=%u refusals=%u swallowed=%u rescues=%u skips=%u kotor_presses=%u kotor_holds=%u "
        "kotor_rescues=%u gui_edges=%u faults=%u rescue_off=%d kotor_faults=%u kotor_off=%d key_faults=%u key_off=%d "
        "drawn_faults=%u drawn_off=%d sig=%s",
        int(cfg.enabled), stats.keys, stats.refusals, stats.swallowed, stats.rescues, stats.skips, stats.kotor_presses,
        stats.kotor_holds, stats.kotor_rescues, stats.gui_edges, ledger.faults, int(ledger.off), ledger.kotor_faults,
        int(ledger.kotor_off), ffaults.key, int(ffaults.key_off), ffaults.drawn, int(ffaults.drawn_off),
        sig.ok        ? "ok"
        : sig.checked ? "mismatch"
                      : "unchecked");
}
}
