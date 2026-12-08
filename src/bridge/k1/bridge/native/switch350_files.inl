// All callers run on the menu thread. The launcher publishes replies by rename.
constexpr DWORD reply_sharing = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
enum class Reply350 { absent, waiting, granted, refused };
inline bool switch350_plain(const BY_HANDLE_FILE_INFORMATION& info) {
    return info.nNumberOfLinks == 1 &&
           !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE));
}
inline bool switch350_read(const wchar_t* file, char* text, DWORD capacity, DWORD& used, FILETIME& written,
                           bool& transient) {
    transient = false;
    HANDLE h =
        CreateFileW(file, GENERIC_READ, reply_sharing, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        const auto e = GetLastError();
        transient = e == ERROR_FILE_NOT_FOUND || e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION;
        return false;
    }
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileInformationByHandle(h, &info) && switch350_plain(info) && !info.nFileSizeHigh &&
                    info.nFileSizeLow <= capacity && ReadFile(h, text, capacity, &used, nullptr) &&
                    used == info.nFileSizeLow;
    written = info.ftLastWriteTime;
    CloseHandle(h);
    return ok;
}
inline Reply350 switch350_reply(const wchar_t* file) {
    char bytes[3]{};
    DWORD size = 0;
    FILETIME written{}, now{};
    bool transient = false;
    if (!switch350_read(file, bytes, sizeof(bytes), size, written, transient))
        return transient ? Reply350::absent : Reply350::refused;
    if (size != 3) return Reply350::refused;
    if (!memcmp(bytes, "wt\n", 3)) return Reply350::waiting;
    if (memcmp(bytes, "ok\n", 3)) return Reply350::refused;
    GetSystemTimeAsFileTime(&now);
    const auto wall = ticks(now), stamp = ticks(written);
    return wall >= stamp && wall - stamp <= 30000000ULL ? Reply350::granted : Reply350::refused;
}
inline bool switch350_reason(const wchar_t* file, char (&line)[242]) {
    DWORD size = 0;
    FILETIME unused{};
    bool transient = false;
    if (!switch350_read(file, line, 241, size, unused, transient) || size < 2 || line[size - 1] != '\n') return false;
    for (DWORD i = 0; i + 1 < size; ++i)
        if (line[i] < ' ' || static_cast<unsigned char>(line[i]) > 126) return false;
    line[size - 1] = 0;
    return true;
}
inline bool switch350_old_name(const wchar_t* leaf, const char* active) {
    const size_t len = wcslen(leaf);
    if (len < 43 || len > 54 || wcsncmp(leaf, L"sw13_", 5) || leaf[37] != L'_') return false;
    bool same = true;
    for (unsigned i = 0; i < 32; ++i) {
        wchar_t c = leaf[5 + i];
        if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f'))) return false;
        same = same && c == static_cast<unsigned char>(active[i]);
    }
    if (same || leaf[38] < L'1' || leaf[38] > L'9') return false;
    unsigned i = 38;
    while (leaf[i] >= L'0' && leaf[i] <= L'9') ++i;
    return i <= 48 && (!wcscmp(leaf + i, L".ask") || !wcscmp(leaf + i, L".reply") || !wcscmp(leaf + i, L".why"));
}
inline void switch350_sweep(const wchar_t* directory, const Session03& current) {
    if (!current.extended || !current.launch || !directory[0] || wcslen(directory) + 58 >= MAX_PATH) return;
    HANDLE dir = CreateFileW(directory, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (dir == INVALID_HANDLE_VALUE) return;
    BY_HANDLE_FILE_INFORMATION di{};
    if (GetFileInformationByHandle(dir, &di) && (di.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
        !(di.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
        wchar_t path[MAX_PATH]{};
        swprintf_s(path, L"%s\\sw13_*", directory);
        WIN32_FIND_DATAW entry{};
        HANDLE find = FindFirstFileW(path, &entry);
        if (find != INVALID_HANDLE_VALUE) {
            do {
                if (!switch350_old_name(entry.cFileName, current.nonce)) continue;
                swprintf_s(path, L"%s\\%s", directory, entry.cFileName);
                HANDLE file = CreateFileW(path, DELETE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                          FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
                if (file == INVALID_HANDLE_VALUE) continue;
                BY_HANDLE_FILE_INFORMATION info{};
                if (GetFileInformationByHandle(file, &info) && switch350_plain(info) &&
                    ticks(info.ftLastWriteTime) < current.launch) {
                    FILE_DISPOSITION_INFO remove{TRUE};
                    SetFileInformationByHandle(file, FileDispositionInfo, &remove, sizeof(remove));
                }
                CloseHandle(file);
            } while (FindNextFileW(find, &entry));
            FindClose(find);
        }
    }
    CloseHandle(dir);
}
