#pragma once
#include "kja_playdroid_PLAYDROID01_v001.h"
#include <windows.h>
namespace kja_playdroid {
struct Channel {
    HANDLE handle = nullptr;
    Packet* data = nullptr;
    uint64_t retry = 0;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool writer, uint64_t ms) {
        if (data) return true;
        if (ms < retry) return false;
        retry = ms + 250;
        char name[128];
        strcpy_s(name, mapping_name);
        char suffix[48]{};
        const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (n && n < sizeof(suffix)) {
            bool ok = true;
            for (DWORD i = 0; i < n; ++i)
                if (!((lower(suffix[i]) >= 'a' && lower(suffix[i]) <= 'z') || (suffix[i] >= '0' && suffix[i] <= '9') ||
                      suffix[i] == '_'))
                    ok = false;
            if (!ok) return false;
            strcat_s(name, ".");
            strcat_s(name, suffix);
        } else if (n)
            return false;
        handle = writer ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Packet), name)
                        : OpenFileMappingA(FILE_MAP_READ, FALSE, name);
        if (!handle) return false;
        data = static_cast<Packet*>(switch08::ipc::map_slot(handle, data, writer ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ,
                                                            0, 0, sizeof(Packet),
                                                            "kja_playdroid_win_PLAYDROID01_v001.h:17", [this, writer] {
                                                                retry = 0;
                                                                return open(writer, GetTickCount64());
                                                            }));
        if (!data) {
            close();
            return false;
        }
        return true;
    }
    bool read(Packet& p) const {
        if (!data) return false;
        for (int i = 0; i < 8; ++i) {
            const uint32_t s = data->seq;
            MemoryBarrier();
            if (s & 1) continue;
            memcpy(&p, data, sizeof(p));
            MemoryBarrier();
            if (s == data->seq && p.seq == s) return true;
        }
        return false;
    }
    void write(const Packet& p) {
        if (!data) return;
        uint32_t s = data->seq;
        if (s & 1) ++s;
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->seq), s + 1);
        memcpy(reinterpret_cast<char*>(data) + 4, reinterpret_cast<const char*>(&p) + 4, sizeof(p) - 4);
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->seq), s + 2);
    }
};
}
