#pragma once
//  CRUSH03, GPL-2.0-only. Include after the GRIP02 Windows header. No native pointers.
namespace kja_grip {
constexpr uint32_t Version3 = 3, HeldDeadFlag = 0x33444847u;
constexpr const char* Name3 = "Local\\EGTEST01_v002.KotorJABridge.grip.CRUSH03.v3";
enum MotionFlag : uint32_t { MotionThrown = 1u, MotionImpact = 2u, MotionJka = 4u, MotionGround = 8u };
#pragma pack(push, 8)
struct Echo3 {
    uint32_t id, owner_epoch, revision, phase, reason, reserved;
    uint32_t held_dead;
    float hold_point[3], velocity[3], swing[2]; // JA world units, units/s, radians
    uint32_t impact_damage;                     // optional first-contact self injury; K2 applies its own effect
};
struct Peer3 {
    volatile uint32_t seq;
    uint32_t host_epoch;
    uint64_t qpc;
    Echo3 slots[Slots];
};
struct Shared3 {
    uint32_t magic, version, size, reserved;
    Host k2;
    Peer3 ja;
};
#pragma pack(pop)
static_assert(sizeof(Echo3) == 64, "CRUSH03 echo ABI");
struct Mapping3 {
    HANDLE handle = nullptr;
    Shared3* data = nullptr;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool writer) {
        if (!data) {
            char name[128]{}, suffix[48]{};
            strcpy_s(name, Name3);
            DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
            if (n) {
                if (n >= sizeof(suffix)) return false;
                for (DWORD i = 0; i < n; ++i)
                    if (!isalnum(static_cast<unsigned char>(suffix[i])) && suffix[i] != '_') return false;
                strcat_s(name, ".");
                strcat_s(name, suffix);
            }
            bool created = false;
            if (writer) {
                handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared3), name);
                created = handle && GetLastError() != ERROR_ALREADY_EXISTS;
            } else
                handle = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
            if (!handle) return false;
            data = static_cast<Shared3*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0,
                                                                 sizeof(Shared3), "kja_grip_CRUSH03_v001.h:32",
                                                                 [this, writer] { return open(writer); }));
            if (!data) {
                close();
                return false;
            }
            if (created) {
                data->version = Version3;
                data->size = sizeof(Shared3);
                MemoryBarrier();
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), Magic);
            }
        }
        MemoryBarrier();
        return data->magic == Magic && data->version == Version3 && data->size == sizeof(Shared3);
    }
};
}
