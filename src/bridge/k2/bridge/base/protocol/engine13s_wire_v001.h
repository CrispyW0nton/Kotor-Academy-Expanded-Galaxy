#pragma once
//  Additive channel; no existing protocol fields/reserved bytes are repurposed.
//  Include after kja_module_MOD01b_v001.h. GPL-2.0-only.
#include <cstdint>
#include <cstring>
namespace kja_engine13s_wire {
constexpr uint32_t magic = 0x53333145u, version = 1;
enum Flags : uint32_t { resident = 1, paired = 2, view_ready = 4, input_live = 8 };
#pragma pack(push, 8)
struct Hold {
    volatile uint32_t seq;
    uint32_t active;
    uint64_t qpc, ticket;
    char module[32];
};
struct Proof {
    volatile uint32_t seq;
    uint32_t flags;
    uint64_t qpc, ticket;
    uint32_t epoch, host_frame, view_frame, reserved;
    char module[32], map[32];
};
struct Shared {
    uint32_t magic, version, bytes, reserved;
    Hold hold;
    Proof proof;
};
#pragma pack(pop)
static_assert(sizeof(Hold) == 56 && sizeof(Proof) == 104 && sizeof(Shared) == 176, "ENGINE13S ABI");
inline bool fresh(uint64_t qpc) {
    const auto n = kja_mod::now(), f = kja_mod::freq();
    return qpc && f && n >= qpc && n - qpc <= f / 2;
}
class Mapping {
    HANDLE handle = nullptr;

public:
    Shared* data = nullptr;
    ~Mapping() { close(); }
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool create) {
        if (!handle) {
            char name[128] = "Local\\EGTEST01_v002.KotorJABridge.ENGINE13S.v1", suffix[48]{};
            const auto n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
            if (n && n < sizeof(suffix)) {
                bool ok = true;
                for (DWORD i = 0; i < n; ++i) {
                    const char c = suffix[i];
                    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
                        ok = false;
                }
                if (ok) {
                    strcat_s(name, ".");
                    strcat_s(name, suffix);
                }
            }
            handle = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name)
                            : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
            if (!handle) return false;
            const bool made = create && GetLastError() != ERROR_ALREADY_EXISTS;
            data = static_cast<Shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                                "engine13s_wire_v001.h:35",
                                                                [this, create] { return open(create); }));
            if (!data) {
                close();
                return false;
            }
            if (made) {
                data->version = version;
                data->bytes = sizeof(Shared);
                MemoryBarrier();
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), magic);
            }
        }
        MemoryBarrier();
        return data->magic == magic && data->version == version && data->bytes == sizeof(Shared);
    }
};
}
