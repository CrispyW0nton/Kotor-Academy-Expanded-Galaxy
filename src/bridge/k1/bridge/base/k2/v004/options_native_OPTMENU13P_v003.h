#pragma once
#include <cstdio>
#include <cstdlib> // _set_invalid_parameter_handler
#include "camera_distance_native_DUELCAM13O_v001.h"
#include "options_layout_OPTMENU13P_v002.h"
#include "../../../native/space_options_ini_SBOPTION01_v001.h"
extern "C" __declspec(dllexport) DWORD __cdecl KJA_REPORTUPD01_OpenBugReport(unsigned campaign);
namespace kja_optmenu13p {
using kja_gui03::field;
using kja_gui03::va;
using kja_gui03::rect;
using kja_gui03::place;
using kja_gui03::set_text;
using kja_gui03::member;
using kja_gui03::reg;
using kja_gui03::handler_is;
using kja_gui03::ExoString;
inline bool enabled = false, faulted = false;
inline const char* campaign = "unknown";
inline uint32_t next_instance = 0;
inline bool (*live_read)() = nullptr;
inline bool (*live_toggle)() = nullptr;
inline int (*camera_read)() = nullptr;
inline bool (*camera_set)(int, const char*) = nullptr;
inline void (*report)(const char*) = nullptr;
inline void note(const char* text) {
    if (report) report(text);
}
// A *_s overflow used to fast-fail the whole game (0xc0000409) past every __try. This module's CRT is static (/MT), so
// the handler only covers bridge code: the failing call returns its error and the game keeps running. Release builds
// pass no expression / function / file, so the line carries the bridge-relative return addresses instead.
inline void __cdecl crt_invalid_parameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned, uintptr_t) {
    void* frames[8]{};
    const unsigned count = CaptureStackBackTrace(1, 8, frames, nullptr);
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&crt_invalid_parameter), &self);
    char line[256];
    int at =
        snprintf(line, sizeof line,
                 "OPTCRASH63 CRT invalid parameter; call returned an error, game kept running; stack (bridge+offset):");
    for (unsigned i = 0; i < count && at > 0 && at < int(sizeof line) - 16; ++i) {
        HMODULE owner = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(frames[i]), &owner);
        const int n = owner && owner == self ? snprintf(line + at, sizeof line - size_t(at), " +%x",
                                                        unsigned(uintptr_t(frames[i]) - uintptr_t(self)))
                                             : snprintf(line + at, sizeof line - size_t(at), " ext");
        if (n < 0) break;
        at += n;
    }
    note(line);
}
inline void install_crt_handler() {
    _set_invalid_parameter_handler(&crt_invalid_parameter);
    note("OPTCRASH63 crt_handler installed=1");
}
inline bool extra_enabled = false, photo_enabled = false;
inline int (*extra_read)(int) = nullptr;
inline void (*extra_cycle)(int) = nullptr;
inline bool (*open_report)() = +[]() { return KJA_REPORTUPD01_OpenBugReport(0) == ERROR_SUCCESS; };
struct Option {
    const char* title;
    const char* description;
    int kind;
}; // 0 live, 1 distance, 2 height, 3 shoulder, 4 photo, 5 guide
// Add descriptors here. Seven native-sized reusable row controls form a paged list; Previous/Next expose additional
// descriptors without growing the panel.
inline constexpr int blocking_kind = 7, space_kind = 8, encounters_kind = 9;
inline BlockingControl blocking;
inline constexpr int force_wheel_kind = 10;
inline constexpr int clash_kind = 11;
inline bool (*clash_read)() = nullptr;
inline bool (*clash_toggle)() = nullptr;
inline bool (*force_wheel_read)() = nullptr;
inline bool (*force_wheel_toggle)() = nullptr;
inline const char* (*force_wheel_binding)() = nullptr;
inline constexpr Option options[] = {
    {"Live Combat", kja_gui03::description, 0},
    {"Blocking", "Automatic uses standard blocking. Manual uses the guard input in JKA mode.", blocking_kind},
    {"Dueling",
     "Kotor Mix: random cinematic duel exchanges and randomly chosen KOTOR feats (today's JKA-mode combat). Off: no random duel exchanges or saber locks; pick Power Attack, Critical Strike or Flurry with the fire-mode key (Z) and every swing is decided by the KOTOR roll; a miss shows as the enemy's block or parry. Saved immediately.",
     clash_kind},
    {"Force selection",
     "In JKA mode, select powers by scrolling or by holding the Force Wheel shortcut. Change its key in Keyboard > Game.",
     force_wheel_kind},
    {"Camera Distance", kja_camdist13o::description, 1},
    {"Camera Height",
     "Third-person pivot height: -20, 0, 20, 40 or 60 cm. Saved immediately; existing world collision remains active.",
     2},
    {"Camera Shoulder",
     "Third-person shoulder: left 45/25, centered, right 25/45 cm. Hold F11 for over-shoulder aim when admitted; first person keeps its current view.",
     3},
    {"Space battles",
     "Use full space combat on supported routes in JKA. Classic and Off keep the stock turret sequence. Applies to the next encounter.",
     space_kind},
    {"Random space encounters", "Adds surprise battles during ordinary hyperspace travel. Requires Space battles.",
     encounters_kind},
    {"Photo Mode",
     "Click, then close Options and F6. K2 pauses with its own pause key. WASD moves, Q/E lowers/raises, arrows look; Esc exits. A prior pause stays paused. Radius 10 m.",
     4},
    {"Bug Report",
     "Open the external KJA reporter. Review scrubbed text and the optional image; nothing leaves until you click Send report.",
     6},
    {"Combat Guide", "JKA controls and K2 combat rolls.", 5}};
