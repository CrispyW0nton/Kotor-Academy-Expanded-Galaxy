// Include once at file scope, immediately before DllMain in bridge_v004.cpp. No hook installation, EXE detour, NCS,
// file write, network, or automatic launch.
#include <windows.h>
#include <string>
#include <cwchar>
#include <cstdint>
namespace kja_reportupd01 {
inline volatile LONG mounted_campaign = 0;
inline volatile LONG opening = 0;
inline ULONGLONG last_open = 0; // Only the game/UI thread touches this.
// Optional owned-process acknowledgement; default false preserves the existing fire-and-forget path when
// menu_native_host=0.
inline bool track_exit = false;
inline HANDLE owned_process = nullptr;
inline uint64_t closed_serial = 0;
inline bool poll_exit() {
    if (!owned_process) return false;
    if (WaitForSingleObject(owned_process, 0) != WAIT_OBJECT_0) return false;
    CloseHandle(owned_process);
    owned_process = nullptr;
    ++closed_serial;
    return true;
}
inline std::wstring quote(const std::wstring& value) {
    std::wstring out = L"\"";
    unsigned slashes = 0;
    for (wchar_t c : value) {
        if (c == L'\\') {
            ++slashes;
            continue;
        }
        if (c == L'"') {
            out.append(slashes * 2 + 1, L'\\');
            out += c;
        } else {
            out.append(slashes, L'\\');
            out += c;
        }
        slashes = 0;
    }
    out.append(slashes * 2, L'\\');
    out += L'"';
    return out;
}
inline std::wstring module_token(const char* value) {
    std::wstring out;
    for (unsigned i = 0; i < 32 && value[i]; ++i) {
        const unsigned char c = static_cast<unsigned char>(value[i]);
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
            return L"Unknown";
        out += wchar_t(c);
    }
    return out.empty() ? L"Unknown" : out;
}
inline DWORD open(unsigned campaign, const char* module, const wchar_t* mode) {
    if (InterlockedCompareExchange(&opening, 1, 0)) return ERROR_BUSY;
    struct Unlock {
        ~Unlock() { InterlockedExchange(&opening, 0); }
    } unlock;
    if (track_exit) {
        poll_exit();
        if (owned_process) return ERROR_BUSY;
    }
    const ULONGLONG now = GetTickCount64();
    if (last_open && now - last_open < 2000) return ERROR_RETRY;
    wchar_t executable[32768]{};
    DWORD count = GetModuleFileNameW(nullptr, executable, 32768);
    if (!count || count >= 32768) return ERROR_FILENAME_EXCED_RANGE;
    wchar_t* slash = wcsrchr(executable, L'\\');
    if (!slash) return ERROR_BAD_PATHNAME;
    *slash = 0;
    std::wstring game = executable, reporter = game + L"\\.kja\\runtime\\launcher\\KjaReporter.exe";
    DWORD attrs = GetFileAttributesW(reporter.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return ERROR_FILE_NOT_FOUND;
    const wchar_t* story = campaign == 1 ? L"K1" : campaign == 2 ? L"K2" : L"Unknown";
    std::wstring command = quote(reporter) + L" --bug-report --game " + quote(game) + L" --campaign " + story +
                           L" --module " + module_token(module) + L" --mode " + mode;
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(reporter.c_str(), &command[0], nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT, nullptr,
                        game.c_str(), &si, &pi))
        return GetLastError();
    CloseHandle(pi.hThread);
    if (track_exit)
        owned_process = pi.hProcess;
    else
        CloseHandle(pi.hProcess);
    last_open = now;
    return ERROR_SUCCESS;
}
}
// Profile owner calls after the mounted campaign is verified; 0 clears it.
extern "C" __declspec(dllexport) BOOL __cdecl KJA_REPORTUPD01_SetCampaign(unsigned campaign) {
    if (campaign > 2) return FALSE;
    InterlockedExchange(&kja_reportupd01::mounted_campaign, LONG(campaign));
    return TRUE;
}
// Call only from a deliberate native menu click on the game/UI thread. 0 = mounted campaign (Unknown until the profile
// owner supplies it).
extern "C" __declspec(dllexport) DWORD __cdecl KJA_REPORTUPD01_OpenBugReport(unsigned campaign) {
    if (campaign > 2) return ERROR_INVALID_PARAMETER;
    if (game_thread && GetCurrentThreadId() != game_thread) return ERROR_INVALID_THREAD_ID;
    if (!campaign) campaign = unsigned(InterlockedCompareExchange(&kja_reportupd01::mounted_campaign, 0, 0));
    const char* module = initialized ? output.module_name : "Unknown";
    const wchar_t* mode = initialized ? (control.combat_mode == KJA_COMBAT_ACTION ? L"JKA" : L"KOTOR") : L"Unknown";
    return kja_reportupd01::open(campaign, module, mode);
}
