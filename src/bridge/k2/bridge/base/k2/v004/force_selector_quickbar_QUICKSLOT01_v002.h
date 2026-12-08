#pragma once
// The HUD03 native Force selector drawn as a mirrored quick-bar segment. Same native API, donors, Frame snapshot,
// Motion and fault containment as force_selector_native_HUD03_v002.h (which stays included and remains the [kja]
// force_selector_style=0 path); only the layout and the set of cloned controls change.
//   LBL_MOULDING3 clone (the quick bar's own dark panel + teal frame) | 3 BTN_ACTION0 frame clones of the quick slot's size
//   and pitch (previous | current | next) | 5 LBL_ACTION0 icon clones scrolling inside them | BTN_ACTIONUP0/DOWN0 clones
//   INSIDE the current slot where a multi-entry quick slot shows them | 3 LBL_ACTIONDESC clones: the Force key letter above
//   the current slot (same style as the 2-7 digits), the power name/cost and the refusal line above it.
// 20261009_* plus the live kja_bridge.log hold 11 HUD03 refusal lines, every one "layout/donor qualification refused
// (layout hidden screen=1920x1009)" (8) or "(... 1920x1080)" (3), and not one HUD03 ready line; two of those logs
// (20261006_173010, 20261009_032536) hold no HUD03 refusal or ready line at all. So wherever HUD03 reported, he saw the
// GL fallback. The quickbar layout here needs only the quick slot row and a free gap on its right; collect is shared
// with the GL fallback (same gap, same slot geometry), and the Force key letter gets its colour through K2's own
// text-colour setter.
#include "quickslot_native_QUICKSLOT01_v002.h"

