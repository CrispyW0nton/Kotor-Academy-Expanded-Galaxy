#pragma once
#include <windows.h>
#include "kja_vfx_VFX01_v002.h"
namespace kja_vfx {
inline uint64_t clock() {
    LARGE_INTEGER n;
    QueryPerformanceCounter(&n);
    return n.QuadPart;
}
inline bool fresh(uint64_t q) {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    uint64_t n = clock();
    return q && q <= n && n - q <= uint64_t(f.QuadPart) * 250 / 1000;
}
template <class T> bool read(const T& src, T& out) {
    for (int i = 0; i < 8; ++i) {
        uint32_t s = src.seq;
        MemoryBarrier();
        if (s & 1) continue;
        memcpy(&out, &src, sizeof(T));
        MemoryBarrier();
        if (s == src.seq) return true;
    }
    return false;
}
template <class T> void write(T& dst, const T& src) {
    uint32_t s = dst.seq;
    if (s & 1) ++s;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), s + 1);
    memcpy(reinterpret_cast<char*>(&dst) + 4, reinterpret_cast<const char*>(&src) + 4, sizeof(T) - 4);
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&dst.seq), s + 2);
}
struct Mapping {
    HANDLE handle = nullptr;
    kja_vfx_shared* data = nullptr;
    ~Mapping() { close(); }
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool creator) {
        if (data) return valid();
        char name[128] = KJA_VFX_NAME, suffix[48] = {};
        DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, 48);
        if (n && n < 48) {
            bool ok = true;
            for (DWORD i = 0; i < n; ++i)
                if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                      (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
                    ok = false;
            if (!ok) return false;
            strcat_s(name, ".");
            strcat_s(name, suffix);
        } else if (n)
            return false;
        handle =
            creator ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(kja_vfx_shared), name)
                    : OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!handle) return false;
        bool made = creator && GetLastError() != ERROR_ALREADY_EXISTS;
        data = static_cast<kja_vfx_shared*>(
            switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(kja_vfx_shared),
                                    "kja_vfx_mapping_VFX01_v002.h:27", [this, creator] { return open(creator); }));
        if (!data) {
            close();
            return false;
        }
        if (made) {
            data->version = KJA_VFX_VERSION;
            data->total_size = sizeof(*data);
            InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), KJA_VFX_MAGIC);
        }
        if (!valid()) {
            close();
            return false;
        }
        return true;
    }
    bool valid() const {
        return data && data->magic == KJA_VFX_MAGIC && data->version == KJA_VFX_VERSION &&
               data->total_size == sizeof(*data);
    }
    bool active(kja_vfx_request& r) const {
        return valid() && read(data->request, r) && fresh(r.qpc) && (r.flags & KJA_VFX_ACTIVE);
    }
};
}
