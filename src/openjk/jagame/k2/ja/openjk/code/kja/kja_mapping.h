//  KJA bridge. GPL-2.0-only, like OpenJK. The protocol is included, never copied.
#pragma once
#include <windows.h>
#include <cmath>
#include <cstring>
#include <cstddef>
#include "kja_protocol.h"
#include "kja_scripted_DLG01_v001.h"

namespace kja {
// Test subprocesses may isolate both mappings without touching an active session.
// Production has no suffix and uses the exact contract names.
inline void mappingName(char (&name)[128], const char* base) {
    strcpy_s(name, base);
    char suffix[48] = {};
    DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
    if (!n || n >= sizeof(suffix)) return;
    for (DWORD i=0;i<n;++i) if (!((suffix[i]>='a' && suffix[i]<='z') ||
        (suffix[i]>='A' && suffix[i]<='Z') || (suffix[i]>='0' && suffix[i]<='9') || suffix[i]=='_')) return;
    strcat_s(name, "."); strcat_s(name, suffix);
}
static_assert(sizeof(kja_ja_block) == 312, "JA protocol ABI");
static_assert(sizeof(kja_k2_block) == 2456, "K2 protocol ABI");
static_assert(offsetof(kja_shared, k2) == 376 && sizeof(kja_shared) == 2832, "mapping ABI");

inline uint64_t now() { LARGE_INTEGER v; QueryPerformanceCounter(&v); return v.QuadPart; }
inline uint64_t frequency() { LARGE_INTEGER v; QueryPerformanceFrequency(&v); return v.QuadPart; }
inline bool fresh(const kja_k2_block& b) {
    const uint64_t t = now();
    return b.qpc && b.qpc <= t && t - b.qpc <= frequency() * KJA_STALE_MS / 1000;
}
inline bool live(const kja_k2_block& b) {
    const unsigned required = KJA_K2_RUNNING | KJA_K2_PASSTHROUGH | KJA_K2_FOREGROUND;
    return !kja_script_blocked(&b) && fresh(b) && (b.flags & required) == required && !(b.flags & KJA_K2_GUI_OPEN)
        && b.player_owner == KJA_OWNER_JA;
}
inline bool following(const kja_k2_block& b) {
    const auto s=kja_get_script(&b);
    return fresh(b) && (b.flags & KJA_K2_RUNNING) && b.player_owner == KJA_OWNER_K2
        && (s.tag!=KJA_SCRIPT_TAG || (s.flags&KJA_SCRIPT_FOLLOW_VALID));
}
inline bool finite(const kja_vec3& p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}

class Mapping {
    HANDLE handle = NULL;
    uint64_t openedAt = 0, retryAt = 0;
    const char* resource_failure(DWORD error,const char* permanent) {
        if(error!=ERROR_NOT_ENOUGH_MEMORY && error!=ERROR_OUTOFMEMORY &&
           error!=ERROR_NO_SYSTEM_RESOURCES && error!=ERROR_COMMITMENT_LIMIT)return permanent;
        retryAt=now()+frequency();return "";
    }
public:
    kja_shared* data = nullptr;
    ~Mapping() { close(); }
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr; handle = NULL;
    }
    // null = ready, empty string = creator still initializing, otherwise failure.
    const char* open() {
        if (!handle) {
            if(now()<retryAt)return "";
            char name[128]; mappingName(name, KJA_SHM_NAME);
            handle = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE,
                0, sizeof(kja_shared), name);
            if (!handle) return resource_failure(GetLastError(),"CreateFileMapping failed");
            const bool created = GetLastError() != ERROR_ALREADY_EXISTS;
            data = static_cast<kja_shared*>(MapViewOfFile(handle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(kja_shared)));
            if (!data) { const DWORD error=GetLastError();close();return resource_failure(error,"mapping is too small or inaccessible"); }
            openedAt = now();
            if (created) {
                // A new pagefile mapping is zeroed by Windows. Never clear an existing block.
                data->version = KJA_VERSION;
                data->total_size = sizeof(kja_shared);
                data->creator = 2;
                data->units_per_metre = KJA_DEFAULT_UNITS_PER_METRE;
                data->feet_offset_units = KJA_DEFAULT_FEET_OFFSET;
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), KJA_MAGIC);
            }
        }
        MemoryBarrier();
        if (!data->magic) {
            // A preempted creator has not published version, size or scale.
            // Release an orphaned page periodically without disabling Live.
            if (now() - openedAt >= frequency() / 4) close();
            return "";
        }
        if (data->magic != KJA_MAGIC || data->version != KJA_VERSION || data->total_size != sizeof(kja_shared))
            return "magic/version/total_size mismatch";
        if (!std::isfinite(data->units_per_metre) || data->units_per_metre <= 0
            || !std::isfinite(data->feet_offset_units)) return "invalid scale/feet offset";
        return nullptr;
    }
    bool read(kja_k2_block& out) const {
        if (!data) return false;
        for (int i = 0; i < 8; ++i) {
            uint32_t seq = data->k2.seq;
            MemoryBarrier();
            if (seq & 1) continue;
            memcpy(&out, &data->k2, sizeof(out));
            MemoryBarrier();
            if (seq == data->k2.seq) return true;
        }
        return false;
    }
    void publish(const kja_ja_block& out) {
        // Recover an odd sequence left by a terminated previous JA writer.
        uint32_t seq = data->ja.seq;
        if (seq & 1) ++seq;
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->ja.seq), seq + 1);
        memcpy(reinterpret_cast<char*>(&data->ja) + 4, reinterpret_cast<const char*>(&out) + 4, sizeof(out) - 4);
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->ja.seq), seq + 2);
    }
};
}
