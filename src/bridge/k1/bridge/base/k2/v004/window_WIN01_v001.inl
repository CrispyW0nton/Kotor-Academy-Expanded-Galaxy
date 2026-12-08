// (c007 F3, test-only): [kja] window_borderless=1 turns K2's windowed frame into a frameless window placed clear of the
// taskbar. Default 0: win01_frame returns before any Win32 call (behaviour byte-identical). Included in the bridge
// namespace; needs log and game_window (bridge_v004.cpp). Runs on the game thread from KjaFrame (post-render detour),
// so K2's WndProc sees the resulting WM_WINDOWPOS*/WM_SIZE(SIZE_RESTORED) synchronously. Never:
// SetForegroundWindow/SetActiveWindow/ShowWindow, HWND_TOPMOST, SIZE_MAXIMIZED, any INI write, swkotor2.ini.
// Focus pause stays native: SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOOWNERZORDER produce no WM_ACTIVATE(APP), so only a real
// alt-tab reaches AppOnFocusLost; the frameless window is K2's windowed mode, so K2 does not minimise it on focus loss.
#include "window_core_WIN01_v001.h"
inline kja_win01::State win01_state;
inline volatile const int32_t* win01_pending_mode =
    reinterpret_cast<volatile const int32_t*>(0x00a1b4d4); // g_PendingVideoModeChange
