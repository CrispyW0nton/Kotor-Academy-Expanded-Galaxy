#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include "campaign_profile_EGPROFILE01_v001.h"
namespace kja_egprofile_native {
// No config value can assert native capability. The missing qualified resource, cache, raw media, save and JA identity
// adapters are an implementation blocker. This bridge candidate deliberately refuses profile startup until integrated.
constexpr unsigned QualifiedAdapterMask = 0;
constexpr unsigned RequiredAdapterMask = 0xff;
inline std::vector<std::wstring> arguments(const wchar_t* p) {
    std::vector<std::wstring> out;
    while (*p) {
        while (*p == L' ' || *p == L'\t') ++p;
        if (!*p) break;
        std::wstring word;
        bool quoted = false;
        while (*p && (quoted || (*p != L' ' && *p != L'\t'))) {
            unsigned slashes = 0;
            while (*p == L'\\') {
                ++slashes;
                ++p;
            }
            if (*p == L'"') {
                word.append(slashes / 2, L'\\');
                if (slashes % 2)
                    word += *p++;
                else {
                    quoted = !quoted;
                    ++p;
                }
            } else {
                word.append(slashes, L'\\');
                if (*p && (quoted || (*p != L' ' && *p != L'\t'))) word += *p++;
            }
        }
        out.push_back(word);
    }
    return out;
}
inline bool pre_attach(const wchar_t* bridge_directory) {
    unsigned count = 0;
    std::wstring campaign;
    for (const auto& arg : arguments(GetCommandLineW())) {
        if (arg.compare(0, 15, L"--kja-campaign=") == 0) {
            ++count;
            campaign = arg.substr(15);
        } else if (arg == L"--kja-campaign") {
            ++count;
            campaign = L"invalid";
        }
    }
    const std::wstring ini = std::wstring(bridge_directory) + L"\\egprofile_startup_v001.ini";
    wchar_t selection[16]{};
    GetPrivateProfileStringW(L"profile", L"campaign", L"", selection, 16, ini.c_str());
    if (count > 1 || (count && (campaign != L"k1" && campaign != L"k2")) ||
        (selection[0] && std::wstring(selection) != L"k1" && std::wstring(selection) != L"k2") ||
        (count && selection[0] && campaign != selection)) {
        OutputDebugStringA("[EGPROFILE01] invalid/conflicting campaign selection; bridge refused\n");
        return false;
    }
    // No startup request preserves the unmodified K2 baseline.
    if (!count && !selection[0]) return true;
    if (QualifiedAdapterMask != RequiredAdapterMask) {
        OutputDebugStringA(
            "[EGPROFILE01] startup selection recognized; native resource/save/identity adapters unqualified; bridge refused\n");
        return false;
    }
    // Do not change this to true: native startup binding must be implemented at a verified pre-cache boundary, with all
    // hook sites admitted before writes.
    return false;
}

// Real startup-INI writer, deliberately unavailable at mask 0. Called on the UI thread by the profile/restart owner,
// NEVER from DllMain. Verify must bind/reopen/hash the complete effective profile at the supplied K1 directory (and
// retain/validate native consumers); existence alone is false. K2 has no invented k2_v001 path: its effective root
// remains profile-owned.
using MenuProfileVerifier = bool (*)(const wchar_t*, const wchar_t*, const std::string&, kja_egprofile::Profile&,
                                     void*);
struct MenuDirectoryLock {
    HANDLE handle = INVALID_HANDLE_VALUE;
    MenuDirectoryLock() = default;
    MenuDirectoryLock(const MenuDirectoryLock&) = delete;
    MenuDirectoryLock& operator=(const MenuDirectoryLock&) = delete;
    ~MenuDirectoryLock() {
        if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    }
    bool acquire(const std::wstring& name) {
        handle = CreateFileW(name.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        return handle != INVALID_HANDLE_VALUE && GetFileInformationByHandle(handle, &info) &&
               (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
               !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
    }
};
inline bool verify_menu_campaign(const wchar_t* directory, const std::string& campaign, const std::string& expected,
                                 MenuProfileVerifier verifier, void* context, kja_egprofile::Profile& result) {
    if (!directory || !*directory || !verifier || !kja_egprofile::hex64(expected) ||
        (campaign != "k1" && campaign != "k2"))
        return false;
    MenuDirectoryLock base, profiles, k1;
    if (!base.acquire(directory)) return false;
    std::wstring required;
    if (campaign == "k1") {
        const std::wstring parent = std::wstring(directory) + L"\\kja_profiles";
        required = parent + L"\\k1_v001";
        if (!profiles.acquire(parent) || !k1.acquire(required)) return false;
    }
    kja_egprofile::Profile candidate;
    if (!verifier(directory, campaign == "k1" ? required.c_str() : nullptr, expected, candidate, context) ||
        !candidate.bound() || candidate.campaign() != campaign || candidate.profile_hash() != expected)
        return false;
    result = candidate;
    return true;
}
inline bool stage_menu_campaign_request(const wchar_t* directory, const std::string& campaign,
                                        const std::string& expected, MenuProfileVerifier verifier, void* context,
                                        DWORD ui_thread) {
    if (!ui_thread || GetCurrentThreadId() != ui_thread || QualifiedAdapterMask != RequiredAdapterMask) return false;
    // Hold fixed directories against rename while verifying and staging.
    MenuDirectoryLock base, profiles, k1;
    if (!directory || !*directory || !base.acquire(directory)) return false;
    if (campaign == "k1") {
        const std::wstring parent = std::wstring(directory) + L"\\kja_profiles";
        if (!profiles.acquire(parent) || !k1.acquire(parent + L"\\k1_v001")) return false;
    }
    kja_egprofile::Profile verified;
    if (!kja_egprofile_native::verify_menu_campaign(directory, campaign, expected, verifier, context, verified))
        return false;
    const std::wstring final_name = std::wstring(directory) + L"\\egprofile_startup_v001.ini";
    const DWORD attrs = GetFileAttributesW(final_name.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return false;
    if (attrs == INVALID_FILE_ATTRIBUTES && GetLastError() != ERROR_FILE_NOT_FOUND) return false;
    // This private startup file has one typed field. Do not rewrite game INIs.
    const std::string bytes = "[profile]\r\ncampaign=" + campaign + "\r\n";
    static volatile LONG sequence = 0;
    const LONG serial = InterlockedIncrement(&sequence);
    const std::wstring temporary = final_name + L".bridgegaps01." + std::to_wstring(GetCurrentProcessId()) + L"." +
                                   std::to_wstring(serial) + L".tmp";
    HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(file, bytes.data(), DWORD(bytes.size()), &written, nullptr) && written == bytes.size() &&
              FlushFileBuffers(file);
    if (!CloseHandle(file)) ok = false;
    if (ok)
        ok =
            MoveFileExW(temporary.c_str(), final_name.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileW(temporary.c_str()); // only this CREATE_NEW task-owned leaf
    return ok;
}
// The restart owner must replace conflicting --kja-campaign arguments, bind the request sequence/action/save, and
// acknowledge/cancel/recover the restart. An INI commit is not a process restart, save transaction or profile
// admission.

} // namespace kja_egprofile_native
