// SPDX-License-Identifier: GPL-2.0-only
// OVERLAYGUARD64 v001 (Dec 2 2026): Discord's in-game overlay (DiscordHook64.dll / DiscordHook.dll) crashed the game at start. The 32-bit
// KOTOR host is covered by the bridge's overlay_guard_v001 (LdrLoadDll); the Jedi Academy peer (openjk_sp.x86_64.exe) had no guard.
// Here, when jagamex86_64.dll loads: ntdll!LdrRegisterDllNotification. When a Discord overlay DLL is mapped, its entry point is changed to
// "return FALSE" before the loader calls it, so the load fails cleanly and nothing is hooked. If it was already loaded, that is logged.
// One line per event in %LOCALAPPDATA%\KotorAcademy\logs\kja_overlay_guard.log (process, pid, status). Opt out: KJA_OVERLAY_GUARD=0.
// Import-free on purpose: the KOTOR I peer link pins its import table, so every Win32 call is resolved with GetProcAddress from modules
// found with GetModuleHandleExA (both already imported), and no new CRT functions are used. Unregistered when the library unloads.
#pragma once
#include <windows.h>

namespace kja_overlay64 {
struct UStr { USHORT Length, MaximumLength; PWSTR Buffer; };
struct Loaded { ULONG Flags; const UStr* FullDllName; const UStr* BaseDllName; PVOID DllBase; ULONG SizeOfImage; };
using Callback = VOID (CALLBACK*)(ULONG, const Loaded*, PVOID);
using Register = LONG (NTAPI*)(ULONG, Callback, PVOID, PVOID*);
using Unregister = LONG (NTAPI*)(PVOID);

inline HMODULE module(const char* name) {
    HMODULE h = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, name, &h);
    return h;
}
template <class F> inline F k32(const char* name) {
    static HMODULE k = module("kernel32.dll");
    return k ? reinterpret_cast<F>(GetProcAddress(k, name)) : nullptr;
}

inline bool is_discord(const UStr* n) {
    if (!n || !n->Buffer || (n->Length & 1)) return false;
    const unsigned len = n->Length / 2;
    static const char* const names[] = {"discordhook64.dll", "discordhook.dll"};
    for (const char* nm : names) {
        unsigned l = 0; while (nm[l]) ++l;
        if (len != l) continue;
        unsigned i = 0;
        for (; i < l; ++i) { wchar_t c = n->Buffer[i]; if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c + 32); if (c != static_cast<wchar_t>(nm[i])) break; }
        if (i == l) return true;
    }
    return false;
}

struct Text {   // tiny formatter: no CRT
    char b[512]; unsigned n = 0;
    void s(const char* t) { while (*t && n < sizeof b - 1) b[n++] = *t++; }
    void u(unsigned long v, int width = 0) { char d[16]; int k = 0; do { d[k++] = static_cast<char>('0' + v % 10); v /= 10; } while (v && k < 15);
        while (k < width && k < 15) d[k++] = '0'; while (k && n < sizeof b - 1) b[n++] = d[--k]; }
};

