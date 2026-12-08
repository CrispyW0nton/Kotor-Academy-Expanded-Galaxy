//  - R1 combat: refused while K2 reports the player in combat (host.in_combat) unless the door is the selected target.
//  - R2 focus: the native menu conditions (open/animating/not locked/plot) refuse BEFORE any focus edge; after the edge
//    every refusal gives K2 back its previous focus and target lists.
//  - R3 memo: a door K2 itself refused at action time (0x43 drained without unlocking: hostile faction -> event 0x1A,
//    uncuttable -> feedback 14) or that did nothing within result_ms is not re-dispatched by later SWINGS in the same
//    area (reason=refused_before, "Cannot be cut - holster to retry"); the holstered wheel stays the deliberate retry.
//    A hold INT04 ended itself (stall/timeout/actor change/kja off) is outcome=ended and is NOT remembered.
//  - R4 mapping: the reader re-validates a view mapped before JA stored the magic, never latches it bad.
//  - R5 status: "kja status" prints this card's line (bridge hunk). R6: the dispatch records
//    kja_int03::state.last_target.
//  - R7 lease: [kja] saber_unlock_lease=0 is refused (reason=lease_off) instead of dispatching with no hold.
//  RE notes added: 0x5DEC20 re-checks IsWithinInteractionRange after the animation (out of range: ends silently, no unlock).
//  the faction abort also requires the door's area object to differ from the player's (+0x1198)+0x78; 0x43 has no combat test.
// K2's native "Use Lightsaber" in JKA mode, WITH its native animation. "It comes with an animation though".
//
//  - Menu: CSWCDoor::BuildActionMenu 0x87BEC0 (decompiled_0009.c:4043) group 0. Nothing while the door animates
//    0x2742/0x2743 or client +0x13C != 0. Then, when client +0x10C (locked) != 0 and +0x104 (plot) == 0: the PLAYER SERVER
//    creature's RIGHT-hand item (CSWInventory::GetItemInSlot(+0x1150, 0x10)) is a lightsaber (base item +0xAC = 39/40/41)
//    or carries the DoorSabering property (item +0x2E0) -> entry label TLK 0xBC50 (48208, "Use Lightsaber"), id 0x407.
//    callback CSWCDoor::OnSaberAction 0x87BAD0, icon i_doorsaber, target = door client id; that SUPPRESSES Bash (local_24).
//    which is DOORBASH01's 'saber' refusal. No server-area +0x2E4 test (Bash has one), no drawn/holstered test (K2 has no
//    drawn state: an EQUIPPED saber is enough). Placeables (CSWCPlaceable::BuildActionMenu 0x842D40) never list it: a
//    locked container gets Bash only, so a saber swing on a container is refused here as 'container'.
//  - Callback 0x87BAD0: CSWCObject::ClearAllActions(leader), then CSWCMessage::SendDoorSaberRequest 0x879E00 = message
//    6/0x25 with the door id. Server 0x65BE70 (decompiled_0005.c:11150): ClearActionsForCommand(player); the object
//    must be a server door (vtable +0x18) with +0x304 (locked) != 0 -> CSWSObject::AddCutDoorWithSaberAction 0x547B40
//    (commandable only) = action 0x43. NOT QueueAttackActions: no INT04 attack waiver is involved (none is armed here).
//  - Action 0x43 CSWSObject::AIActionCutDoorWithSaber 0x5DEC20 (decompiled_0004.c:20107): abort if dead/busy; ignite
//    the right/left saber (CSWCItem::SetWeaponPowered), SetCombatState(1,2,0); out of interaction range -> walk
//    (move-to-point)
//    + face (0x13); stage +0x10AC (face); stage +0x10B0: requeue 0x43 behind PlayAnimation (action 6) of animation
//      0x28BD
//    (10429) speed 1.0 for 2.0 s plus a 2000 ms GUI timing bar; AIActionPlayAnimation 0x5D9DA0 plays gui_doorsaber for it.
//    CSWCAnimBase 0x863650 resolves 0x28BD to animations.2da row 0x185/0x186/0x187 by saber style 2/3/4 (single/double/
//    dual). Then: a door with an owner faction (+0xD0) that dislikes the player (reputation < 90) gets script event 0x1A and
//    the action aborts; a door whose lock state is not cuttable gets feedback 14 and aborts; else server +0x304 = 0
//    (unlocked), CSWSDoor::OpenFromActivator (open), event 0x0C to the door (unlock event) and a 20 % voice line 0x19.
//    a door that did not open gets voice line 0x18.
//  Lease coverage [C+I]: the queue head moves 0x43 -> walk -> 0x13 -> 0x43 -> 0x13 -> 0x43 -> 6 (2.0 s) -> 0x43 -> empty.
//  the longest head-unchanged-and-feet-still stretch is the 2.0 s animation < INT04 stall_ms 3000, total < timeout 10 s.
//
// What this header adds (INT04 already classifies 0x87BAD0 as Cls::cut, allows it and preselects it in the holstered
// ring): (a) the SWING path: a lit-saber swing contact (protocol/kja_saberunlock_SABERUNLOCK01_v001.h) on a door K2
// lists Use Lightsaber for runs exactly that entry through the INT04 path (focus edge -> read_lists ->
// ExecuteTargetAction g0 with 0x407), one per swing, and begins the INT04 hold (the bridge leases the body: K2 plays
// the walk/insert/melt animation, JA follows). Refusals name K2's own condition; creatures, placeables, unlocked and
// plot doors never run. (b) FP: while a Cut hold runs in first person, the K2 camera shows the animation (FpCam latch;
// the bridge sets KJA_SCRIPT_APPROACH for that hold, the c008 approach hand-off: FP body hide off, K2 3P camera, DL13
// resume after). [kja] saber_unlock_fp_camera=0 keeps INT04's FP lease (the animation then plays on the hidden body).
// Game thread only; native reads SEH-guarded; no engine pointer kept across frames.
#pragma once
#include "../../protocol/kja_saberunlock_SABERUNLOCK01_v001.h"
#include "doorbash_DOORBASH01_v002.h" // (the bridge's DOORBASH01 header) kja_doorbash::execute (g0 ExecuteTargetAction), Limiter, ShownOnce, Hud; INT04 flow
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>

