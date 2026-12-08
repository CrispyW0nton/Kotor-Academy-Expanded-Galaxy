#pragma once
// Retail adapter for quickslot_core_QUICKSLOT01_v002.h. Included after force_selector_native_HUD03_v002.h (it reuses
// HUD03's qualified native GUI API: allocator, label clone, text, alignment, viewport push/pop, per-control draw). No
// detour, no .text write, no GUI resource or control-list write.
//  - a quick-slot key calls CSWGuiMainInterface::OnActionButtonClicked 0x007516B0 with slot g's own ICON control
//    (main+0x733C+g*0x750+0x1D0), i.e. exactly what K2's event 0x27 (mouse click) handler receives. K2 then runs its
//    own ExecuteSelfAction 0x00751750: selection, eligibility, cost, target check, failure text, queueing (also while
//    paused), pulse and sound are all K2's. With K2's AlternateActions modifier held ([0xA7FCC4] != 0) the key instead
//    calls SelectNextSelfAction 0x00752450(group), exactly what K2's own hotkey does in that state ([kja]
//    quickslot_alt_cycles).
//  - the digits are bridge-owned CSWGuiLabel clones of LBL_ACTIONDESC (main+0xA66C; K2's HUD font), drawn after the
//    native HUD in the main-interface Render pass. They are never registered with a panel, never hit-tested, and freed
//    on hide. Their colour is set through K2's own text-colour setter 0x00417140.
// Every engine read is frame-local and SEH-guarded; a fault disables the part that faulted (keys or labels) and logs
// once.
#include "quickslot_core_QUICKSLOT01_v002.h"
#include "quick_consumables_K1PLAYFIX01_v001.h"
#include <windows.h>
#include <cstdio>

