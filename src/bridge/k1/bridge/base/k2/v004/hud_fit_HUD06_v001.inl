// (c008 wave A card A5, defect D5): bridge adapter for hud_fit_HUD06_v001.h. [kja] hud_fit_work_area=1 (default) moves
// K2's bottom HUD groups up by the client rows that sit below the monitor work area while K2 runs in its own captioned
// window, in every mode (3P, pause, FP, native). Borderless (WIN01) stays off; K2 fullscreen and a WIN01 borderless
// window are never fitted. hud_fit_work_area=0: hud06_frame returns before any Win32 call or engine read, and the HUD03
// viewport seam is not installed (behaviour byte-identical to c007). Included in the bridge namespace after
// first_person_minimal_hud_HUD04_v001.inl; needs log and kja_hud::resolve_main (hud_action_mode_HUD02_v001.h) and
// kja_hud03::Rect (force_selector_core_HUD03_v002.h). Writes, all on the game thread from KjaFrame and all restored
// when the fit ends: the extents of the allowlisted bottom controls (through each control's own native SetExtent,
// vtable slot 1, only when that slot is a known retail SetExtent), main+A8FC (description anchor) and main+1730
// (target-menu clamp height). Nothing else: no vtable, visibility bit, control list, GUI resource, window, INI or
// swkotor2.ini write.
#include "hud_fit_HUD06_v001.h"
struct Hud06Config {
    bool enabled = false;
    int max_percent = 25;
    unsigned observe_ms = 200;
};
inline Hud06Config hud06_cfg;
inline kja_hud06::State hud06_state;
inline kja_hud06::Geometry hud06_geo;
inline kja_hud06::Fit hud06_fit;
inline unsigned long long hud06_observed_ms = 0;
inline int hud06_desired = 0;
inline long hud06_fit_client_h = 0;
inline const char* hud06_logged_reason = "";
inline long hud06_logged_hidden = -1;
// Retail SetExtent implementations (vtables.tsv slot 1): Label, Button, ButtonToggle, ProgressBar, ProgressBarReveal,
// Object/Control, LabelHilight. HUD02's per-control vtable copies keep slot 1, so they qualify; any other slot 1 (a
// foreign UI class) is never called and that control is left alone.
inline uintptr_t hud06_extent_fns[10] = {0x004199a0, 0x00419ed0, 0x0041a670, 0x0041b9e0, 0x0041bda0,
                                         0x00414b70, 0x00419c80, 0,          0,          0};
