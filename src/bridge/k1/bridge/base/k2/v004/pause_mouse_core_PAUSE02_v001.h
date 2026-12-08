#pragma once
// Pure pause-time mouse policy. No engine access here; the bridge glue (pause_mouse_PAUSE02_v001.inl) resolves every
// pointer per frame and owns logging.
//
// RE evidence:
//  [C] g_RightMouseButtonDown 0x00A7FCBC is set by HandleClientRMouseDown 0x007B3810 and cleared by
//      HandleClientRMouseUp 0x007B3830 (input action 0x44 from the WM_RBUTTON* window messages through
//      CExoInput::HandleMouseMessage), and written by Left/RightLookabout (actions 0xDB/0xDC = LCtrl/RCtrl).
//  [C] CSWBehaviorCameraCombat::Control 0x008E3E60, CSWBehaviorCamera::Control 0x007DD950 and SetMouseYawInput
//      0x008E5480 rotate only while that latch (XOR the options+8 bit 1 "Mouse Look") is set; on set they store the
//      cursor and HideMouseForReasons(0x20), on clear they restore it.
//  [C] CClientExoAppInternal::HandleLMouseUp 0x007B3680 calls ActivateWorldClick when the GUI does not consume the
//      release. Forwarding an LMB UP while Live would therefore be a world click (move/attack/talk). LMB UPs keep
//      Only RMB UPs (latch + captured-control slot 9, no world action) are forwarded.
#include <cstdint>
namespace kja_pause02 {
constexpr uint8_t L = 1, R = 2, M = 4, X1 = 8, X2 = 16, ALL = 31;
enum class Kind : uint8_t { Other, Down, Up, Wheel };
struct Msg {
    Kind kind = Kind::Other;
    uint8_t button = 0;
};
inline uint8_t xbutton(uintptr_t wp) {
    const unsigned hi = unsigned((wp >> 16) & 0xffff);
    return hi == 1 ? X1 : hi == 2 ? X2 : 0;
}
inline Msg classify(unsigned m, uintptr_t wp) {
    switch (m) {
        case 0x201:
        case 0x203: return {Kind::Down, L};
        case 0x202: return {Kind::Up, L};
        case 0x204:
        case 0x206: return {Kind::Down, R};
        case 0x205: return {Kind::Up, R};
        case 0x207:
        case 0x209: return {Kind::Down, M};
        case 0x208: return {Kind::Up, M};
        case 0x20a:
        case 0x20e: return {Kind::Wheel, 0};
        case 0x20b:
        case 0x20d: return {Kind::Down, xbutton(wp)};
        case 0x20c: return {Kind::Up, xbutton(wp)};
        default: return {};
    }
}
// Window-message filter. k2_held = buttons whose DOWN K2 received and whose UP it has not.
struct Filter {
    uint8_t k2_held = 0, posted = 0;
    unsigned swallowed = 0, forwarded_ups = 0, orphan_l = 0, fp_masked = 0, synthetic = 0;
    // Buttons already down when the hook is installed were seen by K2 without us.
    void install(uint8_t physical) {
        k2_held = uint8_t(physical & ALL);
        posted = 0;
    }
    // Buttons are window-message identities (WM_L*/WM_R*). K2's own "swap buttons" option (CClientOptions+0x5C) makes
    // its WndProc turn 0x201..0x203 into 0x204..0x206 and back, so the latch button is then WM_LBUTTON and the
    // world-click button WM_RBUTTON.
    static uint8_t latch_button(bool swap) { return swap ? L : R; }
    static uint8_t click_button(bool swap) { return swap ? R : L; }
    // true = forward to K2. Live = mouse_mask_live; fp_mask = first-person pause (the latch button never reaches K2).
    bool on_message(unsigned m, uintptr_t wp, bool live, bool fp_mask, bool swap = false) {
        const Msg x = classify(m, wp);
        const uint8_t latch = latch_button(swap), click = click_button(swap);
        switch (x.kind) {
            case Kind::Other: return true;
            case Kind::Wheel:
                if (live) {
                    ++swallowed;
                    return false;
                }
                return true;
            case Kind::Down:
                if (live) {
                    ++swallowed;
                    return false;
                }
                if (fp_mask && x.button == latch) {
                    ++fp_masked;
                    return false;
                }
                k2_held = uint8_t(k2_held | x.button);
                return true;
            case Kind::Up: {
                const bool held = x.button && (k2_held & x.button) != 0;
                // Never strand K2's RMB latch: its UP always goes through. Other buttons only outside Live.
                if (held && (x.button == latch || !live)) {
                    k2_held = uint8_t(k2_held & ~x.button);
                    posted = uint8_t(posted & ~x.button);
                    if (live) ++forwarded_ups;
                    return true;
                }
                if (live) {
                    ++swallowed;
                    return false;
                }
                // A click-button UP whose DOWN was swallowed (pressed in Live, released in a pause/menu) would be an orphan
                // ActivateWorldClick. Keep it from K2; latch/MMB/X orphans stay vanilla.
                if (!held && x.button == click) {
                    ++orphan_l;
                    return false;
                }
                return true;
            }
        }
        return true;
    }
    // On a 0->1 edge of mouse_mask_live: the latch button K2 still holds but is physically up gets one synthetic UP.
    // Physical uses the same window-message identities (the glue applies SM_SWAPBUTTON).
    uint8_t edge(bool was_live, bool live, uint8_t physical, bool swap = false) {
        if (was_live || !live) return 0;
        const uint8_t send = uint8_t(k2_held & latch_button(swap) & ~physical & ~posted);
        posted = uint8_t(posted | send);
        if (send) ++synthetic;
        return send;
    }
};
struct Phys {
    bool l = false, r = false, m = false, x1 = false, x2 = false, lctrl = false, rctrl = false;
    // Left/RightLookabout (actions 0xDB/0xDC) can be rebound away from Ctrl, so a latch with such a key down may be a
    // legitimate hold. The glue fills it only when a 3P paused latch has no standard holder (it scans the keyboard).
    bool other = false;
    uint8_t buttons() const { return uint8_t((l ? L : 0) | (r ? R : 0) | (m ? M : 0) | (x1 ? X1 : 0) | (x2 ? X2 : 0)); }
    // Anything that can legitimately hold the latch: either physical button (system or K2 swap options), LCtrl, RCtrl.
    // Conservative: if any is down the latch is left to K2.
    bool rotate_input() const { return l || r || lctrl || rctrl; }
    bool any_holder() const { return rotate_input() || other; }
};
enum class Edge : uint8_t { None, Enter, Exit };
inline const char* edge_name(Edge e) {
    return e == Edge::Enter ? "enter" : e == Edge::Exit ? "exit" : "none";
}
struct Step {
    Edge edge = Edge::None;
    bool repaired = false, latch_changed = false, ml_cleared = false, ml_restored = false;
    uint32_t latch_before = 0, latch_after = 0;
    const char* reason = "none";
};
// Per-frame pause episode. Active = a JKA pause (raw client mask != 0, Live Combat requested, Action mode); policy =
// active and no menu/GUI barrier and the window has focus; fp = first-person pause holds.
struct Episode {
    bool active = false, have_last = false;
    uint32_t last_latch = 0;
    unsigned stuck = 0;         // L-b: consecutive 3P policy frames with the latch set and nothing physically down
    uint32_t* ml_ptr = nullptr; // Mouse Look word we cleared bit 1 in (CClientOptions+8); null = nothing to restore
    unsigned repairs = 0, clamps = 0, ml_clears = 0, ml_restores = 0;
    static constexpr unsigned stuck_frames = 2;
    // Restore our Mouse Look write. Writes only if the bit is still clear (a user change wins).
    bool restore() {
        if (!ml_ptr) return false;
        uint32_t* w = ml_ptr;
        ml_ptr = nullptr;
        if (!(*w & 2u)) {
            *w |= 2u;
            ++ml_restores;
            return true;
        }
        return false;
    }
    Step step(bool active_now, bool policy, bool fp, uint32_t* latch, uint32_t* mouselook, const Phys& p) {
        Step s{};
        if (active_now && !active)
            s.edge = Edge::Enter;
        else if (!active_now && active)
            s.edge = Edge::Exit;
        active = active_now;
        const uint32_t before = latch ? *latch : 0u;
        s.latch_before = before;
        s.latch_changed = have_last && before != last_latch;
        if (active_now && policy && latch && before) {
            // FP pause: no K2 rotation and no cursor lock at all (RMB is also kept from K2 by the filter).
            if (fp) {
                *latch = 0;
                s.repaired = true;
                s.reason = "fp_clamp";
                ++clamps;
            }
            // 3P pause: a latch with nothing physically holding it is stuck (a swallowed UP); K2's Control then
            // restores the cursor and releases hide reason 0x20 on its next tick.
            else if (s.edge == Edge::Enter && !p.rotate_input()) {
                *latch = 0;
                s.repaired = true;
                s.reason = "enter";
                ++repairs;
                stuck = 0;
            } else if (p.any_holder())
                stuck = 0;
            else if (++stuck >= stuck_frames) {
                *latch = 0;
                s.repaired = true;
                s.reason = "stuck";
                ++repairs;
                stuck = 0;
            }
        } else
            stuck = 0;
        if (active_now && policy) {
            if (mouselook && (*mouselook & 2u)) {
                if (ml_ptr && ml_ptr != mouselook) restore();
                ml_ptr = mouselook;
                *mouselook &= ~2u;
                s.ml_cleared = true;
                ++ml_clears;
            }
        } else if (ml_ptr)
            s.ml_restored = restore();
        s.latch_after = latch ? *latch : 0u;
        last_latch = s.latch_after;
        have_last = true;
        return s;
    }
};
}
