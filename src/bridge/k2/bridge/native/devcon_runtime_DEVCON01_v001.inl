// DEVCON01 bridge-owned console; all state/commands/draws execute at the existing KjaFrame safe point.
#include <functional>
#include <memory>
#include <regex>
#include <sstream>
#include <locale>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")
namespace {
namespace bugreport50 {
void close_panel();
bool message(UINT, WPARAM, LPARAM);
bool command(const std::string&);
void tick();
bool active();
void draw(float, float);
void draw_button(float, float);
}
#include "devcon_pins_DEVCON01_v001.h"
#include "devcon_native_DEVCON01_v001.inl"
#include "devcon_native_DEVCON01_v002.inl"
namespace featui01 {
inline bool active();
inline void close(const char*);
inline bool message(UINT, WPARAM, LPARAM);
}
struct DevconConfig {
    bool enabled = true, native_redraw = true, pause = false;
    UINT key = VK_F6, scan = 0x40;
    int font = 18;
};
DevconConfig devcon_cfg;
volatile LONG devcon_open = 0, devcon_quarantine = 0;
ULONGLONG devcon_quarantine_since = 0; // When the console closed
kja_devcon::Editor devcon_editor;
bool devcon_configured = false, devcon_pause_owned = false, devcon_pause_pending = false, devcon_pause_hint03 = false;
uint32_t devcon_pause_actor = 0x7f000000u;
char devcon_pause_module[17]{};
bool devcon_k2_held[256]{};
bool devcon_open_previous = false;
// Retain submission origin through the existing modal/scope queue.
struct DevconQueuedLine {
    std::string text;
    bool typed = false;
    DevconQueuedLine(const std::string& s, bool t = false) : text(s), typed(t) {}
};
std::deque<DevconQueuedLine> devcon_queue;
bool consolefix4_native_alias = true, consolefix4_key_held = false, consolefix4_panel_reported = false,
     consolefix4_input_reported = false;
unsigned consolefix4_blocked = 0;
LONG consolefix4_open_serial = 0;
void gridleak_request(bool, LONG);
bool gridleak_pending(bool);
std::vector<std::string> devcon_modules, devcon_resources;
devcon_native::Position devcon_back;
std::wstring devcon_game, devcon_history;
// CONSOLE02 declarations: implementation stays at the existing safe-point include.
void console03_configure();
void console03_tick();
bool console03_execute(const std::string&);
void console04_configure();
void console04_tick();
bool console04_execute(const std::string&);
void console04_ui_click(int, int);
bool console04_message(UINT, WPARAM, LPARAM);
// CONSOLE05 declarations: K2 native console commands (console05_runtime_CONSOLE05_v001.inl, included after CONSOLE04).
void console05_tick();
bool console05_execute(const std::string&);
bool console05_warp_allowed();
std::string console05_refusal(const std::string&);
std::vector<std::string> console05_complete(const std::string&, size_t);
bool console02_active();
bool console02_owns_files();
bool console02_browser_open();
void console02_configure();
void console02_tick();
bool console02_complete();
bool console02_execute(const std::string&);
bool console02_message(UINT, WPARAM, LPARAM);
void console02_shutdown();
bool console02_save_history();
void console02_track_spawn(uint32_t, uint32_t, uintptr_t);
void console02_draw(float, float);
void console02_changed_tab(int);
bool mdcomp13s1_execute(const std::string&);
void mdcomp13s1_tick();
void mdcomp13s1_choose(int);
bool mdcomp13s1_message(UINT, WPARAM, LPARAM);
void devcon_execute(const std::string&);
bool console02_binding_message(UINT, WPARAM, LPARAM);
bool console02_binding_scan(unsigned);
bool spawnpick_scan(unsigned);
extern bool spawnui02, spawnui02_hotkey;
extern unsigned spawnui02_key;
bool console02_binding_free(unsigned, std::string&);
bool spawnui02_key_free();

std::string devcon_pending_waypoint, devcon_destination, devcon_shot_note;
uint64_t devcon_warp_until = 0;
bool devcon_shot = false;
uint64_t devcon_log_bytes = 0;
bool devcon_capture() {
    return InterlockedCompareExchange(&devcon_open, 0, 0) || InterlockedCompareExchange(&devcon_quarantine, 0, 0);
}
extern std::string console02_notice;
std::string console363_toast;
uint64_t console363_toast_until = 0;
void devcon_print(const std::string& s) {
    if (s.rfind("CONSOLE01 ", 0) == 0 || s.rfind("CONSOLE02 ", 0) == 0 || s.rfind("CONSOLEFIX2 queue", 0) == 0 ||
        s.rfind("FEATUI01 refused", 0) == 0) {
        const auto pos = s.find(' ');
        console02_notice = s.substr(pos + 1);
        if (!InterlockedCompareExchange(&devcon_open, 0, 0)) {
            console363_toast = console02_notice;
            console363_toast_until = GetTickCount64() + 6000;
        }
    }
    if (s.compare(0, 10, "CONSOLE01 ") == 0 || s.compare(0, 10, "CONSOLE02 ") == 0 ||
        s.compare(0, 10, "CONSOLE03 ") == 0 || s.compare(0, 10, "CONSOLE04 ") == 0)
        devcon_editor.print(s); // One scrollback record, even for a counted result
    else {
        size_t start = 0;
        do {
            const auto end = s.find('\n', start);
            const auto row = s.substr(start, end - start);
            if (row.empty())
                devcon_editor.print("");
            else
                for (size_t i = 0; i < row.size(); i += 110) devcon_editor.print(row.substr(i, 110));
            if (end == s.npos) break;
            start = end + 1;
        } while (start < s.size());
    }
    log("DEVCON01 %s", s.c_str());
    if (console02_owns_files()) return; // bridge log remains; CONSOLE02 writes no separate console log
    wchar_t file[MAX_PATH];
    path(file, L"kja_devcon.log");
    HANDLE h = CreateFileW(file, FILE_APPEND_DATA | GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER n{};
    if (GetFileSizeEx(h, &n) && n.QuadPart < 8 * 1024 * 1024) {
        SYSTEMTIME t{};
        GetLocalTime(&t);
        char ts[64];
        snprintf(ts, sizeof(ts), "%04u-%02u-%02uT%02u:%02u:%02u.%03u ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                 t.wSecond, t.wMilliseconds);
        std::string clean = s;
        for (char& c : clean)
            if ((unsigned char)c < 32 && c != '\n') c = ' ';
        std::string out = std::string(ts) + clean + "\r\n";
        DWORD wrote = 0;
        WriteFile(h, out.data(), DWORD(out.size()), &wrote, nullptr);
    }
    CloseHandle(h);
}
std::string devcon_tail(const std::wstring& file, unsigned lines = 20, DWORD cap = 65536) {
    HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "log unavailable";
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(h, &size)) {
        CloseHandle(h);
        return "log size unavailable";
    }
    const DWORD len = DWORD(std::min<LONGLONG>(size.QuadPart, std::min<DWORD>(cap, 1024 * 1024)));
    LARGE_INTEGER off{};
    off.QuadPart = size.QuadPart - len;
    SetFilePointerEx(h, off, nullptr, FILE_BEGIN);
    std::string data(len, '\0');
    DWORD got = 0;
    if (!ReadFile(h, data.data(), len, &got, nullptr)) got = 0;
    CloseHandle(h);
    data.resize(got);
    size_t start = data.size();
    if (start && data[start - 1] == '\n') --start;
    for (unsigned n = 0; n < lines && start; ++n) {
        auto p = data.rfind('\n', start - 1);
        if (p == data.npos) {
            start = 0;
            break;
        }
        start = p;
    }
    if (start && data[start] == '\n') ++start;
    return data.substr(start);
}
std::wstring devcon_newest(const std::wstring& folder, const wchar_t* pattern) {
    WIN32_FIND_DATAW f{};
    HANDLE h = FindFirstFileW((folder + L"\\" + pattern).c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return {};
    FILETIME newest{};
    std::wstring result;
    do {
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && CompareFileTime(&f.ftLastWriteTime, &newest) >= 0) {
            newest = f.ftLastWriteTime;
            result = folder + L"\\" + f.cFileName;
        }
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return result;
}
std::wstring devcon_renderer_log() {
    return devcon_newest(directory, L"renderer-diligent-k2-*.log");
}
void devcon_names(const std::wstring& folder, const wchar_t* wildcard, std::vector<std::string>& out) {
    WIN32_FIND_DATAW f{};
    HANDLE h = FindFirstFileW((folder + L"\\" + wildcard).c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::string s;
        for (const wchar_t* p = f.cFileName; *p && *p != '.'; ++p) {
            if (*p > 127) {
                s.clear();
                break;
            }
            s += char(*p);
        }
        if (kja_devcon::resref(s)) out.push_back(kja_devcon::lower(s));
    } while (out.size() < 65536 && FindNextFileW(h, &f));
    FindClose(h);
}
#include "devcon_adapters_DEVCON01_v002.inl"
void devcon_catalog() {
    devcon_modules.clear();
    devcon_resources.clear();
    devcon_names(devcon_game + L"\\Modules", L"*.mod", devcon_modules);
    devcon_names(devcon_game + L"\\Modules", L"*.rim", devcon_modules);
    // Resource names only: native resource manager remains authoritative at command execution.
    for (const wchar_t* ext : {L"*.uti", L"*.utc", L"*.ncs", L"*.utw"})
        devcon_names(devcon_game + L"\\Override", ext, devcon_resources);
    kja_devcon_v2::clean(devcon_modules);
    kja_devcon_v2::clean(devcon_resources);
    devcon_add_archive(devcon_game + L"\\chitin.key", devcon_resources);
    kja_devcon_v2::clean(devcon_resources);
    devcon_base_resources = devcon_resources;
    devcon_catalog_started = true;
    devcon_current_catalog(true);
}
void devcon_save_history() {
    if (console02_save_history()) return;
    std::wstring tmp = devcon_history + L".tmp-" + std::to_wstring(GetCurrentProcessId());
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        devcon_print("history save refused: staging file already exists or is inaccessible");
        return;
    }
    bool ok = true;
    for (const auto& s : devcon_editor.history) {
        std::string l = s + "\n";
        DWORD n = 0;
        if (!WriteFile(h, l.data(), DWORD(l.size()), &n, nullptr) || n != l.size()) {
            ok = false;
            break;
        }
    }
    if (ok) ok = FlushFileBuffers(h) != FALSE;
    CloseHandle(h);
    if (!ok || !MoveFileExW(tmp.c_str(), devcon_history.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        devcon_print("history save failed; retained staging file");
}
void devcon_configure() {
    devcon_configured = true;
    wchar_t ini[MAX_PATH];
    path(ini, L"kja_bridge.ini");
    log("GRIDOFF01 guard=owned_console_only enabled=1 native_redraw=blocked idle_closed_gl_calls=0 diagnostic=GRIDLEAK_after_close_once scope=new_load_module_console");
    log("GRIDLEAK config source_v001 snapshots=first_open_before_after,one_after_close texture_names=512 idle_closed_gl=0 native_toggle_alias=preserved");
    if (!devcon_code_qualified()) {
        devcon_cfg.enabled = false;
        devcon_cfg.native_redraw = false;
        devcon_print("disabled: exact native function preimage mismatch; no DEVCON input or command admitted");
        return;
    }
    log("DEVCON213 native RunScript qualified owner=%s", sblive02::ownsVmEntry ? "SBLIVE02" : "stock");
    kja_heat_native::devcon_input_blocked = &devcon_capture;
    devcon_cfg.enabled = GetPrivateProfileIntW(L"devcon", L"enabled", 1, ini) != 0; // Built-in default ON (was 0)
    log("DEVCON55 console enabled=%d developer=%d (built-in 1/1; kja_bridge.ini lines win)", int(devcon_cfg.enabled),
        int(GetPrivateProfileIntW(L"devcon", L"developer", 1, ini) == 1));
    devcon_cfg.native_redraw = GetPrivateProfileIntW(L"devcon", L"native_redraw", 1, ini) != 0;
    devcon_cfg.pause = GetPrivateProfileIntW(L"devcon", L"pause", 0, ini) != 0;
    devcon_cfg.font = std::clamp(GetPrivateProfileIntW(L"devcon", L"font_scale", 100, ini), 75u, 200u) * 18 / 100;
    devcon_editor.history_limit = std::clamp(GetPrivateProfileIntW(L"devcon", L"history_size", 128, ini), 16u, 1024u);
    wchar_t key[32]{};
    GetPrivateProfileStringW(L"devcon", L"key", L"F6", key, 32, ini);
    int number = 0;
    if (swscanf_s(key, L"F%d", &number) != 1 || number < 1 || number > 12) {
        devcon_cfg.enabled = false;
        devcon_print("disabled: key must be F1..F12");
    } else {
        devcon_cfg.key = VK_F1 + number - 1;
        devcon_cfg.scan = MapVirtualKeyW(devcon_cfg.key, MAPVK_VK_TO_VSC);
    }
    // Audit every resolved context plus bridge-only debug keys. Native keymap table is never rewritten.
    bool conflict = devcon_cfg.key == toggle_vk || devcon_cfg.key == pause_vk || devcon_cfg.key == VK_F9 ||
                    devcon_cfg.key == VK_F12 || devcon_cfg.key == testkit_vk;
    for (int ctx = 0; ctx < 3; ++ctx)
        if (!input01.action[ctx][devcon_cfg.scan].empty()) conflict = true;
    for (const wchar_t* k : {L"debug_form_vk", L"debug_script_vk", L"debug_script2_vk", L"heat01_vent_vk"})
        if (GetPrivateProfileIntW(L"kja", k, 0, ini) == devcon_cfg.key) conflict = true;
    if (conflict) {
        devcon_cfg.enabled = false;
        devcon_print("disabled: toggle conflicts with a resolved K2/KJA/bridge binding");
    }
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    auto slash = wcsrchr(exe, L'\\');
    if (slash) *slash = 0;
    devcon_game = exe;
    consolefix4_native_alias = GetPrivateProfileIntW(L"devcon", L"native_toggle_alias", 1, ini) != 0;
    log("CONSOLEFIX4 config source_v001 native_toggle_alias=%d key=F%u fallback=foreground_poll guard=GRIDOFF01 native_flag_draw=0",
        int(consolefix4_native_alias), devcon_cfg.key - VK_F1 + 1);
    console02_configure();
    console03_configure();
    console04_configure();
    if (!console02_active()) {
        devcon_history = std::wstring(directory) + L"\\kja_devcon_history.txt";
        std::string old = devcon_tail(devcon_history, unsigned(devcon_editor.history_limit),
                                      DWORD(devcon_editor.history_limit * 500 + 1));
        if (old != "log unavailable") {
            size_t a = 0;
            while (a < old.size()) {
                auto b = old.find('\n', a);
                std::string s = old.substr(a, b - a);
                if (!s.empty() && s.back() == '\r') s.pop_back();
                if (kja_devcon::parse(s).error.empty()) devcon_editor.remember(s);
                if (b == old.npos) break;
                a = b + 1;
            }
        }
    }
    devcon_catalog();
    devcon_print(std::string("DEVCON01 configured enabled=") + std::to_string(devcon_cfg.enabled) + " key=F" +
                 std::to_string(devcon_cfg.key - VK_F1 + 1) +
                 "; help for commands. Native cheats retain EnableCheats and save-taint behavior.");
}
void devcon_toggle(bool open) {
    if (open && !devcon_cfg.enabled) return;
    if (!open) bugreport50::close_panel();
    featui01::close(open ? "console_open" : "console_closed");
    const bool was = InterlockedExchange(&devcon_open, open ? 1 : 0) != 0;
    if (!open && was) {
        InterlockedExchange(&devcon_quarantine, 1);
        devcon_quarantine_since = GetTickCount64();
    } // Quarantine only after a real close
    if (open && !was) {
        ++consolefix4_open_serial;
        consolefix4_panel_reported = false;
        consolefix4_input_reported = false;
        consolefix4_blocked = 0;
    }
    if (console02_active()) console02_changed_tab(0); // every explicit open starts at the command line
    if (was != open) {
        gridleak_request(open, consolefix4_open_serial);
        log("CONSOLEFIX4 open=%d serial=%ld native=%d page=0", int(open), consolefix4_open_serial,
            int(kja_qs01_native::console_open()));
    }
    clear_input();
    AcquireSRWLockExclusive(&input_lock);
    dx = dy = wheel = 0;
    ReleaseSRWLockExclusive(&input_lock);
    InterlockedExchange(&toggle_pending, 0);
    InterlockedExchange(&pause_pending, 0);
}
// One physical latch shared by window messages and the foreground-only fallback. The DirectInput after-filter already
// strips F6; it cannot be the only delivery route.
void consolefix4_toggle_key(bool down, const char* source) {
    const bool rising = down && !consolefix4_key_held;
    consolefix4_key_held = down;
    if (rising) {
        log("CONSOLEFIX4 toggle source=%s", source);
        devcon_toggle(!InterlockedCompareExchange(&devcon_open, 0, 0));
    }
}
bool devcon_window_message(UINT m, WPARAM wp, LPARAM lp) {
    if (!devcon_configured || !devcon_cfg.enabled) return false;
    const bool down = m == WM_KEYDOWN || m == WM_SYSKEYDOWN, up = m == WM_KEYUP || m == WM_SYSKEYUP;
    if ((down || up) && wp == devcon_cfg.key) {
        if (up || !(lp & (1L << 30))) consolefix4_toggle_key(down, "window");
        return true;
    }
    if (m == WM_KILLFOCUS || (m == WM_ACTIVATEAPP && !wp)) {
        consolefix4_key_held = false;
        if (devcon_capture()) devcon_toggle(false);
        return false;
    }
    if (bugreport50::message(m, wp, lp)) return true;
    // Explicit English native toggle character (HandleCharMessage 0040A460: 0x60). Never adopt a native flag or
    // write/close K2's console. An already-open stock console keeps its own toggle while the bridge is closed, so it
    // can be closed normally.
    if (consolefix4_native_alias && m == WM_CHAR && wp == 0x60 && !(GetKeyState(VK_MENU) & 0x8000) &&
        !(GetKeyState(VK_CONTROL) & 0x8000) &&
        (InterlockedCompareExchange(&devcon_open, 0, 0) || !kja_qs01_native::console_open())) {
        if (!(lp & (1L << 30))) {
            log("CONSOLEFIX4 toggle source=native_char");
            devcon_toggle(!InterlockedCompareExchange(&devcon_open, 0, 0));
        }
        return true;
    }
    if (m == WM_DESTROY) {
        bugreport50::close_panel();
        featui01::close("window_destroyed");
        if (console02_owns_files()) console02_shutdown();
        return false;
    }
    if (InterlockedCompareExchange(&devcon_open, 0, 0) && featui01::message(m, wp, lp)) return true;
    if (console02_binding_message(m, wp, lp)) return true;
    if (!devcon_capture()) return false;
    if (!InterlockedCompareExchange(&devcon_open, 0, 0))
        return (m >= WM_KEYFIRST && m <= WM_KEYLAST) || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST);
    if ((m == WM_CHAR || m == WM_SYSCHAR) && wp >= 32 && wp < 127 && !consolefix4_input_reported) {
        consolefix4_input_reported = true;
        log("CONSOLEFIX4 input char serial=%ld target=%s", consolefix4_open_serial,
            console02_browser_open() ? "browser_filter" : "command_line");
    }
    if (console02_message(m, wp, lp)) return true;
    if (m == WM_CHAR || m == WM_SYSCHAR) {
        if (wp >= 32 && wp < 127) devcon_editor.insert(char(wp));
        return true;
    }
    if (down) {
        auto& e = devcon_editor;
        switch (wp) {
            case VK_ESCAPE: devcon_toggle(false); break;
            case VK_LEFT:
                if (e.cursor) --e.cursor;
                break;
            case VK_RIGHT:
                if (e.cursor < e.line.size()) ++e.cursor;
                break;
            case VK_HOME: e.cursor = 0; break;
            case VK_END: e.cursor = e.line.size(); break;
            case VK_BACK: e.backspace(); break;
            case VK_DELETE: e.erase(); break;
            case VK_UP: e.older(); break;
            case VK_DOWN: e.newer(); break;
            case VK_PRIOR: e.scroll = std::min(e.output.size(), e.scroll + 10); break;
            case VK_NEXT: e.scroll = e.scroll > 10 ? e.scroll - 10 : 0; break;
            case VK_TAB: {
                if (console02_complete()) break;
                auto matches = kja_devcon::candidates(e.line, e.cursor, devcon_modules, devcon_resources);
                e.complete(matches);
                if (matches.size() > 1) {
                    std::string s;
                    for (size_t i = 0; i < std::min<size_t>(matches.size(), 40); ++i) s += matches[i] + "  ";
                    devcon_print(s);
                }
                break;
            }
            case VK_RETURN:
                if (devcon_queue.size() < 8 && !e.line.empty()) {
                    auto s = e.submit();
                    devcon_queue.emplace_back(s, true);
                    devcon_save_history();
                    log("CONSOLEFIX4 typed queued serial=%ld bytes=%u", consolefix4_open_serial, unsigned(s.size()));
                }
                break;
        }
        return true;
    }
    if (m == WM_MOUSEWHEEL) {
        auto d = GET_WHEEL_DELTA_WPARAM(wp);
        auto& e = devcon_editor;
        if (d > 0)
            e.scroll = std::min(e.output.size(), e.scroll + 3);
        else
            e.scroll = e.scroll > 3 ? e.scroll - 3 : 0;
        return true;
    }
    return up || (m >= WM_KEYFIRST && m <= WM_KEYLAST) || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || m == WM_INPUT;
}
bool devcon_keyboard_before(kja::KeyEvent** pack, uint32_t* count) {
    if (!devcon_capture()) return false;
    if (!pack || !*pack || !count || *count > 256) return true;
    auto ev = *pack;
    unsigned n = 0;
    for (unsigned k = 1; k < 256; ++k)
        if (devcon_k2_held[k]) {
            ev[n++] = {k, 0, GetTickCount(), n, 0};
            devcon_k2_held[k] = false;
        }
    *count = n;
    return true;
}
void devcon_keyboard_after(kja::KeyEvent** pack, uint32_t* count) {
    if (!pack || !*pack || !count || *count > 256) return;
    unsigned n = 0;
    for (unsigned i = 0; i < *count; ++i) {
        auto e = (*pack)[i];
        if (e.offset == devcon_cfg.scan && devcon_cfg.enabled || console02_binding_scan(e.offset) ||
            spawnpick_scan(e.offset) ||
            (MapVirtualKeyW(spawnui02_key, MAPVK_VK_TO_VSC) == e.offset && spawnui02_key_free()))
            continue;
        if (e.offset < 256) devcon_k2_held[e.offset] = (e.data & 0x80) != 0;
        (*pack)[n++] = e;
    }
    *count = n;
}
std::string devcon_state_json(const devcon_native::Position& p) {
    char b[1600];
    devcon_native::Face f{};
    devcon_native::current_face(p, f);
    snprintf(
        b, sizeof(b),
        "\"module\":%s,\"area\":%u,\"actor\":%u,\"position\":[%.8g,%.8g,%.8g],\"facing\":[%.8g,%.8g,%.8g],\"room_index\":%d,\"walkmesh_face\":%d,\"camera\":[%s,%s,%s],\"camera_quaternion\":[%s,%s,%s,%s],\"camera_fov\":%s,\"jka_requested\":%s,\"jka_active\":%s,\"modrt_module\":%s,\"scripted_reason\":%u,\"exe_sha256\":%s",
        kja_devcon::json_string(p.module).c_str(), p.area, p.actor, p.point.x, p.point.y, p.point.z, p.facing.x,
        p.facing.y, p.facing.z, f.room, f.face, kja_devcon::json_number(camera_observed.x).c_str(),
        kja_devcon::json_number(camera_observed.y).c_str(), kja_devcon::json_number(camera_observed.z).c_str(),
        kja_devcon::json_number(camera_q[0]).c_str(), kja_devcon::json_number(camera_q[1]).c_str(),
        kja_devcon::json_number(camera_q[2]).c_str(), kja_devcon::json_number(camera_q[3]).c_str(),
        kja_devcon::json_number(camera_fov).c_str(), control.requested ? "true" : "false",
        control.active ? "true" : "false", kja_devcon::json_string(module_rt.module).c_str(), host.scripted_reason,
        kja_devcon::json_string(measured_exe_sha).c_str());
    return b;
}
void devcon_native_command(const std::string& text) {
    devcon_native::ScreenLine before[64]{}, after[64]{};
    unsigned nb = devcon_native::screen_lines(before, 64);
    char reply[1280]{};
    if (!devcon_native::native_line(text.c_str(), reply)) {
        devcon_print("native executor refused or faulted");
        return;
    }
    if (reply[0])
        devcon_print(std::string("native: ") + reply);
    else
        devcon_print("native executor returned; stock handlers usually provide no textual reply");
    unsigned na = devcon_native::screen_lines(after, 64);
    for (unsigned i = 0; i < na; ++i) {
        bool seen = false;
        for (unsigned j = 0; j < nb; ++j)
            if (after[i].row == before[j].row && !strcmp(after[i].text, before[j].text)) seen = true;
        if (!seen && after[i].text[0]) devcon_print(std::string("native: ") + after[i].text);
    }
}
void devcon_where() {
    devcon_native::Position p;
    if (!devcon_native::position(p)) {
        devcon_print("where: no stable player/module");
        return;
    }
    devcon_print("where {" + devcon_state_json(p) + "}");
    for (int i = 0; i < 3; ++i) {
        devcon_native::Face f{};
        bool ok = i == 0 ? devcon_native::current_face(p, f) : devcon_native::face(p, i == 2, f);
        char b[256];
        snprintf(b, sizeof(b),
                 "%s valid=%d LYT_room=%s index=%d face=%d z=%.6f surface_material=%d bit=0x%08x range=3m",
                 i == 0   ? "current"
                 : i == 1 ? "below"
                          : "above",
                 int(ok), f.name, f.room, f.face, f.z, f.material, f.material_bit);
        devcon_print(b);
    }
}
#include "consolefix2_native_v001.inl"
#include "consolefix2_search_v001.h"
#include "spawnpick_hooks_SPAWNPICK01_v001.inl"
bool spawnfix140_action_requested();
bool spawnfix140_live_owner();
const char* spawnfix140_admission(const devcon_native::Position&, bool classic, bool test_route);
bool spawnfix140_defer(const devcon_native::Position&, std::function<void()>);
#include "console01_runtime_CONSOLE01_v001.inl"
#include "console02_runtime_CONSOLE02_v001.inl"
#include "console03_runtime_CONSOLE03_v001.inl"
#include "console04_runtime_CONSOLE04_v001.inl"
#include "featui_runtime_FEATUI01_v001.inl"
#include "console05_runtime_CONSOLE05_v001.inl"
#include "saberforms_runtime_SABERFORMS01_v001.inl"
#include "consolefix2_qol_v001.inl"
#include "consolefix3_runtime_v001.inl"
#include "spawnpick_runtime_SPAWNPICK01_v001.inl"
#include "spawnui_runtime_SPAWNUI01_v003.inl"
#include "spawnui02_runtime_v005.inl"
#include "spawnui02_native_v004.inl"
#include "nativecombat140_spawn_v001.inl"
#include "console363_items.inl"
#include "mdcomp13s1_runtime_v003.inl"
bool console363_attack(const kja_testkit_native::Vm& vm, uint32_t self, uint32_t target) {
    namespace m = mdcomp13s1_native;
    const m::Arg args[] = {m::o(target), m::i(0)};
    uint32_t ignored = 0;
    return m::call(vm, self, 37, args, 2, m::Ret::None, ignored);
}
#include "testmap01_gear_v001.inl"
bool console363_mark_ready(const kja_testkit_native::Vm& vm, std::string& why) {
    namespace resources = spawn_campaign_native;
    if (!console04_active()) {
        why = "Enable the qualified Console04 bridge for ownership marking.";
        return false;
    }
    for (int slot : {31, 29, 168})
        if (!console04_native::handler(vm, slot)) {
            why = console04_native::failure;
            return false;
        }
    if (!devcon_native::resource("k363_spawnmark", 2025)) {
        why = "The console ownership marker is missing from Override.";
        return false;
    }
    for (const auto& pin : kja_sbr2_resources::pins)
        if (memcmp(reinterpret_cast<const void*>(pin.address), pin.bytes, pin.size)) {
            why = "The game's resource reader has changed.";
            return false;
        }
    unsigned char bytes[801]{};
    resources::Lease lease;
    const bool read = !resources::faulted &&
                      resources::acquire(lease, resources::Resource{"k363_spawnmark", 2025, sizeof(bytes)}) &&
                      resources::read(lease, bytes, sizeof(bytes));
    const bool closed = resources::close(lease);
    if (!read || !closed ||
        kja_sbr2_resources::sha256_hex(bytes, sizeof(bytes)) !=
            "fc0755c0109f5821fad3ba2ebf03bd57c8fdffbf8c0f30132f3832dd1d211552") {
        why = "The installed ownership marker differs from the candidate data.";
        return false;
    }
    return true;
}
bool console363_mark(const kja_testkit_native::Vm& vm, const devcon_native::Position& p, uint32_t actor,
                     uintptr_t identity, std::string& why) {
    using namespace console04_native;
    Console04Context c{};
    c.vm = vm;
    c.p = p;
    c.target = p.actor;
    c.identity = console01_native::identity(p.actor);
    if (!identity || console01_native::identity(actor) != identity || actor == p.actor ||
        kja_companion_native::member(actor)) {
        why = "Creature identity changed.";
        return false;
    }
    uint32_t item = 0, owner = 0;
    std::string tag;
    if (!c.object(31, {s("k363_spawnmark"), o(actor), i(1), i(1)}, item) || !item ||
        item == kja_testkit_native::invalid_object || !c.object(29, {o(item)}, owner) || owner != actor ||
        !c.text(168, {o(item)}, tag) || _stricmp(tag.c_str(), "KJA363_SPAWN_MARK") ||
        console01_native::identity(actor) != identity) {
        why = "Native marker creation, possession or tag readback failed.";
        return false;
    }
    log("CONSOLE363 spawn_marker creature=%08x item=%08x tag=%s owner=%08x", actor, item, tag.c_str(), owner);
    return true;
}
void devcon_execute(const std::string& text) {
    if (bugreport50::command(text)) return;
    { // The usual name for exec
        const auto first = text.find_first_not_of(' ');
        const auto gap = first == std::string::npos ? std::string::npos : text.find(' ', first);
        if (gap != std::string::npos && kja_devcon::lower(text.substr(first, gap - first)) == "runscript") {
            devcon_execute("exec" + text.substr(gap));
            return;
        }
    }
    if (text.rfind("su02spawn ", 0) == 0)
        log("CONSOLE363 panel dispatch serial=%ld line=%s", consolefix4_open_serial, text.c_str());
    if (item363::command(text)) return;
    if (testmap01_gear::execute(text)) return;
    if (mdcam13s1_console(text)) {
        devcon_print(
            "MDCAM13S1 camera request processed; close F6/Options to enter photo mode. Esc exits photo; status is in bridge log.");
        return;
    }
    if (mdcomp13s1_execute(text)) return;
    if (mdjet13s1::command(text)) return; // mdjet burst/status; no new key
    if (spawnui02_execute(text)) return;
    if (spawnpick_execute(text)) return;
    if (consolefix3_execute(text)) return;
    if (consolefix2_execute(text)) return;
    if (sf01_execute(text)) return; // SABERFORMS01 typed practice and native form selection
    if (console05_editor_execute(text))
        return; // Economy set credits / undo economy (native Give/TakeGold), before the CONSOLE04 NOT DONE refusal
    if (featui01::begin(text)) return;
    if (console04_execute(text)) return; // CONSOLE04 owns typed editor paths, including refusals
    if (console03_execute(text)) return; // CONSOLE03 typed native handlers precede NOT DONE and legacy dispatch
    if (console02_execute(text)) return;
    if (mdmove13s1_bridge::command(text)) return;
    if (console01_execute(text)) return; // Before echo/native fallback, so exactly one result
    if (console05_execute(text))
        return; // K2's own 35 console commands (bare name when no custom command owns it, or k2 <command>)
    if (!console01_legacy_allowed(text)) return; // No alternate save/module/script route through legacy fallback
    using namespace kja_devcon;
    devcon_print("> " + text);
    const auto* c = identify(text);
    // Native grammar (including bracket substitution/name=value/leading quote) is preserved byte for byte.
    if (!c) {
        if (devcon_native::idle())
            devcon_native_command(text);
        else
            devcon_print("native command refused during loading/menu/scripted scene");
        return;
    }
    const auto p = parse(text);
    const auto error = validate(p);
    if (!error.empty()) {
        devcon_print(error);
        return;
    }
    if (p.words.empty()) return;
    const auto& a = p.words;
    const auto n = a.size() - 1;
    bool mutates = c->mutates;
    if (c->id == Id::renderer || (c->id == Id::jka && (!n || lower(a[1]) == "status")))
        mutates = false; // renderer modes provide physical-key guidance only
    if (c->id == Id::global && lower(a[1]) == "get") mutates = false;
    if (mutates && !devcon_native::idle()) {
        devcon_print("refused: loading/menu/scripted scene or unknown state");
        return;
    }
    devcon_native::Position pos{};
    devcon_native::position(pos);
    switch (c->id) {
        case Id::help:
            for (const auto& row : commands)
                if (!n || lower(a[1]) == row.name) devcon_print(row.usage);
            if (!n || lower(a[1]) == "bugreport") devcon_print("bugreport - Open the player bug report panel");
            devcon_print("Unknown commands use K2's executor unchanged; PgUp/PgDn scroll; arrows edit/history.");
            break;
        case Id::where: devcon_where(); break;
        case Id::modules:
            devcon_catalog();
            for (const auto& s : devcon_modules)
                if (!n || s.find(lower(a[1])) != s.npos) devcon_print(s);
            break;
        case Id::jka:
            if (n && lower(a[1]) != "status") gui03_set(lower(a[1]) == "on", "DEVCON01");
            {
                char b[1024];
                snprintf(
                    b, sizeof(b),
                    "JKA requested=%d active=%d VERT05=%u MODRT01 module=%s kind=%s phase=%s hold=%s detail=%s scripted=%u",
                    int(control.requested), int(control.active), unsigned(peer05_state), module_rt.module,
                    kja_modrt::name(module_rt.kind), kja_modrt::name(module_rt.phase),
                    kja_modrt::name(module_rt.reason), module_rt.detail.c_str(), host.scripted_reason);
                devcon_print(b);
                module_rt.status();
                peer05_status();
            }
            break;
        case Id::renderer:
            devcon_print("renderer " + devcon_renderer_reader.status().json());
            if (n && lower(a[1]) != "status") devcon_print(kja_devcon_v2::mode_guidance(lower(a[1]) == "original"));
            break;
        case Id::log: {
            int lines = 20;
            if (n == 2) integer(a[2], 1, 100, lines);
            std::wstring file;
            if (lower(a[1]) == "bridge")
                file = std::wstring(directory) + L"\\kja_bridge.log";
            else if (lower(a[1]) == "renderer")
                file = devcon_renderer_log();
            else
                file = peer05_worker.paths.home + L"\\base\\qconsole.log";
            devcon_print(devcon_tail(file, unsigned(lines)));
        } break;
        case Id::shot:
            devcon_shot_note.clear();
            for (size_t i = 1; i < a.size(); ++i) {
                if (i > 1) devcon_shot_note += ' ';
                devcon_shot_note += a[i];
            }
            devcon_shot = true;
            break;
        case Id::warp: {
            auto m = module_match(a[1], devcon_modules);
            if (m.value.empty()) {
                devcon_print("module is missing or ambiguous");
                for (const auto& s : m.choices) devcon_print(s);
                break;
            }
            devcon_pending_waypoint = n == 2 ? a[2] : "";
            devcon_destination = m.value;
            devcon_warp_until = GetTickCount64() + 30000;
            devcon_back = {};
            devcon_native_command("warp " + m.value);
            break;
        }
        case Id::tp: {
            // Off for v0.2.0 - every player jump into another room right after a console command crashed KOTOR I (22:45,
            // 23:33).
            devcon_print("tp is off in this build (it crashed KOTOR I when jumping between rooms); use warp <module>");
            break;
        }
        case Id::give:
        case Id::spawn: {
            if (!pos.valid) {
                devcon_print("no player");
                break;
            }
            const auto name = lower(a[1]);
            int count = 1;
            if (n == 2) integer(a[2], 1, c->id == Id::spawn ? 32 : 99, count);
            if (!devcon_native::resource(name.c_str(), c->id == Id::spawn ? 2027 : 2025)) {
                devcon_print("unknown resource resref; nothing created");
                break;
            }
            kja_testkit_native::Vm v{};
            if (kja_testkit_native::open(v) != kja_testkit_native::Open::ok) {
                devcon_print("VM busy or ABI unavailable");
                break;
            }
            for (int i = 0; i < count; ++i) {
                bool ok = false;
                uint32_t id = 0x7f000000u;
                if (c->id == Id::spawn)
                    ok = devcon_native::spawn(v, pos.actor, name.c_str(), id);
                else {
                    kja_testkit_native::ItemInfo info{};
                    ok = kja_testkit_native::create(v, name.c_str(), pos.actor, 1, false, info) && info.valid;
                    id = info.id;
                }
                char b[128];
                snprintf(b, sizeof(b), "%s %s [%d/%d] ok=%d id=%08x", c->name, name.c_str(), i + 1, count, int(ok), id);
                devcon_print(b);
                if (!ok) break;
            }
        } break;
        case Id::npc: {
            if (!pos.valid) {
                devcon_print("npc: no player");
                break;
            }
            float radius = 20;
            if (n) real(a[1], radius);
            kja_testkit_native::Vm v{};
            if (kja_testkit_native::open(v) != kja_testkit_native::Open::ok) {
                devcon_print("VM unavailable");
                break;
            }
            uint32_t id = 0;
            unsigned shown = 0;
            std::vector<kja_devcon_v2::CreatureRecord> records(4096);
            unsigned nr = 0;
            const char* record_reason = "";
            const bool records_ok =
                devcon_native::creature_records(pos, records.data(), unsigned(records.size()), nr, record_reason);
            for (unsigned i = 0; i < 4096; ++i) {
                if (!devcon_native::enumerate(v, pos.area, i == 0, id) || id == 0x7f000000u) break;
                devcon_native::Npc q{};
                if (!devcon_native::npc(id, q)) continue;
                float dx = q.point.x - pos.point.x, dy = q.point.y - pos.point.y, dz = q.point.z - pos.point.z;
                if (dx * dx + dy * dy + dz * dz > radius * radius) continue;
                const auto templ = kja_devcon_v2::creature_template(id, records.data(), nr, records_ok, record_reason);
                char b[512];
                snprintf(b, sizeof(b),
                         "npc id=%08x tag=%s template=%s appearance=%u label=%s action=%08x pos=(%.5f %.5f %.5f)", id,
                         q.tag, templ.resref.c_str(), q.appearance, q.label, q.action, q.point.x, q.point.y, q.point.z);
                devcon_print(b);
                devcon_print("  template_source: " + templ.reason);
                for (unsigned k = 0; k < 14; ++k)
                    if (q.scripts[k][0]) {
                        snprintf(b, sizeof(b), "  script[%u]=%s", k, q.scripts[k]);
                        devcon_print(b);
                    }
                if (++shown >= 128) {
                    devcon_print("npc output capped at 128 creatures");
                    break;
                }
            }
            break;
        }
        case Id::global: {
            kja_testkit_native::Vm v{};
            if (kja_testkit_native::open(v) != kja_testkit_native::Open::ok ||
                !kja_sabergui_native::globals_handlers(v)) {
                devcon_print("global ABI unavailable");
                break;
            }
            const auto& name = a[2];
            const int type = devcon_native::global_type(name.c_str());
            const bool write = lower(a[1]) == "set";
            if (type < 0 || type == 2) {
                devcon_print("global refused: unknown name or location type");
                break;
            }
            int number = 0;
            char str[33]{};
            bool ok = false;
            if (type < 2) {
                if (write && !integer(a[3], 0, type == 0 ? 1 : 255, number)) {
                    devcon_print("global value outside native type range");
                    break;
                }
                if (type == 0)
                    ok = devcon_native::global_bool(v, name.c_str(), write, number);
                else {
                    ok = !write || kja_sabergui_native::vm_set_number(v, name.c_str(), number);
                    ok = ok && kja_sabergui_native::vm_get_number(v, name.c_str(), number);
                }
                devcon_print(ok ? name + " = " + std::to_string(number) : "global access failed");
            } else {
                if (write && a[3].size() > 32) {
                    devcon_print("global string exceeds this adapter's 32-byte bound");
                    break;
                }
                ok = !write || kja_sabergui_native::vm_set_string(v, name.c_str(), a[3].c_str());
                ok = ok && kja_sabergui_native::vm_get_string(v, name.c_str(), str);
                devcon_print(ok ? name + " = " + json_string(str) : "global access failed");
            }
            break;
        }
        case Id::exec: {
            if (!pos.valid || !devcon_native::resource(a[1].c_str(), 2010)) {
                devcon_print("exec refused: player or compiled script unavailable");
                break;
            }
            kja_testkit_native::Vm v{};
            if (kja_testkit_native::open(v) != kja_testkit_native::Open::ok) {
                devcon_print("VM busy/unqualified");
                break;
            }
            uint32_t target = pos.actor;
            if (n == 2 && !devcon_native::tag_object(v, a[2].c_str(), target)) {
                devcon_print("exec target not found");
                break;
            }
            devcon_print(devcon_native::script(v, a[1].c_str(), target) ? "script submitted to K2 VM"
                                                                        : "script call failed");
            break;
        }
        default: break;
    }
}

bool devcon_write_new(const std::wstring& file, const void* data, DWORD size) {
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    bool ok = WriteFile(h, data, size, &n, nullptr) && n == size;
    if (ok) ok = FlushFileBuffers(h) != FALSE;
    CloseHandle(h);
    return ok;
}
#include "devcon_gl_DEVCON01_v003.inl"
void devcon_viewport(GLint (&vp)[4]) {
    RECT r{};
    auto w = static_cast<HWND>(InterlockedCompareExchangePointer(&game_window, nullptr, nullptr));
    glGetIntegerv(GL_VIEWPORT, vp);
    if (w && GetClientRect(w, &r) && r.right > 0 && r.bottom > 0) {
        vp[0] = vp[1] = 0;
        vp[2] = r.right;
        vp[3] = r.bottom;
    }
}
void devcon_screenshot() {
    devcon_shot = false;
    devcon_native::Position p{};
    if (!devcon_native::position(p) || !wglGetCurrentContext()) {
        devcon_print("shot refused: no player or GL context");
        return;
    }
    GLint vp[4]{};
    devcon_viewport(vp);
    if (vp[2] < 1 || vp[3] < 1 || vp[2] > 4096 || vp[3] > 2160) {
        devcon_print("shot refused: viewport outside capture budget (4096x2160)");
        return;
    }
    DevconTarget target;
    if (!target.valid) return;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    wchar_t date[32], leaf[100];
    swprintf_s(date, L"%04u-%02u-%02u", t.wYear, t.wMonth, t.wDay);
    swprintf_s(leaf, L"%02u%02u%02u-%03u-%lu-%llu", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds,
               GetCurrentProcessId(), GetTickCount64());
    std::wstring base = std::wstring(directory) + L"\\devcon_shots";
    CreateDirectoryW(base.c_str(), nullptr);
    base += L"\\";
    base += date;
    CreateDirectoryW(base.c_str(), nullptr);
    base += L"\\";
    base += leaf;
    const DWORD stride = (DWORD(vp[2]) * 3 + 3) & ~3u, size = stride * DWORD(vp[3]);
    std::vector<unsigned char> rgb(size), rgba(size_t(vp[2]) * vp[3] * 4);
    {
        DevconCaptureState capture;
        if (!capture.valid) {
            devcon_print("shot refused: GL attribute stack capacity; native stacks preserved");
            return;
        }
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glPixelStorei(GL_PACK_ROW_LENGTH, 0);
        glPixelStorei(GL_PACK_SKIP_ROWS, 0);
        glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
        glReadPixels(vp[0], vp[1], vp[2], vp[3], GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    }
    if (glGetError() != GL_NO_ERROR) {
        devcon_print("shot refused: GL error after backbuffer read (may include inherited error)");
        return;
    }
    // BMP is bottom-up; GL returns bottom row first. No screen/window capture or desktop input.
    for (int y = 0; y < vp[3]; ++y)
        for (int x = 0; x < vp[2]; ++x) {
            size_t i = (size_t(y) * vp[2] + x) * 4;
            size_t j = size_t(y) * stride + x * 3;
            rgb[j] = rgba[i + 2];
            rgb[j + 1] = rgba[i + 1];
            rgb[j + 2] = rgba[i];
        }
    BITMAPFILEHEADER fh{};
    BITMAPINFOHEADER ih{};
    fh.bfType = 0x4d42;
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = fh.bfOffBits + size;
    ih.biSize = sizeof(ih);
    ih.biWidth = vp[2];
    ih.biHeight = vp[3];
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    ih.biSizeImage = size;
    std::vector<unsigned char> bmp(fh.bfSize);
    memcpy(bmp.data(), &fh, sizeof(fh));
    memcpy(bmp.data() + sizeof(fh), &ih, sizeof(ih));
    memcpy(bmp.data() + fh.bfOffBits, rgb.data(), size);
    const auto telemetry = devcon_tail(devcon_renderer_log(), 12);
    const auto renderer = devcon_renderer_reader.status().json();
    devcon_native::Face f{};
    devcon_native::current_face(p, f);
    std::string json = "{\"schema\":\"DEVCON01-shot-v1\",\"note\":" + kja_devcon::json_string(devcon_shot_note) + "," +
                       devcon_state_json(p) + ",\"renderer\":" + renderer +
                       ",\"renderer_telemetry\":" + kja_devcon::json_string(telemetry) +
                       ",\"room_name\":" + kja_devcon::json_string(f.name) +
                       ",\"capture\":\"OpenGL backbuffer before DEVCON draw\"}\n";
    bool image = devcon_write_new(base + L".bmp", bmp.data(), DWORD(bmp.size()));
    bool meta = image && devcon_write_new(base + L".json", json.data(), DWORD(json.size()));
    char label[160];
    snprintf(label, sizeof(label), "shot %ls bmp=%d json=%d", leaf, int(image), int(meta));
    devcon_print(label);
}
// Own GL state only; drawn after the bridge frame body, before K2's return-only screen-text calls and SwapBuffers.
#include "gridleak_diagnostic_GRIDLEAK_v001.inl"
#include "devcon_font_DEVCON01_v003.inl"
#include "console02_draw_CONSOLE02_v001.inl"
#include "bugreport50_runtime_v001.inl"
#include "spawnpick_draw_SPAWNPICK01_v001.inl"
kja_wheel_text::Label devcon_labels[24];
void gridleak_inventory() {
    for (const auto& l : devcon_labels)
        if (l.tex) gridleak_texture(l.tex, l.ctx, 16, l.tw, l.th);
    for (const auto& l : console02_labels)
        if (l.tex) gridleak_texture(l.tex, l.ctx, 16, l.tw, l.th);
    for (auto id : console02_atlases)
        if (id) gridleak_texture(id, console02_gl_context, 16, 2048, 2048);
}
void devcon_text(unsigned row, const std::string& text, float x, float y, int px, float width) {
    auto& l = devcon_labels[row % 24];
    std::string s = text.substr(0, 250);
    auto ctx = wglGetCurrentContext();
    if (!devcon_make_label(l, s.c_str(), px, ctx)) return;
    // Rebind explicitly even on a cache hit; no inherited texture or texgen.
    const float k = std::min(1.f, width / float(l.w)), w = l.w * k, h = l.h * k, y0 = y - h * .5f;
    const float u = float(l.w) / l.tw, v = float(l.h) / l.th;
    gridleak_texture(l.tex, ctx, 8, l.tw, l.th);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, l.tex);
    glColor4f(1, 1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(0, v);
    glVertex2f(x, y0);
    glTexCoord2f(u, v);
    glVertex2f(x + w, y0);
    glTexCoord2f(u, 0);
    glVertex2f(x + w, y0 + h);
    glTexCoord2f(0, 0);
    glVertex2f(x, y0 + h);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}
void ordnance257_draw_picker(int w, int h) {
    using namespace ordnance_host;
    pickerWidth = w;
    pickerHeight = h;
    const auto p = input::PickerLayout::make(w, h, grenade01_nrows, grenade01_index(highlight));
    const float left = p.left + 14.f, width = p.right - left - 14.f;
    const auto label = [&](unsigned slot, const std::string& text, float y) {
        static kja_wheel_text::Label labels355[14];
        const auto& look = kja_wheel_text::look355; // Retail font, frame and colours
        const bool chosen = slot >= 1 && slot <= 8 && slot - 1 < unsigned(p.visible) &&
                            grenade01_rows[p.first + int(slot) - 1].spell == highlight;
        kja_wheel_text::say_left(labels355[slot % 14], text.c_str(),
                                 slot == 0                 ? 19
                                 : slot == 9 || slot == 10 ? 14
                                                           : 17,
                                 wglGetCurrentContext(), left, float(h) - y,
                                 slot == 0 || chosen ? look.bright : look.text, slot == 9 || slot == 10 ? .75f : 1.f,
                                 width);
        glDisable(GL_TEXTURE_2D);
    };
    kja_wheel_text::frame355(p.left, float(h) - p.bottom, p.right, float(h) - p.top, 10.f,
                             kja_wheel_text::look355.frame, 1.f, .93f);
    {
        const auto& c = kja_wheel_text::look355.frame;
        glColor4f(c[0], c[1], c[2], .9f);
        kja_wheel_text::rect(p.left + 12.f, float(h) - p.top - p.line * 1.02f, p.right - 12.f,
                             float(h) - p.top - p.line * 1.02f + 1.5f, true);
    }
    label(0, "Ordnance", p.top + p.line * .5f);
    if (!p.visible)
        label(1, hint, p.rowY(0));
    else if (hint[0] && strcmp(hint, "No usable ordnance") && grenade01_index(quick_ordnance::regular) < 0)
        label(11, hint, p.bottom - p.line * 1.7f);
    for (int slot = 0; slot < p.visible; ++slot) {
        const auto& row = grenade01_rows[p.first + slot];
        const float y = p.rowY(slot);
        if (row.spell == highlight) {
            const auto& c = kja_wheel_text::look355.row;
            glColor4f(c[0], c[1], c[2], .60f);
            kja_wheel_text::rect(p.left + 7.f, float(h) - y - p.line * .46f, p.right - 7.f,
                                 float(h) - y + p.line * .46f, true);
            glLineWidth(1.5f);
            glColor4f(c[0] * 1.6f, c[1] * 1.6f, c[2] * 1.6f, .95f);
            kja_wheel_text::rect(p.left + 7.f, float(h) - y - p.line * .46f, p.right - 7.f,
                                 float(h) - y + p.line * .46f, false);
        }
        char text[124]{}, amount[24]{};
        grenade01_format_count(row, amount);
        snprintf(text, sizeof(text), "%s   %s%s", grenade01_name(row.spell), amount,
                 row.spell == grenade01_selected ? "   [Selected]" : "");
        label(unsigned(slot) + 1, text, y);
    }
    const auto key = kja_input::key_name(grenade01_cfg.dik);
    label(10, "G: throw / hold projector    Shift+G: charge    Ground Ctrl+G: stealth", p.bottom - p.line * .3f);
    label(9, "Wheel / click: choose   Release Alt or " + key + ": select   Esc: cancel", p.bottom - p.line * .9f);
    devcon_text(10, "+", cursorX * w, float(h) - cursorY * h, 18, 24.f);
    if (!pickerDrawn && glGetError() == GL_NO_ERROR) {
        pickerDrawn = true;
        log("FOUNDRYGEAR257 chooser submitted pass=late_window viewport=%dx%d rows=%d", w, h, grenade01_nrows);
    }
}
void consolefix4_draw_block(unsigned bit, const char* reason) {
    if (!(consolefix4_blocked & bit)) {
        consolefix4_blocked |= bit;
        log("CONSOLEFIX4 panel blocked serial=%ld reason=%s", consolefix4_open_serial, reason);
    }
}
void consolefix4_panel_drawn(unsigned rows) {
    if (consolefix4_panel_reported) return;
    // Commands accepted by GL, not a pixel/visibility readback; attended visual proof is still required.
    if (glGetError() != GL_NO_ERROR) {
        consolefix4_draw_block(32, "GL_error");
        return;
    }
    const bool label = console02_browser_open() ? console02_labels[4].tex != 0 : devcon_labels[0].tex != 0;
    if (!label) {
        consolefix4_draw_block(64, "title_font_unavailable");
        return;
    }
    consolefix4_panel_reported = true;
    log("CONSOLEFIX4 panel drawn page=%d rows=%u serial=%ld test_bodies=%d", console02_active() ? console02_tab : 0,
        rows, consolefix4_open_serial, int(consolefix3_test_page && console02_tab == 3));
}
void spacewindow251_draw_loading() {
    if (!kja::space_window251::loadingPass()) return;
    GLint vp[4]{};
    devcon_viewport(vp);
    if (vp[2] < 1 || vp[3] < 1) return;
    DevconTarget target;
    if (!target.valid) return;
    DevconGlState state;
    if (!state.valid) return;
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    glMatrixMode(GL_TEXTURE);
    glLoadIdentity();
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, vp[2], 0, vp[3], -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_LIGHTING);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glDisable(GL_SCISSOR_TEST);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    kja::space_window251::drawLoading(vp[2], vp[3]);
    glPopClientAttrib();
}
void devcon_draw() {
    const bool open = devcon_cfg.enabled && InterlockedCompareExchange(&devcon_open, 0, 0) != 0;
    char native[500]{};
    unsigned cursor = 0;
    // Only the explicitly opened bridge panel owns overlay rendering. A native console flag may outlive its input UI;
    // it never admits a bridge draw. The native engine remains responsible for presenting its own console.
    const bool redraw = false;
    const bool toast = !open && console363_toast_until > GetTickCount64() && foreground();
    const bool ordnance =
        !open && ordnance_host::admitted && ordnance_host::keyboard.picker() && grenade01_gate(kja_script::read());
    const bool spawn_visible =
        open && console02_active() &&
        ((console02_tab == 3 && spawnui_enabled && spawnpick_enabled) || console02_tab == 1 || featui01::active());
    const bool release_spawn = !spawn_visible && spawnui_cache_live();
    // Cleanup and the after-close probe are one-shot GL work; ordinary closed frames remain idle.
    if (!devcon_configured || (!devcon_cfg.enabled && !release_spawn && !ordnance) ||
        (!open && !toast && !ordnance && !devcon_shot && !release_spawn && !gridleak_pending(false) &&
         !spawnpick_overlay()))
        return;
    if (!wglGetCurrentContext()) {
        if (open) consolefix4_draw_block(1, "no_current_GL_context");
        return;
    }
    DevconErrors errors;
    if (release_spawn) spawnui_shutdown(); // owned names only, on their current render context
    if (!devcon_cfg.enabled && !ordnance) return;
    GridleakDrawProbe probe(
        open); // declared before all mutating guards: destructor samples AFTER restoration on every return
    if (!open && !toast && !ordnance && !devcon_shot && !spawnpick_overlay()) return;
    GLint vp[4]{};
    devcon_viewport(vp);
    if (vp[2] < 320 || vp[3] < 200) {
        if (open) consolefix4_draw_block(2, "viewport_below_320x200");
        return;
    }
    if (devcon_shot) devcon_screenshot();
    if (!open && !toast && !ordnance && !redraw && !spawnpick_overlay()) return;
    DevconTarget target;
    if (!target.valid) {
        consolefix4_draw_block(4, "GL_target_capabilities");
        return;
    }
    DevconGlState state;
    if (!state.valid) {
        consolefix4_draw_block(8, "GL_state_or_attribute_stack");
        return;
    }
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    glMatrixMode(GL_TEXTURE);
    glLoadIdentity();
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, vp[2], 0, vp[3], -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_LIGHTING);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    if (ordnance) {
        ordnance257_draw_picker(vp[2], vp[3]);
        return;
    }
    if (toast) {
        devcon_text(0, console363_toast, 24, float(vp[3]) * .15f, devcon_cfg.font, float(vp[2]) - 48);
        if (!spawnpick_overlay()) return;
    }
    if (!open && spawnpick_overlay()) {
        spawnpick_draw(float(vp[2]), float(vp[3]));
        return;
    }
    if (open && bugreport50::active()) {
        bugreport50::draw(float(vp[2]), float(vp[3]));
        return;
    }
    if (open && console02_browser_open()) {
        console02_draw(float(vp[2]), float(vp[3]));
        bugreport50::draw_button(float(vp[2]), float(vp[3]));
        POINT cursor{};
        RECT client{};
        auto window = static_cast<HWND>(InterlockedCompareExchangePointer(&game_window, nullptr, nullptr));
        if (window && GetCursorPos(&cursor) && ScreenToClient(window, &cursor) && GetClientRect(window, &client) &&
            client.right > 0 && client.bottom > 0) {
            const float x = float(cursor.x) * vp[2] / client.right, y = vp[3] - float(cursor.y) * vp[3] / client.bottom;
            console02_rect({x - 6, y - 2, 13, 4}, 0, 0, 0);
            console02_rect({x - 2, y - 6, 4, 13}, 0, 0, 0);
            console02_rect({x - 5, y - 1, 11, 2}, 1, 1, 1);
            console02_rect({x - 1, y - 5, 2, 11}, 1, 1, 1);
        }
        unsigned rows = 0;
        for (const auto& hit : console02_hits)
            if ((console02_tab == 1 && hit.action == 3) || (console02_tab == 2 && hit.action == 6) ||
                (console02_tab == 3 && hit.action == 4) || (console02_tab == 4 && hit.action >= 7))
                ++rows;
        consolefix4_panel_drawn(rows);
        return;
    }
    const float w = float(vp[2]), h = float(vp[3]), line = float(devcon_cfg.font + 6);
    float top = h - 12, bottom = h - std::min(h * .48f, line * 21);
    if (redraw) {
        bottom = float(hud06_fit.on ? hud06_fit.shift : 0) + 10;
        top = bottom + line * 2;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    glColor4f(.015f, .025f, .04f, .97f);
    kja_wheel_text::rect(8, bottom, w - 8, top, true);
    if (open) {
        devcon_text(0,
                    std::string(console01_enabled ? "KJA DEV CONSOLE01 | " : "KJA DEVCON01 | ") +
                        (devcon_cfg.pause ? "pause requested" : "pause off") + " | F" +
                        std::to_string(devcon_cfg.key - VK_F1 + 1) + "/Esc close | PgUp/PgDn scroll",
                    18, top - line * .6f, devcon_cfg.font,
                    std::max(20.f, std::min(w - 140, console02_active() ? w - 420 : w - 40)));
        std::string input = devcon_editor.line;
        input.insert(devcon_editor.cursor, (GetTickCount64() / 500) % 2 ? "|" : " ");
        // Keep the cursor and surrounding text visible even for a 499-byte command.
        size_t start = devcon_editor.cursor > 95 ? devcon_editor.cursor - 95 : 0;
        devcon_text(1, "> " + input.substr(start, 220), 18, bottom + line * (console02_active() ? 1.5f : .6f),
                    devcon_cfg.font, w - 40);
        unsigned rows = std::min(20u, unsigned((top - bottom) / line) - (console02_active() ? 3 : 2)),
                 end = unsigned(devcon_editor.output.size() -
                                std::min(devcon_editor.scroll, devcon_editor.output.size()));
        unsigned begin = end > rows ? end - rows : 0;
        for (unsigned i = begin; i < end; ++i)
            devcon_text(2 + i - begin, devcon_editor.output[i], 18, top - line * (1.6f + float(i - begin)),
                        devcon_cfg.font, w - 40);
    } else {
        std::string s = native;
        s.insert(cursor, (GetTickCount64() / 500) % 2 ? "|" : " ");
        devcon_text(0, "K2 native console (bridge redraw)", 18, top - line * .5f, devcon_cfg.font, w - 40);
        devcon_text(1, "> " + s, 18, bottom + line * .5f, devcon_cfg.font, w - 40);
    }

    if (open) {
        console02_draw(w, h);
        bugreport50::draw_button(w, h);
        const unsigned end =
            unsigned(devcon_editor.output.size() - std::min(devcon_editor.scroll, devcon_editor.output.size()));
        const unsigned capacity = std::min(20u, unsigned((top - bottom) / line) - (console02_active() ? 3 : 2));
        consolefix4_panel_drawn(std::min(end, capacity));
    }
}
void devcon_tick() {
    if (!initialized || failed || GetCurrentThreadId() != game_thread) return;
    if (!devcon_configured) devcon_configure();
    console01_tick();
    console02_tick();
    console03_tick();
    console04_tick();
    sf01_tick();
    consolefix3_tick();
    spawnpick_tick();
    spawnui02_tick();
    if (console02_active()) item363::tick();
    console05_tick();
    mdcomp13s1_tick();
    if (!devcon_cfg.enabled) {
        spawnfix140_tick(false);
        if (devcon_cfg.native_redraw || ordnance_host::keyboard.picker()) devcon_draw();
        return;
    }
    // Window messages can be absent under DirectInput. Poll only the configured toggle, in the foreground, with the
    // SAME held latch; never type or inject a key.
    consolefix4_toggle_key(foreground() && (GetAsyncKeyState(int(devcon_cfg.key)) & 0x8000) != 0, "foreground_poll");
    const bool open = InterlockedCompareExchange(&devcon_open, 0, 0) != 0;
    {
        static int nativePrevious = -1, bridgePrevious = -1;
        const int native = int(kja_qs01_native::console_open());
        if (native != nativePrevious || int(open) != bridgePrevious) {
            nativePrevious = native;
            bridgePrevious = int(open);
            log("CONSOLEFIX4 state bridge=%d native=%d route=%s", int(open), native,
                open     ? "bridge"
                : native ? "stock_hidden_use_F6"
                         : "closed");
        }
    }
    if (open && devcon_catalog_started) devcon_current_catalog(!devcon_open_previous);
    // A key that stays reported down (a stuck Numpad 7 in test s13b) kept the quarantine on forever, so K2 got no key
    // and JKA mode never came back after the console closed. Released after 1.5 s, naming the key.
    if (InterlockedCompareExchange(&devcon_quarantine, 0, 0)) {
        int held = 0;
        for (int k = 1; k < 256; ++k)
            if (GetAsyncKeyState(k) & 0x8000) {
                held = k;
                break;
            }
        if (!held)
            InterlockedExchange(&devcon_quarantine, 0);
        else if (GetTickCount64() - devcon_quarantine_since > 1500) {
            InterlockedExchange(&devcon_quarantine, 0);
            log("CLAUDEFIX12S console quarantine released after 1.5 s; vk=0x%02X still reads as held (stuck key); keys go back to the game",
                held);
        }
    }
    if (open && !devcon_open_previous) {
        devcon_pause_owned = false;
        devcon_pause_pending = false;
        devcon_pause_hint03 = false;
        devcon_editor.history_pos = devcon_editor.history.size();
        devcon_editor.draft = devcon_editor.line;
    }
    if (open && devcon_cfg.pause && !devcon_pause_owned && !devcon_pause_pending) {
        devcon_native::Position p{};
        int mask = devcon_native::pause_state();
        if (mask == 0 && devcon_native::position(p) &&
            devcon_native::idle()) { // Only pause a game that is not paused at all
            if (devcon_native::pause_toggle()) {
                devcon_pause_pending = true;
                devcon_pause_actor = p.actor;
                memcpy(devcon_pause_module, p.module, 17);
            } else
                devcon_print("pause request failed");
        }
    }
    // Detect only after our own pause request; never dismiss a native modal for the player.
    if (open && (devcon_pause_pending || devcon_pause_owned) && !devcon_native::idle() && !devcon_pause_hint03) {
        devcon_pause_hint03 = true;
        devcon_print(
            "CONSOLE03 pause: native tutorial/modal blocks commands. Press F6 to close the console, dismiss the pause tutorial, then F6 to reopen and re-enter your command. Set [devcon] pause=0 to avoid this on a fresh save.");
    }
    // The player pause is mask value 2 (bridge log 'pause: mask 0 -> 2'); the old test of value 1 never became true, so
    // the console stayed 'pause pending', ran no command and left the game paused when closed.
    int mask = devcon_native::pause_state();
    if (devcon_pause_pending && mask > 0 && (mask & 2)) {
        devcon_pause_pending = false;
        devcon_pause_owned = true;
    }
    {
        static ULONGLONG pend_since = 0;
        if (!devcon_pause_pending)
            pend_since = 0;
        else if (!pend_since)
            pend_since = GetTickCount64();
        else if (GetTickCount64() - pend_since > 1500) {
            devcon_pause_pending = false;
            pend_since = 0;
            devcon_print("CONSOLEFIX01 pause not confirmed in 1.5 s; commands run without the console pause");
        }
    }
    if (!open && devcon_pause_owned && mask >= 0) {
        if (!(mask & 2))
            devcon_pause_owned = false;
        else if (devcon_native::idle() && devcon_native::pause_toggle())
            devcon_pause_owned = false;
    }
    devcon_open_previous = open;
    spawnfix140_tick(open);
    static bool modalQueue = false;
    static devcon_native::Position modalScope{};
    static uintptr_t modalIdentity = 0;
    if (open && !devcon_pause_pending && !devcon_queue.empty()) {
        const auto state = kja_script::read();
        devcon_native::Position now{};
        const bool world = devcon_native::position(now);
        const bool scene = state.fault || state.loading || state.no_world || state.party || state.movie ||
                           state.cutscene || state.stunt || state.server_dialogue || state.client_dialogue ||
                           state.approach;
        if (scene || !world ||
            (modalQueue &&
             (!console01_same(modalScope, now) || console01_native::identity(now.actor) != modalIdentity))) {
            devcon_print(
                "CONSOLEFIX2 queue cancelled: scene/load/player/area/incarnation changed before dispatch; no command executed");
            devcon_queue.clear();
            modalQueue = false;
        } else if (!devcon_native::idle()) {
            if (!modalQueue) {
                modalQueue = true;
                modalScope = now;
                modalIdentity = console01_native::identity(now.actor);
                devcon_print(
                    "CONSOLEFIX2 queued: native modal still open/closing; waiting for stable gameplay; F6 close cancels");
            }
        } else {
            modalQueue = false;
            auto queued = devcon_queue.front();
            devcon_queue.pop_front();
            devcon_execute(queued.text);
            if (queued.typed)
                log("CONSOLEFIX4 typed executed serial=%ld line=%s dispatch_returned=1", consolefix4_open_serial,
                    queued.text.c_str());
        }
    }
    if (!open) {
        devcon_queue.clear();
        modalQueue = false;
    }
    if (devcon_warp_until && !devcon_pending_waypoint.empty()) {
        devcon_native::Position p{};
        if (GetTickCount64() > devcon_warp_until) {
            devcon_print("warp waypoint timed out");
            devcon_pending_waypoint.clear();
        } else if (devcon_native::idle() && devcon_native::position(p) && devcon_destination == p.module) {
            std::string tag = devcon_pending_waypoint;
            devcon_pending_waypoint.clear();
            devcon_execute("tp " + tag);
        }
    }
    featui01::tick();
    partymgr50::tick();
    bugreport50::tick();
    devcon_draw();
}
} // anonymous bridge namespace
