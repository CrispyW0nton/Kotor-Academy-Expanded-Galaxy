#pragma once
#include <windows.h>
#include <winternl.h>
#include <intrin.h>
#include <cstdint>
#include <cstring>

namespace kja_overlay {
static_assert(sizeof(void*) == 4 && sizeof(wchar_t) == 2 && sizeof(UNICODE_STRING) == 8,
              "The two supported hosts use the Win32 loader ABI");
using Loader = NTSTATUS(NTAPI*)(PWSTR, PULONG, PUNICODE_STRING, PHANDLE);
inline Loader original = nullptr;
inline HANDLE sink = INVALID_HANDLE_VALUE;
inline volatile LONG reported = 0;
inline volatile LONG pending = 0;
inline const char* startup_status = nullptr;
inline constexpr NTSTATUS missing = static_cast<NTSTATUS>(0xC0000135u);
inline constexpr char denied[] = "[KJA] overlay_guard declined Discord overlay DLL\r\n";

inline wchar_t ascii_lower(wchar_t c) {
    return c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c + (L'a' - L'A')) : c;
}

inline bool is_overlay(PUNICODE_STRING name) {
    // Only inspect the counted bytes. Invalid descriptors belong to the native loader.
    __try {
        if (!name) return false;
        const unsigned bytes = name->Length;
        const wchar_t* text = name->Buffer;
        if (!text || (bytes & 1) || bytes > name->MaximumLength) return false;
        const unsigned end = bytes / sizeof(wchar_t);
        if (end < 15) return false;
        // First reject unrelated suffixes, including trailing spaces/dots and ADS names.
        const bool wide_name = end >= 17 && text[end - 5] == L'4' && text[end - 6] == L'6';
        const unsigned length = wide_name ? 17 : 15;
        const wchar_t* expected = wide_name ? L"discordhook64.dll" : L"discordhook.dll";
        const unsigned start = end - length;
        for (unsigned i = 0; i < length; ++i)
            if (ascii_lower(text[start + i]) != expected[i]) return false;
        if (start) {
            const wchar_t separator = text[start - 1];
            const wchar_t drive = ascii_lower(text[0]);
            if (separator != L'\\' && separator != L'/' &&
                !(start == 2 && separator == L':' && drive >= L'a' && drive <= L'z'))
                return false;
            for (unsigned i = 0; i < start; ++i)
                if (!text[i]) return false;
        }
        return true;
    } __except ((GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION || GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR)
                    ? EXCEPTION_EXECUTE_HANDLER
                    : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

__declspec(noinline) inline NTSTATUS NTAPI guarded(PWSTR search, PULONG flags, PUNICODE_STRING name, PHANDLE out) {
    if (!is_overlay(name)) return original(search, flags, name, out);
    if (out) *out = nullptr;
    if (InterlockedCompareExchange(&reported, 1, 0) == 0) {
        // Already-open local append handle, fixed bytes. No CRT logger, locks or module lookup.
        DWORD written = 0;
        if (sink == INVALID_HANDLE_VALUE || !WriteFile(sink, denied, sizeof(denied) - 1, &written, nullptr) ||
            written != sizeof(denied) - 1)
            InterlockedExchange(&pending, 1);
    }
    return missing;
}

inline bool needs_bridge_log() {
    return pending && InterlockedExchange(&pending, 0) != 0;
}

// Steam's overlay redirects LdrLoadDll with E9 rel32 before the bridge attaches. The guard then takes that jump over:
// our relay replaces the same five bytes in one aligned 8 byte exchange and every other load continues through the
// earlier hook, with the same arguments.
inline const char* chain(const wchar_t*, const wchar_t* log_path, unsigned char* entry) {
    LONG displacement = 0;
    std::memcpy(&displacement, entry + 1, sizeof(displacement));
    auto* target = entry + 5 + displacement;
    MEMORY_BASIC_INFORMATION there{};
    if (!VirtualQuery(target, &there, sizeof(there)) || there.State != MEM_COMMIT ||
        (there.Protect & 0xff) < PAGE_EXECUTE || (there.Protect & PAGE_GUARD) ||
        target == reinterpret_cast<unsigned char*>(&guarded))
        return "unsupported loader entry";
    HMODULE pin = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&guarded), &pin))
        return "bridge pin failed";
    sink = CreateFileW(log_path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                       OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD old = 0;
    bool active = false;
    if (VirtualProtect(entry, 8, PAGE_EXECUTE_WRITECOPY, &old)) {
        LONG64 before = 0;
        std::memcpy(&before, entry, sizeof(before));
        unsigned char next[8];
        std::memcpy(next, &before, sizeof(next));
        const LONG relay =
            static_cast<LONG>(reinterpret_cast<uintptr_t>(&guarded) - (reinterpret_cast<uintptr_t>(entry) + 5));
        std::memcpy(next + 1, &relay, sizeof(relay));
        LONG64 after = 0;
        std::memcpy(&after, next, sizeof(after));
        original = reinterpret_cast<Loader>(target); // visible before the relay
        MemoryBarrier();
        active = next[0] == 0xe9 &&
                 _InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(entry), after, before) == before;
        if (!active) original = nullptr;
        FlushInstructionCache(GetCurrentProcess(), entry, 8);
        DWORD ignored = 0;
        VirtualProtect(entry, 8, old, &ignored);
    }
    if (!active && sink != INVALID_HANDLE_VALUE) {
        CloseHandle(sink);
        sink = INVALID_HANDLE_VALUE;
    }
    return active ? "active, chained" : "loader entry busy";
}

