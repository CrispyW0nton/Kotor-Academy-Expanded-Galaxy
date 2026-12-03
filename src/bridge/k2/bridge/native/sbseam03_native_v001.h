// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "sbseam03_transition_v001.h"
#include "sblive01_story_peer_v001.h"
#include "sblive02_native_observation_v002.h"

#include <array>
#include <cstring>
#include <intrin.h>
#include <iterator>
#include <string>
#include <utility>

namespace sbseam03::native {

static_assert(sizeof(void*) == 4, "Hosted Steam/Aspyr transitions are x86");
using Address = std::uintptr_t;
using Log = sblive02::Log;
using Peer = sblive01::StoryPeer;
constexpr Address callSite = 0x00530153; // SaveDispatch -> TransitionModule
constexpr Address stockEntry = 0x00530170;
constexpr std::array<unsigned char, 5> stockCall{0xe8, 0x18, 0x00, 0x00, 0x00};
static_assert(callSite + stockCall.size() + stockCall[1] == stockEntry);
inline Address original = stockEntry;
inline DWORD gameThread = 0;
inline Host host = Host::k2;
inline Log log = nullptr;
inline bool armed = false;
inline bool active = false;
inline unsigned traceCount = 0;
inline std::uint64_t transitionSerial = 0;

struct EngineString {
    const char* data;
    unsigned bytes; // Allocated length, including NUL.
};

struct MovieList {
    Address entries;
    int count;
    int capacity;
};

template<class T> bool read(Address address, T& out)
{
    SIZE_T readBytes = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
                                        &out, sizeof(out), &readBytes) && readBytes == sizeof(out);
}

constexpr bool idCharacter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

inline bool readString(Address address, std::string& value, bool modulePath = false)
{
    EngineString raw{};
    if (!read(address, raw) || raw.bytes > 128 || (!raw.bytes && raw.data)) return false;
    if (!raw.bytes) {
        value.clear();
        return true;
    }

    char buffer[128]{};
    SIZE_T received = 0;
    if (!raw.data || !ReadProcessMemory(GetCurrentProcess(), raw.data, buffer, raw.bytes, &received) ||
        received != raw.bytes || buffer[raw.bytes - 1] != 0 || std::strlen(buffer) != raw.bytes - 1)
        return false;
    value.assign(buffer, raw.bytes - 1);
    for (auto& c : value) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 'a' - 'A');
    }
    if (modulePath) {
        const auto separator = value.find_last_of(":/\\");
        if (separator != std::string::npos) value.erase(0, separator + 1);
        for (const std::string_view extension : {".mod", ".rim", ".sav"}) {
            if (value.size() >= extension.size() &&
                value.compare(value.size() - extension.size(), extension.size(), extension) == 0) {
                value.resize(value.size() - extension.size());
                break;
            }
        }
    }
    return value.size() <= 32 && value.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") ==
        std::string::npos;
}

struct Snapshot {
    std::string from, to, waypoint, movies;
    int worker = -1;
    int movieRestorePending = -1;
    bool moviesRetired() const
    {
        return worker == 0 && movieRestorePending == 0 && movies == "none";
    }
};

inline bool snapshot(Address server, Address destination, Snapshot& context)
{
    int pending = 0, loading = 0, starting = 0;
    if (destination != server + 0x10084 || !read(server + 0x10080, pending) || pending != 1 ||
        !read(server + 0x100b4, loading) || loading != 1 ||
        !read(server + 0x1007c, starting) || starting != 1 ||
        !readString(destination, context.to, true) ||
        !readString(server + 0x1008c, context.waypoint))
        return false;
    // Call the same exact-image getter used by the stock TransitionModule.
    using Getter = Address (__thiscall*)(Address);
    const Address source = reinterpret_cast<Getter>(0x0052f4c0)(server);
    if (!source || !readString(source + 0x5c, context.from, true) ||
        context.from.empty() || context.to.empty())
        return false;

    Address app = 0, client = 0, internal = 0;
    if (!read(0x00a1b4a4, app) || !app || !read(app + 4, client) || !client ||
        !read(client, internal) || !internal || !read(internal + 0x200, context.movieRestorePending))
        return false;
    using MovieStatus = int (__thiscall*)(Address);
    context.worker = reinterpret_cast<MovieStatus>(0x00740160)(client);
    MovieList queue{};
    if (!read(internal + 0x2d8, queue) || queue.count < 0 || queue.count > 6 ||
        queue.capacity < queue.count || (queue.count && !queue.entries))
        return false;
    context.movies.clear();
    for (int i = 0; i < queue.count; ++i) {
        std::string movie;
        if (!readString(queue.entries + sizeof(EngineString) * static_cast<unsigned>(i), movie) ||
            movie.empty())
            return false;
        if (i) context.movies += ',';
        context.movies += movie;
    }
    if (context.movies.empty()) context.movies = "none";
    return true;
}

template<unsigned N> constexpr EngineString literal(const char (&value)[N])
{
    return {value, N};
}

