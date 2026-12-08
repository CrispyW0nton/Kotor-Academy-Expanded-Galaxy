//  SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "sblive02_qualification_v001.h"
#include <windows.h>
#include <intrin.h>
#include <cstring>

namespace sblive02 {

using Log = void (*)(const char*, ...);
inline Qualification qualification{};
inline Log reporter = nullptr;
inline DWORD ownerThread = 0;
inline const char* campaign = nullptr;
inline unsigned serial = 0;
inline constexpr unsigned traceLimit = 256;

inline constexpr char exactSha[] = "306f3cf9c45b8d9a086afe10964a3512fc202477d7f8398511b297550990ae51";
inline constexpr uintptr_t vmSite = 0x006fd8d0;
inline constexpr uintptr_t galaxyCall = 0x008981fe;
inline constexpr uintptr_t dialogueCall = 0x006c80df;
// Observe the same six whole instructions as before. Also qualify the unmoved tail required by the other RunScript
// consumers.
inline constexpr size_t vmStolen = 6;
inline constexpr size_t vmGatewaySize = vmStolen + 5;
inline constexpr unsigned char vmBefore[] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08, 0x89, 0x4d, 0xf8, 0x83, 0x7d, 0x08};
inline constexpr unsigned char galaxyBefore[] = {0xe8, 0xcd, 0x56, 0xe6, 0xff};
inline constexpr unsigned char dialogueBefore[] = {0xe8, 0xec, 0x57, 0x03, 0x00};
inline void* resume = nullptr;
inline bool ownsVmEntry = false;
inline bool tracing = false;
using HeldAction = void (*)(uintptr_t, uintptr_t, const uintptr_t*);
inline HeldAction heldAction = nullptr;

inline bool canLog() {
    return tracing && reporter && GetCurrentThreadId() == ownerThread && serial < traceLimit;
}

// Only offer ASCII resource names to the logger. No save names, paths or pointers.
inline bool resref(uintptr_t engineString, char (&name)[17]) {
    if (!engineString) return false;
    const auto data = *reinterpret_cast<const char* const*>(engineString);
    if (!data) return false;
    for (unsigned i = 0; i < 17; ++i) {
        const char c = data[i];
        if (!c) return i != 0;
        if (i == 16) return false;
        if (c >= 'A' && c <= 'Z')
            name[i] = static_cast<char>(c - 'A' + 'a');
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')
            name[i] = c;
        else
            return false;
    }
    return false;
}

inline bool trackedScript(const char* name) {
    constexpr const char* list[] = {"k_sup_galaxymap", "k_ren_taris03", "k_ren_turret",    "k_pebo_hawkhit",
                                    "k_ren_starland",  "a_next_scene",  "a_003playpermov", "a_leave_107per",
                                    "a_load005ebo",    "a_to_421dxn",   "a_to851",         "a_settelosescape"};
    for (const char* tracked : list)
        if (std::strcmp(name, tracked) == 0) return true;
    return false;
}

