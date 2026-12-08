#pragma once
#include <windows.h>
#include "MDUI13S1_policy_v003.h"
namespace kja_mdui13s1 {
// Dedicated sidecar; no changes to the common mapping, keymap signature or key compiler.
struct PadChannel {
    HANDLE handle = nullptr;
    PadPacket* data = nullptr;
    uint64_t retry_at = 0;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool writer, uint64_t ms) {
        if (data) return true;
        if (ms < retry_at) return false;
        retry_at = ms + 250;
        char name[128] = "Local\\EGTEST01_v002.KotorJABridge.MDUI13S1.pad.v1", suffix[48]{};
        const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
        if (n) {
            if (n >= sizeof(suffix)) return false;
            for (DWORD i = 0; i < n; ++i)
                if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
                      (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
                    return false;
            strcat_s(name, ".");
            strcat_s(name, suffix);
        }
        handle = writer ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(PadPacket), name)
                        : OpenFileMappingA(FILE_MAP_READ, FALSE, name);
        if (!handle) return false;
        data = static_cast<PadPacket*>(
            switch08::ipc::map_slot(handle, data, writer ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ, 0, 0, sizeof(PadPacket),
                                    "MDUI13S1_pad_wire_v003.h:19", [this, writer] {
                                        retry_at = 0;
                                        return open(writer, GetTickCount64());
                                    }));
        if (!data) {
            close();
            return false;
        }
        return true;
    }
    void write(const PadPacket& p) {
        if (!data) return;
        uint32_t s = data->seq;
        if (s & 1) ++s;
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->seq), s + 1);
        memcpy(reinterpret_cast<char*>(data) + 4, reinterpret_cast<const char*>(&p) + 4, sizeof(p) - 4);
        MemoryBarrier();
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->seq), s + 2);
    }
    bool read(PadPacket& p) const {
        if (!data) return false;
        for (int i = 0; i < 8; ++i) {
            const uint32_t s = data->seq;
            MemoryBarrier();
            if (s & 1) continue;
            memcpy(&p, data, sizeof(p));
            MemoryBarrier();
            if (s == data->seq && s == p.seq) return true;
        }
        return false;
    }
};
}
