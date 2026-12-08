#pragma once
// Independent optional settings heartbeat; no frozen ABI/reserved bits changed.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include "pushdist_policy_PUSHDIST13P_v001.h"
namespace kja_forcepwr13_wire {
constexpr uint32_t Magic = 0x3150464bu, Version = 2;
constexpr uint32_t Whirl = 128u, NativeDown = 256u, Push = 1u, Wave = 2u;
constexpr uint32_t Jetflight50Incoming = 512u; // player effects word only
struct Record {
    uint32_t target = 0, generation = 0, owner = 0, kind = 0;
    uint64_t effect = 0, qpc = 0;
    float direction[3]{};
    uint32_t padding = 0;
    kja_push13::Corridor corridor;
    float separation_m = 0;
    uint32_t transport_stop = 0, transport_landed = 0, caster = 0;
};
struct Host {
    uint32_t seq = 0, magic = Magic, version = Version, size = sizeof(Host);
    uint32_t player = 0, area = 0, epoch = 0, enabled = 0;
    uint64_t qpc = 0;
    uint32_t pushdist = 1, pad = 0;
    Record records[8]{};
};
static_assert(sizeof(Record) == 480 && sizeof(Host) == 3888, "FORCEPWR13J wire ABI");
struct Landing {
    volatile LONG seq = 0;
    uint32_t epoch = 0, id = 0, gen = 0, owner = 0, phase = 0;
    uint64_t effect = 0;
    float feet[3]{};
};
static_assert(sizeof(Landing) == 48, "PUSHDIST13P landing ABI");
constexpr size_t MappingBytes = sizeof(Host) + 8 * sizeof(Landing);
inline Landing* landing(Host* p, unsigned i) {
    return p && i < 8 ? reinterpret_cast<Landing*>(reinterpret_cast<char*>(p) + sizeof(Host)) + i : nullptr;
}
inline void publish_landing(Host* p, unsigned i, const Landing& l) {
    auto* q = landing(p, i);
    if (!q) return;
    InterlockedIncrement(&q->seq);
    MemoryBarrier();
    memcpy(reinterpret_cast<char*>(q) + 4, reinterpret_cast<const char*>(&l) + 4, sizeof(Landing) - 4);
    MemoryBarrier();
    InterlockedIncrement(&q->seq);
}
inline bool read_landing(Host* p, unsigned i, Landing& l) {
    auto* q = landing(p, i);
    if (!q) return false;
    for (int n = 0; n < 3; ++n) {
        const LONG s = q->seq;
        if (s & 1) continue;
        MemoryBarrier();
        memcpy(&l, q, sizeof l);
        MemoryBarrier();
        if (q->seq == s) return true;
    }
    return false;
}
inline bool name(char (&out)[128]) {
    strcpy_s(out, "Local\\EGTEST01_v002.KotorJABridge.PUSHDIST13P.v1");
    char suffix[48]{};
    const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
    if (n >= sizeof suffix) return false;
    for (DWORD i = 0; i < n; ++i)
        if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
              (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
            return false;
    if (n) {
        strcat_s(out, ".");
        strcat_s(out, suffix);
    }
    return true;
}
struct Mapping {
    HANDLE handle = nullptr;
    Host* data = nullptr;
    bool refused = false;
    bool open(bool create) {
        if (data) return true;
        if (refused) return false;
        char text[128]{};
        if (!name(text)) {
            refused = true;
            return false;
        }
        handle = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, MappingBytes, text)
                        : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, text);
        if (!handle) return false;
        if (create && GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(handle);
            handle = nullptr;
            refused = true;
            return false;
        }
        data = static_cast<Host*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, MappingBytes,
                                                          "force_power_wire_PUSHDIST13P_v001.h:35",
                                                          [this, create] { return open(create); }));
        if (!data) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        if (create) {
            memset(data, 0, MappingBytes);
            *data = Host{};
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
inline void write(Host* p, const Host& h) {
    auto* seq = reinterpret_cast<volatile LONG*>(&p->seq);
    InterlockedIncrement(seq);
    MemoryBarrier();
    memcpy(reinterpret_cast<char*>(p) + 4, reinterpret_cast<const char*>(&h) + 4, sizeof(Host) - 4);
    MemoryBarrier();
    InterlockedIncrement(seq);
}
inline bool read(const Host* p, Host& h) {
    if (!p) return false;
    for (int i = 0; i < 3; ++i) {
        const auto a = *reinterpret_cast<const volatile LONG*>(&p->seq);
        if (a & 1) continue;
        MemoryBarrier();
        memcpy(&h, p, sizeof h);
        MemoryBarrier();
        if (a == *reinterpret_cast<const volatile LONG*>(&p->seq) && h.magic == Magic && h.version == Version &&
            h.size == sizeof h)
            return true;
    }
    return false;
}
}
