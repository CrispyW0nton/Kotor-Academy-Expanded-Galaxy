#pragma once
//  CHOKEKILL13J, GPL-2.0-only. Include after the CRUSH03 header. No native pointers.
//  Exact feet + full generation corroborate a current physics-owned body; mixed v3/v4 peers fail closed.
namespace kja_grip {
constexpr uint32_t Version4 = 4, PlacementProof = 16u;
constexpr const char* Name4 = "Local\\EGTEST01_v002.KotorJABridge.grip.CHOKEKILL13J.v4";
#pragma pack(push, 8)
struct Echo4 {
    uint32_t id, owner_epoch, revision, phase, reason, reserved;
    uint32_t held_dead;
    float hold_point[3], velocity[3], swing[2]; // JA world units, units/s, radians
    uint32_t impact_damage;                     // optional first-contact self injury; K2 applies its own effect
    kja_vec3 placement_feet;                    // native metres, same origin+mins conversion as NPC status
    uint32_t generation;                        // full native generation, never a slot-only permission
    uint32_t sample_frame, reserved2;
    uint64_t sample_qpc; // exactly the final NPC status sample
};
struct Peer4 {
    volatile uint32_t seq;
    uint32_t host_epoch;
    uint64_t qpc;
    Echo4 slots[Slots];
};
struct Shared4 {
    uint32_t magic, version, size, reserved;
    Host k2;
    Peer4 ja;
};
#pragma pack(pop)
static_assert(sizeof(Echo4) == 96, "CHOKEKILL13J echo ABI");
struct Mapping4 {
    HANDLE handle = nullptr;
    Shared4* data = nullptr;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool writer) {
        if (!data) {
            char name[128]{}, suffix[48]{};
            strcpy_s(name, Name4);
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
                handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared4), name);
                created = handle && GetLastError() != ERROR_ALREADY_EXISTS;
            } else
                handle = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
            if (!handle) return false;
            data = static_cast<Shared4*>(switch08::ipc::map_slot(
                handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared4), "kja_grip_placement_CHOKEKILL13J_v001.h:35",
                [this, writer] { return open(writer); }));
            if (!data) {
                close();
                return false;
            }
            if (created) {
                data->version = Version4;
                data->size = sizeof(Shared4);
                MemoryBarrier();
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), Magic);
            }
        }
        MemoryBarrier();
        return data->magic == Magic && data->version == Version4 && data->size == sizeof(Shared4);
    }
};
}

// RAGDOLL03 uses a separate, value-only sample. Existing GRIP and NPC layouts stay fixed.
namespace kja_rag03_wire {
constexpr uint32_t magic = 0x33414752u, version = 1;
enum : uint32_t { Knocked = 1u, Impact = 2u };
#pragma pack(push, 8)
struct Aim {
    volatile uint32_t seq;
    uint32_t session;
    uint64_t qpc;
    uint32_t host, area, player, flags;
    float hand[3], origin[3], yaw, pitch;
};
struct Shared {
    uint32_t magic, version, size;
    Aim aim;
};
#pragma pack(pop)
static_assert(sizeof(Aim) == 64 && offsetof(Shared, aim) == 16 && sizeof(Shared) == 80, "RAGDOLL03 aim ABI");
struct Mapping {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool writer) {
        if (!data) {
            char name[128] = "Local\\EGTEST01_v002.KotorJABridge.ragdoll03.aim.v1", suffix[48]{};
            const DWORD count = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
            if (count >= sizeof(suffix)) return false;
            for (DWORD i = 0; i < count; ++i)
                if (!isalnum(static_cast<unsigned char>(suffix[i])) && suffix[i] != '_') return false;
            if (count) {
                strcat_s(name, ".");
                strcat_s(name, suffix);
            }
            bool created = false;
            if (writer) {
                handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name);
                created = handle && GetLastError() != ERROR_ALREADY_EXISTS;
            } else
                handle = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
            if (!handle) return false;
            data = static_cast<Shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                                "ragdoll03.aim.v1",
                                                                [this, writer] { return open(writer); }));
            if (!data) {
                close();
                return false;
            }
            if (created) {
                data->version = version;
                data->size = sizeof(Shared);
                MemoryBarrier();
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), magic);
            }
        }
        MemoryBarrier();
        return data->magic == magic && data->version == version && data->size == sizeof(Shared);
    }
};
}
