#pragma once
#include "mdjet13s1_wire_v002.h"

#include "bhfxpull03_policy_v001.h"

// Private K1 boss extension. The shared NPC and V104h layouts do not change.
namespace kja_calo {
using mdjet13s1_wire::fresh;
using mdjet13s1_wire::read;
using mdjet13s1_wire::write;

// Host.ready bit for the copy-qualified named hunter wrist mount.
constexpr uint32_t fittedLeftWrist = 0x4000u;

enum Move : uint32_t { None, Dash, Leap, Hover, Stun, Flame, Rocket, Ram, Bolt, Grapnel };

constexpr uint32_t compbh50Permit=0x2000u;
constexpr uint32_t compbh50Stun=0x0200u;
constexpr uint32_t compbh50Route=0x43424850u;
constexpr float compbh50RouteMaxM=4.0f;
// COMPBH51 companion-only Host.pad. High 16 bits carry the hover hold in ms.
// Host.pullAck carries the rejected wrist cue.
constexpr uint32_t compbh51Cooling=1u<<2, compbh51Sweep=1u<<3;
constexpr int compbh51FlightCruiseMs=5100;
struct Compbh50Rule { uint32_t attack, bit; float minM, maxM; int tellMs; };
constexpr Compbh50Rule compbh50Rules[]={
    {Flame,1u,0.75f,3.75f,320},
    {Stun,compbh50Stun,1.25f,4.5f,400},
    {Rocket,2u,4.5f,20.0f,420},
    {Bolt,4u,2.8f,8.5f,400},
};
inline const Compbh50Rule* compbh50Rule(uint32_t attack) {
    for (const auto& rule:compbh50Rules) if (rule.attack==attack) return &rule;
    return nullptr;
}
inline uint32_t compbh50Bits(float value) {
    uint32_t bits=0;
    std::memcpy(&bits,&value,sizeof(bits));
    return bits;
}
inline float compbh50Float(uint32_t bits) {
    float value=0.f;
    std::memcpy(&value,&bits,sizeof(value));
    return value;
}
constexpr unsigned HitTargets = 8;
constexpr float RocketRadius = 128.f;
constexpr float RocketSpeed = 800.f;
struct HitTarget { uint32_t id = 0, generation = 0; };
struct HitWindow {
    uint32_t stamp = 0, attack = None, count = 0;
    HitTarget targets[HitTargets];
};
constexpr unsigned Slots = 7;
constexpr uint32_t Magic = 0x324f4c43;
struct Key {
    uint32_t host = 0, id = 0, generation = 0, epoch = 0;
    bool same(const Key& other) const {
        return host && epoch && host == other.host && id == other.id
            && generation == other.generation && epoch == other.epoch;
    }
};
#pragma pack(push,8)
struct Host {
    volatile uint32_t seq = 0; uint32_t pad = 0; uint64_t qpc = 0;
    Key key; uint32_t ready = 0, cueAck = 0;
    uint32_t kitCueAck = 0, kitImpactAck = 0, pullAck = 0, pullCue = 0;
};
struct Status {
    volatile uint32_t seq = 0; uint32_t pad = 0; uint64_t qpc = 0;
    Key key; uint32_t cue = 0, action = None, caloJetThrust = 0, busy = 0;
    uint32_t kitTell = 0, kitAttack = None;
    HitWindow kitHit;
    uint32_t kitTarget=0, kitTargetGen=0;
};
struct Shared {
    uint32_t magic = 0, version = 2, bytes = 0, pad = 0;
    Host host[Slots];
    Status ja[Slots];
};
#pragma pack(pop)
static_assert(sizeof(Host) == 56 && sizeof(Status) == 144 && sizeof(Shared) == 1416,
              "K1BOSS02 sideband layout");

struct Channel {
    HANDLE handle = nullptr;
    Shared* data = nullptr;

    bool open(bool create) {
        if (data) return true;
        char name[128] = "Local\\EGTEST01_v002.KotorJABridge.Calo.v4";
        char suffix[48]{};
        const DWORD size = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (size >= sizeof(suffix)) return false;
        for (DWORD i = 0; i < size; ++i) {
            const char c = suffix[i];
            if (!(c == '_' || (c >= 'a' && c <= 'z') ||
                  (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return false;
        }
        if (size) { strcat_s(name, "."); strcat_s(name, suffix); }
        handle = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                             sizeof(Shared), name)
                        : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!handle) return false;
        const bool initialize = create && GetLastError() != ERROR_ALREADY_EXISTS;
        data = static_cast<Shared*>(MapViewOfFile(handle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
        if (data && initialize) {
            std::memset(data, 0, sizeof(Shared));
            data->bytes = sizeof(Shared);
            data->version = 4;
            MemoryBarrier();
            data->magic = Magic;
        }
        if (data && data->magic == Magic && data->bytes == sizeof(Shared) && data->version == 4) return true;
        if (data) UnmapViewOfFile(data);
        CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
        return false;
    }
};
} // namespace kja_calo
