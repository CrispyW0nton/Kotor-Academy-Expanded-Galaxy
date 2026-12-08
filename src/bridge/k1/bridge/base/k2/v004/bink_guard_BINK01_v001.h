#pragma once
// Guard for the vanilla BinkGetSummary quotient overflow.
//
// Root cause [C, disassembly of binkw32.dll 1.5.21.0, stamp 3FD699B6, sha256 d963112e...]: _BinkGetSummary@8 (RVA
// 0x12190) computes BINKSUMMARY.TotalReadSpeed (+0x4C) as BytesRead (HBINK+0x134) * 1000 / (IO TotalTime ms
// (HBINK+0x13C) + 1) with MUL ecx then a 32-bit DIV at RVA 0x12296. When the movie's reads averaged more than ~4.29
// GB/s (file served from the Windows file cache on a fast machine), the quotient does not fit in 32 bits: #DE ->
// 0xC0000095 (STATUS_INTEGER_OVERFLOW). swkotor2.exe 1.0.2.0 calls BinkGetSummary at every movie end or skip
// (0x0040CB5A in the movie close, 0x0040D9FE after the modal movie loop, both on K2's movie thread created at
// 0x0040C94B) and never reads the result (dead debug call).
//
// Fix: point swkotor2's IAT slot for _BinkGetSummary@8 (0x009864C8, valid only for the exact EXE the bridge already
// gates on) at summary_guard. The guard predicts the overflow from the two fields; when it would fault it zero-fills
// the summary instead of calling binkw32 (K2 discards it anyway); otherwise it calls binkw32 unchanged, inside SEH that
// catches only 0xC0000094/0xC0000095. INI-gated: [kja] bink_summary_guard (code default 0 = no write at all). Installed
// from DllMain so the startup intro movies are covered too (KotorPatcher loads the bridge before them).
#include <windows.h>
#include <stdint.h>
#include <string.h>

