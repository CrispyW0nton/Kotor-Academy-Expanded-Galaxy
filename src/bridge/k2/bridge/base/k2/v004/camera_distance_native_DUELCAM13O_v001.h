#pragma once
// "Camera Distance" row in K2's Gameplay options panel, made the way GUI03 made "Live Combat": a second native resource
// clone of CB_DISABLEMOVE from the same resolved GFF node (gui_native_GUI03_v001.h primitives and retail VAs, evidence
// research/gui03_v001), bound after GUI03 through the extra_load / extra_find / extra_tick hooks GUI03 now calls. No
// GUI or TLK file is changed. Each click cycles the distance presets; the title shows the value; the description list
// shows the help text. Placement: one donor-sized row just below the lowest visible control of the panel, inside the
// panel bounds, overlapping no visible control; anything else refuses ("layout refused; native panel preserved") and
// the console command "kja camdist" stays available.
#include <cstdio>
#include "gui_native_GUI03_v001.h"
namespace kja_camdist13o {
using kja_gui03::field;
using kja_gui03::Rect;
using kja_gui03::ExoString;
using kja_gui03::va;
inline bool faulted = false;
inline int (*get_cm)() = nullptr; // current distance in centimetres
inline void (*cycle)() = nullptr; // next preset: persist + push to JA (bridge glue)
inline void (*report)(const char*) = nullptr;
inline int labelled_cm = -1;
inline void note(const char* s) {
    if (report) report(s);
}
inline constexpr char description[] =
    "Third-person camera distance in JKA mode. Click to cycle Near 2.6 m, Classic 3.2 m (13n), Standard 3.5 m, "
    "Far 4.0 m, Farthest 4.6 m. Walls and ceilings still pull the camera in, so it never leaves the room; during a duel exchange it eases out "
    "a little more to keep both fighters in view.";
inline const char* preset_name(int cm) {
    return cm <= 280 ? "Near" : cm <= 330 ? "Classic" : cm <= 370 ? "Standard" : cm <= 430 ? "Far" : "Farthest";
}
inline void __fastcall clicked(uintptr_t, uintptr_t, uintptr_t);
inline void __fastcall focused(uintptr_t, uintptr_t, uintptr_t);
inline bool owned(uintptr_t c, uintptr_t p) {
    return c && field<uintptr_t>(c, 0) == kja_gui03::checkbox_vt && kja_gui03::member(p, c) &&
           kja_gui03::handler_is(c, 0x27, p, reinterpret_cast<uintptr_t>(&clicked));
}
inline uintptr_t find(uintptr_t p) {
    const int n = field<int>(p, 0x28);
    const auto list = field<uintptr_t>(p, 0x24);
    if (n < 1 || n > 128 || !list) return 0;
    for (int i = 0; i < n; ++i) {
        auto c = field<uintptr_t>(list, i * 4);
        if (owned(c, p)) return c;
    }
    return 0;
}
inline void check(uintptr_t c, int cm) {
    auto& flags = field<uint32_t>(c, 0x1d4);
    flags = (flags & ~1u) | (cm >= 340 ? 1u : 0u);
} // checked = pulled back past 13n's 3.19 m
inline void label(uintptr_t c, bool relayout) {
    const int cm = get_cm ? get_cm() : 350;
    static char text[64];
    sprintf_s(text, "Camera Distance: %s %d.%d m", preset_name(cm), cm / 100,
              (cm % 100 + 5) / 10 > 9 ? 9 : (cm % 100 + 5) / 10);
    kja_gui03::set_text(c + 0x178, text);
    labelled_cm = cm;
    if (relayout) kja_gui03::place(c, kja_gui03::rect(c));
    check(c, cm);
}
inline bool callback_ok(uintptr_t p, uintptr_t c) {
    return kja_gui03::installed && !kja_gui03::faulted && !faulted && GetCurrentThreadId() == kja_gui03::thread &&
           field<uintptr_t>(p, 0) == kja_gui03::panel_vt && owned(c, p) && field<int>(c, 0x50) != 0;
}
inline void __fastcall clicked(uintptr_t p, uintptr_t, uintptr_t c) {
    if (GetCurrentThreadId() != kja_gui03::thread || faulted) return;
    __try {
        if (!callback_ok(p, c)) return;
        const int event = field<int>(c, 0x4c);
        if (event != 0x27 && event != 0x2d) return;
        if (cycle) cycle();
        label(c, true); // also undoes the native speculative check flip
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("DUELCAM13O menu click fault; control disabled");
    }
}
inline void show_description(uintptr_t p) { // GUI03's description path (008E1410 without its TLK lookup), our text
    kja_gui03::set_text(p + 0x158, description);
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(0x41d290))(p + 0x2f8);
    Rect r = kja_gui03::rect(p + 0x68);
    int height =
        reinterpret_cast<int(__thiscall*)(uintptr_t)>(field<uintptr_t>(field<uintptr_t>(p, 0x140), 8))(p + 0x140);
    float scale = reinterpret_cast<float(__cdecl*)()>(va(0x479ab0))();
    if (height <= 0 || height > 16384 || !(scale > 0 && scale < 32)) return;
    r.h = int(float(height) * scale);
    kja_gui03::place(p + 0x68, r);
    uintptr_t lbl = p + 0x68;
    reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t*, int, int, int, int)>(va(0x41fd90))(p + 0x2f8, &lbl, 1, 0,
                                                                                                 0, 0);
    reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, int)>(va(0x41e9a0))(p + 0x2f8, lbl, 0);
}
inline void __fastcall focused(uintptr_t p, uintptr_t, uintptr_t c) {
    if (GetCurrentThreadId() != kja_gui03::thread || faulted) return;
    __try {
        if (callback_ok(p, c) && field<int>(c, 0x4c) == 0) show_description(p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("DUELCAM13O menu description fault; control disabled");
    }
}
// The row: donor size, x of the donor (CB_DISABLEMOVE), y just below the lowest visible control; inside the panel, no
// overlap.
inline bool plan(uintptr_t p, Rect& out) {
    const uintptr_t donor = p + 0x2080;
    if (!kja_gui03::member(p, donor) || field<uintptr_t>(donor, 0) != kja_gui03::checkbox_vt ||
        !kja_gui03::member(p, p + 0x2f8))
        return false;
    const Rect d = kja_gui03::rect(donor);
    if (!kja_gui03::valid(d)) return false;
    const int n = field<int>(p, 0x28);
    auto list = field<uintptr_t>(p, 0x24);
    if (n < 1 || n >= 128 || !list) return false;
    int bottom = 0;
    for (int i = 0; i < n; ++i) {
        auto c = field<uintptr_t>(list, i * 4);
        if (!c || !(field<unsigned>(c, 0x48) & 2)) continue;
        const Rect r = kja_gui03::rect(c);
        if (!kja_gui03::valid(r)) return false;
        bottom = std::max(bottom, r.y + r.h);
    }
    out = {d.x, bottom + 4, d.w, d.h};
    const Rect bounds{0, 0, field<int>(p, 0xc), field<int>(p, 0x10)};
    if (!kja_gui03::contains(bounds, out)) return false;
    for (int i = 0; i < n; ++i) {
        auto c = field<uintptr_t>(list, i * 4);
        if (!c || !(field<unsigned>(c, 0x48) & 2)) continue;
        if (kja_gui03::overlaps(out, kja_gui03::rect(c))) return false;
    }
    return true;
}
inline void bind(uintptr_t p) {
    uintptr_t made = 0;
    bool constructed = false;
    int original_count = 0;
    Rect added{};
    __try {
        if (faulted || kja_gui03::faulted || GetCurrentThreadId() != kja_gui03::thread ||
            field<uintptr_t>(p, 0) != kja_gui03::panel_vt || !field<uintptr_t>(p, 0x30))
            return;
        if (!get_cm || !cycle || find(p)) return;
        original_count = field<int>(p, 0x28);
        if (original_count < 19 || original_count >= 128 || !plan(p, added)) {
            note("DUELCAM13O menu layout refused; native panel preserved (use kja camdist)");
            return;
        }
        made = reinterpret_cast<uintptr_t(__cdecl*)(size_t)>(va(0x919723))(0x2c8);
        if (!made) {
            note("DUELCAM13O menu checkbox allocation failed");
            return;
        }
        reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(0x41a330))(made);
        constructed = true;
        field<uintptr_t>(made, 0) = kja_gui03::checkbox_vt;
        ExoString tag{"CB_DISABLEMOVE", 15};
        reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, const ExoString*, int, int)>(va(0x40f620))(p, made,
                                                                                                            &tag, 0, 1);
        if (field<int>(made, 0x54) != field<int>(p + 0x2080, 0x54) || !kja_gui03::valid(kja_gui03::rect(made)) ||
            field<uintptr_t>(made, 0x18)) {
            note("DUELCAM13O menu native checkbox resource unavailable");
            constructed = false;
            kja_gui03::destroy_control(made);
            return;
        }
        field<int>(made, 0x54) = original_count;
        field<int>(made, 0x5c) = -1;
        label(made, false);
        kja_gui03::place(made, added);
        kja_gui03::reg(made, 0x27, p, reinterpret_cast<uintptr_t>(&clicked));
        kja_gui03::reg(made, 0x2d, p, reinterpret_cast<uintptr_t>(&clicked));
        kja_gui03::reg(made, 0, p, reinterpret_cast<uintptr_t>(&focused));
        if (!kja_gui03::handler_is(made, 0x27, p, reinterpret_cast<uintptr_t>(&clicked)) ||
            !kja_gui03::handler_is(made, 0x2d, p, reinterpret_cast<uintptr_t>(&clicked)) ||
            !kja_gui03::handler_is(made, 0, p, reinterpret_cast<uintptr_t>(&focused))) {
            constructed = false;
            kja_gui03::destroy_control(made);
            return;
        }
        field<int>(made, 0x60) = field<int>(made, 0x64) = field<int>(made, 0x68) = field<int>(made, 0x6c) =
            -1; // mouse row; no pad navigation edits
        reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t)>(va(0x40fd80))(p, made);
        if (field<int>(p, 0x28) != original_count + 1 || !owned(made, p)) RaiseException(0xe0420302, 0, 0, nullptr);
        char line[160];
        sprintf_s(line, "DUELCAM13O menu row bound rect=%d,%d,%d,%d cm=%d (Gameplay options, native clone)", added.x,
                  added.y, added.w, added.h, labelled_cm);
        note(line);
        return;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("DUELCAM13O menu binding fault; rolling back owned changes");
    }
    __try {
        if (original_count > 0) {
            const int n = field<int>(p, 0x28);
            auto list = field<uintptr_t>(p, 0x24);
            if (n == original_count + 1 && field<uintptr_t>(list, original_count * 4) == made) {
                field<uintptr_t>(list, original_count * 4) = 0;
                field<int>(p, 0x28) = original_count;
            } else if (n != original_count)
                return;
        }
        if (constructed) kja_gui03::destroy_control(made);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        note("DUELCAM13O menu rollback fault; further injection disabled");
    }
}
inline uintptr_t victim(uintptr_t p) {
    uintptr_t v = 0;
    __try {
        if (GetCurrentThreadId() == kja_gui03::thread) v = find(p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("DUELCAM13O menu cleanup lookup fault");
    }
    return v;
}
inline void tick(uintptr_t p) { // own guard: a fault here disables only this row, never GUI03's Live Combat checkbox
    __try {
        auto c = find(p);
        if (!c) return;
        if (faulted) {
            field<unsigned>(c, 0x48) &= ~2u;
            return;
        }
        const int cm = get_cm ? get_cm() : 350;
        if (cm != labelled_cm)
            label(c, true);
        else
            check(c, cm); // text only on change (follows "kja camdist"); the check bit every tick
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("DUELCAM13O menu refresh fault; control disabled");
    }
}
inline void install() {
    kja_gui03::extra_load = &bind;
    kja_gui03::extra_find = &victim;
    kja_gui03::extra_tick = &tick;
}
}
