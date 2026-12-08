#pragma once
#include "chargen_drag_core_CHARGEN07_v001.h"
#include "chargen_pivot_CHARGEN07B_v003.h"
#include "chargen_camera_CCCAM02_v002.h" // Creature-anchored pivot (replaces the camera-ray pivot)
// Included after the existing CHARGEN05 native owner in the bridge. Uses its exact-EXE/thread gate and KjaMouse's
// existing post-GetDeviceState callback. RE_CHARGEN07.md records every address and call shape. Two existing native GUI
// dispatch CALLs are redirected synchronously, with exact-byte rollback. No window messages, OS input injection, server
// fields, or model/UV changes.
namespace kja_chargen07_native {
namespace cg = kja_chargen5;
using kja_chargen07::Key;
inline kja_chargen07::Drag drag;
inline cg::Vec original{1, 0, 0};
inline uintptr_t baseline_creature = 0;
inline uint32_t baseline_actor = 0;
inline bool original_valid = false, disabled = false, installed = false, pending_gui_up = false;
inline cg::Vec original_position{};
inline kja_chargen07b::Vec preview_pivot{};
inline bool pivot_valid = false;
template <class T> inline T& at(uintptr_t p, unsigned n = 0) {
    return cg::at<T>(p, n);
}
inline bool registered(uintptr_t manager, uintptr_t p) {
    const int count = at<int>(manager, 0x8c);
    const auto list = at<uintptr_t>(manager, 0x88);
    if (!p || !list || count < 0 || count > 256) return false;
    for (int i = 0; i < count; ++i)
        if (at<uintptr_t>(list, unsigned(i) * 4) == p) return true;
    return false;
}
inline bool preview_panel(uintptr_t manager, uintptr_t p) {
    if (!registered(manager, p)) return false;
    const auto vt = at<uintptr_t>(p);
    return (vt == cg::va(0x9aa224) || vt == cg::va(cg::addr::portrait_vt)) && (at<uint32_t>(p, 0x48) & 0x40u) &&
           !(at<uint32_t>(p, 0x48) & 0x200u);
}
inline uintptr_t view_of(uintptr_t p) {
    if (at<uintptr_t>(p) == cg::va(cg::addr::portrait_vt)) return p + cg::panel::view;
    const int count = at<int>(p, cg::panel::control_count);
    const auto list = at<uintptr_t>(p, cg::panel::controls);
    if (!list || count < 1 || count > 128) return 0;
    uintptr_t view = 0;
    for (int i = 0; i < count; ++i) {
        const auto c = at<uintptr_t>(list, unsigned(i) * 4);
        if (c && at<uintptr_t>(c) == cg::va(0x9a3d34)) {
            if (view) return 0;
            view = c;
        }
    }
    return view;
}
inline bool identity(uintptr_t manager, const Key& key) {
    return key.valid() && preview_panel(manager, key.panel) &&
           at<uintptr_t>(key.panel, cg::panel::creature) == key.creature &&
           at<uintptr_t>(at<uintptr_t>(key.creature), 0x88) == cg::va(0x7ef240);
}
inline void turn(uintptr_t who, const cg::Vec& facing) {
    // CSWCCreature::SetOrientation(vector*) normalizes +30/+34/+38, updates its visualModel via vt+64 and sends the
    // normal orientation notification.
    reinterpret_cast<void(__thiscall*)(uintptr_t, const cg::Vec*)>(cg::va(0x7ef240))(who, &facing);
}
// 0076D200 saves creature +24/+28/+2c and restores it through vt+8c
// with one const float3* argument; 00906570 uses the same setter with zero.
inline void position(uintptr_t who, const cg::Vec& value) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, const cg::Vec*)>(at<uintptr_t>(at<uintptr_t>(who), 0x8c))(who,
                                                                                                            &value);
}
inline bool baseline_matches(uintptr_t who) {
    return who && who == baseline_creature && at<uint32_t>(who, 4) == baseline_actor &&
           at<uintptr_t>(at<uintptr_t>(who), 0x88) == cg::va(0x7ef240);
}
inline void restore_transform(uintptr_t who) {
    turn(who, original);
    if (pivot_valid) position(who, original_position);
}
inline bool restore_identity(uintptr_t manager, const Key& key) {
    // A registered panel may already be hidden at the first poll after exit.
    return key.valid() && registered(manager, key.panel) &&
           at<uintptr_t>(key.panel, cg::panel::creature) == key.creature && baseline_matches(key.creature);
}
inline bool capture_main_pivot(const Key& key) {
    const auto view = view_of(key.panel);
    const auto cam = view ? at<uintptr_t>(view, 0x78) : 0;
    if (!cam) return false;
    const auto vt = at<uintptr_t>(cam);
    cg::Vec pos{};
    cg::Quat q{};
    reinterpret_cast<cg::Vec*(__thiscall*)(uintptr_t, cg::Vec*)>(at<uintptr_t>(vt, 0x20))(cam, &pos);
    reinterpret_cast<cg::Quat*(__thiscall*)(uintptr_t, cg::Quat*)>(at<uintptr_t>(vt, 0x24))(cam, &q);
    // cg::Quat's legacy member names are xyzw; its native bytes are wxyz.
    pivot_valid =
        kja_chargen07b::camera_pivot({pos.x, pos.y, pos.z}, {q.x, q.y, q.z, q.w},
                                     {original_position.x, original_position.y, original_position.z}, preview_pivot);
    return pivot_valid;
}
inline bool capture_pivot(const Key& key) {
    // MainCharGen keeps h26e's own camera-ray behaviour.
    const auto controls = cg::controls_for(key.panel);
    if (at<uintptr_t>(key.panel) != cg::va(cg::addr::portrait_vt) || !controls || !controls->camera.requested ||
        cg::session.phase != cg::Phase::previewing || cg::session.original.identity.panel != key.panel ||
        cg::session.original.identity.generation != controls->generation)
        return capture_main_pivot(key);
    const bool body = cg::body_framed(key.panel);
    const kja_cccam02::V3 root{original_position.x, original_position.y, original_position.z};
    kja_cccam02::V3 pivot{};
    const char* source = cg::spin_anchor(key.creature, body, root, pivot);
    preview_pivot = {pivot.x, pivot.y, pivot.z};
    pivot_valid = kja_chargen07b::finite(preview_pivot);
    cg::notef("CCCAM02 pivot src=%s view=%s pivot=(%.4f,%.4f) root=(%.4f,%.4f)", source, body ? "body" : "head",
              pivot.x, pivot.y, root.x, root.y);
    return pivot_valid;
}
inline void restore_panel(uintptr_t p) {
    const auto key = drag.key();
    if (!key.valid() || key.panel != p) return;
    if (original_valid && at<uintptr_t>(p, cg::panel::creature) == key.creature && baseline_matches(key.creature))
        restore_transform(key.creature);
    original_valid = false;
    pivot_valid = false;
    // Keep ownership of a held press until UP; do not leak it to native UI.
    kja_chargen07::Input in;
    in.down = drag.captured();
    drag.step(in);
}
inline void disable() {
    __try {
        if (cg::on_thread()) restore_panel(drag.key().panel);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    disabled = true;
    original_valid = false;
    pivot_valid = false;
}
inline bool sample(uintptr_t manager, bool down, bool foreground, int wheel = 0, bool* wheel_handled = nullptr) {
    if (wheel_handled) *wheel_handled = false;
    if (!manager || disabled || !installed || !cg::on_thread()) return false;
    const int sx = at<int>(manager), sy = at<int>(manager, 4);
    const int modal_count = at<int>(manager, 0x98);
    const auto modal_list = at<uintptr_t>(manager, 0x94);
    if (modal_count < 0 || modal_count > 256 || (!modal_list && modal_count)) return false;
    const auto modal = modal_count ? at<uintptr_t>(modal_list, unsigned(modal_count - 1) * 4) : 0;
    uintptr_t hit_panel = 0, hit_control = 0;
    // The engine performs its own z-order/modal/visibility test. This read-only hit-test neither dispatches nor
    // synthesizes mouse events. hf6ai_h2: FUN_00411030 takes FIVE stack args (ret 0x14; every native caller pushes a
    // trailing 0). Declaring four left esp 4 bytes off after each call, so this function's epilogue restored the wrong
    // callee-saved registers and gui_down's manager (esi) came back 0 -> the click crash at swkotor2+0x131F2.
    reinterpret_cast<int(__thiscall*)(uintptr_t, int, int, uintptr_t*, uintptr_t*, int)>(cg::va(0x411030))(
        manager, sx, sy, &hit_panel, &hit_control, 0);
    uintptr_t p = preview_panel(manager, hit_panel) ? hit_panel : 0;
    const auto previous = drag.key();
    if (!p && identity(manager, previous) && previous.modal == modal) p = previous.panel;
    // A modal/axis change ends capture. A release outside the preview does not.
    Key key{};
    if (p) {
        key.panel = p;
        key.creature = at<uintptr_t>(p, cg::panel::creature);
        key.modal = modal;
        key.axis = cg::session.phase == cg::Phase::previewing && cg::session.original.identity.panel == p
                       ? cg::session.focus
                       : -1;
        if (!identity(manager, key)) key = {};
    }
    if (key != previous) {
        if (original_valid && restore_identity(manager, previous))
            restore_transform(previous.creature);
        else if (original_valid && key.valid() && baseline_matches(key.creature))
            restore_transform(key.creature);
        original_valid = false;
        pivot_valid = false;
        // A focus change keeps the same native baseline after the restore.
        if (key.valid()) {
            original = at<cg::Vec>(key.creature, 0x30);
            original_position = at<cg::Vec>(key.creature, 0x24);
            original_valid = std::isfinite(original.x) && std::isfinite(original.y) && std::isfinite(original.z) &&
                             original.x * original.x + original.y * original.y > .01f &&
                             kja_chargen07b::finite({original_position.x, original_position.y, original_position.z});
            baseline_creature = key.creature;
            baseline_actor = at<uint32_t>(key.creature, 4);
            if (!original_valid) key = {};
        }
    }
    kja_chargen07::Input in;
    in.key = key;
    in.down = down;
    in.foreground = foreground;
    if (key.valid()) {
        const auto view = view_of(p);
        if (!view) return false;
        kja_chargen07::Frame f;
        f.x = at<int>(p, 4);
        f.y = at<int>(p, 8);
        f.flags = at<uint32_t>(p, 0x48);
        f.render_w = at<int>(cg::va(0x9f42a4));
        f.render_h = at<int>(cg::va(0x9f42a8));
        f.manager_w = at<int16_t>(manager, 0x6c);
        f.manager_h = at<int16_t>(manager, 0x6e);
        const auto cursor = kja_chargen07::panel_cursor(f, sx, sy);
        in.x = cursor.x;
        in.y = cursor.y;
        in.max_jump = (std::max)(f.render_w, f.render_h) * 2;
        const auto rect = cg::rect_of(view);
        in.eligible = hit_panel == p && hit_control == view && rect.w > 0 && rect.h > 0 && in.x >= rect.x &&
                      in.x < rect.x + rect.w && in.y >= rect.y && in.y < rect.y + rect.h;
    }
    // Use the same exact native hit-test/modal/portrait identity as drag. Only PORTCUST_p owns this wheel; main chargen
    // and unrelated UI retain it.
    if (wheel && key.valid() && foreground && in.eligible && !down && !drag.captured() &&
        at<uintptr_t>(p) == cg::va(cg::addr::portrait_vt)) {
        auto c = cg::controls_for(p);
        if (c && cg::session.phase == cg::Phase::previewing && cg::session.original.identity.panel == p &&
            cg::session.original.identity.generation == c->generation &&
            cg::session.original.identity.creature == key.creature &&
            cg::session.original.identity.actor == at<uint32_t>(key.creature, cg::creature::actor) &&
            c->camera.requested && c->camera.view.wheel(wheel, true, true, false)) {
            c->camera.report = true;
            if (wheel_handled) *wheel_handled = true;
        }
    }
    // Refuse a fresh press if its camera cannot provide a qualified pivot. No orientation-only fallback and no silently
    // accumulated rejected deltas.
    if (in.eligible && down && !drag.captured() && original_valid && !pivot_valid && !capture_pivot(key))
        in.eligible = false;
    const auto step = drag.step(in);
    if (step.started)
        cg::notef("CHARGEN07 drag begin panel=%p creature=%p axis=%d", reinterpret_cast<void*>(key.panel),
                  reinterpret_cast<void*>(key.creature), key.axis);
    if (step.rotate && original_valid && pivot_valid && identity(manager, key) && baseline_matches(key.creature)) {
        const float a = step.yaw * .01745329251994329577f, c = std::cos(a), s = std::sin(a);
        const auto root = kja_chargen07b::root_for_yaw({original_position.x, original_position.y, original_position.z},
                                                       preview_pivot, step.yaw);
        turn(key.creature, {original.x * c - original.y * s, original.x * s + original.y * c, original.z});
        position(key.creature, {root.x, root.y, root.z});
    }
    if (step.ended) {
        const auto now = key.valid() ? at<cg::Vec>(key.creature, 0x24) : cg::Vec{};
        cg::notef("CHARGEN07 drag end yaw=%.1f root=(%.3f,%.3f) pivot=(%.3f,%.3f)", double(step.yaw), double(now.x),
                  double(now.y), double(preview_pivot.x), double(preview_pivot.y));
    } // Root/pivot for in-game verification
    return step.swallow;
}
inline void poll(uint8_t* mouse, bool foreground) {
    if (!mouse || !installed || disabled || !cg::on_thread()) return;
    const auto app = at<uintptr_t>(cg::va(0xa1b4a4));
    const auto client = app ? at<uintptr_t>(app, 4) : 0;
    const auto manager = client ? reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(cg::va(0x73fea0))(client) : 0;
    // Queued messages initiate GUI ownership. Physical UP also retires motion if a release occurs outside the window
    // and WM_LBUTTONUP is not delivered. Keep pending_gui_up until the eventual GUI release (or next fresh press) so
    // reconciliation cannot leak an unmatched release to a native button.
    const bool held = at<uint32_t>(cg::va(0xa7fcc0)) != 0 && (mouse[12] & 0x80u) != 0;
    int wheel = 0;
    memcpy(&wheel, mouse + 8, sizeof(wheel));
    bool wheel_handled = false;
    if (sample(manager, held, foreground, wheel, &wheel_handled)) mouse[12] = 0;
    if (wheel_handled) memset(mouse + 8, 0, sizeof(wheel));
}
inline int __fastcall gui_down(uintptr_t manager, void*, uint32_t click) {
    // hf6ai_h1: the left-down dispatch can reach here with a null GUI manager in the character creator; FUN_004131e0
    // writes this+0x1c first -> access violation. Ignore the press (0 = not handled).
    if (!manager) {
        static bool noted = false;
        if (!noted) {
            noted = true;
            cg::note("CHARGEN07 null GUI manager on left-down; press ignored");
        }
        pending_gui_up = false;
        return 0;
    }
    bool swallowed = false;
    if (!drag.captured()) pending_gui_up = false;
    __try {
        if (installed && cg::on_thread()) {
            if (drag.captured())
                swallowed = true; // duplicate/double-click while held
            else if (!disabled) {
                pending_gui_up = false;
                sample(manager, false, true);
                swallowed = sample(manager, true, true);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        disable();
        swallowed = drag.captured();
    }
    if (swallowed) {
        pending_gui_up = true;
        return 1;
    }
    return reinterpret_cast<int(__thiscall*)(uintptr_t, uint32_t)>(cg::va(0x4131e0))(manager, click);
}
inline int __fastcall gui_up(uintptr_t manager, void*) {
    if (!manager) {
        static bool noted = false;
        if (!noted) {
            noted = true;
            cg::note("CHARGEN07 null GUI manager on left-up; release ignored");
        }
        pending_gui_up = false;
        return 0;
    }
    bool swallowed = pending_gui_up;
    __try {
        if (installed) {
            if (!cg::on_thread() || disabled) {
                if (drag.captured()) {
                    kja_chargen07::Input in;
                    swallowed = drag.step(in).swallow || swallowed;
                }
            } else
                swallowed = sample(manager, false, true) || swallowed;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        disable();
        swallowed = drag.captured() || swallowed;
    }
    // Returning consumed here also prevents HandleLMouseUp's world-click fallback. No button ever received this
    // preview-origin press.
    if (swallowed) {
        pending_gui_up = false;
        return 1;
    }
    return reinterpret_cast<int(__thiscall*)(uintptr_t)>(cg::va(0x4132e0))(manager);
}
struct CallSite {
    uintptr_t address;
    unsigned char expected[5];
};
inline constexpr CallSite sites[] = {
    {0x7b3670, {0xe8, 0x6b, 0xfb, 0xc5, 0xff}}, // GUI manager left-down dispatch
    {0x7b37d8, {0xe8, 0x03, 0xfb, 0xc5, 0xff}}  // GUI manager left-up dispatch
};
inline bool write_call(const CallSite& site, uintptr_t target, bool restore) {
    const uintptr_t address = cg::va(site.address);
    unsigned char bytes[5];
    memcpy(bytes, site.expected, 5);
    if (!restore) {
        bytes[0] = 0xe8;
        const int32_t relative = int32_t(target - address - 5);
        memcpy(bytes + 1, &relative, 4);
    }
    DWORD protection = 0, ignored = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(address), 5, PAGE_EXECUTE_READWRITE, &protection)) return false;
    memcpy(reinterpret_cast<void*>(address), bytes, 5);
    const bool protected_again = VirtualProtect(reinterpret_cast<void*>(address), 5, protection, &ignored) != 0;
    return FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(address), 5) != 0 && protected_again;
}
inline bool install() {
    if (installed) return true;
    if (!cg::on_thread()) return false;
    __try {
        for (const auto& site : sites)
            if (memcmp(reinterpret_cast<const void*>(cg::va(site.address)), site.expected, 5)) {
                cg::note("CHARGEN07 GUI dispatch bytes differ; drag remains off");
                return false;
            }
        const uintptr_t targets[] = {uintptr_t(&gui_down), uintptr_t(&gui_up)};
        for (unsigned i = 0; i < 2; ++i)
            if (!write_call(sites[i], targets[i], false)) {
                bool restored = true;
                for (unsigned j = 0; j <= i; ++j) restored = write_call(sites[j], 0, true) && restored;
                cg::note(restored ? "CHARGEN07 GUI dispatch install rolled back"
                                  : "CHARGEN07 GUI dispatch rollback incomplete");
                disabled = true;
                return false;
            }
        cg::preview_drag_restore = &restore_panel;
        installed = true;
        cg::note("CHARGEN07 preview drag active; 0.5 degrees/pixel; GUI press/release consumed");
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        disable();
        return false;
    }
}
} // namespace kja_chargen07_native
