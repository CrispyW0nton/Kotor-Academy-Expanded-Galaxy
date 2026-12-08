#pragma once
#include "mdrag13s1_solver_v004.h"
#include <windows.h>
#include <string>
#include <cstddef>
namespace mdrag13s1 {
#pragma pack(push, 4)
struct Host {
    volatile LONG seq = 0;
    uint32_t epoch = 0, area = 0, mode = 0;
    uint64_t qpc = 0;
    Seed slots[Bodies];
};
struct Peer {
    volatile LONG seq = 0;
    uint32_t session = 0;
    uint64_t qpc = 0;
    Result slots[Bodies];
};
struct Shared {
    volatile LONG magic = 0;
    uint32_t version = 1, bytes = 0, reserved = 0;
    Host host;
    Peer peer;
};
#pragma pack(pop)
static_assert(sizeof(Seed) == 396 && sizeof(Result) == 212, "MDRAG13S1 records");
static_assert(sizeof(Host) == 1608 && sizeof(Peer) == 864 && sizeof(Shared) == 2488, "MDRAG13S1 channel");
template <class T> bool read(const T& src, T& dst) {
    for (unsigned n = 0; n < 3; ++n) {
        LONG a = InterlockedCompareExchange(const_cast<volatile LONG*>(&src.seq), 0, 0);
        if (a & 1) continue;
        MemoryBarrier();
        std::memcpy(&dst, &src, sizeof dst);
        MemoryBarrier();
        if (a == InterlockedCompareExchange(const_cast<volatile LONG*>(&src.seq), 0, 0)) return true;
    }
    return false;
}
template <class T> void write(T& dst, const T& src) {
    InterlockedIncrement(&dst.seq);
    MemoryBarrier();
    std::memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&src) + 4, sizeof(T) - 4);
    MemoryBarrier();
    InterlockedIncrement(&dst.seq);
}
inline uint64_t now() {
    LARGE_INTEGER q{};
    QueryPerformanceCounter(&q);
    return uint64_t(q.QuadPart);
}
inline uint64_t frequency() {
    LARGE_INTEGER q{};
    QueryPerformanceFrequency(&q);
    return uint64_t(q.QuadPart);
}
inline bool fresh(uint64_t then, uint64_t t, uint64_t f) {
    return f && then && t >= then && t - then <= f / 4;
}
struct Mapping {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    Mapping() = default;
    Mapping(const Mapping&) = delete;
    Mapping& operator=(const Mapping&) = delete;
    ~Mapping() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
    }
    bool open(bool creator) {
        if (data) return true;
        char suffix[48]{};
        DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
        if (n >= sizeof suffix) return false;
        for (DWORD i = 0; i < n; ++i)
            if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                  (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_' || suffix[i] == '-'))
                return false;
        std::string name = "Local\\EGTEST01_v002.KotorJABridge.MDRAG13S1.v1";
        if (n) {
            name += '.';
            name += suffix;
        }
        handle =
            creator ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name.c_str())
                    : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name.c_str());
        if (!handle) return false;
        const bool made = creator && GetLastError() != ERROR_ALREADY_EXISTS;
        data = static_cast<Shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                            "mdrag13s1_wire_v004.h:35",
                                                            [this, creator] { return open(creator); }));
        if (!data) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        if (made) {
            std::memset(data, 0, sizeof(Shared));
            data->version = 1;
            data->bytes = sizeof(Shared);
            MemoryBarrier();
            InterlockedExchange(&data->magic, 0x3147524d);
        }
        if (data->magic == 0x3147524d && data->version == 1 && data->bytes == sizeof(Shared)) return true;
        UnmapViewOfFile(data);
        CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
        return false;
    }
};
}
