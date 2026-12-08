#pragma once
//  GPL-2.0-only. Additive metadata, NOT a change to combat.v4 or pose.v2.
#include <cstdint>
#include <cstring>
#include <windows.h>
namespace kja_mesh_wire {
constexpr uint32_t Magic = 0x31434d4b, Version = 1, Slots = 128;
constexpr uint32_t CutQueryKind = 0x44534d32u; // GP1110 kja_cut_query::Kind; point offset is the cut variant's.
enum : uint32_t { Segment = 1, Blade = 2, TriangleMissFlag = 0x10 };
#pragma pack(push, 8)
struct V {
    float x, y, z;
};
struct Contact {
    volatile uint32_t seq;
    uint32_t session, epoch, sequence, target, generation, attacker, kind;
    uint64_t qpc;
    uint32_t shape, reserved;
    V a, b, c, d; // segment a..b, or blade old a..b / new c..d; K2 metres
};
struct Shared {
    uint32_t magic, version, bytes, reserved[13];
    Contact contacts[Slots];
};
#pragma pack(pop)
static_assert(sizeof(Contact) == 96 && offsetof(Contact, qpc) == 32, "MESHCOLL01 contact ABI");
static_assert(sizeof(Shared) == 12352, "MESHCOLL01 additive mapping bound");
inline bool read(const Contact& from, Contact& to) {
    const uint32_t before = from.seq;
    if (before & 1) return false;
    MemoryBarrier();
    memcpy(&to, &from, sizeof to);
    MemoryBarrier();
    return before == from.seq && !(to.seq & 1);
}
inline void write(Contact& to, const Contact& from) {
    InterlockedIncrement(reinterpret_cast<volatile LONG*>(&to.seq));
    MemoryBarrier();
    memcpy(reinterpret_cast<char*>(&to) + 4, reinterpret_cast<const char*>(&from) + 4, sizeof to - 4);
    MemoryBarrier();
    InterlockedIncrement(reinterpret_cast<volatile LONG*>(&to.seq));
}
class Mapping {
    HANDLE handle_ = nullptr;

public:
    Shared* data = nullptr;
    Mapping() = default;
    Mapping(const Mapping&) = delete;
    Mapping& operator=(const Mapping&) = delete;
    ~Mapping() { close(); }
    bool open(bool host) {
        if (data) return true;
        char name[160] = "Local\\EGTEST01_v002.KotorJABridge.meshcontacts.v1", suffix[48]{};
        GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
        if (suffix[0]) {
            strcat_s(name, ".");
            strcat_s(name, suffix);
        }
        handle_ = host ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name)
                       : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        const bool created = host && handle_ && GetLastError() != ERROR_ALREADY_EXISTS;
        if (!handle_) return false;
        data = static_cast<Shared*>(switch08::ipc::map_slot(handle_, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                            "kja_mesh_contact_MESHCOLL01_v001.h:45",
                                                            [this, host] { return open(host); }));
        if (!data) {
            close();
            return false;
        }
        if (created) {
            memset(data, 0, sizeof *data);
            data->version = Version;
            data->bytes = sizeof(Shared);
            MemoryBarrier();
            data->magic = Magic;
        }
        if (data->magic != Magic || data->version != Version || data->bytes != sizeof(Shared)) {
            close();
            return false;
        }
        return true;
    }
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle_) CloseHandle(handle_);
        data = nullptr;
        handle_ = nullptr;
    }
};
}
