#pragma once
// (c008 wave A card A5, defect D5): fit K2's bottom HUD groups into the monitor work area while K2 runs in its own
// captioned window. Pure logic only (no Win32 call, no engine address is dereferenced here); hud_fit_HUD06_v001.inl
// feeds the window geometry in and provides the native Port.
//
// Problem: "window=windowed client=1920x1080 work_area=1920x1040 fit=none". K2's windowed mode puts the WINDOW at 0,0
// (CreateWindowRenderContextAndResources: AdjustWindowRect + SetWindowPos 0,0), so the 1080-row client starts below the
// ~31-row caption and its bottom 71 rows sit under the taskbar or off-screen. client_h - work_h (40) is therefore not
// enough: the shift is the number of client rows below the work-area bottom, measured from the client's real screen
// position. With the client at the top of the work area both are equal (40).
//
//  - Every CSWGuiControl keeps its screen-pixel extent at +4 (x,y,w,h); vtable slot 1 (+4) is SetExtent, which also
//    re-derives the borders and text rects (label 004199A0, button 00419ED0, toggle 0041A670, progress 0041B9E0) and
//    never moves child controls. CSWGuiPanel::Draw 0040EC90 and HitCheckMouse 0040EAE0 both read these extents, so a
//    native SetExtent moves the draw AND the mouse hit area (the quickbar stays clickable in pause).
//  - CSWGuiMainInterface ctor 00747210 binds the bottom row once: quickbar groups main+733C+i*750 (4 buttons each,
//    +0/+1D0/+3A0/+570, see DrawVisibleButtons 007414D0), party groups main+1F34+i*DE4 (i<4, the 4th at +48E0 binds
//    "*4" names, absent in stock mipc28x6_p), queue LBL_QUEUE0-3 +5F2C+k*148, LBL_COMBATBG2/3 +644C/+6594,
//    BTN_CLEARONE/CLEARONE2/CLEARALL +689C/+6A6C/+6C3C, LBL_MOULDING1/3 +1CA4/+1DEC, TB_PAUSE/TB_SOLO/TB_STEALTH/
//    BTN_SWAPWEAPONS +CB5C/+CE24/+D0EC/+D3B4, the portrait-targeting prompt button +1523C (4,398 252x96 in 800x600).
//  - Runtime writers of those extents [C]:
//      * SetSelfActionDescriptionText 0074CF00, every frame via Draw -> RefreshActionLists -> UpdateSelfAction-
//        Description: LBL_ACTIONDESC +A66C and LBL_ACTIONDESCBG +A7B4 get y = main+A8FC - text height. Main+A8FC is the
//        description bottom cached once by the ctor (0074900F) and read only there. HUD06 shifts that anchor, so K2's
//        own per-frame placement lands in the fitted space ("Anchored" entries are adopted, never rewritten).
//      * CSWGuiMainInterfaceChar::UpdateControlPositions 00745560 (party slide while main+56C4 > 0, called from Draw):
//        moves the group's 5 labels (+28+k*148), 2 bars (+690+k*16C) and BTN_CHAR (+BF8) rigidly so the first bar
//        reaches an absolute lerp of the stored endpoints. Absolute, unshifted -> "Rigid": re-shifted after the slide.
//      * CSWGuiMainInterfaceChar::DrawEffectStack 007457E0 uses the LBL_CHAR rect as its viewport and the effect labels
//        (+968/+AB0) in that local space: the effect labels are NOT shifted (they follow LBL_CHAR automatically).
//      * The target-action-menu clamp band main+1724 {x, y, w, h} (ctor 007485B6: arrow-margin x, LBL_MENUBG bottom,
//        width, TB_PAUSE.y - LBL_MENUBG bottom) is read by CSWGuiTargetActionMenu::SetTargetNameAndLayout to keep the
//        target menu between the top bar and the bottom row; HUD06 shortens its h (+1730) by the shift.
//  - Not touched: the reticle labels +56C8/+5810 (world-projected every frame), the target action menu panel (main+CC,
//    drawn by 00743280), the minimap, the top bar, the gamepad/popup panel (main+FFB8), the help panel.
#include <cstdint>
#include <initializer_list>
#include "window_core_WIN01_v001.h"

