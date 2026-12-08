#pragma once
#include <windows.h>
#include <cstring>
#include "kja_combat_core_CB01_v001.h"
namespace kja_cb {
inline uint64_t now() {
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return v.QuadPart;
}
inline uint64_t frequency() {
    LARGE_INTEGER v;
    QueryPerformanceFrequency(&v);
    return v.QuadPart;
}
template <class T> bool read(const T& src, T& dst) {
    for (int n = 0; n < 8; ++n) {
        uint32_t s = src.seq;
        MemoryBarrier();
        if (s & 1) continue;
        memcpy(&dst, &src, sizeof(T));
        MemoryBarrier();
        if (src.seq == s) return true;
    }
    return false;
}
template <class T> void write(T& dst, const T& src) {
    uint32_t s = dst.seq;
    if (s & 1) ++s;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), s + 1);
    memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&src) + 4, sizeof(T) - 4);
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), s + 2);
}
struct Mapping {
    HANDLE handle = nullptr;
    kja_cb_shared* data = nullptr;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open() {
        if (!data) {
            char name[128] = KJA_COMBAT_NAME, suffix[48]{};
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
            handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(kja_cb_shared), name);
            if (!handle) return false;
            bool created = GetLastError() != ERROR_ALREADY_EXISTS;
            data = static_cast<kja_cb_shared*>(
                switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(kja_cb_shared),
                                        "kja_combat_win_CB01_v001.h:31", [this] { return open(); }));
            if (!data) {
                close();
                return false;
            }
            if (created) {
                data->version = KJA_COMBAT_VERSION;
                data->total_size = sizeof(kja_cb_shared);
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), KJA_COMBAT_MAGIC);
            }
        }
        MemoryBarrier();
        return data->magic == KJA_COMBAT_MAGIC && data->version == KJA_COMBAT_VERSION &&
               data->total_size == sizeof(kja_cb_shared);
    }
};
}
