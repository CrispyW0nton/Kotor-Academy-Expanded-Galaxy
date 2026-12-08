/*  MOD01b additive protocol v2, GPL-2.0-only. No existing reserved word is reused.
 * v1: EQ12 K2[0..25], DL13 K2[26..29]; EQ12 JA[0..19], DL13 JA[20..30],
 * ST01 JA[31]. THROWNATIVE uses entity 63. Pose/combat/VFX have other mappings.
 * Three single-writer seqlocks: K2 request, JA engine queue, JA game readiness.
 */
#pragma once
#include "kja_protocol.h"
#include <string.h>
#include "kja_module_core_MOD01b_v001.h"
#define KJA_MOD_NAME "Local\\EGTEST01_v002.KotorJABridge.module.MOD01.v1"
#define KJA_MOD_MAGIC 0x31444f4du
#define KJA_MOD_VERSION 2u
#define KJA_MOD_OBJECTS 1024u
enum { KJA_MOD_ENABLED = 1, KJA_MOD_LOAD_FINISHED = 2, KJA_MOD_OBJECTS_VALID = 4 };
enum {
    KJA_MOD_IDLE = 0,
    KJA_MOD_QUEUED = 1,
    KJA_MOD_READY = 2,
    KJA_MOD_MISSING = 3,
    KJA_MOD_BAD_REQUEST = 4,
    KJA_MOD_SPAWN_SOLID = 5,
    KJA_MOD_OBJECT_MISMATCH = 6,
    KJA_MOD_STALE = 7,
    KJA_MOD_NO_COLLISION = 8,
    KJA_MOD_VERSION_MISMATCH = 9,
    KJA_MOD_DISABLED = 10,
    KJA_MOD_UNQUALIFIED = 11
};
enum { KJA_MOD_DOOR = 1, KJA_MOD_PLACEABLE = 2 };
#pragma pack(push, 8)
struct kja_mod_object {
    uint32_t object_id, kind, open_state, appearance;
    kja_vec3 position;
    float yaw;
    uint32_t tag_hash, resref_hash, git_index, flags, target_state, locked, reserved[2];
};
struct kja_mod_request {
    volatile uint32_t seq;
    uint32_t frame;
    uint64_t qpc;
    uint32_t epoch, area_id, flags, object_count;
    char module[32];
    kja_vec3 spawn;
    float yaw;
    float spawn_search_m, door_open_at;
    uint32_t hold_timeout_ms, settings_flags;
    kja_mod_object objects[KJA_MOD_OBJECTS];
};
struct kja_mod_status {
    volatile uint32_t seq;
    uint32_t epoch;
    uint64_t qpc;
    uint32_t state, host_frame, matched_objects, missing_objects;
    char map[32];
    kja_vec3 spawn;
    uint32_t reserved;
};
struct kja_mod_shared {
    uint32_t magic, version, total_size, reserved[13];
    kja_mod_request request;
    kja_mod_status engine, game;
};
#pragma pack(pop)
inline bool kja_mod_name_valid(const char* p) {
    for (unsigned i = 0; i < 32; ++i) {
        unsigned c = (unsigned char)p[i];
        if (!c) return i > 0 && i <= 16;
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    }
    return false;
}
inline bool kja_mod_identity(const kja_mod_request& r, const kja_mod_status& s) {
    if (!kja_mod_name_valid(r.module) || s.epoch != r.epoch || s.state != KJA_MOD_READY) return false;
    const std::string expected = kja_modb::map_name(r.module);
    return memchr(s.map, 0, sizeof(s.map)) && strcmp(expected.c_str(), s.map) == 0;
}
static_assert(sizeof(kja_mod_object) == 64, "MOD01 object ABI");
static_assert(sizeof(kja_mod_request) == 65632, "MOD01 request ABI");
static_assert(sizeof(kja_mod_status) == 80, "MOD01 status ABI");
static_assert(sizeof(kja_mod_shared) == 65856, "MOD01 mapping ABI");

#ifdef _WIN32
#include <windows.h>
#include <cmath>
namespace kja_mod {
inline uint64_t now() {
    LARGE_INTEGER n;
    QueryPerformanceCounter(&n);
    return n.QuadPart;
}
inline uint64_t freq() {
    LARGE_INTEGER n;
    QueryPerformanceFrequency(&n);
    return n.QuadPart;
}
inline bool fresh(uint64_t qpc) {
    auto n = now();
    return qpc && qpc <= n && n - qpc <= freq() * KJA_STALE_MS / 1000;
}
template <class T> bool read(const T& src, T& dst) {
    for (int i = 0; i < 8; ++i) {
        uint32_t s = src.seq;
        MemoryBarrier();
        if (s & 1) continue;
        memcpy(&dst, &src, sizeof(T));
        MemoryBarrier();
        if (src.seq == s) return true;
    }
    return false;
}
template <class T> void put(T& dst, const T& src) {
    uint32_t s = dst.seq;
    if (s & 1) ++s;
    InterlockedExchange((volatile LONG*)&dst.seq, s + 1);
    memcpy((char*)&dst + 4, (const char*)&src + 4, sizeof(T) - 4);
    InterlockedExchange((volatile LONG*)&dst.seq, s + 2);
}
inline bool pose_valid(const kja_mod_request& r) {
    return std::isfinite(r.spawn.x) && std::isfinite(r.spawn.y) && std::isfinite(r.spawn.z) && std::isfinite(r.yaw);
}
class Mapping {
    HANDLE handle = nullptr;

public:
    kja_mod_shared* data = nullptr;
    bool incompatible = false;
    ~Mapping() { close(); }
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool create) {
        if (!handle) {
            char name[128] = KJA_MOD_NAME, suffix[48]{};
            DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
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
            handle = create ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                                 sizeof(kja_mod_shared), name)
                            : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
            if (!handle) return false;
            bool made = create && GetLastError() != ERROR_ALREADY_EXISTS;
            data = (kja_mod_shared*)switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0,
                                                            sizeof(kja_mod_shared), "kja_module_MOD01b_v001.h:89",
                                                            [this, create] { return open(create); });
            if (!data) {
                incompatible = true;
                close();
                return false;
            }
            if (made) {
                data->version = KJA_MOD_VERSION;
                data->total_size = sizeof(*data);
                InterlockedExchange((volatile LONG*)&data->magic, KJA_MOD_MAGIC);
            }
        }
        MemoryBarrier();
        incompatible =
            data->magic != KJA_MOD_MAGIC || data->version != KJA_MOD_VERSION || data->total_size != sizeof(*data);
        return !incompatible;
    }
};
}
#endif
