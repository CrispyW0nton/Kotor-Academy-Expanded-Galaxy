#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include "mdforce13s1_core_v001.h"
namespace kja_mdforce13s1 {
constexpr uint32_t Magic = 0x3146444du, Version = 1;
struct Packet {
    uint32_t seq = 0, magic = Magic, version = Version, size = sizeof(Packet);
    uint32_t actor = 0, epoch = 0, area = 0, enabled = 0;
    uint64_t qpc = 0;
    uint32_t features = 0, reserved = 0;
};
static_assert(sizeof(Packet) == 48, "MDFORCE13S1 packet ABI");
struct Mapping {
    HANDLE handle = nullptr;
    Packet* data = nullptr;
    bool refused = false;
    bool open(bool create) {
        if (data) return true;
        if (refused) return false;
        char name[128] = "Local\\EGTEST01_v002.KotorJABridge.MDFORCE13S1.v1", suffix[48]{};
        const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
        if (n >= sizeof suffix) {
            refused = true;
            return false;
        }
        for (DWORD i = 0; i < n; ++i)
            if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                  (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_')) {
                refused = true;
                return false;
            }
        if (n) {
            strcat_s(name, ".");
            strcat_s(name, suffix);
        }
        handle = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Packet), name)
                        : OpenFileMappingA(FILE_MAP_READ, FALSE, name);
        if (!handle) return false;
        if (create && GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        } // retry after a stale reader closes; never adopt another producer
        data = static_cast<Packet*>(switch08::ipc::map_slot(handle, data, create ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ,
                                                            0, 0, sizeof(Packet), "mdforce13s1_wire_v002.h:29",
                                                            [this, create] { return open(create); }));
        if (!data) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        if (create) *data = Packet{};
        return true;
    }
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
};
inline void publish(Packet* dst, const Packet& p) {
    auto* seq = reinterpret_cast<volatile LONG*>(&dst->seq);
    InterlockedIncrement(seq);
    MemoryBarrier();
    memcpy(reinterpret_cast<char*>(dst) + 4, reinterpret_cast<const char*>(&p) + 4, sizeof(p) - 4);
    MemoryBarrier();
    InterlockedIncrement(seq);
}
inline bool read(const Packet* src, Packet& out) {
    if (!src) return false;
    for (int i = 0; i < 3; ++i) {
        const auto s = *reinterpret_cast<const volatile LONG*>(&src->seq);
        if (s & 1) continue;
        MemoryBarrier();
        memcpy(&out, src, sizeof out);
        MemoryBarrier();
        if (s == *reinterpret_cast<const volatile LONG*>(&src->seq) && out.magic == Magic && out.version == Version &&
            out.size == sizeof out)
            return true;
    }
    return false;
}
inline bool fresh(const Packet& p, uint32_t actor, uint32_t area, uint64_t now, uint64_t freq) {
    return p.enabled && p.actor == actor && p.epoch && p.area == area && p.qpc && freq && p.qpc <= now &&
           now - p.qpc <= freq / 4;
}
}