namespace kja_bink01 {

constexpr uint32_t kBinkStamp = 0x3FD699B6u;  // binkw32.dll 1.5.21.0 PE TimeDateStamp (WER: Fault Module Timestamp)
constexpr uint32_t kSummaryRva = 0x00012190u; // _BinkGetSummary@8
constexpr uint32_t kOffFrames = 0x008u, kOffFrameNum = 0x00Cu;
constexpr uint32_t kOffBytesRead = 0x134u, kOffIoTotalMs = 0x13Cu;
constexpr size_t kSummaryBytes = 0x7Cu;          // 31 dwords (rep stosd ecx=0x1F at RVA 0x121DA)
constexpr uintptr_t kK2SummaryIat = 0x009864C8u; // swkotor2.exe 1.0.2.0 IAT slot of _BinkGetSummary@8

typedef void(__stdcall* SummaryFn)(void* bink, void* summary);

// Exactly the native arithmetic: divisor = io_ms + 1 in 32 bits (inc edx), dividend = bytes * 1000 in 64 bits (mul).
inline bool read_speed_faults(uint32_t bytes, uint32_t io_ms) {
    const uint32_t divisor = io_ms + 1u;
    if (!divisor) return true;                                    // 0xC0000094
    return (uint64_t(bytes) * 1000ull) / divisor > 0xFFFFFFFFull; // 0xC0000095
}
// Measured average read throughput in MB/s (1e6 bytes), for the log only.
inline uint32_t read_speed_mbps(uint32_t bytes, uint32_t io_ms) {
    return uint32_t(uint64_t(bytes) * 1000ull / (uint64_t(io_ms) + 1ull) / 1000000ull);
}

enum : uint8_t { kNative = 0, kSkipped = 1, kCaught = 2 };
inline const char* action_name(uint8_t a) {
    return a == kSkipped ? "skipped" : a == kCaught ? "caught" : "native";
}

struct Record {
    uint32_t bytes, io_ms, frames, frame_num, code;
    uint8_t action;
};

struct State { // zero-initialised static storage: safe to touch from DllMain
    LONG enabled, installed, layout;
    SummaryFn original;
    void** slot;
    uint32_t stamp;
    const char* reason;
    volatile LONG calls, skipped, caught, native;
    Record ring[16];
    volatile LONG reserve, head; // writers: reserve a slot, fill it, then publish in order
    LONG flushed;                // reader (game thread) only
};
inline State g_state;

namespace detail {
inline bool peek(const void* bink, Record& r) {
    __try {
        const uint8_t* p = static_cast<const uint8_t*>(bink);
        r.frames = *reinterpret_cast<const uint32_t*>(p + kOffFrames);
        r.frame_num = *reinterpret_cast<const uint32_t*>(p + kOffFrameNum);
        r.bytes = *reinterpret_cast<const uint32_t*>(p + kOffBytesRead);
        r.io_ms = *reinterpret_cast<const uint32_t*>(p + kOffIoTotalMs);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline int filter(DWORD code) {
    return (code == EXCEPTION_INT_OVERFLOW || code == EXCEPTION_INT_DIVIDE_BY_ZERO) ? EXCEPTION_EXECUTE_HANDLER
                                                                                    : EXCEPTION_CONTINUE_SEARCH;
}
inline bool call(SummaryFn fn, void* bink, void* summary, DWORD& code) {
    __try {
        fn(bink, summary);
        return true;
    } __except (filter(code = GetExceptionCode())) {
        return false;
    }
}
inline void push(const Record& r) { // K2's movie thread (0x0040D430); K2 joins it before the next movie
    const LONG i = InterlockedIncrement(&g_state.reserve) - 1;
    g_state.ring[i & 15] = r;
    while (InterlockedCompareExchange(&g_state.head, i + 1, i) != i) YieldProcessor();
}
} // namespace detail

inline void __stdcall summary_guard(void* bink, void* summary) {
    State& g = g_state;
    InterlockedIncrement(&g.calls);
    Record r{};
    const bool have = bink && g.layout && detail::peek(bink, r);
    if (have && read_speed_faults(r.bytes, r.io_ms)) {
        if (summary) memset(summary, 0, kSummaryBytes);
        r.action = kSkipped;
        InterlockedIncrement(&g.skipped);
        detail::push(r);
        return;
    }
    DWORD code = 0;
    if (detail::call(g.original, bink, summary, code)) {
        InterlockedIncrement(&g.native);
        if (bink) {
            r.action = kNative;
            detail::push(r);
        }
        return;
    }
    if (summary) memset(summary, 0, kSummaryBytes);
    r.action = kCaught;
    r.code = code;
    InterlockedIncrement(&g.caught);
    detail::push(r);
}

// Reads [kja] bink_summary_guard; patches *slot only when it still holds binkw32's own export. Returns the reason.
inline const char* install(const wchar_t* ini, void** slot = reinterpret_cast<void**>(kK2SummaryIat),
                           HMODULE bink = nullptr) {
    State& g = g_state;
    if (g.installed) return g.reason;
    g.enabled = GetPrivateProfileIntW(L"kja", L"bink_summary_guard", 0, ini) == 1;
    if (!g.enabled) return g.reason = "disabled";
    if (!bink) bink = GetModuleHandleW(L"binkw32.dll");
    if (!bink) return g.reason = "no_binkw32";
    const FARPROC real = GetProcAddress(bink, "_BinkGetSummary@8");
    if (!real) return g.reason = "no_export";
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(bink);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(reinterpret_cast<const uint8_t*>(bink) + dos->e_lfanew);
    g.stamp = nt->FileHeader.TimeDateStamp;
    g.layout = g.stamp == kBinkStamp &&
               uintptr_t(real) - uintptr_t(bink) == kSummaryRva; // field offsets proven only for 1.5.21
    if (*slot != reinterpret_cast<void*>(real)) return g.reason = "slot_mismatch";
    DWORD old = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return g.reason = "protect_failed";
    g.original = reinterpret_cast<SummaryFn>(real);
    g.slot = slot;
    InterlockedExchangePointer(slot, reinterpret_cast<void*>(&summary_guard));
    VirtualProtect(slot, sizeof(void*), old, &old);
    g.installed = 1;
    return g.reason = g.layout ? "ok" : "ok_seh_only";
}

// Only for a dynamic unload (FreeLibrary); restores binkw32 if the slot still points at the guard.
inline void uninstall() {
    State& g = g_state;
    if (!g.installed || !g.slot || *g.slot != reinterpret_cast<void*>(&summary_guard)) return;
    DWORD old = 0;
    if (!VirtualProtect(g.slot, sizeof(void*), PAGE_READWRITE, &old)) return;
    InterlockedExchangePointer(g.slot, reinterpret_cast<void*>(g.original));
    VirtualProtect(g.slot, sizeof(void*), old, &old);
    g.installed = 0;
}

// Game thread (KjaFrame): next guarded movie summary not yet logged. N = its 1-based record index.
inline bool next(Record& r, LONG& n) {
    State& g = g_state;
    const LONG head = g.head;
    if (g.flushed < head - 16) g.flushed = head - 16;
    if (g.flushed >= head) return false;
    r = g.ring[g.flushed & 15];
    n = ++g.flushed;
    return true;
}

} // namespace kja_bink01
