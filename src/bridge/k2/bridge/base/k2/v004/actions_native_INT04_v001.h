// INT04 task B: holstered ACTION SELECTOR over K2's own target action lists. The wheel cycles the native actions K2
// itself offers for the current target; the click dispatches exactly that entry through the native path K2's own keys
// use.
//
// RE (pristine swkotor2 1.0.2 sha 6a522e71..., code VAs identical in the live KPM image 306f3cf9...).
//  - Default-action list (what INT03 used): CSWGuiActionMenu::BuildTargetMenu 0x7B40F0 (ECX = client internal ci),
//    entries at ci+0x4CC, count ci+0x4D0. Door: Open (0x87BB20) [+ Bash 0x87BD10 when locked]; placeable: Use/Open/
//    Search (0x841CE0) [+ Bash 0x841D40]; creature: Dialog (0x77CF70); trigger: Disable/Recover Mine. Only entry 0 is
//    run, by CSWCInput::HandleAction 0x7B12C0 event 239 (DefaultAction).
//  - Target action menu (the native 3-column icons, CSWGuiTargetActionMenu = main interface +0xCC): rebuilt every main
//    Draw by CSWGuiMainInterface::RefreshActionLists 0x74CFE0 (ret 4, force=1) for the focus object main+0x68 (set by
//    UpdateFocusFeedback 0x798D70 -> SetGuiFocusObject 0x796B50 -> SetIndicatedObject 0x7CE710 -> 0x74CFB0).
//    RefreshActions 0x743540 -> CSWCCreature::BuildTargetedActionList 0x77E370 -> per kind: door
//    CSWCDoor::BuildActionMenu 0x87BEC0: g0 Use Lightsaber 0x87BAD0 (right hand lightsaber or DoorSabering prop 65 =
//    item+0x2E0) else Bash 0x87BD10 (locked +0x10C, not plot +0x104, area +0x2E4 == 0); g1 Security 0x87BCA0 (locked,
//    server door +0x328 == 0, CanUseSkill 6) + tunneler items -> RequestUnlock
//            0x7F23F0 (AppendSecurityItemActions 0x87BD90); g2 mines on the door -> CSWCPlaceable::OnPlaceTrapAction 0x842BD0.
//      placeable 0x842D40: g0 Bash 0x841D40; g1 Security RequestUnlockWithoutTool 0x842750 + items (RequestUnlock.
//            OnUseItemAction 0x842B90); g2 traps 0x842BD0. Trigger 0x87E8A0: mines. Creatures: attack/powers/items.
//    Groups at TAM+g*0xC {ptr,count,cap}; per-group selected entry id at TAM+0x24+mode*0xC+g*4, mode = int8 TAM+0x1BAA.
//    Execution: CSWGuiMainInterface::ExecuteTargetAction 0x751710 (main, group, 1; ret 8) -> ExecuteSelectedAction
//    0x7445D0: finds the entry whose +8 equals the selected id (FALLS BACK TO ENTRY 0 when absent), checks +0x30 bit0.
//    calls the callback thiscall(target object + adjust, entry+8, leader), then clears the server player's actions.
//    This is exactly K2's own keys 0xE2/0xE4/0xE6 (HandleAction, without the alternate modifier at 0xA7FCC4).
//  - Entry (CSWGuiInterfaceAction, 0x3C): +0 CExoString label (TLK text: Open, Security, Bash, Use Lightsaber, item
//    name), +8 action id (0x3EA dialog, 0x3F2 open door, 0x3F3 security, 0x3F5 bash/attack, 0x3F7 use placeable.
//    0x407 door saber, item id|0x40000000 for item entries), +0xC member-fn pointer (fn,+0x10 this-adjust,...), +0x1C
//    target CLIENT id, +0x20 icon resref, +0x30 bit0 enabled, bits1..4 disabled reason (1 Force depleted, 2 Restricted
//    by armor, 3 Missing item, 4 Target too close, 5 Full health, 6 Party leader unavailable).
//  - Plasma torch (101PER "Damaged Door" MedBayDoor, sw_door_taris008: Locked, OpenLockDC 100, OnMeleeAttacked
//    a_plasmachk, OnFailToOpen a_compdlg -> conversation bromeddr): the torch carries DoorCutting (prop 64 ->
//    CSWSItem+0x2DC, handler 0x5B2AB0). CSWSCreatureStats::GetDamageRoll sets the damage against a door/placeable to
//    the target's own HP when the weapon has +0x2DC, so the native route is BASH (CSWCDoor::OnAttackAction 0x87BD10 ->
//    message 6/2 -> CSWSCreature::QueueAttackActions 0x568540) with the torch in the right hand. Without DoorCutting
//    the door barks TLK 48325. KJA refuses that queue (attack_gate_v004v refuse_player_attack) and forces the round to
//    miss (kja_cb_gate suppress_player_round), so Bash needs the target-scoped waiver below (bash_waiver) before it is
//    offered.
#pragma once
#include "interact_combat_core_INTFIX03_v001.h"
#ifdef KJA_ACTIONS_INT04
#error "actions_native_INT04_v001.h included twice through different paths"
#endif
#define KJA_ACTIONS_INT04 1
#include "interact_core_INT03_v001.h"
#include <windows.h>
#include <cstdarg>
#include <cstdint>
#include <cstring>

