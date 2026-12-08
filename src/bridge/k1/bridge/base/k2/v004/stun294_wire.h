#pragma once
#include "stun294_policy.h"
#include <windows.h>
#include <cstring>
namespace stun294 {
struct Shared {
    uint32_t magic = 0, bytes = 0, version = 0, pid = 0;
    Message host[7], peer[7];
};
static_assert(sizeof(Shared) == 1472, "Stun294 sideband ABI");
struct Channel {
    HANDLE handle = nullptr;
    Shared* data = nullptr;
    uint64_t nextOpen = 0;

    bool open(bool host) {
        if (data) return true;
        const auto now = GetTickCount64();
        if (now < nextOpen) return false;
        nextOpen = now + 500;
        char name[128] = "Local\\EGTEST01_v002.KotorJABridge.HunterStun294.v1";
        char suffix[48]{};
        const auto count = GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX", suffix, sizeof suffix);
        if (count >= sizeof suffix) return false;
        for (unsigned i = 0; i < count; ++i) {
            const char c = suffix[i];
            if (!(c == '_' || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return false;
        }
        if (count) {
            strcat_s(name, ".");
            strcat_s(name, suffix);
        }
        constexpr DWORD access = FILE_MAP_READ | FILE_MAP_WRITE;
        handle = host ? CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Shared), name)
                      : OpenFileMappingA(access, FALSE, name);
        if (!handle) return false;
        const bool created = host && GetLastError() != ERROR_ALREADY_EXISTS;
        data = static_cast<Shared*>(MapViewOfFile(handle, access, 0, 0, sizeof(Shared)));
        constexpr uint32_t magic = 0x34394e53;
        if (data && created) {
            std::memset(data, 0, sizeof(Shared));
            data->bytes = sizeof(Shared);
            data->version = 1;
            data->pid = GetCurrentProcessId();
            MemoryBarrier();
            data->magic = magic;
        }
        if (data && data->magic == magic && data->bytes == sizeof(Shared) && data->version == 1 &&
            (!host || data->pid == GetCurrentProcessId()))
            return true;
        if (data) UnmapViewOfFile(data);
        CloseHandle(handle);
        data = nullptr;
        handle = nullptr;
        return false;
    }
};
}
