// SUPERSEDES doorbash_DOORBASH01_v001.h (include one).
//  - L5: a dispatched bash records its target as the interaction target (kja_int03::state.last_target, as INT04's issue
//    does), so FPV08 logs obj= and measures the K2 approach for this door, not for the previous target.
//  - L6: K2's BuildActionMenu conditions readable from plain fields (open/animating, locked, plot, area flag) are
//    checked BEFORE the focus edge and the action-list rebuild; a refusal after the focus edge (Bash disabled, saber
//    cut, no Bash, lists, execute) gives K2 back its previous focus (ci+0x2B4, UpdateFocusFeedback) and its action
//    lists.
//  - L7: refused while K2 reports the player in combat (server creature +0x520, bridge host.in_combat) unless the door
//    or placeable is the selected target; the INT04 waiver is armed only on the path where the INT04 hold begins ([kja]
//    door_bash_lease=0 now refuses with reason=lease_off: no player-scoped round waiver while JA drives the body).
//  - L8: kja_doorbash::status is part of "kja status"; the K2 reader re-validates a mapping it opened before JA stored
//    the magic (magic 0: closed and retried at 4 Hz) instead of latching it bad for the session.
//  - Why::melee_script (appended; BASHLIVE01 only) = the object has an OnMeleeAttacked script that a live swing would
//    skip; shown once as "Bash: holster and use the wheel".
// JKA-native bashing of doors and bashable placeables. This header makes K2 run its OWN Bash for it, through the INT04
// path.
//   focus edge (INT03) -> K2's own target action lists, rebuilt (INT04 read_lists: RefreshActionLists 0x74CFE0 +
//   BuildTargetMenu 0x7B40F0) -> the group-0 Bash entry -> INT04 target-scoped waiver armed for that player and that object
//   (kja_int04::arm) -> CSWGuiMainInterface::ExecuteTargetAction 0x751710 (ExecuteSelectedAction 0x7445D0 -> the entry's
//   callback, CSWCDoor/CSWCPlaceable::OnAttackAction 0x87BD10 / 0x841D40) -> by default an INT04 hold, which the bridge turns
//   into the interaction LEASE (K2 animates the bash with JA following; the hold ends when K2's queue drains).
// K2's rules decide the outcome: hardness, plot, "cannot be bashed", the plasma torch's DoorCutting (damage = the
// door's HP, INT04 RE). DOOR08 already mirrors a destroyed/opened door (open 0 -> 2/3) as passable in JA. One bash per
// swing: when the door took damage but still stands, or nothing happened within one round, K2's queue is cleared
// (0x51CB10) and the hold ends, so K2 never keeps bashing on its own.
//
//   - no group-0 entry while the door animates 0x2742/0x2743 or +0x13C != 0.
//   - "Use Lightsaber" (id 0x407, OnSaberAction 0x87BAD0, i_doorsaber) when locked (+0x10C) and not plot (+0x104) and
//     the right-hand item is a lightsaber (base item type 39/40/41) or carries the saber-cut property.
//   - otherwise "Bash" (TLK 368, id 0x3F5, OnAttackAction 0x87BD10, i_attack) when not plot, locked, and the SERVER
//     area (CSWCArea::GetServerArea 0x7AAE00 of client +0x20) has +0x2E4 == 0.
//   CSWCPlaceable::BuildActionMenu 0x842D40 group 0: Bash (0x3F5, 0x841D40) when +0x110 == 0 (plot), area +0x2E4 == 0 and
//   +0x118 != 0 (locked [I]).
// A target without a Bash entry is refused with the native condition that removed it (not locked / plot / area forbids
// / saber / already open), logged every time and shown ONCE per target and reason on the INT03/INT04 prompt line. Waive
// scope: armed only after K2 listed an enabled Bash for that door/placeable, only for the swinging player; a creature
// (or anything that is not a door/placeable) never arms it (kja_int04::waive also compares the target id). Game thread
// only (KjaFrame), every native read SEH-guarded, no engine pointer kept across frames.
#pragma once
#include "../../protocol/kja_doorbash_DOORBASH01_v001.h"
#include "../../protocol/kja_equipment_v001.h"
#include "interact_flow_INT04_v001.h" // kja_int04 (lists, Api, waiver) + kja_int04_flow (the hold the bridge leases)
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>

