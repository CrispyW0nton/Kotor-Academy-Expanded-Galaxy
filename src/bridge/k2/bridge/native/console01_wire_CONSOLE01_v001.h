#pragma once
// CONSOLE01 v1: separate, size-checked control plane. No main-protocol reserved bytes. Single K2 writer / single JA
// writer, one outstanding request, no EXEC or save opcode.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstddef>
namespace kja_console_wire {
constexpr uint32_t magic = 0x31434a4b, version = 1;
enum Op : uint32_t { None, Noclip, Kill, SetForce };
enum Code : int32_t { Idle, Ok, Refused, Target, NoTarget, UnsafeExit, BadScope };
#pragma pack(push, 8)
struct Request {
    volatile uint32_t seq;
    uint32_t serial;
    uint64_t qpc, deadline, session;
    uint32_t enabled, requested, actor, area, epoch, op;
    int32_t a, b;
    char module[32];
};
struct Response {
    volatile uint32_t seq;
    uint32_t serial;
    uint64_t qpc, session;
    uint32_t actor, area, epoch, noclip, target, generation;
    int32_t code;
    float origin[3];
};
struct Shared {
    uint32_t magic, version, size, owner_pid;
    Request k2;
    Response ja;
};
#pragma pack(pop)
static_assert(sizeof(Request) == 96 && sizeof(Response) == 64 && sizeof(Shared) == 176, "CONSOLE01 ABI x86/x64");
inline uint64_t now() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return uint64_t(t.QuadPart);
}
// Leaving noclip in mid-air. Op Noclip with bit 0 of a set carries the K2 landing point in a|b
// (centimetres: x, y 21 bits each around 2^20, z 20 bits around 2^19). A JA module without NOCLIP49 ignores a and b. No
// ABI change.
inline void pack_landing(float x, float y, float z, int32_t& a, int32_t& b) {
    const uint64_t ux = uint64_t(int64_t(x * 100.f + (x < 0 ? -.5f : .5f)) + (1 << 20)) & 0x1fffffu,
                   uy = uint64_t(int64_t(y * 100.f + (y < 0 ? -.5f : .5f)) + (1 << 20)) & 0x1fffffu;
    const uint64_t uz = uint64_t(int64_t(z * 100.f + (z < 0 ? -.5f : .5f)) + (1 << 19)) & 0xfffffu;
    const uint64_t v = 1u | (ux << 1) | (uy << 22) | (uz << 43);
    a = int32_t(uint32_t(v));
    b = int32_t(uint32_t(v >> 32));
}
inline bool unpack_landing(int32_t a, int32_t b, float& x, float& y, float& z) {
    const uint64_t v = uint64_t(uint32_t(a)) | (uint64_t(uint32_t(b)) << 32);
    if (!(v & 1)) return false;
    x = float(int64_t((v >> 1) & 0x1fffffu) - (1 << 20)) * .01f;
    y = float(int64_t((v >> 22) & 0x1fffffu) - (1 << 20)) * .01f;
    z = float(int64_t((v >> 43) & 0xfffffu) - (1 << 19)) * .01f;
    return true;
}
inline uint64_t frequency() {
    LARGE_INTEGER t;
    QueryPerformanceFrequency(&t);
    return uint64_t(t.QuadPart);
}
inline bool fresh(uint64_t qpc) {
    const auto t = now();
    return qpc && qpc <= t && t - qpc <= frequency() / 4;
}
inline bool scope(const Request& a, const Request& b) {
    return a.session == b.session && a.actor == b.actor && a.area == b.area && a.epoch == b.epoch &&
           !std::memcmp(a.module, b.module, 32);
}
inline bool executable(const Request& r) {
    return r.enabled && r.requested && r.actor && r.epoch && fresh(r.qpc) && r.deadline >= now();
}
template <class T> bool read(const T& src, T& dst) {
    for (int i = 0; i < 8; ++i) {
        const uint32_t n = src.seq;
        MemoryBarrier();
        if (n & 1) continue;
        std::memcpy(&dst, &src, sizeof(T));
        MemoryBarrier();
        if (src.seq == n) return true;
    }
    return false;
}
template <class T> void write(T& dst, const T& src) {
    uint32_t n = dst.seq;
    if (n & 1) ++n;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), LONG(n + 1));
    std::memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&src) + 4, sizeof(T) - 4);
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), LONG(n + 2));
}
class Channel {
    HANDLE handle = nullptr;

public:
    Shared* data = nullptr;
    ~Channel() { close(); }
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool create) {
        if (data) return data->magic == magic && data->version == version && data->size == sizeof(Shared);
        char name[128] = "Local\\EGTEST01_v002.KotorJABridge.console01.v1", suffix[48]{};
        const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (n && n < sizeof(suffix)) {
            bool valid = true;
            for (unsigned i = 0; i < n; ++i)
                if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                      (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
                    valid = false;
            if (valid) {
                strcat_s(name, ".");
                strcat_s(name, suffix);
            }
        }
        handle = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name)
                        : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!handle) return false;
        const bool created = create && GetLastError() != ERROR_ALREADY_EXISTS;
        data = static_cast<Shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                            "console01_wire_CONSOLE01_v001.h:56",
                                                            [this, create] { return open(create); }));
        if (!data) {
            close();
            return false;
        }
        if (created) {
            data->version = version;
            data->size = sizeof(Shared);
            data->owner_pid = GetCurrentProcessId();
            MemoryBarrier();
            InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), magic);
        }
        MemoryBarrier();
        if (data->magic != magic || data->version != version || data->size != sizeof(Shared) ||
            (create && data->owner_pid != GetCurrentProcessId())) {
            close();
            return false;
        }
        return true;
    }
};
}
