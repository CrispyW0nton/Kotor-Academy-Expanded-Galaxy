#pragma once
// The native attack GUI emits two different tutorials. Only redirect its row-34 admission.
#include <cstdint>
#include <cstring>
#include <windows.h>

namespace kja_hy244 {
inline constexpr uintptr_t attack_row34 = 0x77ce87;
inline constexpr uintptr_t stock_queue = 0x740a20;
inline constexpr unsigned native_attack_tutorial_row = 34;
inline bool (*owned_lesson)(uint32_t instigator, uint32_t target) = nullptr;
inline void (*report)(const char*, ...) = nullptr;
inline bool installed = false;
inline uint32_t last_tutor = 0;

inline bool defer(unsigned row, uint32_t subject, uint32_t target) {
    return row == native_attack_tutorial_row && subject && target && subject != target && owned_lesson &&
           owned_lesson(subject, target);
}

inline int __fastcall tutorial(uintptr_t client, uintptr_t, uint32_t row, uint32_t instigator, uint32_t target,
                               uint32_t native_extra) {
    if (defer(row, instigator, target)) {
        if (target != last_tutor && report) {
            report("ENCLAVEDEBRIEF244 deferred native attack tutorial row=%u pc=%08x tutor=%08x", row, instigator,
                   target);
        }
        last_tutor = target;
        return 0; // Continue the same original attack action as when no tutorial is queued.
    }
    return reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t, uint32_t, uint32_t, uint32_t)>(stock_queue)(
        client, row, instigator, target, native_extra);
}

inline bool install() {
    if (installed) return true;
    // Includes the exact PUSH 0x22, call target and native TEST/JZ continuation.
    constexpr unsigned char expected[] = {
        0xdc, 0x6a, 0x00, 0x8b, 0x4d, 0xe4, 0x51, 0x8b, 0x55, 0xe0, 0x52, 0x6a, 0x22,
        0x8b, 0x4d, 0xdc, 0xe8, 0x94, 0x3b, 0xfc, 0xff, 0x85, 0xc0, 0x74, 0x05,
    };
    auto* call = reinterpret_cast<unsigned char*>(attack_row34);
    const uint32_t operand = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&tutorial) - (attack_row34 + 5));
    __try {
        if (!owned_lesson || std::memcmp(call - 16, expected, sizeof(expected)) != 0) return false;
        DWORD saved = 0;
        if (!VirtualProtect(call, 5, PAGE_EXECUTE_READWRITE, &saved)) return false;
        std::memcpy(call + 1, &operand, sizeof(operand));
        DWORD ignored = 0;
        if (!VirtualProtect(call, 5, saved, &ignored)) {
            std::memcpy(call + 1, expected + 17, sizeof(operand));
            VirtualProtect(call, 5, saved, &ignored);
            FlushInstructionCache(GetCurrentProcess(), call, 5);
            return false;
        }
        FlushInstructionCache(GetCurrentProcess(), call, 5);
        installed = true;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
