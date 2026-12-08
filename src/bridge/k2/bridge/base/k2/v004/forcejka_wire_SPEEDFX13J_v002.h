#pragma once
// Slow bit 0=slowmo, bit 1=host-authorised short clock lease; paired install only. Independent optional settings
// heartbeat; no frozen ABI/reserved bits changed.
#include <windows.h>
#include <cstdint>
#include <cstring>
namespace kja_forcejka_wire {
constexpr uint32_t Magic = 0x314a464bu, Version = 2;
struct Host {
    uint32_t seq = 0, magic = Magic, version = Version, size = sizeof(Host);
    uint32_t player = 0, area = 0, epoch = 0, tier = 0, fx = 0, slow = 0;
    uint64_t qpc = 0;
};
static_assert(sizeof(Host) == 48, "FORCEJKA heartbeat ABI");
inline bool name(char (&out)[128]) {
    strcpy_s(out, "Local\\EGTEST01_v002.KotorJABridge.FORCEJKA.v2");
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
        handle = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Host), text)
                        : OpenFileMappingA(FILE_MAP_READ, FALSE, text);
        if (!handle) return false;
        if (create && GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(handle);
            handle = nullptr;
            refused = true;
            return false;
        }
        data = static_cast<Host*>(switch08::ipc::map_slot(handle, data, create ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ, 0,
                                                          0, sizeof(Host), "forcejka_wire_SPEEDFX13J_v002.h:26",
                                                          [this, create] { return open(create); }));
        if (!data) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        if (create) *data = Host{};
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

// Optional paired clock lease, independent of the FORCEJKA v2 ABI.
namespace kja_forcewheel50_wire {
constexpr LONG Magic = 0x46573530;
struct Request {
    uint32_t player = 0, area = 0, epoch = 0, percent = 100;
    uint64_t at = 0;
};
struct Packet {
    volatile LONG seq;
    LONG magic;
    Request request;
    alignas(8) volatile LONG64 ready;
};
static_assert(sizeof(Request) == 24 && sizeof(Packet) == 40, "FORCEWHEEL50 shared clock layout");
struct Mapping {
    HANDLE handle = nullptr;
    Packet* packet = nullptr;
    bool open(bool host) {
        if (packet) return true;
        char text[128]{};
        if (!kja_forcejka_wire::name(text) || strcat_s(text, ".FORCEWHEEL50") != 0) return false;
        handle = host ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Packet), text)
                      : OpenFileMappingA(FILE_MAP_WRITE, FALSE, text);
        if (!handle) return false;
        if (host && GetLastError() == ERROR_ALREADY_EXISTS) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        packet = static_cast<Packet*>(MapViewOfFile(handle, FILE_MAP_WRITE, 0, 0, sizeof(Packet)));
        if (!packet) {
            CloseHandle(handle);
            handle = nullptr;
            return false;
        }
        if (host) {
            packet->request = Request{};
            InterlockedExchange(&packet->magic, Magic);
        }
        return true;
    }
    void close() {
        if (packet) UnmapViewOfFile(packet);
        if (handle) CloseHandle(handle);
        packet = nullptr;
        handle = nullptr;
    }
    void send(const Request& value) {
        if (!packet) return;
        InterlockedIncrement(&packet->seq);
        MemoryBarrier();
        packet->request = value;
        MemoryBarrier();
        InterlockedIncrement(&packet->seq);
    }
    bool receive(Request& value) const {
        if (!packet || packet->magic != Magic) return false;
        for (int attempt = 0; attempt < 3; ++attempt) {
            const LONG start = packet->seq;
            if (start & 1) continue;
            MemoryBarrier();
            value = packet->request;
            MemoryBarrier();
            if (packet->seq == start) return true;
        }
        return false;
    }
    bool peer_ready(uint64_t now) const {
        if (!packet) return false;
        const auto at = uint64_t(InterlockedCompareExchange64(&packet->ready, 0, 0));
        return at && now >= at && now - at <= 350;
    }
};
}