inline constexpr int all_options = static_cast<int>(sizeof(options) / sizeof(options[0]));
inline int option_count = all_options - 1; // Combat Guide is optional.
inline const char* (*guide_text)() = nullptr;
inline const char* description_for(int n) {
    if (options[n].kind == 5 && guide_text) return guide_text();
    if (options[n].kind == blocking_kind) {
        if (!blocking.available())
            return blocking.current() == 1
                       ? "Manual is saved. Automatic is active while the guard input is unavailable. Select to restore Automatic."
                       : "Automatic is active. Manual guard is unavailable.";
        const char* key = blocking.key_name ? blocking.key_name() : nullptr;
        if (key && *key) {
            static char text[512]; // The guard label can be long ("Right Mouse or CAPSLOCK or Left Trigger")
            _snprintf_s(
                text, _TRUNCATE,
                "In JKA, hold %s with a drawn lightsaber and face the attack. Guard works while standing or walking. Hold Attack to aim a bolt return.",
                key);
            return text;
        }
    }
    return options[n].description;
}
struct Snapshot {
    uintptr_t c;
    Rect r;
    unsigned visible;
};
struct Page {
    uintptr_t p = 0, made[made_count]{};
    int native_count = 0, allocated = 0, appended = 0, start = 0;
    uintptr_t footer_anchor = 0, footer_right = 0;
    uint32_t instance = 0;
    Snapshot native[max_native]{};
    Layout layout{};
    Rect panel{}, viewport{};
    bool open = false, refused = false, prepared_destroy = false;
    int cm = -1, live = -1, extra[3]{-999, -999, -999};
};
inline Page pages[4]{}; // No stale raw panel pointer survives its destructor.
inline Page* state(uintptr_t p) {
    for (auto& s : pages)
        if (s.p == p) return &s;
    return nullptr;
}
inline void trace_page(const char* phase, const Page& s) {
    char message[180];
    _snprintf_s(message, _TRUNCATE, "OPTIONEXIT162 host=%s phase=%s panel=%p instance=%u open=%d clones=%d", campaign,
                phase, reinterpret_cast<void*>(s.p), s.instance, int(s.open), s.allocated);
    note(message);
}
inline void __fastcall clicked(uintptr_t, uintptr_t, uintptr_t);
inline void __fastcall focused(uintptr_t, uintptr_t, uintptr_t);
inline void diagnostic(const char* action, const char* reason, uintptr_t p, Rect r, Rect vp) {
    char text[320];
    const Rect pr = rect(p);
    _snprintf_s(text, _TRUNCATE,
                "OPTMENU13P %s reason=%s rect=%d,%d,%d,%d panel=%d,%d,%d,%d resolution=%dx%d fallback=F10/kja_camdist",
                action, reason, r.x, r.y, r.w, r.h, pr.x, pr.y, pr.w, pr.h, vp.w, vp.h);
    note(text);
}
inline Rect viewport(uintptr_t p) {
    const uintptr_t manager = field<uintptr_t>(p, 0x1c);
    return manager ? Rect{0, 0, int(field<short>(manager, 0x6c)), int(field<short>(manager, 0x6e))} : Rect{};
}
inline void visible(uintptr_t c, bool show) {
    auto& flags = field<unsigned>(c, 0x48);
    flags = (flags & ~2u) | (show ? 2u : 0u);
}
inline bool keep_native(uintptr_t p, uintptr_t c) {
    return c == p + 0x68 || c == p + 0x2f8 || c == p + 0x5e8                            // description + native Close
           || c == p + 0x2654 || c == p + 0x279c || c == p + 0x28e4 || c == p + 0x2a2c; // art
}
inline int index(const Page& s, uintptr_t c) {
    for (int i = 0; i < made_count; ++i)
        if (s.made[i] == c) return i;
    return -1;
}
inline bool owned(const Page& s, uintptr_t c) {
    const int i = index(s, c);
    return i >= 0 && member(s.p, c) && field<int>(c, 0x54) == s.native_count + i &&
           (i == heading || handler_is(c, 0x27, s.p, reinterpret_cast<uintptr_t>(&clicked)));
}
inline bool callback_ok(Page* s, uintptr_t c) {
    return s && enabled && !faulted && !s->refused && !s->prepared_destroy && kja_gui03::installed &&
           !kja_gui03::faulted && GetCurrentThreadId() == kja_gui03::thread &&
           field<uintptr_t>(s->p, 0) == kja_gui03::panel_vt && owned(*s, c) && (field<unsigned>(c, 0x48) & 2) &&
           field<int>(c, 0x50) != 0;
}
inline void describe(uintptr_t p, const char* text) {
    // The native scrolling description list and label path used by GUI03.
    set_text(p + 0x158, text);
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(0x41d290))(p + 0x2f8);
    Rect r = rect(p + 0x68);
    int height =
        reinterpret_cast<int(__thiscall*)(uintptr_t)>(field<uintptr_t>(field<uintptr_t>(p, 0x140), 8))(p + 0x140);
    float scale = reinterpret_cast<float(__cdecl*)()>(va(0x479ab0))();
    if (height <= 0 || height > 16384 || !(scale > 0 && scale < 32)) return;
    r.h = int(float(height) * scale);
    place(p + 0x68, r);
    uintptr_t label = p + 0x68;
    reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t*, int, int, int, int)>(va(0x41fd90))(p + 0x2f8, &label, 1,
                                                                                                 0, 0, 0);
    reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, int)>(va(0x41e9a0))(p + 0x2f8, label, 0);
}
inline void focus(uintptr_t p, uintptr_t c) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, int)>(va(0x40ec00))(p, c, 0);
}
// EndLoad converts MOVETO IDs to pointers. Labels have material data here.
inline void sync_focus_links(Page& s) {
    constexpr unsigned left = 0x60, up = 0x64, right = 0x68, down = 0x6c;
    for (int i = 0; i < s.allocated; ++i) {
        const auto control = s.made[i];
        if (i == heading) continue;
        for (auto offset : {left, up, right, down}) field<uintptr_t>(control, offset) = 0;
    }
    if (!s.open) {
        field<uintptr_t>(s.made[entry], left) = s.footer_anchor;
        field<uintptr_t>(s.made[entry], right) = s.footer_right;
        return;
    }
    const auto order = page_focus_order(s.start, option_count);
    for (int i = 0; i < order.count; ++i) {
        const auto control = s.made[order.controls[i]];
        field<uintptr_t>(control, up) = s.made[order.controls[(i + order.count - 1) % order.count]];
        field<uintptr_t>(control, down) = s.made[order.controls[(i + 1) % order.count]];
    }
}
inline void unlink_entry(Page& s) {
    if (s.footer_anchor && field<uintptr_t>(s.footer_anchor, 0x68) == s.made[entry])
        field<uintptr_t>(s.footer_anchor, 0x68) = s.footer_right;
    s.footer_anchor = s.footer_right = 0;
}
inline void ready(uintptr_t p) {
    if (!enabled || faulted || GetCurrentThreadId() != kja_gui03::thread) return;
    __try {
        auto s = state(p);
        if (!s || s->prepared_destroy || s->refused || s->appended != made_count || field<uintptr_t>(p, 0x30)) return;
        if (s->footer_anchor) return;
        const auto defaults = p + 0x7b8;
        if (!member(p, defaults) || !owned(*s, s->made[entry])) return;
        s->footer_anchor = defaults;
        s->footer_right = field<uintptr_t>(defaults, 0x68);
        field<uintptr_t>(defaults, 0x68) = s->made[entry];
        sync_focus_links(*s);
        note("OPTIONSTRIAL156 navigation ready: Default Right opens entry focus");
        trace_page("ready", *s);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("OPTIONSTRIAL156 navigation fault");
    }
}
inline void label_rows(Page& s) {
    s.cm = camera_read ? camera_read() : 350;
    s.live = live_read && live_read() ? 1 : 0;
    for (int k = 0; k < 3; ++k) s.extra[k] = extra_read ? extra_read(k + 2) : 0;
    const auto space = sboption01::preferences();
    const bool space_available = sboption01::available();
    for (int i = 0; i < slots; ++i) {
        auto c = s.made[first_row + i];
        int n = s.start + i;
        if (n >= option_count) {
            visible(c, false);
            continue;
        }
        char label[96];
        const int kind = options[n].kind;
        if (kind == blocking_kind)
            _snprintf_s(label, _TRUNCATE, "Blocking: %s", (blocking.current() == 1) ? "Manual" : "Automatic");
        else if (kind == force_wheel_kind) {
            if (force_wheel_read && force_wheel_read())
                _snprintf_s(label, _TRUNCATE, "Force selection: Wheel (%s)",
                            force_wheel_binding ? force_wheel_binding() : "Alt+F");
            else
                strncpy_s(label, "Force selection: Scroll (bottom right)", _TRUNCATE);
        } else if (kind == space_kind)
            _snprintf_s(label, _TRUNCATE, "Space battles: %s",
                        !space_available ? "Unavailable"
                        : space.battles  ? "On"
                                         : "Off");
        else if (kind == clash_kind)
            _snprintf_s(label, _TRUNCATE, "Dueling: %s",
                        !clash_read    ? "Unavailable"
                        : clash_read() ? "Off"
                                       : "Kotor Mix");
        else if (kind == encounters_kind)
            _snprintf_s(label, _TRUNCATE, "Random space encounters: %s",
                        !space_available ? "Unavailable"
                        : !space.battles ? "Requires Space battles"
                        : space.random   ? "On"
                                         : "Off");
        else if (kind == 6)
            strncpy_s(label, "Bug Report", _TRUNCATE);
        else if (options[n].kind == 5)
            strncpy_s(label, "Combat Guide", _TRUNCATE);
        else if (kind == 1) {
            if (camera_read && camera_set)
                _snprintf_s(label, _TRUNCATE, "Camera Distance: %s %d.%d m", kja_camdist13o::preset_name(s.cm),
                            ((s.cm + 5) / 10) / 10, ((s.cm + 5) / 10) % 10);
            else
                strncpy_s(label, "Camera Distance: Unavailable", _TRUNCATE);
        } else if (options[n].kind == 0)
            _snprintf_s(label, _TRUNCATE, "Live Combat: %s", s.live ? "On" : "Off");
        else if (options[n].kind == 4)
            _snprintf_s(label, _TRUNCATE, "Photo Mode: %s",
                        photo_enabled ? (s.extra[2] ? "Armed / On" : "Off (click to arm)")
                                      : "Disabled (review pending)");
        else
            _snprintf_s(label, _TRUNCATE, "%s: %s%+d cm", options[n].title, extra_enabled ? "" : "Disabled / ",
                        s.extra[options[n].kind - 2]);
        set_text(c + 0x178, label);
        place(c, s.layout.rows[i]);
        auto& flags = field<unsigned>(c, 0x1d4);
        const bool checked = (kind == 0 && s.live) || (kind == space_kind && space.battles) ||
                             (kind == encounters_kind && space.battles && space.random) ||
                             (kind == blocking_kind && (blocking.current() == 1)) ||
                             (kind == clash_kind && clash_read && !clash_read()); /* checked = Dueling on (Kotor Mix) */
        flags = (flags & ~1u) | (checked ? 1u : 0u);
        visible(c, s.open);
    }
    visible(s.made[previous], s.open && s.start > 0);
    visible(s.made[next], s.open && s.start + slots < option_count);
    sync_focus_links(s);
}
inline void page(Page& s, bool open) {
    if (s.open == open) return;
    // Snapshot only visibility, at transition time. Do not restore enable/check flags over native options that may
    // legitimately have changed meanwhile.
    if (open)
        for (int i = 0; i < s.native_count; ++i) {
            auto& n = s.native[i];
            n.visible = field<unsigned>(n.c, 0x48) & 2u;
            if (!keep_native(s.p, n.c)) visible(n.c, false);
        }
    else
        for (int i = 0; i < s.native_count; ++i) visible(s.native[i].c, s.native[i].visible != 0);
    s.open = open;
    s.start = 0;
    visible(s.made[heading], open);
    set_text(s.made[entry] + 0x178, open ? "Back to Gameplay" : "Kotor Academy");
    place(s.made[entry], s.layout.entry);
    label_rows(s);
    // EndLoad has already resolved all navigation IDs. Switch only focus here.
    focus(s.p, s.made[open ? first_row : entry]);
    describe(s.p, open ? options[0].description : "Open Kotor Academy gameplay settings and tools.");
    diagnostic(open ? "open" : "close", "exclusive-page", s.p, s.layout.body, s.viewport);
    trace_page(open ? "page_open" : "page_back", s);
    if (open) {
        for (int i = 0; i < std::min(slots, option_count); ++i)
            diagnostic("bind", options[i].title, s.p, s.layout.rows[i], s.viewport);
        note(!sboption01::available()            ? "SPACEOPT01 menu_readback setting=unavailable"
             : sboption01::preferences().battles ? "SPACEOPT01 menu_readback setting=1"
                                                 : "SPACEOPT01 menu_readback setting=0");
        const auto stored = sboption01::preferences();
        char readback[144];
        _snprintf_s(readback, _TRUNCATE,
                    "NATIVEOPTIONS149 menu_readback blocking=%s manual_available=%d battles=%d encounters=%d mode=%s",
                    (blocking.current() == 1) ? "Manual" : "Automatic", int(blocking.available()), int(stored.battles),
                    int(stored.random), sboption01::jka_selected() ? "jka" : "classic");
        note(readback);
    }
}
inline void refuse(Page& s, const char* why) {
    if (s.refused) return;
    if (s.open) page(s, false);
    unlink_entry(s);
    for (int i = 0; i < s.allocated; ++i) visible(s.made[i], false);
    s.refused = true;
    diagnostic("refuse", why, s.p, s.layout.entry, s.viewport);
}
inline void __fastcall clicked(uintptr_t p, uintptr_t, uintptr_t c) {
    if (GetCurrentThreadId() != kja_gui03::thread || faulted) return;
    __try {
        auto s = state(p);
        if (!callback_ok(s, c)) return;
        int event = field<int>(c, 0x4c);
        if (!activation_event(event)) return;
        int i = index(*s, c);
        if (i == entry) {
            page(*s, !s->open);
            return;
        }
        if (!s->open) return;
        if (i == previous || i == next) {
            s->start = page_start(s->start, i == next ? 1 : -1, option_count);
            label_rows(*s);
            focus(p, s->made[first_row]);
            describe(p, description_for(s->start));
            return;
        }
        const int n = s->start + i - first_row;
        if (i >= first_row && i < first_row + slots && n < option_count) {
            if (options[n].kind == 5) {
                describe(p, description_for(n));
                return;
            }
            if (options[n].kind == 6) {
                if (open_report && !open_report()) note("REPORTUPD01 reporter could not open; verify launcher payload");
            } else if (options[n].kind == 1) {
                if (camera_read && camera_set) camera_set(camera_next(camera_read()), "optmenu13p");
            } else if (options[n].kind == 0) {
                if (live_toggle) live_toggle();
            } else if (options[n].kind == blocking_kind) {
                const auto outcome = blocking.cycle();
                label_rows(*s);
                if (outcome == BlockingChange::saved) {
                    note(blocking.current() == 1 ? "NATIVEOPTIONS149 blocking_saved setting=Manual"
                                                 : "NATIVEOPTIONS149 blocking_saved setting=Automatic");
                    describe(p, description_for(n));
                } else if (outcome == BlockingChange::refused) {
                    note("NATIVEOPTIONS149 blocking_write_refused");
                    describe(p, "Blocking could not change. The row shows the current setting.");
                } else
                    describe(p, description_for(n));
                return;
            } else if (options[n].kind == clash_kind) {
                const bool saved = clash_toggle && clash_toggle();
                label_rows(*s);
                if (saved)
                    describe(p, description_for(n));
                else {
                    note("CLASH57 preference_write_failed");
                    describe(p, "Could not save Dueling. The row shows the current setting.");
                }
                return;
            } else if (options[n].kind == force_wheel_kind) {
                const bool saved = force_wheel_toggle && force_wheel_toggle();
                label_rows(*s);
                if (saved)
                    describe(p, description_for(n));
                else {
                    note("FORCEWHEEL50 preference_write_failed");
                    describe(p, "Could not save Force selection.");
                }
                return;
            } else if (options[n].kind == space_kind) {
                const bool saved = sboption01::toggle(sboption01::Preference::battles);
                label_rows(*s);
                if (!saved) {
                    note("SPACEOPT01 preference_write_failed");
                    describe(p, "Could not save Space battles. The row shows the current setting.");
                } else {
                    note(sboption01::preferences().battles ? "SPACEOPT01 preference_saved setting=1"
                                                           : "SPACEOPT01 preference_saved setting=0");
                    describe(p, description_for(n));
                }
                return;
            } else if (options[n].kind == encounters_kind) {
                if (!sboption01::preferences().battles) {
                    describe(p, "Turn on Space battles to change random encounters.");
                    return;
                }
                const bool saved = sboption01::toggle(sboption01::Preference::encounters);
                label_rows(*s);
                if (saved) {
                    note(sboption01::preferences().random ? "NATIVEOPTIONS149 encounters_saved setting=1"
                                                          : "NATIVEOPTIONS149 encounters_saved setting=0");
                    describe(p, description_for(n));
                } else {
                    note("NATIVEOPTIONS149 encounters_write_failed");
                    describe(p, "Could not save Random space encounters. The row shows the current setting.");
                }
                return;
            } else if (extra_cycle)
                extra_cycle(options[n].kind);
            label_rows(*s);
            describe(p, description_for(n));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("OPTMENU13P callback fault; fallback=F10/kja_camdist");
    }
}
inline void __fastcall focused(uintptr_t p, uintptr_t, uintptr_t c) {
    if (GetCurrentThreadId() != kja_gui03::thread || faulted) return;
    __try {
        auto s = state(p);
        if (!callback_ok(s, c) || field<int>(c, 0x4c) != 0) return;
        int i = index(*s, c), n = s->start + i - first_row;
        describe(p, s->open && i >= first_row && i < first_row + slots && n < option_count
                        ? description_for(n)
                        : "Open Kotor Academy for gameplay settings. Back to Gameplay returns to the original page.");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("OPTMENU13P description fault; fallback=F10/kja_camdist");
    }
}
inline const char* qualify(uintptr_t p, Page& s) {
    if (field<uintptr_t>(p, 0) != kja_gui03::panel_vt || !field<uintptr_t>(p, 0x30)) return "native-resource";
    s.native_count = field<int>(p, 0x28);
    auto list = field<uintptr_t>(p, 0x24);
    if (s.native_count < 19 || s.native_count > max_native || !list) return "native-count";
    const unsigned semantic[] = {0x5e8, 0x7b8, 0x28e4, 0x1b0, 0x2a2c, 0x2f8, 0xb58, 0x988, 0x2080};
    for (unsigned o : semantic)
        if (!member(p, p + o)) return "native-semantic-member";
    if (field<uintptr_t>(p + 0x2080, 0) != kja_gui03::checkbox_vt) return "checkbox-vtable";
    Rect occupied[max_native]{};
    int occupied_count = 0;
    for (int i = 0; i < s.native_count; ++i) {
        auto c = field<uintptr_t>(list, i * 4);
        // Difficulty arrows ARE children: validate indexed ownership, without incorrectly demanding a null Obj_ParentID
        // like GUI03's member.
        if (!c || field<uintptr_t>(c, 0x38) != p || field<int>(c, 0x54) != i) return "native-index";
        s.native[i] = {c, rect(c), 0};
        if (field<unsigned>(c, 0x48) & 2) occupied[occupied_count++] = rect(c);
    }
    const unsigned offsets[] = {0xd28, 0x1298, 0x1560, 0x1828, 0x1af0, 0x1db8, 0x2080};
    Rect rows[slots]{};
    for (int i = 0; i < slots; ++i) {
        auto c = p + offsets[i];
        if (!member(p, c)) return "row-member";
        rows[i] = rect(c);
    }
    std::sort(rows, rows + slots, [](Rect a, Rect b) { return a.y < b.y; });
    s.panel = rect(p);
    s.viewport = viewport(p);
    // Layout's count guard uses the full native count, so keep invisible slots represented by their validated extents
    // too; they reserve space safely.
    for (int i = 0; i < s.native_count; ++i) occupied[i] = s.native[i].r;
    return layout(s.panel, s.viewport, occupied, s.native_count, rect(p + 0x5e8), rect(p + 0x7b8), rect(p + 0x28e4),
                  rect(p + 0x1b0), rect(p + 0x2a2c), rect(p + 0x2f8), rows, rect(p + 0xb58), rect(p + 0x988), s.layout);
}
inline uintptr_t clone(uintptr_t p, const char* tag, uintptr_t donor, int kind) {
    const int bytes = kind == 0 ? 0x2c8 : kind == 1 ? 0x1d0 : 0x148;
    auto c = reinterpret_cast<uintptr_t(__cdecl*)(size_t)>(va(0x919723))(bytes);
    if (!c) return 0;
    std::memset(reinterpret_cast<void*>(c), 0, bytes);
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(kind == 0 ? 0x41a330 : kind == 1 ? 0x41a510 : 0x419740))(c);
    field<uintptr_t>(c, 0) = field<uintptr_t>(donor, 0);
    ExoString name{tag, uint32_t(strlen(tag) + 1)};
    reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, const ExoString*, int, int)>(va(0x40f620))(p, c, &name, 0,
                                                                                                        1);
    if (field<int>(c, 0x54) != field<int>(donor, 0x54) || !valid(rect(c)) || field<uintptr_t>(c, 0x18)) {
        kja_gui03::destroy_control(c);
        return 0;
    }
    visible(c, false);
    return c;
}
inline void rollback(Page& s) {
    // Load-time failures only: native EndLoad has not resolved navigation yet.
    if (s.appended) {
        auto list = field<uintptr_t>(s.p, 0x24);
        for (int i = 0; i < s.appended; ++i)
            if (field<uintptr_t>(list, (s.native_count + i) * 4) != s.made[i]) return;
        for (int i = 0; i < s.appended; ++i) field<uintptr_t>(list, (s.native_count + i) * 4) = 0;
        field<int>(s.p, 0x28) = s.native_count;
    }
    for (int i = 0; i < s.allocated; ++i) kja_gui03::destroy_control(s.made[i]);
    s = Page{};
}
inline bool load(uintptr_t p) {
    if (!enabled) return false; // 0 = byte-for-byte legacy GUI03/DUELCAM path.
    if (state(p)) return true;
    Page* slot = nullptr;
    for (auto& s : pages)
        if (!s.p) {
            slot = &s;
            break;
        }
    if (!slot) {
        diagnostic("refuse", "page-slots", p, {}, viewport(p));
        return true;
    }
    auto& s = *slot;
    s.p = p;
    s.instance = ++next_instance;
    int control = -1;
    const char* phase = "qualify";
    LARGE_INTEGER started{};
    QueryPerformanceCounter(&started);
    __try {
        const char* why = faulted || kja_gui03::faulted ? "faulted" : qualify(p, s);
        if (!live_read || !live_toggle) why = "settings-unavailable";
        if (why) {
            diagnostic("refuse", why, p, s.layout.entry, viewport(p));
            s = Page{};
            return true;
        }
        for (int i = 0; i < made_count; ++i) {
            control = i;
            phase = "clone";
            const bool row = i >= first_row && i < first_row + slots;
            const char* tag = row             ? "CB_DISABLEMOVE"
                              : i == heading  ? "LBL_TITLE"
                              : i == previous ? "BTN_MOUSE"
                              : i == next     ? "BTN_KEYMAP"
                                              : "BTN_BACK";
            const uintptr_t donor = p + (row             ? 0x2080
                                         : i == heading  ? 0x1b0
                                         : i == previous ? 0xb58
                                         : i == next     ? 0x988
                                                         : 0x5e8);
            auto c = clone(p, tag, donor, row ? 0 : i == heading ? 2 : 1);
            if (!c) RaiseException(0xe0421301, 0, 0, nullptr);
            s.made[i] = c;
            ++s.allocated;
            field<int>(c, 0x54) = s.native_count + i;
            field<int>(c, 0x5c) = -1;
            if (i != heading) {
                phase = "callbacks";
                reg(c, 0x27, p, reinterpret_cast<uintptr_t>(&clicked));
                reg(c, 0x2d, p, reinterpret_cast<uintptr_t>(&clicked));
                reg(c, 0, p, reinterpret_cast<uintptr_t>(&focused));
                if (!handler_is(c, 0x27, p, reinterpret_cast<uintptr_t>(&clicked)) ||
                    !handler_is(c, 0x2d, p, reinterpret_cast<uintptr_t>(&clicked)) ||
                    !handler_is(c, 0, p, reinterpret_cast<uintptr_t>(&focused)))
                    RaiseException(0xe0421302, 0, 0, nullptr);
                field<int>(c, 0x60) = field<int>(c, 0x64) = field<int>(c, 0x68) = field<int>(c, 0x6c) = -1;
            }
            phase = "place";
            const Rect r = row             ? s.layout.rows[i - first_row]
                           : i == heading  ? s.layout.heading
                           : i == previous ? s.layout.previous
                           : i == next     ? s.layout.next
                                           : s.layout.entry;
            place(c, r);
        }
        control = heading;
        phase = "title";
        set_text(s.made[heading] + 0xf0, "Kotor Academy");
        place(s.made[heading], s.layout.heading);
        set_text(s.made[entry] + 0x178, "Kotor Academy");
        place(s.made[entry], s.layout.entry);
        set_text(s.made[previous] + 0x178, "Previous options");
        set_text(s.made[next] + 0x178, "Next options");
        phase = "append";
        for (int i = 0; i < made_count; ++i) {
            control = i;
            reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t)>(va(0x40fd80))(p, s.made[i]);
            if (member(p, s.made[i])) ++s.appended;
            if (field<int>(p, 0x28) != s.native_count + s.appended || !owned(s, s.made[i]))
                RaiseException(0xe0421303, 0, 0, nullptr);
        }
        visible(s.made[entry], true);
        diagnostic("bind", "entry-native-clone", p, s.layout.entry, s.viewport);
        diagnostic("bind", "page-list", p, s.layout.body, s.viewport);
        diagnostic("bind", "description-native-scroll", p, s.layout.description, s.viewport);
        LARGE_INTEGER ended{}, frequency{};
        if (QueryPerformanceCounter(&ended) && QueryPerformanceFrequency(&frequency) && frequency.QuadPart > 0) {
            char timing[110];
            _snprintf_s(timing, _TRUNCATE, "OPTIONSTRIAL156 menu_bind_us=%.1f controls=%d",
                        1.0e6 * double(ended.QuadPart - started.QuadPart) / double(frequency.QuadPart), s.appended);
            note(timing);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        char reason[96];
        _snprintf_s(reason, _TRUNCATE, "clone-transaction-%s-control-%d-code-%08lx", phase, control,
                    GetExceptionCode());
        diagnostic("refuse", reason, p, s.layout.entry, viewport(p));
    }
    __try {
        rollback(s);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("OPTMENU13P rollback fault; fallback=F10/kja_camdist");
    }
    return true;
}
inline bool tick(uintptr_t p) {
    if (!enabled) return false;
    __try {
        auto s = state(p);
        if (!s || s->prepared_destroy) return true;
        if (faulted || kja_gui03::faulted) {
            refuse(*s, "faulted");
            return true;
        }
        if (s->refused) return true;
        const Rect pr = rect(p), vp = viewport(p);
        if (memcmp(&pr, &s->panel, sizeof(Rect)) || memcmp(&vp, &s->viewport, sizeof(Rect))) {
            refuse(*s, "resolution-changed-reopen-menu");
            return true;
        }
        for (int i = 0; i < s->native_count; ++i) {
            if (s->native[i].c == p + 0x68) continue; // description height is native scrolling content
            Rect r = rect(s->native[i].c);
            if (memcmp(&r, &s->native[i].r, sizeof(Rect))) {
                refuse(*s, "native-geometry-changed");
                return true;
            }
        }
        if (s->open && ((camera_read && s->cm != camera_read()) || s->live != (live_read() ? 1 : 0) ||
                        (extra_read && (s->extra[0] != extra_read(2) || s->extra[1] != extra_read(3) ||
                                        s->extra[2] != extra_read(4)))))
            label_rows(*s);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
        note("OPTMENU13P refresh fault; fallback=F10/kja_camdist");
    }
    return true;
}
inline bool destroy(uintptr_t p, bool after) {
    auto* s = state(p);
    if (!s) return false;
    if (!after) {
        // Only bridge state is live here. Stock Default, focus and description widgets are already destroyed. Base
        // panel removal can still dispatch through a clone.
        s->prepared_destroy = true;
        trace_page("before_native_base", *s);
        return true;
    }
    if (!s->prepared_destroy) return false;
    trace_page("after_native_base", *s);
    for (int i = s->allocated - 1; i >= 0; --i) {
        __try {
            kja_gui03::destroy_control(s->made[i]);
        } __except (kja_gui03::trace_destroy_exception(p, "clone_release", i, GetExceptionInformation())) {}
    }
    trace_page("owned_clones_released", *s);
    *s = Page{};
    return true;
}
inline void install(bool on, const char* campaign_name) {
    enabled = on;
    campaign = campaign_name;
    kja_gui03::page_load = &load;
    kja_gui03::page_tick = &tick;
    kja_gui03::page_destroy = &destroy;
    kja_gui03::page_ready = &ready;
}
inline void trace_boot_settings() {
    const auto stored = sboption01::preferences();
    const auto admitted = sboption01::jka_selected() ? stored : sboption01::Options{};
    char message[380];
    _snprintf_s(message, _TRUNCATE,
                "OPTIONEXIT162 boot host=%s menu=%d hooks=%d live=%d blocking=%d "
                "guard_available=%d camera_distance_cm=%d camera_presets=%d height_cm=%d shoulder_cm=%d "
                "travel_available=%d stored_battles=%d stored_encounters=%d jka=%d gate_battles=%d gate_encounters=%d",
                campaign, int(enabled), int(kja_gui03::installed), int(live_read && live_read()), blocking.current(),
                int(blocking.available()), camera_read ? camera_read() : -1, int(extra_enabled),
                extra_read ? extra_read(2) : 0, extra_read ? extra_read(3) : 0, int(sboption01::available()),
                int(stored.battles), int(stored.random), int(sboption01::jka_selected()),
                int(admitted.kja_space_battles_enabled()), int(admitted.kja_space_encounters_enabled()));
    note(message);
}
}
