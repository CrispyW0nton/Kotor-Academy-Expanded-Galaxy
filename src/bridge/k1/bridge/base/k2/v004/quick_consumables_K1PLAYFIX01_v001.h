#pragma once

#include <windows.h>
#include <cstdint>
#include <cstring>
#include "items_native_IT01_v002.h"
#include "playfix_policy_v001.h"

namespace kja_playfix_quick {
using kja_item_native::field;
using ExecuteSelf = void (__thiscall*)(uintptr_t, int, int);
inline DWORD game_thread = 0;
inline bool enabled = false;
inline bool faulted = false;
inline void (*diag)(const char*, ...) = nullptr;

inline void finish(uintptr_t main) {
    if (!enabled || faulted || !main || GetCurrentThreadId() != game_thread) return;
    __try {
        if (field<int>(main, 0x15230) != 1 || field<int>(main, 0x15234) != -1) return;
        const uint32_t client_item = field<uint32_t>(main, 0x15238);
        const uint32_t server_item = client_item & 0x3fffffff;
        const auto server = kja_item_native::server();
        const auto item = server && client_item != 0x7f000000
            ? kja_item_native::resolve(server, server_item, true) : 0;
        if (!kja_playfix::quick_consumable(kja_item_native::item_type(item))) return;

        const auto app = *reinterpret_cast<const uintptr_t*>(0xa1b4a4);
        const auto client = app ? field<uintptr_t>(app, 4) : 0;
        using View = uintptr_t (__thiscall*)(uintptr_t);
        if (!client) return;
        const auto gui = reinterpret_cast<View>(0x0073f750)(client);
        if (!gui || field<uintptr_t>(gui, 0x98) != main) return;
        const auto party = reinterpret_cast<View>(0x0073fb90)(client);
        const auto leader = party ? reinterpret_cast<View>(0x007e5d80)(party) : 0;
        if (!leader) return;

        // Complete the fresh native request synchronously. Party slot zero is
        // the controlled member. Native restrictions and item costing still run.
        field<int>(main, 0x15234) = 0;
        using Apply = void (__thiscall*)(uintptr_t, uint32_t, int);
        reinterpret_cast<Apply>(0x0077c780)(leader, client_item | 0x40000000u, 0);
        if (field<int>(main, 0x15230) != 0)
            reinterpret_cast<void (__thiscall*)(uintptr_t)>(0x00754e20)(main);
        if (diag) diag("K1PLAYFIX01 quick-self item=%08x controlled=%08x",
                       server_item, field<uint32_t>(leader, 4));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        if (diag) diag("K1PLAYFIX01 quick-self fault; stock targeting restored for later presses");
    }
}

inline void __fastcall classic_quick(uintptr_t main, void*, int group, int from_key) {
    reinterpret_cast<ExecuteSelf>(0x00751750)(main, group, from_key);
    if (from_key == 1) finish(main);
}

struct CallSite { uintptr_t address; uint8_t bytes[5]; };
inline constexpr CallSite calls[] = {
    {0x007b26b9, {0xe8, 0x92, 0xf0, 0xf9, 0xff}},
    {0x007b2752, {0xe8, 0xf9, 0xef, 0xf9, 0xff}},
    {0x007b27eb, {0xe8, 0x60, 0xef, 0xf9, 0xff}},
    {0x007b2885, {0xe8, 0xc6, 0xee, 0xf9, 0xff}},
};

inline bool install(DWORD thread, void (*log)(const char*, ...)) {
    if (enabled) return true;
    if (thread != GetCurrentThreadId() ||
        reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) != 0x00400000) return false;
    for (const auto& site : calls) {
        const auto code = reinterpret_cast<const void*>(site.address);
        if (std::memcmp(code, site.bytes, sizeof site.bytes) != 0) return false;
    }
    // The four CALLs are on one page and execute on this game thread.
    auto* page = reinterpret_cast<void*>(0x007b2000);
    DWORD old = 0;
    if (!VirtualProtect(page, 0x1000, PAGE_EXECUTE_READWRITE, &old)) return false;
    game_thread = thread;
    diag = log;
    for (const auto& site : calls) {
        const uint32_t displacement = static_cast<uint32_t>(
            reinterpret_cast<uintptr_t>(&classic_quick) - (site.address + 5));
        std::memcpy(reinterpret_cast<void*>(site.address + 1), &displacement, sizeof displacement);
    }
    const bool flushed = FlushInstructionCache(GetCurrentProcess(), page, 0x1000) != FALSE;
    if (!flushed) {
        for (const auto& site : calls)
            std::memcpy(reinterpret_cast<void*>(site.address), site.bytes, sizeof site.bytes);
        FlushInstructionCache(GetCurrentProcess(), page, 0x1000);
    }
    DWORD ignored = 0;
    const bool restored = VirtualProtect(page, 0x1000, old, &ignored) != FALSE;
    enabled = flushed && restored;
    return enabled;
}

}
