#pragma once
#include <windows.h>
#include <cwchar>
#include <string>
#include "saber_rebuild_sha_SBR2_v001.h"

// This permits only the existing HEADTEX installer to attempt its three exact runtime byte checks. It is not a global
// compatibility or art-acceptance claim.
namespace kja_headreg {
inline constexpr const char* expected_config_sha256 =
    "e3ed88e062b9fa97ad7b24254c86eee4f65faccd6b7c91d93a2b74c4b1743922";
struct File {
    HANDLE h = INVALID_HANDLE_VALUE;
    ~File() {
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    File() = default;
};
inline bool file_matches(const wchar_t* path, const char* expected) noexcept {
    if (!path || !path[0] || !expected || std::strlen(expected) != 64) return false;
    File file;
    // Share reads only: an existing writer or concurrent replacement makes the exact configuration check fail, rather
    // than hashing a moving file.
    file.h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file.h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER length{};
    if (!GetFileSizeEx(file.h, &length) || length.QuadPart <= 0 || length.QuadPart > 2 * 1024 * 1024) return false;
    try {
        kja_sbr2_resources::Sha256 hash;
        unsigned char block[4096];
        LONGLONG total = 0;
        while (total < length.QuadPart) {
            DWORD read = 0;
            DWORD want = DWORD((std::min)(LONGLONG(sizeof(block)), length.QuadPart - total));
            if (!ReadFile(file.h, block, want, &read, nullptr) || read != want) return false;
            hash.update(block, read);
            total += read;
        }
        unsigned char extra = 0;
        DWORD read = 0;
        if (!ReadFile(file.h, &extra, 1, &read, nullptr) || read) return false;
        return hash.hex() == expected;
    } catch (...) {
        return false;
    }
}
inline bool current_registry() noexcept {
    wchar_t path[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    auto* slash = std::wcsrchr(path, L'\\');
    if (!slash) return false;
    const size_t left = MAX_PATH - size_t(slash + 1 - path);
    if (wcscpy_s(slash + 1, left, L"patch_config.toml")) return false;
    return file_matches(path, expected_config_sha256);
}
}
