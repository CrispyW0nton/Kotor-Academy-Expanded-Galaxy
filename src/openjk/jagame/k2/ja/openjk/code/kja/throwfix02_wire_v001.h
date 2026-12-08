#pragma once
#include "throwfix02_policy_v001.h"
#include <windows.h>
#include <cstring>
#include <cstdio>

namespace kja_throwfix02 {
constexpr LONG magic = 0x544a4136;
struct Point { float x, y, z; };
struct Target { uint32_t id, generation; };
struct Contact {
    uint64_t qpc;
    Point point, old_root, old_tip, root, tip;
    uint32_t blade;
};
struct Grant {
    uint64_t host, stamp, expires;
    uint32_t token, player, area, item, count, rank, held, stop;
    uint64_t live_targets;
    Target targets[kja_throwfix06::contacts];
};
struct Echo {
    uint64_t host, stamp;
    uint32_t player, area, item, ready, token, outbound;
    End terminal;
    uint64_t contacts;
    Contact hits[kja_throwfix06::contacts];
};
template<class T> struct alignas(8) Slot {
    volatile LONG seq;
    LONG pad;
    T value;
};
struct Shared {
    volatile LONG tag;
    uint32_t bytes;
    alignas(8) uint64_t host;
    Slot<Grant> grant;
    Slot<Echo> echo;
};
static_assert(sizeof(Contact) == 72 && sizeof(Grant) == 576 &&
              sizeof(Echo) == 4664 && sizeof(Shared) == 5272, "x86/x64 wire layout");

template<class T> bool read(Slot<T>& slot, T& result) {
    const LONG first = InterlockedCompareExchange(&slot.seq, 0, 0);
    if (first & 1) return false;
    MemoryBarrier();
    std::memcpy(&result, &slot.value, sizeof(T));
    MemoryBarrier();
    return first == InterlockedCompareExchange(&slot.seq, 0, 0);
}

template<class T> void publish(Slot<T>& slot, const T& value) {
    InterlockedIncrement(&slot.seq);
    MemoryBarrier();
    std::memcpy(&slot.value, &value, sizeof(T));
    MemoryBarrier();
    InterlockedIncrement(&slot.seq);
}

struct Link {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    uint64_t retry_at = 0;

    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }

    bool open(bool owner) {
        if (data) return data->tag == magic && data->bytes == sizeof(Shared);
        const uint64_t now = GetTickCount64();
        if (now < retry_at) return false;
        retry_at = now + 200;
        char suffix[48]{};
        const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (n >= sizeof(suffix)) return false;
        for (DWORD i = 0; i < n; ++i) {
            const char c = suffix[i];
            if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
                !(c >= '0' && c <= '9') && c != '_') return false;
        }
        char name[96]{};
        std::snprintf(name, sizeof(name), "Local\\KotorJABridge.ThrowFix06.v1%s%s", n ? "." : "", suffix);
        if (owner) {
            handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                        DWORD(sizeof(Shared)), name);
            if (handle && GetLastError() == ERROR_ALREADY_EXISTS) {
                close();
                return false;
            }
        } else {
            handle = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        }
        if (!handle) return false;
        data = static_cast<Shared*>(MapViewOfFile(handle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
        if (!data) {
            close();
            return false;
        }
        if (owner) {
            data->bytes = sizeof(Shared);
            data->host = (now << 20) ^ GetCurrentProcessId();
            InterlockedExchange(&data->tag, magic);
        }
        if (data->tag == magic && data->bytes == sizeof(Shared)) return true;
        close();
        return false;
    }
};

// Isolated visual snapshot. The paid grant, echo and their ABI remain the gameplay owner's.
struct SaberImage {
    uint64_t host, stamp;
    uint32_t token, player, area, item, entity, active;
    Point origin, angles; // absolute KOTOR metres; stock JA pitch/yaw/roll in degrees
};
static_assert(sizeof(SaberImage) == 64 && sizeof(Slot<SaberImage>) == 72, "paired presentation ABI");

struct SaberImageLink {
    HANDLE handle = nullptr;
    Slot<SaberImage>* slot = nullptr;
    uint64_t identity = 0;
    void close() {
        if (slot) UnmapViewOfFile(slot);
        if (handle) CloseHandle(handle);
        slot = nullptr;
        handle = nullptr;
        identity = 0;
    }
    ~SaberImageLink() { close(); }
    bool open(uint64_t host, bool writer) {
        if (slot && identity == host) return true;
        close();
        if (!host) return false;
        char key[96]{};
        std::snprintf(key, sizeof(key), "Local\\KJA.SaberThrow02.v1.%016llx",
                      static_cast<unsigned long long>(host));
        // The receiving endpoint owns no writer. A restarted peer can recover an odd sequence.
        handle = writer ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                             0, sizeof(Slot<SaberImage>), key)
                        : OpenFileMappingA(FILE_MAP_READ, FALSE, key);
        if (!handle) return false;
        slot = static_cast<Slot<SaberImage>*>(MapViewOfFile(handle,
            writer ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ, 0, 0, sizeof(Slot<SaberImage>)));
        if (!slot) { close(); return false; }
        identity = host;
        if (writer && (slot->seq & 1)) InterlockedIncrement(&slot->seq);
        return true;
    }
    // InterlockedCompareExchange would write to the consumer's read-only mapping.
    bool sample(SaberImage& out) const {
        if (!slot) return false;
        const LONG seq = slot->seq;
        if (seq & 1) return false;
        MemoryBarrier();
        std::memcpy(&out, &slot->value, sizeof(out));
        MemoryBarrier();
        return seq == slot->seq;
    }
};
inline bool matching_image(const SaberImage& image, const Grant& grant, uint64_t now) {
    return image.active == 1 && image.host && image.host == grant.host &&
           image.token && image.token == grant.token && image.player == grant.player &&
           image.area == grant.area && image.item == grant.item && image.entity &&
           image.stamp && image.stamp <= now && now - image.stamp <= 120 && now < grant.expires;
}

constexpr bool fresh(uint64_t stamp, uint64_t now) {
    return stamp && now >= stamp && now - stamp <= peer_age_ms;
}
}