namespace kja_int04 {
using kja_int03::Kind;
constexpr uint32_t none = kja_int03::none;
constexpr int native_group_limit = 64;
constexpr int regular_group_limit = 12;
constexpr int regular_ring_limit = 24;
constexpr int max_choices = 1 + 2 * regular_group_limit + native_group_limit;
// pure policy (pointer-free) ----
enum class Src : uint8_t { deflt, g0, g1, g2 };
enum class Cls : uint8_t { other, talk, open, use, security, tool, cut, bash, trap, use_item, mine, attack };
inline const char* cls_name(Cls c) {
    static const char* n[] = {"other", "talk", "open", "use",      "security", "tool",
                              "cut",   "bash", "trap", "use_item", "mine",     "attack"};
    return unsigned(c) < 12 ? n[unsigned(c)] : "?";
}
inline Cls classify(uintptr_t cb) {
    switch (cb) {
        case 0x77cf70: return Cls::talk; // CSWCCreature::OnDialogAction
        case 0x87bb20: return Cls::open; // CSWCDoor::OnOpenAction
        case 0x841ce0: return Cls::use;  // CSWCPlaceable::OnUseAction (i_useplace / i_openplace)
        case 0x87bca0:
        case 0x842750: return Cls::security; // door OnUnlockAction / placeable RequestUnlockWithoutTool
        case 0x7f23f0: return Cls::tool;     // CSWCObject::RequestUnlock (security tunneler item)
        case 0x87bad0: return Cls::cut;      // CSWCDoor::OnSaberAction "Use Lightsaber" (server action 0x43)
        case 0x87bd10:
        case 0x841d40: return Cls::bash;     // door / placeable OnAttackAction ("Bash")
        case 0x842bd0: return Cls::trap;     // CSWCPlaceable::OnPlaceTrapAction (mine on door/placeable)
        case 0x842b90: return Cls::use_item; // CSWCPlaceable::OnUseItemAction
        case 0x87f2d0:
        case 0x87f330: return Cls::mine;   // trigger Disable / Recover Mine
        case 0x77ce00: return Cls::attack; // CSWCCreature::OnAttackAction: never (JA owns combat)
        default: return Cls::other;
    }
}
struct Config {
    bool wheel = true;   // [kja] interact_wheel: the wheel cycles actions while the holstered prompt shows >= 2
    bool invert = false; // [kja] interact_wheel_invert: default wheel-down = next
    bool bash = false;   // set by the integrator ONLY when the target-scoped attack + round waivers are wired
    bool traps = true;   // [kja] interact_traps: native mine placement on doors/placeables
    bool keydoor_open_first = true;
    bool mines = false;
};
inline bool allowed(Cls c, Kind kind, bool hostile, const Config& cfg) {
    if (hostile || c == Cls::attack || c == Cls::other) return false;
    if (c == Cls::bash) return cfg.bash && (kind == Kind::door || kind == Kind::placeable);
    if (c == Cls::trap) return cfg.traps;
    if (c == Cls::mine) return cfg.mines && kind == Kind::mine;
    return true;
}
struct Choice {
    Src src = Src::deflt;
    int index = -1;
    uint32_t id = 0xffffffffu;
    uintptr_t cb = 0;
    uint32_t target = none; // target = CLIENT id
    Cls cls = Cls::other;
    bool enabled = false;
    uint8_t reason = 0;
    char label[48]{};
};
inline bool same(const Choice& a, const Choice& b) {
    return a.cb == b.cb && a.id == b.id && a.target == b.target;
}
inline const char* reason_text(uint8_t r) {
    static const char* t[] = {"",
                              "Force depleted",
                              "Restricted by armor",
                              "Missing item",
                              "Target too close",
                              "Full health",
                              "Party leader unavailable"};
    return r < 7 ? t[r] : "Unavailable";
}
struct Ring {
    Choice c[max_choices];
    int n = 0, sel = 0;
    uint32_t target = none;
    uint32_t signature = 0;
    bool key_required = false;
    const Choice* current() const { return n > 0 && sel >= 0 && sel < n ? &c[sel] : nullptr; }
    void step(int s) {
        if (n > 0) {
            sel = ((sel + s) % n + n) % n;
        }
    }
};
// Order: the native default action (entry 0) first, then skills/tools (g1), weapon actions (g0), items (g2). Duplicates
// (same callback + id + target) are dropped. INT04 implementation note: default-list entries 1..n are NOT offered:
// HandleAction(239) can only run entry 0, so such a choice could never be dispatched (the locked-door Bash in the
// default list is the same entry as the g0 Bash and arrives through g0).
inline void compose(Ring& r, const Choice* dl, int dn, const Choice* const* g, const int* gn, Kind kind, bool hostile,
                    const Config& cfg) {
    r.n = 0;
    uint32_t h = 2166136261u;
    const int limit = kind == Kind::door || kind == Kind::placeable ? max_choices : regular_ring_limit;
    auto add = [&](const Choice& x) {
        if (r.n >= limit || !allowed(x.cls, kind, hostile, cfg)) return;
        for (int i = 0; i < r.n; ++i)
            if (same(r.c[i], x)) return;
        r.c[r.n++] = x;
        h = (h ^ uint32_t(x.cb)) * 16777619u;
        h = (h ^ x.id) * 16777619u;
        h = (h ^ uint32_t(x.enabled)) * 16777619u;
    };
    if (dn > 0) add(dl[0]);
    static const int order[3] = {1, 0, 2};
    for (int k = 0; k < 3; ++k)
        for (int i = 0; i < gn[order[k]]; ++i) add(g[order[k]][i]);
    r.signature = h;
    if (r.sel >= r.n) r.sel = 0;
}
// Entry 0 is ALWAYS Open / Use on a door or placeable (every logged list). A lock is recognised by what the game itself
// lists only for one: Bash, Security or a security tool.
inline bool lock_listed(const Ring& r) {
    // The game offers a mine only on a locked door / container, so a listed mine is lock evidence too (a plot door
    // lists neither Bash nor Security).
    for (int i = 0; i < r.n; ++i)
        if (r.c[i].cls == Cls::bash || r.c[i].cls == Cls::security || r.c[i].cls == Cls::tool ||
            r.c[i].cls == Cls::trap)
            return true;
    return false;
}
// Preselection when the ring is (re)built for a new target: the remembered choice for this target, else Use Lightsaber,
// else an enabled Security, else Bash when the right hand cuts doors (DoorCutting), else the native default (index 0).
struct Memory {
    uint32_t target[16]{};
    uintptr_t cb[16]{};
    uint32_t id[16]{};
    unsigned next = 0;
};
inline Memory memory;
// INT04 implementation fix: entries carry the CLIENT id (+0x1C) but Ring::target is the SERVER id; remember by server
// id.
inline void remember(const Choice& x) {
    const uint32_t t = x.target == none ? none : x.target & 0x7fffffffu;
    for (unsigned i = 0; i < 16; ++i)
        if (memory.target[i] == t) {
            memory.cb[i] = x.cb;
            memory.id[i] = x.id;
            return;
        }
    const unsigned i = memory.next++ % 16;
    memory.target[i] = t;
    memory.cb[i] = x.cb;
    memory.id[i] = x.id;
}
inline int preselect(const Ring& r, bool door_cutting) {
    for (unsigned m = 0; m < 16; ++m)
        if (memory.target[m] == r.target && r.target != none)
            for (int i = 0; i < r.n; ++i)
                if (r.c[i].cb == memory.cb[m] && r.c[i].id == memory.id[m]) return i;
    if (r.key_required && r.n > 0 && r.c[0].cls == Cls::open) return 0; // Open, so OnFailToOpen can run
    auto find = [&](Cls c) {
        for (int i = 0; i < r.n; ++i)
            if (r.c[i].cls == c && r.c[i].enabled) return i;
        return -1;
    };
    int i = find(Cls::cut);
    if (i >= 0) return i;
    // An enabled Security beats the torch's Bash, so a holstered click with the plasma torch in hand unlocks a locked
    // door/container (R07, 0x87) instead of cutting it. Bash stays preselected where Security is unusable (0x88).
    if ((i = find(Cls::security)) >= 0) return i;
    // On a lock whose native default is not Open/Use/Talk (i.e. Bash), an available mine is the preselected action.
    // Security still wins; the torch's cut/bash keeps its place only when no mine is carried.
    if (lock_listed(r) && (i = find(Cls::trap)) >= 0) return i;
    if (door_cutting && (i = find(Cls::bash)) >= 0) return i;
    return 0;
}
// The choice a key press / unprompted click runs on a door or placeable: an enabled Security, else an available mine,
// else the native default (entry 0). Never a remembered alternative.
inline int lock_default(const Ring& r) {
    if (r.n <= 0 || !lock_listed(r)) return 0;
    if (r.key_required && r.c[0].cls == Cls::open) return 0;
    auto find = [&](Cls c) {
        for (int i = 0; i < r.n; ++i)
            if (r.c[i].cls == c && r.c[i].enabled) return i;
        return -1;
    };
    int i = find(Cls::security);
    if (i >= 0) return i;
    if ((i = find(Cls::trap)) >= 0) return i;
    return 0;
}
// Wheel arbitration. Raw = the bridge's monotonic WM_MOUSEWHEEL total (120 per notch, also fed to the Force wheel).
// While INT04 claims the wheel every delta is added to `consumed`; the Force selector must be ticked with
// force_total(raw) so it sees no movement and never jumps when the claim ends.
struct Wheel {
    bool init = false;
    uint32_t last = 0;
    uint32_t consumed = 0;
    int rem = 0;
    uint32_t owner = none;
    int step(uint32_t raw, bool claim, uint32_t target = none) {
        if (!init) {
            init = true;
            last = raw;
            owner = claim ? target : none;
            return 0;
        }
        const int32_t d = int32_t(raw - last);
        last = raw;
        if (owner != target) {
            rem = 0;
            owner = target;
        } // never carry a partial mine notch to another target
        if (!claim || d > 120 * 128 || d < -120 * 128) {
            rem = 0;
            return 0;
        }
        consumed += uint32_t(d);
        rem += d;
        const int s = rem / 120;
        rem -= s * 120;
        return s;
    }
    uint32_t force_total(uint32_t raw) const { return raw - consumed; }
};
inline Wheel wheel;
// Ordinary rings require holstered reach. Qualified mine previews also allow armed R outside combat and outside reach.
inline bool claim(bool active, bool drawn, bool toggling, bool scene, bool shown, bool in_reach, int choices,
                  const Config& cfg, bool mine_context = false) {
    const bool mine = cfg.mines && mine_context; // caller qualifies fresh target and noncombat armed R context
    return cfg.wheel && active && (!drawn || mine) && !toggling && !scene && shown && (in_reach || mine) &&
           choices >= 2;
}
inline const char* prompt_prefix = "Click"; // "Click/R" when the R interact key is bound
// Prompt: "Click: Security" (+ " < Open | Bash >" when there are alternatives). Disabled: "Security - Missing Item".
inline void prompt(const Ring& r, char* out, size_t cap, const char* prefix = nullptr) {
    if (!out || !cap) return;
    out[0] = 0;
    const Choice* x = r.current();
    if (!x) return;
    if (!x->enabled)
        _snprintf_s(out, cap, _TRUNCATE, "%s - %s", x->label, reason_text(x->reason));
    else
        _snprintf_s(out, cap, _TRUNCATE, "%s: %s", prefix ? prefix : prompt_prefix, x->label);
    if (r.n > 1) {
        const auto& p = r.c[(r.sel + r.n - 1) % r.n];
        const auto& q = r.c[(r.sel + 1) % r.n];
        const size_t len = strlen(out);
        if (r.n == 2)
            _snprintf_s(out + len, cap - len, _TRUNCATE, "   (wheel: %s)", q.label);
        else
            _snprintf_s(out + len, cap - len, _TRUNCATE, "   < %s | %s >", p.label, q.label);
    }
}

// native adapter (game thread, SEH) ----
template <class T> inline T& at(uintptr_t p, unsigned o) {
    return *reinterpret_cast<T*>(p + o);
}
inline uintptr_t vcall0(uintptr_t p, unsigned slot) {
    return p ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(at<uintptr_t>(at<uintptr_t>(p, 0), slot))(p) : 0;
}
struct Api {
    using Build = void(__thiscall*)(uintptr_t);
    using Refresh = void(__thiscall*)(uintptr_t, int);
    using Execute = void(__thiscall*)(uintptr_t, int, int);
    using Action = uint32_t(__thiscall*)(uintptr_t, int, int);
    using Slot = uintptr_t(__thiscall*)(uintptr_t, uint32_t);
    Build build_default = reinterpret_cast<Build>(0x7b40f0); // CSWGuiActionMenu::BuildTargetMenu (ECX = ci)
    Refresh refresh = reinterpret_cast<Refresh>(0x74cfe0);   // CSWGuiMainInterface::RefreshActionLists(main, 1), ret 4
    Execute execute =
        reinterpret_cast<Execute>(0x751710);              // CSWGuiMainInterface::ExecuteTargetAction(main, g, 1), ret 8
    Action handle = reinterpret_cast<Action>(0x7b12c0);   // CSWCInput::HandleAction(ci, 239, 1) = DefaultAction
    Slot item_in_slot = reinterpret_cast<Slot>(0x6d0620); // CSWInventory::GetItemInSlot(inv, 0x10 right hand)
    uintptr_t alt_modifier = 0xa7fcc4;                    // g_ActionAlternateModifierActive (execute -> select-next)
};
inline Api api;
inline Config cfg;
inline void (*report)(const char*, ...) = nullptr;
#define INT04_LOG(...)                                                                                                 \
    do {                                                                                                               \
        if (::kja_int04::report) ::kja_int04::report(__VA_ARGS__);                                                     \
    } while (0)
constexpr unsigned tam = 0xcc, tam_mode = 0x1baa, tam_selected = 0x24, entry = 0x3c;
inline uint32_t client_id(uint32_t id) {
    return id == none ? id : id | 0x80000000u;
}
inline uintptr_t main_interface(uintptr_t ci) {
    const auto gui = ci ? at<uintptr_t>(ci, 0x40) : 0;
    return gui ? at<uintptr_t>(gui, 0x98) : 0;
}
inline bool read_entry(uintptr_t e, Src src, int index, Choice& x) {
    x = Choice{};
    x.src = src;
    x.index = index;
    x.id = at<uint32_t>(e, 8);
    x.cb = at<uintptr_t>(e, 0xc);
    x.target = at<uint32_t>(e, 0x1c);
    x.cls = classify(x.cb);
    const uint32_t f = at<uint32_t>(e, 0x30);
    x.enabled = (f & 1) != 0;
    x.reason = uint8_t((f >> 1) & 0xf);
    const char* s = at<const char*>(e, 0);
    const uint32_t len = at<uint32_t>(e, 4);
    if (s && len && len < 256) {
        const size_t k = len < sizeof(x.label) - 1 ? len : sizeof(x.label) - 1;
        memcpy(x.label, s, k);
        x.label[k] = 0;
    } else
        strcpy_s(x.label, cls_name(x.cls));
    return x.cb != 0;
}
// Copies (never pointers) of both native lists for `target` (server id). Returns false when the focus is not the
// target.
struct Lists {
    Choice d[8];
    int dn = 0;
    Choice g[3][native_group_limit];
    int gn[3]{};
    bool door_cutting = false;
    int raw[3]{};
};
inline bool read_lists(uintptr_t ci, uintptr_t server_player, uint32_t target, Lists& L, bool rebuild,
                       Kind kind = Kind::none) {
    L = Lists{};
    const auto main = main_interface(ci);
    if (!main) return false;
    if (at<uint32_t>(main, 0x68) != client_id(target)) return false;
    if (rebuild) {
        api.refresh(main, 1);
        api.build_default(ci);
    }
    const auto t = main + tam;
    for (int g = 0; g < 3; ++g) {
        const auto list = at<uintptr_t>(t, g * 0xc);
        const int n = at<int>(t, g * 0xc + 4);
        if (n < 0 || n > native_group_limit || (!list && n)) return false;
        L.raw[g] = n; // What the game listed, before our filter
        // Group 2 is inventory-backed. Retain all eligible mine stacks on a lock.
        const int limit =
            g == 2 && (kind == Kind::door || kind == Kind::placeable) ? native_group_limit : regular_group_limit;
        for (int i = 0; i < n && L.gn[g] < limit; ++i) {
            Choice x;
            // The lists are rebuilt for the focus object (checked above), so a mine entry in group 2 belongs to it.
            if (read_entry(list + i * entry, Src(int(Src::g0) + g), i, x) &&
                (x.target == client_id(target) || (g == 2 && x.cls == Cls::trap))) {
                x.target = client_id(target);
                L.g[g][L.gn[g]++] = x;
            }
        }
    }
    const auto dl = at<uintptr_t>(ci, 0x4cc);
    const int dn = at<int>(ci, 0x4d0);
    if (dn < 0 || dn > 64 || (!dl && dn)) return false;
    for (int i = 0; i < dn && L.dn < 8; ++i) {
        Choice x;
        if (read_entry(dl + i * entry, Src::deflt, i, x) && x.target == client_id(target)) L.d[L.dn++] = x;
    }
    // DoorCutting (prop 64) on the right-hand item: CSWSItem +0x2DC (server creature inventory +0x1150, slot 0x10).
    if (server_player) {
        const auto inv = at<uintptr_t>(server_player, 0x1150);
        const auto item = inv ? api.item_in_slot(inv, 0x10) : 0;
        L.door_cutting = item && at<uint32_t>(item, 0x2dc) != 0;
    }
    return true;
}
inline bool lists_safe(uintptr_t ci, uintptr_t sp, uint32_t target, Kind kind, Lists& L, bool rebuild) {
    __try {
        return read_lists(ci, sp, target, L, rebuild, kind);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        L = Lists{};
        return false;
    }
}
// CSWSDoor KeyRequired. Such doors open by key or by their OnFailToOpen script (Telos door_tel002: a_baopen, Bao-Dur
// punches it open), so a Security / mine default must not take the place of Open there.
inline bool door_key_required(uint32_t id) {
    __try {
        kja_int03::Native n;
        if (!kja_int03::native(n)) return false;
        const auto sd = kja_int03::vcast(kja_int03::api.server_object(n.srv, kja_int03::server_id(id)), 0x18);
        return sd && kja_int03::field<uint32_t>(sd, 0x328) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline Ring ring;
// Per frame while a holstered target is shown (rebuild=true on a selection edge, a wheel step, and at most ~4 Hz).
inline void update(uintptr_t ci, uintptr_t sp, uint32_t target, Kind kind, bool hostile, bool rebuild) {
    Lists L;
    if (target == none || !lists_safe(ci, sp, target, kind, L, rebuild)) {
        if (ring.target != none) INT04_LOG("INT04 menu cleared target=%08x", ring.target);
        ring = Ring{};
        return;
    }
    const Choice* g[3] = {L.g[0], L.g[1], L.g[2]};
    const bool fresh = ring.target != target;
    const uint32_t before = ring.signature;
    Choice keep{};
    if (const auto* c = ring.current()) keep = *c;
    ring.target = target;
    compose(ring, L.d, L.dn, g, L.gn, kind, hostile, cfg);
    ring.key_required = cfg.keydoor_open_first && kind == Kind::door && door_key_required(target);
    if (fresh) ring.sel = ring.n ? preselect(ring, L.door_cutting) : 0;
    if (fresh && ring.key_required)
        INT04_LOG("KEYDOOR60 v001 key_required target=%08x sel=%d n=%d", target, ring.sel, ring.n);
    else {
        bool kept = false;
        for (int i = 0; i < ring.n; ++i)
            if (same(ring.c[i], keep)) {
                ring.sel = i;
                kept = true;
                break;
            }
        if (!kept) ring.sel = ring.n ? preselect(ring, L.door_cutting) : 0;
    }
    if (fresh || before != ring.signature) {
        char line[512]{};
        size_t k = 0;
        for (int i = 0; i < ring.n && k < sizeof(line) - 64; ++i)
            k += size_t(_snprintf_s(line + k, sizeof(line) - k, _TRUNCATE, "%s%d:%s:%s:%08x:%x%s", i ? " " : "",
                                    int(ring.c[i].src), ring.c[i].label, cls_name(ring.c[i].cls),
                                    unsigned(ring.c[i].cb), ring.c[i].id, ring.c[i].enabled ? "" : ":off"));
        INT04_LOG("INT04 menu target=%08x kind=%s n=%d sel=%d torch=%d [%s]", target, kja_int03::kind_name(kind),
                  ring.n, ring.sel, int(L.door_cutting), line);
        if (kind == Kind::door || kind == Kind::placeable)
            INT04_LOG("MINEPLACE53 lists target=%08x native=%d/%d/%d kept=%d/%d/%d default=%d lock=%d rule=v3", target,
                      L.raw[0], L.raw[1], L.raw[2], L.gn[0], L.gn[1], L.gn[2], L.dn, int(lock_listed(ring)));
    }
}
inline void scroll(int steps) {
    if (!steps || ring.n < 2) return;
    ring.step(cfg.invert ? -steps : steps);
    if (const auto* c = ring.current())
        INT04_LOG("INT04 select target=%08x idx=%d/%d label=%s cls=%s cb=%08x", ring.target, ring.sel + 1, ring.n,
                  c->label, cls_name(c->cls), unsigned(c->cb));
}
enum class Result : uint8_t { ok, empty, stale, disabled, policy, native };
inline const char* result_name(Result r) {
    static const char* n[] = {"ok", "empty", "stale", "disabled", "policy", "native"};
    return n[unsigned(r)];
}
// Click: re-reads both lists fresh, finds the identical entry and runs it through K2's own path. Caller already holds
// INT03's target gates (range, LOS, focus edge on the same id) and begins the INT03 hold on Result::ok.
inline Result dispatch_inner(uintptr_t ci, uintptr_t sp, uint32_t target, Kind kind, bool hostile, Choice& done) {
    const Choice* want = ring.current();
    if (!want || ring.target != target) return Result::empty;
    if (!allowed(want->cls, kind, hostile, cfg)) return Result::policy;
    Lists L;
    if (!read_lists(ci, sp, target, L, true, kind)) return Result::stale;
    const Choice* hit = nullptr;
    if (want->src == Src::deflt) {
        if (L.dn > 0 && want->index == 0 && same(L.d[0], *want)) hit = &L.d[0];
    } else {
        const int g = int(want->src) - int(Src::g0);
        for (int i = 0; i < L.gn[g]; ++i)
            if (same(L.g[g][i], *want)) {
                hit = &L.g[g][i];
                break;
            }
    }
    if (!hit) return Result::stale;
    if (!hit->enabled) {
        done = *hit;
        return Result::disabled;
    }
    done = *hit;
    const auto veto = kja_intfix03::use_veto_serial;
    if (hit->src == Src::deflt) {
        api.handle(ci, 239, 1); // BuildTargetMenu ran inside read_lists.
        return veto == kja_intfix03::use_veto_serial ? Result::ok : Result::policy;
    }
    const int g = int(hit->src) - int(Src::g0);
    const auto main = main_interface(ci), t = main + tam;
    const int mode = at<int8_t>(t, tam_mode);
    if (mode < 0 || mode > 3) return Result::native;
    if (at<uint32_t>(api.alt_modifier, 0)) return Result::native; // execute would ClearAllActions first: refuse
    at<uint32_t>(t, tam_selected + mode * 0xc + g * 4) = hit->id; // the entry ExecuteSelectedAction will pick
    api.execute(main, g, 1);
    return veto == kja_intfix03::use_veto_serial ? Result::ok : Result::policy;
}
inline Result dispatch(uintptr_t ci, uintptr_t sp, uint32_t target, Kind kind, bool hostile) {
    Choice done{};
    Result r;
    __try {
        r = dispatch_inner(ci, sp, target, kind, hostile, done);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        r = Result::native;
    }
    if (r == Result::ok) remember(done);
    INT04_LOG("INT04 dispatch result=%s target=%08x label=%s cls=%s src=%d cb=%08x id=%x reason=%s", result_name(r),
              target, done.label[0] ? done.label : "-", cls_name(done.cls), int(done.src), unsigned(done.cb), done.id,
              reason_text(done.reason));
    return r;
}
// Bash waiver (torch on the Damaged Door) ----
// Both detours already receive the target (QueueAttackActions arg 1 = target server id; the round-roll gate's `target`
// = server object pointer, id at +4). The integrator passes it to waive; a waiver exists only while INT04 holds a
// Bash/Cut it dispatched on a door/placeable, for that target only.
struct BashWaiver {
    uint32_t player = none, target = none;
    uint64_t until_ms = 0;
    unsigned queued = 0, rolls = 0;
};
inline BashWaiver bash;
inline void arm(uint32_t player, uint32_t target_server, uint64_t now_ms, uint32_t window_ms) {
    bash = {player, target_server, now_ms + window_ms, 0, 0};
    INT04_LOG("INT04 bash waiver armed player=%08x target=%08x ms=%u", player, target_server, window_ms);
}
inline void disarm(const char* why) {
    if (bash.target != none)
        INT04_LOG("INT04 bash waiver end why=%s target=%08x queued=%u rolls=%u", why, bash.target, bash.queued,
                  bash.rolls);
    bash = BashWaiver{};
}
inline bool waive(uint32_t attacker, uint32_t target_server, uint64_t now_ms, bool roll) {
    if (bash.target == none || attacker != bash.player || (target_server & 0x7fffffffu) != bash.target ||
        now_ms > bash.until_ms)
        return false;
    ++(roll ? bash.rolls : bash.queued);
    return true;
}
// INT04 implementation: the round-roll gate (kja_cb_gate, combat_round_gate_CB01_v001.h, shared by the CB01 headers)
// passes only the attacker to its predicate, so the roll waiver is player-scoped while the target-scoped attack waiver
// is armed: with the attack gate refusing every other player attack, the only player round that can be in flight is the
// waived one.
inline bool waive_round(uint32_t attacker, uint64_t now_ms) {
    if (bash.target == none || attacker != bash.player || now_ms > bash.until_ms) return false;
    ++bash.rolls;
    return true;
}
}
