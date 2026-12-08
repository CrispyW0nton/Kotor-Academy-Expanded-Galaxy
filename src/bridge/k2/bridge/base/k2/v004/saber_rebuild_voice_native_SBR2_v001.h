#pragma once
// Included inside sbr2host, after resources_native and its exact CRes reader.
namespace voice_native {
inline kja_sbr2_voice::Check check;
inline bool path(const char* name, wchar_t (&out)[MAX_PATH]) {
    if (!name || std::strncmp(name, "kja_bd_", 7)) return false;
    const size_t n = strnlen(name, 17);
    if (!n || n > 16) return false;
    for (size_t i = 0; i < n; ++i)
        if (!((name[i] >= 'a' && name[i] <= 'z') || (name[i] >= '0' && name[i] <= '9') || name[i] == '_')) return false;
    const DWORD length = GetModuleFileNameW(nullptr, out, MAX_PATH);
    if (!length || length >= MAX_PATH) return false;
    wchar_t* slash = wcsrchr(out, L'\\');
    if (!slash || _wcsicmp(slash + 1, L"swkotor2.exe")) return false;
    *++slash = 0;
    // Retail Play0x70c0c0 uses this flat path for non-gbl/avo/000/numeric refs.
    return wcscat_s(out, L"StreamVoice\\") == 0 && [&]() {
        wchar_t leaf[21]{};
        for (size_t i = 0; i < n; ++i) leaf[i] = wchar_t(name[i]);
        return wcscat_s(leaf, L".wav") == 0 && wcscat_s(out, leaf) == 0;
    }();
}
struct Reader {
    bool audio(const kja_sbr2_voice::Asset& a) {
        if (!context.allowed() || a.audio_size > 2 * 1024 * 1024 || !a.audio_size) return false;
        wchar_t file[MAX_PATH]{};
        if (!path(a.name, file)) return false;
        HANDLE h =
            CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        bool ok = false;
        try {
            LARGE_INTEGER size{};
            if (GetFileSizeEx(h, &size) && size.QuadPart == a.audio_size) {
                std::vector<unsigned char> bytes(a.audio_size);
                DWORD got = 0;
                ok = ReadFile(h, bytes.data(), a.audio_size, &got, nullptr) && got == a.audio_size &&
                     kja_sbr2_resources::sha256_hex(bytes.data(), bytes.size()) == a.audio_sha;
            }
        } catch (...) {
            ok = false;
        }
        CloseHandle(h);
        return ok;
    }
    bool lip(const kja_sbr2_voice::Asset& a) {
        resources_native::Reader effective;
        return effective.matches({a.name, 3004, a.lip_size, a.lip_sha});
    }
};
inline bool qualify() {
    if (check.refused) return false;
    const bool done = check.complete;
    Reader reader;
    const bool ok = check.step(reader);
    if (check.refused) notef("SBR2 voice/lip refused: %s", kja_sbr2_voice::manifest[check.next].name);
    if (ok && !done)
        notef("SBR2 voice/lip exact native closure verified; reviewed=%d", int(kja_sbr2_voice::reviewed_package));
    return ok;
}
}
