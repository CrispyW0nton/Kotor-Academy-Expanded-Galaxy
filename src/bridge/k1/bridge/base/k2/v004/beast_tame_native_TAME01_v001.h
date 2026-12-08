#pragma once
#include "../../protocol/kja_tame_TAME01_v001.h"
#include "testkit_native_TESTKIT01_v001.h"
#include <fstream>
#include <iterator>
#include "spawnui02_allies_v001.h"
#include "mindtrick_native_MINDTRICK13O_v001.h" // K2 mind-tricked enemies ride the tamed-ally path below while K2 keeps them turned
namespace kja_tame_native {
namespace tn = kja_testkit_native;
inline bool enabled = false;
inline uint32_t area = 0;
inline uint64_t next = 0;
inline uint32_t beasts[kja_tame::MaxBeasts]{};
inline unsigned count = 0;
inline void (*logf)(const char*, ...) = nullptr;
// The Beast Tame result watch (tame_feedback_TAME13N_v001.inl shows it). Read after an accepted player cast; the code
// bits are cleared once read (the epoch/fails record stays for the next DC). A marked current beast = tamed / already
// tamed. Will save and HP are read-only K2 queries through their pinned stock handlers only (CONSOLE04
// pins: 492 GetWillSavingThrow 0x68ab60, 49/50 Get(Current|Max)HitPoints 0x67e810), else shown as unknown.
namespace t13n {
enum Outcome : int {
    None = 0,
    Resisted = 1,
    Immune = 2,
    Cap = 3,
    Unsafe = 4,
    NotReady = 5,
    NotLeader = 6,
    Tamed = 16,
    Already = 17
};
struct Report {
    uint32_t seq = 0, target = 0;
    int outcome = None, dc = -1, will = -1, fails = 0, hp = 0, hp_max = 0;
};
struct Watch {
    bool active = false, was_member = false, first = true;
    uint32_t target = 0, spell = 0;
    uint64_t until = 0, next = 0;
};
inline bool feedback = true,
            weardown = true; // [kja] beast_tame_feedback / beast_tame_weardown (tame_feedback_TAME13N_v001.inl)
inline Report report;
inline Watch watch;
}
inline bool member(uint32_t id) {
    if (kja_su02_allies::member(id)) return true;
    if (kja_mindtrick_native::member(id))
        return true; /* A turned enemy is a temporary ally, independent of beast_tame */
    if (!enabled) return false;
    for (unsigned i = 0; i < count; ++i)
        if (beasts[i] == id) return true;
    return false;
}
inline bool local(const tn::Vm& v, uint32_t id, int index, int& out) {
    const int depth = tn::depth(v);
    bool ok = false;
    __try {
        ok = tn::push_int(v, index) && tn::push_object(v, id) && tn::run(v, 681, 2) >= 0 &&
             reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &out) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok;
}
inline bool set_local(const tn::Vm& v, uint32_t id, int index, int value) {
    if (index < 0 || index > 31 || value < 0 || value > 127) return false;
    const int depth = tn::depth(v);
    bool ok = false;
    __try {
        ok = tn::push_int(v, value) && tn::push_int(v, index) && tn::push_object(v, id) && tn::run(v, 682, 3) >= 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok;
}
inline bool number(const tn::Vm& v, const char* name, int& out, bool write = false) {
    char b[33];
    tn::ExoStr s{};
    tn::copy_name(b, name, s);
    const int depth = tn::depth(v);
    bool ok = false;
    __try {
        ok = (!write || tn::push_int(v, out)) && tn::push_string(v, &s) &&
             tn::run(v, write ? 581 : 580, write ? 2 : 1) >= 0;
        if (ok && !write) ok = reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &out) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok;
}
inline bool run_sync(const tn::Vm& v, uint32_t player) {
    char b[] = "kja_tm_sync";
    tn::ExoStr s{b, 11};
    __try {
        reinterpret_cast<int(__thiscall*)(uintptr_t, tn::ExoStr*, uint32_t, int)>(0x6fd8d0)(v.vm, &s, player, 1);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Arm on an accepted player cast of a Beast Tame row (root, game thread).
inline bool t13n_arm(uint32_t target, uint32_t spell) {
    if (!enabled || !t13n::feedback || !target || target == 0x7f000000u) return false;
    auto& w = t13n::watch;
    w = t13n::Watch{};
    w.active = true;
    w.target = target;
    w.spell = spell;
    w.was_member = member(target);
    w.until = GetTickCount64() + 6000;
    return true;
}
inline bool t13n_due(uint64_t now) {
    return t13n::watch.active && now >= t13n::watch.next;
}
inline bool t13n_query(const tn::Vm& v, int cmd, uint32_t id, int& out) {
    const int depth = tn::depth(v);
    bool ok = false;
    __try {
        ok = tn::push_object(v, id) && tn::run(v, cmd, 1) >= 0 &&
             reinterpret_cast<int(__thiscall*)(uintptr_t, int*)>(0x6fd9a0)(v.vm, &out) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    tn::restore(v, depth);
    return ok;
}
inline void t13n_publish(int outcome, int dc, int will, int fails, int hp, int hp_max) {
    auto& r = t13n::report;
    r.target = t13n::watch.target;
    r.outcome = outcome;
    r.dc = dc;
    r.will = will;
    r.fails = fails;
    r.hp = hp;
    r.hp_max = hp_max;
    ++r.seq;
    t13n::watch.active = false;
}
// Exact-EXE-gated idle game thread, from refresh after its handler gate; 100 ms cadence while a watch is armed.
inline void t13n_poll(const tn::Vm& v, uint64_t now, const uintptr_t* handlers) {
    auto& w = t13n::watch;
    w.next = now + 100;
    const bool first = w.first;
    w.first = false;
    __try {
        const uint32_t id = w.target;
        const uintptr_t srv = kja_cb_native::server();
        int m = 0;
        if (!srv || !kja_cb_native::creature(srv, id) || !local(v, id, 28, m)) {
            if (now >= w.until) {
                w.active = false;
                if (logf) logf("TAME13N watch expired target=%08x reason=unreadable", id);
            }
            return;
        }
        if (kja_tame::marked(m)) {
            int l = -1, h = -1, lo = -2, hi = -2;
            if (local(v, id, 29, l) && local(v, id, 24, h) && number(v, "KJA_TM_ELO", lo) &&
                number(v, "KJA_TM_EHI", hi) && l == lo && h == hi) {
                t13n_publish(w.was_member || first ? t13n::Already : t13n::Tamed, -1, -1, 0, 0, 0);
                return;
            }
        } else {
            int rec = 0;
            if (local(v, id, 29, rec) && rec > 0 && rec <= 127 && (rec & 7)) {
                int dc = -1, will = -1, hp = 0, hpm = 0;
                if (!local(v, id, 24, dc)) dc = -1;
                if (handlers[492] != 0x68ab60 || !t13n_query(v, 492, id, will)) will = -1;
                if (handlers[49] != 0x67e810 || handlers[50] != 0x67e810 || !t13n_query(v, 49, id, hp) ||
                    !t13n_query(v, 50, id, hpm)) {
                    hp = 0;
                    hpm = 0;
                }
                set_local(v, id, 29, rec & ~7); // consumed: the epoch/fails record stays
                t13n_publish(rec & 7, dc, will, (rec >> 3) & 3, hp, hpm);
                return;
            }
        }
        if (now >= w.until) {
            w.active = false;
            if (logf)
                logf(
                    "TAME13N watch expired target=%08x reason=no_result_6s (cast interrupted, or not a living beast: kja_tm_cast v003 reports on beasts only)",
                    id);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        w.active = false;
        if (logf) logf("TAME13N result read fault: watch dropped");
    }
}
inline void configure(const wchar_t* patches, void (*log)(const char*, ...)) {
    logf = log;
    wchar_t p[MAX_PATH]{};
    swprintf_s(p, L"%s\\..\\patch_config.toml", patches);
    std::ifstream f(p);
    const std::string t((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    enabled = f.good() || f.eof() ? kja_tame::enabled(t) : false;
    if (log) log("TAME01 configured beast_tame=%d cap=2 plot/mind-immune beasts refused", int(enabled));
}
// Exact-EXE-gated idle game thread only. POD SEH body; all dereferences are native read primitives already used by
// CB01.
inline void refresh_raw(const tn::Vm& v, uint32_t player, uint32_t ar, bool (*owns)(uint32_t)) {
    __try {
        const uintptr_t srv = kja_cb_native::server(), a = srv ? kja_cb_native::creature(srv, player) : 0;
        const uintptr_t ap = a ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x5453c0)(a) : 0;
        if (!ap) return;
        const uintptr_t ids = kja_cb_native::field<uintptr_t>(ap, 0x194);
        const int n = kja_cb_native::field<int>(ap, 0x198);
        if (n < 0 || n > 65536 || (!ids && n)) return;
        // Clear saved ownership bits before the script decides whether native AI may act.
        for (int i = 0; i < n; ++i) {
            const uint32_t id = kja_cb_native::field<uint32_t>(ids, unsigned(i) * 4);
            if (!kja_cb_native::creature(srv, id)) continue;
            int m = 0;
            if (!local(v, id, 28, m) || !kja_tame::marked(m)) continue;
            const int want = kja_tame::marker(kja_tame::original(m), enabled && owns && owns(id));
            if (want != m) set_local(v, id, 28, want);
        }
        int on = enabled ? (t13n::weardown ? 1 : 3) : 0;
        if (!number(v, "KJA_TAME_ON", on, true) || !run_sync(v, player)) return;
        int lo = -1, hi = -1;
        if (!number(v, "KJA_TM_ELO", lo) || !number(v, "KJA_TM_EHI", hi)) return;
        count = 0;
        for (int i = 0; i < n && count < kja_tame::MaxBeasts; ++i) {
            const uint32_t id = kja_cb_native::field<uint32_t>(ids, unsigned(i) * 4);
            const uintptr_t c = kja_cb_native::creature(srv, id);
            if (!c || kja_cb_native::hp(c) <= 0) continue;
            int m = 0, l = -1, h = -1;
            if (local(v, id, 28, m) && kja_tame::marked(m) && local(v, id, 29, l) && local(v, id, 24, h) && l == lo &&
                h == hi)
                beasts[count++] = id;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        count = 0;
        if (logf) logf("TAME01 refresh fault: ally cache dropped");
    }
}
inline void refresh(uint32_t player, uint32_t ar, bool loading, bool paused, bool (*owns)(uint32_t)) {
    if (loading || ar != area) {
        count = 0;
        area = ar;
        next = 0;
        t13n::watch.active = false;
    } // A watch never crosses an area/load
    if (loading || paused || player == 0x7f000000u || !ar) return;
    const uint64_t now = GetTickCount64();
    const bool report13n = t13n_due(now);
    if (now < next && !report13n) return;
    tn::Vm v{};
    if (tn::open(v) != tn::Open::ok) return;
    const auto handlers = reinterpret_cast<const uintptr_t*>(v.table);
    if (handlers[681] != 0x682e10 || handlers[682] != 0x692240 || handlers[580] != 0x67db70 ||
        handlers[581] != 0x691750) {
        count = 0;
        return; // no dispatch through a foreign/unknown handler
    }
    if (report13n) t13n_poll(v, now, handlers); // Beast Tame result watch
    if (now < next) return;
    next = now + 500;
    refresh_raw(v, player, ar, owns);
}
}
