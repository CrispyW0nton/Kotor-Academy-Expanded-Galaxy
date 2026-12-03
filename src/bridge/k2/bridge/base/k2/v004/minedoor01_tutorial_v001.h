#pragma once

#include "interact_native_INT03_v001.h"

#include <cstdint>
#include <cstring>
#include <windows.h>

namespace kja_minedoor01 {

// Tutorial 2 also handles ground mines. Only its lock continuation needs the
// target from OnPlaceTrapAction. The native callback still handles other uses.
constexpr uintptr_t callback_site = 0x898fe4;
constexpr unsigned callback_operand = 3;
constexpr uintptr_t native_callback = 0x899380;
constexpr uintptr_t native_unpause = 0x899180;
constexpr uintptr_t native_send = 0x775600;
constexpr unsigned tutorial_target = 0x9c8;
constexpr unsigned tutorial_item = 0x9cc;

using TutorialCallback = void(__thiscall*)(uintptr_t, int);
using SendItemAction = void(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, const float*);

inline DWORD game_thread = 0;
inline void (*report)(const char*, ...) = nullptr;

inline bool resume_lock(uintptr_t box, bool& handled) {
    using namespace kja_int03;
    const uint32_t target = field<uint32_t>(box, tutorial_target);
    const uint32_t item = field<uint32_t>(box, tutorial_item);
    if (target == none || item == none || client_id(server_id(target)) != target)
        return false;

    Native n;
    if (!native(n) || n.area == none)
        return false;
    const uint32_t id = server_id(target);
    const uintptr_t object = client_object(n, id);
    const Kind kind = kind_of(object);
    if (kind != Kind::door && kind != Kind::placeable)
        return false;

    const uintptr_t server_object = vcast(api.server_object(n.srv, id), slot_server_object);
    float position_xyz[3];
    if (field<uint32_t>(object, 4) != target || !server_object
        || field<uint32_t>(server_object, 0x90) != n.area || !position(object, position_xyz))
        return false;

    handled = true;
    reinterpret_cast<TutorialCallback>(native_unpause)(box, 0);
    // Same packed item action and property index as the non-tutorial branch.
    // Odyssey still resolves the item, validates the actor and queues the mine.
    reinterpret_cast<SendItemAction>(native_send)(n.pc, item, 0, target, position_xyz);
    if (report)
        report("MINEDOOR01 tutorial submitted actor=%08x area=%08x target=%08x item=%08x kind=%s",
               n.pid, n.area, id, item, kind_name(kind));
    return true;
}

inline void __fastcall finish(uintptr_t box, uintptr_t, int result) {
    bool handled = false;
    if (box && GetCurrentThreadId() == game_thread) {
        __try {
            if (resume_lock(box, handled))
                return;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            if (report)
                report("MINEDOOR01 tutorial fault handled=%d", int(handled));
            if (handled)
                return;
        }
    }
    reinterpret_cast<TutorialCallback>(native_callback)(box, result);
}

inline const char* install(DWORD thread, void (*log)(const char*, ...)) {
    static_assert(sizeof(uintptr_t) == 4, "MINEDOOR01 requires the 32-bit K2 host");
    // The bridge registrar has already checked the exact executable and image base.
    // Bind the complete tutorial-2 callback registration and each native callee.
    constexpr unsigned char entry[] = {0x6a,0x00,0x68,0x80,0x93,0x89,0x00,0x8b,0x55,0xfc,
                                       0x52,0x8b,0x4d,0xfc,0xe8,0x39,0x3a,0xec,0xff};
    constexpr unsigned char callback[] = {0x55,0x8b,0xec,0x83,0xec,0x0c,0x89,0x4d};
    constexpr unsigned char unpause[] = {0x55,0x8b,0xec,0x83,0xec,0x08,0x89,0x4d};
    constexpr unsigned char send[] = {0x55,0x8b,0xec,0x83,0xec,0x14,0x89,0x4d};
    constexpr unsigned char lock_route[] = {0xe8,0x54,0xdd,0xef,0xff,0x85,0xc0,0x75,0x22};
    auto* site = reinterpret_cast<unsigned char*>(callback_site);
    __try {
        if (GetCurrentThreadId() != thread || std::memcmp(site, entry, sizeof entry)
            || std::memcmp(reinterpret_cast<const void*>(native_callback), callback, sizeof callback)
            || std::memcmp(reinterpret_cast<const void*>(native_unpause), unpause, sizeof unpause)
            || std::memcmp(reinterpret_cast<const void*>(native_send), send, sizeof send)
            || std::memcmp(reinterpret_cast<const void*>(0x842cc7), lock_route, sizeof lock_route))
            return "preimage-refused";
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return "preimage-unreadable";
    }

    auto* operand = site + callback_operand;
    DWORD protection = 0;
    if (!VirtualProtect(operand, sizeof(uintptr_t), PAGE_EXECUTE_READWRITE, &protection))
        return "protect-refused";
    game_thread = thread;
    report = log;
    const auto replacement = reinterpret_cast<uintptr_t>(&finish);
    std::memcpy(operand, &replacement, sizeof replacement);
    const bool flushed = FlushInstructionCache(GetCurrentProcess(), operand, sizeof replacement) != FALSE;
    if (!flushed) {
        std::memcpy(operand, entry + callback_operand, sizeof replacement);
        FlushInstructionCache(GetCurrentProcess(), operand, sizeof replacement);
    }
    DWORD ignored = 0;
    if (!VirtualProtect(operand, sizeof replacement, protection, &ignored))
        return flushed ? "installed-protection-restore-failed" : "rollback-protection-restore-failed";
    return flushed ? "installed" : "flush-refused";
}

} // namespace kja_minedoor01