namespace kja_hud06 {
using kja_win01::Box;
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
}; // CSWGuiObject extent (+4..+0x10) == kja_hud03::Rect
static_assert(sizeof(Rect) == 16, "GUI extent is four ints");
inline bool same(const Rect& a, const Rect& b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}
inline bool valid(const Rect& r) {
    return r.w > 0 && r.h > 0 && r.w <= 16384 && r.h <= 16384 && r.x >= -16384 && r.x <= 16384 && r.y >= -16384 &&
           r.y <= 16384;
}
inline Rect up(Rect r, int s) {
    r.y -= s;
    return r;
}
// A control belongs to the bottom band when its centre is below the middle of the GUI (a GUI mod that moved a group to
// the top is left where the mod put it).
inline bool in_bottom_band(const Rect& r, int gui_h) {
    return valid(r) && gui_h > 0 && 2 * r.y + r.h > gui_h;
}

// window geometry -> fit -------------------------------------------------------------------------------------
struct Geometry {
    bool valid = false, windowed = false, iconic = false;
    long client_w = 0, client_h = 0, client_left = 0, client_top = 0; // client origin in screen coordinates
    Box monitor{}, work{};
};
struct Fit {
    bool on = false, hold = false;
    const char* reason = "off";
    long hidden = 0; // client rows below the work-area bottom (taskbar or off-screen)
    long naive = 0;  // client_h - work_h, logged for comparison with the card text
    int shift = 0;   // client pixels the bottom groups move up
};
inline Fit fit_for(const Geometry& g, int max_percent) {
    Fit f{};
    if (!g.valid) {
        f.reason = "unknown";
        f.hold = true;
        return f;
    }
    f.naive = g.client_h - g.work.h();
    if (g.iconic) {
        f.reason = "minimised";
        f.hold = true;
        return f;
    } // keep whatever is applied
    if (!g.windowed) {
        f.reason = "not_windowed";
        return f;
    } // K2 fullscreen or WIN01 borderless: never fit
    if (g.client_w <= 0 || g.client_h <= 0 || g.work.h() <= 0) {
        f.reason = "unknown";
        f.hold = true;
        return f;
    }
    f.hidden = g.client_top + g.client_h - g.work.b;
    if (f.hidden < 0) f.hidden = 0;
    if (f.hidden > g.client_h) f.hidden = g.client_h;
    if (!f.hidden) {
        f.reason = "fits";
        return f;
    }
    const long cap = g.client_h * long(max_percent < 1 ? 1 : max_percent > 50 ? 50 : max_percent) / 100;
    if (f.hidden > cap) {
        f.reason = "exceeds_cap";
        return f;
    } // window dragged mostly off-screen: leave the HUD
    f.on = true;
    f.shift = int(f.hidden);
    f.reason = "work_area";
    return f;
}
// Client pixels -> GUI pixels (K2's GUI manager size normally equals the client size in windowed mode). Round up so the
// last hidden row is cleared.
inline int gui_shift(int client_shift, long client_h, int gui_h) {
    if (client_shift <= 0 || client_h <= 0 || gui_h <= 0) return 0;
    return int((long long)client_shift * gui_h / client_h + (((long long)client_shift * gui_h) % client_h ? 1 : 0));
}

// allowlist ------------------------------------------------------------------------------------------------------
enum class Kind : uint8_t { Rigid = 0, Anchored = 1 };
struct Slot {
    uint32_t off = 0;
    Kind kind = Kind::Rigid;
    const char* group = "";
};
constexpr uint32_t OFF_DESC_ANCHOR = 0xa8fc, OFF_TARGET_CLAMP_H = 0x1730;
constexpr uint32_t ACTION_BASE = 0x733c, ACTION_STRIDE = 0x750, CHAR_BASE = 0x1f34, CHAR_STRIDE = 0xde4;
constexpr unsigned ACTION_GROUPS = 6, CHAR_GROUPS = 4, MAX_SLOTS = 80;
constexpr uint32_t ACTION_MEMBERS[4] = {0x0, 0x1d0, 0x3a0, 0x570};
constexpr uint32_t CHAR_MEMBERS[8] = {0x28, 0x170, 0x2b8, 0x400, 0x548, 0x690, 0x7fc, 0xbf8};
inline unsigned build_slots(Slot* out, unsigned cap) {
    unsigned n = 0;
    auto add = [&](uint32_t off, Kind k, const char* g) {
        if (n < cap) out[n++] = Slot{off, k, g};
    };
    for (unsigned i = 0; i < ACTION_GROUPS; ++i)
        for (auto m : ACTION_MEMBERS) add(ACTION_BASE + i * ACTION_STRIDE + m, Kind::Rigid, "quickbar");
    add(0x1ca4, Kind::Rigid, "moulding");
    add(0x1dec, Kind::Rigid, "moulding");
    for (unsigned i = 0; i < CHAR_GROUPS; ++i)
        for (auto m : CHAR_MEMBERS) add(CHAR_BASE + i * CHAR_STRIDE + m, Kind::Rigid, "portrait");
    for (unsigned k = 0; k < 4; ++k) add(0x5f2c + k * 0x148, Kind::Rigid, "queue");
    for (uint32_t off : {0x644cu, 0x6594u, 0x689cu, 0x6a6cu, 0x6c3cu}) add(off, Kind::Rigid, "queue");
    for (uint32_t off : {0xcb5cu, 0xce24u, 0xd0ecu, 0xd3b4u}) add(off, Kind::Rigid, "toggle");
    add(0x1523c, Kind::Rigid, "prompt");
    add(0xa66c, Kind::Anchored, "desc");
    add(0xa7b4, Kind::Anchored, "desc");
    return n;
}

