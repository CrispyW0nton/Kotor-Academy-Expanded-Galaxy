#pragma once
// Included in kja_menuswitch02 and in the detached Win32 fixture.
namespace sw350 {
constexpr DWORD shares = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
constexpr ULONGLONG first_ms = 120000, cold_ms = 600000;
enum class Result { absent, waiting, granted, refused, stale, invalid };
struct Directory {
    HANDLE h = INVALID_HANDLE_VALUE;
    explicit Directory(const wchar_t* path) {
        h = CreateFileW(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        if (h != INVALID_HANDLE_VALUE &&
            (!GetFileInformationByHandle(h, &info) || !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
             (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))) {
            CloseHandle(h);
            h = INVALID_HANDLE_VALUE;
        }
    }
    ~Directory() {
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
};
inline bool regular(HANDLE h, BY_HANDLE_FILE_INFORMATION& info) {
    return GetFileType(h) == FILE_TYPE_DISK && GetFileInformationByHandle(h, &info) && info.nNumberOfLinks == 1 &&
           !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}
inline bool ask(const wchar_t* path, DWORD pid, const char* campaign) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    char raw[64]{};
    DWORD n = 0;
    int len = sprintf_s(raw, "%lu %s\n", pid, campaign);
    bool ok = len > 0 && WriteFile(h, raw, len, &n, nullptr) && n == DWORD(len) && FlushFileBuffers(h);
    if (!ok) discard(h);
    CloseHandle(h);
    return ok;
}
inline Result reply(const wchar_t* path) {
    HANDLE h = CreateFileW(path, GENERIC_READ, shares, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_SHARING_VIOLATION ? Result::absent : Result::invalid;
    }
    BY_HANDLE_FILE_INFORMATION info{};
    char raw[4]{};
    DWORD n = 0;
    bool ok = regular(h, info) && !info.nFileSizeHigh && info.nFileSizeLow == 3 &&
              ReadFile(h, raw, sizeof raw, &n, nullptr) && n == 3;
    CloseHandle(h);
    if (!ok) return Result::invalid;
    if (!memcmp(raw, "wt\n", 3)) return Result::waiting;
    if (!memcmp(raw, "no\n", 3)) return Result::refused;
    if (memcmp(raw, "ok\n", 3)) return Result::invalid;
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    const auto wall = ticks(now), stamp = ticks(info.ftLastWriteTime);
    return wall >= stamp && wall - stamp <= 30000000ULL ? Result::granted : Result::stale;
}
inline bool reason(const wchar_t* path, char (&line)[242]) {
    HANDLE h = CreateFileW(path, GENERIC_READ, shares, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION info{};
    DWORD n = 0;
    bool ok = regular(h, info) && !info.nFileSizeHigh && info.nFileSizeLow >= 2 && info.nFileSizeLow <= 241 &&
              ReadFile(h, line, sizeof line, &n, nullptr) && n == info.nFileSizeLow && line[n - 1] == '\n';
    CloseHandle(h);
    if (!ok) return false;
    for (DWORD i = 0; i < n - 1; ++i)
        if ((unsigned char)line[i] < 32 || (unsigned char)line[i] > 126) return false;
    line[n - 1] = 0;
    return true;
}
inline bool old_leaf(const wchar_t* s, const char* current) {
    if (wcsncmp(s, L"sw13_", 5) || wcslen(s) < 43) return false;
    bool matches = true;
    for (int i = 0; i < 32; ++i) {
        wchar_t c = s[5 + i];
        if (!(c >= L'0' && c <= L'9') && !(c >= L'a' && c <= L'f')) return false;
        matches = matches && c == current[i];
    }
    if (matches || s[37] != L'_' || s[38] < L'1' || s[38] > L'9') return false;
    const wchar_t* p = s + 38;
    while (*p >= L'0' && *p <= L'9') ++p;
    return p - s <= 48 && (!wcscmp(p, L".ask") || !wcscmp(p, L".reply") || !wcscmp(p, L".why"));
}
inline void sweep_old(const wchar_t* directory, const char* current) {
    Directory dir(directory);
    if (dir.h == INVALID_HANDLE_VALUE || wcslen(directory) + 76 >= MAX_PATH) return;
    FILETIME born{}, exit{}, kernel{}, user{};
    if (!GetProcessTimes(GetCurrentProcess(), &born, &exit, &kernel, &user)) return;
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%s\\sw13_*", directory);
    WIN32_FIND_DATAW fd{};
    HANDLE search = FindFirstFileW(path, &fd);
    if (search == INVALID_HANDLE_VALUE) return;
    do {
        if (!old_leaf(fd.cFileName, current)) continue;
        swprintf_s(path, L"%s\\%s", directory, fd.cFileName);
        HANDLE h = CreateFileW(path, FILE_READ_ATTRIBUTES | DELETE, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                               FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        BY_HANDLE_FILE_INFORMATION info{};
        if (regular(h, info) && ticks(info.ftLastWriteTime) < ticks(born)) {
            FILE_DISPOSITION_INFO del{};
            del.DeleteFile = TRUE;
            SetFileInformationByHandle(h, FileDispositionInfo, &del, sizeof del);
        }
        CloseHandle(h);
    } while (FindNextFileW(search, &fd));
    FindClose(search);
}
}
