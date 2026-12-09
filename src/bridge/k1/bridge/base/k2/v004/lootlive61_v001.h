// An INT04 click on an unlocked, untrapped container within reach opens and loots it with NO Authority lease: JA keeps
// the body (movement, aim, camera) while the bridge runs K2's own two passes of AIActionUseObject on the server. Every
// other click keeps the INT04 lease path.
//
//  AIActionUseObject, player branch (server player record found, 0x5E04CF-0x5E0506), container (+0x37C), not open (+0x390).
//  - sound name (0x5E03B6-0x5E04CA): CExoString snd(""); placeables.2da (rules [0xA1B4D0]+0x130 -> +0x30) GetINTEntry
//    0x71BCF0(row = placeable +0x270, "SoundAppType") -> sat; placeableobjsnds.2da (+0x74) GetCExoStringEntry 0x71B1D0(sat.
//    "Opened", &snd); a failed string lookup sets snd = "" (0x7338D0).
//  - pass 1 (+0x4A8 clear, 0x5E057D-0x5E06F8): re-queue UseObject (0x28); model = 0x5F6A70(placeable); if model: anim_s
//    = 0x7ED910(model, 0x138) / 1000.0; sound_ms = 0x70BA90(this=[0xA1B494], CResRef(snd) 0x710810, placeable position
//    +0x94 (by value), 0.f, 0x16, 0, 0, 0.f, 0.f).
//      wait = anim_s >= sound_s ? anim_s: (anim_s == 0 ? 0: sound_s); (the FPU compare at 0x5E066E-0x5E068A)
//    else wait = 0.5 s ([0x98C014]); then AddAction Wait (0x1E, float wait); placeable vfunc +0x7C(0x275B) (open animation).
//    +0x4A8 = 1. The PLAYER plays no animation in this branch (only the NPC branch at 0x5E0755 animates the user).
//  - pass 2 (+0x4A8 set, 0x5E0528-0x5E0578): CSWSPlaceable::OpenInventory 0x5F5590(actor, 0) = client loot GUI with the
//    real inventory + script event OnOpen (0x16, posted through AddEventDeltaTime 0x51E170 inside OpenInventory);
//    +0x4A8 = 0; +0xDC = 1.0f; then the success tail 0x5E0C7B posts event 0x19 (vfunc_30 case 0x19: LastUsedBy +0x3B0 =
//    user, OnUsed).
//  Script-event order, vanilla and here: pass-1 sound + lid -> Wait -> OnOpen (0x16) -> 0x19 (LastUsedBy, OnUsed). OnInvDisturbed
//  and OnClosed stay native (the loot GUI and its close are K2's own, unchanged). The bridge runs no script itself.
// Here: pass 1 = the same calls in the same order (no re-queue: the bridge timer replaces K2's Wait); pass 2 =
// kja_interact01::perform(container, anim=0). A use whose first pass already ran (+0x4A8 set: an interrupted open) goes
// straight to pass 2, as vanilla does. Cancel during the wait: moved out of reach (+cancel_m), weapon drawn / fight
// (attack), scene, target or area change, kja off. +0x4A8 stays set then, exactly as when K2's own Wait is interrupted,
// so the container stays usable (the next use opens at once). [kja] lootlive61=0 = the INT04 lease path for every
// container (as before). 2 faults turn it off for the session. Logs: LOOTLIVE61 config / skip / open pass=1 / open
// pass=2 / used / cancel / fault.
#pragma once
#ifdef KJA_LOOTLIVE61
#error "lootlive61_v001.h included twice through different paths"
#endif
#define KJA_LOOTLIVE61 1
#include <windows.h>
#include <cmath>
#include <cstdint>