inline bool firstTelos(Address server)
{
    // The detached map provider's exact first-arrival predicate. Qualify the
    // same types and values against the installed effective provider.
    const auto background = literal("003EBO_BACKGROUND");
    const auto entered = literal("201_FIRST_ENTER");
    const Address globals = server + 0x100fc;
    using Find = int (__thiscall*)(Address, const EngineString*);
    const auto find = reinterpret_cast<Find>(0x006545b0);
    const int backgroundId = find(globals, &background);
    const int enteredId = find(globals, &entered);
    unsigned short backgroundType = 0, enteredType = 0;
    if (backgroundId < 0 || enteredId < 0 ||
        !read(globals + 0x16 + static_cast<unsigned>(backgroundId) * 0x18, backgroundType) ||
        !read(globals + 0x16 + static_cast<unsigned>(enteredId) * 0x18, enteredType) ||
        (backgroundType >> 14) != 1 || (enteredType >> 14) != 0)
        return false;
    unsigned char backgroundValue = 0;
    int enteredValue = -1;
    using GetNumber = void (__thiscall*)(Address, const EngineString*, unsigned char*);
    using GetBoolean = void (__thiscall*)(Address, const EngineString*, int*);
    reinterpret_cast<GetNumber>(0x00654860)(globals, &background, &backgroundValue);
    reinterpret_cast<GetBoolean>(0x00654740)(globals, &entered, &enteredValue);
    return backgroundValue == 1 && enteredValue == 0;
}

// Fixed campaign admission lives in kja_bridge.ini. Gameplay options use their writable file.
inline const wchar_t* ini() { return sboption01::legacy_ini_path; }

inline std::wstring field(const wchar_t* key)
{
    wchar_t buffer[1024]{};
    const auto n = GetPrivateProfileStringW(L"sbseam03", key, L"", buffer,
                                           static_cast<DWORD>(std::size(buffer)), ini());
    return n < std::size(buffer) - 1 ? std::wstring(buffer, n) : std::wstring{};
}

[[noreturn]] inline void abandon(const char* reason)
{
    log("SBSEAM03 abandon reason=%s original_calls=0", reason);
    // A player-selected quit leaves the native caller and last save as they
    // were. There is no synthetic travel or save/load call from this frame.
    ExitProcess(0);
}

// Story and travel producers own their Rust flight. This observer only traces
// the native arrival and always returns to the untouched transition caller.
inline void __cdecl beforeOriginal(Address server, Address destination)
{
    if (!armed || GetCurrentThreadId() != gameThread || traceCount >= 128) return;
    alignas(16) unsigned char fp[512];
    _fxsave(fp);
    try {
        Snapshot context;
        if (field(L"trace") == L"1" && snapshot(server, destination, context)) {
            ++traceCount;
            log("SBSEAM03 stock from=%s to=%s waypoint=%s movies=%s",
                context.from.c_str(), context.to.c_str(), context.waypoint.c_str(), context.movies.c_str());
        }
    } catch (...) {}
    _fxrstor(fp);
}

// The patched instruction is still a CALL. Its original return address and
// arguments are untouched. After the interlude, tail-enter the same callee.
inline __declspec(naked) void entry()
{
    __asm {
        pushfd
        pushad
        mov eax,[esp+40]
        mov ecx,[esp+24]
        push eax
        push ecx
        call beforeOriginal
        add esp,8
        popad
        popfd
        jmp dword ptr [original]
    }
}

inline bool install()
{
    auto* target = reinterpret_cast<void*>(callSite);
    std::array<unsigned char, stockCall.size()> current{};
    if (!read(callSite, current) || current != stockCall) return false;
    auto patch = stockCall;
    const std::uint32_t displacement = reinterpret_cast<Address>(&entry) - (callSite + patch.size());
    std::memcpy(patch.data() + 1, &displacement, sizeof(displacement));
    DWORD protection = 0;
    if (!VirtualProtect(target, patch.size(), PAGE_EXECUTE_READWRITE, &protection)) return false;
    std::memcpy(target, patch.data(), patch.size());
    const auto process = GetCurrentProcess();
    const bool flushed = FlushInstructionCache(process, target, patch.size()) != FALSE;
    if (!flushed) {
        std::memcpy(target, stockCall.data(), stockCall.size());
        if (!FlushInstructionCache(process, target, stockCall.size()))
            log("SBSEAM03 byte_rollback_unverified stop_playtest=1");
    }
    DWORD unused = 0;
    const bool restored = VirtualProtect(target, patch.size(), protection, &unused) != FALSE;
    if (!restored) log("SBSEAM03 protection_restore_failed stop_playtest=1");
    return flushed && restored;
}

inline void configure(const char* measuredSha, DWORD thread, bool k1, Log reporter)
{
    if (armed || !reporter || !sboption01::available() || GetCurrentThreadId() != thread ||
        !measuredSha || std::strcmp(measuredSha, sblive02::exactSha) ||
        GetModuleHandleW(nullptr) != reinterpret_cast<HMODULE>(0x00400000) ||
        field(L"native_hook") != L"1")
        return;
    host = k1 ? Host::k1 : Host::k2;
    log = reporter;
    gameThread = thread;
    armed = install();
    log("SBSEAM03 hook host=%s installed=%d", k1 ? "k1" : "k2", int(armed));
}

} // namespace sbseam03::native
