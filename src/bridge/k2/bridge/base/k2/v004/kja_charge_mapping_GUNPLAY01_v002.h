#pragma once
#include <windows.h>
#include "kja_charge_feedback_GUNPLAY01_v002.h"
namespace kja_charge_feedback {
inline bool name(char (&out)[128]) {
    strcpy_s(out, MappingName);
    char suffix[48]{};
    const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
    if (n >= sizeof(suffix)) return false;
    for (DWORD i = 0; i < n; ++i)
        if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
              (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
            return false;
    if (n) {
        strcat_s(out, ".");
        strcat_s(out, suffix);
    }
    return true;
}
template <class T> inline void publish(Cell<T>& to, const T& value) {
    auto seq = reinterpret_cast<volatile LONG*>(&to.sequence);
    InterlockedIncrement(seq);
    MemoryBarrier();
    std::memcpy(&to.value, &value, sizeof(value));
    MemoryBarrier();
    InterlockedIncrement(seq);
}
template <class T> inline bool read(const Cell<T>& from, T& out) {
    for (int i = 0; i < 8; ++i) {
        const LONG first = InterlockedCompareExchange(
            const_cast<volatile LONG*>(reinterpret_cast<const volatile LONG*>(&from.sequence)), 0, 0);
        if (first & 1) continue;
        MemoryBarrier();
        T v;
        std::memcpy(&v, &from.value, sizeof(v));
        MemoryBarrier();
        const LONG last = InterlockedCompareExchange(
            const_cast<volatile LONG*>(reinterpret_cast<const volatile LONG*>(&from.sequence)), 0, 0);
        if (first == last && !(last & 1)) {
            out = v;
            return true;
        }
    }
    return false;
}
struct Map {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool host) {
        if (data) return data->magic == Magic && data->version == Version && data->bytes == sizeof(Shared);
        char key[128]{};
        if (!name(key)) return false;
        bool created = false;
        if (host) {
            handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), key);
            created = handle && GetLastError() != ERROR_ALREADY_EXISTS;
        } else
            handle = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, key);
        if (!handle) return false;
        if (host && !created) {
            close();
            return false;
        } // never adopt a foreign/stale producer
        data = static_cast<Shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                            "kja_charge_mapping_GUNPLAY01_v002.h:33",
                                                            [this, host] { return open(host); }));
        if (!data) {
            close();
            return false;
        }
        if (created) {
            std::memset(data, 0, sizeof(*data));
            data->version = Version;
            data->bytes = sizeof(Shared);
            MemoryBarrier();
            InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), LONG(Magic));
        }
        if (data->magic != Magic || data->version != Version || data->bytes != sizeof(Shared)) {
            close();
            return false;
        }
        return true;
    }
};
}
