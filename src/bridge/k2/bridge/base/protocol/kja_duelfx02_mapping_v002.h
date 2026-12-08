#pragma once
#include <windows.h>
#include <cstdio>
#include "kja_duelfx02_protocol_v002.h"
namespace kja_duelfx02 {
// DUEL13M transport v5. A v4 peer opens "...DUELFX02.v4" and never shares this block; legacy_peer probes that name
// read-only so a mixed v4/v5 install logs `DUEL13M transport state=version_mismatch` instead of going silent.
enum class Wire : uint32_t {
    ok = 0,
    mapping_open_fail = 1,
    version_mismatch = 2,
    status_torn = 3,
    status_stale = 4,
    host_area = 5,
    legacy_peer = 6
};
inline const char* wire_name(Wire w) {
    static const char* const n[7] = {"ok",           "mapping_open_fail", "version_mismatch", "status_torn",
                                     "status_stale", "host_area",         "version_mismatch"};
    return n[unsigned(w) < 7 ? unsigned(w) : 0];
}
inline bool mapping_name(char* name, size_t cap, unsigned version) {
    sprintf_s(name, cap, "Local\\EGTEST01_v002.KotorJABridge.duelfx.DUELFX02.v%u", version);
    char suffix[48]{};
    const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
    if (n) {
        if (n >= sizeof(suffix)) return false;
        for (DWORD i = 0; i < n; ++i)
            if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                  (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
                return false;
        strcat_s(name, cap, ".");
        strcat_s(name, cap, suffix);
    }
    return true;
}
struct Mapping {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    Wire state = Wire::mapping_open_fail;
    uint32_t seen_version = 0;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open() {
        if (!data) {
            char name[128]{};
            if (!mapping_name(name, sizeof(name), Version)) {
                state = Wire::mapping_open_fail;
                return false;
            }
            handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name);
            if (!handle) {
                state = Wire::mapping_open_fail;
                return false;
            }
            const bool created = GetLastError() != ERROR_ALREADY_EXISTS;
            data = static_cast<Shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                                "kja_duelfx02_mapping_v002.h:21",
                                                                [this] { return open(); }));
            if (!data) {
                close();
                state = Wire::mapping_open_fail;
                return false;
            }
            if (created) {
                data->version = Version;
                data->bytes = sizeof(Shared);
                MemoryBarrier();
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), Magic);
            }
        }
        MemoryBarrier();
        seen_version = data->version;
        const bool ok = data->magic == Magic && data->version == Version && data->bytes == sizeof(Shared);
        state = ok ? Wire::ok : Wire::version_mismatch;
        return ok;
    }
    // Read-only probe of the v4 name: true when a v4 peer (13l JA or bridge) holds it. Never creates it.
    static bool legacy_peer() {
        char name[128]{};
        if (!mapping_name(name, sizeof(name), LegacyVersion)) return false;
        HANDLE h = OpenFileMappingA(FILE_MAP_READ, FALSE, name);
        if (!h) return false;
        bool found = false;
        if (const auto* p = static_cast<const uint32_t*>(MapViewOfFile(h, FILE_MAP_READ, 0, 0, 16))) {
            found = p[0] == Magic && p[1] == LegacyVersion;
            UnmapViewOfFile(p);
        }
        CloseHandle(h);
        return found;
    }
};
}
