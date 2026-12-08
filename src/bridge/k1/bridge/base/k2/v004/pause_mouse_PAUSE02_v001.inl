// All pause-time mouse policy for the bridge. Included inside the bridge's anonymous namespace right after the
// mouse_mask_live / mouse_prev_proc declarations and before mouse_filter_proc. Every engine pointer is re-resolved per
// call; every engine read/write is game-thread only and under SEH. Nothing here writes swkotor2.ini or any file.
//
// Third person (F1): K2's own rule (yaw only while g_RightMouseButtonDown 0x00A7FCBC) is kept native. The filter no
// longer swallows the RMB UP of a press K2 saw, a stuck latch is repaired at pause entry and while it has no physical
// holder, and the in-memory Mouse Look bit is cleared only for a JKA pause and always restored. First person (F2): RMB
// (window message + DirectInput st[13]) never reaches K2 and the latch is clamped to 0, so a FP pause neither rotates
// nor hides/parks the cursor. (first_person_pause_FPV04_v001.inl) owns the camera.
#include "pause_mouse_core_PAUSE02_v001.h"
bool fpv04_fp_pause(); // first_person_pause_FPV04_v001.inl: FP pause holding on a raw client pause mask
kja_pause02::Filter pause02_mouse;
kja_pause02::Episode pause02_episode;
volatile LONG pause02_fp = 0; // 1 while a FP pause policy holds (read by the window filter and KjaMouse)
unsigned pause02_logs = 0, pause02_suppressed = 0, pause02_faults = 0;
uintptr_t pause02_internal() {
    const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
    const uintptr_t client = app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
    return client ? *reinterpret_cast<uintptr_t*>(client + 4) : 0;
}
uint32_t* pause02_latch_native() {
    return reinterpret_cast<uint32_t*>(0x00a7fcbc);
} // g_RightMouseButtonDown
// CClientExoApp::GetClientOptions 0x0072FB00 = *(internal+4); "Mouse Look" = options+8 bit 1 (readers 0x008E5480.
// 0x008E3E60, 0x007B3560/0x007B3680).
uint32_t* pause02_mouselook_native() {
    const uintptr_t ci = pause02_internal();
    const uintptr_t options = ci ? *reinterpret_cast<uintptr_t*>(ci + 4) : 0;
    return options ? reinterpret_cast<uint32_t*>(options + 8) : nullptr;
}
// HideMouseForReasons 0x00740F80 ORs into internal+0x3D8 (0x20 = camera rotate, 8 = movie).
uint32_t pause02_hide_native() {
    const uintptr_t ci = pause02_internal();
    return ci ? *reinterpret_cast<uint32_t*>(ci + 0x3d8) : 0;
}
// K2 "swap mouse buttons" option: options+0x5C (the game WndProc swaps 0x201..0x203 with 0x204..0x206 when set).
bool pause02_swap_native() {
    const uintptr_t ci = pause02_internal();
    const uintptr_t options = ci ? *reinterpret_cast<uintptr_t*>(ci + 4) : 0;
    return options && *reinterpret_cast<uint32_t*>(options + 0x5c) != 0;
}
bool pause02_key(int vk) {
    return !devcon_capture() && (GetAsyncKeyState(vk) & 0x8000) != 0;
}
// Physical state in window-message identities: GetAsyncKeyState reads PHYSICAL buttons, Windows' own swap
// (SM_SWAPBUTTON) decides which one produces WM_LBUTTON*. rotate_input is symmetric, so only buttons cares.
kja_pause02::Phys pause02_phys_native() {
    kja_pause02::Phys p;
    p.l = pause02_key(VK_LBUTTON);
    p.r = pause02_key(VK_RBUTTON);
    p.m = pause02_key(VK_MBUTTON);
    if (GetSystemMetrics(SM_SWAPBUTTON)) {
        const bool t = p.l;
        p.l = p.r;
        p.r = t;
    }
    p.x1 = pause02_key(VK_XBUTTON1);
    p.x2 = pause02_key(VK_XBUTTON2);
    p.lctrl = pause02_key(VK_LCONTROL);
    p.rctrl = pause02_key(VK_RCONTROL);
    return p;
}
// Called only for a 3P paused latch without a standard holder, so the scan costs nothing in ordinary frames.
bool pause02_other_native() {
    if (pause02_key(VK_MBUTTON) || pause02_key(VK_XBUTTON1) || pause02_key(VK_XBUTTON2)) return true;
    for (int vk = 0x08; vk <= 0xfe; ++vk) {
        if (vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL) continue; // already standard holders
        if (pause02_key(vk)) return true;
    }
    return false;
}
struct Pause02Io {
    uint32_t* (*latch)() = pause02_latch_native;
    uint32_t* (*mouselook)() = pause02_mouselook_native;
    uint32_t (*hide)() = pause02_hide_native;
    kja_pause02::Phys (*phys)() = pause02_phys_native;
    bool (*fp)() = fpv04_fp_pause;
    bool (*swap)() = pause02_swap_native;
    bool (*other)() = pause02_other_native;
};
Pause02Io pause02_io;
volatile LONG pause02_swap = 0; // K2 swap-buttons option, sampled per frame on the game thread for the window filter
void pause02_log(const char* edge, const kja_pause02::Step& s, const kja_pause02::Phys& p, bool fp, uint32_t* ml) {
    const bool always = s.edge != kja_pause02::Edge::None || s.repaired || s.ml_cleared || s.ml_restored;
    if (!always && pause02_logs >= 512) {
        ++pause02_suppressed;
        return;
    }
    ++pause02_logs;
    uint32_t hide = 0;
    __try {
        hide = pause02_io.hide();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        hide = 0xffffffffu;
    }
    log("PAUSE01 edge=%s rmb_latch=%u->%u phys=%d,%d,%d,%d,%d mask_live=%ld mouselook=%d ml_cleared=%d ml_restored=%d cursor_hide=%x repaired=%d reason=%s fp=%d k2_held=%x posted=%x fwd_ups=%u orphan_l=%u fp_masked=%u synthetic=%u suppressed=%u",
        edge, s.latch_before, s.latch_after, int(p.l), int(p.r), int(p.m), int(p.lctrl), int(p.rctrl),
        InterlockedCompareExchange(&mouse_mask_live, 0, 0), ml ? int((*ml >> 1) & 1u) : -1, int(s.ml_cleared),
        int(s.ml_restored), hide, int(s.repaired), s.reason, int(fp), unsigned(pause02_mouse.k2_held),
        unsigned(pause02_mouse.posted), pause02_mouse.forwarded_ups, pause02_mouse.orphan_l, pause02_mouse.fp_masked,
        pause02_mouse.synthetic, pause02_suppressed);
}
// Fault path: never leave the user's Mouse Look bit cleared and never keep RMB masked.
void pause02_fault(const char* where) {
    InterlockedExchange(&pause02_fp, 0);
    __try {
        pause02_episode.restore();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        pause02_episode.ml_ptr = nullptr;
    }
    pause02_episode.active = false;
    if (++pause02_faults <= 8) log("PAUSE02 fault where=%s faults=%u mouselook_restored=1", where, pause02_faults);
}
void pause02_restore(const char* why) {
    if (GetCurrentThreadId() != game_thread || !pause02_episode.ml_ptr) return;
    __try {
        if (pause02_episode.restore()) log("PAUSE02 mouselook restored why=%s", why);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        pause02_episode.ml_ptr = nullptr;
    }
}
// Window-message verdict for mouse_filter_proc. True = forward to K2.
bool pause02_filter(UINT m, WPARAM wp) {
    if (m == WM_CLOSE || m == WM_DESTROY || m == WM_ENDSESSION) pause02_restore("close");
    const bool live = InterlockedCompareExchange(&mouse_mask_live, 0, 0) != 0;
    const bool fp = InterlockedCompareExchange(&pause02_fp, 0, 0) != 0;
    return pause02_mouse.on_message(m, uintptr_t(wp), live, fp, InterlockedCompareExchange(&pause02_swap, 0, 0) != 0);
}
void pause02_installed() {
    kja_pause02::Phys p{};
    __try {
        p = pause02_io.phys();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        p = {};
    }
    pause02_mouse.install(p.buttons());
}
// Replaces the plain InterlockedExchange of mouse_mask_live in KjaFrame (the 0->1 edge sends a synthetic RMB UP).
void pause02_live(LONG next) {
    const LONG was = InterlockedExchange(&mouse_mask_live, next);
    if (was || !next || !mouse_hooked) return;
    kja_pause02::Phys p{};
    __try {
        p = pause02_io.phys();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    const bool swap = InterlockedCompareExchange(&pause02_swap, 0, 0) != 0;
    const uint8_t send = pause02_mouse.edge(false, true, p.buttons(), swap);
    if (!send) return;
    POINT c{};
    GetCursorPos(&c);
    ScreenToClient(mouse_hooked, &c);
    // Posted, not called: it re-enters mouse_filter_proc, which forwards it because K2 holds the latch button.
    const BOOL ok =
        PostMessageW(mouse_hooked, send == kja_pause02::L ? WM_LBUTTONUP : WM_RBUTTONUP, 0, MAKELPARAM(c.x, c.y));
    if (!ok) pause02_mouse.posted = uint8_t(pause02_mouse.posted & ~send);
    log("PAUSE01 edge=live_on synthetic_up=%s posted=%d k2_held=%x swap=%d", send == kja_pause02::L ? "L" : "R",
        int(ok != FALSE), unsigned(pause02_mouse.k2_held), int(swap));
}
// Once per KjaFrame (game thread), after host.paused/host.gui/control are current for this frame.
void pause02_tick() {
    __try {
        InterlockedExchange(&pause02_swap, pause02_io.swap() ? 1 : 0);
        const bool jka = control.requested && control.combat_mode == KJA_COMBAT_ACTION &&
                         fix13r_area_mode(); // Restore any owned Mouse Look lease in held/off areas
        const bool active = host.paused && jka;
        const bool policy = active && !host.gui && host.foreground;
        const bool fp = active && pause02_io.fp();
        InterlockedExchange(&pause02_fp, (fp && policy) ? 1 : 0);
        uint32_t* ml = pause02_io.mouselook();
        kja_pause02::Phys p = pause02_io.phys();
        uint32_t* latch = pause02_io.latch();
        if (active && policy && !fp && latch && *latch && !p.rotate_input()) p.other = pause02_io.other();
        const kja_pause02::Step s = pause02_episode.step(active, policy, fp && policy, latch, ml, p);
        if (s.edge != kja_pause02::Edge::None)
            pause02_log(kja_pause02::edge_name(s.edge), s, p, fp, ml);
        else if (s.repaired || s.ml_cleared || s.ml_restored || (jka && s.latch_changed))
            pause02_log("latch_change", s, p, fp, ml);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        pause02_fault("tick");
    }
}
// KjaMouse (DirectInput state): RMB st[13] is K2's only other RMB path; masked only in a FP pause.
bool pause02_mask_di_rmb() {
    return InterlockedCompareExchange(&pause02_fp, 0, 0) != 0;
}
