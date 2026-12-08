#pragma once
// Game-thread I/O and stall attribution helpers.
//  - IniStamp: replaces per-frame GetPrivateProfileIntW sampling. Keys are re-read only when the file's size or
//    last-write time changed. The metadata query (no data read) runs every call while the file is "hot" (written in the
//    last 2 s) and at most once per period while it is cold, so live INI edits apply within one period (1 s in the
//    bridge) and a rapid series of edits is seen call by call exactly as before.
//  - KeptAppender: the LOG-01 kept-open pattern for the 10 Hz CSVs (one WriteFile per row; no stat/open/seek/close per
//    row; rotation at the same size limit by counting bytes; the header is written when the opened file is empty).
//  - Perf01: QPC breadcrumbs for one K2 frame (KjaFrame sections, render hooks, K2-native gaps). Logs one line only for
//    frames at or above a threshold ([kja] perf01_slow_ms, 0 = off). Costs one QPC read per mark when on, nothing when
//    off.
// Pure Win32; no native K2 addresses. Game-thread only unless stated.
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
namespace kja_perf106 {
struct IniStamp {
    // Racy-timestamp rule (as in git's racy-index check): the file system stamps writes with the system clock tick
    // (about 15.6 ms), so two same-size edits inside one tick look identical. A file written in the last hot_ms is
    // therefore treated as changed on every call, which keeps rapid edits (tests, live tuning) exactly as before.
    static constexpr uint64_t hot_100ns = 2ull * 10000000ull; // 2 s
    uint64_t next_ms = 0, size = 0;
    FILETIME write{};
    bool exists = false, primed = false, hot = false;
    uint32_t stats = 0;
    static uint64_t u64(const FILETIME& f) { return (uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime; }
    // true = the caller must (re)read its keys now: first call, after invalidate, the file changed since the last stat,
    // or it is still hot. period_ms > 0 additionally limits the stat itself to once per period while the file is cold.
    bool due(const wchar_t* path, uint64_t now_ms, uint64_t period_ms = 0) {
        if (primed && !hot && period_ms && now_ms < next_ms) return false;
        next_ms = now_ms + period_ms;
        ++stats;
        WIN32_FILE_ATTRIBUTE_DATA a{};
        const bool e = path && path[0] && GetFileAttributesExW(path, GetFileExInfoStandard, &a) != 0;
        const uint64_t s = e ? (uint64_t(a.nFileSizeHigh) << 32) | a.nFileSizeLow : 0;
        const FILETIME w = e ? a.ftLastWriteTime : FILETIME{};
        FILETIME sys{};
        GetSystemTimeAsFileTime(&sys);
        const uint64_t t = u64(sys), wt = u64(w);
        const bool now_hot = e && (wt >= t || t - wt < hot_100ns);
        const bool changed = !primed || hot || now_hot || e != exists || s != size || wt != u64(write);
        primed = true;
        exists = e;
        size = s;
        write = w;
        hot = now_hot;
        return changed;
    }
    void invalidate() {
        primed = false;
        hot = false;
        next_ms = 0;
    }
};
// rotate(full,limit) is the bridge's rotate_full (same size rule and rotated name as append_file).
struct KeptAppender {
    HANDLE handle = INVALID_HANDLE_VALUE;
    uint64_t size = 0;
    uint32_t opens = 0, failures = 0;
    void close() {
        if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
        handle = INVALID_HANDLE_VALUE;
    }
    bool put(const char* data, size_t n) {
        DWORD wrote = 0;
        if (!n) return true;
        if (!WriteFile(handle, data, DWORD(n), &wrote, nullptr) || wrote != n) {
            close();
            ++failures;
            return false;
        } // reopen next row
        size += wrote;
        return true;
    }
    bool write(const wchar_t* full, uint64_t limit, const char* header, const char* row, size_t n,
               bool (*rotate)(const wchar_t*, uint64_t)) {
        if (handle != INVALID_HANDLE_VALUE && size >= limit) close();
        if (handle == INVALID_HANDLE_VALUE) {
            if (rotate && !rotate(full, limit)) {
                ++failures;
                return false;
            }
            handle = CreateFileW(full, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                 nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (handle == INVALID_HANDLE_VALUE) {
                ++failures;
                return false;
            }
            ++opens;
            LARGE_INTEGER s{};
            size = GetFileSizeEx(handle, &s) ? uint64_t(s.QuadPart) : 0;
            if (size == 0 && header && !put(header, strlen(header))) return false;
        }
        return put(row, n);
    }
    ~KeptAppender() { close(); }
};
namespace perf01 {
enum : unsigned { sections = 12 };
inline bool on = false;
inline double slow_ms = 0;
inline uint64_t freq = 0;
inline uint64_t now() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return uint64_t(t.QuadPart);
}
struct Hook {
    uint64_t total = 0, first = 0, last_end = 0;
    uint32_t calls = 0;
    uint64_t max = 0;
};
struct Frame {
    uint64_t begin = 0, end = 0, mark[sections]{};
    Hook render, cull, skin;
    uint32_t frame = 0;
    uint64_t first_hook = 0, last_hook_end = 0;
};
inline Frame cur{};
inline uint32_t logged = 0, slow_total = 0;
inline double worst_ms = 0;
inline void configure(int ms) {
    slow_ms = ms > 0 ? double(ms) : 0;
    on = slow_ms > 0;
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    freq = uint64_t(f.QuadPart);
    cur = Frame{};
}
inline void mark(unsigned i) {
    if (on && i < sections) cur.mark[i] = now();
}
inline double ms(uint64_t a, uint64_t b) {
    return (a && b && b >= a && freq) ? double(b - a) * 1000.0 / double(freq) : -1.0;
}
// Hook timing (render/cull/skin); called by the wrappers around the existing detour targets.
inline uint64_t hook_begin() {
    if (!on) return 0;
    uint64_t t = now();
    if (!cur.first_hook) cur.first_hook = t;
    return t;
}
inline void hook_end(Hook& h, uint64_t t0) {
    if (!on || !t0) return;
    uint64_t t = now(), d = t - t0;
    h.total += d;
    ++h.calls;
    if (d > h.max) h.max = d;
    cur.last_hook_end = t;
}
// Formats the finished frame [cur.begin, next_begin) into out; returns false when it is below the threshold.
inline bool finish(uint64_t next_begin, char* out, size_t cap, const char* state) {
    if (!on || !cur.begin || !freq) return false;
    const double total = ms(cur.begin, next_begin);
    if (total < slow_ms) return false;
    ++slow_total;
    if (total > worst_ms) worst_ms = total;
    char sec[sections * 10 + 8]{};
    size_t used = 0;
    uint64_t prev = cur.begin;
    for (unsigned i = 1; i < sections; ++i) {
        const uint64_t m = cur.mark[i];
        int n;
        if (!m)
            n = snprintf(sec + used, sizeof(sec) - used, "%s-", i > 1 ? "," : "");
        else {
            n = snprintf(sec + used, sizeof(sec) - used, "%s%.1f", i > 1 ? "," : "", ms(prev, m));
            prev = m;
        }
        if (n < 0 || size_t(n) >= sizeof(sec) - used) break;
        used += size_t(n);
    }
    const uint64_t kend = cur.end ? cur.end : prev;
    const double tail = ms(prev, kend), pre = cur.first_hook ? ms(kend, cur.first_hook) : -1.0;
    const double post = ms(cur.last_hook_end ? cur.last_hook_end : kend, next_begin);
    auto hm = [](const Hook& h) { return h.calls ? double(h.total) * 1000.0 / double(freq) : 0.0; };
    auto hx = [](const Hook& h) { return h.calls ? double(h.max) * 1000.0 / double(freq) : 0.0; };
    snprintf(out, cap,
             "PERF01 slow frame=%u total_ms=%.1f kjaframe_ms=%.1f sec_ms=[%s] tail_ms=%.1f pre_render_ms=%.1f "
             "render_ms=%.1f/%u max=%.1f cull_ms=%.1f/%u max=%.1f skin_ms=%.1f/%u max=%.1f post_ms=%.1f %s n=%u",
             cur.frame, total, ms(cur.begin, kend), sec, tail, pre, hm(cur.render), cur.render.calls, hx(cur.render),
             hm(cur.cull), cur.cull.calls, hx(cur.cull), hm(cur.skin), cur.skin.calls, hx(cur.skin), post,
             state ? state : "", slow_total);
    return true;
}
inline void begin(uint64_t t, uint32_t frame) {
    cur = Frame{};
    cur.begin = t;
    cur.frame = frame;
}
}
}