// Called once on DLL_PROCESS_ATTACH after both bridge gates. Windows serializes attachment.
inline const char* install(const wchar_t* ini, const wchar_t* log_path) {
    if (!GetPrivateProfileIntW(L"kja", L"overlay_guard", 1, ini)) return nullptr;
    if (GetModuleHandleW(L"DiscordHook.dll") || GetModuleHandleW(L"DiscordHook64.dll")) return "already attached";
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    auto* entry = reinterpret_cast<unsigned char*>(ntdll ? GetProcAddress(ntdll, "LdrLoadDll") : nullptr);
    const auto address = reinterpret_cast<uintptr_t>(entry);
    // One x86 image page, eight aligned INT3 padding bytes, MOV EDI,EDI; PUSH EBP; MOV EBP,ESP. Only the last five
    // padding bytes and the two-byte NOP change. No relocated instructions.
    constexpr unsigned char expected[] = {0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0x8b, 0xff, 0x55, 0x8b, 0xec};
    MEMORY_BASIC_INFORMATION region{};
    if (!entry || (address & 7) || (address & 4095) < 8 || !VirtualQuery(entry - 8, &region, sizeof(region)) ||
        region.AllocationBase != ntdll || region.Type != MEM_IMAGE ||
        (region.Protect != PAGE_EXECUTE_READ && region.Protect != PAGE_EXECUTE_WRITECOPY &&
         region.Protect != PAGE_EXECUTE_READWRITE))
        return "unsupported loader entry";
    if (entry[0] == 0xe9) return chain(ini, log_path, entry);
    if (region.Protect != PAGE_EXECUTE_READ || std::memcmp(entry - 8, expected, sizeof(expected)))
        return "unsupported loader entry";

    // The patch can outlive KotorPatcher releasing its own reference.
    HMODULE pin = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(&guarded), &pin))
        return "bridge pin failed";
    sink = CreateFileW(log_path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                       OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD old = 0;
    if (!VirtualProtect(entry - 8, 10, PAGE_EXECUTE_WRITECOPY, &old)) {
        if (sink != INVALID_HANDLE_VALUE) CloseHandle(sink);
        sink = INVALID_HANDLE_VALUE;
        return "loader page unavailable";
    }
    auto* pad = reinterpret_cast<volatile LONG64*>(entry - 8);
    constexpr LONG64 empty = static_cast<LONG64>(0xccccccccccccccccULL);
    const auto delta = static_cast<DWORD>(reinterpret_cast<uintptr_t>(&guarded) - address);
    const LONG64 relay = static_cast<LONG64>((static_cast<unsigned long long>(delta) << 32) | 0xe9ccccccULL);
    bool active = false;
    if (_InterlockedCompareExchange64(pad, relay, empty) == empty) {
        if (FlushInstructionCache(GetCurrentProcess(), entry - 5, 5)) {
            original = reinterpret_cast<Loader>(entry + 2);
            // Publish EB F9 only after the continuation, sink and complete relay are visible.
            constexpr short nop = static_cast<short>(0xff8b);
            active = _InterlockedCompareExchange16(reinterpret_cast<volatile short*>(entry), static_cast<short>(0xf9eb),
                                                   nop) == nop;
        }
        if (!active) _InterlockedCompareExchange64(pad, empty, relay);
    }
    const BOOL flushed = FlushInstructionCache(GetCurrentProcess(), entry - 8, 10);
    DWORD ignored = 0;
    const BOOL restored = VirtualProtect(entry - 8, 10, old, &ignored);
    if (!active) {
        if (sink != INVALID_HANDLE_VALUE) CloseHandle(sink);
        sink = INVALID_HANDLE_VALUE;
        original = nullptr;
    }
    if (!restored || !flushed) return "loader page finalization failed";
    return active ? "active" : "loader entry busy";
}
} // namespace kja_overlay
