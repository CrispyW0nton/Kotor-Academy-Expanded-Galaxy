//  SPDX-License-Identifier: GPL-2.0-only
//  DLGNULL355: the conversation code (CGuiInGame::UpdateConversationAnimations, RestorePreviousParticipantAnimations,
//  RestorePreviousSpeakerListenerAnimations) calls the model of a speaker or listener without asking whether it has one. An invisible
// talker whose model is not loaded closes the game. Same call, only with the missing check.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace kja_dlgnull {

inline const char* reason = "not_run";

// At every site ecx holds the model and one argument is on the stack; the result is not used.
inline __declspec(naked) void modelCall() {
    // clang-format off
    __asm {
        test ecx,ecx
        jz none
        mov edx,[ecx]
        mov eax,[edx+0x70]
        jmp eax
    none:
        xor eax,eax
        ret 4
    }
    // clang-format on
}

struct Site {
    uintptr_t at;
    unsigned char size;
    unsigned char bytes[9];
};

inline bool install() {
    static constexpr Site sites[] = {
#define KJA_A(x) {x, 7, {0x8b, 0x12, 0x8b, 0x42, 0x70, 0xff, 0xd0, 0, 0}}
#define KJA_B(x) {x, 9, {0x8b, 0x11, 0x8b, 0xc8, 0x8b, 0x42, 0x70, 0xff, 0xd0}}
#define KJA_C(x) {x, 7, {0x8b, 0x10, 0x8b, 0x42, 0x70, 0xff, 0xd0, 0, 0}}
        KJA_A(0x7c856b), KJA_A(0x7c8711), KJA_A(0x7c88be), KJA_A(0x7c8953), KJA_A(0x7c8a7d),
        KJA_A(0x7c8b12), KJA_A(0x7c9084), KJA_A(0x7c9246), KJA_B(0x7c878d), KJA_B(0x7c8cf2),
        KJA_B(0x7c8ea0), KJA_B(0x7c8f1e), KJA_C(0x7c8da1), KJA_C(0x7c938a), KJA_A(0x7c94cd),
        KJA_B(0x7c9543), KJA_A(0x7c9653), KJA_A(0x7c96d3), KJA_A(0x7c97c3), KJA_A(0x7c9843),
#undef KJA_A
#undef KJA_B
#undef KJA_C
    };
    for (const auto& s : sites)
        if (std::memcmp(reinterpret_cast<const void*>(s.at), s.bytes, s.size)) {
            reason = "bytes";
            return false;
        }
    DWORD before{};
    auto* const page = reinterpret_cast<void*>(uintptr_t(0x7c8000));
    if (!VirtualProtect(page, 0x2000, PAGE_EXECUTE_READWRITE, &before)) {
        reason = "protect";
        return false;
    }
    for (const auto& s : sites) {
        unsigned char code[9];
        std::memset(code, 0x90, sizeof code);
        code[0] = 0xe8;
        const auto rel = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&modelCall) - (s.at + 5));
        std::memcpy(code + 1, &rel, 4);
        std::memcpy(reinterpret_cast<void*>(s.at), code, s.size);
    }
    DWORD ignored{};
    VirtualProtect(page, 0x2000, before, &ignored);
    FlushInstructionCache(GetCurrentProcess(), page, 0x2000);
    reason = "on";
    return true;
}

} // namespace kja_dlgnull
