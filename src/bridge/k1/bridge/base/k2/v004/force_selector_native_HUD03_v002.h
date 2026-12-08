#pragma once
#include <windows.h>
#include <cstdio>
#include "force_selector_core_HUD03_v002.h"

namespace kja_hud03_native {
using kja_hud03::Rect;
using kja_hud03::ResRef;
using kja_hud03::Layout;
static_assert(sizeof(uintptr_t) == 4, "HUD03 native ABI requires x86");
template <class T> inline T& field(uintptr_t p, unsigned off) {
    return *reinterpret_cast<T*>(p + off);
}
struct Exo {
    const char* p;
    uint32_t n;
};
struct Frame {
    const uint32_t* ids = nullptr;
    int count = 0, index = 0;
    uint32_t epoch = 0, scroll_serial = 0;
    int steps = 0;
    int64_t scroll_position = 0;
    uint64_t cast_at = 0;
    uint32_t cast_spell = ~0u;
    bool castable = false;
    char caption[320]{}, refusal[192]{};
};
// Function-pointer seam permits offline lifetime/ABI/fault tests of this exact implementation. Retail uses only its
// native allocator, constructors and APIs.
struct Api {
    uintptr_t(__cdecl* alloc)(size_t) = reinterpret_cast<decltype(alloc)>(0x919723);
    void(__thiscall* button_ctor)(uintptr_t) = reinterpret_cast<decltype(button_ctor)>(0x41a510);
    void(__thiscall* label_ctor)(uintptr_t) = reinterpret_cast<decltype(label_ctor)>(0x419740);
    void(__thiscall* button_clone)(uintptr_t, const Rect*,
                                   uintptr_t) = reinterpret_cast<decltype(button_clone)>(0x419e90);
    void(__thiscall* label_clone)(uintptr_t, const Rect*, uintptr_t,
                                  float) = reinterpret_cast<decltype(label_clone)>(0x419840);
    void(__thiscall* text)(uintptr_t, const Exo*) = reinterpret_cast<decltype(text)>(0x416e30);
    void(__thiscall* align)(uintptr_t, int) = reinterpret_cast<decltype(align)>(0x416fa0);
    void(__thiscall* fill)(uintptr_t, const ResRef*, int) = reinterpret_cast<decltype(fill)>(0x414840);
    int(__thiscall* font_height)(uintptr_t) = reinterpret_cast<decltype(font_height)>(0x4178b0);
    float(__cdecl* gui_scale)() = reinterpret_cast<decltype(gui_scale)>(0x479ab0);
    void(__thiscall* panel_extent)(uintptr_t, Rect*) = reinterpret_cast<decltype(panel_extent)>(0x410020);
    void(__cdecl* begin)() = reinterpret_cast<decltype(begin)>(0x4792c0);
    void(__cdecl* end)() = reinterpret_cast<decltype(end)>(0x4793f0);
    int(__cdecl* push)(int, int, int, int, const float*, int, float) = reinterpret_cast<decltype(push)>(0x479460);
    void(__cdecl* pop)() = reinterpret_cast<decltype(pop)>(0x4799c0);
};
inline Api api;
struct Owned {
    uintptr_t p = 0;
    bool label = false;
};
struct Runtime {
    bool enabled = true, gl = false, fault = false;
    bool dump_donors = false, dumped_donors = false;
    DWORD thread = 0;
    unsigned step_ms = 150;
    uintptr_t label_vt = 0; // only an explicitly authorized HUD02/legacy label table
    bool (*snapshot)(Frame&) = nullptr;
    void (*read_icon)(uint32_t, ResRef&) = nullptr;
    void (*report)(const char*) = nullptr;
    Owned controls[12]{};
    uint64_t style = 0;
    uint32_t epoch = 0;
    kja_hud03::Motion motion;
    unsigned builds = 0, draws = 0, faults = 0;
    bool layout_refused = false;
    char why[96]{};
    char logged_why[96]{}; // Refusal reason, logged on change
};
inline Runtime runtime;
inline void note(const char* text) {
    if (runtime.report) runtime.report(text);
}
inline void fail(const char* text) {
    runtime.fault = true;
    ++runtime.faults;
    note(text);
}
inline void place(uintptr_t p, Rect r) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, const Rect*)>(field<uintptr_t>(field<uintptr_t>(p, 0), 4))(p, &r);
}
inline void draw_control(uintptr_t p, float dt) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, float)>(field<uintptr_t>(field<uintptr_t>(p, 0), 0x38))(p, dt);
}
inline void enabled(uintptr_t p, bool on) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(field<uintptr_t>(field<uintptr_t>(p, 0), 0x88))(p, on);
}
inline void active(uintptr_t p, bool on) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(field<uintptr_t>(field<uintptr_t>(p, 0), 0x40))(p, on);
}
inline void set_text(uintptr_t p, const char* s) {
    Exo v{s, uint32_t(std::strlen(s) + 1)};
    api.text(p, &v);
}
inline void dispose() {
    // Own allocations only. No parent/list registration, callbacks or donor pointers are ever copied. Destructors
    // cannot dereference a retired HUD.
    for (auto& c : runtime.controls) {
        auto p = c.p;
        c.p = 0;
        if (p) {
            __try {
                reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(field<uintptr_t>(field<uintptr_t>(p, 0), 0))(p, 1);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                fail("HUD03 owned-control cleanup fault; disabled");
            }
        }
    }
    runtime.style = 0;
}
inline void hide() {
    if (GetCurrentThreadId() != runtime.thread) return;
    runtime.motion.ready = false;
    dispose();
}
// +18 is a control parent, +38 is the owning panel. Only read current-frame pointers under the caller's SEH/game-thread
// boundary.
inline constexpr unsigned donor_offsets[5] = {0x733c, 0x750c, 0x76dc, 0x78ac, 0xa66c};
inline bool registered_donor(uintptr_t mi, uintptr_t p) {
    const int n = field<int>(mi, 0x28), id = field<int>(p, 0x54);
    const auto list = field<uintptr_t>(mi, 0x24);
    return n > 0 && n <= 512 && list && id >= 0 && id < n && field<uintptr_t>(list, unsigned(id) * 4) == p;
}
inline const char* donor_refusal(uintptr_t mi, uintptr_t p, bool label) {
    if (!mi || !p) return "null";
    int role = -1;
    for (int i = 0; i < 5; ++i)
        if (p == mi + donor_offsets[i]) role = i;
    if (role < 0 || label != (role == 4)) return "role";
    const auto vt = field<uintptr_t>(p, 0);
    if (label ? !(vt == 0x9878bc || (runtime.label_vt && vt == runtime.label_vt)) : vt != 0x987a1c) return "vtable";
    // Native 0x0074CF00 sizes ACTIONDESC to its text height, so an empty description is h=0 (every live run refused
    // "donor4... extent"). Accept only that label state; x/y/w stay range-checked.
    const Rect r = field<Rect>(p, 4);
    const bool empty_desc = role == 4 && r.h == 0;
    if (!kja_hud03::valid(empty_desc ? Rect{r.x, r.y, r.w, 1} : r)) return "extent";
    if (field<uintptr_t>(p, 0x38) != mi) return "panel";
    if (!registered_donor(mi, p)) return "registration";
    const auto parent = field<uintptr_t>(p, 0x18);
    if (role == 0 || role == 4) return parent ? "root parent" : nullptr;
    const auto base = mi + donor_offsets[0];
    // Do not dereference an arbitrary +18; first match the known embedded base.
    if (parent != base) return "action parent";
    if (donor_refusal(mi, base, false)) return "action base";
    const int n = field<int>(base, 0x20);
    const auto list = field<uintptr_t>(base, 0x1c);
    if (n < 1 || n > 512 || !list) return "child list";
    int matches = 0;
    for (int i = 0; i < n; ++i) matches += field<uintptr_t>(list, unsigned(i) * 4) == p;
    return matches == 1 ? nullptr : "child membership";
}
inline bool qualified(uintptr_t mi, uintptr_t p, bool label) {
    return donor_refusal(mi, p, label) == nullptr;
}
// Opt-in, once per DLL lifetime, shared by native HUD and GL icon paths. A diagnostic read fault is contained here; it
// never disables rendering.
inline void dump_donors_once(uintptr_t mi) {
    if (!runtime.dump_donors || runtime.dumped_donors || !runtime.report) return;
    runtime.dumped_donors = true;
    __try {
        char m[320];
        const auto r = field<Rect>(mi, 4);
        sprintf_s(m, "HUD03b dump mi=%08X vt=%08X rect=%d,%d,%d,%d list=%08X count=%d label_vt=%08X", unsigned(mi),
                  unsigned(field<uintptr_t>(mi, 0)), r.x, r.y, r.w, r.h, unsigned(field<uintptr_t>(mi, 0x24)),
                  field<int>(mi, 0x28), unsigned(runtime.label_vt));
        note(m);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        note("HUD03b dump panel unreadable");
    }
    for (int i = 0; i < 5; ++i) {
        __try {
            const auto p = mi + donor_offsets[i];
            const auto r = field<Rect>(p, 4);
            char m[320];
            const char* why = donor_refusal(mi, p, i == 4);
            sprintf_s(
                m,
                "HUD03b donor%d p=%08X off=%X vt=%08X rect=%d,%d,%d,%d parent=%08X panel=%08X children=%08X count=%d id=%d flags=%08X result=%s",
                i, unsigned(p), donor_offsets[i], unsigned(field<uintptr_t>(p, 0)), r.x, r.y, r.w, r.h,
                unsigned(field<uintptr_t>(p, 0x18)), unsigned(field<uintptr_t>(p, 0x38)),
                unsigned(field<uintptr_t>(p, 0x1c)), field<int>(p, 0x20), field<int>(p, 0x54), field<uint32_t>(p, 0x48),
                why ? why : "ok");
            note(m);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            char m[80];
            sprintf_s(m, "HUD03b donor%d dump unreadable", i);
            note(m);
        }
    }
}

