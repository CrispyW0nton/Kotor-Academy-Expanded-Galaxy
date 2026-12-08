#pragma once
#include "handoff_peer_VERT05a_v001.h"
#include "../../protocol/kja_handoff_VERT02_v001.h"
#include <atomic>
#include <string>
#include <fstream>
#include <sstream>
#include <set>
#include <vector>
#include <cstdarg>
namespace kja_peer05 {
struct Paths {
    std::wstring exe, cwd, base, home, pidfile;
    bool k1_campaign = false;                 // Immutable owning bridge folder, never the menu selection
    std::wstring modules_ini, modules_status; // Module cvars carried by a VERT05 restart (empty = none, as before)
    std::string
        map = "kja_plcaa",
        message =
            "Live Combat stopped: Jedi Academy is not running. Playing classic KOTOR. Toggle Live Combat to retry.";
    // One honest message per fallback class. `message` (fallback_message) is now shown only when JA is actually not
    // running (dead/exit/disabled/restart failure). Used by handoff_bridge_HANDOFF02_v001.inl.
    std::string reconnect_message = "Live Combat is reconnecting to Jedi Academy...";
    std::string handoff_message =
        "Live Combat paused: Jedi Academy is running but missed the hand-off. Playing classic KOTOR for now; retrying automatically.";
    std::string handoff_manual_message =
        "Live Combat paused: Jedi Academy is running but missed the hand-off. Playing classic KOTOR. Toggle Live Combat to retry.";
    std::string incompatible_message =
        "Live Combat unavailable: this Jedi Academy build does not answer the KOTOR hand-off (version mismatch). Playing classic KOTOR. Toggle Live Combat to retry.";
    std::string unavailable_message =
        "Live Combat unavailable: KOTOR-side Live Combat is not ready (see the bridge log). Playing classic KOTOR.";
};
inline std::string trim(std::string s) {
    auto a = s.find_first_not_of(" \t\r");
    if (a == s.npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}
inline std::wstring wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0);
    if (!n) return {};
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), w.data(), n);
    return w;
}
inline bool map_valid(const std::string& s) {
    if (s.empty() || s.size() > 31) return false;
    for (unsigned char c : s)
        if (!isalnum(c) && c != '_' && c != '/') return false;
    return s.find("..") == s.npos;
}
inline bool absolute(const std::wstring& s) {
    return s.size() > 3 && iswalpha(s[0]) && s[1] == L':' && (s[2] == L'/' || s[2] == L'\\');
}
inline bool configure(const wchar_t* file, Config& c, Paths& p) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return true; // missing means conservative defaults
    Config next;
    Paths paths;
    std::string line, section;
    std::set<std::string> keys;
    bool ok = true, seen_peer = false;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            if (line.back() != ']') {
                ok = false;
                continue;
            }
            section = line.substr(1, line.size() - 2);
            if (section == "peer") {
                if (seen_peer) ok = false;
                seen_peer = true;
            }
            continue;
        }
        if (section != "peer") continue;
        auto at = line.find('=');
        if (at == line.npos) {
            ok = false;
            continue;
        }
        auto k = trim(line.substr(0, at)), v = trim(line.substr(at + 1));
        if (!keys.insert(k).second) {
            ok = false;
            continue;
        }
        uint32_t* dest = nullptr;
        uint32_t lo = 0, hi = 0;
        if (k == "peer_dead_ms") {
            dest = &next.dead_ms;
            lo = 500;
            hi = 60000;
        } else if (k == "peer_restart_max") {
            dest = &next.restart_max;
            lo = 1;
            hi = 10;
        } else if (k == "peer_restart_window_s") {
            dest = &next.window_s;
            lo = 10;
            hi = 3600;
        } else if (k == "peer_ready_timeout_ms") {
            dest = &next.ready_ms;
            lo = 1000;
            hi = 180000;
        } else if (k == "peer_hang_kill_ms") {
            dest = &next.hang_kill_ms;
            hi = 600000;
        } else if (k == "fallback_message_ms") {
            dest = &next.message_ms;
            lo = 1000;
            hi = 120000;
        } else if (k == "peer_autorestart") {
            if (v != "0" && v != "1")
                ok = false;
            else
                next.autorestart = v == "1";
        } else if (k == "fallback_message") {
            if (v.empty() || v.size() > 240)
                ok = false;
            else
                paths.message = v;
        }
        // Optional robustness keys; absent keys keep the kja_handoff02::Policy defaults.
        else if (k == "handoff02") {
            if (v != "0" && v != "1")
                ok = false;
            else
                next.handoff02.enabled = v == "1";
        } else if (k == "handoff_auto_retry") {
            if (v != "0" && v != "1")
                ok = false;
            else
                next.handoff02.auto_retry = v == "1";
        } else if (k == "handoff_window_ms") {
            dest = &next.handoff02.window.window_ms;
            lo = 500;
            hi = 10000;
        } else if (k == "handoff_frame_cap_ms") {
            dest = &next.handoff02.window.frame_cap_ms;
            lo = 16;
            hi = 1000;
        } else if (k == "handoff_settle_frames") {
            dest = &next.handoff02.window.settle_frames;
            lo = 1;
            hi = 30;
        } else if (k == "handoff_busy_ms") {
            dest = &next.handoff02.window.busy_ms;
            hi = 5000;
        } else if (k == "handoff_retries") {
            dest = &next.handoff02.retries;
            hi = 10;
        } else if (k == "handoff_backoff_ms") {
            dest = &next.handoff02.backoff_ms;
            lo = 50;
            hi = 10000;
        } else if (k == "handoff_auto_max") {
            dest = &next.handoff02.auto_max;
            hi = 20;
        } else if (k == "handoff_auto_ms") {
            dest = &next.handoff02.auto_ms;
            lo = 500;
            hi = 120000;
        } else if (k == "handoff_healthy_ms") {
            dest = &next.handoff02.healthy_ms;
            hi = 30000;
        } else if (k == "reconnect_message" || k == "handoff_message" || k == "handoff_manual_message" ||
                   k == "incompatible_message" || k == "unavailable_message") {
            if (v.empty() || v.size() > 240)
                ok = false;
            else
                (k == "reconnect_message"        ? paths.reconnect_message
                 : k == "handoff_message"        ? paths.handoff_message
                 : k == "handoff_manual_message" ? paths.handoff_manual_message
                 : k == "incompatible_message"   ? paths.incompatible_message
                                                 : paths.unavailable_message) = v;
        } else if (k == "map") {
            if (!map_valid(v))
                ok = false;
            else
                paths.map = v;
        } else if (k == "exe" || k == "cwd" || k == "basepath" || k == "homepath" || k == "pidfile" ||
                   k == "modules_ini" || k == "modules_status") {
            auto w = wide(v);
            if (!v.empty() && (!absolute(w) || w.find(L'"') != w.npos)) ok = false;
            if (k == "exe")
                paths.exe = w;
            else if (k == "cwd")
                paths.cwd = w;
            else if (k == "basepath")
                paths.base = w;
            else if (k == "homepath")
                paths.home = w;
            else if (k == "modules_ini")
                paths.modules_ini = w;
            else if (k == "modules_status")
                paths.modules_status = w;
            else
                paths.pidfile = w;
        } else
            ok = false;
        if (dest) {
            if (v.empty() || v.find_first_not_of("0123456789") != v.npos || v.size() > 9) {
                ok = false;
                continue;
            }
            unsigned long n = strtoul(v.c_str(), nullptr, 10);
            if (n < lo || n > hi)
                ok = false;
            else
                *dest = uint32_t(n);
        }
    }
    if (paths.pidfile.empty() && !paths.home.empty()) paths.pidfile = paths.home + L"\\kja_ja.pid";
    c = next;
    p = paths;
    if (!ok) c.autorestart = false;
    return ok;
}
inline uint64_t ft(FILETIME t) {
    return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime;
}
inline std::wstring normalized(const std::wstring& s) {
    wchar_t b[32768]{};
    DWORD n = GetFullPathNameW(s.c_str(), 32768, b, nullptr);
    if (!n || n >= 32768) return {};
    std::wstring r(b);
    for (auto& x : r) {
        if (x == L'/') x = L'\\';
        x = towlower(x);
    }
    return r;
}
struct ProcessInfo {
    DWORD pid = 0;
    uint64_t created = 0;
    bool alive = false, valid = false, unknown = false;
};
inline ProcessInfo pidfile_process(const Paths& p) {
    ProcessInfo r;
    if (p.pidfile.empty() || p.exe.empty()) return r;
    HANDLE f = CreateFileW(p.pidfile.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return r;
    FILETIME wrote{};
    char buf[32]{};
    DWORD got = 0;
    bool good = GetFileTime(f, nullptr, nullptr, &wrote) && ReadFile(f, buf, 31, &got, nullptr);
    CloseHandle(f);
    auto s = trim(buf);
    if (!good || got >= 31 || s.empty() || s.find_first_not_of("0123456789\n") != s.npos) return r;
    char* end = nullptr;
    unsigned long pid = strtoul(s.c_str(), &end, 10);
    if (!pid || (*end && strcmp(end, "\n"))) return r;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, DWORD(pid));
    if (!h) {
        r.unknown = GetLastError() == ERROR_ACCESS_DENIED;
        return r;
    }
    wchar_t image[32768]{};
    DWORD count = 32768;
    FILETIME birth{}, exit{}, kernel{}, user{};
    const bool match = QueryFullProcessImageNameW(h, 0, image, &count) && normalized(image) == normalized(p.exe);
    good = GetProcessTimes(h, &birth, &exit, &kernel, &user) != 0;
    r.valid = good && pid_identity(match, ft(birth), ft(wrote));
    if (r.valid) {
        r.pid = DWORD(pid);
        r.created = ft(birth);
        r.alive = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
    }
    CloseHandle(h);
    return r;
}
inline bool exists(const std::wstring& p) {
    return !p.empty() && GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}
