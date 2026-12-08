#pragma once
// Versioned copy of kja_grip_win_GRIP01_v001.h for the GRIP02 mapping (Name2 / Version2). Same layout.
#include "kja_grip_GRIP02_v001.h"
#include "kja_npc_win_ENEMY01_v002.h"
#include <cctype>
namespace kja_grip {
struct Mapping2 {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    void close() {
        if (data) UnmapViewOfFile(data);
        if (handle) CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
    }
    bool open(bool writer) {
        if (!data) {
            char name[128]{}, suffix[48]{};
            strcpy_s(name, Name2);
            DWORD n = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof(suffix));
            if (n) {
                if (n >= sizeof(suffix)) return false;
                for (DWORD i = 0; i < n; ++i)
                    if (!isalnum(static_cast<unsigned char>(suffix[i])) && suffix[i] != '_') return false;
                strcat_s(name, ".");
                strcat_s(name, suffix);
            }
            bool created = false;
            if (writer) {
                handle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name);
                created = handle && GetLastError() != ERROR_ALREADY_EXISTS;
            } else
                handle = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
            if (!handle) return false;
            data = static_cast<Shared*>(switch08::ipc::map_slot(handle, data, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared),
                                                                "kja_grip_win_GRIP02_v001.h:22",
                                                                [this, writer] { return open(writer); }));
            if (!data) {
                close();
                return false;
            }
            if (created) {
                data->version = Version2;
                data->size = sizeof(Shared);
                MemoryBarrier();
                InterlockedExchange(reinterpret_cast<volatile LONG*>(&data->magic), Magic);
            }
        }
        MemoryBarrier();
        return data->magic == Magic && data->version == Version2 && data->size == sizeof(Shared);
    }
};
}