namespace kja_saberunlock {
using kja_int03::Kind;
using kja_int04::Cls;
constexpr uint32_t none = kja_int03::none;
constexpr uintptr_t cb_saber = 0x87bad0; // CSWCDoor::OnSaberAction
constexpr uint32_t id_saber = 0x407;     // menu entry id
constexpr uint32_t tlk_label = 0xbc50;   // 48208 "Use Lightsaber"
constexpr uint32_t anim_saber = 0x28bd;  // server PlayAnimation id (2.0 s)
constexpr uint32_t action_cut = 0x43;    // server action AIActionCutDoorWithSaber
// allowlist extension (INT04) ----
inline bool is_saber_entry(const kja_int04::Choice& c) {
    return c.cb == cb_saber && c.id == id_saber;
}
// INT04's own allowlist already takes it (Cls::cut): true for doors whatever cfg.bash says (no waiver needed).
inline bool ring_allows(Kind kind) {
    return kja_int04::classify(cb_saber) == Cls::cut && kja_int04::allowed(Cls::cut, kind, false, kja_int04::cfg);
}
inline const kja_int04::Choice* find_entry(const kja_int04::Lists& L) {
    for (int i = 0; i < L.gn[0]; ++i)
        if (is_saber_entry(L.g[0][i])) return &L.g[0][i];
    return nullptr;
}
// pure policy ----
struct Config {
    bool enabled = true;        // [kja] saber_unlock_swing
    bool lease = true;          // [kja] saber_unlock_lease: K2 animates through an INT04 hold/lease
    bool fp_k2_camera = true;   // [kja] saber_unlock_fp_camera: FP shows the animation through the K2 camera
    float reach_m = 3.f;        // [kja] saber_unlock_reach_dm (30)
    uint32_t cooldown_ms = 700; // [kja] saber_unlock_cooldown_ms
    uint32_t result_ms = 9000;  // [kja] saber_unlock_result_ms: no unlock/open/drain by then -> clear K2's queue
    uint32_t show_ms = 2500;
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
    unlit,
    busy,
    cooldown,
    not_object,
    creature,
    container,
    other_area,
    out_of_reach,
    focus,
    lists,
    entry_disabled,
    open,
    animating,
    not_locked,
    plot,
    no_saber,
    no_entry,
    native,
    combat,
    lease_off,
    refused_before
};
inline const char* why_name(Why w) {
    static const char* n[] = {"ok",         "disabled",     "stale",      "duplicate", "not_owner",
                              "scene",      "holstered",    "player",     "weapon",    "unlit",
                              "busy",       "cooldown",     "not_object", "creature",  "container",
                              "other_area", "out_of_reach", "focus",      "lists",     "entry_disabled",
                              "open",       "animating",    "not_locked", "plot",      "no_saber",
                              "no_entry",   "native",       "combat",     "lease_off", "refused_before"};
    return unsigned(w) < sizeof(n) / sizeof(n[0]) ? n[unsigned(w)] : "?";
}
inline bool shown_reason(Why w) {
    return w == Why::entry_disabled || w == Why::container || w == Why::open || w == Why::not_locked ||
           w == Why::plot || w == Why::no_saber || w == Why::no_entry || w == Why::refused_before;
}
inline void prompt_text(Why w, uint8_t reason, char* out, size_t cap) {
    if (!out || !cap) return;
    out[0] = 0;
    switch (w) {
        case Why::entry_disabled:
            _snprintf_s(out, cap, _TRUNCATE, "Use Lightsaber - %s", kja_int04::reason_text(reason));
            break;
        case Why::container: _snprintf_s(out, cap, _TRUNCATE, "Use Lightsaber works on doors only"); break;
        case Why::open: _snprintf_s(out, cap, _TRUNCATE, "Already open"); break;
        case Why::not_locked: _snprintf_s(out, cap, _TRUNCATE, "Not locked - holster and click to open"); break;
        case Why::plot:
        case Why::no_entry: _snprintf_s(out, cap, _TRUNCATE, "Cannot be cut"); break;
        case Why::no_saber: _snprintf_s(out, cap, _TRUNCATE, "Use Lightsaber needs the saber in the main hand"); break;
        case Why::refused_before: _snprintf_s(out, cap, _TRUNCATE, "Cannot be cut - holster to retry"); break;
        default: break;
    }
}
using Contact = kja_doorbash::Contact; // + lit below
struct SaberContact : Contact {
    bool lit = true;
};
struct Context {
    bool owner = false, scene = false, drawn = false, busy = false;
    uint32_t player_id = none;
    uint32_t right_class =
        0; // K2's own right-hand class (polled equipment): K2 lists the entry for a right-hand saber only
    bool in_combat = false;
    uint32_t selected = none; // A cut on it is allowed in combat
    uint64_t now_ms = 0;
};
inline Why gate(const SaberContact& c, const Context& x, const Config& cfg, const kja_doorbash::Limiter& L) {
    if (!cfg.enabled) return Why::disabled;
    if (c.age_ms > cfg.stale_ms) return Why::stale;
    if (L.any && c.swing == L.last_swing) return Why::duplicate;
    if (!cfg.lease) return Why::lease_off;
    if (!x.owner) return Why::not_owner;
    if (x.scene) return Why::scene;
    if (!x.drawn) return Why::holstered; // holstered = the INT04 wheel entry "Click: Use Lightsaber"
    if (c.player_id != x.player_id || x.player_id == none) return Why::player;
    if (!kja_saberunlock_wire::saber_class(c.weapon_class)) return Why::weapon;
    if (!c.lit) return Why::unlit;
    if (x.in_combat && c.object_id != x.selected) return Why::combat; // No accidental cut mid-fight
    if (x.busy) return Why::busy;
    if (L.any && c.object_id == L.last_target && x.now_ms - L.last_ms < cfg.cooldown_ms) return Why::cooldown;
    return Why::ok;
}
struct Facts {
    bool resolved = false;
    Kind kind = Kind::none;
    bool same_area = false;
    float dist = INFINITY;
    bool focus = false, lists = false;
    bool has_cut = false, cut_enabled = false;
    uint8_t cut_reason = 0;
    bool has_bash = false;
    bool open = false, animating = false, locked = false, plot = false;
    bool right_saber = false;
};
inline Why precheck(const Facts& f) {
    if (f.open) return Why::open;
    if (f.animating) return Why::animating;
    if (!f.locked) return Why::not_locked;
    if (f.plot) return Why::plot;
    return Why::ok;
}
// The order follows CSWCDoor::BuildActionMenu: the menu conditions, then K2's listed entry decides; without it the
// reason.
inline Why decide(const Facts& f, const Config& cfg) {
    if (!f.resolved) return Why::not_object;
    if (f.kind == Kind::creature) return Why::creature;
    if (f.kind == Kind::placeable) return Why::container;
    if (f.kind != Kind::door) return Why::not_object;
    if (!f.same_area) return Why::other_area;
    if (!(f.dist <= cfg.reach_m)) return Why::out_of_reach;
    if (const Why p = precheck(f); p != Why::ok) return p;
    if (!f.focus) return Why::focus;
    if (!f.lists) return Why::lists;
    if (f.has_cut) return f.cut_enabled ? Why::ok : Why::entry_disabled;
    if (!f.right_saber) return Why::no_saber;
    return Why::no_entry;
}
// The result of one dispatched Use Lightsaber, sampled every frame from the SERVER door (+0x304 locked, +0x31C open
// state).
enum class Outcome : uint8_t { pending, opened, unlocked, refused_native, no_effect, ended };
inline const char* outcome_name(Outcome o) {
    static const char* n[] = {"pending", "opened", "unlocked", "refused_native", "no_effect", "ended"};
    return unsigned(o) < sizeof(n) / sizeof(n[0]) ? n[unsigned(o)] : "?";
}
struct Sample {
    int locked = -1;
    int state = -1;
    bool hold = false;
};
// native_end: the hold ended because K2's queue drained (INT04 HoldEnd::done), i.e. K2 itself finished action 0x43.
inline Outcome judge(const Sample& first, const Sample& now, uint64_t elapsed_ms, bool used_hold, bool native_end,
                     const Config& cfg) {
    if (now.state > 0 && now.state != first.state) return Outcome::opened;
    if (first.locked > 0 && now.locked == 0) return Outcome::unlocked;
    if (used_hold && !now.hold)
        return native_end ? Outcome::refused_native : Outcome::ended; // K2 ended 0x43 without unlocking
    if (elapsed_ms >= cfg.result_ms) return Outcome::no_effect;
    return Outcome::pending;
}
// Later swing contacts on them are refused (refused_before); a module change (another area id) forgets them; the wheel
// is the retry.
struct Memo {
    static constexpr unsigned N = 8;
    uint32_t target[N], area[N];
    unsigned next = 0;
    Memo() {
        for (unsigned i = 0; i < N; ++i) {
            target[i] = none;
            area[i] = none;
        }
    }
    bool has(uint32_t t, uint32_t a) const {
        for (unsigned i = 0; i < N; ++i)
            if (target[i] == t && area[i] == a && t != none) return true;
        return false;
    }
    void add(uint32_t t, uint32_t a) {
        if (t == none || has(t, a)) return;
        const unsigned i = next++ % N;
        target[i] = t;
        area[i] = a;
    }
    void forget(uint32_t t) {
        for (unsigned i = 0; i < N; ++i)
            if (target[i] == t) {
                target[i] = none;
                area[i] = none;
            }
    }
};
inline bool remembered(Outcome o) {
    return o == Outcome::refused_native || o == Outcome::no_effect;
}
// FP: K2's camera for the whole Cut hold that began in first person (latched per hold, so the FP loss it causes cannot
// flip it back), never in 3P, never for another action class.
struct FpCam {
    bool on = false;
    uint64_t hold_since = 0;
    unsigned switches = 0;
    bool step(bool fp, bool held, uint64_t since, Cls cls, const Config& c) {
        if (!held) {
            on = false;
            return false;
        }
        if (on && since == hold_since) return true;
        on = c.fp_k2_camera && fp && cls == Cls::cut;
        if (on) {
            hold_since = since;
            ++switches;
        }
        return on;
    }
};

// native adapter ----
using kja_int03::field;
using kja_int03::vcast;
struct Api {
    unsigned slot_server_door = 0x18, server_locked = 0x304,
             server_open = 0x31c; // CSWSDoor (0x65BE70 / 0x5DEC20; MOD01b snapshot)
    unsigned door_locked = 0x10c, door_plot = 0x104, door_busy = 0x13c; // CSWCDoor (BuildActionMenu 0x87BEC0)
};
inline Api api;
inline Config cfg;
inline void (*report)(const char*, ...) = nullptr;
#define SABERUNLOCK_LOG(...)                                                                                           \
    do {                                                                                                               \
        if (::kja_saberunlock::report) ::kja_saberunlock::report(__VA_ARGS__);                                         \
    } while (0)
inline kja_doorbash::Hud hud;
struct Stats {
    unsigned contacts = 0, dispatched = 0, refused = 0, ignored = 0, results = 0, interrupts = 0, faults = 0, shown = 0,
             restores = 0, reopens = 0, remembered = 0;
};
inline Stats stats;
inline kja_saberunlock_wire::Channel channel;
inline kja_doorbash::Limiter limiter;
inline kja_doorbash::ShownOnce once;
inline FpCam fpcam;
inline Memo memo;
inline uint32_t cursor = 0, producer = 0;
struct Banner {
    char text[96]{};
    uint64_t until = 0;
};
inline Banner banner;
struct Pending {
    bool active = false, hold = false;
    uint32_t target = none, area = none;
    uint64_t since = 0;
    Sample first, last;
    uint32_t weapon = 0;
    unsigned done0 = 0;
};
inline Pending pending;

inline bool read_sample(const kja_int03::Native& n, uint32_t id, Sample& s) {
    s = Sample{};
    s.hold = kja_int04_flow::state.hold.held && kja_int04_flow::state.hold.target == id;
    __try {
        const auto sd = vcast(kja_int03::api.server_object(n.srv, id), api.slot_server_door);
        if (sd) {
            s.locked = int(field<uint32_t>(sd, api.server_locked) != 0);
            s.state = int(field<uint8_t>(sd, api.server_open));
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
using kja_doorbash::FocusSave;
inline bool read_facts_inner(const kja_int03::Native& n, uint32_t id, uint32_t right_class, Facts& f,
                             kja_int04::Choice& cut, FocusSave& save) {
    f = Facts{};
    cut = kja_int04::Choice{};
    const auto obj = kja_int03::client_object(n, id);
    if (!obj) return true;
    f.resolved = true;
    f.kind = kja_int03::kind_of(obj);
    if (f.kind != Kind::door) return true; // creatures and placeables stop before any focus change or menu read
    const auto so = vcast(kja_int03::api.server_object(n.srv, id), kja_int03::slot_server_object);
    f.same_area = so && field<uint32_t>(so, 0x90) == n.area;
    float p[3], pc[3];
    if (kja_int03::position(obj, p) && kja_int03::position(n.pc, pc)) {
        const float dx = p[0] - pc[0], dy = p[1] - pc[1], dz = p[2] - pc[2];
        f.dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    if (const auto d = vcast(obj, kja_int03::slot_as_door)) {
        f.locked = field<uint32_t>(d, api.door_locked) != 0;
        f.plot = field<uint32_t>(d, api.door_plot) != 0;
        f.animating = field<uint32_t>(d, api.door_busy) != 0;
    }
    if (const auto sd = vcast(kja_int03::api.server_object(n.srv, id), api.slot_server_door))
        f.open = field<uint8_t>(sd, api.server_open) != 0;
    f.right_saber = kja_saberunlock_wire::saber_class(right_class);
    if (!f.same_area || !(f.dist <= cfg.reach_m) || precheck(f) != Why::ok) return true;
    save.taken = true;
    save.raw = field<uint32_t>(n.ci, 0x2b4);
    save.focused = kja_int03::focused_id;
    kja_int03::focus_edge(n, obj, id);
    f.focus = field<uint32_t>(n.ci, 0x2b4) == kja_int03::client_id(id);
    if (!f.focus) return true;
    kja_int04::Lists L;
    f.lists = kja_int04::read_lists(n.ci, n.player, id, L, true);
    if (!f.lists) return true;
    if (const auto* c = find_entry(L)) {
        f.has_cut = true;
        f.cut_enabled = c->enabled;
        f.cut_reason = c->reason;
        cut = *c;
    }
    for (int i = 0; i < L.gn[0]; ++i)
        if (L.g[0][i].cls == Cls::bash) f.has_bash = true;
    return true;
}
inline bool read_facts(const kja_int03::Native& n, uint32_t id, uint32_t right_class, Facts& f, kja_int04::Choice& cut,
                       FocusSave& save) {
    __try {
        return read_facts_inner(n, id, right_class, f, cut, save);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        f = Facts{};
        return false;
    }
}
// Nothing focused before: raw field only.
inline void focus_back_inner(const kja_int03::Native& n, const FocusSave& s) {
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
inline void focus_back(const kja_int03::Native& n, const FocusSave& s) {
    __try {
        focus_back_inner(n, s);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++stats.faults;
    }
}
inline void show(uint32_t target, Why w, uint8_t reason, uint64_t now) {
    if (!shown_reason(w) || !once.first(target, kja_doorbash::Why(uint8_t(w))))
        return; // this card's own ShownOnce instance
    prompt_text(w, reason, banner.text, sizeof banner.text);
    banner.until = now + cfg.show_ms;
    ++stats.shown;
}
inline void refuse(const SaberContact& c, Why w, uint8_t reason, const Facts* f, uint64_t now) {
    ++stats.refused;
    SABERUNLOCK_LOG(
        "SABERUNLOCK01 contact obj=%08x weapon=%u action=refused reason=%s%s%s kind=%s dist=%.2f locked=%d plot=%d bash=%d seq=%u swing=%u",
        c.object_id, c.weapon_class, why_name(w), w == Why::entry_disabled ? ":" : "",
        w == Why::entry_disabled ? kja_int04::reason_text(reason) : "", f ? kja_int03::kind_name(f->kind) : "-",
        f && std::isfinite(f->dist) ? double(f->dist) : -1.0, f ? int(f->locked) : -1, f ? int(f->plot) : -1,
        f ? int(f->has_bash) : -1, c.seq, c.swing);
    show(c.object_id, w, reason, now);
}
inline void handle(const SaberContact& c, uint32_t right_class, uint64_t now) {
    kja_int03::Native n;
    if (!kja_int03::native_safe(n)) {
        refuse(c, Why::native, 0, nullptr, now);
        return;
    }
    if (memo.has(c.object_id, n.area)) {
        refuse(c, Why::refused_before, 0, nullptr, now);
        return;
    }
    Facts f;
    kja_int04::Choice cut;
    FocusSave save;
    if (!read_facts(n, c.object_id, right_class, f, cut, save)) {
        ++stats.faults;
        focus_back(n, save);
        refuse(c, Why::native, 0, nullptr, now);
        return;
    }
    Why w = decide(f, cfg);
    if (w == Why::ok && !cfg.lease) w = Why::lease_off; // Kept for direct calls)
    if (w == Why::ok && kja_int04_flow::state.hold.held)
        w = Why::busy; // a wheel hold began this frame: one action at a time
    if (w != Why::ok) {
        focus_back(n, save);
        refuse(c, w, f.cut_reason, &f, now);
        return;
    }
    Sample before;
    read_sample(n, c.object_id, before);
    if (!kja_doorbash::execute(n, cut)) {
        ++stats.faults;
        focus_back(n, save);
        refuse(c, Why::native, 0, &f, now);
        return;
    } // g0, id 0x407
    ++stats.dispatched;
    pending = Pending{};
    pending.active = true;
    pending.target = c.object_id;
    pending.area = n.area;
    pending.since = now;
    pending.weapon = c.weapon_class;
    pending.first = pending.last = before;
    pending.done0 = kja_int04_flow::state.done;
    // The INT04 hold (lease): K2 walks, faces and plays animation 0x28BD while JA follows the body.
    kja_int04_flow::state.hold.begin(uint8_t(kja_int03::Origin::click), n.pid, n.area, c.object_id, 0, now);
    kja_int04_flow::state.cls = Cls::cut;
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
    SABERUNLOCK_LOG(
        "SABERUNLOCK01 contact obj=%08x weapon=%u action=use_lightsaber kind=door dist=%.2f entry=%s:%x cb=%08x lease=%d "
        "locked=%d state=%d seq=%u swing=%u",
        c.object_id, c.weapon_class, double(f.dist), cut.label, cut.id, unsigned(cut.cb), int(pending.hold),
        pending.first.locked, pending.first.state, c.seq, c.swing);
}
inline void track(uint64_t now) {
    if (!pending.active) return;
    kja_int03::Native n;
    Sample s;
    const bool ok = kja_int03::native_safe(n) && read_sample(n, pending.target, s);
    if (ok)
        pending.last = s;
    else
        s = pending.last;
    const bool native_end = kja_int04_flow::state.done != pending.done0;
    const Outcome o = judge(pending.first, s, now - pending.since, pending.hold, native_end, cfg);
    if (o == Outcome::pending) return;
    ++stats.results;
    bool interrupted = false;
    if (o == Outcome::no_effect) { // K2 never keeps trying on its own: end the hold, clear K2's queue once
        if (pending.hold && kja_int04_flow::state.hold.held && kja_int04_flow::state.hold.target == pending.target)
            kja_int04_flow::end_hold();
        if (ok && n.pid != none) {
            __try {
                kja_int03::api.interrupt(n.srv, n.pid);
                interrupted = true;
                ++stats.interrupts;
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                ++stats.faults;
            }
        }
    }
    if (remembered(o)) {
        memo.add(pending.target, pending.area);
        ++stats.remembered;
    } else if (o == Outcome::opened || o == Outcome::unlocked)
        memo.forget(pending.target);
    // opened/unlocked: the hold keeps running until K2's queue drains (the animation's tail), as INT04 decides.
    SABERUNLOCK_LOG(
        "SABERUNLOCK01 result obj=%08x locked %d->%d state=%d->%d outcome=%s ms=%llu weapon=%u lease=%d interrupt=%d remembered=%d",
        pending.target, pending.first.locked, s.locked, pending.first.state, s.state, outcome_name(o),
        static_cast<unsigned long long>(now - pending.since), pending.weapon, int(pending.hold), int(interrupted),
        int(remembered(o)));
    pending = Pending{};
}
struct Frame {
    Context x;
    uint64_t qpc_now = 0, qpc_freq = 1;
};
// Per bridge frame, right after kja_doorbash::frame and BEFORE kja_int04_flow::frame (the hold leases in this frame).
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
    if (b.producer != producer) {
        producer = b.producer;
        cursor = 0;
        limiter.reset(producer);
        SABERUNLOCK_LOG("SABERUNLOCK01 producer=%08x head=%u (JA session)", producer, b.head);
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
        SaberContact c;
        c.seq = r.sequence;
        c.swing = r.swing;
        c.object_id = r.object_id;
        c.kind = r.kind;
        c.weapon_class = r.weapon_class;
        c.item_id = r.item_id;
        c.player_id = r.player_id;
        c.hand = r.hand;
        c.lit = (r.flags & KJA_SABERUNLOCK_LIT) != 0;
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
        handle(c, fr.x.right_class, now);
    }
}
// Bridge: the FP K2-camera decision for this frame (call once per KjaFrame after kja_int04_flow::frame).
inline bool k2_camera(bool fp) {
    const bool was = fpcam.on;
    const bool on =
        fpcam.step(fp, kja_int04_flow::held(), kja_int04_flow::state.hold.since, kja_int04_flow::state.cls, cfg);
    if (on && !was)
        SABERUNLOCK_LOG(
            "SABERUNLOCK01 fp_camera k2 target=%08x (first person: K2 camera shows the Use Lightsaber animation)",
            kja_int04_flow::state.hold.target);
    if (!on && was) SABERUNLOCK_LOG("SABERUNLOCK01 fp_camera end target=%08x", kja_int04_flow::state.hold.target);
    return on;
}
inline void draw() {
    if (!banner.text[0] || !hud.text) return;
    if (GetTickCount64() >= banner.until) {
        banner.text[0] = 0;
        return;
    }
    int gw = 0, gh = 0;
    if (!hud.gui_size || !hud.gui_size(gw, gh)) return;
    const float s = std::fmin(std::fmax(gh / 1080.f, .75f), 1.5f);
    static const float rgb[3] = {.25f, .90f, 1.f};
    hud.text(banner.text, gw * .5f, gh * .5f + 76 * s, rgb, .9f, gw, gh); // one line under DOORBASH01's (52)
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
    SABERUNLOCK_LOG(
        "SABERUNLOCK01 v002 status enabled=%d lease=%d fp_camera=%d contacts=%u dispatched=%u refused=%u ignored=%u results=%u "
        "interrupts=%u shown=%u restores=%u reopens=%u remembered=%u faults=%u pending=%d fp_switches=%u mapping=%d bad=%d",
        int(cfg.enabled), int(cfg.lease), int(cfg.fp_k2_camera), stats.contacts, stats.dispatched, stats.refused,
        stats.ignored, stats.results, stats.interrupts, stats.shown, stats.restores, stats.reopens, stats.remembered,
        stats.faults, int(pending.active), fpcam.switches, int(channel.data != nullptr), int(channel.bad));
}
}