namespace kja_doorbash {
using kja_int03::Kind;
constexpr uint32_t none = kja_int03::none;
#ifdef KJA_ATTACK_GATE_INT04
constexpr bool gate_waivable = true; // attack_gate_INT04_v001.h is in this build: the target-scoped waiver exists
#else
constexpr bool gate_waivable = false;
#endif
// pure policy ----
struct Config {
    bool enabled = true;        // [kja] door_bash_melee
    bool lease = true;          // [kja] door_bash_lease: K2 animates the bash through an INT04 hold/lease
    float reach_m = 3.f;        // [kja] door_bash_reach_dm (30): K2 player-to-object distance cap for a contact
    uint32_t cooldown_ms = 700; // [kja] door_bash_cooldown_ms: same target, after a dispatch or a refusal
    uint32_t window_ms =
        6000; // [kja] door_bash_window_ms: waiver lifetime (the result or the hold end disarms it sooner)
    uint32_t round_ms =
        3500; // [kja] door_bash_round_ms: no HP/state change by then -> clear K2's queue (one bash per swing)
    uint32_t show_ms = 2500; // refusal text on the prompt line
    uint32_t stale_ms = KJA_DOORBASH_STALE_MS;
};
enum class Why : uint8_t {
    ok,
    disabled,
    stale,
    duplicate,
    not_owner,
    scene,
    holstered,
    player,
    weapon,
    busy,
    cooldown,
    not_object,
    creature,
    other_area,
    out_of_reach,
    waiver_off,
    focus,
    lists,
    entry_disabled,
    saber,
    open,
    not_locked,
    plot,
    area_no_bash,
    no_bash,
    native,
    combat,
    lease_off,
    melee_script
}; // C009DFIX D1 melee_script (BASHLIVE01)
inline const char* why_name(Why w) {
    static const char* n[] = {"ok",         "disabled",   "stale",     "duplicate",      "not_owner",
                              "scene",      "holstered",  "player",    "weapon",         "busy",
                              "cooldown",   "not_object", "creature",  "other_area",     "out_of_reach",
                              "waiver_off", "focus",      "lists",     "entry_disabled", "saber",
                              "open",       "not_locked", "plot",      "area_no_bash",   "no_bash",
                              "native",     "combat",     "lease_off", "melee_script"};
    return unsigned(w) < sizeof(n) / sizeof(n[0]) ? n[unsigned(w)] : "?";
}
inline bool shown_reason(Why w) {
    return w == Why::entry_disabled || w == Why::saber || w == Why::open || w == Why::not_locked || w == Why::plot ||
           w == Why::area_no_bash || w == Why::no_bash || w == Why::weapon || w == Why::melee_script;
}
inline void prompt_text(Why w, uint8_t reason, char* out, size_t cap) {
    if (!out || !cap) return;
    out[0] = 0;
    switch (w) {
        case Why::entry_disabled: _snprintf_s(out, cap, _TRUNCATE, "Bash - %s", kja_int04::reason_text(reason)); break;
        case Why::saber: _snprintf_s(out, cap, _TRUNCATE, "Lightsaber: holster and choose Use Lightsaber"); break;
        case Why::open: _snprintf_s(out, cap, _TRUNCATE, "Already open"); break;
        case Why::not_locked: _snprintf_s(out, cap, _TRUNCATE, "Not locked - holster and click to open"); break;
        case Why::plot:
        case Why::area_no_bash:
        case Why::no_bash: _snprintf_s(out, cap, _TRUNCATE, "Cannot be bashed"); break;
        case Why::weapon: _snprintf_s(out, cap, _TRUNCATE, "Bash needs a melee weapon"); break;
        case Why::melee_script: _snprintf_s(out, cap, _TRUNCATE, "Bash: holster and use the wheel"); break;
        default: break;
    }
}
struct Contact {
    uint32_t seq = 0, swing = 0, object_id = none, kind = 0, weapon_class = 0, item_id = 0, player_id = none, hand = 0;
    uint64_t age_ms = 0;
};
struct Context {
    bool owner = false;        // JKA Action mode owns the player (control.requested && active, owner JA)
    bool scene = false;        // GUI, pause, scripted reason
    bool drawn = false;        // INPUT02 drawn
    bool busy = false;         // an INT04 hold (wheel or DOORBASH) or a DOORBASH result still pending
    uint32_t player_id = none; // K2 loadout player (server id)
    uint32_t right_class =
        0; // K2's own right-hand class: K2 Bash damages with the right-hand weapon (GetItemInSlot 0x10)
    bool in_combat = false;
    uint32_t selected = none; // A bash on it is allowed in combat
    uint64_t now_ms = 0;
};
// Rate limit: one contact per JA swing (the JA side sends one; a repeat of the same swing token is dropped here as
// well), and a per-target cooldown after every dispatch or refusal.
struct Limiter {
    uint32_t producer = 0, last_swing = 0;
    bool any = false;
    uint32_t last_target = none;
    uint64_t last_ms = 0;
    void reset(uint32_t p) {
        *this = Limiter{};
        producer = p;
    }
    void note(const Contact& c, uint64_t now) {
        any = true;
        last_swing = c.swing;
        last_target = c.object_id;
        last_ms = now;
    }
};
inline uint32_t last_shot_target = none;
inline uint64_t last_shot_start = 0;
inline Why gate(const Contact& c, const Context& x, const Config& cfg, const Limiter& L, bool shot = false) {
    if (!shot && !cfg.enabled) return Why::disabled;
    if (c.age_ms > cfg.stale_ms) return Why::stale;
    if (!shot && L.any && c.swing == L.last_swing) return Why::duplicate;
    if (!cfg.lease) return Why::lease_off;
    if (!x.owner) return Why::not_owner;
    if (x.scene) return Why::scene;
    if (!x.drawn) return Why::holstered;
    if (c.player_id != x.player_id || x.player_id == none) return Why::player;
    if (!shot && (!kja_doorbash_wire::melee_class(c.weapon_class) || !kja_doorbash_wire::melee_class(x.right_class)))
        return Why::weapon;
    if (x.in_combat && c.object_id != x.selected) return Why::combat;
    if (x.busy) return Why::busy;
    if (L.any && c.object_id == L.last_target && x.now_ms - L.last_ms < cfg.cooldown_ms) return Why::cooldown;
    if (c.object_id == last_shot_target && x.now_ms - last_shot_start < cfg.cooldown_ms) return Why::cooldown;
    return Why::ok;
}
// What the native reader found for the target (filled in this order; decide stops at the first refusal).
struct Facts {
    bool resolved = false;
    Kind kind = Kind::none;
    bool same_area = false;
    float dist = INFINITY;
    bool focus = false, lists = false;
    bool has_bash = false, bash_enabled = false;
    uint8_t bash_reason = 0;
    bool has_cut = false;
    bool open = false, locked = false, plot = false, area_flag = false;
};
// They are refused before the focus edge and the list rebuild touch K2's selection.
inline Why precheck(const Facts& f) {
    if (f.open) return Why::open;
    if (!f.locked) return Why::not_locked;
    if (f.plot) return Why::plot;
    if (f.area_flag) return Why::area_no_bash;
    return Why::ok;
}
inline Why decide(const Facts& f, const Config& cfg, bool waivers_wired, bool shot = false) {
    if (!f.resolved) return Why::not_object;
    if (f.kind == Kind::creature) return Why::creature; // never a creature (JA combat stays CB01's)
    if (f.kind != Kind::door && f.kind != Kind::placeable) return Why::not_object;
    if (!f.same_area) return Why::other_area;
    if (!shot && !(f.dist <= cfg.reach_m)) return Why::out_of_reach;
    if (!waivers_wired) return Why::waiver_off;
    if (const Why p = precheck(f); p != Why::ok) return p;
    if (!f.focus) return Why::focus;
    if (!f.lists) return Why::lists;
    if (f.has_bash) return f.bash_enabled ? Why::ok : Why::entry_disabled;
    if (f.has_cut) return Why::saber;
    return Why::no_bash;
}
// "Shown once": a (target, reason) pair is put on the prompt line the first time only (16 remembered pairs).
struct ShownOnce {
    uint32_t target[16]{};
    uint8_t why[16]{};
    unsigned next = 0;
    ShownOnce() {
        for (auto& t : target) t = none;
    }
    bool first(uint32_t t, Why w) {
        for (unsigned i = 0; i < 16; ++i)
            if (target[i] == t && why[i] == uint8_t(w)) return false;
        const unsigned i = next++ % 16;
        target[i] = t;
        why[i] = uint8_t(w);
        return true;
    }
};
// The result of one dispatched bash, sampled every frame from the server object.
enum class Outcome : uint8_t { pending, destroyed, opened, damaged, drained, no_effect };
inline const char* outcome_name(Outcome o) {
    static const char* n[] = {"pending", "destroyed", "opened", "damaged", "drained", "no_effect"};
    return n[unsigned(o)];
}
struct Sample {
    int hp = -1;
    int state = -1;
    bool hold = false;
};
inline Outcome judge(const Sample& first, const Sample& now, uint64_t elapsed_ms, bool used_hold, const Config& cfg) {
    if (now.state == 3 || (now.hp == 0 && first.hp > 0)) return Outcome::destroyed;
    if (now.state > 0 && now.state != first.state) return Outcome::opened;
    if (now.hp >= 0 && first.hp >= 0 && now.hp < first.hp) return Outcome::damaged;
    if (used_hold && !now.hold) return Outcome::drained;
    if (elapsed_ms >= cfg.round_ms) return Outcome::no_effect;
    return Outcome::pending;
}
// After a result: clear K2's queue unless the target is gone (one bash per swing; K2 never keeps bashing on its own).
inline bool interrupt_after(Outcome o) {
    return o == Outcome::damaged || o == Outcome::no_effect;
}

// native adapter ----
using kja_int03::field;
using kja_int03::vcast;
struct Api {
    using ServerArea = uintptr_t(__thiscall*)(uintptr_t);
    using Hp = int16_t(__thiscall*)(uintptr_t, int);
    ServerArea server_area = reinterpret_cast<ServerArea>(0x7aae00); // CSWCArea::GetServerArea
    unsigned slot_hp = 0x9c;          // CSWSObject::GetCurrentHitPoints, vtable slot 39 (known_functions 0x5413C0)
    unsigned slot_server_door = 0x18; // raw server game object -> CSWSDoor (module_snapshot_MOD01b_v002.h)
    unsigned server_open = 0x31c; // CSWSDoor open state: 0 closed, 1/2 open, 3 destroyed (snapshot, GetIsOpen 0x680140)
    unsigned door_locked = 0x10c, door_plot = 0x104, door_busy = 0x13c; // CSWCDoor (BuildActionMenu 0x87BEC0)
    unsigned plc_plot = 0x110, plc_locked = 0x118;                      // CSWCPlaceable (BuildActionMenu 0x842D40)
    unsigned client_area = 0x20, area_no_bash = 0x2e4;
};
inline Api api;
inline Config cfg;
inline void (*report)(const char*, ...) = nullptr;
#define DOORBASH_LOG(...)                                                                                              \
    do {                                                                                                               \
        if (::kja_doorbash::report) ::kja_doorbash::report(__VA_ARGS__);                                               \
    } while (0)
// Prompt glue (bridge): the INT03b text drawer and the GUI size; null = no on-screen text (the log line still says it).
struct Hud {
    void (*text)(const char* s, float x, float y, const float* rgb, float alpha, int gw, int gh) = nullptr;
    bool (*gui_size)(int& w, int& h) = nullptr;
    void (*previous)(uintptr_t, float) = nullptr;
};
inline Hud hud;
struct Stats {
    unsigned contacts = 0, dispatched = 0, refused = 0, ignored = 0, results = 0, interrupts = 0, faults = 0, shown = 0,
             restores = 0, reopens = 0;
};
inline Stats stats;
inline kja_doorbash_wire::Channel channel;
inline Limiter limiter;
inline ShownOnce once;
inline uint32_t cursor = 0, producer = 0;
struct Banner {
    char text[96]{};
    uint64_t until = 0;
};
inline Banner banner;
struct Pending {
    bool active = false, hold = false, interrupted = false;
    uint32_t target = none;
    Kind kind = Kind::none;
    uint64_t since = 0;
    Sample first, last;
    uint32_t weapon = 0;
    bool shot = false;
};
inline Pending pending;

inline bool read_sample(const kja_int03::Native& n, uint32_t id, Kind kind, Sample& s) {
    s = Sample{};
    s.hold = kja_int04_flow::state.hold.held && kja_int04_flow::state.hold.target == id;
    __try {
        const auto raw = kja_int03::api.server_object(n.srv, id);
        if (!raw) {
            s.hp = 0;
            s.state = 3;
            return true;
        } // the server object is gone: K2 destroyed/removed it
        const auto so = vcast(raw, kja_int03::slot_server_object);
        if (so) s.hp = int(reinterpret_cast<Api::Hp>(field<uintptr_t>(field<uintptr_t>(so, 0), api.slot_hp))(so, 0));
        if (kind == Kind::door) {
            const auto sd = vcast(raw, api.slot_server_door);
            if (sd) s.state = int(field<uint8_t>(sd, api.server_open));
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Fills Facts up to the first refusal decide would make, touching the focus/menu only for an in-reach door/placeable.
struct FocusSave {
    bool taken = false;
    uint32_t raw = 0, focused = none;
};
inline bool read_facts_inner(const kja_int03::Native& n, uint32_t id, Facts& f, kja_int04::Choice& bash,
                             bool waivers_wired, FocusSave& save, Kind struck = Kind::none) {
    f = Facts{};
    bash = kja_int04::Choice{};
    const auto obj = kja_int03::client_object(n, id);
    if (!obj) return true;
    f.resolved = true;
    f.kind = kja_int03::kind_of(obj);
    if (f.kind != Kind::door && f.kind != Kind::placeable) return true;
    const auto so = vcast(kja_int03::api.server_object(n.srv, id), kja_int03::slot_server_object);
    f.same_area = so && field<uint32_t>(so, 0x90) == n.area;
    float p[3], pc[3];
    if (kja_int03::position(obj, p) && kja_int03::position(n.pc, pc)) {
        const float dx = p[0] - pc[0], dy = p[1] - pc[1], dz = p[2] - pc[2];
        f.dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    // The native conditions BuildActionMenu tests (only used to NAME a missing Bash).
    if (f.kind == Kind::door) {
        const auto d = vcast(obj, kja_int03::slot_as_door);
        if (d) {
            f.locked = field<uint32_t>(d, api.door_locked) != 0;
            f.plot = field<uint32_t>(d, api.door_plot) != 0;
            f.open = field<uint32_t>(d, api.door_busy) != 0;
        }
        const auto sd = vcast(kja_int03::api.server_object(n.srv, id), api.slot_server_door);
        if (sd && field<uint8_t>(sd, api.server_open) != 0) f.open = true;
    } else {
        const auto pl = vcast(obj, kja_int03::slot_as_placeable);
        if (pl) {
            f.plot = field<uint32_t>(pl, api.plc_plot) != 0;
            f.locked = field<uint32_t>(pl, api.plc_locked) != 0;
        }
    }
    if (const auto ca = field<uintptr_t>(obj, api.client_area)) {
        const auto sa = api.server_area(ca);
        if (sa) f.area_flag = field<uint32_t>(sa, api.area_no_bash) != 0;
    }
    const bool shot = struck != Kind::none;
    if (shot && (f.kind != struck || !so || field<int>(so, 0xfc) != 0)) {
        f.resolved = false;
        return true;
    }
    if (!f.same_area || (!shot && !(f.dist <= cfg.reach_m)) || !waivers_wired || precheck(f) != Why::ok) return true;
    // The INT04 path: the focus edge, then K2's own lists for exactly this target (K2's previous focus kept for a
    // refusal).
    save.taken = true;
    save.raw = field<uint32_t>(n.ci, 0x2b4);
    save.focused = kja_int03::focused_id;
    kja_int03::focus_edge(n, obj, id);
    f.focus = field<uint32_t>(n.ci, 0x2b4) == kja_int03::client_id(id);
    if (!f.focus) return true;
    kja_int04::Lists L;
    f.lists = kja_int04::read_lists(n.ci, n.player, id, L, true);
    if (!f.lists) return true;
    for (int i = 0; i < L.gn[0]; ++i) {
        const auto& c = L.g[0][i];
        if (c.cls == kja_int04::Cls::bash && !f.has_bash) {
            f.has_bash = true;
            f.bash_enabled = c.enabled;
            f.bash_reason = c.reason;
            bash = c;
        }
        if (c.cls == kja_int04::Cls::cut) f.has_cut = true;
    }
    return true;
}
inline bool read_facts(const kja_int03::Native& n, uint32_t id, Facts& f, kja_int04::Choice& bash, bool waivers_wired,
                       FocusSave& save, Kind struck = Kind::none) {
    __try {
        return read_facts_inner(n, id, f, bash, waivers_wired, save, struck);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        f = Facts{};
        return false;
    }
}
// Nothing focused before (or the object is gone): the raw field alone.
inline void restore_focus_inner(const kja_int03::Native& n, const FocusSave& s) {
    if (!s.taken) return;
    kja_int03::focused_id = s.focused;
    if (field<uint32_t>(n.ci, 0x2b4) == s.raw) return;
    field<uint32_t>(n.ci, 0x2b4) = s.raw;
    ++stats.restores;
    const uint32_t prev = s.raw & 0x7fffffffu;
    const auto obj =
        (s.raw & 0x80000000u) && s.raw != kja_int03::none ? kja_int03::client_object(n, prev) : uintptr_t(0);
    if (!obj) return;
    kja_int03::api.focus(n.ci, obj, 1, 0, 0);
    kja_int04::Lists L;
    kja_int04::read_lists(n.ci, n.player, prev, L, true);
}
inline void restore_focus(const kja_int03::Native& n, const FocusSave& s) {
    __try {
        restore_focus_inner(n, s);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++stats.faults;
    }
}
// Group 0 through K2's own ExecuteTargetAction (INT04 dispatch_inner for Src::g0, verbatim rules): the selected id for
// the current menu mode, refused while the alternate modifier would turn the execute into a select-next.
inline bool execute_inner(const kja_int03::Native& n, const kja_int04::Choice& bash) {
    const auto main = kja_int04::main_interface(n.ci);
    if (!main) return false;
    const auto t = main + kja_int04::tam;
    const int mode = kja_int04::at<int8_t>(t, kja_int04::tam_mode);
    if (mode < 0 || mode > 3) return false;
    if (kja_int04::at<uint32_t>(kja_int04::api.alt_modifier, 0)) return false;
    kja_int04::at<uint32_t>(t, kja_int04::tam_selected + mode * 0xc) = bash.id;
    kja_int04::api.execute(main, 0, 1);
    return true;
}
inline bool execute(const kja_int03::Native& n, const kja_int04::Choice& bash) {
    __try {
        return execute_inner(n, bash);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void show(uint32_t target, Why w, uint8_t reason, uint64_t now) {
    if (!shown_reason(w) || !once.first(target, w)) return;
    prompt_text(w, reason, banner.text, sizeof banner.text);
    banner.until = now + cfg.show_ms;
    ++stats.shown;
}
inline void refuse(const Contact& c, Why w, uint8_t reason, const Facts* f, uint64_t now) {
    ++stats.refused;
    DOORBASH_LOG("DOORBASH01 contact obj=%08x weapon=%u action=refused reason=%s%s%s kind=%s dist=%.2f seq=%u swing=%u",
                 c.object_id, c.weapon_class, why_name(w), w == Why::entry_disabled ? ":" : "",
                 w == Why::entry_disabled ? kja_int04::reason_text(reason) : "",
                 f ? kja_int03::kind_name(f->kind) : "-", f && std::isfinite(f->dist) ? double(f->dist) : -1.0, c.seq,
                 c.swing);
    show(c.object_id, w, reason, now);
}
// One contact that passed gate: resolve, decide, dispatch.
inline void handle(const Contact& c, uint64_t now, Kind struck = Kind::none, uint32_t area = none) {
    const bool shot = struck != Kind::none;
    auto denied = [&](Why why, uint8_t reason, const Facts* facts) {
        if (!shot) refuse(c, why, reason, facts, now);
    };
    kja_int03::Native n;
    if (!kja_int03::native_safe(n)) {
        denied(Why::native, 0, nullptr);
        return;
    }
    if (shot && (n.pid != c.player_id || n.area != area)) return;
    Facts f;
    kja_int04::Choice bash;
    FocusSave save;
    const bool wired = gate_waivable && kja_int04::cfg.bash; // INT04 sets cfg.bash only after wiring both waivers
    if (!read_facts(n, c.object_id, f, bash, wired, save, struck)) {
        ++stats.faults;
        restore_focus(n, save);
        denied(Why::native, 0, nullptr);
        return;
    }
    Why w = decide(f, cfg, wired, shot);
    // door_bash_lease on).
    if (w == Why::ok && !cfg.lease) w = Why::lease_off;
    if (w == Why::ok && kja_int04_flow::state.hold.held) w = Why::busy;
    if (w != Why::ok) {
        restore_focus(n, save);
        denied(w, f.bash_reason, &f);
        return;
    }
    Sample before;
    read_sample(n, c.object_id, f.kind, before);
    // Waive scope: this player, this door/placeable, until the result or the window ends.
    kja_int04::arm(n.pid, c.object_id, now, cfg.window_ms);
    if (!execute(n, bash)) {
        kja_int04::disarm("doorbash_execute");
        ++stats.faults;
        restore_focus(n, save);
        denied(Why::native, 0, &f);
        return;
    }
    ++stats.dispatched;
    pending = Pending{};
    pending.active = true;
    pending.target = c.object_id;
    pending.kind = f.kind;
    pending.since = now;
    pending.weapon = c.weapon_class;
    pending.first = pending.last = before;
    pending.shot = shot;
    kja_int04_flow::state.hold.begin(uint8_t(kja_int03::Origin::click), n.pid, n.area, c.object_id, 0, now);
    kja_int04_flow::state.cls = kja_int04::Cls::bash;
    pending.hold = true;
    kja_int03::state.last_target = c.object_id;
    {
        float p[3];
        const auto obj = kja_int03::client_object(n, c.object_id);
        if (obj && kja_int03::position(obj, p)) {
            for (int k = 0; k < 3; ++k) kja_int04_flow::state.target_pos[k] = p[k];
            kja_int04_flow::state.have_target = true;
        }
    }
    if (shot) {
        DOORBASH_LOG("SHOOTBASH53 bash started target=%08x kind=%s", c.object_id,
                     f.kind == Kind::door ? "door" : "container");
        return;
    }
    DOORBASH_LOG(
        "DOORBASH01 contact obj=%08x weapon=%u action=bash kind=%s dist=%.2f entry=%s:%x lease=%d hp=%d state=%d seq=%u swing=%u",
        c.object_id, c.weapon_class, kja_int03::kind_name(f.kind), double(f.dist), bash.label, bash.id,
        int(pending.hold), pending.first.hp, pending.first.state, c.seq, c.swing);
}
inline void track(uint64_t now) {
    if (!pending.active) return;
    kja_int03::Native n;
    Sample s;
    const bool ok = kja_int03::native_safe(n) && read_sample(n, pending.target, pending.kind, s);
    if (ok)
        pending.last = s;
    else
        s = pending.last;
    const Outcome o = judge(pending.first, s, now - pending.since, pending.hold, cfg);
    if (o == Outcome::pending) return;
    ++stats.results;
    bool interrupted = false;
    if (interrupt_after(o) && ok && n.pid != none) {
        if (pending.hold && kja_int04_flow::state.hold.held && kja_int04_flow::state.hold.target == pending.target)
            kja_int04_flow::end_hold();
        __try {
            kja_int03::api.interrupt(n.srv, n.pid);
            interrupted = true;
            ++stats.interrupts;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ++stats.faults;
        }
    }
    if (kja_int04::bash.target == pending.target) kja_int04::disarm("doorbash_result");
    DOORBASH_LOG("DOORBASH01 result obj=%08x hp %d->%d state=%d->%d outcome=%s ms=%llu weapon=%u lease=%d interrupt=%d",
                 pending.target, pending.first.hp, s.hp, pending.first.state, s.state, outcome_name(o),
                 static_cast<unsigned long long>(now - pending.since), pending.weapon, int(pending.hold),
                 int(interrupted));
    pending = Pending{};
}
struct Frame {
    Context x;
    uint64_t qpc_now = 0, qpc_freq = 1;
};
// Per bridge frame, BEFORE kja_int04_flow::frame: a dispatched bash begins its hold in the same frame (lease at once).
inline void frame(const Frame& fr) {
    const uint64_t now = fr.x.now_ms;
    track(now);
    if (!cfg.enabled) return;
    // Re-validate the header (JA stores version/size before the magic); still magic 0: close and retry at the channel's
    // 4 Hz.
    if (channel.data && channel.bad && !channel.writer) {
        const auto* m = channel.data;
        if (m->magic == KJA_DOORBASH_MAGIC && m->version == KJA_DOORBASH_VERSION &&
            m->total_size == sizeof(kja_doorbash_shared)) {
            channel.bad = false;
            ++stats.reopens;
        } else if (m->magic == 0) {
            channel.close();
            channel.bad = false;
            ++stats.reopens;
        }
    }
    if (!channel.open(false, now)) return;
    kja_doorbash_ja b;
    if (!channel.read(b)) return;
    // A new JA session (JA restarts its ring at sequence 1): read it from the start; the stale gate drops old records.
    if (b.producer != producer) {
        producer = b.producer;
        cursor = 0;
        limiter.reset(producer);
        DOORBASH_LOG("DOORBASH01 producer=%08x head=%u (JA session)", producer, b.head);
    }
    if (b.head == cursor) return;
    if (b.head - cursor > KJA_DOORBASH_RING) {
        stats.ignored += b.head - cursor - KJA_DOORBASH_RING;
        cursor = b.head - KJA_DOORBASH_RING;
    }
    while (cursor != b.head) {
        const kja_doorbash_contact& r = b.contacts[cursor % KJA_DOORBASH_RING];
        ++cursor;
        if (r.sequence != cursor) {
            ++stats.ignored;
            continue;
        }
        ++stats.contacts;
        Contact c;
        c.seq = r.sequence;
        c.swing = r.swing;
        c.object_id = r.object_id;
        c.kind = r.kind;
        c.weapon_class = r.weapon_class;
        c.item_id = r.item_id;
        c.player_id = r.player_id;
        c.hand = r.hand;
        c.age_ms = fr.qpc_now >= r.qpc ? (fr.qpc_now - r.qpc) * 1000 / (fr.qpc_freq ? fr.qpc_freq : 1) : 0;
        Context x = fr.x;
        x.busy = x.busy || pending.active;
        const Why g = gate(c, x, cfg, limiter);
        if (g == Why::duplicate || g == Why::stale) {
            ++stats.ignored;
            continue;
        }
        limiter.note(c, now);
        if (g != Why::ok) {
            refuse(c, g, 0, nullptr, now);
            continue;
        }
        handle(c, now);
    }
}
// prompt line (chained in front of the HUD02 overlay; draws only while a refusal text is fresh) ----
inline void draw() {
    if (!banner.text[0] || !hud.text) return;
    if (GetTickCount64() >= banner.until) {
        banner.text[0] = 0;
        return;
    }
    int gw = 0, gh = 0;
    if (!hud.gui_size || !hud.gui_size(gw, gh)) return;
    const float s = std::fmin(std::fmax(gh / 1080.f, .75f), 1.5f);
    static const float rgb[3] = {.25f, .90f, 1.f}; // INT03b object colour
    hud.text(banner.text, gw * .5f, gh * .5f + 52 * s, rgb, .9f, gw, gh);
}
inline void overlay(uintptr_t mi, float dt) {
    __try {
        draw();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++stats.faults;
        hud.text = nullptr;
    }
    if (hud.previous) hud.previous(mi, dt);
}
inline void status() {
    DOORBASH_LOG(
        "DOORBASH01 v002 status enabled=%d lease=%d contacts=%u dispatched=%u refused=%u ignored=%u results=%u interrupts=%u "
        "shown=%u restores=%u reopens=%u faults=%u pending=%d mapping=%d bad=%d",
        int(cfg.enabled), int(cfg.lease), stats.contacts, stats.dispatched, stats.refused, stats.ignored, stats.results,
        stats.interrupts, stats.shown, stats.restores, stats.reopens, stats.faults, int(pending.active),
        int(channel.data != nullptr), int(channel.bad));
}
}