inline void __cdecl beforeVm(uintptr_t vm, uintptr_t callerFrame, const uintptr_t* args) {
    const bool observing = canLog();
    const auto action = GetCurrentThreadId() == ownerThread ? heldAction : nullptr;
    if (!observing && !action) return;
    alignas(16) unsigned char fp[512];
    _fxsave(fp);
    if (action) action(vm, callerFrame, args);
    if (observing) __try {
            char name[17]{};
            if (resref(args[1], name) && trackedScript(name)) {
                const auto caller = args[0];
                if (caller == galaxyCall + sizeof(galaxyBefore) && args[2] == 0x7f000000 && args[3] == 0 &&
                    std::strcmp(name, "k_sup_galaxymap") == 0) {
                    const auto map = *reinterpret_cast<const uintptr_t*>(callerFrame - 0x80);
                    const int current = *reinterpret_cast<const int*>(map + 0x28d4);
                    const int selected = *reinterpret_cast<const int*>(callerFrame - 0x38);
                    reporter("SBLIVE02 map host=%s seq=%u caller=008981fe script=%s from=%d to=%d object=%08x mode=%u",
                             campaign, ++serial, name, current, selected, static_cast<unsigned>(args[2]),
                             static_cast<unsigned>(args[3]));
                } else if (caller == dialogueCall + sizeof(dialogueBefore)) {
                    const auto param = *reinterpret_cast<const int*>(vm);
                    reporter("SBLIVE02 dialogue host=%s seq=%u caller=006c80df script=%s object=%08x param1=%d",
                             campaign, ++serial, name, static_cast<unsigned>(args[2]), param);
                } else {
                    reporter("SBLIVE02 script host=%s seq=%u return=%08x script=%s object=%08x mode=%u", campaign,
                             ++serial, static_cast<unsigned>(caller), name, static_cast<unsigned>(args[2]),
                             static_cast<unsigned>(args[3]));
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            tracing = false;
        }
    _fxrstor(fp);
}

// Same saved-register convention as VERT02. Restore the native entry stack, execute the whole stolen instructions and
// tail-jump to the untouched body.
inline __declspec(naked) void vmEntry() {
    // clang-format off
    __asm {
        pushfd
        pushad
        lea eax,[esp+36]
        mov edx,[esp+8]
        mov ecx,[esp+24]
        push eax
        push edx
        push ecx
        call beforeVm
        add esp,12
        popad
        popfd
        jmp dword ptr [resume]
    }
    // clang-format on
}

inline bool matchesBytes(uintptr_t address, const unsigned char* bytes, size_t size) {
    return std::memcmp(reinterpret_cast<const void*>(address), bytes, size) == 0;
}

inline void emitJump(unsigned char* code, uintptr_t source, uintptr_t target) {
    code[0] = 0xe9;
    const auto displacement = static_cast<std::uint32_t>(target - (source + 5));
    std::memcpy(code + 1, &displacement, sizeof(displacement));
}

inline bool matchesOwnedVmImage(const unsigned char* entry, const unsigned char* gateway, uintptr_t gatewayAddress,
                                uintptr_t observerAddress) {
    unsigned char expectedEntry[sizeof(vmBefore)]{};
    std::memcpy(expectedEntry, vmBefore, sizeof(expectedEntry));
    std::memset(expectedEntry, 0x90, vmStolen);
    emitJump(expectedEntry, vmSite, observerAddress);

    unsigned char expectedGateway[vmGatewaySize]{};
    std::memcpy(expectedGateway, vmBefore, vmStolen);
    emitJump(expectedGateway + vmStolen, gatewayAddress + vmStolen, vmSite + vmStolen);
    return std::memcmp(entry, expectedEntry, sizeof(expectedEntry)) == 0 &&
           std::memcmp(gateway, expectedGateway, sizeof(expectedGateway)) == 0;
}

// Owner certificate for code that already requires the exact original RunScript bytes. Keep the stock pin and verify
// the complete current entry and gateway.
inline bool acceptsVmPin(uintptr_t address, const void* expected, size_t size) {
    if (address != vmSite || !ownsVmEntry || !resume || GetCurrentThreadId() != ownerThread || size < vmStolen ||
        size > sizeof(vmBefore) || std::memcmp(expected, vmBefore, size) != 0)
        return false;
    return matchesOwnedVmImage(reinterpret_cast<const unsigned char*>(vmSite),
                               static_cast<const unsigned char*>(resume), reinterpret_cast<uintptr_t>(resume),
                               reinterpret_cast<uintptr_t>(&vmEntry));
}

inline bool install() {
    if (GetModuleHandleW(nullptr) != reinterpret_cast<HMODULE>(0x00400000) ||
        !matchesBytes(galaxyCall, galaxyBefore, sizeof(galaxyBefore)) ||
        !matchesBytes(dialogueCall, dialogueBefore, sizeof(dialogueBefore)) ||
        !matchesBytes(vmSite, vmBefore, sizeof(vmBefore)))
        return false;

    constexpr size_t length = vmStolen;
    constexpr size_t gatewaySize = vmGatewaySize;
    auto* gateway =
        static_cast<unsigned char*>(VirtualAlloc(nullptr, gatewaySize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!gateway) return false;
    std::memcpy(gateway, vmBefore, length);
    emitJump(gateway + length, reinterpret_cast<uintptr_t>(gateway + length), vmSite + length);
    DWORD old = 0;
    if (!VirtualProtect(gateway, gatewaySize, PAGE_EXECUTE_READ, &old) ||
        !FlushInstructionCache(GetCurrentProcess(), gateway, gatewaySize)) {
        VirtualFree(gateway, 0, MEM_RELEASE);
        return false;
    }
    auto* entry = reinterpret_cast<void*>(vmSite);
    if (!VirtualProtect(entry, length, PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(gateway, 0, MEM_RELEASE);
        return false;
    }

    resume = gateway;
    unsigned char patch[length]{};
    std::memset(patch, 0x90, length);
    emitJump(patch, vmSite, reinterpret_cast<uintptr_t>(&vmEntry));
    std::memcpy(entry, patch, length);
    const HANDLE process = GetCurrentProcess();
    const bool flushed = FlushInstructionCache(process, entry, length) != FALSE;
    if (!flushed) {
        std::memcpy(entry, vmBefore, length);
        if (!FlushInstructionCache(process, entry, length))
            reporter("SBLIVE02 trace rollback_unverified stop_playtest=1");
    }
    DWORD ignored = 0;
    const bool protectedAgain = VirtualProtect(entry, length, old, &ignored) != FALSE;
    if (!protectedAgain) reporter("SBLIVE02 trace protection_restore_failed stop_playtest=1");
    ownsVmEntry = flushed && protectedAgain;
    return ownsVmEntry;
}

inline void observeSaveLoad(unsigned site, const std::uint32_t* args) {
    if (!canLog()) return;
    __try {
        if (site == 0)
            reporter("SBLIVE02 save_request host=%s seq=%u slot=%u", campaign, ++serial, args[0]);
        else if (site == 2)
            reporter("SBLIVE02 transition_save host=%s seq=%u", campaign, ++serial);
        else if (site == 3)
            reporter("SBLIVE02 load_entry host=%s seq=%u", campaign, ++serial);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        tracing = false;
    }
}

inline void configure(const wchar_t* ini, const char* measuredSha, DWORD thread, bool k1, Log log,
                      HeldAction action = nullptr) {
    if (!log || GetCurrentThreadId() != thread || !measuredSha || std::strcmp(measuredSha, exactSha) != 0) return;
    reporter = log;
    ownerThread = thread;
    campaign = k1 ? "k1" : "k2";
    qualification.hold = GetPrivateProfileIntW(L"kja", L"sblive02_hold", 1, ini) != 0;
    constexpr const wchar_t* keys[] = {L"sblive02_travel_k1",      L"sblive02_travel_k2", L"sblive02_taris",
                                       L"sblive02_peragus",        L"sblive02_dxun",      L"sblive02_starforge_light",
                                       L"sblive02_starforge_dark", L"sblive02_telos"};
    static_assert(sizeof(keys) / sizeof(keys[0]) == static_cast<unsigned>(Beat::count));
    for (unsigned i = 0; i < static_cast<unsigned>(Beat::count); ++i) {
        const auto beat = static_cast<Beat>(i);
        if (beat == Beat::starForgeLight || beat == Beat::starForgeDark) continue;
        if (GetPrivateProfileIntW(L"kja", keys[i], 0, ini) == 1) qualification.flags |= bit(static_cast<Beat>(i));
    }
    const bool requested = GetPrivateProfileIntW(L"kja", L"sblive02_trace", 0, ini) == 1;
    const bool installed = (requested || action) && install();
    tracing = requested && installed;
    heldAction = installed ? action : nullptr;
    log("SBLIVE02 trace host=%s requested=%d installed=%d hold=%d flags=%02x", campaign, int(requested), int(tracing),
        int(qualification.hold), qualification.flags);
}

} // namespace sblive02
