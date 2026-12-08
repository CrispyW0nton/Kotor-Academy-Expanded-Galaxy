#pragma once
#include "hunterav162_core_v001.h"
#include <windows.h>
#include <cstring>

namespace hunterav162 {
constexpr uint32_t wireMagic = 0x32364148;
#pragma pack(push, 8)
struct Event {
    volatile LONG sequence = 0;
    uint32_t area = 0;
    uint64_t stamp = 0;
    Key key{};
    uint32_t serial = 0;
    Phase phase = idle;
};
struct Shared { uint32_t magic, bytes, pid, version; Event event[slots]; };
#pragma pack(pop)
static_assert(sizeof(Event) == 40 && sizeof(Shared) == 336, "HUNTERAV162 wire layout");

inline uint64_t clock() {
    LARGE_INTEGER count{};
    QueryPerformanceCounter(&count);
    return uint64_t(count.QuadPart);
}
inline bool fresh(uint64_t at, uint64_t now, uint64_t frequency) {
    return at && at <= now && now-at <= frequency/8;
}

struct Channel {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    uint64_t nextOpen = 0;

    bool open(bool host, uint32_t expectedPid = 0) {
        if (data) return !expectedPid || data->pid == expectedPid;
        const auto now = GetTickCount64();
        if (now < nextOpen) return false;
        nextOpen = now + 500;
        char name[128] = "Local\\EGTEST01_v002.KotorJABridge.HunterAV162.v1";
        char suffix[48]{};
        const DWORD size = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
        if (size >= sizeof suffix) return false;
        for (DWORD i = 0; i < size; ++i) {
            const char c = suffix[i];
            if (!(c == '_' || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
                  (c >= 'A' && c <= 'Z'))) return false;
        }
        if (size) { strcat_s(name, "."); strcat_s(name, suffix); }
        constexpr DWORD access = FILE_MAP_READ | FILE_MAP_WRITE;
        handle = host ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                            0, sizeof(Shared), name)
                      : OpenFileMappingA(access, FALSE, name);
        if (!handle) return false;
        const bool initialize = host && GetLastError() != ERROR_ALREADY_EXISTS;
        data = static_cast<Shared*>(MapViewOfFile(handle, access, 0, 0, sizeof(Shared)));
        const DWORD pid = host ? GetCurrentProcessId() : expectedPid;
        if (data && initialize) {
            std::memset(data, 0, sizeof(Shared));
            data->bytes = sizeof(Shared);
            data->version = 1;
            data->pid = pid;
            MemoryBarrier();
            data->magic = wireMagic;
        }
        if (data && data->magic == wireMagic && data->version == 1 &&
            data->bytes == sizeof(Shared) && (!pid || data->pid == pid)) return true;
        if (data) UnmapViewOfFile(data);
        CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
        return false;
    }

    bool read(unsigned index, Event& out) const {
        if (!data || index >= slots) return false;
        const auto& src = data->event[index];
        for (int i = 0; i < 4; ++i) {
            const LONG seq = src.sequence;
            if (seq & 1) continue;
            MemoryBarrier();
            std::memcpy(&out, &src, sizeof(Event));
            MemoryBarrier();
            if (src.sequence == seq) return true;
        }
        return false;
    }

    void publish(unsigned index, Key key, uint32_t area, Flight flight) {
        if (index >= slots || !key.valid() || !open(false, index == playerSlot ? key.host : 0)) return;
        auto& dst = data->event[index];
        InterlockedOr(&dst.sequence, 1);
        MemoryBarrier();
        dst.area = area;
        dst.stamp = clock();
        dst.key = key;
        dst.serial = flight.serial;
        dst.phase = flight.phase;
        MemoryBarrier();
        InterlockedIncrement(&dst.sequence);
    }
};
} // namespace hunterav162
