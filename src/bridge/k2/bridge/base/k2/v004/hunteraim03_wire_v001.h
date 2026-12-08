#pragma once
#include "kja_calo_wire_v001.h"

namespace kja_hunteraim {
enum Stage : uint32_t { Idle, Takeoff, Hover, Strafe, Landing, GroundAim, StrafeLeft, StrafeRight };
inline bool fire_stage(uint32_t stage) {
    return stage == GroundAim || stage == Hover || stage == Strafe || stage == StrafeLeft || stage == StrafeRight;
}
enum Hand : uint32_t { Right = 1, Left = 2, Both = 3 };
constexpr uint32_t magic = 0x314d4148;
constexpr unsigned requestMs = 120, shotMs = 90;
constexpr float fireError = 6.f, fireTargetDrift = .18f;

#pragma pack(push, 8)
struct Request {
    volatile uint32_t seq = 0;
    uint32_t scene = 0;
    uint64_t qpc = 0;
    kja_calo::Key key{};
    uint32_t target = 0, targetGen = 0, revision = 0, tick = 0, gear = 0, cue = 0;
    uint32_t stage = Idle, occupied = 0, los = 0;
    float phase = 0, aim[3]{};
};
struct Muzzle {
    float point[3]{}, axis[3]{}, error = 180.f;
};
struct Reply {
    volatile uint32_t seq = 0;
    uint32_t hands = 0;
    uint64_t qpc = 0, beat = 0;
    kja_calo::Key key{};
    uint32_t scene = 0, gear = 0, target = 0, targetGen = 0, revision = 0;
    uint32_t tick = 0, cue = 0, aligned = 0, renderFrame = 0;
    float aim[3]{};
    Muzzle barrel[2]{};
};
struct Shared {
    uint32_t stamp = 0, version = 0, bytes = 0, reserved = 0;
    Reply replies[kja_calo::Slots];
    Request requests[kja_calo::Slots];
};
#pragma pack(pop)
static_assert(sizeof(Request) == 88 && sizeof(Muzzle) == 28 && sizeof(Reply) == 144 && sizeof(Shared) == 1640,
              "HunterAim paired ABI");

inline bool recent(uint64_t stamp, uint64_t now, uint64_t freq, unsigned ageMs) {
    return freq && stamp && stamp <= now && now - stamp <= freq * ageMs / 1000;
}

inline bool shot_matches(const Request& a, const Reply& b, uint32_t tick, uint64_t now, uint64_t freq) {
    return a.los && a.tick == tick && fire_stage(a.stage) && a.key.same(b.key) && a.scene == b.scene &&
           a.gear == b.gear && a.target && a.target == b.target && a.targetGen == b.targetGen &&
           a.revision == b.revision && a.cue == b.cue && b.tick <= a.tick && a.tick - b.tick <= shotMs &&
           recent(a.qpc, now, freq, requestMs) && recent(b.qpc, now, freq, shotMs);
}

inline unsigned available_hands(const Request& a, const Reply& b, unsigned occupied) {
    return b.aligned & b.hands & ~(a.occupied | occupied) & Both;
}

struct Channel {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    bool open(bool create, const char* stem = "Local\\EGTEST01_v002.KotorJABridge.HunterAim.v1", uint32_t tag = magic) {
        if (data) return true;
        char name[128]{};
        if (strcpy_s(name, stem)) return false;
        char suffix[48]{};
        const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (n >= sizeof(suffix)) return false;
        for (DWORD i = 0; i < n; ++i) {
            const char c = suffix[i];
            if (!(c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return false;
        }
        if (n) {
            strcat_s(name, ".");
            strcat_s(name, suffix);
        }
        handle = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name)
                        : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!handle) return false;
        const bool initialize = create && GetLastError() != ERROR_ALREADY_EXISTS;
        data = static_cast<Shared*>(MapViewOfFile(handle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
        if (data && initialize) {
            std::memset(data, 0, sizeof(Shared));
            data->version = 1;
            data->bytes = sizeof(Shared);
            MemoryBarrier();
            data->stamp = tag;
        }
        if (data && data->stamp == tag && data->bytes == sizeof(Shared) && data->version == 1) return true;
        if (data) UnmapViewOfFile(data);
        CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
        return false;
    }
};
}
