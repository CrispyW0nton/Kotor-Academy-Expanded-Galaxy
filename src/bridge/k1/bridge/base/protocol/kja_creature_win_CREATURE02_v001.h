#pragma once
// Creation: zeroed, header fields, magic LAST (InterlockedExchange).
#include <windows.h>
#include <cstring>
#include "kja_creature_CREATURE02_v001.h"
namespace kja_cr_win {
inline uint64_t now() {
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return uint64_t(v.QuadPart);
}
inline uint64_t frequency() {
    LARGE_INTEGER v;
    QueryPerformanceFrequency(&v);
    return uint64_t(v.QuadPart);
}
inline bool fresh(uint64_t qpc, uint64_t t, uint64_t f) {
    return qpc && f && t >= qpc && (t - qpc) * 1000 / f <= uint64_t(KJA_STALE_MS);
}
template <class T> bool read(const T& src, T& dst) {
    for (int n = 0; n < 8; ++n) {
        uint32_t s = src.seq;
        MemoryBarrier();
        if (s & 1u) {
            YieldProcessor();
            continue;
        }
        memcpy(&dst, &src, sizeof(T));
        MemoryBarrier();
        if (src.seq == s) return true;
    }
    return false;
}
template <class T> void write(T& dst, const T& src) {
    uint32_t s = dst.seq;
    if (s & 1u) ++s;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), LONG(s + 1u));
    memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&src) + 4, sizeof(T) - 4);
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), LONG(s + 2u));
}
struct Mapping {
    HANDLE handle = nullptr;
    kja_cr_shared* data = nullptr;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open() {
        if (!data) {
            char name[128] = KJA_CR_NAME, suffix[48]{};
            DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
            if (n) {
                if (n >= sizeof(suffix)) return false;
                for (DWORD i = 0; i < n; ++i)
                    if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                          (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
                        return false;
                strcat_s(name, ".");
                strcat_s(name, suffix);
            }
            handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(kja_cr_shared), name);
            if (!handle) return false;
            const bool created = GetLastError() != ERROR_ALREADY_EXISTS;
            data = static_cast<kja_cr_shared*>(MapViewOfFile(handle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(kja_cr_shared)));
            if (!data) {
                close();
                return false;
            }
            if (created) {
                data->version = KJA_CR_VERSION;
                data->total_size = sizeof(kja_cr_shared);
                data->slots = KJA_CR_SLOTS;
                data->strikes = KJA_CR_STRIKES;
                data->verdicts = KJA_CR_VERDICTS;
                MemoryBarrier();
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), LONG(KJA_CR_MAGIC));
            }
        }
        MemoryBarrier();
        return kja_cr_header_ok(data) != 0;
    }
};
}
