#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <sddl.h>
#include <tlhelp32.h>
#include <string>
#include <vector>
#include <stdexcept>
#include <cstdio>
#include <algorithm>
#include "switch06_core_v001.h"

namespace switch06::win {
struct Handle {
    HANDLE h = nullptr;
    Handle() = default;
    explicit Handle(HANDLE v) : h(v) {}
    ~Handle() {
        if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    Handle(Handle&& v) noexcept : h(v.h) { v.h = nullptr; }
    Handle& operator=(Handle&& v) noexcept {
        if (this != &v) {
            if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h);
            h = v.h;
            v.h = nullptr;
        }
        return *this;
    }
    explicit operator bool() const { return h && h != INVALID_HANDLE_VALUE; }
};
inline std::uint64_t ft(FILETIME f) {
    return (std::uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime;
}
inline Identity identity(HANDLE h) {
    FILETIME a{}, b{}, c{}, d{};
    const DWORD pid = GetProcessId(h);
    if (!pid || !GetProcessTimes(h, &a, &b, &c, &d)) return {};
    return {pid, ft(a)};
}
inline bool alive(HANDLE h) {
    return h && WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
}
inline void require(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}
inline std::wstring wide(const std::uint16_t* p, std::size_t count) {
    auto e = std::find(p, p + count, std::uint16_t(0));
    require(e != p + count, "unterminated UTF16 path");
    return std::wstring(reinterpret_cast<const wchar_t*>(p), std::size_t(e - p));
}
template <std::size_t N> inline void wide_copy(std::uint16_t (&out)[N], const std::wstring& s) {
    require(s.size() < N, "path length");
    std::fill(std::begin(out), std::end(out), 0);
    std::copy(s.begin(), s.end(), out);
}
inline void random(Digest& d) {
    require(BCryptGenRandom(nullptr, d.data(), DWORD(d.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0, "CSPRNG");
}
inline Digest hash_handle(HANDLE h) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    require(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0, "sha provider");
    DWORD bytes = 0, n = 0;
    Digest out{};
    std::vector<unsigned char> work;
    try {
        require(BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&bytes), sizeof(bytes), &n, 0) ==
                    0,
                "sha length");
        work.resize(bytes);
        require(BCryptCreateHash(alg, &hash, work.data(), bytes, nullptr, 0, 0) == 0, "sha create");
        LARGE_INTEGER zero{};
        require(SetFilePointerEx(h, zero, nullptr, FILE_BEGIN) != 0, "hash rewind");
        unsigned char buf[65536];
        DWORD got = 0;
        do {
            require(ReadFile(h, buf, sizeof(buf), &got, nullptr) != 0, "hash read");
            if (got) require(BCryptHashData(hash, buf, got, 0) == 0, "sha data");
        } while (got);
        require(BCryptFinishHash(hash, out.data(), DWORD(out.size()), 0) == 0, "sha finish");
        BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(alg, 0);
        return out;
    } catch (...) {
        if (hash) BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(alg, 0);
        throw;
    }
}
// Pin every ancestor against rename/delete, reject reparse paths and multi-link files.
struct Pinned {
    std::vector<Handle> ancestors;
    Handle file;
    std::wstring final;
    explicit Pinned(const std::wstring& name, bool directory = false) {
        require(name.size() > 3 && name[1] == L':' && (name[2] == L'\\' || name[2] == L'/'),
                "absolute drive path required");
        std::wstring p = name;
        std::replace(p.begin(), p.end(), L'/', L'\\');
        require(p.find(L"\\..") == p.npos && p.find(L"\\.\\") == p.npos && p.find(L':', 2) == p.npos,
                "path components");
        for (std::size_t i = 3; i < p.size(); ++i)
            if (p[i] == L'\\') {
                auto part = p.substr(0, i);
                Handle h(CreateFileW(part.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                     OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
                                     nullptr));
                require(bool(h), "pin ancestor");
                FILE_ATTRIBUTE_TAG_INFO tag{};
                require(GetFileInformationByHandleEx(h.h, FileAttributeTagInfo, &tag, sizeof(tag)) &&
                            !(tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT),
                        "reparse ancestor");
                ancestors.emplace_back(std::move(h));
            }
        file = Handle(CreateFileW(
            p.c_str(), directory ? FILE_READ_ATTRIBUTES : GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT | (directory ? FILE_FLAG_BACKUP_SEMANTICS : 0), nullptr));
        require(bool(file), "pin file");
        BY_HANDLE_FILE_INFORMATION info{};
        require(GetFileInformationByHandle(file.h, &info) != 0, "pin metadata");
        require(!(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT), "reparse file");
        require(directory ? bool(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                          : !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && info.nNumberOfLinks == 1,
                "regular single-link file required");
        wchar_t buf[32768];
        DWORD n = GetFinalPathNameByHandleW(file.h, buf, 32768, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
        require(n && n < 32768, "canonical path");
        final.assign(buf, n);
    }
};
inline std::wstring image(HANDLE h) {
    wchar_t buf[32768];
    DWORD n = 32768;
    require(QueryFullProcessImageNameW(h, 0, buf, &n) != 0, "image identity");
    return {buf, n};
}
inline bool same_path(const std::wstring& a, const std::wstring& b) {
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
}
inline bool known_exe(const Digest& h) {
    constexpr unsigned char pins[2][32] = {
        {0x30, 0x6f, 0x3c, 0xf9, 0xc4, 0x5b, 0x8d, 0x9a, 0x08, 0x6a, 0xfe, 0x10, 0x96, 0x4a, 0x35, 0x12,
         0xfc, 0x20, 0x24, 0x77, 0xd7, 0xf8, 0x39, 0x85, 0x11, 0xb2, 0x97, 0x55, 0x09, 0x90, 0xae, 0x51},
        {0x6a, 0x52, 0x2e, 0x71, 0x63, 0x1d, 0xce, 0xe9, 0x34, 0x67, 0xbd, 0x20, 0x10, 0xf3, 0xb2, 0x3d,
         0x91, 0x45, 0x32, 0x6e, 0x1e, 0x2e, 0x89, 0x30, 0x5f, 0x13, 0xab, 0x10, 0x4d, 0xbb, 0xff, 0xef}};
    return !std::memcmp(h.data(), pins[0], 32) || !std::memcmp(h.data(), pins[1], 32);
}
inline bool io(HANDLE h, bool writing, void* data, DWORD bytes, DWORD timeout_ms) {
    Handle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    if (!event) return false;
    OVERLAPPED ov{};
    ov.hEvent = event.h;
    DWORD n = 0;
    const BOOL ok = writing ? WriteFile(h, data, bytes, &n, &ov) : ReadFile(h, data, bytes, &n, &ov);
    if (!ok) {
        if (GetLastError() != ERROR_IO_PENDING) return false;
        if (WaitForSingleObject(event.h, timeout_ms) != WAIT_OBJECT_0) {
            CancelIoEx(h, &ov); // stack OVERLAPPED/event must outlive cancellation completion.
            GetOverlappedResult(h, &ov, &n, TRUE);
            return false;
        }
        if (!GetOverlappedResult(h, &ov, &n, FALSE)) return false;
    }
    return n == bytes;
}
inline bool connect(HANDLE h, DWORD timeout) {
    Handle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    if (!event) return false;
    OVERLAPPED ov{};
    ov.hEvent = event.h;
    if (ConnectNamedPipe(h, &ov)) return true;
    auto error = GetLastError();
    if (error == ERROR_PIPE_CONNECTED) return true;
    if (error != ERROR_IO_PENDING) return false;
    if (WaitForSingleObject(event.h, timeout) != WAIT_OBJECT_0) {
        CancelIoEx(h, &ov);
        DWORD n = 0;
        GetOverlappedResult(h, &ov, &n, TRUE);
        return false;
    }
    DWORD n = 0;
    return GetOverlappedResult(h, &ov, &n, FALSE) != 0;
}
inline Handle pipe_server(const std::wstring& name) {
    Handle token;
    HANDLE ht = nullptr;
    require(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &ht) != 0, "token");
    token = Handle(ht);
    DWORD n = 0;
    GetTokenInformation(token.h, TokenUser, nullptr, 0, &n);
    std::vector<unsigned char> b(n);
    require(n && GetTokenInformation(token.h, TokenUser, b.data(), n, &n), "token SID");
    LPWSTR sid = nullptr;
    require(ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(b.data())->User.Sid, &sid) != 0, "SID string");
    const std::wstring sddl = L"D:P(A;;GA;;;" + std::wstring(sid) + L")";
    LocalFree(sid);
    PSECURITY_DESCRIPTOR sd = nullptr;
    require(ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &sd, nullptr) != 0,
            "pipe DACL");
    SECURITY_ATTRIBUTES sa{sizeof(sa), sd, FALSE};
    Handle h(CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE | FILE_FLAG_OVERLAPPED,
                              PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1,
                              16384, 16384, 0, &sa));
    LocalFree(sd);
    require(bool(h), "exclusive local pipe");
    return h;
}
struct Write {
    unsigned char* at = nullptr;
    std::vector<unsigned char> before, after;
};
// Installer is used only inside the owned candidate process. All sites are checked before any write.
inline bool transact(std::vector<Write>& sites) {
    for (const auto& s : sites)
        if (!s.at || s.before.size() != s.after.size() || s.before.empty() ||
            std::memcmp(s.at, s.before.data(), s.before.size()))
            return false;
    std::size_t written = 0;
    bool effect_ok = true;
    for (; written < sites.size(); ++written) {
        auto& s = sites[written];
        DWORD old = 0;
        if (!VirtualProtect(s.at, s.after.size(), PAGE_EXECUTE_READWRITE, &old)) break;
        std::memcpy(s.at, s.after.data(), s.after.size());
        const bool flushed = FlushInstructionCache(GetCurrentProcess(), s.at, s.after.size()) != 0;
        DWORD dummy = 0;
        const bool restored = VirtualProtect(s.at, s.after.size(), old, &dummy) != 0;
        if (!flushed || !restored) {
            effect_ok = false;
            ++written;
            break;
        }
    }
    if (effect_ok && written == sites.size()) {
        bool all = true;
        for (const auto& s : sites) all = all && !std::memcmp(s.at, s.after.data(), s.after.size());
        if (all) return true;
    }
    while (written) {
        auto& s = sites[--written];
        DWORD old = 0;
        if (!VirtualProtect(s.at, s.before.size(), PAGE_EXECUTE_READWRITE, &old)) return false;
        std::memcpy(s.at, s.before.data(), s.before.size());
        FlushInstructionCache(GetCurrentProcess(), s.at, s.before.size());
        DWORD dummy = 0;
        if (!VirtualProtect(s.at, s.before.size(), old, &dummy)) return false;
    }
    return false; // bootstrap caller terminates ONLY this still-suspended owned candidate.
}
inline void* remote_write(HANDLE p, const void* bytes, std::size_t size) {
    auto mem = VirtualAllocEx(p, nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    SIZE_T n = 0;
    require(mem && WriteProcessMemory(p, mem, bytes, size, &n) && n == size, "remote data");
    return mem;
}
inline DWORD remote_call(HANDLE p, void* function, void* argument, DWORD timeout = 10000) {
    Handle t(
        CreateRemoteThread(p, nullptr, 0, reinterpret_cast<LPTHREAD_START_ROUTINE>(function), argument, 0, nullptr));
    require(bool(t), "bootstrap thread");
    require(WaitForSingleObject(t.h, timeout) == WAIT_OBJECT_0, "bootstrap thread timeout");
    DWORD code = 0;
    require(GetExitCodeThread(t.h, &code) != 0, "bootstrap thread exit");
    return code;
}
inline bool stop_owned(HANDLE process, HWND window = nullptr) {
    if (!alive(process)) return WaitForSingleObject(process, 0) == WAIT_OBJECT_0;
    if (window) {
        DWORD pid = 0;
        GetWindowThreadProcessId(window, &pid);
        if (pid == GetProcessId(process)) PostMessageW(window, WM_CLOSE, 0, 0);
    }
    if (WaitForSingleObject(process, 2000) == WAIT_OBJECT_0) return true;
    return TerminateProcess(process, 0x53573036) && WaitForSingleObject(process, 10000) == WAIT_OBJECT_0;
}
inline void debug(const char* text) {
    char b[512];
    std::snprintf(b, sizeof(b), "[SWITCH06] %s\n", text);
    OutputDebugStringA(b);
}
} // namespace switch06::win