namespace kja_lootlive61 {
constexpr uint32_t none = kja_int03::none;
struct Config {
    bool enabled = false;        // [kja] lootlive61
    float reach_m = 2.5f;        // horizontal reach
    float dz_m = 1.2f;           // vertical reach (the INTERACT01 rescue dz)
    float cancel_m = .5f;        // moving this far past reach during the wait cancels
    uint32_t max_wait_ms = 4000; // cap on the native wait (a long "Opened" sound)
};
inline Config cfg;
inline void (*report)(const char*, ...) = nullptr;
#define LOOTLIVE61_LOG(...)                                                                                            \
    do {                                                                                                               \
        if (::kja_lootlive61::report) ::kja_lootlive61::report(__VA_ARGS__);                                           \
    } while (0)

struct Api {
    using Str = uintptr_t(__thiscall*)(uintptr_t, const char*); // CExoString::CExoString(const char*) 0x733570, ret 4
    using StrSet = uintptr_t(__thiscall*)(uintptr_t, const char*); // CExoString::operator=(const char*) 0x7338D0, ret 4
    using StrFree = void(__thiscall*)(uintptr_t);                  // CExoString::~CExoString 0x733780, ret 0
    using GetInt = int(__thiscall*)(uintptr_t, int, uintptr_t, int*);      // GetINTEntry 0x71BCF0, ret 0xC
    using GetStr = int(__thiscall*)(uintptr_t, int, uintptr_t, uintptr_t); // GetCExoStringEntry 0x71B1D0, ret 0xC
    using ResRef = uintptr_t(__thiscall*)(uintptr_t, uintptr_t); // CResRef::CResRef(const CExoString&) 0x710810, ret 4
    using Play = uint32_t(__thiscall*)(uintptr_t, uintptr_t, float, float, float, float, int, int, int, float,
                                       float);          // 0x70BA90, ret 0x28
    using Model = uintptr_t(__thiscall*)(uintptr_t);    // placeable model 0x5F6A70, ret 0
    using AnimLen = float(__thiscall*)(uintptr_t, int); // animation length 0x7ED910, ret 4 (ST0)
    using SetAnim = void(__thiscall*)(uintptr_t, int);  // placeable vtable +0x7C (SetAnimation)
    Str str = reinterpret_cast<Str>(0x733570);
    StrSet str_set = reinterpret_cast<StrSet>(0x7338d0);
    StrFree str_free = reinterpret_cast<StrFree>(0x733780);
    GetInt get_int = reinterpret_cast<GetInt>(0x71bcf0);
    GetStr get_str = reinterpret_cast<GetStr>(0x71b1d0);
    ResRef resref = reinterpret_cast<ResRef>(0x710810);
    Play play = reinterpret_cast<Play>(0x70ba90);
    Model model = reinterpret_cast<Model>(0x5f6a70);
    AnimLen anim_len = reinterpret_cast<AnimLen>(0x7ed910);
    uintptr_t rules_global = 0xa1b4d0, sound_global = 0xa1b494;
};
inline Api api;
template <class T> inline T rd(uintptr_t p, unsigned o) {
    return *reinterpret_cast<T*>(p + o);
}
constexpr unsigned pl_last_used_by = 0x3b0;

struct Pending {
    uint32_t target = none, pid = none, area = none;
    uint64_t begun = 0, due = 0;
    float pos[3]{};
    bool drawn = false, fight = false;
};
inline Pending pend;
struct Used {
    uint32_t target = none, pid = none, area = none;
    uint64_t since = 0;
};
inline Used used;
struct Stats {
    unsigned opens = 0, seconds = 0, cancels = 0, skips = 0, faults = 0;
};
inline Stats stats;
inline bool off = false;
inline bool busy() {
    return pend.target != none;
}
inline float horiz(const float a[3], const float b[3]) {
    const float x = a[0] - b[0], y = a[1] - b[1];
    return std::sqrt(x * x + y * y);
}

inline void fault(const char* where, uint32_t target) {
    ++stats.faults;
    pend = Pending{};
    if (stats.faults >= 2) off = true;
    LOOTLIVE61_LOG("LOOTLIVE61 fault where=%s target=%08x faults=%u%s", where, target, stats.faults,
                   off ? " -> LOOTLIVE61 disabled why=faults" : "");
}

// Pass 1, the native calls in native order. POD locals only (SEH function).
struct Pass1 {
    uint32_t anim_ms = 0, sound_ms = 0, wait_ms = 500;
    int model = 0;
    char sound[17]{};
};
inline bool pass1(uintptr_t pl, Pass1& o) {
    o = Pass1{};
    __try {
        uintptr_t snd[2]{}, col[2]{};
        api.str(uintptr_t(snd), "");
        const auto rules = rd<uintptr_t>(api.rules_global, 0);
        const auto tables = rules ? rd<uintptr_t>(rules, 0x130) : 0;
        if (tables) {
            const auto placeables = rd<uintptr_t>(tables, 0x30), objsnds = rd<uintptr_t>(tables, 0x74);
            int sat = 0;
            api.str(uintptr_t(col), "SoundAppType");
            const int got = placeables ? api.get_int(placeables, rd<int>(pl, 0x270), uintptr_t(col), &sat) : 0;
            api.str_free(uintptr_t(col));
            if (got && objsnds) {
                api.str(uintptr_t(col), "Opened");
                if (!api.get_str(objsnds, sat, uintptr_t(col), uintptr_t(snd))) api.str_set(uintptr_t(snd), "");
                api.str_free(uintptr_t(col));
            }
        }
        const char* name = reinterpret_cast<const char*>(snd[0]);
        if (name)
            for (unsigned k = 0; k < 16 && name[k]; ++k) o.sound[k] = name[k];
        const uintptr_t model = api.model(pl);
        if (model) {
            o.model = 1;
            const float anim_s = api.anim_len(model, 0x138) / 1000.f;
            uint32_t rr[8]{};
            api.resref(uintptr_t(rr), uintptr_t(snd));
            const auto sounds = rd<uintptr_t>(api.sound_global, 0);
            const uint32_t ms = sounds ? api.play(sounds, uintptr_t(rr), rd<float>(pl, 0x94), rd<float>(pl, 0x98),
                                                  rd<float>(pl, 0x9c), 0.f, 0x16, 0, 0, 0.f, 0.f)
                                       : 0u;
            const float sound_s = float(ms) / 1000.f;
            const float wait_s = anim_s >= sound_s ? anim_s : (anim_s == 0.f ? 0.f : sound_s);
            o.anim_ms = anim_s > 0.f ? uint32_t(anim_s * 1000.f + .5f) : 0u;
            o.sound_ms = ms;
            o.wait_ms = wait_s > 0.f ? uint32_t(wait_s * 1000.f + .5f) : 0u;
        }
        api.str_free(uintptr_t(snd));
        const auto vt = rd<uintptr_t>(pl, 0);
        reinterpret_cast<Api::SetAnim>(rd<uintptr_t>(vt, 0x7c))(pl, 0x275b); // 0x5E06E3: the open animation
        *reinterpret_cast<int*>(pl + kja_interact01::pl_pending) = 1;        // 0x5E06F8: first pass ran
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool cancel_queue(uintptr_t srv, uint32_t pid) {
    __try {
        kja_interact01::api.interrupt(srv, pid);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline uint32_t last_used_by(uintptr_t srv, uint32_t target, uint32_t area) {
    __try {
        const auto pl = kja_interact01::server_placeable(srv, target);
        return pl && rd<uint32_t>(pl, 0x90) == area ? rd<uint32_t>(pl, pl_last_used_by) : none;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return none;
    }
}

// At an INT04 click whose chosen entry is Use/Open (cls use) on a placeable. True = LOOTLIVE61 took it (no dispatch, no
// lease).
inline bool try_begin(const kja_int03::Native& n, uint32_t target, uint64_t now, const float feet[3], bool drawn,
                      bool fight) {
    if (!cfg.enabled || off || !kja_interact01::cfg.enabled) return false;
    kja_interact01::Placeable p;
    uintptr_t pl = 0;
    const char* why = nullptr;
    float h = -1.f, dz = 0.f;
    if (busy())
        why = "busy";
    else if (!kja_interact01::on_game_thread())
        why = "thread";
    else if (!kja_interact01::vm_idle())
        why = "vm_busy";
    else if (!kja_interact01::actor_c0_ok(n.player))
        why = "actor";
    else if (!kja_interact01::read_placeable(n.srv, target, n.area, p, pl))
        why = "not_placeable";
    else if (!p.has_inventory)
        why = "no_inventory";
    else if (!p.useable)
        why = "not_useable";
    else if (p.locked)
        why = "locked";
    else if (p.trapped)
        why = "trapped";
    else if (p.inventory_open)
        why = "open";
    else {
        h = horiz(feet, p.pos);
        dz = feet[2] - p.pos[2];
        if (!(h <= cfg.reach_m) || !(std::fabs(dz) <= cfg.dz_m)) why = "range";
    }
    if (why) {
        ++stats.skips;
        LOOTLIVE61_LOG("LOOTLIVE61 skip target=%08x why=%s dist=%.2f -> lease path", target, why, double(h));
        return false;
    }
    if (!cancel_queue(n.srv, n.pid)) {
        fault("cancel", target);
        return false;
    }
    Pass1 o;
    const bool first = !p.pending;
    if (first) {
        if (!pass1(pl, o)) {
            fault("pass1", target);
            return false;
        }
    } else
        o.wait_ms = 0; // an interrupted open: vanilla goes straight to pass 2
    pend = Pending{};
    pend.target = target;
    pend.pid = n.pid;
    pend.area = n.area;
    pend.begun = now;
    pend.due = now + (o.wait_ms < cfg.max_wait_ms ? o.wait_ms : cfg.max_wait_ms);
    for (unsigned k = 0; k < 3; ++k) pend.pos[k] = p.pos[k];
    pend.drawn = drawn;
    pend.fight = fight;
    ++stats.opens;
    LOOTLIVE61_LOG(
        "LOOTLIVE61 open target=%08x dist=%.2f dz=%.2f pass=1 ran=%d model=%d anim_ms=%u sound=%s sound_ms=%u wait_ms=%u "
        "onused=%d (no lease)",
        target, double(h), double(dz), int(first), o.model, o.anim_ms, o.sound[0] ? o.sound : "-", o.sound_ms,
        o.wait_ms, int(p.has_onused));
    return true;
}
inline void config_line() {
    LOOTLIVE61_LOG(
        "LOOTLIVE61 config enabled=%d reach_m=%.1f dz_m=%.1f cancel_m=%.1f max_wait_ms=%u clip=none (KOTOR parity: the player "
        "branch plays no user animation)",
        int(cfg.enabled), double(cfg.reach_m), double(cfg.dz_m), double(cfg.cancel_m), cfg.max_wait_ms);
}
inline void cancel(const char* reason, uint64_t now) {
    if (pend.target == none) return;
    ++stats.cancels;
    LOOTLIVE61_LOG(
        "LOOTLIVE61 cancel target=%08x reason=%s after_ms=%llu (first pass stays set: the next use opens at once)",
        pend.target, reason, static_cast<unsigned long long>(now - pend.begun));
    pend = Pending{};
}
// Every INT04 frame (SEH-guarded by the caller). Attack = an attack button held with a weapon drawn, a draw, or a fight
// that started during the wait; paused (menus) only delays pass 2.
inline void tick(const kja_int03::Native* n, uint64_t now, bool requested, bool drawn, bool fight, bool attack_held,
                 bool scene, bool paused) {
    if (used.target !=
        none) { // evidence that event 0x19 ran on the AI master: LastUsedBy = the player (the AI master may wait for the GUI)
        if (!n || n->area != used.area || now - used.since > 120000) {
            LOOTLIVE61_LOG("LOOTLIVE61 used target=%08x last_used_by=not_seen", used.target);
            used = Used{};
        } else {
            const uint32_t by = last_used_by(n->srv, used.target, used.area);
            if (by != none && (by & 0x7fffffffu) == (used.pid & 0x7fffffffu)) {
                LOOTLIVE61_LOG("LOOTLIVE61 used target=%08x last_used_by=%08x after_ms=%llu (0x19 ran: OnUsed)",
                               used.target, by, static_cast<unsigned long long>(now - used.since));
                used = Used{};
            }
        }
    }
    if (pend.target == none) return;
    if (!requested) {
        cancel("kja_off", now);
        return;
    }
    if (!n || n->pid != pend.pid || n->area != pend.area) {
        cancel("target", now);
        return;
    }
    if ((drawn && attack_held) || (drawn && !pend.drawn) || (fight && !pend.fight)) {
        cancel("attack", now);
        return;
    }
    if (scene) {
        cancel("scene", now);
        return;
    }
    float feet[3];
    for (unsigned k = 0; k < 3; ++k) feet[k] = rd<float>(n->player, 0x94 + 4 * k);
    if (horiz(feet, pend.pos) > cfg.reach_m + cfg.cancel_m) {
        cancel("moved", now);
        return;
    }
    if (paused || now < pend.due) return;
    if (!kja_interact01::on_game_thread() || !kja_interact01::vm_idle()) return; // the INTERACT01 rule: an idle VM only
    kja_interact01::Placeable p;
    uintptr_t pl = 0;
    if (!kja_interact01::read_placeable(n->srv, pend.target, n->area, p, pl) || !p.has_inventory || p.inventory_open ||
        p.locked) {
        cancel("target", now);
        return;
    }
    kja_interact01::Done d;
    if (!kja_interact01::perform(n->srv, n->pid, pl, pend.target, true, false, d)) {
        fault("pass2", pend.target);
        return;
    }
    ++stats.seconds;
    LOOTLIVE61_LOG("LOOTLIVE61 open target=%08x pass=2 cleared=%d opened=%d posted=%d add=%d after_ms=%llu "
                   "events=OnOpen(0x16 in OpenInventory),then 0x19(OnUsed)",
                   pend.target, int(d.cleared), int(d.opened), int(d.posted), d.add_result,
                   static_cast<unsigned long long>(now - pend.begun));
    used = Used{pend.target, pend.pid, pend.area, now};
    pend = Pending{};
}
} // namespace kja_lootlive61