inline bool preserve(const std::wstring& p) {
    if (!exists(p)) return true;
    for (unsigned i = 1; i < 1000000; ++i) {
        wchar_t tail[48];
        swprintf_s(tail, L".kja_backup_v%03u", i);
        auto dest = p + tail;
        if (CopyFileW(p.c_str(), dest.c_str(), TRUE)) return true;
        if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    }
    return false;
}
inline std::wstring quote(const std::wstring& s) {
    std::wstring r = L"\"";
    unsigned slash = 0;
    for (auto c : s) {
        if (c == L'\\') {
            ++slash;
            continue;
        }
        r.append(c == L'"' ? slash * 2 + 1 : slash, L'\\');
        slash = 0;
        r += c;
    }
    r.append(slash * 2, L'\\');
    return r + L"\"";
}
// A restart must carry the module cvars the launcher passed (check_modules_MOD01b launch_args). modules_status may name
// a file or a directory; a directory (default <homepath>\modrt01_launch, C007) yields its newest
// kja_modules_status_*.ini, i.e. the launch check of the session being restarted. Worker thread only (file IO).
inline std::wstring module_status_file(const Paths& p) {
    if (p.modules_ini.empty()) return {};
    std::wstring dir =
        p.modules_status.empty() ? (p.home.empty() ? std::wstring() : p.home + L"\\modrt01_launch") : p.modules_status;
    if (dir.empty()) return {};
    const DWORD a = GetFileAttributesW(dir.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) return {};
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) return dir;
    std::wstring best;
    uint64_t at = 0;
    WIN32_FIND_DATAW d{};
    HANDLE h = FindFirstFileW((dir + L"\\kja_modules_status_*.ini").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return {};
    do {
        if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && ft(d.ftLastWriteTime) >= at) {
            at = ft(d.ftLastWriteTime);
            best = dir + L"\\" + d.cFileName;
        }
    } while (FindNextFileW(h, &d));
    FindClose(h);
    return best;
}
inline std::wstring module_arguments(const Paths& p, const std::wstring& status) {
    if (p.modules_ini.empty()) return {};
    std::wstring r = L" +set kja_modules_ini " + quote(p.modules_ini);
    if (!status.empty()) r += L" +set kja_modules_status " + quote(status);
    return r;
}
inline std::wstring campaign_arguments(const Paths& p) {
    return p.k1_campaign ? L" +set kja_campaign k1 +set kja_k1_campaign_runtime 1" : L"";
}
inline std::wstring arguments(const Paths& p, const std::string& map,
                              const std::wstring& module_status = std::wstring()) {
    return quote(p.exe) + L" +set fs_basepath " + quote(p.base) + L" +set fs_homepath " + quote(p.home) +
           L" +set kja_enable 1 +set kja_hidden 1 +set logfile 2 +set r_fullscreen 0 +set r_mode -1 +set r_customwidth 320"
           L" +set r_customheight 240 +set r_swapInterval 0 +set com_introPlayed 1 +set kja_startup 1" +
           module_arguments(p, module_status) + campaign_arguments(p) + L" +exec kja.cfg +devmap " + wide(map) +
           L" +exec kja_binds.cfg";
}
inline std::wstring newest_crash(const Paths& p) {
    std::wstring best;
    uint64_t at = 0;
    std::vector<std::wstring> dirs;
    if (!p.base.empty()) dirs.push_back(p.base + L"\\base");
    if (!p.home.empty()) dirs.push_back(p.home + L"\\base");
    if (!p.cwd.empty()) dirs.push_back(p.cwd);
    for (const auto& dir : dirs) {
        WIN32_FIND_DATAW d{};
        HANDLE h = FindFirstFileW((dir + L"\\kja_crash_*").c_str(), &d);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            std::wstring n = d.cFileName;
            auto ext = n.substr(n.find_last_of(L'.') == n.npos ? n.size() : n.find_last_of(L'.'));
            if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (ext == L".txt" || ext == L".dmp") &&
                ft(d.ftLastWriteTime) >= at) {
                at = ft(d.ftLastWriteTime);
                best = dir + L"\\" + n;
            }
        } while (FindNextFileW(h, &d));
        FindClose(h);
    }
    return best;
}
struct Snapshot {
    ProcessInfo process{};
    Source source = Source::none;
    bool restarting = false, failed = false;
    unsigned attempts = 0, generation = 0, commands = 0;
    uint64_t ready_ms = 0;
    char reason[40] = "";
    wchar_t crash[1024]{};
};
// Only this worker performs filesystem/process IO. Main thread uses try-lock snapshots and atomic commands, never waits
// for launch/READY or process exit.
struct Worker {
    Config cfg;
    Paths paths;
    kja_shared* main = nullptr;
    kja_handoff::Shared* side = nullptr;
    HANDLE thread = nullptr;
    std::atomic<HANDLE> child{nullptr};
    std::atomic<int> command{0};
    std::atomic<bool> quit{false};
    HANDLE job = nullptr;
    bool ensure_job() {
        if (job) return true;
        HANDLE j = CreateJobObjectW(nullptr, nullptr);
        if (!j) return false;
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!SetInformationJobObject(j, JobObjectExtendedLimitInformation, &info, sizeof(info))) {
            CloseHandle(j);
            return false;
        }
        job = j;
        return true;
    } // never closed: the handle's release at process exit is what kills the child
    SRWLOCK lock = SRWLOCK_INIT;
    Snapshot published{};
    void (*log)(const char*, ...) = nullptr;
    char messages[16][384]{};
    unsigned message_count = 0;
    void trace(const char* format, ...) {
        char text[384]{};
        va_list args;
        va_start(args, format);
        vsnprintf(text, sizeof(text), format, args);
        va_end(args);
        AcquireSRWLockExclusive(&lock);
        if (message_count < 16) strcpy_s(messages[message_count++], text);
        ReleaseSRWLockExclusive(&lock);
    }
    void drain() {
        char batch[16][384];
        unsigned count = 0;
        if (!TryAcquireSRWLockExclusive(&lock)) return;
        count = message_count;
        memcpy(batch, messages, sizeof(batch));
        message_count = 0;
        ReleaseSRWLockExclusive(&lock);
        if (log)
            for (unsigned i = 0; i < count; ++i) log("%s", batch[i]);
    }
    bool snapshot(Snapshot& out) {
        if (!TryAcquireSRWLockShared(&lock)) return false;
        out = published;
        ReleaseSRWLockShared(&lock);
        return true;
    }
    void publish(const Snapshot& s) {
        AcquireSRWLockExclusive(&lock);
        published = s;
        ReleaseSRWLockExclusive(&lock);
    }
    bool request(int c) {
        int idle = 0;
        return command.compare_exchange_strong(idle, c);
    }
    bool fresh(kja_ja_block& j) {
        return main && kja::header(*main) && kja::read(main->ja, j) && (j.flags & KJA_JA_RUNNING) &&
               kja::age_ms(j.qpc, kja::now(), kja::frequency()) <= KJA_STALE_MS;
    }
    void stop_owned() {
        HANDLE h = child.load();
        if (h && WaitForSingleObject(h, 0) == WAIT_TIMEOUT) TerminateProcess(h, 0x56523035);
    }
    void exit_owned() {
        quit = true;
        HANDLE h = child.exchange(nullptr);
        if (h) {
            TerminateProcess(h, 0x56523035);
            CloseHandle(h);
        }
    } // process-detach: no waits/native calls
    static DWORD WINAPI entry(void* self) {
        static_cast<Worker*>(self)->run();
        return 0;
    }
    bool start() {
        thread = CreateThread(nullptr, 0, entry, this, 0, nullptr);
        return thread != nullptr;
    }
    void shutdown() {
        quit = true;
        if (thread) {
            WaitForSingleObject(thread, 5000);
            CloseHandle(thread);
            thread = nullptr;
        }
        exit_owned();
    }
    void run() {
        Snapshot s;
        RestartBudget budget;
        Identity identity;
        ProcessInfo external_history{};
        DWORD child_pid = 0;
        uint64_t child_birth = 0, started = 0, dead_since = 0;
        bool last_alive = false, crash_scanned = false;
        std::string last_map = paths.map;
        uint64_t child_qpc_floor = 0;
        while (!quit) {
            auto ext = pidfile_process(paths);
            HANDLE own = child.load();
            bool own_alive = own && WaitForSingleObject(own, 0) == WAIT_TIMEOUT;
            if (ext.valid)
                external_history = ext;
            else {
                external_history.alive = false;
                external_history.unknown = ext.unknown;
            }
            s.process = own_alive   ? ProcessInfo{child_pid, child_birth, true, true, false}
                        : ext.valid ? ext
                        : own       ? ProcessInfo{child_pid, child_birth, false, true, false}
                                    : external_history;
            s.source = own_alive                ? Source::child
                       : ext.valid              ? Source::pidfile
                       : own                    ? Source::child
                       : external_history.valid ? Source::pidfile
                                                : Source::none;
            kja_ja_block j{};
            bool live = fresh(j);
            const uint64_t now = GetTickCount64();
            if (live) {
                std::string m(j.map_name, strnlen(j.map_name, 32));
                if (map_valid(m)) last_map = m;
                if (identity.observe(s.process.pid, s.process.created, j.frame, j.qpc)) ++s.generation;
            }
            if (last_alive && !s.process.alive) {
                auto path = newest_crash(paths);
                wcsncpy_s(s.crash, path.c_str(), _TRUNCATE);
            }
            last_alive = s.process.alive;
            if (!live) {
                if (!dead_since) dead_since = now;
            } else
                dead_since = 0;
            if (dead_since && now - dead_since >= cfg.dead_ms && !crash_scanned) {
                auto path = newest_crash(paths);
                wcsncpy_s(s.crash, path.c_str(), _TRUNCATE);
                crash_scanned = true;
            }
            if (live) crash_scanned = false;
            int cmd = command.exchange(0);
            if (cmd) ++s.commands;
            if (cmd == 2) {
                if (own_alive) {
                    stop_owned();
                    trace("VERT05 peer stop accepted pid=%lu source=child", child_pid);
                } else
                    trace("VERT05 peer stop refused source=%s", name(s.source));
            }
            if (cmd == 3) {
                budget.manual();
                s.failed = false;
                s.reason[0] = 0;
            }
            if ((cmd == 1 || cmd == 4) && !s.restarting) {
                if (cmd == 4) {
                    budget.manual();
                    s.failed = false;
                }
                const char* refusal = nullptr;
                if (!main || !kja::header(*main) || !side || side->magic != kja_handoff::magic ||
                    side->version != kja_handoff::version || side->size != sizeof(*side))
                    refusal = "incompatible";
                else if (live || ext.alive || ext.unknown || own_alive)
                    refusal = "peer-alive";
                else if (!cfg.autorestart)
                    refusal = "disabled";
                else if (!absolute(paths.exe) || !exists(paths.exe) || !exists(paths.cwd) ||
                         !exists(paths.base + L"\\base\\jagamex86_64.dll") ||
                         !exists(paths.home + L"\\base\\kja_binds.cfg") || !exists(paths.home + L"\\base\\kja.cfg") ||
                         paths.pidfile.empty())
                    refusal = "not-deployed";
                else if (!budget.take(now, cfg))
                    refusal = "crash-loop";
                if (!refusal) {
                    // Final single-peer check immediately before evidence preservation/spawn.
                    auto guard = pidfile_process(paths);
                    kja_ja_block latest{};
                    if (fresh(latest) || guard.alive || guard.unknown) refusal = "peer-alive";
                    for (const wchar_t* n :
                         {L"qconsole.log", L"qconsole.log.prev", L"qconsole.log.prev2", L"openjk_sp.cfg"})
                        if (!refusal && !preserve(paths.home + L"\\base\\" + n)) refusal = "backup-failed";
                    if (!refusal && !preserve(paths.pidfile)) refusal = "backup-failed";
                }
                if (!refusal) {
                    HANDLE old = child.exchange(nullptr);
                    if (old) CloseHandle(old);
                    const auto module_status = module_status_file(paths);
                    auto args = arguments(paths, last_map, module_status);
                    STARTUPINFOW si{};
                    si.cb = sizeof(si);
                    si.dwFlags = STARTF_USESHOWWINDOW;
                    si.wShowWindow = SW_HIDE;
                    PROCESS_INFORMATION pi{};
                    child_qpc_floor = kja::now();
                    if (!ensure_job())
                        refusal = "job-failed";
                    else if (!CreateProcessW(paths.exe.c_str(), args.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED,
                                             nullptr, paths.cwd.c_str(), &si, &pi))
                        refusal = "spawn-failed";
                    else if (!AssignProcessToJobObject(job, pi.hProcess)) {
                        // Never run an untracked child: stop the suspended process we just created.
                        TerminateProcess(pi.hProcess, 0x56523035);
                        CloseHandle(pi.hThread);
                        CloseHandle(pi.hProcess);
                        refusal = "job-failed";
                    } else {
                        ResumeThread(pi.hThread);
                        child.store(pi.hProcess);
                        CloseHandle(pi.hThread);
                        child_pid = pi.dwProcessId;
                        FILETIME a{}, b{}, c{}, d{};
                        GetProcessTimes(pi.hProcess, &a, &b, &c, &d);
                        child_birth = ft(a);
                        FILE* f = _wfopen(paths.pidfile.c_str(), L"wb");
                        bool wrote = false;
                        if (f) {
                            wrote = fprintf(f, "%lu\n", child_pid) > 0;
                            if (fclose(f)) wrote = false;
                        }
                        if (!wrote) {
                            stop_owned();
                            refusal = "pid-write-failed";
                        } else {
                            s.restarting = true;
                            s.failed = false;
                            s.attempts = budget.attempts;
                            started = now;
                            s.reason[0] = 0;
                            trace("VERT05 peer restart attempt=%u/%u pid=%lu", budget.attempts, cfg.restart_max,
                                  child_pid);
                            if (!paths.modules_ini.empty())
                                trace("MODRT01 peer restart module cvars ini=%ls status=%ls", paths.modules_ini.c_str(),
                                      module_status.empty() ? L"none" : module_status.c_str());
                        }
                    }
                }
                if (refusal) {
                    s.failed = true;
                    strcpy_s(s.reason, refusal);
                    trace("VERT05 peer restart refused reason=%s", refusal);
                }
            }
            if (s.restarting) {
                if (live && own_alive && j.qpc >= child_qpc_floor) {
                    s.restarting = false;
                    s.ready_ms = now - started;
                    ++s.generation;
                    s.failed = false;
                    trace("VERT05 peer worker-ready pid=%lu ms=%llu", child_pid, s.ready_ms);
                } else if (now - started >= cfg.ready_ms || (!own_alive && now - started > 100)) {
                    s.restarting = false;
                    s.failed = true;
                    strcpy_s(s.reason, now - started >= cfg.ready_ms ? "timeout" : "exit");
                    stop_owned();
                }
            }
            // Never terminate a PID-file peer, including a hung one.
            if (own_alive && !s.restarting && cfg.hang_kill_ms && dead_since && now - dead_since >= cfg.hang_kill_ms)
                stop_owned();
            publish(s);
            Sleep(50);
        }
        exit_owned();
    }
};
}
