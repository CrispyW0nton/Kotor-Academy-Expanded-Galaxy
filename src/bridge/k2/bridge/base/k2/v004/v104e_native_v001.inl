#include "v104e_policy_v001.h"

namespace kja_v104e_native {
using AutoPause = void(__thiscall*)(uintptr_t, uint32_t, uint8_t);
using Tutorial = uint32_t(__thiscall*)(uintptr_t, uint8_t, uint32_t, uint32_t, uint32_t);
using Options = uintptr_t(__thiscall*)(uintptr_t);
using Seen = uint32_t(__thiscall*)(uintptr_t, uint8_t);
using MarkSeen = void(__thiscall*)(uintptr_t, uint8_t, int);
using Live = bool(*)();
using Log = void(*)(const char*, ...);

inline AutoPause stock_autopause = nullptr;
inline Tutorial stock_tutorial = nullptr;
inline Live live_owner = nullptr;
inline Log note = nullptr;
inline DWORD thread = 0;
inline bool enabled = false;
inline unsigned logged_autopauses = 0;
inline void (*party_down_observer)() = nullptr;

inline bool live() {
    return enabled && GetCurrentThreadId() == thread && live_owner();
}

inline void __fastcall autopause(uintptr_t client_internal, void*, uint32_t on, uint8_t reason) {
    if (kja_v104e::suppress_autopause(live(), on, reason)) {
        if (reason == 9 && party_down_observer) party_down_observer();
        const unsigned bit = 1u << reason;
        if (!(logged_autopauses & bit)) {
            logged_autopauses |= bit;
            note("V104E AUTOPAUSE suppressed reason=%u owner=JA", unsigned(reason));
        }
        return;
    }
    stock_autopause(client_internal, on, reason);
}

inline bool mark_tutorial(uintptr_t in_game_gui, uint8_t id, bool& already_seen) {
    __try {
        const auto app = *reinterpret_cast<const uintptr_t*>(0x00a1b4a4);
        const auto client = app ? *reinterpret_cast<const uintptr_t*>(app + 4) : 0;
        const auto ci = client ? *reinterpret_cast<const uintptr_t*>(client + 4) : 0;
        if (!ci || !in_game_gui || *reinterpret_cast<const uintptr_t*>(ci + 0x40) != in_game_gui)
            return false;
        const auto options = reinterpret_cast<Options>(0x0072fb00)(client);
        if (!options || !(*reinterpret_cast<const uint32_t*>(options + 0x1c) & 2u))
            return false;
        already_seen = reinterpret_cast<Seen>(0x007cfa10)(in_game_gui, id) != 0;
        if (already_seen) return true;
        reinterpret_cast<MarkSeen>(0x007cfa70)(in_game_gui, id, 1);
        return reinterpret_cast<Seen>(0x007cfa10)(in_game_gui, id) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline uint32_t __fastcall tutorial(uintptr_t in_game_gui, void*, uint8_t id,
                                    uint32_t target, uint32_t item, uint32_t flags) {
    if (kja_v104e::suppress_tutorial(live(), id)) {
        bool already_seen = false;
        if (mark_tutorial(in_game_gui, id, already_seen)) {
            if (!already_seen) note("V104E TUTORIAL suppressed id=%u shown=1 owner=JA", unsigned(id));
            return already_seen ? 0u : 1u;
        }
    }
    return stock_tutorial(in_game_gui, id, target, item, flags);
}

inline bool install(DWORD game_thread, Live owner, Log log) {
    // The bridge has already passed the existing hosted-EXE gate. Both
    // prefixes contain whole nonrelative instructions from Steam 817494.
    using kja_headtex_native::HookSite;
    using kja_headtex_native::make_trampoline;
    using kja_headtex_native::relative_jump;
    using kja_intfix03::bytes;
    using kja_intfix03::write_site;
    HookSite auto_site{0x0079e420, 6, {0x55,0x8b,0xec,0x83,0xec,0x0c}, {}};
    HookSite tutorial_site{0x007cfb10, 6, {0x55,0x8b,0xec,0x83,0xec,0x14}, {}};
    constexpr uint8_t helper[] = {0x55,0x8b,0xec,0x83,0xec,0x08,0x89,0x4d,0xf8};
    if (!game_thread || !owner || !log ||
        !bytes(auto_site.address, auto_site.before, auto_site.size) ||
        !bytes(tutorial_site.address, tutorial_site.before, tutorial_site.size) ||
        !bytes(0x0072fb00, helper, sizeof helper) ||
        !bytes(0x007cfa10, helper, sizeof helper) ||
        !bytes(0x007cfa70, helper, sizeof helper)) return false;

    auto* auto_thunk = make_trampoline(auto_site);
    auto* tutorial_thunk = make_trampoline(tutorial_site);
    if (!auto_thunk || !tutorial_thunk) {
        if (auto_thunk) VirtualFree(auto_thunk, 0, MEM_RELEASE);
        if (tutorial_thunk) VirtualFree(tutorial_thunk, 0, MEM_RELEASE);
        return false;
    }
    stock_autopause = reinterpret_cast<AutoPause>(auto_thunk);
    stock_tutorial = reinterpret_cast<Tutorial>(tutorial_thunk);
    relative_jump(auto_site.after, 0xe9, auto_site.address, reinterpret_cast<uintptr_t>(&autopause));
    relative_jump(tutorial_site.after, 0xe9, tutorial_site.address, reinterpret_cast<uintptr_t>(&tutorial));
    auto_site.after[5] = tutorial_site.after[5] = 0x90;
    if (!write_site(auto_site, false) || !write_site(tutorial_site, false)) {
        // Keep both forwarding thunks callable if either rollback fails.
        const bool auto_restored = write_site(auto_site, true);
        const bool tutorial_restored = write_site(tutorial_site, true);
        log("V104E hooks rollback autopause=%d tutorial=%d", int(auto_restored), int(tutorial_restored));
        return false;
    }
    thread = game_thread;
    live_owner = owner;
    note = log;
    enabled = true;
    return true;
}
}