inline uint64_t hash_bytes(uint64_t h, uintptr_t p, unsigned n) {
    for (unsigned i = 0; i < n; ++i) {
        h ^= field<uint8_t>(p, i);
        h *= 1099511628211ull;
    }
    return h;
}
inline uint64_t style_key(uintptr_t mi, const uintptr_t (&donors)[5]) {
    uint64_t h = hash_bytes(1469598103934665603ull, mi + 4, 16);
    for (int i = 0; i < 5; ++i) {
        const bool label = i == 4;
        const auto p = donors[i];
        // Style data only: no pointer-owning text, border owner or live alpha.
        const unsigned params = label ? 0xf0 : 0x178;
        h = hash_bytes(h, p + params + 0xc, 16);
        h = hash_bytes(h, p + params + 0x2c, 12);
        h = hash_bytes(h, p + params + 0x3c, 16);
        const uint32_t align = field<uint32_t>(p, params + 0x38) & 0x3f;
        h ^= align;
        h *= 1099511628211ull;
        for (int b = 0; b < (label ? 1 : 2); ++b) {
            const auto q = p + (label ? 0x74 : 0x84 + b * 0x78);
            h = hash_bytes(h, q, 16);
            h = hash_bytes(h, q + 0x14, 12); // dimensions, angle, RGB
            h ^= field<uint32_t>(q, 0x20) & 3u;
            h *= 1099511628211ull;
            h = hash_bytes(h, q + 0x24, i == 1 ? 32 : 48); // icon fill is set from spells, not donor selection
        }
    }
    return h ? h : 1;
}
inline void clone(Owned& out, uintptr_t donor, bool label, Rect r) {
    const auto p = api.alloc(label ? 0x148 : 0x1d0);
    if (!p) RaiseException(0xe0420301, 0, 0, nullptr);
    // A fault inside a constructor leaves an unknown partially constructed allocation quarantined; never guess which
    // native subobjects exist.
    if (label)
        api.label_ctor(p);
    else
        api.button_ctor(p);
    out = {p, label}; // Caller supplies r; an empty ACTIONDESC's h=0 never reaches CSWGuiLabel::Initialize
    if (label)
        api.label_clone(p, &r, donor, 1.f);
    else
        api.button_clone(p, &r, donor);
    if (field<uintptr_t>(p, 0x38) || field<uintptr_t>(p, 0x18) || field<int>(p, 0x1c))
        RaiseException(0xe0420302, 0, 0, nullptr);
    const unsigned params = label ? 0xf0 : 0x178;
    // InitializeFromTemplate adopts current RGB as default. A hovered donor's transient color must not become this
    // independent control's base color.
    std::memcpy(reinterpret_cast<void*>(p + params + 0x2c), reinterpret_cast<void*>(donor + params + 0x2c), 12);
    enabled(p, true);
    active(p, false);
    set_text(p + params, "");
    field<float>(p, params + 0x28) = 1.f;        // ACTIONDESC's native timer may have faded its donor to zero
    field<uint32_t>(p, params + 0x38) &= ~0x40u; // no inherited hover/pulse on caption text
    field<uint32_t>(p, 0x48) |= 2;
    field<uint32_t>(p, 0x48) |= 0x10; // visible, hit-disabled; never registered anyway
}
inline void clone(Owned& out, uintptr_t donor, bool label) {
    clone(out, donor, label, field<Rect>(donor, 4));
} // FORCETIER01 GL icons keep the donor rect
inline bool prepare(uintptr_t mi, const Frame& f, Layout& l) {
    dump_donors_once(mi);
    const uintptr_t donors[5] = {mi + 0x733c, mi + 0x750c, mi + 0x76dc, mi + 0x78ac, mi + 0xa66c};
    for (int i = 0; i < 5; ++i)
        if (!qualified(mi, donors[i], i == 4)) {
            sprintf_s(runtime.why, "donor%d vt=%08X parent=%08X %s", i, unsigned(field<uintptr_t>(donors[i], 0)),
                      unsigned(field<uintptr_t>(donors[i], 0x18)), donor_refusal(mi, donors[i], i == 4));
            return false;
        }
    Rect screen{};
    api.panel_extent(mi, &screen);
    Rect queue{}, portraits{};
    // Queue reservation is retained even while HUD02 suppresses its draws.
    for (int i = 0; i < 4; ++i) queue = kja_hud03::unite(queue, field<Rect>(mi + 0x5f2c + i * 0x148, 4));
    // Main+1F34, stride DE4; LBL_CHAR at group+548. Only visible party members.
    for (int i = 0; i < 3; ++i) {
        auto group = mi + 0x1f34 + i * 0xde4;
        if (!(field<uint32_t>(group + 0x548, 0x48) & 2)) continue;
        for (unsigned off : {0x28u, 0x548u, 0x690u, 0x7fcu, 0xbf8u}) {
            auto c = group + off;
            if (field<uint32_t>(c, 0x48) & 2) portraits = kja_hud03::unite(portraits, field<Rect>(c, 4));
        }
    }
    const float scale = api.gui_scale();
    const int font = api.font_height(donors[4] + 0xd8);
    if (!std::isfinite(scale) || scale <= 0 || scale > 8 || font < 1 || font > 128) {
        sprintf_s(runtime.why, "scale=%.3f font=%d", double(scale), font);
        return false;
    }
    l = kja_hud03::layout(screen.w, screen.h, queue, portraits, field<Rect>(donors[0], 4), field<Rect>(donors[2], 4),
                          field<Rect>(donors[3], 4), int(std::lround(font * scale)));
    if (!l.shown) {
        sprintf_s(runtime.why, "layout hidden screen=%dx%d", screen.w, screen.h);
        return false;
    }
    // A relocated/mod-added lower-HUD control must not get covered, including a large mod control that encloses the
    // entire proposed strip.
    const int n = field<int>(mi, 0x28);
    const auto list = field<uintptr_t>(mi, 0x24);
    if (n < 1 || n > 512 || !list) {
        sprintf_s(runtime.why, "control list n=%d", n);
        return false;
    }
    for (int i = 0; i < n; ++i) {
        auto c = field<uintptr_t>(list, i * 4);
        if (!c || !(field<uint32_t>(c, 0x48) & 2)) continue;
        Rect r = field<Rect>(c, 4);
        // HUD02 hides the action description and queue; they reserve anchors above, but their original description
        // label may overlap the new text.
        if (c >= mi + 0xa66c && c <= mi + 0xa7b4) continue;
        if (kja_hud03::overlaps(r, l.bounds)) {
            sprintf_s(runtime.why, "overlap ctl=%d off=%X rect=%d,%d,%d,%d", i, unsigned(c - mi), r.x, r.y, r.w, r.h);
            return false;
        }
    }
    const auto key = style_key(mi, donors);
    if (runtime.style == key && runtime.epoch == f.epoch) return true;
    dispose();
    if (runtime.fault) {
        strcpy_s(runtime.why, "fault");
        return false;
    }
    // 0..2 frames; 3..7 scrolling icons including two overscan entries; 8..9 native arrows; 10..11 native captions.
    // Buttons keep the donor rect; the two labels start at their layout rect (render re-places each frame).
    for (int i = 0; i < 12; ++i) {
        int d = i < 3 ? 0 : i < 8 ? 1 : i < 10 ? i - 6 : 4;
        clone(runtime.controls[i], donors[d], i >= 10,
              i < 10    ? field<Rect>(donors[d], 4)
              : i == 10 ? l.caption
                        : l.refusal);
    }
    runtime.style = key;
    runtime.epoch = f.epoch;
    ++runtime.builds;
    note("HUD03 native controls cloned; loaded ACTION0 frames/icons/arrows and ACTIONDESC font");
    return true;
}
inline void alpha(uintptr_t p, float a) {
    field<float>(p, 0x94) = a;
    field<float>(p, 0x10c) = a;
}
inline void bind_icon(uintptr_t p, const ResRef& r) {
    api.fill(p + 0x84, &r, 0);
    api.fill(p + 0xfc, &r, 0);
}
inline void render(uintptr_t mi, float dt, const Frame& f, const Layout& l, uint64_t now) {
    // Same setup/pop/restore sequence as native 00743280. A nested viewport clips the overscan icons; no GL quad, GDI
    // texture or custom font is used.
    bool began = false;
    int pushed = 0;
    const float no_background[3] = {-1, -1, -1};
    Rect screen{};
    api.panel_extent(mi, &screen);
    __try {
        api.begin();
        began = true;
        if (!api.push(screen.x, screen.y, screen.w, screen.h, no_background, 0, 1.f)) __leave;
        ++pushed;
        for (int i = 0; i < 3; ++i) {
            auto p = runtime.controls[i].p;
            place(p, l.slot[i]);
            enabled(p, i == 1 && f.castable);
            active(p, i == 1);
            alpha(p, i == 1 && f.castable ? 1.f : .5f);
            draw_control(p, dt);
        }
        for (int i = 0; i < 2; ++i) {
            auto p = runtime.controls[8 + i].p;
            place(p, l.arrow[i]);
            enabled(p, f.count > 1);
            alpha(p, f.count > 1 ? 1.f : .5f);
            draw_control(p, dt);
        }
        for (int i = 0; i < 2; ++i) {
            auto p = runtime.controls[10 + i].p;
            place(p, i ? l.refusal : l.caption);
            enabled(p, f.castable);
            set_text(p + 0xf0, i ? f.refusal : f.caption);
            draw_control(p, dt);
        }
        if (!api.push(l.clip.x, l.clip.y, l.clip.w, l.clip.h, no_background, 0, 1.f)) __leave;
        ++pushed;
        const float offset = f.count > 1 ? runtime.motion.value(now, runtime.step_ms) : 0.f;
        const int base = int(std::floor(-offset));
        for (int i = 0; i < 5; ++i) {
            const int relative = base + i - 2, index = kja_hud03::wrapped(int64_t(f.index) + relative, f.count);
            if (index < 0 || (f.count == 1 && relative != 0)) continue;
            auto p = runtime.controls[3 + i].p;
            kja_hud03::resolve_icon(f.ids[index], runtime.read_icon, [p](const ResRef& r) { bind_icon(p, r); });
            // Preserve native icon inset/aspect relative to its native frame.
            Rect native_base = field<Rect>(mi + 0x733c, 4), native_icon = field<Rect>(mi + 0x750c, 4);
            Rect r{l.slot[1].x - l.clip.x + int(std::lround((float(relative) + offset) * l.pitch)) + native_icon.x -
                       native_base.x,
                   native_icon.y - native_base.y, native_icon.w, native_icon.h};
            place(p, r);
            const bool center = relative == 0;
            enabled(p, center && f.castable);
            active(p, center && f.castable);
            const bool flashing =
                center && f.ids[index] == f.cast_spell && f.cast_at && now >= f.cast_at && now - f.cast_at < 200;
            float a = center && (f.castable || flashing) ? 1.f : .25f;
            if (center && f.ids[index] == f.cast_spell) a *= kja_hud03::pulse(now, f.cast_at);
            alpha(p, a);
            draw_control(p, dt);
        }
        ++runtime.draws;
    } __finally {
        while (pushed > 0) {
            --pushed;
            api.pop();
        }
        if (began) api.end();
    }
}
inline void draw(uintptr_t mi, float dt) {
    if (!runtime.thread || GetCurrentThreadId() != runtime.thread) return;
    __try {
        Frame f{};
        if (!runtime.enabled || runtime.gl || runtime.fault || !runtime.snapshot || !runtime.read_icon ||
            !runtime.snapshot(f) || !f.ids || f.count <= 0 || f.count > 4096 || f.index < 0 || f.index >= f.count) {
            hide();
            return;
        }
        Layout l;
        const uint64_t now = GetTickCount64();
        runtime.motion.observe_position(f.epoch, f.scroll_serial, f.scroll_position, true, now, runtime.step_ms);
        if (!prepare(mi, f, l)) {
            runtime.layout_refused = true;
            if (strcmp(runtime.why, runtime.logged_why)) {
                char m[160];
                sprintf_s(m, "HUD03 layout/donor qualification refused (%s); GL bar fallback", runtime.why);
                note(m);
                strcpy_s(runtime.logged_why, runtime.why);
            }
            return;
        }
        runtime.layout_refused = false;
        render(mi, dt, f, l, now);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fail("HUD03 native selector fault; disabled (GL fallback requires force_bar_gl=1)");
        dispose();
    }
}
} // namespace kja_hud03_native
