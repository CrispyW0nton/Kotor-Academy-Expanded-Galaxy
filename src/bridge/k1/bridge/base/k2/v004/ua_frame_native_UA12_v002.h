#pragma once
#include "ua_frame_record_UA12_v002.h"
#include <windows.h>
namespace kja_ua_frame {
extern "C" {
__declspec(dllexport) Record KjaUaFrameV1{};
}
inline volatile LONG configured = 0, latched_faults = 0;
inline bool bound = false;
inline DWORD writer_thread = 0;
inline Record identity{};
inline void configure(DWORD expected_thread) {
    if (!expected_thread || GetCurrentThreadId() != expected_thread) return;
    if (InterlockedCompareExchange(&configured, 1, 0) != 0) return;
    char id[40]{}, profile[24]{};
    const DWORD n = GetEnvironmentVariableA("KJA_UA_RUN_UUID", id, sizeof id);
    const DWORD p = GetEnvironmentVariableA("KJA_UA_PROFILE", profile, sizeof profile);
    FILETIME birth{}, exit{}, kernel{}, user{};
    const uint32_t selected = (p == 15 && !std::strcmp(profile, "plcaa-bootstrap"))    ? 1
                              : (p == 16 && !std::strcmp(profile, "attended-polling")) ? 2
                                                                                       : 0;
    if (n == 36 && uuid_ok(id) && selected && GetProcessTimes(GetCurrentProcess(), &birth, &exit, &kernel, &user)) {
        identity.pid = GetCurrentProcessId();
        identity.created = (uint64_t(birth.dwHighDateTime) << 32) | birth.dwLowDateTime;
        std::memcpy(identity.run_uuid, id, 37);
        identity.profile = selected;
        identity.required = required_for(selected);
        writer_thread = expected_thread;
        bound = true;
    }
    InterlockedExchange(&configured, 2);
}
inline bool active() {
    return InterlockedCompareExchange(&configured, 0, 0) == 2 && bound;
}
inline void publish(Record sample) {
    if (!active()) return;
    if (GetCurrentThreadId() != writer_thread) {
        InterlockedOr(&latched_faults, WrongThread);
        return;
    }
    InterlockedOr(&latched_faults, LONG(sample.fatal));
    sample.fatal = uint32_t(InterlockedCompareExchange(&latched_faults, 0, 0));
    sample.pid = identity.pid;
    sample.created = identity.created;
    sample.profile = identity.profile;
    sample.required = identity.required;
    std::memcpy(sample.run_uuid, identity.run_uuid, sizeof sample.run_uuid);
    sample.phase = phase(sample);
    auto& r = KjaUaFrameV1;
    InterlockedIncrement(reinterpret_cast<volatile LONG*>(&r.seq));
    MemoryBarrier();
    // Preserve the odd sequence throughout the payload copy. Immutable format prefix is supplied by the static exported
    // object, not a game pointer.
    std::memcpy(reinterpret_cast<char*>(&r) + 16, reinterpret_cast<const char*>(&sample) + 16, sizeof r - 16);
    MemoryBarrier();
    InterlockedIncrement(reinterpret_cast<volatile LONG*>(&r.seq));
}
}
