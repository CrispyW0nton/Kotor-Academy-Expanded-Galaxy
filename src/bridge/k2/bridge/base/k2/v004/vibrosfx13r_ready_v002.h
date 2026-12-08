#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
// A separate additive readiness handshake; no existing protocol fields claimed.
namespace kja_vibro13r_wire {
#pragma pack(push, 8)
struct State {
    volatile uint32_t seq = 0;
    uint32_t on = 0;
    uint64_t qpc = 0;
    uint32_t epoch = 0, area = 0;
};
struct Shared {
    uint32_t magic = 0, version = 0, bytes = 0, pad = 0;
    State bridge, ja;
};
#pragma pack(pop)
static_assert(sizeof(State) == 24 && sizeof(Shared) == 64, "VIBROSFX13R x86/x64 handshake ABI");
inline bool read(const State& from, State& to) {
    for (unsigned i = 0; i < 8; ++i) {
        auto seq = from.seq;
        MemoryBarrier();
        if (seq & 1u) continue;
        memcpy(&to, &from, sizeof to);
        MemoryBarrier();
        if (seq == from.seq) return true;
    }
    return false;
}
inline void write(State& to, const State& from) {
    auto seq = to.seq;
    if (seq & 1u) ++seq;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&to.seq), seq + 1);
    memcpy(reinterpret_cast<char*>(&to) + 4, reinterpret_cast<const char*>(&from) + 4, sizeof to - 4);
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&to.seq), seq + 2);
}
inline void mapping_name(char (&name)[128]) {
    strcpy_s(name, "Local\\EGTEST01_v002.KotorJABridge.vibrosfx13r.v1");
    char suffix[48]{};
    const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
    if (!n || n >= sizeof suffix) return;
    for (DWORD i = 0; i < n; ++i)
        if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
              (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
            return;
    strcat_s(name, ".");
    strcat_s(name, suffix);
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
        if (data) return true;
        char name[128];
        mapping_name(name);
        handle = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name)
                        : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!handle) return false;
        const bool fresh = create && GetLastError() != ERROR_ALREADY_EXISTS;
        data = static_cast<Shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                            "vibrosfx13r_ready_v002.h:31",
                                                            [this, create] { return open(create); }));
        if (!data) {
            close();
            return false;
        }
        if (fresh) {
            data->version = 1;
            data->bytes = sizeof(Shared);
            InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), 0x52335656);
        }
        if (data->magic != 0x52335656 || data->version != 1 || data->bytes != sizeof(Shared)) {
            close();
            return false;
        }
        return true;
    }
};
}