// Loader-lock safe: kernel32 calls only (nothing that loads a DLL).
inline void write_line(const char* what) {
    using GetEnv = DWORD (WINAPI*)(LPCWSTR, LPWSTR, DWORD);
    using MkDir = BOOL (WINAPI*)(LPCWSTR, LPSECURITY_ATTRIBUTES);
    using Open = HANDLE (WINAPI*)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
    using Write = BOOL (WINAPI*)(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED);
    using Time = VOID (WINAPI*)(LPSYSTEMTIME);
    const auto getenv_ = k32<GetEnv>("GetEnvironmentVariableW"); const auto mkdir_ = k32<MkDir>("CreateDirectoryW");
    const auto open_ = k32<Open>("CreateFileW"); const auto write_ = k32<Write>("WriteFile"); const auto time_ = k32<Time>("GetLocalTime");
    if (!getenv_ || !mkdir_ || !open_ || !write_ || !time_) return;
    wchar_t path[MAX_PATH];
    const DWORD n = getenv_(L"LOCALAPPDATA", path, MAX_PATH);
    if (!n || n >= MAX_PATH - 64) return;
    auto add = [&](const wchar_t* t) { unsigned i = 0; while (path[i]) ++i; while (*t && i < MAX_PATH - 1) path[i++] = *t++; path[i] = 0; };
    add(L"\\KotorAcademy"); mkdir_(path, nullptr);
    add(L"\\logs"); mkdir_(path, nullptr);
    add(L"\\kja_overlay_guard.log");
    const HANDLE h = open_(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    char exe[MAX_PATH] = "?";
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    const char* base = exe; for (const char* p = exe; *p; ++p) if (*p == '\\' || *p == '/') base = p + 1;
    SYSTEMTIME st{}; time_(&st);
    Text t;
    t.u(st.wYear, 4); t.s("-"); t.u(st.wMonth, 2); t.s("-"); t.u(st.wDay, 2); t.s(" "); t.u(st.wHour, 2); t.s(":"); t.u(st.wMinute, 2);
    t.s(":"); t.u(st.wSecond, 2); t.s(" pid="); t.u(GetCurrentProcessId()); t.s(" exe="); t.s(base); t.s(" overlay_guard64 "); t.s(what); t.s("\r\n");
    DWORD written = 0;
    write_(h, t.b, t.n, &written, nullptr);
    CloseHandle(h);
}

inline VOID CALLBACK notify(ULONG reason, const Loaded* d, PVOID) {
    if (reason != 1 || !d || !is_discord(d->BaseDllName)) return;   // 1 = LDR_DLL_NOTIFICATION_REASON_LOADED
    using Protect = BOOL (WINAPI*)(LPVOID, SIZE_T, DWORD, PDWORD);
    using Flush = BOOL (WINAPI*)(HANDLE, LPCVOID, SIZE_T);
    const auto protect_ = k32<Protect>("VirtualProtect"); const auto flush_ = k32<Flush>("FlushInstructionCache");
    bool done = false;
    __try {
        auto* image = static_cast<BYTE*>(d->DllBase);
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
        if (protect_ && flush_ && dos->e_magic == IMAGE_DOS_SIGNATURE && static_cast<ULONG>(dos->e_lfanew) < d->SizeOfImage) {
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(image + dos->e_lfanew);
            const DWORD ep = nt->Signature == IMAGE_NT_SIGNATURE ? nt->OptionalHeader.AddressOfEntryPoint : 0;
            if (ep && ep + 8 < d->SizeOfImage) {
                BYTE* p = image + ep; DWORD old = 0;
#ifdef _WIN64
                static const BYTE stub[] = {0x31, 0xC0, 0xC3};               // xor eax,eax ; ret   -> DllMain returns FALSE
#else
                static const BYTE stub[] = {0x31, 0xC0, 0xC2, 0x0C, 0x00};   // xor eax,eax ; ret 12 (stdcall, three arguments)
#endif
                if (protect_(p, sizeof stub, PAGE_EXECUTE_READWRITE, &old)) {
                    for (unsigned i = 0; i < sizeof stub; ++i) p[i] = stub[i];
                    protect_(p, sizeof stub, old, &old);
                    flush_(GetCurrentProcess(), p, sizeof stub);
                    done = true;
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { done = false; }
    write_line(done ? "declined Discord overlay DLL (entry returns FALSE, load refused)" : "saw Discord overlay DLL but could not decline it");
}

struct Guard {
    PVOID cookie = nullptr;
    Guard() {
        using GetEnv = DWORD (WINAPI*)(LPCWSTR, LPWSTR, DWORD);
        const auto getenv_ = k32<GetEnv>("GetEnvironmentVariableW");
        wchar_t v[8] = {};
        if (getenv_ && getenv_(L"KJA_OVERLAY_GUARD", v, 8) && v[0] == L'0') { write_line("off (KJA_OVERLAY_GUARD=0)"); return; }
        if (module("DiscordHook64.dll") || module("DiscordHook.dll")) { write_line("already attached (Discord overlay loaded before the guard)"); return; }
        const HMODULE nt = module("ntdll.dll");
        const auto reg = nt ? reinterpret_cast<Register>(GetProcAddress(nt, "LdrRegisterDllNotification")) : nullptr;
        if (!reg) { write_line("unsupported (no LdrRegisterDllNotification)"); return; }
        if (reg(0, notify, nullptr, &cookie) < 0) { cookie = nullptr; write_line("register failed"); return; }
        write_line("active");
    }
    ~Guard() {
        if (!cookie) return;
        const HMODULE nt = module("ntdll.dll");
        const auto unreg = nt ? reinterpret_cast<Unregister>(GetProcAddress(nt, "LdrUnregisterDllNotification")) : nullptr;
        if (unreg) unreg(cookie);
        cookie = nullptr;
    }
};
inline Guard guard;   // constructed when jagamex86_64.dll loads, destroyed when the engine unloads it
}  // namespace kja_overlay64