// engine ---------------------------------------------------------------------------------------------------------
// Port = the only way the engine touches the interface (native in the bridge, synthetic in the offline tests).
struct Port {
    void* ctx = nullptr;
    bool (*read_rect)(void*, uintptr_t control, Rect*) = nullptr;        // control extent (+4)
    bool (*set_extent)(void*, uintptr_t control, const Rect&) = nullptr; // native SetExtent through vtable slot 1
    bool (*read_int)(void*, uintptr_t address, int*) = nullptr;
    bool (*write_int)(void*, uintptr_t address, int) = nullptr;
};
struct Entry {
    uintptr_t control = 0;
    Rect orig{}, written{};
    Kind kind = Kind::Rigid;
    bool live = false;
    const char* group = "";
    unsigned long long window_ms = 0;
    unsigned window_count = 0;
};
struct Stats {
    unsigned applies = 0, restores = 0, restored = 0, left = 0, replaced = 0, adopted = 0, rebaselines = 0, drops = 0,
             skipped = 0, refused = 0, fights = 0, released = 0, read_faults = 0;
};
// A Rigid entry that K2 re-places on more than FIGHT_LIMIT frames inside FIGHT_WINDOW_MS is released (left where K2
// puts it). The party slide (0.25 s, ~15 frames) stays far below the limit; only a per-frame absolute writer trips it.
constexpr unsigned FIGHT_LIMIT = 90;
constexpr unsigned long long FIGHT_WINDOW_MS = 4000;
constexpr int MIN_CLAMP_H = 64;
struct State {
    uintptr_t mi = 0;
    int gui_h = 0, shift = 0;
    unsigned n = 0;
    Entry e[MAX_SLOTS]{};
    bool anchor = false;
    int anchor_orig = 0, anchor_written = 0;
    bool clamp = false;
    int clamp_orig = 0, clamp_written = 0;
    unsigned last_skipped = 0, last_refused = 0, last_restored = 0, last_left = 0;
    uint32_t last_released_off = 0;
    // Latch of an apply that found nothing to move: not retried until the interface, its size or the shift changes.
    uintptr_t empty_mi = 0;
    int empty_gui_h = 0, empty_shift = 0;
    Stats st{};
};
inline bool active(const State& s) {
    return s.mi && s.shift > 0 && s.n > 0;
}
// Height cut for the HUD viewport of `mi` (HUD03 selector layout + the FP minimal HUD push): the fitted shift.
inline int extent_cut(const State& s, uintptr_t mi) {
    return active(s) && mi == s.mi ? s.shift : 0;
}
inline void clear(State& s) {
    const Stats keep = s.st;
    const uintptr_t em = s.empty_mi;
    const int eh = s.empty_gui_h, es = s.empty_shift;
    s = State{};
    s.st = keep;
    s.empty_mi = em;
    s.empty_gui_h = eh;
    s.empty_shift = es;
}
// Forget the interface without writing to it (it was destroyed, rebuilt or replaced).
inline void drop(State& s) {
    if (s.mi) {
        ++s.st.drops;
    }
    clear(s);
}
// Give back every value that is still ours; values K2 re-placed since are K2's and stay.
inline void restore(State& s, const Port& p, bool count = true) {
    unsigned restored = 0, left = 0;
    for (unsigned i = 0; i < s.n; ++i) {
        Entry& x = s.e[i];
        if (!x.live) continue;
        Rect c{};
        if (p.read_rect(p.ctx, x.control, &c) && same(c, x.written) && p.set_extent(p.ctx, x.control, x.orig))
            ++restored;
        else
            ++left;
    }
    int v = 0;
    if (s.anchor && p.read_int(p.ctx, s.mi + OFF_DESC_ANCHOR, &v) && v == s.anchor_written)
        p.write_int(p.ctx, s.mi + OFF_DESC_ANCHOR, s.anchor_orig);
    if (s.clamp && p.read_int(p.ctx, s.mi + OFF_TARGET_CLAMP_H, &v) && v == s.clamp_written)
        p.write_int(p.ctx, s.mi + OFF_TARGET_CLAMP_H, s.clamp_orig);
    if (count) {
        ++s.st.restores;
        s.st.restored += restored;
        s.st.left += left;
    }
    clear(s);
    s.last_restored = restored;
    s.last_left = left;
}
inline bool apply(State& s, const Port& p, uintptr_t mi, int gui_h, int shift) {
    clear(s);
    s.empty_mi = 0;
    Slot slots[MAX_SLOTS];
    const unsigned count = build_slots(slots, MAX_SLOTS);
    unsigned skipped = 0, refused = 0;
    s.mi = mi;
    s.gui_h = gui_h;
    s.shift = shift;
    for (unsigned i = 0; i < count; ++i) {
        const uintptr_t c = mi + slots[i].off;
        Rect r{};
        // Unbound (zero extent), top-of-screen (GUI mod) or would-leave-the-screen controls are left alone.
        if (!p.read_rect(p.ctx, c, &r)) {
            ++s.st.read_faults;
            ++skipped;
            continue;
        }
        if (!in_bottom_band(r, gui_h) || r.y - shift < 0) {
            ++skipped;
            continue;
        }
        Entry& x = s.e[s.n];
        x = Entry{};
        x.control = c;
        x.kind = slots[i].kind;
        x.group = slots[i].group;
        x.orig = r;
        x.written = up(r, shift);
        if (!p.set_extent(p.ctx, c, x.written)) {
            ++refused;
            continue;
        } // foreign SetExtent class: never call it
        x.live = true;
        ++s.n;
    }
    int v = 0;
    if (p.read_int(p.ctx, mi + OFF_DESC_ANCHOR, &v) && v - shift > 0 && v <= gui_h &&
        p.write_int(p.ctx, mi + OFF_DESC_ANCHOR, v - shift)) {
        s.anchor = true;
        s.anchor_orig = v;
        s.anchor_written = v - shift;
    }
    if (p.read_int(p.ctx, mi + OFF_TARGET_CLAMP_H, &v) && v - shift >= MIN_CLAMP_H && v <= gui_h &&
        p.write_int(p.ctx, mi + OFF_TARGET_CLAMP_H, v - shift)) {
        s.clamp = true;
        s.clamp_orig = v;
        s.clamp_written = v - shift;
    }
    s.st.skipped += skipped;
    s.st.refused += refused;
    s.last_skipped = skipped;
    s.last_refused = refused;
    if (!s.n) {
        restore(s, p, false);
        s.empty_mi = mi;
        s.empty_gui_h = gui_h;
        s.empty_shift = shift; // nothing to fit
        s.last_skipped = skipped;
        s.last_refused = refused;
        return false;
    }
    ++s.st.applies;
    return true;
}
enum class Reconcile : uint8_t { Ok = 0, Dropped = 1, Rebaseline = 2 };
inline unsigned rigid_still_ours(const State& s, const Port& p) {
    unsigned n = 0;
    for (unsigned i = 0; i < s.n; ++i) {
        const Entry& x = s.e[i];
        Rect c{};
        if (x.live && x.kind == Kind::Rigid && p.read_rect(p.ctx, x.control, &c) && same(c, x.written)) ++n;
    }
    return n;
}
inline unsigned rigid_live(const State& s) {
    unsigned n = 0;
    for (unsigned i = 0; i < s.n; ++i)
        if (s.e[i].live && s.e[i].kind == Kind::Rigid) ++n;
    return n;
}
// Anchor changed under us. A rebuilt interface (RebuildPanelsForVideoMode 007CFCA0, or a new one at the same address)
// has its whole bottom row back at the layout values: forget it. If most Rigid entries are still ours, something else
// wrote the anchor: give everything back and fit again from the new values (never a double shift).
inline Reconcile anchor_changed(State& s, const Port& p) {
    ++s.st.rebaselines;
    // restore writes an anchor back only while it still holds our value, so the foreign value is kept.
    if (rigid_still_ours(s, p) * 2 > rigid_live(s)) {
        restore(s, p);
        return Reconcile::Rebaseline;
    }
    drop(s);
    return Reconcile::Dropped;
}
inline Reconcile reconcile(State& s, const Port& p, unsigned long long now_ms) {
    int v = 0;
    if (s.anchor) {
        if (!p.read_int(p.ctx, s.mi + OFF_DESC_ANCHOR, &v)) {
            ++s.st.read_faults;
            drop(s);
            return Reconcile::Dropped;
        }
        if (v != s.anchor_written) return anchor_changed(s, p);
    }
    if (s.clamp) {
        if (!p.read_int(p.ctx, s.mi + OFF_TARGET_CLAMP_H, &v)) {
            ++s.st.read_faults;
            drop(s);
            return Reconcile::Dropped;
        }
        if (v != s.clamp_written) return anchor_changed(s, p);
    }
    for (unsigned i = 0; i < s.n; ++i) {
        Entry& x = s.e[i];
        if (!x.live) continue;
        Rect c{};
        if (!p.read_rect(p.ctx, x.control, &c)) {
            ++s.st.read_faults;
            drop(s);
            return Reconcile::Dropped;
        }
        if (same(c, x.written)) continue;
        if (x.kind == Kind::Anchored) {
            x.written = c;
            x.orig = up(c, -s.shift);
            ++s.st.adopted;
            continue;
        } // K2 placed it from our anchor
        // Rigid: K2 re-placed it from its own unshifted source (party slide); fit the new value.
        if (!x.window_ms || now_ms - x.window_ms > FIGHT_WINDOW_MS) {
            x.window_ms = now_ms;
            x.window_count = 0;
        }
        if (++x.window_count > FIGHT_LIMIT) {
            x.live = false;
            ++s.st.fights;
            ++s.st.released;
            s.last_released_off = uint32_t(x.control - s.mi);
            continue;
        }
        if (!in_bottom_band(c, s.gui_h) || c.y - s.shift < 0) {
            x.live = false;
            ++s.st.released;
            s.last_released_off = uint32_t(x.control - s.mi);
            continue;
        }
        x.orig = c;
        x.written = up(c, s.shift);
        if (p.set_extent(p.ctx, x.control, x.written))
            ++s.st.replaced;
        else {
            x.live = false;
            ++s.st.refused;
        }
    }
    return Reconcile::Ok;
}
// Events of one step, for the adapter's log lines.
enum : unsigned {
    EV_NONE = 0,
    EV_APPLIED = 1,
    EV_RESTORED = 2,
    EV_DROPPED = 4,
    EV_REBASELINE = 8,
    EV_RELEASED = 16,
    EV_EMPTY = 32
};
// One frame. Mi==0 (load screen, main menu) keeps the state untouched: the interface may come back unchanged.
inline unsigned step(State& s, const Port& p, uintptr_t mi, int gui_h, int desired, unsigned long long now_ms) {
    unsigned ev = EV_NONE;
    if (!mi) return ev;
    if (s.mi && (s.mi != mi || s.gui_h != gui_h)) {
        drop(s);
        ev |= EV_DROPPED;
    } // replaced, or rebuilt for a new video mode
    if (s.mi) {
        const unsigned released = s.st.released;
        const Reconcile r = reconcile(s, p, now_ms);
        if (r == Reconcile::Dropped)
            ev |= EV_DROPPED;
        else if (r == Reconcile::Rebaseline)
            ev |= EV_REBASELINE;
        if (s.st.released != released) ev |= EV_RELEASED;
    }
    if (s.mi && desired != s.shift) {
        restore(s, p);
        ev |= EV_RESTORED;
    }
    if (!s.mi && desired > 0 && !(s.empty_mi == mi && s.empty_gui_h == gui_h && s.empty_shift == desired)) {
        if (apply(s, p, mi, gui_h, desired))
            ev |= EV_APPLIED;
        else
            ev |= EV_EMPTY;
    }
    if (desired <= 0) s.empty_mi = 0;
    return ev;
}
} // namespace kja_hud06
