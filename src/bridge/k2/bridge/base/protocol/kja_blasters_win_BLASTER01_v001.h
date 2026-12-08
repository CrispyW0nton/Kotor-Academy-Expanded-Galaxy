#pragma once
#include "kja_combat_win_CB01_v001.h"
#include "kja_blasters_BLASTER01_v001.h"
namespace kja_blaster {
struct Mapping {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open() {
        if (!data) {
            char name[128] = "Local\\EGTEST01_v002.KotorJABridge.blasters.v1", suffix[48]{};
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
            handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name);
            if (!handle) return false;
            bool created = GetLastError() != ERROR_ALREADY_EXISTS;
            data = (Shared*)switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                    "kja_blasters_win_BLASTER01_v001.h:16", [this] { return open(); });
            if (!data) {
                close();
                return false;
            }
            if (created) {
                data->version = 1;
                data->bytes = sizeof(Shared);
                InterlockedExchange((volatile LONG*)&data->magic, Tag);
            }
        }
        MemoryBarrier();
        return data->magic == Tag && data->version == 1 && data->bytes == sizeof(Shared);
    }
};
}
