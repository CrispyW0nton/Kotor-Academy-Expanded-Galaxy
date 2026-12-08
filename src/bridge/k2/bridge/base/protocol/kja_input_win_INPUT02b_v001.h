#pragma once
#include "kja_input_INPUT02b_v001.h"
#include <windows.h>
#include <cstring>
namespace kja_input02 {
inline void mapping_name(char (&name)[128]) {
    strcpy_s(name, KJA_INPUT_NAME);
    char suffix[48]{};
    const DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
    if (!n || n >= sizeof(suffix)) return;
    for (DWORD i = 0; i < n; ++i)
        if (!((suffix[i] >= 'a' && suffix[i] <= 'z') || (suffix[i] >= 'A' && suffix[i] <= 'Z') ||
              (suffix[i] >= '0' && suffix[i] <= '9') || suffix[i] == '_'))
            return;
    strcat_s(name, ".");
    strcat_s(name, suffix);
}
struct Channel {
    HANDLE handle = nullptr;
    kja_input_state* data = nullptr;
    uint64_t next_open = 0;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool writer, uint64_t ms) {
        if (data) return true;
        if (ms < next_open) return false;
        next_open = ms + 250;
        char name[128];
        mapping_name(name);
        handle =
            writer ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(kja_input_state), name)
                   : OpenFileMappingA(FILE_MAP_READ, FALSE, name);
        if (!handle) return false;
        data = static_cast<kja_input_state*>(
            switch08::ipc::map_slot(handle, data, writer ? FILE_MAP_ALL_ACCESS : FILE_MAP_READ, 0, 0,
                                    sizeof(kja_input_state), "kja_input_win_INPUT02b_v001.h:23", [this, writer] {
                                        next_open = 0;
                                        return open(writer, GetTickCount64());
                                    }));
        if (!data) {
            close();
            return false;
        }
        return true;
    }
    bool read(kja_input_state& out) const {
        if (!data) return false;
        for (int i = 0; i < 8; ++i) {
            const uint32_t seq = data->seq;
            MemoryBarrier();
            if (seq & 1) continue;
            memcpy(&out, data, sizeof(out));
            MemoryBarrier();
            if (seq == data->seq && seq == out.seq) return true;
        }
        return false;
    }
    void write(const kja_input_state& s) {
        if (!data) return;
        uint32_t seq = data->seq;
        if (seq & 1) ++seq;
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->seq), seq + 1);
        memcpy(reinterpret_cast<char*>(data) + 4, reinterpret_cast<const char*>(&s) + 4, sizeof(s) - 4);
        InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->seq), seq + 2);
    }
};
}
