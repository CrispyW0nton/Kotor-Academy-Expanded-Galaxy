#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdio>

// A paid native KOTOR Push is paired to the current controller and world. Each reflected rocket still needs its own
// original wrist launch permit at impact.
namespace wrist_rocket_push {
constexpr uint32_t spell = 23;
constexpr uint32_t redirected = 0x463603u;
struct Stamp {
    uint32_t host, area, actor, cast;
    uint64_t qpc;
};
struct Packet {
    volatile LONG seq;
    uint32_t reserved;
    Stamp cast;
};
static_assert(sizeof(Stamp) == 24 && sizeof(Packet) == 32);

inline bool valid(const Stamp& s, uint32_t host, uint32_t area, uint32_t actor, uint64_t now, uint64_t frequency,
                  unsigned limit_ms) {
    return s.cast && s.host == host && s.area == area && s.actor == actor && s.qpc && now >= s.qpc && frequency &&
           (now - s.qpc) <= frequency * limit_ms / 1000;
}

struct Channel {
    HANDLE section = nullptr;
    Packet* packet = nullptr;
    ~Channel() {
        if (packet) UnmapViewOfFile(packet);
        if (section) CloseHandle(section);
    }
    bool open(bool producer) {
        if (packet) return true;
        if (!section) {
            char suffix[48]{}, name[120]{};
            if (GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix) >= sizeof suffix) return false;
            std::snprintf(name, sizeof name, "Local\\KJA.WristRocketPush.v1.%s", suffix);
            section = producer
                          ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Packet), name)
                          : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        }
        if (section) packet = static_cast<Packet*>(MapViewOfFile(section, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Packet)));
        return packet != nullptr;
    }
    void write(Stamp cast) {
        const LONG seq = InterlockedCompareExchange(&packet->seq, 0, 0);
        const LONG pending = LONG((uint32_t(seq) & ~1u) + 1u);
        InterlockedExchange(&packet->seq, pending);
        packet->cast = cast;
        InterlockedIncrement(&packet->seq);
    }
    bool read(Stamp& cast) {
        const LONG seq = InterlockedCompareExchange(&packet->seq, 0, 0);
        if (!seq || (seq & 1)) return false;
        cast = packet->cast;
        return seq == InterlockedCompareExchange(&packet->seq, 0, 0);
    }
};
}
