#pragma once
#include "mdjet13s1_core_v002.h"
#include <windows.h>
#include <cstring>
namespace mdjet13s1_wire {
constexpr uint32_t Magic = 0x31544a4d, Version = 2;
constexpr const char* Name = "Local\\EGTEST01_v002.KotorJABridge.MDJET13S1.v2";
#pragma pack(push, 8)
struct Request {
    volatile uint32_t seq = 0;
    uint32_t session = 0;
    uint64_t qpc = 0;
    uint32_t actor = 0, area = 0, epoch = 0, serial = 0, enabled = 0, feat = 0, landing = 0, issued_ms = 0;
    mdjet13s1_core::Vec anchor{};
    uint32_t pad = 0;
};
struct Status {
    volatile uint32_t seq = 0;
    uint32_t session = 0;
    uint64_t qpc = 0;
    uint32_t actor = 0, area = 0, epoch = 0, serial = 0, phase = 0, thrust = 0;
};
struct Shared {
    uint32_t magic = 0, version = 0, size = 0, reserved = 0;
    Request k2;
    Status ja;
};
#pragma pack(pop)
static_assert(sizeof(Request) == 64 && sizeof(Status) == 40 && sizeof(Shared) == 120, "MDJET13S1 fixed sideband ABI");
template <class T> bool read(const T& src, T& dst) {
    for (int n = 0; n < 8; ++n) {
        uint32_t s = src.seq;
        if (s & 1) continue;
        MemoryBarrier();
        std::memcpy(&dst, &src, sizeof(T));
        MemoryBarrier();
        if (s == src.seq) return true;
    }
    return false;
}
template <class T> void write(T& dst, const T& src) {
    auto* seq = reinterpret_cast<volatile LONG*>(&dst.seq);
    InterlockedIncrement(seq);
    MemoryBarrier();
    std::memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&src) + 4, sizeof(T) - 4);
    MemoryBarrier();
    InterlockedIncrement(seq);
}
inline bool fresh(uint64_t stamp, uint64_t now, uint64_t freq) {
    return freq && stamp && stamp <= now && now - stamp <= freq / 4;
}
struct Channel {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    bool open(bool writer) {
        if (data) return true;
        char name[160]{};
        strcpy_s(name, Name);
        char suffix[48]{};
        DWORD len = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (len >= sizeof(suffix)) return false;
        for (DWORD i = 0; i < len; ++i)
            if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                  (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
                return false;
        if (len) {
            strcat_s(name, ".");
            strcat_s(name, suffix);
        }
        handle = writer ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name)
                        : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!handle) return false;
        bool existing = !writer || GetLastError() == ERROR_ALREADY_EXISTS;
        data = static_cast<Shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                            "mdjet13s1_wire_v002.h:36",
                                                            [this, writer] { return open(writer); }));
        if (!data) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        if (!existing) {
            std::memset(data, 0, sizeof(*data));
            data->version = Version;
            data->size = sizeof(Shared);
            MemoryBarrier();
            data->magic = Magic;
        }
        if (data->magic != Magic || data->version != Version || data->size != sizeof(Shared)) {
            close();
            return false;
        }
        return true;
    }
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
};
} // namespace mdjet13s1_wire