inline uintptr_t (*hud06_resolve)() = &kja_hud::resolve_main; // offline tests point this at a synthetic interface
static bool hud06_read_rect(void*, uintptr_t c, kja_hud06::Rect* r) {
    __try {
        *r = *reinterpret_cast<const kja_hud06::Rect*>(c + 4);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
static bool hud06_set_extent(void*, uintptr_t c, const kja_hud06::Rect& r) {
    kja_hud06::Rect copy = r;
    __try {
        const auto vt = *reinterpret_cast<const uintptr_t*>(c);
        if (!vt) return false;
        const auto fn = *reinterpret_cast<const uintptr_t*>(vt + 4);
        bool known = false;
        for (const auto k : hud06_extent_fns) {
            if (!k) break;
            if (fn == k) {
                known = true;
                break;
            }
        }
        if (!known) return false;
        reinterpret_cast<void(__thiscall*)(uintptr_t, const kja_hud06::Rect*)>(fn)(c, &copy);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
static bool hud06_read_int(void*, uintptr_t a, int* v) {
    __try {
        *v = *reinterpret_cast<const int*>(a);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
static bool hud06_write_int(void*, uintptr_t a, int v) {
    __try {
        *reinterpret_cast<int*>(a) = v;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline kja_hud06::Port hud06_port() {
    kja_hud06::Port p{};
    p.read_rect = &hud06_read_rect;
    p.set_extent = &hud06_set_extent;
    p.read_int = &hud06_read_int;
    p.write_int = &hud06_write_int;
    return p;
}
// Window geometry with user32 reads only (no message is sent; same calls as WIN01's observation).
inline bool hud06_observe(HWND w, kja_hud06::Geometry& g) {
    g = {};
    if (!w || !IsWindow(w)) return false;
    g.iconic = IsIconic(w) != FALSE;
    g.windowed = kja_win01::native_windowed(static_cast<uint32_t>(GetWindowLongW(w, GWL_STYLE)));
    RECT cr{};
    POINT origin{0, 0};
    if (!GetClientRect(w, &cr) || !ClientToScreen(w, &origin)) return false;
    g.client_w = cr.right - cr.left;
    g.client_h = cr.bottom - cr.top;
    g.client_left = origin.x;
    g.client_top = origin.y;
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    const HMONITOR m = MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST);
    if (!m || !GetMonitorInfoW(m, &mi)) return false;
    g.monitor = {mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right, mi.rcMonitor.bottom};
    g.work = {mi.rcWork.left, mi.rcWork.top, mi.rcWork.right, mi.rcWork.bottom};
    g.valid = true;
    return true;
}
// GUI height of the live main interface: its own panel extent (SetExtent'ed to the render size by the ctor).
inline int hud06_gui_h(uintptr_t mi) {
    kja_hud06::Rect r{};
    if (!mi || !hud06_read_rect(nullptr, mi, &r) || !kja_hud06::valid(r)) return 0;
    return r.h;
}
// One step with explicit inputs (offline tests drive this directly).
inline unsigned hud06_step(uintptr_t mi, const kja_hud06::Geometry& g, unsigned long long now) {
    using namespace kja_hud06;
    if (!hud06_cfg.enabled) return EV_NONE;
    const Fit f = fit_for(g, hud06_cfg.max_percent);
    if (!f.hold) {
        hud06_fit = f;
        hud06_fit_client_h = g.client_h;
    } // minimised / unknown: keep the last decision
    if (!f.hold && !f.on && (f.reason != hud06_logged_reason || f.hidden != hud06_logged_hidden)) {
        // Window-side states are logged once per change; a fit logs its own line below.
        log("HUD06 fit=%s reason=%s hidden=%ld client=%ldx%ld client_top=%ld work_area=%ldx%ld client_h-work_h=%ld max_percent=%d",
            f.hidden ? "refused" : "none", f.reason, f.hidden, g.client_w, g.client_h, g.client_top, g.work.w(),
            g.work.h(), f.naive, hud06_cfg.max_percent);
        hud06_logged_reason = f.reason;
        hud06_logged_hidden = f.hidden;
    }
    if (f.on) {
        hud06_logged_reason = f.reason;
        hud06_logged_hidden = f.hidden;
    }
    const int gui_h = hud06_gui_h(mi);
    hud06_desired = hud06_fit.on && gui_h > 0 ? gui_shift(hud06_fit.shift, hud06_fit_client_h, gui_h) : 0;
    const Port p = hud06_port();
    const unsigned ev = kja_hud06::step(hud06_state, p, mi, gui_h, hud06_desired, now);
    const auto& s = hud06_state;
    if (ev & EV_DROPPED) log("HUD06 rebaseline reason=interface_replaced_or_rebuilt drops=%u", s.st.drops);
    if (ev & EV_REBASELINE)
        log("HUD06 rebaseline reason=anchor_foreign_write restored=%u left=%u", s.last_restored, s.last_left);
    if (ev & EV_RELEASED)
        log("HUD06 released off=%X reason=%s (left where K2 puts it) fights=%u", s.last_released_off,
            s.st.fights ? "fight_or_moved" : "moved", s.st.fights);
    if (ev & EV_RESTORED)
        log("HUD06 fit=none reason=%s restored=%u left=%u", hud06_desired > 0 ? "resize" : hud06_fit.reason,
            s.last_restored, s.last_left);
    if (ev & EV_APPLIED)
        log("HUD06 fit=work_area shift=%d gui_shift=%d client=%ldx%ld client_top=%ld client_bottom=%ld work_area=%ldx%ld work_bottom=%ld client_h-work_h=%ld controls=%u skipped=%u refused=%u desc_anchor=%d target_clamp=%d",
            hud06_fit.shift, s.shift, g.client_w, g.client_h, g.client_top, g.client_top + g.client_h, g.work.w(),
            g.work.h(), g.work.b, hud06_fit.naive, s.n, s.last_skipped, s.last_refused, int(s.anchor), int(s.clamp));
    if (ev & EV_EMPTY)
        log("HUD06 fit=refused reason=no_bottom_controls gui_h=%d shift=%d skipped=%u refused=%u", gui_h, hud06_desired,
            s.last_skipped, s.last_refused);
    return ev;
}
// Called once per frame from KjaFrame after win01_frame (game thread). Window geometry is sampled every observe_ms; the
// interface is reconciled every frame (a few dozen 16-byte compares when nothing moved).
void hud06_frame(HWND w) {
    if (!hud06_cfg.enabled) return;
    const auto now = GetTickCount64();
    if (!hud06_observed_ms || now - hud06_observed_ms >= hud06_cfg.observe_ms) {
        hud06_observed_ms = now;
        kja_hud06::Geometry g{};
        hud06_observe(w, g);
        hud06_geo = g;
    }
    hud06_step(hud06_resolve(), hud06_geo, now);
}
// HUD03 selector / FP minimal HUD viewport seam: the native GetAdjustedExtent, shortened by the fitted shift for the
// fitted main interface only. HUD03's layout (y = height - pad - h) then sits above the taskbar with the bottom row,
// and the FP subset push clips at the same line. Coordinates inside a pushed GUI viewport stay 1:1 (GuiSceneSetup-
// Viewport 00479460 is top-anchored: glViewport(x, rootH - y - h, w, h)).
using Hud06Extent = void(__thiscall*)(uintptr_t, kja_hud03::Rect*);
inline Hud06Extent hud06_prev_extent = nullptr;
static void __fastcall hud06_extent_seam(uintptr_t mi, void*, kja_hud03::Rect* r) {
    if (hud06_prev_extent) hud06_prev_extent(mi, r);
    const int cut = kja_hud06::extent_cut(hud06_state, mi);
    if (r && cut > 0 && r->h > cut) r->h -= cut;
}
inline void hud06_wrap_extent(Hud06Extent& slot) {
    const auto seam = reinterpret_cast<Hud06Extent>(&hud06_extent_seam);
    if (!slot || slot == seam) return;
    hud06_prev_extent = slot;
    slot = seam;
}
void hud06_configure(const wchar_t* ini, Hud06Extent& hud03_extent) {
    hud06_state = kja_hud06::State{};
    hud06_geo = {};
    hud06_fit = {};
    hud06_observed_ms = 0;
    hud06_desired = 0;
    hud06_fit_client_h = 0;
    hud06_logged_reason = "";
    hud06_logged_hidden = -1;
    hud06_cfg.enabled = GetPrivateProfileIntW(L"kja", L"hud_fit_work_area", 1, ini) != 0;
    int pct = int(GetPrivateProfileIntW(L"kja", L"hud_fit_max_percent", 25, ini));
    hud06_cfg.max_percent = pct < 1 ? 1 : pct > 50 ? 50 : pct;
    if (hud06_cfg.enabled) hud06_wrap_extent(hud03_extent);
    kja_hud06::Slot slots[kja_hud06::MAX_SLOTS];
    log("HUD06 configured hud_fit_work_area=%d max_percent=%d slots=%u seam=%d (windowed only; borderless stays off)",
        int(hud06_cfg.enabled), hud06_cfg.max_percent, kja_hud06::build_slots(slots, kja_hud06::MAX_SLOTS),
        int(hud06_prev_extent != nullptr));
}
// Summary for the HUD04 FP entry diagnostic (replaces win01_info there): window=<windowed|not_windowed|minimised|
// unknown> client=WxH work_area=WxH fit=<work_area|none|refused> shift=N client_h-work_h=N.
int hud06_info(char* out, size_t cap) {
    const auto& g = hud06_geo;
    const auto& s = hud06_state;
    const char* mode = !g.valid ? "unknown" : g.iconic ? "minimised" : g.windowed ? "windowed" : "not_windowed";
    const char* fit = kja_hud06::active(s) ? "work_area" : (!hud06_fit.on && hud06_fit.hidden) ? "refused" : "none";
    return _snprintf_s(out, cap, _TRUNCATE,
                       "window=%s client=%ldx%ld work_area=%ldx%ld fit=%s shift=%d client_h-work_h=%ld hud_fit=%d",
                       mode, g.client_w, g.client_h, g.work.w(), g.work.h(), fit, s.shift, g.client_h - g.work.h(),
                       int(hud06_cfg.enabled));
}
void hud06_status() {
    const auto& s = hud06_state;
    const auto& t = s.st;
    log("HUD06 enabled=%d fit=%s reason=%s shift=%d gui_shift=%d controls=%u applies=%u restores=%u restored=%u left=%u replaced=%u adopted=%u rebaselines=%u drops=%u released=%u fights=%u skipped=%u refused=%u read_faults=%u",
        int(hud06_cfg.enabled), kja_hud06::active(s) ? "work_area" : "none", hud06_fit.reason, hud06_fit.shift, s.shift,
        s.n, t.applies, t.restores, t.restored, t.left, t.replaced, t.adopted, t.rebaselines, t.drops, t.released,
        t.fights, t.skipped, t.refused, t.read_faults);
}
