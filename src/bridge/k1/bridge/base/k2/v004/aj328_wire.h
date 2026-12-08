#pragma once
#include "aj328_contract.h"
#include <windows.h>
#include <cstring>
#include <cstdio>

namespace aj328 {
template <class T> struct alignas(8) Slot {
    volatile LONG seq;
    LONG pad;
    T value;
};
struct Shared {
    Slot<Snapshot> host;
    Slot<Echo> peer;
};
static_assert(sizeof(Row) == 44 && sizeof(Snapshot) == 1224 && sizeof(Shared) == 1272, "Ajunta 328 paired ABI");
template <class T> inline bool read(Slot<T>& slot, T& value) {
    LONG seq = InterlockedCompareExchange(&slot.seq, 0, 0);
    if (seq & 1) return false;
    MemoryBarrier();
    std::memcpy(&value, &slot.value, sizeof(value));
    MemoryBarrier();
    return seq == InterlockedCompareExchange(&slot.seq, 0, 0);
}
// Single writer per direction. An interrupted predecessor can leave the sequence odd.
template <class T> inline void publish(Slot<T>& slot, const T& value) {
    LONG start = InterlockedCompareExchange(&slot.seq, 0, 0) | 1;
    InterlockedExchange(&slot.seq, start);
    MemoryBarrier();
    std::memcpy(&slot.value, &value, sizeof(value));
    MemoryBarrier();
    InterlockedExchange(&slot.seq, LONG(uint32_t(start) + 1));
}
struct Channel {
    Shared* data = nullptr;
    HANDLE file = nullptr;
    ULONGLONG next = 0;
    ~Channel() {
        if (data) UnmapViewOfFile(data);
        if (file) CloseHandle(file);
    }
    bool open(bool owner) {
        if (data) return true;
        auto now = GetTickCount64();
        if (now < next) return false;
        next = now + 200;
        char suffix[48]{}, name[150]{};
        DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (n >= sizeof(suffix)) return false;
        for (unsigned i = 0; i < n; ++i) {
            char c = suffix[i];
            if (!(c == '_' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) return false;
        }
#if defined(KJA_LEVELPICK_K1) || defined(KJA_K1_CAMPAIGN)
        const char* campaign = "K1";
#else
        const char* campaign = "K2";
#endif
        std::snprintf(name, sizeof(name), "Local\\EGTEST01_v002.KotorJABridge.Ajunta328.%s.v1%s%s", campaign,
                      n ? "." : "", suffix);
        file = owner ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name)
                     : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!file) return false;
        data = static_cast<Shared*>(MapViewOfFile(file, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
        if (!data) {
            CloseHandle(file);
            file = nullptr;
            return false;
        }
        if (owner) publish(data->host, Snapshot{});
        return true;
    }
};
}