namespace kja_hud03_qs {
using namespace kja_hud03_native;
inline constexpr unsigned MOULD = 0x1dec, BASE1 = 0x733c + 0x750;
enum : int {
    C_MOULD = 0,
    C_FRAME = 1,
    C_ICON = 4,
    C_UP = 9,
    C_DOWN = 10,
    C_KEY = 11,
    C_CAPTION = 12,
    C_REFUSAL = 13,
    C_COUNT = 14
};
struct State {
    Owned controls[C_COUNT]{};
    uint64_t style = 0;
    uint32_t epoch = 0;
    bool refused = false, fault = false;
    unsigned builds = 0, draws = 0;
    char why[128]{}, logged_why[128]{};
    char key[8] = "F";
    kja_qs01::ForceLayout layout{};
    uint32_t last_serial = 0;
    uint64_t arrow_at = 0;
    int arrow_dir = 0;
};
inline State st;
inline void dispose() {
    for (auto& c : st.controls) {
        const auto p = c.p;
        c.p = 0;
        if (p) {
            __try {
                reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(field<uintptr_t>(field<uintptr_t>(p, 0), 0))(p, 1);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                st.fault = true;
                note("HUD03 quickbar-style owned-control cleanup fault; disabled");
            }
        }
    }
    st.style = 0;
}
inline void hide() {
    if (!runtime.thread || GetCurrentThreadId() != runtime.thread) return;
    runtime.motion.ready = false;
    dispose();
}
// A loaded, registered root label of this panel (same rules as the HUD03b donors, its own offset).
inline const char* moulding_refusal(uintptr_t mi) {
    const auto p = mi + MOULD;
    const auto vt = field<uintptr_t>(p, 0);
    if (!(vt == 0x9878bc || (runtime.label_vt && vt == runtime.label_vt))) return "mould vtable";
    if (!kja_hud03::valid(field<Rect>(p, 4))) return "mould extent";
    if (field<uintptr_t>(p, 0x38) != mi) return "mould panel";
    if (!registered_donor(mi, p)) return "mould registration";
    if (field<uintptr_t>(p, 0x18)) return "mould parent";
    return nullptr;
}
inline kja_qs01::Rect qr(const Rect& r) {
    return {r.x, r.y, r.w, r.h};
}
inline Rect nr(const kja_qs01::Rect& r) {
    return {r.x, r.y, r.w, r.h};
}
// Live layout inputs (GUI pixels). Reads only; the native path calls it after donor qualification, the GL fallback
// inside its own SEH guard. Returns false (with why) when the panel is unusable.
struct Collected {
    kja_qs01::ForceInputs in{};
    kja_qs01::Rect blockers[96]{};
    int nb = 0;
    Rect screen{};
    const char* mould_why = nullptr;
};
inline bool collect(uintptr_t mi, Collected& c, char* why, size_t why_len) {
    const uintptr_t donors[5] = {mi + 0x733c, mi + 0x750c, mi + 0x76dc, mi + 0x78ac, mi + 0xa66c};
    c.mould_why = moulding_refusal(mi);
    api.panel_extent(mi, &c.screen);
    const float scale = api.gui_scale();
    const int font = api.font_height(donors[4] + 0xd8);
    if (!std::isfinite(scale) || scale <= 0 || scale > 8 || font < 1 || font > 128) {
        sprintf_s(why, why_len, "scale=%.3f font=%d", double(scale), font);
        return false;
    }
    // Visible bottom-row natives are blockers; the queue reservation counts even while hidden (combat shows it).
    const int n = field<int>(mi, 0x28);
    const auto list = field<uintptr_t>(mi, 0x24);
    if (n < 1 || n > 512 || !list) {
        sprintf_s(why, why_len, "control list n=%d", n);
        return false;
    }
    c.nb = 0;
    for (int i = 0; i < n && c.nb < 96; ++i) {
        const auto ctl = field<uintptr_t>(list, unsigned(i) * 4);
        if (!ctl || !(field<uint32_t>(ctl, 0x48) & 2)) continue;
        if (ctl >= mi + 0xa66c && ctl <= mi + 0xa7b4)
            continue; // ACTIONDESC/BG: text above the bar, never a row blocker
        c.blockers[c.nb++] = qr(field<Rect>(ctl, 4));
    }
    Rect queue{};
    for (int i = 0; i < 4; ++i) queue = kja_hud03::unite(queue, field<Rect>(mi + 0x5f2c + i * 0x148, 4));
    auto& in = c.in;
    in = {};
    in.screen = qr(c.screen);
    in.base0 = qr(field<Rect>(donors[0], 4));
    in.icon0 = qr(field<Rect>(donors[1], 4));
    in.up0 = qr(field<Rect>(donors[2], 4));
    in.down0 = qr(field<Rect>(donors[3], 4));
    in.base1 = (field<uintptr_t>(mi + BASE1, 0) == field<uintptr_t>(donors[0], 0)) ? qr(field<Rect>(mi + BASE1, 4))
                                                                                   : kja_qs01::Rect{};
    in.moulding = c.mould_why ? kja_qs01::Rect{} : qr(field<Rect>(mi + MOULD, 4));
    in.queue = qr(queue);
    in.blockers = c.blockers;
    in.blocker_count = c.nb;
    in.line = int(std::lround(font * scale));
    in.max_slots = 3;
    return true;
}
inline bool prepare(uintptr_t mi, const Frame& f, kja_qs01::ForceLayout& l) {
    dump_donors_once(mi);
    const uintptr_t donors[5] = {mi + 0x733c, mi + 0x750c, mi + 0x76dc, mi + 0x78ac, mi + 0xa66c};
    for (int i = 0; i < 5; ++i)
        if (!qualified(mi, donors[i], i == 4)) {
            sprintf_s(st.why, "donor%d %s", i, donor_refusal(mi, donors[i], i == 4));
            return false;
        }
    Collected c{}; // never copied: c.in.blockers points into c
    if (!collect(mi, c, st.why, sizeof(st.why))) return false;
    l = kja_qs01::force_layout(c.in);
    if (!l.shown) {
        sprintf_s(st.why, "quickbar layout %s screen=%dx%d slot=%dx%d blockers=%d", l.why, c.screen.w, c.screen.h,
                  c.in.base0.w, c.in.base0.h, c.nb);
        return false;
    }
    // Final guard: no visible native control under the panel (a mod control added after the scan, or the queue).
    for (int i = 0; i < c.nb; ++i)
        if (kja_qs01::overlaps(c.blockers[i], l.panel)) {
            sprintf_s(st.why, "overlap rect=%d,%d,%d,%d", c.blockers[i].x, c.blockers[i].y, c.blockers[i].w,
                      c.blockers[i].h);
            return false;
        }
    uint64_t key = style_key(mi, donors);
    if (!c.mould_why) key = hash_bytes(key, mi + MOULD + 0x74, 48);
    if (st.style == key && st.epoch == f.epoch) return true;
    dispose();
    if (st.fault) {
        strcpy_s(st.why, "fault");
        return false;
    }
    // Moulding (or, if a GUI mod removed it, a base-frame clone stretched over the panel), frames, icons, arrows,
    // labels.
    if (!c.mould_why)
        clone(st.controls[C_MOULD], mi + MOULD, true, nr(l.panel));
    else
        clone(st.controls[C_MOULD], donors[0], false, nr(l.panel));
    for (int i = 0; i < 3; ++i) clone(st.controls[C_FRAME + i], donors[0], false);
    for (int i = 0; i < 5; ++i) clone(st.controls[C_ICON + i], donors[1], false);
    clone(st.controls[C_UP], donors[2], false);
    clone(st.controls[C_DOWN], donors[3], false);
    clone(st.controls[C_KEY], donors[4], true, nr(l.key));
    clone(st.controls[C_CAPTION], donors[4], true, nr(l.caption));
    clone(st.controls[C_REFUSAL], donors[4], true, nr(l.refusal));
    if (st.controls[C_MOULD].label) set_text(st.controls[C_MOULD].p + 0xf0, "");
    {
        const auto p = st.controls[C_KEY].p;
        set_text(p + 0xf0, st.key);
        api.align(p + 0xf0, kja_qs01::ALIGN_CENTRE);
        kja_qs01_native::qapi.set_color(p + 0xf0, kja_qs01::palette.teal);
    } // same teal + centring as the 2-7 digits
    st.style = key;
    st.epoch = f.epoch;
    ++st.builds;
    note("HUD03 quickbar-style selector cloned: LBL_MOULDING3 panel, ACTION0 frames/icons/arrows, ACTIONDESC font");
    return true;
}
inline void render(uintptr_t mi, float dt, const Frame& f, const kja_qs01::ForceLayout& l, uint64_t now,
                   float key_alpha) {
    bool began = false;
    int pushed = 0;
    const float none[3] = {-1, -1, -1};
    Rect screen{};
    api.panel_extent(mi, &screen);
    // Arrow feedback: the up arrow lights for a step to the previous power, the down arrow for the next (K2's own
    // mapping).
    if (f.scroll_serial != st.last_serial) {
        st.last_serial = f.scroll_serial;
        if (f.steps) {
            st.arrow_dir = f.steps < 0 ? -1 : 1;
            st.arrow_at = now;
        }
    }
    const bool lit = st.arrow_at && now >= st.arrow_at && now - st.arrow_at < runtime.step_ms + 60;
    __try {
        api.begin();
        began = true;
        if (!api.push(screen.x, screen.y, screen.w, screen.h, none, 0, 1.f)) __leave;
        ++pushed;
        {
            const auto p = st.controls[C_MOULD].p;
            place(p, nr(l.panel));
            if (!st.controls[C_MOULD].label) alpha(p, .6f);
            draw_control(p, dt);
        }
        for (int i = 0; i < l.slots; ++i) {
            const auto p = st.controls[C_FRAME + i].p;
            const bool center = i == l.center;
            place(p, nr(l.slot[i]));
            enabled(p, center && f.castable);
            active(p, false);
            alpha(p, center ? (f.castable ? 1.f : .6f) : .45f);
            draw_control(p, dt);
        }
        const bool many = f.count > 1;
        for (int i = 0; i < 2; ++i) {
            const auto p = st.controls[i ? C_DOWN : C_UP].p;
            if (!many) continue; // like a single-entry quick slot: no arrows
            place(p, nr(i ? l.down : l.up));
            enabled(p, true);
            active(p, lit && st.arrow_dir == (i ? 1 : -1));
            alpha(p, lit && st.arrow_dir == (i ? 1 : -1) ? 1.f : .8f);
            draw_control(p, dt);
        }
        {
            const auto p = st.controls[C_KEY].p;
            place(p, nr(l.key));
            field<float>(p, 0xf0 + 0x28) = key_alpha;
            draw_control(p, dt);
        }
        for (int i = 0; i < 2; ++i) {
            const auto p = st.controls[i ? C_REFUSAL : C_CAPTION].p;
            place(p, nr(i ? l.refusal : l.caption));
            enabled(p, f.castable);
            set_text(p + 0xf0, i ? f.refusal : f.caption);
            draw_control(p, dt);
        }
        if (!api.push(l.clip.x, l.clip.y, l.clip.w, l.clip.h, none, 0, 1.f)) __leave;
        ++pushed;
        const float offset = f.count > 1 ? runtime.motion.value(now, runtime.step_ms) : 0.f;
        const int base = int(std::floor(-offset));
        for (int i = 0; i < 5; ++i) {
            const int relative = base + i - 2, index = kja_hud03::wrapped(int64_t(f.index) + relative, f.count);
            if (index < 0 || (f.count == 1 && relative != 0)) continue;
            if (l.slots == 1 && relative != 0 && std::fabs(float(relative) + offset) >= 1.f) continue;
            const auto p = st.controls[C_ICON + i].p;
            kja_hud03::resolve_icon(f.ids[index], runtime.read_icon, [p](const ResRef& r) { bind_icon(p, r); });
            const auto& c = l.slot[l.center];
            Rect r{c.x - l.clip.x + int(std::lround((float(relative) + offset) * float(l.pitch))) + l.icon_base.x,
                   c.y - l.clip.y + l.icon_base.y, l.icon_base.w, l.icon_base.h};
            place(p, r);
            const bool center = relative == 0;
            enabled(p, center && f.castable);
            active(p, center && f.castable);
            const bool flashing =
                center && f.ids[index] == f.cast_spell && f.cast_at && now >= f.cast_at && now - f.cast_at < 200;
            float a = center && (f.castable || flashing) ? 1.f : .35f;
            if (center && f.ids[index] == f.cast_spell) a *= kja_hud03::pulse(now, f.cast_at);
            alpha(p, a);
            draw_control(p, dt);
        }
        ++st.draws;
    } __finally {
        while (pushed > 0) {
            --pushed;
            api.pop();
        }
        if (began) api.end();
    }
}
// Same contract as kja_hud03_native::draw: game thread only, snapshot gate, refusal -> caller's GL fallback, fault ->
// disabled.
inline void draw(uintptr_t mi, float dt, float key_alpha) {
    if (!runtime.thread || GetCurrentThreadId() != runtime.thread) return;
    __try {
        Frame f{};
        if (!runtime.enabled || runtime.gl || st.fault || !runtime.snapshot || !runtime.read_icon ||
            !runtime.snapshot(f) || !f.ids || f.count <= 0 || f.count > 4096 || f.index < 0 || f.index >= f.count) {
            hide();
            return;
        }
        const uint64_t now = GetTickCount64();
        runtime.motion.observe_position(f.epoch, f.scroll_serial, f.scroll_position, true, now, runtime.step_ms);
        kja_qs01::ForceLayout l{};
        if (!prepare(mi, f, l)) {
            st.refused = true;
            if (strcmp(st.why, st.logged_why)) {
                char m[200];
                sprintf_s(m, "HUD03 quickbar-style selector refused (%s); GL bar fallback (quickbar palette)", st.why);
                note(m);
                strcpy_s(st.logged_why, st.why);
            }
            return;
        }
        if (st.refused || strcmp(st.logged_why, "ok")) {
            char m[200];
            sprintf_s(m, "HUD03 quickbar-style selector ready panel=%d,%d,%d,%d slots=%d pitch=%d", l.panel.x,
                      l.panel.y, l.panel.w, l.panel.h, l.slots, l.pitch);
            note(m);
            strcpy_s(st.logged_why, "ok");
        }
        st.refused = false;
        st.layout = l;
        render(mi, dt, f, l, now, key_alpha);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        st.fault = true;
        note("HUD03 quickbar-style selector fault; disabled (GL fallback)");
        dispose();
    }
}
} // namespace kja_hud03_qs
