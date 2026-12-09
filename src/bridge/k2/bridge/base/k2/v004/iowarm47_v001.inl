// The test copy is on a hard disk where one cold file read measured 50-70 ms. This file, both games.
//   1. times the game's own file opens / reads on the main thread and names them on every slow frame (proof, frame by
//      frame).
//   2. remembers which 64 KB blocks of which files the game reads during live play -> patches/kja_warm_list.txt.
//   3. reads those blocks ahead on a background thread (low CPU and disk priority) at the next start, so the engine's
//      own first use comes out of the system's file cache. A shipped patches/kja_warm_seed.txt (optional) is read the
//      same way.
// The worker no longer runs in THREAD_MODE_BACKGROUND_BEGIN (see worker); the read-ahead yields to the game's main
// thread by watching its file calls instead. The hooks take no lock while the process is exiting. Read-only towards the
// game: no game memory, logic or file is changed. [kja] iowarm=0 turns everything off, [kja] iowarm_ahead=0 keeps the
// timing and the list but reads nothing ahead. Our own code. (the root file includes <string> <vector> <unordered_map>
// <unordered_set> <algorithm> at file scope: this file sits inside its namespace)
namespace iowarm47 {
typedef HANDLE(WINAPI* CreateA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef BOOL(WINAPI* ReadF)(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
static CreateA real_create = nullptr;
static ReadF real_read = nullptr;
static SRWLOCK lock = SRWLOCK_INIT;
struct Guard {
    Guard() { AcquireSRWLockExclusive(&lock); }
    ~Guard() { ReleaseSRWLockExclusive(&lock); }
};
struct Shared {
    Shared() { AcquireSRWLockShared(&lock); }
    ~Shared() { ReleaseSRWLockShared(&lock); }
};
static std::unordered_map<HANDLE, uint32_t> handles; // the game's read handles -> file id
static std::unordered_map<std::string, uint32_t> ids;
static std::vector<std::string> names;
static std::unordered_set<uint64_t> seen;
static std::vector<uint64_t> fresh; // (file id << 32) | 64 KB block number
static std::atomic<long> live{0}, let_go{0}, holding{0}, ahead_done{0}, main_io{0};
static std::atomic<unsigned long> main_io_tick{0}; // When the game's main thread last left a file call
static DWORD main_thread = 0;
static char root[MAX_PATH]{};
static size_t root_len = 0;
static wchar_t list_path[MAX_PATH]{};
static uint64_t freq = 1, f_ticks = 0, f_worst = 0;
static uint32_t f_reads = 0, f_opens = 0, f_new = 0, f_worst_id = ~0u;
static bool live_set = false;
struct Range {
    uint32_t id, first, count;
};
static std::vector<Range> warm;
static std::vector<std::string> warm_names; // written before the worker starts, read-only afterwards
static unsigned a_files = 0, a_missing = 0, a_ranges = 0;
static double a_mb = 0, a_seconds = 0;
static bool a_let_go = false;
namespace sw61 { // Forward declarations (body: streamwarm61_v002.inl, included before install)
static std::atomic<bool> on{false};
static HANDLE take(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static void learn(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE, uint64_t, bool, bool);
static bool drop(LPCSTR);
}

static bool rel(const char* p, std::string& out) { // lower-case path below the game folder
    char full[MAX_PATH];
    if (!p || !*p || !root_len) return false;
    const DWORD n = GetFullPathNameA(p, MAX_PATH, full, nullptr);
    if (!n || n >= MAX_PATH || n <= root_len || _strnicmp(full, root, root_len) != 0) return false;
    out.assign(full + root_len);
    if (out.size() > 180) return false;
    for (auto& c : out) c = char(tolower(static_cast<unsigned char>(c)));
    return out.compare(0, 6, "saves\\") != 0 && out.compare(0, 8, "patches\\") != 0;
}
static uint32_t id_of(const std::string& r) { // exclusive lock held (or single-threaded start)
    const auto it = ids.find(r);
    if (it != ids.end()) return it->second;
    if (names.size() >= 60000) return ~0u;
    const uint32_t id = uint32_t(names.size());
    names.push_back(r);
    ids.emplace(r, id);
    return id;
}

static HANDLE WINAPI hook_create(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp,
                                 DWORD flags, HANDLE tpl) {
    if (exit49_down()) return real_create(name, access, share, sa, disp, flags, tpl); // No locks on the way out
    const bool main = GetCurrentThreadId() == main_thread;
    LARGE_INTEGER a, b;
    QueryPerformanceCounter(&a);
    if (main) main_io.store(1);
    HANDLE h = sw61::on ? sw61::take(name, access, share, sa, disp, flags, tpl) : INVALID_HANDLE_VALUE;
    const bool sw_handed = h != INVALID_HANDLE_VALUE;
    DWORD err = 0;
    if (!sw_handed) {
        h = real_create(name, access, share, sa, disp, flags, tpl);
        err = GetLastError();
    }
    if (h == INVALID_HANDLE_VALUE && err == ERROR_SHARING_VIOLATION && sw61::on && sw61::drop(name)) {
        h = real_create(name, access, share, sa, disp, flags, tpl);
        err = GetLastError();
    } // Our spare held it
    if (h == INVALID_HANDLE_VALUE && err == ERROR_SHARING_VIOLATION &&
        holding.load()) { // our read-ahead may hold this file: it lets go for good, then one more try
        let_go.store(1);
        for (int i = 0; i < 150 && holding.load(); ++i) Sleep(2);
        h = real_create(name, access, share, sa, disp, flags, tpl);
        err = GetLastError();
    }
    QueryPerformanceCounter(&b);
    uint32_t id = ~0u;
    if (h != INVALID_HANDLE_VALUE) {
        try {
            std::string r;
            const bool reading =
                (access & GENERIC_READ) && !(access & GENERIC_WRITE) && !(flags & FILE_FLAG_OVERLAPPED) && rel(name, r);
            Guard g;
            if (reading) id = id_of(r);
            if (id != ~0u)
                handles[h] = id;
            else
                handles.erase(h);
        } catch (...) {}
    }
    if (sw61::on && h != INVALID_HANDLE_VALUE)
        sw61::learn(name, access, share, sa, disp, flags, tpl, uint64_t(b.QuadPart - a.QuadPart), sw_handed, main);
    if (main) {
        const uint64_t dt = uint64_t(b.QuadPart - a.QuadPart);
        f_ticks += dt;
        ++f_opens;
        if (dt > f_worst) {
            f_worst = dt;
            f_worst_id = id;
        }
        main_io_tick.store(GetTickCount());
        main_io.store(0);
    }
    SetLastError(err);
    return h;
}

static BOOL WINAPI hook_read(HANDLE h, LPVOID buf, DWORD n, LPDWORD got, LPOVERLAPPED ov) {
    if (exit49_down()) return real_read(h, buf, n, got, ov); // No locks on the way out
    const bool main = GetCurrentThreadId() == main_thread;
    uint32_t id = ~0u;
    uint64_t off = 0;
    if (main && !ov) { // only the main thread's plain reads are timed and remembered
        {
            Shared s;
            const auto it = handles.find(h);
            if (it != handles.end()) id = it->second;
        }
        if (id != ~0u) {
            LONG hi = 0;
            const DWORD lo = SetFilePointer(h, 0, &hi, FILE_CURRENT);
            if (lo == INVALID_SET_FILE_POINTER)
                id = ~0u;
            else
                off = (uint64_t(uint32_t(hi)) << 32) | lo;
        }
    }
    LARGE_INTEGER a, b;
    QueryPerformanceCounter(&a);
    if (main) main_io.store(1);
    const BOOL ok = real_read(h, buf, n, got, ov);
    const DWORD err = GetLastError();
    QueryPerformanceCounter(&b);
    if (main) {
        main_io_tick.store(GetTickCount());
        main_io.store(0);
    }
    if (main) {
        const uint64_t dt = uint64_t(b.QuadPart - a.QuadPart);
        f_ticks += dt;
        ++f_reads;
        if (dt > f_worst) {
            f_worst = dt;
            f_worst_id = id;
        }
        if (ok && id != ~0u && n && live.load(std::memory_order_relaxed)) {
            try {
                Guard g;
                const uint64_t c0 = off >> 16, c1 = (off + n - 1) >> 16;
                for (uint64_t c = c0; c <= c1 && c - c0 < 4096 && c < 0x01000000ull; ++c) {
                    const uint64_t key = (uint64_t(id) << 32) | c;
                    if (seen.size() < 400000 && seen.insert(key).second) {
                        fresh.push_back(key);
                        ++f_new;
                    }
                }
            } catch (...) {}
        }
    }
    SetLastError(err);
    return ok;
}

static bool swap(const char* dll, const char* sym, void* repl,
                 void** orig) { // one import of the game's own exe; refused when someone else already owns it
    auto base = reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (!base || dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 4096) return false;
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) return false;
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return false;
    const HMODULE lib = GetModuleHandleA(dll);
    const void* expected = lib ? reinterpret_cast<const void*>(GetProcAddress(lib, sym)) : nullptr;
    if (!expected) return false;
    for (auto d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); d->Name; ++d) {
        if (_stricmp(reinterpret_cast<const char*>(base + d->Name), dll) != 0 || !d->OriginalFirstThunk) continue;
        auto nm = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + d->OriginalFirstThunk);
        auto val = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + d->FirstThunk);
        for (; nm->u1.AddressOfData; ++nm, ++val) {
            if (IMAGE_SNAP_BY_ORDINAL32(nm->u1.Ordinal)) continue;
            if (std::strcmp(reinterpret_cast<const char*>(
                                reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + nm->u1.AddressOfData)->Name),
                            sym) != 0)
                continue;
            if (val->u1.Function != reinterpret_cast<uintptr_t>(expected)) return false;
            DWORD old = 0;
            if (!VirtualProtect(&val->u1.Function, 4, PAGE_READWRITE, &old)) return false;
            *orig = reinterpret_cast<void*>(static_cast<uintptr_t>(val->u1.Function));
            val->u1.Function = static_cast<DWORD>(reinterpret_cast<uintptr_t>(repl));
            VirtualProtect(&val->u1.Function, 4, old, &old);
            return true;
        }
    }
    return false;
}

