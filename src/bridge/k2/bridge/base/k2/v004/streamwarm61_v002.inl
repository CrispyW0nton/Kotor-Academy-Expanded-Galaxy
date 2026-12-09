// Coordinator: build offline, [kja] streamwarm default 0 = OFF until it is measured against the FPS baseline (IOWARM47
// slow_frame count + worst-file lines, before vs after). Each file stalled once per session (its first use that
// session), almost always after IOWARM47's read-ahead had finished. Most were files never used before on that install
// (not yet in kja_warm_list.txt), but p_atton_crit / p_atton_bat3 / p_t3m3_slock were already read ahead and still cost
// 108 / 85 / 132 ms: cached data alone does not remove the cost, which points at the main-thread CreateFileA itself.
// What this does (both games), only with [kja] streamwarm=1 and IOWARM47 on (it lives inside IOWARM47's CreateFileA
// hook).
//  1. learns every main-thread open of a file below stream*\ with its exact CreateFileA arguments ->
//     patches/kja_streamwarm_list.txt (optional shipped seed: patches/kja_streamwarm_seed.txt, same format).
//  2. a background thread, after IOWARM47's own read-ahead, reads each listed file once through its own handle ([kja]
//     streamwarm_read=1, up to 16 MB a file) and then opens a SPARE handle with the game's exact arguments.
//  3. when the game's main thread opens the same file with the same arguments, the hook hands it the spare instead of
//     opening the file on the main thread; the worker opens a new spare within ~250 ms.
// The game gets a never-read handle to the same file with the same access, share mode, disposition (OPEN_EXISTING) and
// flags, at position 0, and GetLastError = 0, as CreateFileA OPEN_EXISTING success leaves it. Spares are only kept for
// GENERIC_READ opens that share reading, without OVERLAPPED / NO_BUFFERING / DELETE_ON_CLOSE. If the game ever hits a
// sharing violation on a file we hold, the spare is closed, that file is never spared again this session, and the
// game's open is retried at once. Off (the default): the hook adds one atomic load per CreateFileA and nothing else
// runs. Our own code; no game memory, logic or file content is changed. Handle safety.
//  (1) A spare is used once: take removes it from `spares` under the lock before returning it; from then on the game owns
//      and closes it. Nothing here keeps, shares, duplicates, reads or closes a handed handle again; a refill opens a NEW one.
//  (2) A spare is opened by place and never read or moved (the warm read uses a separate handle in read_once), so it
//      sits at file position 0. take hands it over only when the game's call is OPEN_EXISTING, sa and template null.
//      GENERIC_READ, sharing reads, none of OVERLAPPED / NO_BUFFERING / DELETE_ON_CLOSE, AND access, share and flags equal
//      the spare's exactly, for the same file (same path below the game folder). Anything else is a miss: the real
//      CreateFileA runs as before.
//  (3) On a module change (module_rt.module, main thread) every unused spare leaves the map at once and the worker closes it
//      ("STREAMWARM61 module... closed=N"); spares are then re-placed in the background. At process exit the worker stops
//      (exit49_down: Windows has already ended the other threads) and the kernel closes every handle of the process, so no
//      spare outlives it; nothing is logged then (EXIT49: no locks or file writes on the way out).
namespace sw61 {
struct Args {
    DWORD access = 0, share = 0, flags = 0;
};
struct Spare {
    HANDLE h;
    Args a;
};
static SRWLOCK sl = SRWLOCK_INIT;
struct SG {
    SG() { AcquireSRWLockExclusive(&sl); }
    ~SG() { ReleaseSRWLockExclusive(&sl); }
};
static std::unordered_map<std::string, Spare> spares; // path below the game folder -> one ready handle (sl)
static std::unordered_map<std::string, Args> known;   // seed + list + learned this session (sl)
static std::unordered_set<std::string> dropped; // a spare caused a sharing violation: never again this session (sl)
static std::vector<std::string> order, refill;  // first-pass order; handed out or newly learned -> place a spare (sl)
static std::vector<std::pair<std::string, Args>> learned; // to append to the list file (sl)
static std::vector<HANDLE> closing; // unused spares taken out on a module change; the worker closes them (sl)
struct Event {
    char kind;
    float ms;
    Args a;
    char name[124];
};
static std::vector<Event> events; // logged by tick on the main thread (sl)
static wchar_t list_file[MAX_PATH]{};
static bool read_data = true;
static unsigned max_spares = 1024;
static std::atomic<long> warm_done{0};
static unsigned w_files = 0, w_missing = 0, w_spares = 0;
static double w_mb = 0, w_seconds = 0;

static bool key(LPCSTR name, std::string& r) {
    return rel(name, r) && r.compare(0, 6, "stream") == 0;
}
static bool spareable(DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD flags, HANDLE tpl) {
    return !sa && !tpl && disp == OPEN_EXISTING && access == GENERIC_READ && (share & FILE_SHARE_READ) &&
           !(flags & (FILE_FLAG_OVERLAPPED | FILE_FLAG_NO_BUFFERING | FILE_FLAG_DELETE_ON_CLOSE));
}
static void event(char kind, const std::string& r, double ms, const Args& a) { // sl held
    if (events.size() >= 512) return;
    Event e{};
    e.kind = kind;
    e.ms = float(ms);
    e.a = a;
    strncpy_s(e.name, sizeof e.name, r.c_str(), _TRUNCATE);
    events.push_back(e);
}

static HANDLE take(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD flags,
                   HANDLE tpl) {
    if (GetCurrentThreadId() != main_thread || !spareable(access, share, sa, disp, flags, tpl))
        return INVALID_HANDLE_VALUE;
    try {
        std::string r;
        if (!key(name, r)) return INVALID_HANDLE_VALUE;
        SG g;
        const auto it = spares.find(r);
        if (it == spares.end() || it->second.a.access != access || it->second.a.share != share ||
            it->second.a.flags != flags)
            return INVALID_HANDLE_VALUE;
        refill.push_back(r);
        event('h', r, 0, it->second.a);
        const HANDLE h = it->second.h;
        spares.erase(it);
        return h;
    } catch (...) {
        return INVALID_HANDLE_VALUE;
    }
}
static void learn(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD flags, HANDLE tpl,
                  uint64_t dt, bool handed, bool main) {
    if (!main || handed) return; // handed: take logged it
    try {
        std::string r;
        if (!key(name, r)) return;
        const Args a{access, share, flags};
        const bool ok = spareable(access, share, sa, disp, flags, tpl);
        HANDLE stale = INVALID_HANDLE_VALUE;
        {
            SG g;
            event(ok ? 'm' : 'n', r, double(dt) * 1000.0 / double(freq), a);
            if (!ok || dropped.count(r)) return;
            const auto it = known.find(r);
            if (it == known.end()) {
                if (known.size() >= 8192) return;
                known.emplace(r, a);
                learned.emplace_back(r, a);
            } else if (it->second.access != access || it->second.share != share || it->second.flags != flags) {
                it->second = a;
                learned.emplace_back(r, a);
                const auto sp = spares.find(r);
                if (sp != spares.end()) {
                    stale = sp->second.h;
                    spares.erase(sp);
                }
            }
            refill.push_back(r);
        }
        if (stale != INVALID_HANDLE_VALUE) CloseHandle(stale);
    } catch (...) {}
}
static bool drop(LPCSTR name) {
    try {
        std::string r;
        if (!key(name, r)) return false;
        HANDLE h = INVALID_HANDLE_VALUE;
        {
            SG g;
            dropped.insert(r);
            const auto it = spares.find(r);
            if (it == spares.end()) return false;
            event('d', r, 0, it->second.a);
            h = it->second.h;
            spares.erase(it);
        }
        CloseHandle(h);
        return true;
    } catch (...) {
        return false;
    }
}

static uint64_t read_once(const std::string& r, std::vector<char>& buf) { // worker: data + whatever runs on open
    const std::string p = std::string(root) + r;
    const HANDLE h = CreateFileA(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                 nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (h == INVALID_HANDLE_VALUE) return ~0ull;
    uint64_t total = 0;
    DWORD got = 0;
    while (total < (16ull << 20) && !exit49_down()) {
        polite();
        if (!ReadFile(h, buf.data(), DWORD(buf.size()), &got, nullptr) || !got) break;
        total += got;
    }
    CloseHandle(h);
    return total;
}
static void
place(const std::string& r) { // worker: one spare for r unless one is ready, it was dropped or the cap is reached
    Args a;
    {
        SG g;
        if (spares.count(r) || dropped.count(r) || spares.size() >= max_spares) return;
        const auto it = known.find(r);
        if (it == known.end()) return;
        a = it->second;
    }
    const std::string p = std::string(root) + r;
    const HANDLE h = CreateFileA(p.c_str(), a.access, a.share, nullptr, OPEN_EXISTING, a.flags, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    bool keep = false;
    {
        SG g;
        const auto it = known.find(r);
        if (!spares.count(r) && !dropped.count(r) && it != known.end() && it->second.access == a.access &&
            it->second.share == a.share && it->second.flags == a.flags) {
            spares.emplace(r, Spare{h, a});
            keep = true;
        }
    }
    if (!keep) CloseHandle(h);
}
static unsigned close_all() { // main thread: every unused spare out of the map, worker closes them; all known re-placed
    try {
        SG g;
        const unsigned n = unsigned(spares.size());
        for (const auto& x : spares) closing.push_back(x.second.h);
        spares.clear();
        for (const auto& k : known) refill.push_back(k.first);
        return n;
    } catch (...) {
        return 0;
    }
}
static void flush() { // worker: append what this session learned
    std::vector<std::pair<std::string, Args>> take_list;
    {
        SG g;
        if (learned.empty()) return;
        take_list.swap(learned);
    }
    std::string out;
    char t[48];
    for (const auto& x : take_list) {
        snprintf(t, sizeof t, "|%08lx|%lx|%08lx\r\n", x.second.access, x.second.share, x.second.flags);
        out += x.first;
        out += t;
    }
    const HANDLE h =
        CreateFileW(list_file, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER sz{};
    if (GetFileSizeEx(h, &sz) && sz.QuadPart < (1ll << 20)) {
        DWORD w = 0;
        WriteFile(h, out.data(), DWORD(out.size()), &w, nullptr);
    }
    CloseHandle(h);
}
static DWORD WINAPI worker(LPVOID) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    while (!ahead_done.load()) {
        if (exit49_down()) return 0;
        Sleep(250);
    } // IOWARM47's own read-ahead first
    LARGE_INTEGER t0, t1;
    QueryPerformanceCounter(&t0);
    uint64_t bytes = 0;
    try {
        std::vector<char> buf(256u << 10);
        std::vector<std::string> todo;
        {
            SG g;
            todo = order;
        }
        for (const auto& r : todo) {
            if (exit49_down()) return 0;
            if (read_data) {
                const uint64_t n = read_once(r, buf);
                if (n == ~0ull) {
                    ++w_missing;
                    continue;
                }
                bytes += n;
            }
            polite();
            place(r);
            ++w_files;
        }
    } catch (...) {}
    QueryPerformanceCounter(&t1);
    w_mb = double(bytes) / 1048576.0;
    w_seconds = double(t1.QuadPart - t0.QuadPart) / double(freq);
    {
        SG g;
        w_spares = unsigned(spares.size());
    }
    warm_done.store(1);
    for (unsigned n = 0;; ++n) {
        if (exit49_down()) return 0;
        Sleep(250);
        try {
            std::vector<HANDLE> shut;
            std::vector<std::string> take_list;
            {
                SG g;
                shut.swap(closing);
                take_list.swap(refill);
            }
            for (const HANDLE h : shut) CloseHandle(h);
            if (!take_list.empty()) {
                polite();
                for (const auto& r : take_list) place(r);
            }
            if (n % 16 == 15) flush();
        } catch (...) {}
    }
}

static void load_list(const wchar_t* p,
                      unsigned& count) { // lines: <path below the game folder>|<access hex>|<share hex>|<flags hex>
    const HANDLE h =
        CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    const DWORD size = GetFileSize(h, nullptr);
    std::string text;
    if (size && size < (2u << 20)) {
        text.resize(size);
        DWORD got = 0;
        if (!ReadFile(h, &text[0], size, &got, nullptr)) got = 0;
        text.resize(got);
    }
    CloseHandle(h);
    for (size_t at = 0; at < text.size();) {
        size_t e = text.find('\n', at);
        if (e == std::string::npos) e = text.size();
        std::string line = text.substr(at, e - at);
        at = e + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        const size_t b2 = line.rfind('|');
        if (b2 == std::string::npos || b2 < 4) continue;
        const size_t b1 = line.rfind('|', b2 - 1);
        if (b1 == std::string::npos || b1 < 2) continue;
        const size_t b0 = line.rfind('|', b1 - 1);
        if (b0 == std::string::npos || !b0) continue;
        std::string name = line.substr(0, b0);
        for (auto& c : name) c = char(tolower(static_cast<unsigned char>(c)));
        const Args a{DWORD(strtoul(line.c_str() + b0 + 1, nullptr, 16)),
                     DWORD(strtoul(line.c_str() + b1 + 1, nullptr, 16)),
                     DWORD(strtoul(line.c_str() + b2 + 1, nullptr, 16))};
        if (name.size() > 180 || name.compare(0, 6, "stream") != 0 || name.find(':') != std::string::npos ||
            name.find("..") != std::string::npos)
            continue;
        if (!spareable(a.access, a.share, nullptr, OPEN_EXISTING, a.flags, nullptr) || known.size() >= 8192) continue;
        if (known.emplace(name, a).second) {
            order.push_back(name);
            ++count;
        }
    }
}
static void start(const wchar_t* ini) { // main thread, from IOWARM47 install after its hooks are in
    if (!GetPrivateProfileIntW(L"kja", L"streamwarm", 0, ini)) return; // default OFF: nothing below runs
    read_data = GetPrivateProfileIntW(L"kja", L"streamwarm_read", 1, ini) != 0;
    const UINT m = GetPrivateProfileIntW(L"kja", L"streamwarm_max", 1024, ini);
    max_spares = m < 1 ? 1u : (m > 4096 ? 4096u : unsigned(m));
    unsigned ns = 0, nl = 0;
    try {
        wchar_t seed[MAX_PATH];
        path(seed, L"kja_streamwarm_seed.txt");
        path(list_file, L"kja_streamwarm_list.txt");
        load_list(seed, ns);
        load_list(list_file, nl);
    } catch (...) {
        log("STREAMWARM61 start failed (memory)");
        return;
    }
    const HANDLE t = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
    on.store(t != nullptr); // the hooks consult `on`: set last
    log("STREAMWARM61 on v002 seed=%u list=%u read=%d max=%u worker=%d", ns, nl, int(read_data), max_spares,
        int(t != nullptr));
}
static void tick() { // main thread, once per frame (from IOWARM47 tick)
    if (!on.load(std::memory_order_relaxed)) return;
    static bool told = false;
    static char last[sizeof module_rt.module]{};
    if (module_rt.module[0] &&
        strncmp(last, module_rt.module, sizeof last) != 0) { // module change (empty = loading: ignored)
        if (last[0]) {
            const unsigned n = close_all();
            log("STREAMWARM61 module %s -> %.31s closed=%u (re-placed in the background)", last, module_rt.module, n);
        }
        strncpy_s(last, sizeof last, module_rt.module, _TRUNCATE);
    }
    std::vector<Event> ev;
    {
        SG g;
        if (!events.empty()) ev.swap(events);
    }
    for (const auto& e : ev) {
        if (e.kind == 'h')
            log("STREAMWARM61 hand file=%s", e.name);
        else if (e.kind == 'd')
            log("STREAMWARM61 drop file=%s (sharing violation: spare closed, open retried)", e.name);
        else
            log("STREAMWARM61 miss file=%s open_ms=%.1f access=%08lx share=%lx flags=%08lx spareable=%d", e.name,
                double(e.ms), e.a.access, e.a.share, e.a.flags, int(e.kind == 'm'));
    }
    if (!told && warm_done.load()) {
        told = true;
        log("STREAMWARM61 warmed files=%u missing=%u spares=%u MB=%.1f seconds=%.1f", w_files, w_missing, w_spares,
            w_mb, w_seconds);
    }
}
} // namespace sw61
