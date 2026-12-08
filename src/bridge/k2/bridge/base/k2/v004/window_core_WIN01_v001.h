#pragma once
// (c007 F3): pure placement/state logic for the test-only borderless window ([kja] window_borderless). No Win32 calls
// here; window_WIN01_v001.inl feeds observations in and performs the decided action.
//
//  - InitOpenGLWindow 0x00408AF0 creates the top-level "Render Window" (g_MainWindow_00a1b484, WS_EX_APPWINDOW).
//  - CAurInternalGL::CreateWindowRenderContextAndResources / CreateChildWindowRenderContext (0x0098BFB8/C0 slots).
//    windowed = SetWindowLongA(GWL_STYLE, 0x02CF0000 = WS_CLIPCHILDREN|WS_OVERLAPPEDWINDOW), AdjustWindowRect(client).
//    SetWindowPos(HWND_NOTOPMOST, 0,0,...) -> with a 1920x1080 client on a 1920x1080 monitor the client bottom
//    sits below the work area (taskbar). Fullscreen = 0x82000000 (WS_POPUP|WS_CLIPCHILDREN) + HWND_TOPMOST.
//  - WndProc 0x0040A750: WM_SIZE with SIZE_MAXIMIZED sets g_PendingVideoModeChange (0x00A1B4D4)=2; WM_ACTIVATEAPP(0) ->
//    AppOnFocusLost 0x0040BC40 (pause bit 2); WM_WINDOWPOSCHANGING/CHANGED are only forwarded to a playing movie.
#include <cstdint>
namespace kja_win01 {
constexpr uint32_t S_POPUP = 0x80000000u, S_VISIBLE = 0x10000000u, S_MINIMIZE = 0x20000000u, S_MAXIMIZE = 0x01000000u,
                   S_CAPTION = 0x00C00000u, S_THICKFRAME = 0x00040000u, S_MAXIMIZEBOX = 0x00010000u;
constexpr uint32_t X_DLGMODALFRAME = 0x1u, X_WINDOWEDGE = 0x100u, X_CLIENTEDGE = 0x200u, X_STATICEDGE = 0x20000u;
struct Box {
    long l = 0, t = 0, r = 0, b = 0;
    long w() const { return r - l; }
    long h() const { return b - t; }
    bool operator==(const Box& o) const { return l == o.l && t == o.t && r == o.r && b == o.b; }
    bool operator!=(const Box& o) const { return !(*this == o); }
};
enum class Fit : uint8_t { Refused = 0, WorkArea = 1, Monitor = 2 };
inline const char* fit_name(Fit f) {
    return f == Fit::WorkArea ? "work_area" : f == Fit::Monitor ? "monitor" : "refused";
}
struct Placement {
    Fit fit = Fit::Refused;
    Box rect{};
    long outside_work = 0;
    const char* refusal = "";
};
inline long clampl(long v, long lo, long hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
inline Box intersect(const Box& a, const Box& b) {
    Box r{a.l > b.l ? a.l : b.l, a.t > b.t ? a.t : b.t, a.r < b.r ? a.r : b.r, a.b < b.b ? a.b : b.b};
    if (r.r < r.l) r.r = r.l;
    if (r.b < r.t) r.b = r.t;
    return r;
}
// Client rect for a frameless window with a cw x ch client (= window size, no frame).
//  - fits the work area: centred in the work area, never under the taskbar.
//  - fits only the monitor: centred on the work area then clamped into the monitor (a monitor-sized client is exactly
//    the monitor rect; the shell drops the taskbar behind a foreground monitor-sized window). outside_work reports the
//    pixel rows/columns that depend on that.
//  - larger than the monitor: refused (K2 keeps its own window).
inline Placement place(long cw, long ch, const Box& monitor, const Box& work_in) {
    Placement p{};
    if (cw <= 0 || ch <= 0) {
        p.refusal = "client_empty";
        return p;
    }
    if (monitor.w() <= 0 || monitor.h() <= 0) {
        p.refusal = "monitor_unknown";
        return p;
    }
    if (cw > monitor.w() || ch > monitor.h()) {
        p.refusal = "client_exceeds_monitor";
        return p;
    }
    Box work = intersect(work_in, monitor);
    if (work.w() <= 0 || work.h() <= 0) work = monitor;
    long l = clampl(work.l + (work.w() - cw) / 2, monitor.l, monitor.r - cw);
    long t = clampl(work.t + (work.h() - ch) / 2, monitor.t, monitor.b - ch);
    if (cw <= work.w() && ch <= work.h()) {
        l = clampl(l, work.l, work.r - cw);
        t = clampl(t, work.t, work.b - ch);
        p.fit = Fit::WorkArea;
    } else
        p.fit = Fit::Monitor;
    p.rect = {l, t, l + cw, t + ch};
    p.outside_work = (work.l > p.rect.l ? work.l - p.rect.l : 0) + (p.rect.r > work.r ? p.rect.r - work.r : 0) +
                     (work.t > p.rect.t ? work.t - p.rect.t : 0) + (p.rect.b > work.b ? p.rect.b - work.b : 0);
    return p;
}
inline bool native_windowed(uint32_t style) {
    return (style & S_CAPTION) == S_CAPTION && !(style & S_POPUP);
}
// Keep WS_VISIBLE, WS_CLIPCHILDREN, WS_SYSMENU and WS_MINIMIZEBOX (taskbar minimise/restore keeps working). Removing
// WS_MAXIMIZEBOX/THICKFRAME means nothing can send K2 the SIZE_MAXIMIZED that requests a video-mode change.
inline uint32_t borderless_style(uint32_t s) {
    return (s & ~(S_CAPTION | S_THICKFRAME | S_MAXIMIZEBOX | S_MAXIMIZE)) | S_POPUP;
}
inline uint32_t borderless_ex(uint32_t x) {
    return x & ~(X_DLGMODALFRAME | X_WINDOWEDGE | X_CLIENTEDGE | X_STATICEDGE);
}
// Bits that may legitimately change on our window without it stopping being ours.
constexpr uint32_t S_STATE = S_VISIBLE | S_MINIMIZE | S_MAXIMIZE;
struct Observed {
    uintptr_t window = 0;
    bool visible = false, iconic = false, pending_mode = false;
    uint32_t style = 0;
    Box window_rect{};
    long client_w = 0, client_h = 0;
    Box monitor{}, work{};
    bool monitor_valid = false;
};
enum class Act : uint8_t { None = 0, Apply = 1, Refuse = 2, SkipForeign = 3, Disable = 4 };
enum class Why : uint8_t { None = 0, Initial = 1, NativeFrame = 2, Drift = 3, Monitor = 4 };
inline const char* why_name(Why w) {
    return w == Why::Initial       ? "initial"
           : w == Why::NativeFrame ? "native_frame"
           : w == Why::Drift       ? "drift"
           : w == Why::Monitor     ? "monitor"
                                   : "none";
}
struct State {
    bool enabled = false, applied = false, disabled = false, foreign_logged = false, refusal_logged = false;
    uintptr_t window = 0;
    uint32_t style = 0;
    long client_w = 0, client_h = 0;
    Placement placement{};
    unsigned applies = 0, refusals = 0, fights = 0;
    unsigned long long window_start_ms = 0;
    unsigned window_applies = 0;
};
struct Decision {
    Act act = Act::None;
    Why why = Why::None;
    Placement placement{};
    long client_w = 0, client_h = 0;
};
// Max re-applies inside a 2 s window before WIN01 gives up (never fight K2 or another tool over the window).
constexpr unsigned FIGHT_LIMIT = 6;
constexpr unsigned long long FIGHT_WINDOW_MS = 2000;
inline Decision decide(const State& s, const Observed& o) {
    Decision d{};
    if (!s.enabled || s.disabled || !o.window || !o.visible || o.iconic || o.pending_mode || !o.monitor_valid) return d;
    const bool same = s.applied && s.window == o.window;
    if (native_windowed(o.style)) {
        // K2's own windowed frame (first frame, or re-established by a video-mode/device reset): K2 sized the client to
        // the render size, so that client size is the size the frameless window keeps.
        d.client_w = o.client_w;
        d.client_h = o.client_h;
        d.placement = place(d.client_w, d.client_h, o.monitor, o.work);
        d.why = same ? Why::NativeFrame : Why::Initial;
        d.act = d.placement.fit == Fit::Refused ? Act::Refuse : Act::Apply;
        return d;
    }
    if (!same) {
        d.act = (o.style & S_POPUP) ? Act::SkipForeign : Act::None;
        return d;
    } // K2 fullscreen / unknown: leave it alone
    if ((o.style & ~S_STATE) != (s.style & ~S_STATE)) {
        d.act = Act::SkipForeign;
        return d;
    }
    d.client_w = s.client_w;
    d.client_h = s.client_h;
    d.placement = place(s.client_w, s.client_h, o.monitor, o.work);
    if (d.placement.fit == Fit::Refused) {
        d.act = Act::Refuse;
        return d;
    }
    if (d.placement.rect != s.placement.rect) {
        d.act = Act::Apply;
        d.why = Why::Monitor;
        return d;
    }
    if (o.window_rect != d.placement.rect) {
        d.act = Act::Apply;
        d.why = Why::Drift;
        return d;
    }
    return d;
}
// Book-keeping after an attempted apply; returns false when the fight limit trips (caller logs + disables).
inline bool note_apply(State& s, unsigned long long now_ms) {
    if (s.disabled) return false;
    if (!s.window_start_ms || now_ms - s.window_start_ms > FIGHT_WINDOW_MS) {
        s.window_start_ms = now_ms;
        s.window_applies = 0;
    }
    ++s.window_applies;
    ++s.applies;
    if (s.window_applies > FIGHT_LIMIT) {
        s.disabled = true;
        ++s.fights;
        return false;
    }
    return true;
}
}
