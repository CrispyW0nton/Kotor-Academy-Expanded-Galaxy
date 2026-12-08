//  SPDX-License-Identifier: GPL-2.0-only
//  original event and its presentation. The companion slot is valid only
//  for the same VFX02 session, epoch and projectile.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace kja_vfx_hit {
constexpr char name[] = "Local\\EGTEST01_v002.KotorJABridge.vfx03";
constexpr uint32_t magic = 0x33584656u, version = 3u, capacity = 128;
enum Kind : uint32_t { none = 0, door = 1, placeable = 2 };

#pragma pack(push, 8)
struct Hit {
    volatile uint32_t seq;
    uint32_t projectile;
    uint64_t session, qpc;
    uint32_t epoch, sim_ms, object, kind;
};
struct Shared {
    volatile LONG magic;
    uint32_t version, total_size, reserved;
    Hit hits[capacity];
};
#pragma pack(pop)
static_assert(sizeof(Hit) == 40 && sizeof(Shared) == 5136, "VFX03 impact ABI");

inline uint64_t clock() {
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return uint64_t(now.QuadPart);
}

struct Mapping {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    uint64_t next_open = 0;

    ~Mapping() { close(); }
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool creator) {
        if (data) return valid();
        const uint64_t now = GetTickCount64();
        if (now < next_open) return false;
        next_open = now + 250;
        char full[128] = {};
        strcpy_s(full, name);
        char suffix[48] = {};
        const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
        if (n >= sizeof suffix) return false;
        for (DWORD i = 0; i < n; ++i) {
            const char c = suffix[i];
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false;
        }
        if (n) {
            strcat_s(full, ".");
            strcat_s(full, suffix);
        }
        handle = creator ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), full)
                         : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, full);
        if (!handle) return false;
        const bool made = creator && GetLastError() != ERROR_ALREADY_EXISTS;
#if defined(CreateFileMappingA)
        switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared), "kja_vfx_VFX01_v003.h",
                                [this, creator] {
                                    next_open = 0;
                                    return open(creator);
                                });
#else
        data = static_cast<Shared*>(MapViewOfFile(handle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
#endif
        if (!data) {
            close();
            return false;
        }
        if (made) {
            data->version = version;
            data->total_size = sizeof(Shared);
            InterlockedExchange(&data->magic, LONG(magic));
        }
        if (valid()) return true;
        close();
        return false;
    }
    bool valid() const {
        if (!data || data->magic != LONG(magic)) return false;
        MemoryBarrier();
        return data->version == version && data->total_size == sizeof(Shared);
    }
    bool read(uint32_t projectile, Hit& out) const {
        if (!valid()) return false;
        const Hit& slot = data->hits[projectile % capacity];
        for (int i = 0; i != 8; ++i) {
            const uint32_t seq = slot.seq;
            MemoryBarrier();
            if (seq & 1u) continue;
            std::memcpy(&out, &slot, sizeof out);
            MemoryBarrier();
            if (seq == slot.seq) return out.projectile == projectile;
        }
        return false;
    }
    void write(const Hit& hit) {
        if (!valid()) return;
        Hit& slot = data->hits[hit.projectile % capacity];
        const uint32_t seq = (slot.seq + 1u) | 1u;
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&slot.seq), LONG(seq));
        std::memcpy(reinterpret_cast<char*>(&slot) + sizeof slot.seq,
                    reinterpret_cast<const char*>(&hit) + sizeof hit.seq, sizeof hit - sizeof hit.seq);
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&slot.seq), LONG(seq + 1u));
    }
};
}
