#pragma once
// Seqlock rules (both sides):
//  1. Each side owns exactly one block (K2: shared.k2, JA: shared.ja) and never writes the other block or the 64-byte
//     header after creation.
//  2. The writer edits a PRIVATE copy during its frame and publishes it once per frame with write: seq -> odd
//     (InterlockedExchange), memcpy payload (bytes 4..end), seq -> next even (InterlockedExchange). No partial in-place
//     writes, ever.
//  3. The reader copies the whole peer block with read: up to 8 attempts; an odd or changed seq retries. On failure it
//     keeps its last good copy and counts a torn read. A copy is used only if it is fresh (qpc within KJA_STALE_MS of
//     now) and, for K2 data, host_epoch matches combat v4's host_epoch.
//  4. Publication order per frame: K2 runs its state machine, then publishes k2 (before render). JA runs KJA_NpcFrame,
//     publishes the pose v2 slots, then publishes ja with the SAME frame/qpc values as the slots.
//  5. Creation: whoever opens first creates the mapping zeroed, fills version/total_size/slots/casts/replies, then
//     publishes magic last with InterlockedExchange. Both sides validate with kja_npc::header_ok.
#include <windows.h>
#include <cstring>
#include "kja_npc_shared_ENEMY01_v002.h"
namespace kja_npc {
inline uint64_t now() {
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return uint64_t(v.QuadPart);
}
inline uint64_t frequency() {
    LARGE_INTEGER v;
    QueryPerformanceFrequency(&v);
    return uint64_t(v.QuadPart);
}
template <class T> bool read(const T& src, T& dst) {
    for (int n = 0; n < 8; ++n) {
        uint32_t s = src.seq;
        MemoryBarrier();
        if (s & 1u) {
            YieldProcessor();
            continue;
        }
        memcpy(&dst, &src, sizeof(T));
        MemoryBarrier();
        if (src.seq == s) return true;
    }
    return false;
}
template <class T> void write(T& dst, const T& src) {
    uint32_t s = dst.seq;
    if (s & 1u) ++s;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), LONG(s + 1u));
    memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&src) + 4, sizeof(T) - 4);
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), LONG(s + 2u));
}
struct Mapping {
    HANDLE handle = nullptr;
    kja_npc_shared* data = nullptr;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open() {
        if (!data) {
            char name[128] = KJA_NPC_NAME, suffix[48]{};
            DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
            if (n) {
                if (n >= sizeof(suffix)) return false;
                for (DWORD i = 0; i < n; ++i)
                    if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                          (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
                        return false;
                strcat_s(name, ".");
                strcat_s(name, suffix);
            }
            handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(kja_npc_shared), name);
            if (!handle) return false;
            const bool created = GetLastError() != ERROR_ALREADY_EXISTS;
            data = static_cast<kja_npc_shared*>(
                switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(kja_npc_shared),
                                        "kja_npc_win_ENEMY01_v002.h:47", [this] { return open(); }));
            if (!data) {
                close();
                return false;
            }
            if (created) {
                data->version = KJA_NPC_VERSION;
                data->total_size = sizeof(kja_npc_shared);
                data->slots = KJA_NPC_SLOTS;
                data->casts = KJA_NPC_CASTS;
                data->replies = KJA_NPC_REPLIES;
                MemoryBarrier();
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), LONG(KJA_NPC_MAGIC));
            }
        }
        MemoryBarrier();
        return header_ok(*data);
    }
};
}
