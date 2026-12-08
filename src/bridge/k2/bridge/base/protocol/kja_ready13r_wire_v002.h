#pragma once
//  Separate, additive preparation channel. Nothing here grants MODRT01 READY.
//  GPL-2.0-only. Include after kja_module_MOD01b_v001.h (seqlock helpers).
#include <cstdint>
#include <cstring>
namespace kja_ready13r_wire {
constexpr uint32_t magic = 0x5233314au, version = 1, ttl_ms = 30000;
#pragma pack(push, 8)
struct Request {
    volatile uint32_t seq;
    uint32_t stage;
    uint64_t ticket, started_at;
    uint32_t prior_epoch, reserved;
    char module[32];
};
struct Status {
    volatile uint32_t seq;
    uint32_t state;
    uint64_t ticket, ready_at;
    char module[32];
};
struct Shared {
    uint32_t magic, version, bytes, reserved;
    Request request;
    Status status;
};
#pragma pack(pop)
static_assert(sizeof(Request) == 64 && sizeof(Status) == 56 && sizeof(Shared) == 136, "JKAREADY13R ABI");
inline bool fresh(const Request& r) {
    const auto n = kja_mod::now(), f = kja_mod::freq();
    return r.ticket && r.started_at && n >= r.started_at && n - r.started_at <= f * ttl_ms / 1000;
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
            char name[128] = "Local\\EGTEST01_v002.KotorJABridge.JKAREADY13R.v1", suffix[48]{};
            const auto n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
            if (n && n < sizeof(suffix)) {
                bool ok = true;
                for (DWORD i = 0; i < n; ++i) {
                    char c = suffix[i];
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
                                                                "kja_ready13r_wire_v002.h:33",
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
