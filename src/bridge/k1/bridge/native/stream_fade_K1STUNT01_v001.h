#pragma once

#include <windows.h>
#include <cstdint>
#include <cstring>

namespace kja_stunt_fade {

constexpr uintptr_t call_va = 0x0070dfaa;
constexpr uintptr_t is_playing_va = 0x0070daa0;
constexpr uintptr_t manager_offset = 0x24;
constexpr uint8_t original_call[] = {0xe8, 0xf1, 0xfa, 0xff, 0xff};
using Playing = int(__thiscall*)(void*);
using Logger = void(*)(const char*, ...);

inline Logger report = nullptr;
inline volatile LONG rejected = 0;

inline bool aligned(uintptr_t address) {
    return address != 0 && address % alignof(uintptr_t) == 0;
}

inline const char* invalid_stream(void* stream) {
    const auto address = reinterpret_cast<uintptr_t>(stream);
    if (!aligned(address) || address > UINTPTR_MAX - manager_offset - sizeof(uintptr_t)) {
        return "invalid_stream_pointer";
    }
    uintptr_t manager = 0;
    SIZE_T read = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address + manager_offset),
                           &manager, sizeof(manager), &read) || read != sizeof(manager)) {
        return "unreadable_stream";
    }
    if (!aligned(manager)) return "invalid_sound_manager";
    return nullptr;
}

inline int query(void* stream, Playing stock) {
    if (const char* reason = invalid_stream(stream)) {
        if (report && InterlockedIncrement(&rejected) <= 8) {
            report("K1STUNT01 fade skipped reason=%s", reason);
        }
        return 0;
    }
    return stock(stream);
}

// The replaced call is an x86 thiscall with no stack arguments. ECX contains
// the internal stream. Fastcall consumes ECX and the unused EDX register.
inline int __fastcall checked_is_playing(void* stream, void*) {
    return query(stream, reinterpret_cast<Playing>(is_playing_va));
}

inline const char* replace_call(uint8_t* site, uintptr_t destination) {
    static_assert(sizeof(uintptr_t) == sizeof(uint32_t), "Exact K2 x86 call site");
    if (std::memcmp(site, original_call, sizeof(original_call))) return "refused_preimage";
    uint8_t replacement[sizeof(original_call)] = {0xe8};
    const uint32_t displacement = destination - (reinterpret_cast<uintptr_t>(site) + sizeof(replacement));
    std::memcpy(replacement + 1, &displacement, sizeof(displacement));
    DWORD old = 0;
    if (!VirtualProtect(site, sizeof(replacement), PAGE_EXECUTE_READWRITE, &old)) {
        return "refused_protection";
    }
    DWORD ignored = 0;
    if (std::memcmp(site, original_call, sizeof(original_call))) {
        return VirtualProtect(site, sizeof(replacement), old, &ignored)
            ? "refused_preimage" : "fault_protection";
    }
    std::memcpy(site, replacement, sizeof(replacement));
    const auto process = GetCurrentProcess();
    if (FlushInstructionCache(process, site, sizeof(replacement)) &&
        VirtualProtect(site, sizeof(replacement), old, &ignored)) {
        return "installed";
    }
    std::memcpy(site, original_call, sizeof(original_call));
    const BOOL flushed = FlushInstructionCache(process, site, sizeof(original_call));
    const BOOL restored = VirtualProtect(site, sizeof(original_call), old, &ignored);
    return flushed && restored ? "refused_rolled_back" : "fault_rollback";
}

inline const char* install(Logger logger) {
    report = logger;
    return replace_call(reinterpret_cast<uint8_t*>(call_va),
                        reinterpret_cast<uintptr_t>(&checked_is_playing));
}

} // namespace kja_stunt_fade