inline kja_win01::Box win01_box(const RECT& r) {
    return {r.left, r.top, r.right, r.bottom};
}
inline bool win01_observe(HWND w, kja_win01::Observed& o) {
    o = {};
    o.window = reinterpret_cast<uintptr_t>(w);
    if (!w || !IsWindow(w)) return false;
    o.visible = IsWindowVisible(w) != FALSE;
    o.iconic = IsIconic(w) != FALSE;
    o.pending_mode = win01_pending_mode && *win01_pending_mode != 0; // K2 mid video-mode change: never touch the window
    o.style = static_cast<uint32_t>(GetWindowLongW(w, GWL_STYLE));
    RECT wr{}, cr{};
    if (!GetWindowRect(w, &wr) || !GetClientRect(w, &cr)) return false;
    o.window_rect = win01_box(wr);
    o.client_w = cr.right - cr.left;
    o.client_h = cr.bottom - cr.top;
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (const HMONITOR m = MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST); m && GetMonitorInfoW(m, &mi)) {
        o.monitor = win01_box(mi.rcMonitor);
        o.work = win01_box(mi.rcWork);
        o.monitor_valid = true;
    }
    return true;
}
inline bool win01_apply(HWND w, const kja_win01::Decision& d, const kja_win01::Observed& o) {
    using namespace kja_win01;
    const uint32_t style = borderless_style(o.style);
    const uint32_t ex = static_cast<uint32_t>(GetWindowLongW(w, GWL_EXSTYLE)), new_ex = borderless_ex(ex);
    if (style != o.style) SetWindowLongW(w, GWL_STYLE, static_cast<LONG>(style));
    if (new_ex != ex) SetWindowLongW(w, GWL_EXSTYLE, static_cast<LONG>(new_ex));
    UINT flags = SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED;
    if (GetWindowThreadProcessId(w, nullptr) != GetCurrentThreadId())
        flags |= SWP_ASYNCWINDOWPOS; // never block cross-thread
    const auto& r = d.placement.rect;
    const bool ok = SetWindowPos(w, nullptr, r.l, r.t, r.w(), r.h(), flags) != FALSE;
    log("WIN01 apply ok=%d reason=%s fit=%s client=%ldx%ld at=%ld,%ld monitor=%ldx%ld work_area=%ldx%ld outside_work=%ld style=%08x->%08x ex=%08x->%08x",
        int(ok), why_name(d.why), fit_name(d.placement.fit), d.client_w, d.client_h, r.l, r.t, o.monitor.w(),
        o.monitor.h(), o.work.w(), o.work.h(), d.placement.outside_work, o.style, style, ex, new_ex);
    win01_state.applied = true;
    win01_state.window = o.window;
    win01_state.style = static_cast<uint32_t>(GetWindowLongW(w, GWL_STYLE));
    win01_state.client_w = d.client_w;
    win01_state.client_h = d.client_h;
    win01_state.placement = d.placement;
    return ok;
}
// Called once per frame from KjaFrame after mouse_filter_install. Cheap: style/rect reads every frame; the monitor
// query rides the same observation (MonitorFromWindow/GetMonitorInfo are user32 reads, no messages).
void win01_frame(HWND w) {
    using namespace kja_win01;
    if (!win01_state.enabled || win01_state.disabled) return;
    Observed o{};
    __try {
        if (!win01_observe(w, o)) return;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    const Decision d = decide(win01_state, o);
    switch (d.act) {
        case Act::Apply:
            if (!note_apply(win01_state, GetTickCount64())) {
                log("WIN01 disabled reason=fight applies=%u (window left as is; set window_borderless=0 or use taskbar auto-hide)",
                    win01_state.applies);
                return;
            }
            __try {
                win01_apply(w, d, o);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                win01_state.disabled = true;
                log("WIN01 disabled reason=fault");
            }
            return;
        case Act::Refuse:
            ++win01_state.refusals;
            if (!win01_state.refusal_logged) {
                win01_state.refusal_logged = true;
                log("WIN01 refused reason=%s client=%ldx%ld monitor=%ldx%ld (K2 window unchanged)", d.placement.refusal,
                    d.client_w, d.client_h, o.monitor.w(), o.monitor.h());
            }
            return;
        case Act::SkipForeign:
            if (!win01_state.foreign_logged) {
                win01_state.foreign_logged = true;
                log("WIN01 skip reason=native_fullscreen_or_foreign style=%08x", o.style);
            }
            return;
        default: return;
    }
}
void win01_configure(const wchar_t* ini) {
    win01_state = kja_win01::State{};
    win01_state.enabled = GetPrivateProfileIntW(L"kja", L"window_borderless", 0, ini) == 1;
    if (win01_state.enabled) log("WIN01 configured window_borderless=1 (test option; no INI or swkotor2.ini write)");
}
// Summary for the HUD04 entry diagnostic: window=<borderless|windowed|refused|off> client=WxH work_area=WxH.
int win01_info(char* out, size_t cap) {
    HWND w = static_cast<HWND>(InterlockedCompareExchangePointer(&game_window, nullptr, nullptr));
    RECT cr{};
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    long cw = 0, ch = 0, ww = 0, wh = 0;
    __try {
        if (w && GetClientRect(w, &cr)) {
            cw = cr.right - cr.left;
            ch = cr.bottom - cr.top;
        }
        if (w) {
            if (const HMONITOR m = MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST); m && GetMonitorInfoW(m, &mi)) {
                ww = mi.rcWork.right - mi.rcWork.left;
                wh = mi.rcWork.bottom - mi.rcWork.top;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    const char* mode = !win01_state.enabled   ? "windowed"
                       : win01_state.disabled ? "windowed_disabled"
                       : win01_state.applied  ? "borderless"
                       : win01_state.refusals ? "refused"
                                              : "windowed";
    return _snprintf_s(out, cap, _TRUNCATE, "window=%s client=%ldx%ld work_area=%ldx%ld fit=%s", mode, cw, ch, ww, wh,
                       win01_state.applied ? kja_win01::fit_name(win01_state.placement.fit) : "none");
}
void win01_status() {
    log("WIN01 enabled=%d applied=%d disabled=%d applies=%u refusals=%u fights=%u fit=%s", int(win01_state.enabled),
        int(win01_state.applied), int(win01_state.disabled), win01_state.applies, win01_state.refusals,
        win01_state.fights, kja_win01::fit_name(win01_state.placement.fit));
}
