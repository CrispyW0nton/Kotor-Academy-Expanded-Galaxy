#pragma once
//  GPL-2.0-only. Additive, pointer-free K2 metres. One K2 writer, one JA reader/ack writer.
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <windows.h>
#include "kja_mesh_accept_MESHCOLL03_v001.h"
namespace kja_ms_wire {
// 8192 / 4096 refused the Oberon rancor (kja_obr160: 5071 verts, 4783 tris) with whole_actor_stream_geometry_cap for a
// whole fight, so every contact fell back to the old box volumes. Version and mapping name move together; Sample read /
// write below copy only the used part.
constexpr uint32_t Magic = 0x32534d4b, Version = 5, Actors = 2, Vertices = 49152, Triangles = 32768;
enum : uint32_t {
    Enabled = 1,
    Stand = 2,
    Camera = 4,
    Hit = 8,
    Carry = 16,
    FootSupport = 32,
    RouteKeep = 64,
    CameraEscape = 128,
    Paused = 256,
    HardRetire = 512,
    Ready = 1,
    Accepted = 1,
    Refused = 2
};
#pragma pack(push, 8)
struct V {
    float x, y, z;
};
struct Tri {
    uint32_t a, b, c, node;
};
struct Sample {
    volatile uint32_t seq;
    uint32_t serial;
    uint64_t cookie, qpc;
    uint32_t epoch, area, id, generation, owner, topology, flags, verts, tris, native_frame;
    uint32_t session, frame_us;
    V origin;
    uint32_t model; // stable model-name token, not an AI lease
    V vertices[Vertices];
    Tri triangles[Triangles];
};
struct Ack {
    uint32_t serial, status, reason, native_frame;
};
struct Peer {
    volatile uint32_t seq;
    uint32_t session;
    uint64_t cookie, qpc;
    uint32_t epoch, area, support_id, support_generation;
    uint32_t frame_us, reserved;
    Ack ack[Actors];
};
struct Config {
    volatile uint32_t seq;
    uint32_t flags;
    uint64_t cookie, qpc;
    uint32_t epoch, area, frame_us, age_frames, enter, leave;
};
struct Shared {
    uint32_t magic, version, bytes, reserved[13];
    Config config;
    Peer peer;
    Sample actors[Actors];
};
#pragma pack(pop)
static_assert(sizeof(V) == 12 && sizeof(Tri) == 16, "MESHCOLL02 geometry ABI");
static_assert(sizeof(Sample) == 1114200 && offsetof(Sample, vertices) == 88, "MESHCOLL02 x86/x64 sample ABI");
static_assert(sizeof(Peer) == 80 && sizeof(Config) == 48 && sizeof(Shared) == 2228592, "MESHCOLL02 mapping bound");
template <class X> inline bool read(const X& from, X& to) {
    const auto seq = from.seq;
    if (seq & 1) return false;
    MemoryBarrier();
    memcpy(&to, &from, sizeof to);
    MemoryBarrier();
    return seq == from.seq && !(to.seq & 1);
}
template <class X> inline void write(X& to, const X& from) {
    InterlockedIncrement(reinterpret_cast<volatile LONG*>(&to.seq));
    MemoryBarrier();
    memcpy(reinterpret_cast<char*>(&to) + 4, reinterpret_cast<const char*>(&from) + 4, sizeof to - 4);
    MemoryBarrier();
    InterlockedIncrement(reinterpret_cast<volatile LONG*>(&to.seq));
}
// A Sample is 1.1 MB at the 49152 / 32768 limits; copy the header and the used vertices / triangles only.
inline void write(Sample& to, const Sample& from) {
    InterlockedIncrement(reinterpret_cast<volatile LONG*>(&to.seq));
    MemoryBarrier();
    const uint32_t v = from.verts <= Vertices ? from.verts : Vertices,
                   t = from.tris <= Triangles ? from.tris : Triangles;
    memcpy(reinterpret_cast<char*>(&to) + 4, reinterpret_cast<const char*>(&from) + 4, offsetof(Sample, vertices) - 4);
    memcpy(to.vertices, from.vertices, sizeof(V) * v);
    memcpy(to.triangles, from.triangles, sizeof(Tri) * t);
    MemoryBarrier();
    InterlockedIncrement(reinterpret_cast<volatile LONG*>(&to.seq));
}
inline bool read(const Sample& from, Sample& to) {
    const auto seq = from.seq;
    if (seq & 1) return false;
    MemoryBarrier();
    memcpy(&to, &from, offsetof(Sample, vertices));
    const uint32_t v = to.verts <= Vertices ? to.verts : Vertices, t = to.tris <= Triangles ? to.tris : Triangles;
    memcpy(to.vertices, from.vertices, sizeof(V) * v);
    memcpy(to.triangles, from.triangles, sizeof(Tri) * t);
    MemoryBarrier();
    return seq == from.seq && !(to.seq & 1);
}
inline uint64_t now() {
    LARGE_INTEGER x;
    QueryPerformanceCounter(&x);
    return x.QuadPart;
}
inline uint64_t frequency() {
    LARGE_INTEGER x;
    QueryPerformanceFrequency(&x);
    return x.QuadPart;
}
inline bool fresh(uint64_t stamp, uint64_t t, uint64_t f) {
    return stamp && stamp <= t && t - stamp <= f / 20;
}
class Mapping {
    HANDLE h = nullptr;

public:
    Shared* data = nullptr;
    Mapping() = default;
    Mapping(const Mapping&) = delete;
    Mapping& operator=(const Mapping&) = delete;
    ~Mapping() { close(); }
    bool open(bool host) {
        if (data) return true;
        char name[160] = "Local\\EGTEST01_v002.KotorJABridge.meshsurface.v5", suffix[48]{};
        const auto n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
        if (n >= sizeof suffix) return false;
        for (unsigned i = 0; i < n; ++i)
            if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                  (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
                return false;
        if (n) {
            strcat_s(name, ".");
            strcat_s(name, suffix);
        }
        h = host ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name)
                 : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        const bool created = host && h && GetLastError() != ERROR_ALREADY_EXISTS;
        if (!h) return false;
        data = static_cast<Shared*>(switch08::ipc::map_slot(h, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                            "kja_mesh_surface_wire_MESHCOLL02_v001.h:79",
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
        if (h) CloseHandle(h);
        data = nullptr;
        h = nullptr;
    }
};
}
