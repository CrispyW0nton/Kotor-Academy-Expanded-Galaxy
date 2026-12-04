#pragma once
#include <windows.h>
#include <cwchar>
#include <cstdio>

// A paired install places the peer in ja/ (or ja/base/) beside game/.
// Resolve wide defaults from the loaded DLL. Existing explicit cvars keep their encoding.
namespace kja_paths347 {
inline wchar_t* last_separator(wchar_t* path) {
    wchar_t* last = nullptr;
    for (; *path; ++path) if (*path == L'\\') last = path;
    return last;
}
inline bool base_directory(const wchar_t* name) {
    constexpr wchar_t base[] = L"base";
    for (unsigned i = 0; i != 4; ++i) {
        if (name[i] != base[i] && name[i] != base[i] - 32) return false;
    }
    return !name[4];
}
inline HMODULE loaded(const char* name) {
    HMODULE module = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, name, &module);
    return module;
}
inline bool beside_peer(wchar_t (&path)[32768], const wchar_t* tail, bool game) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCSTR>(&beside_peer), &self)) return false;
    const auto filename = reinterpret_cast<decltype(&GetModuleFileNameW)>(
        GetProcAddress(loaded("kernel32.dll"), "GetModuleFileNameW"));
    const DWORD length = filename ? filename(self, path, 32768) : 0;
    if (!length || length >= 32768) return false;
    wchar_t* slash = last_separator(path);
    if (!slash) return false;
    *slash = 0;
    if (game) {
        slash = last_separator(path);
        if (!slash) return false;
        if (base_directory(slash + 1)) {
            *slash = 0;
            slash = last_separator(path);
            if (!slash) return false;
        }
        *slash = 0;
    }
    const size_t used = size_t(slash - path);
    const size_t count = wcslen(tail);
    if (used + count >= 32768) return false;
    memcpy(slash, tail, (count + 1) * sizeof(wchar_t));
    return true;
}
struct Profile {
    const char* override_path;
    wchar_t path[32768]{};
    decltype(&GetPrivateProfileIntW) read_wide = nullptr;
    Profile(const char* setting, const wchar_t* tail) : override_path(setting) {
        if ((!setting || !*setting) && beside_peer(path, tail, true)) {
            read_wide = reinterpret_cast<decltype(read_wide)>(
                GetProcAddress(loaded("kernel32.dll"), "GetPrivateProfileIntW"));
        }
    }
    UINT get(const char* key, const wchar_t* wide, int fallback) const {
        if (override_path && *override_path) return GetPrivateProfileIntA("kja", key, fallback, override_path);
        return read_wide ? read_wide(L"kja", wide, fallback, path) : fallback;
    }
    const char* label() const { return override_path && *override_path ? override_path : "paired game"; }
};
inline FILE* open_dump(FILE* (__cdecl* narrow_open)(const char*, const char*)) {
    wchar_t path[32768];
    if (!beside_peer(path, L"\\nofreeentities.txt", false)) return nullptr;
    char ascii[32768];
    size_t i = 0;
    for (; path[i] && path[i] < 128; ++i) ascii[i] = static_cast<char>(path[i]);
    if (!path[i]) {
        ascii[i] = 0;
        return narrow_open(ascii, "w");
    }
    using Open = FILE* (__cdecl*)(const wchar_t*, const wchar_t*);
    const auto open = reinterpret_cast<Open>(GetProcAddress(loaded("ucrtbase.dll"), "_wfopen"));
    return open ? open(path, L"w") : nullptr;
}
}

