#pragma once
#include <windows.h>
#include "kja_stealth_STEALTH01_v003.h"
namespace kja_stealth {
inline uint64_t clock() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return uint64_t(t.QuadPart);
}
inline uint64_t frequency() {
    LARGE_INTEGER t;
    QueryPerformanceFrequency(&t);
    return uint64_t(t.QuadPart);
}
template <class T> inline bool read(const T& src, T& out) {
    // A torn read invalidates this frame; never restamp an earlier successful copy.
    for (int n = 0; n < 4; ++n) {
        uint32_t a = src.seq;
        MemoryBarrier();
        if (!a || (a & 1u)) continue;
        memcpy(&out, &src, sizeof(T));
        MemoryBarrier();
        if (coherent(a, src.seq)) return true;
    }
    memset(&out, 0, sizeof(T));
    return false;
}
template <class T> inline void write(T& dst, const T& in) {
    uint32_t a = dst.seq;
    if (a & 1u) ++a;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), LONG(a + 1));
    memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&in) + 4, sizeof(T) - 4);
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), LONG(a + 2));
}
struct Mapping {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool host) {
        if (!data) {
            char name[160] = "Local\\EGTEST01_v002.KotorJABridge.stealth.v3", suffix[48]{};
            DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
            if (n >= sizeof(suffix)) return false;
            for (DWORD i = 0; i < n; ++i)
                if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                      (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
                    return false;
            if (n) {
                strcat_s(name, ".");
                strcat_s(name, suffix);
            }
            // Only K2 creates and initializes. JA cannot attach to or bless an old-size mapping.
            handle = host ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name)
                          : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
            if (!handle) return false;
            bool created = host && GetLastError() != ERROR_ALREADY_EXISTS;
            data = static_cast<Shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                                "kja_stealth_win_STEALTH01_v003.h:34",
                                                                [this, host] { return open(host); }));
            if (!data) {
                close();
                return false;
            }
            if (created) {
                data->version = Version;
                data->bytes = sizeof(Shared);
                data->capability = Capability;
                MemoryBarrier();
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), LONG(Magic));
            }
        }
        MemoryBarrier();
        return header(data->magic, data->version, data->bytes, data->capability);
    }
};
}
