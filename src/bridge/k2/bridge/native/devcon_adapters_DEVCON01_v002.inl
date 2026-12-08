// Runtime file/telemetry adapters. All paths are fixed or validated resrefs.
std::vector<std::string> devcon_base_resources;
kja_devcon_v2::ArchiveCache devcon_archive_cache;
std::string devcon_catalog_module;
uint64_t devcon_catalog_checked = 0;
bool devcon_catalog_started = false;
kja_devcon_v2::FileStamp devcon_file_stamp(const std::wstring& file) {
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &a) ||
        (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        return {};
    return {true, (uint64_t(a.nFileSizeHigh) << 32) | a.nFileSizeLow,
            (uint64_t(a.ftLastWriteTime.dwHighDateTime) << 32) | a.ftLastWriteTime.dwLowDateTime};
}
kja_devcon_v2::Names devcon_archive_read(const std::wstring& file) {
    using namespace kja_devcon_v2;
    Names out;
    auto before = devcon_file_stamp(file);
    if (!before.exists) {
        out.reason = "archive absent";
        return out;
    }
    HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        out.reason = "archive open failed";
        return out;
    }
    out = archive_names(before.size, [&](uint64_t offset, void* data, size_t bytes) {
        if (bytes > 8 * 1024 * 1024) return false;
        LARGE_INTEGER off{};
        off.QuadPart = offset;
        DWORD got = 0;
        return SetFilePointerEx(h, off, nullptr, FILE_BEGIN) && ReadFile(h, data, DWORD(bytes), &got, nullptr) &&
               got == bytes;
    });
    CloseHandle(h);
    if (!(devcon_file_stamp(file) == before)) {
        out = {};
        out.reason = "archive changed during directory read";
    }
    return out;
}
void devcon_add_archive(const std::wstring& file, std::vector<std::string>& to) {
    const auto& r = devcon_archive_cache.get(file, devcon_file_stamp(file), [&] { return devcon_archive_read(file); });
    if (r.ok) {
        const size_t room = to.size() < kja_devcon_v2::name_cap ? kja_devcon_v2::name_cap - to.size() : 0;
        to.insert(to.end(), r.values.begin(), r.values.begin() + std::min(room, r.values.size()));
    }
}
void devcon_current_catalog(bool force = false) {
    const auto now = GetTickCount64();
    if (!force && now - devcon_catalog_checked < 1000) return;
    devcon_catalog_checked = now;
    devcon_native::Position p{};
    std::string module;
    if (devcon_native::position(p) && kja_devcon::resref(p.module)) module = kja_devcon::lower(p.module);
    if (module != devcon_catalog_module) {
        devcon_catalog_module = module;
        devcon_archive_cache.clear();
    }
    devcon_resources = devcon_base_resources;
    if (!module.empty()) {
        std::wstring m(module.begin(), module.end());
        for (const wchar_t* suffix : {L".mod", L"_s.rim", L".rim", L"_dlg.erf"})
            devcon_add_archive(devcon_game + L"\\Modules\\" + m + suffix, devcon_resources);
    }
    kja_devcon_v2::clean(devcon_resources);
}
struct DevconRendererReader {
    std::wstring file;
    uint64_t offset = 0, created = 0;
    kja_devcon_v2::RendererTrace trace;
    kja_devcon_v2::ReadProgress progress;
    static uint64_t filetime(const FILETIME& f) { return (uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime; }
    kja_devcon_v2::RendererStatus status() {
        using namespace kja_devcon_v2;
        RendererStatus s;
        s.original = (GetKeyState(VK_SCROLL) & 1) != 0;
        wchar_t pattern[96]{};
        swprintf_s(pattern, L"renderer-diligent-k2-%lu-*.log", GetCurrentProcessId());
        auto next = devcon_newest(directory, pattern);
        FILETIME birth{}, exit{}, kernel{}, user{};
        // A reused PID must not admit telemetry left by an older game process.
        WIN32_FILE_ATTRIBUTE_DATA attr{};
        if (next.empty() || !GetProcessTimes(GetCurrentProcess(), &birth, &exit, &kernel, &user) ||
            !GetFileAttributesExW(next.c_str(), GetFileExInfoStandard, &attr) ||
            filetime(attr.ftCreationTime) < filetime(birth)) {
            progress.close();
            file.clear();
            trace = {};
            offset = 0;
            s.reason = "no renderer telemetry log created by this process";
            return s;
        }
        const auto current_created = filetime(attr.ftCreationTime);
        if (file != next || created != current_created) {
            file = next;
            created = current_created;
            offset = 0;
            trace = {};
            progress.close();
        }
        HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            s.reason = "renderer telemetry log unreadable";
            return s;
        }
        LARGE_INTEGER size{};
        bool ok = GetFileSizeEx(h, &size) != FALSE;
        if (ok && uint64_t(size.QuadPart) < offset) {
            offset = 0;
            trace = {};
            progress.close();
        }
        if (ok) {
            const auto bytes = DWORD(std::min<uint64_t>(uint64_t(size.QuadPart) - offset, 1024 * 1024));
            std::string chunk(bytes, '\0');
            LARGE_INTEGER off{};
            off.QuadPart = offset;
            DWORD got = 0;
            ok = SetFilePointerEx(h, off, nullptr, FILE_BEGIN) && ReadFile(h, chunk.data(), bytes, &got, nullptr);
            if (ok) {
                chunk.resize(got);
                trace.feed(chunk);
                offset += got;
                s.caught_up = offset == uint64_t(size.QuadPart);
            }
        }
        CloseHandle(h);
        s.trace_ok = ok;
        s.trace = trace;
        FILETIME utc{};
        GetSystemTimeAsFileTime(&utc);
        const auto at = filetime(utc), written = filetime(attr.ftLastWriteTime);
        s.log_age_ms = at >= written ? (at - written) / 10000 : 0;
        s.progress_ok =
            ok && s.caught_up && trace.launched && progress.sample(trace.session, s.ready_bytes, s.total_bytes);
        s.reason =
            !ok            ? "telemetry read failed"
            : !s.caught_up ? "log catch-up capped at 1 MiB per request; repeat status"
            : s.progress_ok
                ? "load mapping valid; draw/fault counts are timestamped log samples"
                : "progress unavailable (no active session, mapping absent, not yet published, busy or invalid); unknown fields are null";
        return s;
    }
};
DevconRendererReader devcon_renderer_reader;