static void load(const wchar_t* p) { // lines: <path below the game folder>|<first 64 KB block>|<blocks>
    const HANDLE h =
        CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    const DWORD size = GetFileSize(h, nullptr);
    std::string text;
    if (size && size < (8u << 20)) {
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
        const size_t b1 = line.rfind('|');
        if (b1 == std::string::npos || b1 < 2) continue;
        const size_t b0 = line.rfind('|', b1 - 1);
        if (b0 == std::string::npos || !b0) continue;
        const unsigned long first = strtoul(line.c_str() + b0 + 1, nullptr, 10),
                            count = strtoul(line.c_str() + b1 + 1, nullptr, 10);
        std::string name = line.substr(0, b0);
        if (!count || count > 4096 || first > 0x00ffffffu || name.size() > 180 || name[0] == '\\' ||
            name.find(':') != std::string::npos || name.find("..") != std::string::npos)
            continue;
        const uint32_t id = id_of(name);
        if (id == ~0u || seen.size() > 380000) continue;
        for (unsigned long c = 0; c < count; ++c) seen.insert((uint64_t(id) << 32) | (first + c));
        warm.push_back({id, uint32_t(first), uint32_t(count)});
    }
}

static void flush() { // worker thread: append what this session read for the first time
    try {
        std::vector<uint64_t> take;
        {
            Guard g;
            if (fresh.empty()) return;
            take.swap(fresh);
        }
        std::sort(take.begin(), take.end());
        std::vector<std::pair<uint32_t, std::string>> nm;
        {
            Shared s;
            uint32_t last = ~0u;
            for (const uint64_t k : take) {
                const uint32_t id = uint32_t(k >> 32);
                if (id != last && id < names.size()) {
                    nm.emplace_back(id, names[id]);
                    last = id;
                }
            }
        }
        std::string out;
        size_t ni = 0;
        for (size_t i = 0; i < take.size();) {
            const uint32_t id = uint32_t(take[i] >> 32), first = uint32_t(take[i]);
            size_t j = i + 1;
            while (j < take.size() && uint32_t(take[j] >> 32) == id && uint32_t(take[j]) == first + uint32_t(j - i) &&
                   j - i < 4096)
                ++j;
            while (ni < nm.size() && nm[ni].first < id) ++ni;
            if (ni < nm.size() && nm[ni].first == id) {
                char t[40];
                snprintf(t, sizeof t, "|%u|%u\r\n", first, unsigned(j - i));
                out += nm[ni].second;
                out += t;
            }
            i = j;
        }
        const HANDLE h = CreateFileW(list_path, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
                                     FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return;
        LARGE_INTEGER sz{};
        if (GetFileSizeEx(h, &sz) && sz.QuadPart < (3ll << 20)) {
            DWORD w = 0;
            WriteFile(h, out.data(), DWORD(out.size()), &w, nullptr);
        }
        CloseHandle(h);
    } catch (...) {}
}

static void
polite() { // The game's own reads go first - wait until its main thread has left the disk alone for 120 ms (10 s at most)
    for (int i = 0; i < 2000 && !let_go.load(); ++i) {
        if (!main_io.load() && GetTickCount() - main_io_tick.load() >= 120) return;
        Sleep(5);
    }
}
static DWORD WINAPI worker(LPVOID ahead) {
    // That put this thread's disk reads AND its page faults at the lowest disk priority: on a busy disk the thread can
    // sit in one for minutes, cannot be ended while it does (a process that will not go away), and may hold the heap
    // lock meanwhile. polite keeps the read-ahead out of the game's way instead.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    Sleep(1500);
    LARGE_INTEGER t0, t1;
    QueryPerformanceCounter(&t0);
    uint64_t bytes = 0;
    if (ahead) {
        try {
            std::vector<char> buf(1u << 20);
            HANDLE h = INVALID_HANDLE_VALUE;
            uint32_t open_id = ~0u;
            for (const auto& w : warm) {
                if (let_go.load()) {
                    a_let_go = true;
                    break;
                }
                if (bytes >= (1024ull << 20)) break;
                if (w.id != open_id) {
                    if (h != INVALID_HANDLE_VALUE) {
                        CloseHandle(h);
                        h = INVALID_HANDLE_VALUE;
                        holding.store(0);
                    }
                    open_id = w.id;
                    if (w.id >= warm_names.size()) continue;
                    const std::string p = std::string(root) + warm_names[w.id];
                    holding.store(1);
                    h = CreateFileA(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
                    if (h == INVALID_HANDLE_VALUE) {
                        holding.store(0);
                        ++a_missing;
                    } else
                        ++a_files;
                }
                if (h == INVALID_HANDLE_VALUE) continue;
                LARGE_INTEGER pos;
                pos.QuadPart = static_cast<long long>(w.first) << 16;
                if (!SetFilePointerEx(h, pos, nullptr, FILE_BEGIN)) continue;
                uint64_t left = uint64_t(w.count) << 16;
                ++a_ranges;
                while (left && !let_go.load()) {
                    polite();
                    DWORD got = 0;
                    const DWORD ask = DWORD(left < (256u << 10) ? left : (256u << 10));
                    if (!ReadFile(h, buf.data(), ask, &got, nullptr) || !got) break;
                    left -= got;
                    bytes += got;
                }
            }
            if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        } catch (...) {}
        holding.store(0);
    }
    QueryPerformanceCounter(&t1);
    a_mb = double(bytes) / 1048576.0;
    a_seconds = double(t1.QuadPart - t0.QuadPart) / double(freq);
    ahead_done.store(1);
    for (;;) {
        Sleep(4000);
        flush();
    }
}

#include "streamwarm61_v002.inl" // Spare handles for streamed sounds ([kja] streamwarm, default 0 = off)
static bool install() {
    wchar_t ini[MAX_PATH];
    path(ini, L"kja_bridge.ini");
    if (!GetPrivateProfileIntW(L"kja", L"iowarm", 1, ini)) {
        log("IOWARM47 off (kja_bridge.ini iowarm=0)");
        return false;
    }
    const bool ahead = GetPrivateProfileIntW(L"kja", L"iowarm_ahead", 1, ini) != 0;
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    freq = uint64_t(f.QuadPart);
    main_thread = GetCurrentThreadId();
    const DWORD n = GetModuleFileNameA(nullptr, root, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    char* s = strrchr(root, '\\');
    if (!s) return false;
    s[1] = 0;
    root_len = strlen(root);
    bool a = false, b = false;
    try {
        wchar_t seed[MAX_PATH];
        path(seed, L"kja_warm_seed.txt");
        path(list_path, L"kja_warm_list.txt");
        load(seed);
        load(list_path);
        warm_names = names;
        a = swap("KERNEL32.dll", "CreateFileA", reinterpret_cast<void*>(&hook_create),
                 reinterpret_cast<void**>(&real_create));
        b = swap("KERNEL32.dll", "ReadFile", reinterpret_cast<void*>(&hook_read), reinterpret_cast<void**>(&real_read));
    } catch (...) {
        log("IOWARM47 start failed (memory)");
        return a || b;
    }
    const HANDLE t = CreateThread(nullptr, 0, worker, ahead ? reinterpret_cast<LPVOID>(1) : nullptr, 0, nullptr);
    if (t) CloseHandle(t);
    log("IOWARM47 on v002 open_hook=%d read_hook=%d list_files=%u list_ranges=%u ahead=%d worker=%d", int(a), int(b),
        unsigned(names.size()), unsigned(warm.size()), int(ahead), int(t != nullptr));
    sw61::start(ini); // [kja] streamwarm (default 0 = off)
    return a || b;
}

static void tick() { // once per game frame, main thread
    static int on = -1;
    static uint64_t last = 0;
    static unsigned said = 0;
    static bool told = false;
    if (on < 0) on = install() ? 1 : 0;
    if (on <= 0) return;
    if (!live_set) live.store(0);
    live_set = false; // the previous frame never reached live play
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    const double ms = last ? double(uint64_t(q.QuadPart) - last) * 1000.0 / double(freq) : 0.0;
    last = uint64_t(q.QuadPart);
    const double io = double(f_ticks) * 1000.0 / double(freq);
    if (ms < 5000.0 && (ms >= 100.0 || io >= 40.0) && said < 6000) {
        ++said;
        char w[200] = "-";
        if (f_worst_id != ~0u) {
            Shared s;
            if (f_worst_id < names.size()) {
                strncpy_s(w, sizeof w, names[f_worst_id].c_str(), _TRUNCATE);
            }
        }
        log("IOWARM47 slow_frame frame_ms=%.1f file_ms=%.1f opens=%u reads=%u new_blocks=%u worst_ms=%.1f worst=%s live=%ld",
            ms, io, f_opens, f_reads, f_new, double(f_worst) * 1000.0 / double(freq), w, live.load());
    }
    f_ticks = f_worst = 0;
    f_reads = f_opens = f_new = 0;
    f_worst_id = ~0u;
    if (!told && ahead_done.load()) {
        told = true;
        log("IOWARM47 read ahead files=%u missing=%u ranges=%u MB=%.1f seconds=%.1f let_go_for_game=%d", a_files,
            a_missing, a_ranges, a_mb, a_seconds, int(a_let_go));
    }
    sw61::tick(); // Its log lines, main thread
}
static void set_live(bool v) {
    live.store(v ? 1 : 0);
    live_set = true;
}
} // namespace iowarm47