namespace kja_qs01_native {
using kja_hud03_native::field;
constexpr uint32_t ACTION_BASE = 0x733c, ACTION_STRIDE = 0x750, ICON = 0x1d0, UP = 0x3a0, DOWN = 0x570;
constexpr uint32_t LISTS = 0x78, LIST_STRIDE = 0xc, SELECTED = 0x1c7c, ENTRY_SIZE = 0x3c, ENTRY_ID = 8,
                   ENTRY_FLAGS = 0x30;
constexpr uint32_t CTL_ENABLED = 0x50, CTL_GROUP = 0x5c, CTL_FLAGS = 0x48, MOULDING3 = 0x1dec, ACTIONDESC = 0xa66c;
constexpr uint32_t TEXT_PARAMS = 0xf0,
                   TEXT_ALPHA = 0x28; // CSWGuiLabel: CSWGuiText at +0xD8, its CSWGuiTextParams at +0x18 (0x004171A0)
constexpr uintptr_t G_ALT_MODIFIER = 0x00a7fcc4, G_POPUP_OPEN = 0x00a7ead6, G_CONSOLE_OPEN = 0x00a1b4e8;
struct Api {
    void(__thiscall* clicked)(uintptr_t, uintptr_t) =
        reinterpret_cast<decltype(clicked)>(0x007516b0); // OnActionButtonClicked, ret 4
    void(__thiscall* select_next)(uintptr_t, int) =
        reinterpret_cast<decltype(select_next)>(0x00752450); // SelectNextSelfAction, ret 4
    void(__thiscall* set_color)(uintptr_t, const float*) =
        reinterpret_cast<decltype(set_color)>(0x00417140); // text params colour, ret 4
    uintptr_t alt_modifier = G_ALT_MODIFIER, popup_open = G_POPUP_OPEN,
              console_open = G_CONSOLE_OPEN; // tests point these at fakes
};
inline Api qapi;
struct Stats {
    unsigned dispatched = 0, cycled = 0, empty = 0, disabled = 0, mismatch = 0, single = 0, faults = 0, label_draws = 0,
             label_builds = 0, label_faults = 0;
};
inline Stats stats;
inline void (*report)(const char*) = nullptr;
inline void note(const char* s) {
    if (report) report(s);
}

// native flags --------------------------------------------------------------------------------------------------
inline bool popup_open() {
    __try {
        return *reinterpret_cast<const uint8_t*>(qapi.popup_open) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return true;
    }
}
inline bool console_open() {
    __try {
        return *reinterpret_cast<const uint32_t*>(qapi.console_open) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return true;
    }
}
// [0xA7FCC4]: the pressed state of K2's AlternateActions keys (events 221/222). Ok=false on an unreadable flag.
inline bool alt_held(bool& ok) {
    __try {
        ok = true;
        return *reinterpret_cast<const int*>(qapi.alt_modifier) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        return false;
    }
}

// slot read + dispatch ------------------------------------------------------------------------------------------
struct SlotView {
    kja_qs01::Slot slot;
    kja_qs01::Entry entries[64];
    int total = 0;
};
inline uintptr_t group(uintptr_t mi, int g) {
    return mi + ACTION_BASE + uint32_t(g) * ACTION_STRIDE;
}
inline bool read_slot(uintptr_t mi, int g, SlotView& v) {
    v = SlotView{};
    __try {
        const auto icon = group(mi, g) + ICON;
        v.slot.group_id = field<int>(icon, CTL_GROUP);
        v.slot.icon_enabled = field<int>(icon, CTL_ENABLED) != 0;
        const int count = field<int>(mi, LISTS + uint32_t(g) * LIST_STRIDE + 4);
        const auto data = field<uintptr_t>(mi, LISTS + uint32_t(g) * LIST_STRIDE);
        v.total = count;
        v.slot.selected = field<uint32_t>(mi, SELECTED + uint32_t(g) * 4);
        if (count < 0 || count > 4096) return false;
        const int n = std::min(count, 64);
        for (int i = 0; i < n && data; ++i) {
            v.entries[i].id = field<uint32_t>(data, uint32_t(i) * ENTRY_SIZE + ENTRY_ID);
            v.entries[i].flags = field<uint32_t>(data, uint32_t(i) * ENTRY_SIZE + ENTRY_FLAGS);
        }
        v.slot.count = data ? n : 0;
        v.slot.entries = v.entries;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct Fire {
    kja_qs01::Op op = kja_qs01::Op::click;
    kja_qs01::Pick pick = kja_qs01::Pick::empty;
    bool ok = false, fault = false, alt = false, alt_ok = true;
    int count = 0, index = -1, next = -1;
    uint32_t selected = 0, entry = 0, selected_after = 0;
};
// click: exactly the mouse click, OnActionButtonClicked(main, icon control of group g), refused before the call when
// the slot is empty, the icon is disabled (the handler's own gate) or the control does not carry group g (a GUI mod
// re-bound the slot). Cycle (AlternateActions held and quickslot_alt_cycles=1): SelectNextSelfAction(main, g), refused
// for a foreign/empty slot and a no-op for a single entry (as natively).
inline Fire fire(uintptr_t mi, int g, bool alt_cycles) {
    Fire r{};
    SlotView v;
    if (!mi || g < 0 || g >= kja_qs01::SLOTS || !read_slot(mi, g, v)) {
        r.fault = true;
        ++stats.faults;
        return r;
    }
    r.count = v.total;
    r.selected = v.slot.selected;
    r.index = kja_qs01::entry_index(v.slot);
    if (r.index >= 0) r.entry = v.entries[r.index].id;
    r.alt = alt_held(r.alt_ok);
    r.op = kja_qs01::op_for(r.alt, alt_cycles);
    if (r.op == kja_qs01::Op::cycle) {
        r.pick = kja_qs01::pick_cycle(v.slot, g);
        r.next = kja_qs01::next_index(v.slot);
        switch (r.pick) {
            case kja_qs01::Pick::empty: ++stats.empty; return r;
            case kja_qs01::Pick::single: ++stats.single; return r;
            case kja_qs01::Pick::mismatch: ++stats.mismatch; return r;
            default: break;
        }
        __try {
            qapi.select_next(mi, g);
            r.ok = true;
            ++stats.cycled;
            r.selected_after = field<uint32_t>(mi, SELECTED + uint32_t(g) * 4);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            r.fault = true;
            ++stats.faults;
        }
        return r;
    }
    r.pick = kja_qs01::pick(v.slot, g);
    switch (r.pick) {
        case kja_qs01::Pick::empty: ++stats.empty; return r;
        case kja_qs01::Pick::disabled: ++stats.disabled; return r;
        case kja_qs01::Pick::mismatch: ++stats.mismatch; return r;
        default: break;
    }
    __try {
        qapi.clicked(mi, group(mi, g) + ICON);
        kja_playfix_quick::finish(mi);
        r.ok = true;
        ++stats.dispatched;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        r.fault = true;
        ++stats.faults;
    }
    return r;
}

// digit labels --------------------------------------------------------------------------------------------------
struct Labels {
    bool enabled = true, fault = false;
    int alpha_pct = 55;
    unsigned flash_ms = 220;
    DWORD thread = 0;
    kja_hud03_native::Owned digit[kja_qs01::SLOTS]{};
    uint64_t style = 0;
    uintptr_t built_mi = 0;
    uint64_t fired_at[kja_qs01::SLOTS]{};
    bool empty[kja_qs01::SLOTS]{};
    unsigned bound = 0x3f;      // digits only for keys the bridge actually claims (a user remap keeps K2's key)
    uintptr_t desc_stub_vt = 0; // HUD02's suppressed-label vtable: a stubbed LBL_ACTIONDESC is not on screen in 3P Live
    bool desc_forced = false;   // first-person minimal HUD draws LBL_ACTIONDESC through the stub (HUD04)
    unsigned desc_yields = 0;   // frames in which a shown K2 description hid at least one digit
    float rgb[3] = {kja_qs01::palette.teal[0], kja_qs01::palette.teal[1], kja_qs01::palette.teal[2]};
};
inline Labels labels;
inline void labels_dispose() {
    for (auto& c : labels.digit) {
        const auto p = c.p;
        c.p = 0;
        if (p) {
            __try {
                reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(field<uintptr_t>(field<uintptr_t>(p, 0), 0))(p, 1);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                labels.fault = true;
                ++stats.label_faults;
                note("QUICKSLOT01 label cleanup fault; labels disabled");
            }
        }
    }
    labels.style = 0;
    labels.built_mi = 0;
}
inline void labels_hide() {
    if (!labels.thread || GetCurrentThreadId() != labels.thread) return;
    labels_dispose();
}
inline bool labels_prepare(uintptr_t mi) {
    using namespace kja_hud03_native;
    const auto donor = mi + ACTIONDESC;
    if (!qualified(mi, donor, true)) return false;
    uint64_t key = hash_bytes(1469598103934665603ull, donor + TEXT_PARAMS + 0xc, 16);
    key = hash_bytes(key, donor + TEXT_PARAMS + 0x3c, 16);
    if (labels.style == key && labels.built_mi == mi) return true;
    labels_dispose();
    if (labels.fault) return false;
    for (int s = 0; s < kja_qs01::SLOTS; ++s) {
        const Rect r = field<Rect>(donor, 4);
        clone(labels.digit[s], donor, true, Rect{r.x, r.y, std::max(1, r.w), std::max(1, r.h)});
        const auto p = labels.digit[s].p;
        const char d[2] = {kja_qs01::digit_for_slot(s), 0};
        set_text(p + TEXT_PARAMS, d);
        api.align(p + TEXT_PARAMS, kja_qs01::ALIGN_CENTRE); // 18 = centre/centre
        qapi.set_color(p + TEXT_PARAMS,
                       labels.rgb); // K2's own setter: default + current RGB + the attached glyph string
    }
    labels.style = key;
    labels.built_mi = mi;
    ++stats.label_builds;
    note("QUICKSLOT01 digit labels cloned from LBL_ACTIONDESC (K2 HUD font, teal via 0x00417140, ALIGNMENT 18)");
    return true;
}
// LBL_ACTIONDESC as the digits see it this frame (SEH: called inside labels_frame's guard).
inline kja_qs01::Desc read_desc(uintptr_t mi) {
    kja_qs01::Desc d{};
    const auto desc = mi + ACTIONDESC;
    d.drawn = labels.desc_forced || !labels.desc_stub_vt || field<uintptr_t>(desc, 0) != labels.desc_stub_vt;
    d.visible = (field<uint32_t>(desc, CTL_FLAGS) & 2) != 0;
    d.alpha = field<float>(desc, TEXT_PARAMS + TEXT_ALPHA);
    // CSWGuiTextParams starts with its CExoString {char*, length} (0x00416960 ctor, 0x00416E30 SetText ->
    // CExoString::Assign).
    const auto text = field<const char*>(desc, TEXT_PARAMS);
    d.has_text = text && text[0] != 0;
    d.extent = field<kja_qs01::Rect>(desc, 4);
    return d;
}
// Drawn after the native main-interface Render, inside K2's own GUI projection/viewport sequence (as HUD03).
inline void labels_draw(uintptr_t mi, float dt, uint64_t now) {
    using namespace kja_hud03_native;
    if (!labels.enabled || labels.fault || !labels.thread || GetCurrentThreadId() != labels.thread) return;
    bool began = false;
    int pushed = 0;
    const float clear[3] = {-1, -1, -1};
    __try {
        if (!labels_prepare(mi)) return;
        Rect screen{};
        api.panel_extent(mi, &screen);
        kja_qs01::Rect base[kja_qs01::SLOTS];
        for (int s = 0; s < kja_qs01::SLOTS; ++s) {
            const auto g = group(mi, s);
            base[s] = (field<uint32_t>(g, CTL_FLAGS) & 2) ? field<kja_qs01::Rect>(g, 4) : kja_qs01::Rect{};
        }
        const auto mould = (field<uint32_t>(mi + MOULDING3, CTL_FLAGS) & 2) ? field<kja_qs01::Rect>(mi + MOULDING3, 4)
                                                                            : kja_qs01::Rect{};
        const float scale = api.gui_scale();
        const int font = api.font_height(mi + ACTIONDESC + 0xd8);
        const int line = int(std::lround(float(font) * (std::isfinite(scale) && scale > 0 && scale < 8 ? scale : 1.f)));
        auto l = kja_qs01::label_layout({screen.x, screen.y, screen.w, screen.h}, base, mould, line);
        const auto desc = read_desc(mi);
        if (kja_qs01::desc_shows(desc)) {
            const auto before = l;
            kja_qs01::yield_to(l, desc.extent);
            for (int s = 0; s < kja_qs01::SLOTS; ++s)
                if (before.slot_ok[s] != l.slot_ok[s]) {
                    ++labels.desc_yields;
                    break;
                }
        }
        if (!l.shown) return;
        api.begin();
        began = true;
        if (!api.push(screen.x, screen.y, screen.w, screen.h, clear, 0, 1.f)) __leave;
        ++pushed;
        for (int s = 0; s < kja_qs01::SLOTS; ++s) {
            if (!l.slot_ok[s] || !(labels.bound & (1u << s))) continue;
            const auto p = labels.digit[s].p;
            const auto& r = l.digit[s];
            place(p, Rect{r.x, r.y, r.w, r.h});
            field<float>(p, TEXT_PARAMS + TEXT_ALPHA) =
                kja_qs01::digit_alpha(labels.alpha_pct, labels.empty[s], labels.fired_at[s], now, labels.flash_ms);
            draw_control(p, dt);
        }
        ++stats.label_draws;
    } __finally {
        while (pushed > 0) {
            --pushed;
            api.pop();
        }
        if (began) api.end();
    }
}
inline void labels_frame(uintptr_t mi, float dt, uint64_t now) {
    __try {
        labels_draw(mi, dt, now);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        labels.fault = true;
        ++stats.label_faults;
        note("QUICKSLOT01 label draw fault; labels disabled (keys unaffected)");
        labels_dispose();
    }
}
} // namespace kja_qs01_native
