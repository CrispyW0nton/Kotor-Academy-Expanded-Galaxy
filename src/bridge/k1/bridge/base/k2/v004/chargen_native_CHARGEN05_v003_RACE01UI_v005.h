#include "ccui02_policy_v001.h"
#include "hairswap_HAIRSWAP01_v002.h" // (CCZABHAIR13M): creator GUI-creature record + new-game hand-off
#pragma once
// Nothing else changed; same namespace and hook sites, so the bridge includes exactly ONE CHARGEN header.
//
// Versioned successor of chargen_native_CHARGEN05_v001.h (unchanged; same namespace, so the bridge includes exactly ONE
// CHARGEN header: cards/CHARGEN05_integration_v002.patch swaps the CHARGEN02 include and init for this one; all hook
// the same five sites).
//
//  - CCCAM02 keeps the native portrait lens and hook orientation in both modes. The live portrait window, current FF/FE
//    models and named anatomy determine the shot.
//  - Two rows in the portrait box (plan_strips) instead of seven over the head window: option row = which axis, value
//    row = its value. An arrow pair with nothing to step gets the native disabled state (CSWGuiButton::SetEnabled
//    vt+0x88
//    0x0041A210: no hilight, no 0x27 click) and is hidden (control flag 2), so no inert arrow is ever shown.
//
// UI fidelity: the overhaul stays K2's own portrait panel (CSWGuiPortraitCharGen, PORTCUST_p): same screen and flow
// (Quick/Custom -> Portrait -> Accept/Back), same panel art, 3D preview and portrait image in their vanilla places,
// native head/portrait arrows. Each new axis is a row "[<] Label: value [>]" made of RUNTIME CLONES of the panel's own
// controls through CSWGui::BindControl 0x0040F620 from the in-memory PORTCUST_p layout: BTN_ARRL and BTN_ARRR
// (CSWGuiButton: uibit_arrow_l/r fill, teal border colour, beige hilight, pulsing) and SUB_TITLE_LBL (CSWGuiLabel:
// uibit_brdr_16w* frame, dialogfont16x16, teal text, centred). No GUI file, texture, font or TLK is replaced and
// nothing is drawn by this code: the engine draws the clones exactly like the vanilla controls. Clicks play the native
// arrow sound (CSWGuiManager::PlayGuiSound 0x004122A0 index 1, the same call 0x00917CE7 makes for the portrait arrows).
// Layout: kja_chargen5::plan_strips (core) from the live native rects; any overlap or missing anchor = the panel stays
// native ("no qualified free control strip").
//
// Default OFF: the bridge installs nothing unless [kja] chargen_v2=1 in kja_bridge.ini AND the catalog parses. Every
// hook is fail-open (a fault disables the feature and hands the event to the native handler). Game thread only,
// pointers re-resolved on every callback, SEH around every native touch, no file/table/GUI/script/save is written by
// this code.
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <cmath>
#include <fstream>
#include <iterator>
#include "chargen_core_CHARGEN05_v002_RACE01UI_v003.h"
#include "c4_preview_framing_v023.h"
#include "chargen_camera_view_CCCAM02_v003.h" // Body framing through the camera attachment + creature-anchored drag pivot
#include "chargen_axis_variant_RACE01_v003.h"
#include "racial_traits_RACEBUFF01_v001.h"

// One log line per CHARGEN05 axis/value step. The line names the control that stepped (option row = which axis, value
// row = that axis' value, the portrait arrows when they drive the Head axis, or the native portrait arrows on a KOTOR
// head), the direction, the axis, the row texts exactly as drawn, whether the preview changed, the applied appearance
// row, the full choice tuple and the session refusal, e.g. CHARGEN05 step src=value dir=+1 axis=markings option="Marks"
// value="Marks: Iridonian" changed=1 row=794 choice=3.1.0.0.0.2.4.1 refusal=none Pure formatting on chargen_core types
// (no Win32, no native calls), shared by chargen_native_CHARGEN05_v003.h and the tests.

#include "wholebody_apply_probe_WHOLEBODY_REACH02_v001.h"
#include <cstdio>
#include <string>

namespace kja_chargen5 {
enum class StepSource : int { option = 0, value = 1, portrait = 2, native_portrait = 3 };
inline const char* step_source_name(StepSource s) {
    static const char* n[] = {"option", "value", "portrait", "native_portrait"};
    const int i = int(s);
    return i >= 0 && i < 4 ? n[i] : "?";
}
// Quotes in catalog text become apostrophes so the line stays one quoted field per value (grep-friendly).
inline std::string step_quote(std::string s) {
    for (auto& ch : s)
        if (ch == '"' || ch == '\r' || ch == '\n') ch = '\'';
    return s;
}
inline std::string step_line(const Catalog& c, StepSource src, int dir, int axis, const Choice& s, const Recipe* r,
                             bool changed, int applied_row, Refusal why) {
    char b[512];
    if (src == StepSource::native_portrait) {
        snprintf(b, sizeof(b), "CHARGEN05 step src=%s dir=%+d axis=portrait changed=native", step_source_name(src),
                 dir);
        return b;
    }
    const std::string option = step_quote(option_text(c, axis));
    const std::string value = axis >= 0 && axis < axis_count ? step_quote(row_text(c, axis, s, r)) : std::string();
    snprintf(b, sizeof(b),
             "CHARGEN05 step src=%s dir=%+d axis=%s option=\"%s\" value=\"%s\" changed=%d row=%d "
             "choice=%d.%d.%d.%d.%d.%d.%d.%d refusal=%s",
             step_source_name(src), dir, axis_key(axis), option.c_str(), value.c_str(), int(changed), applied_row, s[0],
             s[1], s[2], s[3], s[4], s[5], s[6], s[7], name(why));
    return b;
}
} // namespace kja_chargen5

#ifndef KJA_CHARGEN5_ADDRESS
#define KJA_CHARGEN5_ADDRESS(x) (x)
#endif
namespace kja_chargen5 {
constexpr uintptr_t va(uintptr_t n) {
    return KJA_CHARGEN5_ADDRESS(n);
}
template <class T> inline T& at(uintptr_t p, unsigned o = 0) {
    return *reinterpret_cast<T*>(p + o);
}

// Retail addresses (exact EXE 306f3cf9..., Steam 817494 code VAs; cards/CHARGEN02_report.md section 3 plus this
// feature's research/chargen_overhaul_v001/code-schema-v2/REPORT.md section "RE").
namespace addr {
constexpr uintptr_t portrait_vt = 0x9aaba4, button_vt = 0x987a1c, label_vt = 0x9878bc, rules = 0xa1b4d0,
                    resman = 0xa1b490;
constexpr uintptr_t draw = 0x918730, input = 0x917c80, stop_load = 0x40f5a0, panel_dtor = 0x40e860, finish = 0x907340;
constexpr uintptr_t update_appearance = 0x76d200, column_index = 0x71aef0, string_entry = 0x71b1d0, exo_dtor = 0x733780,
                    exists = 0x711ed0;
constexpr uintptr_t set_text = 0x416e30, register_handler = 0x418af0, bind_control = 0x40f620, add_control = 0x40fd80,
                    set_fill_image = 0x414840;
constexpr uintptr_t button_ctor = 0x41a510, label_ctor = 0x419740, operator_new = 0x919723, play_sound = 0x4122a0,
                    button_enable = 0x41a210;
constexpr uintptr_t normalize = 0x514340, pitch = 0x515dd0, yaw = 0x515d50, quat = 0x515620;
constexpr uintptr_t site_load = 0x917636, site_destroy = 0x917c21, slot_draw = 0x9aabd8, slot_input = 0x9aabe0,
                    site_finish = 0x91650d;
}
// CSWGuiPortraitCharGen (0x1CF8 bytes) members, from the constructor 0x00916EF0 BindControl order (PORTCUST_p tags).
namespace panel {
constexpr unsigned manager = 0x1c, controls = 0x24, control_count = 0x28, width = 0xc, height = 0x10, creature = 0x68;
constexpr unsigned title = 0x70, sub_title = 0x1b8, portrait = 0x300,
                   portrait_image = 0x374; // LBL_PORTRAIT +0x74 border params
constexpr unsigned bevel_l = 0x448, bevel_m = 0x590, bevel_r = 0x6d8, bevel_t = 0x820, bevel_b = 0x968,
                   view = 0xab0; // LBL_HEAD 3D view
constexpr unsigned accept = 0xb44, back = 0xd14, arrow_r = 0xee4, arrow_l = 0x10b4, bars = 0x1284,
                   bar_size = 0x148; // LBL_BAR1..8
constexpr unsigned portraits = 0x1cc4, portrait_count = 0x1cc8, appearances = 0x1cd0, appearance_count = 0x1cd4,
                   index = 0x1cec, original_portrait = 0x1cf0;
constexpr unsigned camera = 0xab0 + 0x78;
inline unsigned bar(int n) {
    return bars + unsigned(n - 1) * bar_size;
} // LBL_BAR7 = bar(7) (0x1a34), LBL_BAR8 = bar(8) (0x1b7c)
}
namespace creature {
constexpr unsigned descriptor = 0x224, stats = 0x310, actor = 4, set_portrait = 0xf4, portrait_resref = 0x148;
}
namespace stats {
constexpr unsigned sex = 0x31, appearance = 0x94, portrait = 0x124;
} // 0x9B Appearance_Head is never written
namespace control {
constexpr unsigned label_text = 0xf0, button_text = 0x178, label_size = 0x148, button_size = 0x1d0;
}

inline kja_chargen_choices::ExtraAxisHost race_extra_axes;
inline kja_chargen_choices::ChoiceHandoff race_choices;
inline kja_chargen_lifecycle::Lifecycle race_lifecycle(race_choices);
inline bool race_handoff_requested = false, race_exact_exe = false, race_modrt_enabled = false;
inline bool (*race_probe)(bool& saved, bool& vm_idle) = nullptr;
inline bool (*race_player_probe)(uint32_t player) = nullptr;

inline bool race_ui_enabled = false;
inline bool race_variant_requested = false, race_variant_registered = false;
inline kja_chargen_choices::VariantTable race_variant_table;
inline kja_chargen_choices::VariantAxis race_variant_axis;
// Startup-only request. The sidecar's separate release flags still gate every species.
inline void configure_race_variants(bool requested) {
    race_variant_requested = requested;
}
inline bool racial_catalog_ready = false;
inline bool configure_racial_catalog(const wchar_t* file) {
    std::ifstream f(file, std::ios::binary);
    if (!f) return false;
    const std::string b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    racial_catalog_ready = sha256_hex(b.data(), b.size()) == kja_racial::catalog_sha;
    return racial_catalog_ready;
}
inline Catalog recipes;
inline Session session;
inline DWORD thread = 0;
inline bool installed = false, faulted = false;
inline bool k1_human_portraits = false;
inline CreatorAllowlist creator_allowlist;
// Call before install. Provider registration is allowed before a portrait session begins.
inline void configure_race_ui(bool enabled) {
    race_ui_enabled = enabled;
    if (enabled) {
        session.bind_extras(race_extra_axes, race_choices);
        if (race_handoff_requested) session.bind_lifecycle(race_lifecycle);
    } else {
        session.end_extras(true);
        session.extra_host = nullptr;
        session.choice_handoff = nullptr;
        session.lifecycle = nullptr;
    }
}
// Native arming remains default-off and reduced provenance requires integrator L1-L9.
inline void (*report)(const char*) = nullptr;
inline void note(const char* text) {
    if (report) report(text);
}
inline void notef(const char* fmt, ...) {
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    note(b);
}
constexpr int max_row_controls = ui_rows;
// CHARGEN07B restores the preview transform before native lifecycle mutations.
inline void (*preview_drag_restore)(uintptr_t) = nullptr;
inline void restore_preview_drag(uintptr_t p) {
    if (preview_drag_restore) preview_drag_restore(p);
}
struct Vec {
    float x, y, z;
};
struct Quat {
    float x, y, z, w;
};
struct CameraSave {
    kja_cccam02::ViewState view{};
    float applied_distance = 0;
    bool requested = false, body = false, dirty = true, report = true, active = false, refused = false;
    uintptr_t cam = 0, follow = 0, cc = 0;
    uint32_t actor = 0;
    float lens = 0, head_depth = 0;
    uintptr_t main = 0, head = 0;
    kja_cccam02::V3 offset{};
    bool applied_body = false;
};
struct Controls {
    uintptr_t panel = 0;
    int rows = 0;
    uintptr_t left[max_row_controls]{}, label[max_row_controls]{}, right[max_row_controls]{};
    uintptr_t random = 0;
    uint64_t generation = 0;
    CameraSave camera{};
};
inline Controls controls[4]{};
inline uint64_t next_generation = 0, begin_refused_generation = 0;
inline uintptr_t remap_panel = 0;
inline int remap_restore = -1; // constructor portrait remap (see remap_portrait)
inline Controls* controls_for(uintptr_t p) {
    if (!p) return nullptr;
    for (auto& c : controls)
        if (c.panel == p) return &c;
    return nullptr;
}
inline bool on_thread() {
    return installed && !faulted && thread && GetCurrentThreadId() == thread;
}
// Session 4 dormant L9 fallback. No installer, detour, GUI code, or call site invokes this callback. A future
// HOOKREG-approved owner must invoke it BEFORE the class-select constructor at the proposed main-menu call 0x008823EB.
inline bool race_chargen_entry_invalidate = false;
inline void configure_race_chargen_entry_invalidate(bool requested) {
    race_chargen_entry_invalidate = requested;
}
inline bool chargen_entry_observed() {
    if (!race_chargen_entry_invalidate || !race_ui_enabled || !race_exact_exe || !on_thread()) return false;
    __try {
        race_lifecycle.invalidate("chargen_entry");
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        race_handoff_requested = false;
        race_lifecycle.abort_dispatch("chargen_entry_fault");
        return false;
    }
}
inline bool lifecycle_probe(bool& saved, bool& idle) {
    if (!on_thread() || !race_probe) return false;
    __try {
        return race_probe(saved, idle);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline bool qualified() {
    bool saved = false, idle = false;
    return race_ui_enabled && race_handoff_requested && race_exact_exe && race_modrt_enabled && on_thread() &&
           lifecycle_probe(saved, idle);
}
inline kja_chargen_choices::ChoiceHandoff& owner() {
    return race_choices;
}
inline const kja_chargen_lifecycle::EngageContext* current_engage() {
    return race_lifecycle.current_engage();
}
inline void configure_race_handoff(bool requested, bool exact, bool modrt, bool (*probe)(bool&, bool&),
                                   bool (*player_probe)(uint32_t) = nullptr) {
    race_handoff_requested = requested;
    race_exact_exe = exact;
    race_modrt_enabled = modrt;
    race_probe = probe;
    race_lifecycle.log = report;
    race_player_probe = player_probe;
    if (requested && race_ui_enabled)
        session.bind_lifecycle(race_lifecycle);
    else
        session.lifecycle = nullptr;
    if (!requested) race_lifecycle.set_qualified(false);
}
// Consumer adapters register one idempotent binder here before the first portrait session. It is retried on qualified
// game-thread frames, never from DLL init.
using LifecycleBinder = bool (*)(void*, kja_chargen_lifecycle::Lifecycle&);
struct Binder {
    void* context = nullptr;
    LifecycleBinder fn = nullptr;
    bool bound = false;
};
inline Binder lifecycle_binders[2]{};
inline bool lifecycle_announced = false;
inline bool add_lifecycle_binder(kja_chargen_choices::Consumer kind, void* p, LifecycleBinder fn) {
    const unsigned i = unsigned(kind);
    if (i < 1 || i > 2 || !fn || race_choices.armed()) return false;
    auto& b = lifecycle_binders[i - 1];
    if (b.fn) return b.fn == fn && b.context == p;
    b = {p, fn, false};
    return true;
}
inline void lifecycle_tick_impl(uint32_t before, uint32_t after, const char* module, uint32_t player, bool protagonist,
                                bool safe) {
    bool saved = false, idle = false;
    const bool q = race_ui_enabled && race_handoff_requested && race_exact_exe && race_modrt_enabled && on_thread() &&
                   lifecycle_probe(saved, idle);
    race_lifecycle.set_qualified(q);
    if (q && !race_choices.armed())
        for (auto& b : lifecycle_binders)
            if (b.fn && !b.bound) b.bound = b.fn(b.context, race_lifecycle);
    unsigned sinks = 0;
    for (unsigned i = 0; i < 2; ++i)
        if (lifecycle_binders[i].bound) sinks |= 1u << (i + 1);
    if (q && sinks == 6 && !lifecycle_announced) {
        lifecycle_announced = true;
        notef("RACE01-UI lifecycle qualified=1 sinks=0x%02x", sinks);
    }
    kja_chargen_lifecycle::Frame f;
    f.engages_before = before;
    f.engages_after = after;
    f.module = module ? module : "";
    f.player_id = player;
    f.qualified = q;
    f.save_load = saved;
    f.vm_idle = idle;
    // A controlled companion is not the Exile. The injected exact-EXE predicate resolves the current server creature's
    // GetIsPC flag under this tick's SEH.
    f.protagonist = q && protagonist && race_player_probe && race_player_probe(player);
    f.safe = safe;
    race_lifecycle.tick(f);
}
inline void lifecycle_tick(uint32_t before, uint32_t after, const char* module, uint32_t player, bool protagonist,
                           bool safe) {
    if (installed && GetCurrentThreadId() == thread)
        kja_hairswap_native::handoff_tick(player, protagonist, safe, module);
    if (!race_handoff_requested || !on_thread()) return;
    __try {
        lifecycle_tick_impl(before, after, module, player, protagonist, safe);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        race_handoff_requested = false;
        race_lifecycle.abort_dispatch("tick_fault");
    }
}
inline bool member(uintptr_t p, uintptr_t c) {
    if (!c || at<uintptr_t>(c, 0x38) != p || at<uintptr_t>(c, 0x18)) return false;
    const int id = at<int>(c, 0x54), n = at<int>(p, panel::control_count);
    const auto list = at<uintptr_t>(p, panel::controls);
    return id >= 0 && id < n && n <= 128 && list && at<uintptr_t>(list, unsigned(id) * 4) == c;
}
inline Rect rect_of(uintptr_t c) {
    return at<Rect>(c, 4);
} // CSWGuiControl extent (panel-local)
inline void place(uintptr_t c, const Rect& r) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, const Rect*)>(at<uintptr_t>(at<uintptr_t>(c), 4))(c, &r);
}

// native tables and resources
struct Exo {
    char* text = nullptr;
    uint32_t n = 0;
};
inline uintptr_t rules_table(unsigned offset) {
    const auto r = at<uintptr_t>(va(addr::rules));
    const auto a = r ? at<uintptr_t>(r, 0x130) : 0;
    return a ? at<uintptr_t>(a, offset) : 0;
}
inline uintptr_t table_of(int which) {
    return rules_table(which == heads ? 0x114u : (which == portraits ? 0x40u : 0x10u));
} // 006ECA0D, 006E9E4D
// SEH-only helper (no C++ objects). 0 = read (empty cell -> ""), -1 = column absent / value too long, -2 = fault.
inline int raw_cell(uintptr_t table, int row, const char* col, char (&out)[256]) {
    out[0] = 0;
    Exo key{const_cast<char*>(col), uint32_t(strlen(col))}, value{};
    int result = -1;
    __try {
        if (reinterpret_cast<int(__thiscall*)(uintptr_t, const Exo*)>(va(addr::column_index))(table, &key) >= 0) {
            reinterpret_cast<bool(__thiscall*)(uintptr_t, int, const Exo*, Exo*)>(va(addr::string_entry))(table, row,
                                                                                                          &key, &value);
            if (!value.text)
                result = 0;
            else {
                const size_t n = strnlen(value.text, 256);
                if (n < 256) {
                    memcpy(out, value.text, n + 1);
                    result = 0;
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        result = -2;
    }
    __try {
        if (value.text) reinterpret_cast<void(__thiscall*)(Exo*)>(va(addr::exo_dtor))(&value);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        result = -2;
    }
    return result;
}
// CExoResMan::Exists(this=[0x00A1B490], CResRef*, type, 0) as called at 0x0085B37F (TGA type 3 / TPC 0xBBF probes).
inline int raw_exists(const char* lower_resref, uint16_t type) {
    char ref[16]{};
    const size_t n = strnlen(lower_resref, 17);
    if (!n || n > 16) return 0;
    memcpy(ref, lower_resref, n);
    int result = 0;
    __try {
        const auto rm = at<uintptr_t>(va(addr::resman));
        if (rm)
            result = reinterpret_cast<int(__thiscall*)(uintptr_t, const void*, uint32_t, int*)>(va(addr::exists))(
                         rm, ref, type, nullptr) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        result = -2;
    }
    return result;
}
struct NativeRes {
    bool rows(int which, int& n) {
        const auto t = table_of(which);
        if (!t) return false;
        n = at<int>(t, 0x24);
        return n > 0 && n <= 65535;
    } // C2DA rowCount
    bool cell(int which, int row, const std::string& col, std::string& out) {
        char b[256];
        if (raw_cell(table_of(which), row, col.c_str(), b) != 0) return false;
        out = b;
        return true;
    }
    bool exists(const std::string& resref, uint16_t type) { return raw_exists(resref.c_str(), type) == 1; }
};

// panel snapshot
inline bool ours_intact(uintptr_t p, const Controls& c) {
    for (int i = 0; i < c.rows; ++i)
        if (!member(p, c.left[i]) || !member(p, c.label[i]) || !member(p, c.right[i])) return false;
    return c.rows > 0;
}
inline bool snapshot_raw(uintptr_t p, NativeState& n) {
    auto c = controls_for(p);
    if (!c || at<uintptr_t>(p) != va(addr::portrait_vt) || !ours_intact(p, *c)) return false;
    const auto cc = at<uintptr_t>(p, panel::creature), st = cc ? at<uintptr_t>(cc, creature::stats) : 0,
               desc = cc ? at<uintptr_t>(cc, creature::descriptor) : 0;
    const int count = at<int>(p, panel::portrait_count), apps_count = at<int>(p, panel::appearance_count),
              index = at<int>(p, panel::index);
    const auto portraits = at<uintptr_t>(p, panel::portraits), apps = at<uintptr_t>(p, panel::appearances);
    if (!cc || !st || !desc || !portraits || !apps || count < 1 || count > 1024 || apps_count != count || index < 0 ||
        index >= count)
        return false;
    const int sex = at<uint8_t>(st, stats::sex);
    if (sex > 1) return false;
    n.identity = {p, cc, st, desc, portraits, apps, c->generation, at<uint32_t>(cc, creature::actor), count, sex};
    n.index = index;
    n.portrait = int(at<uint32_t>(portraits, unsigned(index) * 4) & 0xffff);
    n.base = int(at<uint32_t>(apps, unsigned(index) * 4) & 0xffff);
    n.appearance = at<uint16_t>(st, stats::appearance);
    n.portrait_id = at<uint16_t>(st, stats::portrait);
    memcpy(n.descriptor.data(), reinterpret_cast<const void*>(desc), n.descriptor.size());
    return true;
}
inline void set_text(uintptr_t params, const char* text) {
    Exo value{const_cast<char*>(text), uint32_t(strlen(text) + 1)};
    reinterpret_cast<void(__thiscall*)(uintptr_t, const Exo*)>(va(addr::set_text))(params, &value);
}
inline void play_arrow_sound(uintptr_t p) {
    const auto m = at<uintptr_t>(p, panel::manager);
    if (m) reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(va(addr::play_sound))(m, 1);
}
// SetPortraitId (creature vt+0xF4, 0x00771050) and the LBL_PORTRAIT image refresh exactly as RefreshPortraitPreview
// does it (0x00918608..0x0091863D: resref = creature vt+0x148(&tmp,0); CSWGuiBorderParams::SetFillImage(panel+0x374,
// resref, 0)).
inline bool set_portrait_raw(uintptr_t p, uint16_t id, bool image) {
    const auto cc = at<uintptr_t>(p, panel::creature);
    if (!cc) return false;
    const auto vt = at<uintptr_t>(cc);
    reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t)>(at<uintptr_t>(vt, creature::set_portrait))(cc, id);
    if (image) {
        alignas(4) char ref[16]{};
        const auto res = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, void*, int)>(
            at<uintptr_t>(vt, creature::portrait_resref))(cc, ref, 0);
        if (res)
            reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, int)>(va(addr::set_fill_image))(
                p + panel::portrait_image, res, 0);
    }
    const auto st = at<uintptr_t>(cc, creature::stats);
    return st && at<uint16_t>(st, stats::portrait) == id;
}
#include "chargen_portrait_CCCAM02_v002.inl"
// Native disabled state for an arrow clone: CSWGuiButton::SetEnabled (vt+0x88, verified to be 0x0041A210) clears flag 8
// (no selection, no 0x27 click: CSWGuiControl::HandleLMouseUp/GetIsSelectable) and drops the hilight; flag 2 (visible)
// hides it (HitTestMouse ignores it too). Both are put back when the axis is live again.
inline void set_arrow(uintptr_t c, bool on) {
    if (!c) return;
    uint32_t& f = at<uint32_t>(c, 0x48);
    const bool now = (f & 8u) && (f & 2u);
    if (now == on) return;
    const auto fn = at<uintptr_t>(at<uintptr_t>(c), 0x88);
    if (fn == va(addr::button_enable))
        reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(fn)(c, on ? 1 : 0);
    else
        f = on ? (f | 8u) : (f & ~8u);
    f = on ? (f | 2u) : (f & ~2u);
}
inline void arrows_raw(uintptr_t p, bool option, bool value) {
    auto c = controls_for(p);
    if (!c || c->rows != ui_rows) return;
    set_arrow(c->left[0], option);
    set_arrow(c->right[0], option);
    set_arrow(c->left[1], value);
    set_arrow(c->right[1], value);
}
// Fault paths: hide every arrow of the panel's rows and give the native portrait arrows back (SEH-only; never throws).
inline void arrows_off(uintptr_t p) {
    __try {
        if (auto c = controls_for(p))
            if (ours_intact(p, *c)) {
                arrows_raw(p, false, false);
                if (member(p, c->random)) set_arrow(c->random, false);
            }
        if (at<uintptr_t>(p) == va(addr::portrait_vt)) {
            set_arrow(p + panel::arrow_l, true);
            set_arrow(p + panel::arrow_r, true);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
inline void native_input(uintptr_t p, unsigned event, int down) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, unsigned, int)>(va(addr::input))(p, event, down);
}

// Transient portrait/appearance list entries used only for the duration of the native accept call (00917F10 reads
// portraits[index] into SetPortraitId and apps[index] into stats+0x94), restored right after (fault path included).
struct Pending {
    uintptr_t apps = 0, portraits = 0;
    unsigned index = 0;
    uint32_t app_value = 0, portrait_value = 0;
    bool armed = false;
};
inline Pending pending{};
inline bool in_native = false;
inline void restore_pending() {
    if (pending.armed) {
        at<uint32_t>(pending.apps, pending.index * 4) = pending.app_value;
        at<uint32_t>(pending.portraits, pending.index * 4) = pending.portrait_value;
        pending.armed = false;
    }
}

#include "c4_wookiee_native_v020.h"

#include "chargen_appearance_transaction_CHARGEN06_v001.h"
inline kja_chargen6::AppearanceTransaction<NativeState> appearance_transaction;
inline uintptr_t quarantined_creature = 0;
inline uintptr_t panel_creature_safe(uintptr_t p) {
    __try {
        return at<uintptr_t>(p, panel::creature);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
inline bool render_body_ready(uintptr_t p) {
    __try {
        const auto cc = at<uintptr_t>(p, panel::creature);
        if (!cc) return false;
        if (appearance_transaction.blocked && quarantined_creature == cc) return false;
        const auto ab = at<uintptr_t>(cc, 0x68);
        if (!ab) return false;
        return reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(at<uintptr_t>(at<uintptr_t>(ab), 8))(
                   ab, 0xffu) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void panel_only_draw(uintptr_t p, float dt) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, float)>(va(0x40ec90))(p, dt);
}
#include "main_description_native_v001.inl"
#include "wholebody_idle_native_v001.inl"
inline void __fastcall main_draw(uintptr_t p, uintptr_t, float dt) {
    main_description_safe(p);
    if (on_thread()) kja_hairswap_cg::main_model(p); // The main creation-screen model keeps the committed style
    ensure_wholebody_idle(p, false);
    if (!render_body_ready(p)) {
        panel_only_draw(p, dt);
        return;
    }
    reinterpret_cast<void(__thiscall*)(uintptr_t, float)>(va(0x907360))(p, dt);
}

inline uint64_t preview_apply_frame = 0;
struct NativeIO {
    uintptr_t panel = 0;
    unsigned event = 0;
    int down = 0;
    bool recovered_recipe_failure = false;
    uint64_t apply_started_ms = 0, apply_started_frame = 0;
    unsigned forced_ff = 0;
    bool native_update_ok = false;
    bool choice_failure_recovered() const { return recovered_recipe_failure; }
    const Catalog& catalog() const { return recipes; }
    bool snapshot(NativeState& n) {
        __try {
            return snapshot_raw(panel, n);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    Refusal validate(const Recipe& r) {
        NativeRes t;
        return kja_chargen5::validate(recipes, r, t);
    }
    void preview_refusal(const Choice& s, const Recipe* r, Refusal why, const char* stage) {
        static PreviewRefusalThrottle throttle;
        if (throttle.admit(r ? r->row : -1, int(s[species]), int(why), GetTickCount64()))
            notef("CHARGEN05 preview_refused row=%d species=%s refusal=%s stage=%s", r ? r->row : -1,
                  recipes.axes[species].keys[s[species]].c_str(), name(why), stage);
    }
    // Same call shape as 00906570: UpdateAppearance(descriptor, body|head = 3, 1, 0). CreateBTypeBody 0085CC00 copies
    // [0],[1],+0x14,+0x18,[0x1B] of the passed descriptor into the live one.
    struct ApplyContext {
        uintptr_t creature;
        const Descriptor* descriptor;
    };
    static bool update_thunk(void* value) {
        auto c = static_cast<ApplyContext*>(value);
        return reinterpret_cast<int(__thiscall*)(uintptr_t, const void*, int, int, int)>(va(addr::update_appearance))(
                   c->creature, c->descriptor->data(), 3, 1, 0) != 0;
    }
    bool descriptor_matches(const Descriptor& desired, const Descriptor& actual) const {
        const auto* r = recipes.by_row(row_of(desired));
        return r && r->combined_body() ? wholebody_descriptor_equal(desired, actual) : desired == actual;
    }
    bool apply_raw(const Descriptor& d) {
        native_update_ok = false;
        NativeState now;
        if (!snapshot(now)) return false;
        apply_started_ms = GetTickCount64();
        apply_started_frame = preview_apply_frame;
        forced_ff = 0;
        ApplyContext c{now.identity.creature, &d};
        unsigned long code = 0;
        const bool ok = kja_chargen6::invoke_seh(update_thunk, &c, code);
        native_update_ok = ok;
        if (code)
            notef("CHARGEN06 apply fault code=0x%08lX row=%u; rolling back before UI resumes", code,
                  unsigned(row_of(d)));
        if (!ok) return false;
        const auto* r = recipes.by_row(row_of(d));
        if (!r || !r->combined_body()) return true; // B-type path is unchanged
        return complete_body_preview(d, now.identity) && restart_wholebody_idle(now.identity.creature);
    }
    bool complete_body_preview(const Descriptor& d, const Identity& identity) {
        __try {
            return complete_body_preview_impl(d, identity);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool complete_body_preview_impl(const Descriptor& d, const Identity& identity) {
        NativeState now;
        if (!snapshot(now) || !identity.same(now.identity)) return false;
        const auto* r = recipes.by_row(row_of(d));
        NativeRes res;
        const bool validated = r && r->combined_body() && validate_combined_body(recipes, *r, res) == Refusal::none;
        return complete_preview_ff(
            validated, d, now.descriptor,
            [&](uint32_t part, int force) { return preview_model_slot(now.identity.creature, part, force); },
            forced_ff);
    }
    void failed_apply(const Descriptor& d, bool changed, const NativeState& before) {
        const auto* r = recipes.by_row(row_of(d));
        if (!r || !r->combined_body()) return;
        static PreviewRefusalThrottle throttle;
        if (!throttle.admit(r->row, int(r->choice[species]), 0, GetTickCount64())) return;
        WholebodyApplyFailure q;
        q.row = r->row;
        q.changed = changed;
        q.elapsed_ms = GetTickCount64() - apply_started_ms;
        q.frames = unsigned(preview_apply_frame - apply_started_frame);
        q.forced = forced_ff;
        NativeState now;
        q.snapshot_ok = snapshot(now);
        q.identity_same = q.snapshot_ok && before.identity.same(now.identity);
        q.descriptor_equal = q.snapshot_ok && now.descriptor == d;
        q.native_ok = native_update_ok;
        q.descriptor_owned_equal = q.snapshot_ok && descriptor_matches(d, now.descriptor);
        q.head_byte = q.snapshot_ok ? now.descriptor[field::head] : 0x100;
        q.diff = q.snapshot_ok ? descriptor_difference(d, now.descriptor) : "unavailable";
        NativeRes res;
        q.combined_validated = validate_combined_body(recipes, *r, res) == Refusal::none;
        const int race = recipes.app().column("race");
        if (race >= 0 && size_t(race) < r->cells.size()) q.race = r->cells[size_t(race)];
        if (q.snapshot_ok) q.slots_ok = diagnostic_slots(now.identity.creature, q.slots);
        note(wholebody_apply_failure_line(q).c_str());
    }
    static bool diagnostic_slots(uintptr_t cc, PreviewModelSlots& q) {
        __try {
            q = preview_model_slots(cc);
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool force_rebuild() {
        __try {
            const auto cc = at<uintptr_t>(panel, panel::creature), d = cc ? at<uintptr_t>(cc, creature::descriptor) : 0;
            if (!d) return false;
            at<uint16_t>(d, field::row) = 0xffff;
            return true;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    void verified_apply(const Descriptor& desired) {
        const auto* r = recipes.by_row(row_of(desired));
        if (!r || !r->combined_body()) return;
        static PreviewRefusalThrottle throttle;
        if (!throttle.admit(r->row, int(r->choice[species]), 0, GetTickCount64())) return;
        NativeState now;
        if (!snapshot(now)) return;
        notef(
            "WHOLEBODY_REACH03 apply_verified row=%d changed=1 native_ok=%d descriptor_owned_equal=%d descriptor_equal=%d force_ff=%u diff=%s",
            r->row, int(native_update_ok), int(descriptor_matches(desired, now.descriptor)),
            int(desired == now.descriptor), forced_ff, descriptor_difference(desired, now.descriptor).c_str());
    }
    bool apply(const Descriptor& d) {
        recovered_recipe_failure = false;
        if (const auto* r = recipes.by_row(row_of(d)))
            if (r->combined_body() && validate(*r) != Refusal::none) return false;
        const auto before = appearance_transaction.rollbacks;
        const bool ok = appearance_transaction.apply(*this, d);
        recovered_recipe_failure = !ok && appearance_transaction.rollbacks != before && !appearance_transaction.blocked;
        quarantined_creature = appearance_transaction.blocked ? panel_creature_safe(panel) : 0;
        if (appearance_transaction.rollbacks != before)
            notef("CHARGEN06 rollback %s row=%u; native accept suppressed",
                  appearance_transaction.blocked ? "FAILED; rendering blocked" : "verified",
                  unsigned(row_of(appearance_transaction.good.descriptor)));
        if (ok) verified_apply(d);
        return ok;
    }
    bool models_present() {
        __try {
            return models_present_impl();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool models_present_impl() {
        NativeState now;
        if (!snapshot(now)) return false;
        const auto cc = now.identity.creature;
        const Recipe* r = recipes.by_row(row_of(now.descriptor));
        const auto slots = preview_model_slots(cc, r && r->combined_body());
        if (!r || !r->combined_body())
            return preview_models_ready(recipes, now.descriptor, slots.body_ready, slots.head_present, slots.head_ready,
                                        "", false);
        NativeRes res;
        const bool valid = validate_combined_body(recipes, *r, res) == Refusal::none;
        return preview_models_ready(recipes, now.descriptor, slots.body_ready, slots.head_present, slots.head_ready,
                                    slots.body_name, valid);
    }

    bool write_appearance(uint16_t v) {
        __try {
            NativeState n;
            if (!snapshot(n)) return false;
            at<uint16_t>(n.identity.stats, stats::appearance) = v;
            return at<uint16_t>(n.identity.stats, stats::appearance) == v;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool set_portrait(uint16_t id) {
        __try {
            return set_portrait_raw(panel, id, true);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    bool accept_race(uint16_t row) {
        NativeState n;
        return snapshot(n) && wookiee_native::accept(n, row);
    }
    bool native_accept(uint16_t row, uint16_t portrait) {
        NativeState n;
        if (!snapshot(n)) return false;
        auto& app = at<uint32_t>(n.identity.appearances, unsigned(n.index) * 4);
        auto& por = at<uint32_t>(n.identity.portraits, unsigned(n.index) * 4);
        pending = {n.identity.appearances, n.identity.portraits, unsigned(n.index), app, por, true};
        app = row;
        por = portrait;
        in_native = true;
        native_input(panel, event, down);
        in_native = false;
        restore_pending();
        return true;
    }
    bool native_cancel() {
        in_native = true;
        native_input(panel, event, down);
        in_native = false;
        return true;
    }
    void framing(bool body) {
        auto c = controls_for(panel);
        if (!c) return;
        restore_preview_drag(panel);
        // Session::body also controls native descriptor construction (combined bodies). Camera mode follows the chosen
        // UI mode, not the model's construction.
        const bool view_body =
            Session::body_axis(session.focus) || (session.extra_host && session.extra_host->body(session.focus));
        const bool changed = c->camera.view.request(view_body);
        c->camera.requested = true;
        c->camera.body = view_body;
        c->camera.dirty = true;
        if (changed) c->camera.report = true;
    }
    void status(const Choice& s, const Recipe* r, Refusal why, Phase phase) {
        auto c = controls_for(panel);
        if (!c || c->rows != ui_rows) return;
        const int f = session.focus;
        if (kja_cghair::alias(f)) {
            NativeState n;
            const auto domain = snapshot(n) ? session.hair_domain(*this, n) : kja_cghair::Domain{};
            set_text(c->label[0] + control::label_text, domain.option(f).c_str());
            auto value = domain.value(f);
            if (value.empty() && f == kja_cghair::style_focus) value = recipes.value_name(hair, s[hair]);
            const auto label = domain.option(f) + ": " + value;
            set_text(c->label[1] + control::label_text, label.c_str());
        } else {
            set_text(
                c->label[0] + control::label_text,
                (f >= axis_count && session.extra_host ? session.extra_host->option_text(f) : option_text(recipes, f))
                    .c_str());
            set_text(
                c->label[1] + control::label_text,
                (f >= axis_count && session.extra_host ? session.extra_host->value_text(f) : row_text(recipes, f, s, r))
                    .c_str());
        }
        const bool open = phase == Phase::previewing;
        arrows_raw(panel, open && session.focus_live(*this), open && session.value_live(f));
        if (member(panel, c->random))
            set_arrow(c->random, open && session.creator_group_restricted(s[species], session.original.identity.sex));
        // The native portrait arrows drive the Head axis for species/JKA/variant heads: same rule, no inert arrows.
        // They are native again for KOTOR heads and whenever the session is not previewing (the panel lives for one
        // open only).
        const int retail_set = open ? session.k1_human_headset(recipes, k1_human_portraits) : -1;
        const bool retail_head = retail_set > 0 && s[headsrc] == retail_set;
        const bool heads = retail_head || !(open && session.arrows_drive_head()) || session.live[head];
        set_arrow(panel + panel::arrow_l, heads);
        set_arrow(panel + panel::arrow_r, heads);
        static Refusal last = Refusal::none;
        if (why != Refusal::none && why != last)
            notef("CHARGEN05 refused %s row=%d choice=%d.%d.%d.%d.%d.%d.%d.%d; skipped by the chooser", name(why),
                  r ? r->row : -1, s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7]);
        if (phase == Phase::committed)
            notef("CHARGEN05 accepted row=%d portrait=%d palette=%s profile=%u choice=%d.%d.%d.%d.%d.%d.%d.%d",
                  r ? r->row : -1, r ? wanted_portrait(r, -1) : -1, r ? r->palette.c_str() : "native",
                  r ? r->profile : 0u, s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7]);
        if (phase == Phase::committed && race_ui_enabled && race_choices.staged().valid) {
            const auto& x = race_choices.staged();
            notef("RACE01-UI choices staged epoch=%llu variant=%s outfit=%u saber=%u.%s.%u.%s.%u native_handoff=staged",
                  static_cast<unsigned long long>(x.session_epoch), x.variant.c_str(), x.outfit_id,
                  unsigned(x.saber.form), x.saber.hilt1.c_str(), unsigned(x.saber.colour1), x.saber.hilt2.c_str(),
                  unsigned(x.saber.colour2));
        }
        last = why;
    }
};

// The step just handled, after the session updated its selection/focus/applied row/refusal.
inline void log_step(StepSource src, int dir, int axis, bool changed) {
    if (kja_cghair::alias(axis)) {
        NativeIO io{session.original.identity.panel};
        NativeState n;
        const auto domain = io.snapshot(n) ? session.hair_domain(io, n) : kja_cghair::Domain{};
        notef("CHARGEN05 hair_step src=%s dir=%+d axis=%s value=\"%s\" changed=%d row=%d epoch=%llu",
              step_source_name(src), dir, axis == kja_cghair::style_focus ? "hair_style" : "hair_colour",
              step_quote(domain.value(axis)).c_str(), int(changed), session.applied_row,
              static_cast<unsigned long long>(session.choices_epoch));
        return;
    }

    if (axis >= axis_count && session.extra_host) {
        auto p = session.extra_host->provider(axis);
        notef("RACE01-UI step src=%s dir=%+d axis=%s value=\"%s\" changed=%d row=%d epoch=%llu", step_source_name(src),
              dir, p ? p->key() : "?", step_quote(session.extra_host->value_text(axis)).c_str(), int(changed),
              session.applied_row, static_cast<unsigned long long>(session.choices_epoch));
        return;
    }
    notef("%s", step_line(recipes, src, dir, axis, session.selection, recipes.by_row(session.applied_row), changed,
                          session.applied_row, session.refusal)
                    .c_str());
}
// hook bodies (C++ objects allowed)
inline bool ensure(uintptr_t p) {
    auto c = controls_for(p);
    if (!c) return false;
    if (session.phase != Phase::idle && session.original.identity.panel == p &&
        session.original.identity.generation == c->generation)
        return session.phase == Phase::previewing;
    if (begin_refused_generation == c->generation) return false;
    session.clear();
    NativeIO io{p};
    session.creator_allowlist = nullptr;
    NativeState creator;
    if (creator_allowlist.active() && io.snapshot(creator) && creator.identity.actor == kja_hairswap_native::creator_id)
        session.creator_allowlist = &creator_allowlist;
    const int restore = remap_panel == p ? remap_restore : -1;
    if (!session.begin(io, restore)) {
        begin_refused_generation = c->generation;
        // A refused re-open keeps the listed native portrait for the panel (cancel safety); finish re-asserts the
        // recipe one.
        notef("CHARGEN05 session refused (%s); this portrait panel stays native", name(session.refusal));
        session.clear();
        arrows_raw(p, false, false);
        return false;
    }
    return true;
}
inline void update_impl(uintptr_t p) {
    ++preview_apply_frame;
    if (!ensure(p)) return;
    NativeIO io{p};
    session.update(io);
}
inline void click_impl(uintptr_t p, uintptr_t control) {
    auto c = controls_for(p);
    if (!c || at<uintptr_t>(control) != va(addr::button_vt) || !member(p, control) || at<int>(control, 0x4c) != 0x27 ||
        !at<int>(control, 0x50))
        return;
    if (c->rows != ui_rows) return;
    if (control == c->random) {
        if (!(at<uint32_t>(control, 0x48) & 8u)) return;
        restore_preview_drag(p);
        if (!ensure(p)) return;
        play_arrow_sound(p);
        NativeIO io{p};
        static std::mt19937 generator(static_cast<std::mt19937::result_type>(GetTickCount64()));
        const bool moved = session.randomize(io, generator);
        notef("CREATORHIDE01 random changed=%d row=%d", int(moved), session.applied_row);
        return;
    }
    int row = -1, dir = 0;
    for (int i = 0; i < ui_rows; ++i) {
        if (control == c->left[i]) {
            row = i;
            dir = -1;
        } else if (control == c->right[i]) {
            row = i;
            dir = 1;
        }
    }
    if (row < 0 || !(at<uint32_t>(control, 0x48) & 8u)) return;
    restore_preview_drag(p);
    play_arrow_sound(p);
    if (!ensure(p)) return;
    NativeIO io{p};
    if (row == 0) {
        const bool moved = session.focus_step(io, dir);
        log_step(StepSource::option, dir, session.focus, moved);
    } else {
        const int axis = session.focus;
        const bool moved = session.cycle(io, axis, dir);
        log_step(StepSource::value, dir, axis, moved);
    }
}
inline int input_impl(uintptr_t p, unsigned event, int down) {
    if (!controls_for(p) || !ensure(p)) return int(Verdict::pass);
    restore_preview_drag(p);
    NativeIO io{p, event, down};
    if (event == 0x27 || event == 0x2d) return int(session.accept(io));
    if (event == 0x28 || event == 0x2e) return int(session.cancel(io));
    // Previous/next (0x2F/0x35/0x3F, 0x30/0x36/0x40): the native portrait arrows stay native for KOTOR heads; for a
    // species, JKA or variant head they drive the Head axis (same arrow sound), and the native portrait list is left
    // alone.
    const bool prev = event == 0x2f || event == 0x35 || event == 0x3f,
               next = event == 0x30 || event == 0x36 || event == 0x40;
    if (prev || next) {
        const int dir = next ? 1 : -1;
        const auto move = session.cycle_human_portrait(io, k1_human_portraits, dir);
        if (move == HumanPortraitStep::previewed || move == HumanPortraitStep::refused) {
            play_arrow_sound(p);
            log_step(StepSource::portrait, dir, head, move == HumanPortraitStep::previewed);
            return int(Verdict::handled);
        }
        if (move == HumanPortraitStep::wrap_native)
            log_step(StepSource::portrait, dir, head, true);
        else if (session.arrows_drive_head()) {
            play_arrow_sound(p);
            const bool moved = session.cycle(io, head, dir);
            log_step(StepSource::portrait, dir, head, moved);
            return int(Verdict::handled);
        }
        session.before_rebuild();
        session.dirty = true;
        log_step(StepSource::native_portrait, dir, head, false);
    }
    return int(Verdict::pass);
}
inline void abandon_impl(uintptr_t p) {
    restore_preview_drag(p);
    if (session.phase == Phase::previewing && session.original.identity.panel == p) {
        NativeIO io{p};
        session.abandon(io);
    }
}
inline void finish_impl(uintptr_t main) {
    restore_preview_drag(main);
    const auto cc = at<uintptr_t>(main, 0x68), st = cc ? at<uintptr_t>(cc, creature::stats) : 0;
    if (!st) return;
    if (session.phase == Phase::previewing && session.original.identity.creature == cc)
        abandon_impl(session.original.identity.panel);
    NativeRes t;
    const uint16_t row = at<uint16_t>(st, stats::appearance), portrait = at<uint16_t>(st, stats::portrait);
    const FinishDecision f = finish_decision(recipes, row, portrait, t, session.hair_table.get());
    if (f.refusal != Refusal::none) race_lifecycle.invalidate("finish_refusal");
    NativeState traits;
    traits.identity.creature = cc;
    traits.identity.stats = st;
    traits.identity.actor = at<uint32_t>(cc, creature::actor);
    if (!wookiee_native::accept(traits, uint16_t(f.appearance)) && f.recipe) {
        at<uint16_t>(st, stats::appearance) = uint16_t(f.recipe->base);
        const auto vt = at<uintptr_t>(cc);
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t)>(at<uintptr_t>(vt, creature::set_portrait))(
            cc, uint32_t(f.recipe->native_portrait));
        wookiee_native::accept(traits, uint16_t(f.recipe->base));
        notef("C4 v020 final race rules failed: exporting native base %d", f.recipe->base);
        return;
    }
    if (racial_catalog_ready && f.refusal == Refusal::none) {
        const auto* key = f.recipe ? recipes.axes[species].keys[f.recipe->choice[species]].c_str() : "human";
        wookiee_native::Store racial_store{st};
        if (!kja_racial::finish(racial_store, key, true)) {
            notef("RACEBUFF01 final trait grant failed: recipe=%u species=%s", unsigned(row), key);
            race_lifecycle.invalidate("racial_trait_grant");
            return;
        }
    }
    if (!f.recipe) return;
    if (f.appearance != row) at<uint16_t>(st, stats::appearance) = uint16_t(f.appearance);
    if (f.portrait != portrait) {
        const auto vt = at<uintptr_t>(cc);
        reinterpret_cast<void(__thiscall*)(uintptr_t, uint32_t)>(at<uintptr_t>(vt, creature::set_portrait))(
            cc, uint32_t(f.portrait));
    }
    if (f.refusal != Refusal::none)
        notef("CHARGEN05 finish: recipe row %d refused (%s); native base row %d portrait %d exported instead",
              f.recipe->row, name(f.refusal), f.appearance, f.portrait);
    else
        notef("CHARGEN05 finish: exporting recipe row %d portrait %d (base %d palette %s profile %u)", f.recipe->row,
              f.portrait, f.recipe->base, f.recipe->palette.c_str(), f.recipe->profile);
}
// Final value snapshot is resolved synchronously before native finish destroys panels.
inline bool finish_prepare_impl(uintptr_t main) {
    race_lifecycle.set_qualified(qualified());
    const bool refinish = race_choices.armed();
    if (refinish) race_lifecycle.invalidate("refinish");
    finish_impl(main);
    if (refinish) return false;
    const auto cc = at<uintptr_t>(main, 0x68), st = cc ? at<uintptr_t>(cc, creature::stats) : 0,
               desc = cc ? at<uintptr_t>(cc, creature::descriptor) : 0;
    kja_chargen_lifecycle::FinalSnapshot f;
    f.epoch = race_choices.epoch();
    if (st && desc) {
        f.binding = {{cc, st, desc, at<uint32_t>(cc, creature::actor)},
                     at<uint16_t>(st, stats::appearance),
                     at<uint16_t>(st, stats::portrait)};
        f.exported_row = f.binding.row;
        f.sex = at<uint8_t>(st, stats::sex);
        NativeRes res;
        const auto decision = finish_decision(recipes, uint16_t(f.binding.row), uint16_t(f.binding.portrait), res,
                                              session.hair_table.get());
        f.final_validated = decision.refusal == Refusal::none && decision.appearance == f.binding.row &&
                            decision.portrait == f.binding.portrait;
        std::string type;
        if (res.cell(appearance, f.exported_row, "modeltype", type) && type.size() == 1) f.body_type = type[0];
        res.cell(appearance, f.exported_row, "modelb", f.loaded_modelb);
        if (const auto r = decision.recipe) {
            f.recipe_owned = true;
            f.recipe_row = r->row;
            f.committable = r->commit;
            const int col = recipes.app().column("modelb");
            if (col >= 0 && size_t(col) < r->cells.size()) f.recipe_modelb = r->cells[size_t(col)];
        }
    }
    return race_lifecycle.prepare_finish(f);
}
inline void finish_return_impl() {
    bool saved = false, idle = false;
    const bool ok = lifecycle_probe(saved, idle);
    race_lifecycle.finish_returned(true, ok, saved);
}
inline bool preview_creature_matches(uintptr_t who) {
    if (!on_thread() || session.phase != Phase::previewing || session.original.identity.creature != who) return false;
    __try {
        NativeState now;
        NativeIO io{session.original.identity.panel};
        return io.snapshot(now) && session.original.identity.same(now.identity);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// Constructor (inside the StopLoadFromLayout call site, BEFORE 00916EF0 copies stats+0x124 to +0x1CF0 and runs
// LoadPortraitChoices): a committed recipe whose portrait is an appended ForPC=0 row is mapped to its native portrait,
// so the native list selects it and the native cancel can find it; the session restores the recipe portrait on
// cancel/abandon.
inline void remap_portrait(uintptr_t p) {
    remap_panel = p;
    remap_restore = -1;
    const auto cc = at<uintptr_t>(p, panel::creature), st = cc ? at<uintptr_t>(cc, creature::stats) : 0;
    if (!st) return;
    const Recipe* r = recipes.by_row(at<uint16_t>(st, stats::appearance));
    const uint16_t now = at<uint16_t>(st, stats::portrait);
    if (!r || !r->own_portrait() || now != r->portrait_id) return;
    if (set_portrait_raw(p, uint16_t(r->native_portrait), false)) {
        remap_restore = r->portrait_id;
        notef("CHARGEN05 re-open: recipe portrait %d shown through native portrait %d for the list; restored on cancel",
              r->portrait_id, r->native_portrait);
    }
}

// hooks (SEH, fail-open)
inline ChoiceFaultBudget fault_budget;
// Called in the exception filter while EXCEPTION_POINTERS is valid. No retained pointer.
inline int fault_filter(EXCEPTION_POINTERS* ep, const char* where) {
    const DWORD code = ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionCode : 0;
    const uintptr_t address =
        ep && ep->ExceptionRecord ? reinterpret_cast<uintptr_t>(ep->ExceptionRecord->ExceptionAddress) : 0;
    MEMORY_BASIC_INFORMATION mbi{};
    char module[MAX_PATH] = "unknown";
    uintptr_t base = 0;
    if (address && VirtualQuery(reinterpret_cast<void*>(address), &mbi, sizeof(mbi))) {
        base = reinterpret_cast<uintptr_t>(mbi.AllocationBase);
        if (!GetModuleFileNameA(reinterpret_cast<HMODULE>(base), module, MAX_PATH)) strcpy_s(module, "unknown");
    }
    const char* name = strrchr(module, '\\');
    name = name ? name + 1 : module;
    notef("CHARGEN05 exception site=%s code=0x%08lX address=%s+0x%08lX absolute=0x%08lX", where, code, name,
          static_cast<unsigned long>(address - base), static_cast<unsigned long>(address));
    return EXCEPTION_EXECUTE_HANDLER;
}
inline void fault(const char* where) {
    faulted = fault_budget.record();
    if (faulted) race_lifecycle.invalidate("native_fault_limit");
    notef("CHARGEN05 %s fault count=%u/%u; feature=%s", where, fault_budget.count, ChoiceFaultBudget::limit,
          faulted ? "disabled" : "recovering");
}
inline bool recover_choice_impl(uintptr_t p) {
    NativeIO io{p};
    return session.recover_choice(io);
}
inline bool recover_choice_safe(uintptr_t p) {
    __try {
        return recover_choice_impl(p);
    } __except (fault_filter(GetExceptionInformation(), "choice restore")) {
        fault("choice restore");
        return false;
    }
}

inline void __fastcall clicked(uintptr_t p, uintptr_t, uintptr_t c) {
    if (!on_thread()) return;
    __try {
        click_impl(p, c);
    } __except (fault_filter(GetExceptionInformation(), "choice")) {
        fault("choice");
        if (!faulted && recover_choice_safe(p)) {
            notef("CHARGEN05 choice restored row=%d; panel remains active", session.applied_row);
            return;
        }
        __try {
            abandon_impl(p);
        } __except (fault_filter(GetExceptionInformation(), "choice abandon")) {
            fault("choice abandon");
        }
        arrows_off(p);
    }
}
inline void __fastcall draw(uintptr_t p, uintptr_t, float dt) {
    ensure_wholebody_idle(p, true);
    if (!render_body_ready(p)) {
        panel_only_draw(p, dt);
        return;
    }
    if (on_thread()) {
        __try {
            update_impl(p);
        } __except (fault_filter(GetExceptionInformation(), "preview")) {
            fault("preview");
            __try {
                abandon_impl(p);
            } __except (EXCEPTION_EXECUTE_HANDLER) {}
            arrows_off(p);
        }
    }
    if (!render_body_ready(p)) {
        panel_only_draw(p, dt);
        return;
    }
    if (!update_shot(p)) {
        panel_only_draw(p, dt);
        return;
    } // retained full-body shot during a rebuild
    reinterpret_cast<void(__thiscall*)(uintptr_t, float)>(va(addr::draw))(p, dt);
}
inline void __fastcall input(uintptr_t p, uintptr_t, unsigned event, int down) {
    if (!render_body_ready(p)) {
        arrows_off(p);
        return;
    }
    int verdict = int(Verdict::pass);
    const bool ours = event == 0x27 || event == 0x2d || event == 0x28 || event == 0x2e || event == 0x2f ||
                      event == 0x35 || event == 0x3f || event == 0x30 || event == 0x36 || event == 0x40;
    if (down && ours && on_thread()) {
        __try {
            verdict = input_impl(p, event, down);
        } __except (fault_filter(GetExceptionInformation(), "input")) {
            // Never run the native handler twice: if the fault came from inside the native accept/cancel, it already
            // ran.
            verdict = int(Verdict::handled);
            in_native = false;
            fault("input");
            // Consume the failed event even when it was OK/Back. Never run a native handler on a creature left
            // half-built by an exception.
            __try {
                restore_pending();
            } __except (EXCEPTION_EXECUTE_HANDLER) {}
            if (!faulted && recover_choice_safe(p)) return;
            __try {
                restore_pending();
                abandon_impl(p);
            } __except (EXCEPTION_EXECUTE_HANDLER) {}
            arrows_off(p);
        }
    }
    if (verdict == int(Verdict::pass)) native_input(p, event, down);
}
inline void destroy(uintptr_t c) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(at<uintptr_t>(at<uintptr_t>(c), 0))(c, 1);
}
// Layout input from the live native controls (embedded members, so a mod that reorders IDs cannot fool it).
inline LayoutRefusal layout(uintptr_t p, int rows, std::vector<RowRects>& out) {
    for (unsigned m :
         {panel::view, panel::bar(7), panel::bar(8), panel::arrow_l, panel::arrow_r, panel::sub_title, panel::portrait})
        if (!member(p, p + m)) return LayoutRefusal::anchors;
    LayoutIn in;
    in.panel = {0, 0, at<int>(p, panel::width), at<int>(p, panel::height)};
    in.view = rect_of(p + panel::view);
    in.bar_top = rect_of(p + panel::bar(7));
    in.bar_bottom = rect_of(p + panel::bar(8));
    in.arrow = rect_of(p + panel::arrow_l);
    in.arrow_r = rect_of(p + panel::arrow_r);
    in.label = rect_of(p + panel::sub_title);
    in.portrait = rect_of(p + panel::portrait);
    in.rows = rows;
    const int count = at<int>(p, panel::control_count);
    const auto list = at<uintptr_t>(p, panel::controls);
    if (count < 21 || count + 3 * rows > 124 || !list) return LayoutRefusal::count;
    for (int i = 0; i < count; ++i) {
        const auto c = at<uintptr_t>(list, unsigned(i) * 4);
        if (!c || c == p + panel::view || !(at<uint32_t>(c, 0x48) & 2))
            continue; // the 3D view is the backdrop the rows stand on
        in.others.push_back(rect_of(c));
    }
    return plan_strips(in, out);
}
// Runs inside the constructor right before StopLoadFromLayout, while the PORTCUST_p layout is still loaded. BindControl
// with param_3=0 styles each new control from the named authored node WITHOUT taking that node's control-list slot.
inline uintptr_t clone(uintptr_t p, const char* tag, bool label, int id, bool& built) {
    built = false;
    const auto made = reinterpret_cast<uintptr_t(__cdecl*)(size_t)>(va(addr::operator_new))(
        label ? control::label_size : control::button_size);
    if (!made) RaiseException(0xe0425001, 0, 0, nullptr);
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(label ? addr::label_ctor : addr::button_ctor))(made);
    built = true;
    Exo name{const_cast<char*>(tag), uint32_t(strlen(tag) + 1)};
    reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, const Exo*, int, int)>(va(addr::bind_control))(
        p, made, &name, 0, 1);
    if (at<uintptr_t>(made) != va(label ? addr::label_vt : addr::button_vt) || at<uintptr_t>(made, 0x18))
        RaiseException(0xe0425002, 0, 0, nullptr);
    at<int>(made, 0x54) = id;
    if (!label) {
        at<int>(made, 0x5c) = -1;
        for (unsigned off : {0x60u, 0x64u, 0x68u, 0x6cu}) at<int>(made, off) = -1; // MOVETO: none
        at<uint32_t>(made, 0x48) &= ~4u;
    }            // same flag the constructor clears on BTN_ARRL/ARRR before RegisterHandler
    return made; // (a label's border object starts at +0x60: 0x00419781, so labels are left as bound)
}
// Plan (C++ objects allowed) and native creation (SEH, POD only) are separate functions: MSVC forbids __try next to
// objects that need unwinding (C2712).
struct BindPlan {
    int rows = 0;
    RowRects place[max_row_controls]{};
    char text[max_row_controls][96]{};
    Rect random{};
    LayoutRefusal why = LayoutRefusal::none;
};
inline void plan_impl(uintptr_t p, BindPlan& b) {
    const auto axes = row_axes(recipes);
    if (axes.empty()) {
        b.why = LayoutRefusal::count;
        return;
    }
    b.rows = ui_rows;
    std::vector<RowRects> places;
    b.why = layout(p, b.rows, places);
    if (b.why == LayoutRefusal::none && places.size() != size_t(ui_rows)) b.why = LayoutRefusal::count;
    if (b.why != LayoutRefusal::none) return;
    for (int i = 0; i < b.rows; ++i) b.place[i] = places[size_t(i)];
    strncpy_s(b.text[0], option_text(recipes, axes.front()).c_str(), _TRUNCATE);
    strncpy_s(b.text[1], row_text(recipes, axes.front(), Choice{}, nullptr).c_str(), _TRUNCATE);
    if (!creator_allowlist.active() || !member(p, p + panel::accept)) return;
    const int count = at<int>(p, panel::control_count);
    if (count + 3 * b.rows + 1 > 124) return;
    Rect candidate = rect_of(p + panel::accept);
    candidate.x += candidate.w + 10;
    const Rect bounds{0, 0, at<int>(p, panel::width), at<int>(p, panel::height)};
    if (!contains(bounds, candidate)) return;
    const auto list = at<uintptr_t>(p, panel::controls);
    for (int i = 0; i < count; ++i) {
        const auto control = at<uintptr_t>(list, unsigned(i) * 4);
        if (control && (at<uint32_t>(control, 0x48) & 2u) && overlaps(candidate, rect_of(control))) return;
    }
    for (const auto& row : places)
        if (overlaps(candidate, row.left) || overlaps(candidate, row.label) || overlaps(candidate, row.right)) return;
    b.random = candidate;
}
inline bool plan_safe(uintptr_t p, BindPlan& b) {
    __try {
        plan_impl(p, b);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void bind_raw(uintptr_t p, const BindPlan& plan, Controls* slot) {
    uintptr_t made[3 * max_row_controls + 1]{};
    bool built[3 * max_row_controls + 1]{};
    int count = 0, total = 0;
    __try {
        count = at<int>(p, panel::control_count);
        total = 3 * plan.rows;
        for (int i = 0; i < plan.rows; ++i) {
            made[3 * i] = clone(p, "BTN_ARRL", false, count + 3 * i, built[3 * i]);
            place(made[3 * i], plan.place[i].left);
            made[3 * i + 1] = clone(p, "SUB_TITLE_LBL", true, count + 3 * i + 1, built[3 * i + 1]);
            place(made[3 * i + 1], plan.place[i].label);
            made[3 * i + 2] = clone(p, "BTN_ARRR", false, count + 3 * i + 2, built[3 * i + 2]);
            place(made[3 * i + 2], plan.place[i].right);
            for (int k = 0; k < 3; k += 2)
                reinterpret_cast<void(__thiscall*)(uintptr_t, int, uintptr_t, uintptr_t)>(va(addr::register_handler))(
                    made[3 * i + k], 0x27, p, reinterpret_cast<uintptr_t>(&clicked));
            set_text(made[3 * i + 1] + control::label_text, plan.text[i]);
        }
        uintptr_t random = 0;
        if (valid(plan.random)) {
            const int index = total++;
            made[index] = random = clone(p, "BTN_ACCEPT", false, count + index, built[index]);
            place(random, plan.random);
            set_text(random + control::button_text, "Random");
            reinterpret_cast<void(__thiscall*)(uintptr_t, int, uintptr_t, uintptr_t)>(va(addr::register_handler))(
                random, 0x27, p, reinterpret_cast<uintptr_t>(&clicked));
            set_arrow(random, false);
        }
        for (int i = 0; i < total; ++i)
            reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t)>(va(addr::add_control))(p, made[i]);
        if (at<int>(p, panel::control_count) != count + total) RaiseException(0xe0425003, 0, 0, nullptr);
        for (int i = 0; i < total; ++i)
            if (!member(p, made[i])) RaiseException(0xe0425004, 0, 0, nullptr);
        slot->panel = p;
        slot->rows = plan.rows;
        slot->random = random;
        for (int i = 0; i < plan.rows; ++i) {
            slot->left[i] = made[3 * i];
            slot->label[i] = made[3 * i + 1];
            slot->right[i] = made[3 * i + 2];
        }
        slot->generation = ++next_generation;
        slot->camera = CameraSave{};
        notef(
            "CHARGEN05 v002 option/value rows bound (%d rows in the portrait box, clones of BTN_ARRL/SUB_TITLE_LBL/BTN_ARRR at x=%d y=%d..%d); head window and head arrows remain native",
            plan.rows, plan.place[0].left.x, plan.place[0].left.y,
            plan.place[plan.rows - 1].left.y + plan.place[plan.rows - 1].left.h);
        return;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        note("CHARGEN05 control binding refused; panel stays native");
    }
    __try {
        if (count) {
            const auto list = at<uintptr_t>(p, panel::controls);
            int n = at<int>(p, panel::control_count);
            while (n > count && n <= count + total) {
                const auto last = at<uintptr_t>(list, unsigned(n - 1) * 4);
                bool mine = false;
                for (int i = 0; i < total; ++i)
                    if (made[i] && made[i] == last) mine = true;
                if (!mine) break;
                at<uintptr_t>(list, unsigned(--n) * 4) = 0;
            }
            if (n != count) return;
            at<int>(p, panel::control_count) = count;
        }
        for (int i = 0; i < total; ++i)
            if (built[i]) destroy(made[i]);
    } __except (fault_filter(GetExceptionInformation(), "control rollback")) {
        fault("control rollback");
    }
}
inline void bind(uintptr_t p) {
    if (!on_thread() || at<uintptr_t>(p) != va(addr::portrait_vt) || controls_for(p)) return;
    Controls* slot = nullptr;
    for (auto& c : controls)
        if (!c.panel) {
            slot = &c;
            break;
        }
    if (!slot) return;
    BindPlan plan;
    if (!plan_safe(p, plan)) {
        note("CHARGEN05 layout read refused; panel stays native");
        return;
    }
    if (plan.why != LayoutRefusal::none) {
        notef("CHARGEN05 resolved GUI has no qualified free control strip (%s); panel stays native", name(plan.why));
        return;
    }
    bind_raw(p, plan, slot);
    if (slot->panel && creator_allowlist.active() && !slot->random)
        note("CREATORHIDE01 no qualified Random button space on this portrait layout");
}
// The remap runs whenever the hooks are installed (even without bound rows or after a fault): an unlisted portrait id
// would otherwise make the native cancel select index -1. finish re-asserts the recipe portrait at export either way.
inline void __fastcall finish_load(uintptr_t p, uintptr_t) {
    if (installed && GetCurrentThreadId() == thread) {
        fault_budget = {};
        faulted = false;
    }
    bind(p);
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(addr::stop_load))(p);
    if (installed && GetCurrentThreadId() == thread) {
        __try {
            remap_portrait(p);
        } __except (fault_filter(GetExceptionInformation(), "portrait remap")) {
            fault("portrait remap");
        }
    }
}
inline void __fastcall finish_destroy(uintptr_t p, uintptr_t) {
    uintptr_t owned[3 * max_row_controls + 1]{};
    __try {
        if (GetCurrentThreadId() == thread) {
            restore_preview_drag(p);
            if (!faulted) abandon_impl(p); // panel destroyed while previewing (e.g. ClosePanels): full-tuple restore
            if (session.original.identity.panel == p) session.clear();
            if (auto c = controls_for(p)) {
                release_shot(p, c->camera);
                for (int i = 0; i < c->rows; ++i) {
                    if (member(p, c->left[i])) owned[3 * i] = c->left[i];
                    if (member(p, c->label[i])) owned[3 * i + 1] = c->label[i];
                    if (member(p, c->right[i])) owned[3 * i + 2] = c->right[i];
                }
                if (member(p, c->random)) owned[3 * max_row_controls] = c->random;
                *c = Controls{};
            }
        }
    } __except (fault_filter(GetExceptionInformation(), "destruction snapshot")) {
        fault("destruction snapshot");
    }
    reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(addr::panel_dtor))(p);
    __try {
        for (auto c : owned)
            if (c) destroy(c);
    } __except (fault_filter(GetExceptionInformation(), "owned control cleanup")) {
        fault("owned control cleanup");
    }
}
// FinishCharacterGeneration (00907340 -> 008FACA0 StartNewGame -> 0076AED0 export) ALWAYS runs. A KJA row that is
// preview-only or fails revalidation is replaced by its native base row and native portrait before export.
inline void __fastcall finish(uintptr_t main, uintptr_t) {
    bool prepared = false;
    if (!render_body_ready(main) || appearance_transaction.blocked) {
        note("CHARGEN06 finish refused: no verified body");
        return;
    }
    if (installed && GetCurrentThreadId() == thread) {
        __try {
            if (race_handoff_requested)
                prepared = finish_prepare_impl(main);
            else
                finish_impl(main);
        } __except (fault_filter(GetExceptionInformation(), "finish check")) {
            race_lifecycle.invalidate("finish_check_fault");
            fault("finish check");
            return;
        }
    }
    if (installed && GetCurrentThreadId() == thread)
        kja_hairswap_cg::creator_finish(main); // Arm the new-game hair hand-off
    // Propagate native exceptions after dropping provenance: never arm on abnormal return.
    __try {
        reinterpret_cast<void(__thiscall*)(uintptr_t)>(va(addr::finish))(main);
    } __finally {
        if (AbnormalTermination()) race_lifecycle.invalidate("finish_fault");
    }
    if (prepared) {
        __try {
            finish_return_impl();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            race_lifecycle.invalidate("finish_return_fault");
        }
    }
    wookiee_native::finished();
}

// install
struct Patch {
    uintptr_t address;
    unsigned char before[5], after[5];
    unsigned bytes;
    DWORD protection = 0;
};
template <size_t N> inline bool install_patches(DWORD owner, Patch (&sites)[N], const uintptr_t (&targets)[N]) {
    unsigned done = 0;
    bool success = false, protection_ok = true;
    __try {
        for (unsigned i = 0; i < N; ++i) {
            auto& s = sites[i];
            if (memcmp(reinterpret_cast<void*>(s.address), s.before, s.bytes)) return false;
            if (s.bytes == 5) {
                s.after[0] = 0xe8;
                const uint32_t delta = uint32_t(targets[i] - s.address - 5);
                memcpy(s.after + 1, &delta, 4);
            } else {
                const uint32_t pointer = uint32_t(targets[i]);
                memcpy(s.after, &pointer, 4);
            }
        }
        thread = owner;
        for (auto& s : sites) {
            DWORD old = 0;
            if (!VirtualProtect(reinterpret_cast<void*>(s.address), s.bytes, PAGE_EXECUTE_READWRITE, &old)) {
                protection_ok = false;
                break;
            }
            s.protection = old;
            memcpy(reinterpret_cast<void*>(s.address), s.after, s.bytes);
            ++done;
            DWORD ignored = 0;
            if (!VirtualProtect(reinterpret_cast<void*>(s.address), s.bytes, old, &ignored)) {
                protection_ok = false;
                break;
            }
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(s.address), s.bytes);
        }
        success = done == N && protection_ok;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        success = false;
    }
    if (!success) {
        __try {
            while (done) {
                auto& s = sites[--done];
                if (memcmp(reinterpret_cast<void*>(s.address), s.after, s.bytes)) continue;
                DWORD old = 0;
                if (VirtualProtect(reinterpret_cast<void*>(s.address), s.bytes, PAGE_EXECUTE_READWRITE, &old)) {
                    memcpy(reinterpret_cast<void*>(s.address), s.before, s.bytes);
                    DWORD ignored;
                    VirtualProtect(reinterpret_cast<void*>(s.address), s.bytes, s.protection, &ignored);
                    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(s.address), s.bytes);
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            faulted = true;
        }
    }
    installed = success;
    return success;
}
inline bool load_catalog(const wchar_t* path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        note("CHARGEN05 recipe catalog missing; vanilla unchanged");
        return false;
    }
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!recipes.parse(bytes, kja_headrow01::enabled)) {
        notef("CHARGEN05 recipe catalog refused (%s line %d); vanilla unchanged", name(recipes.error),
              recipes.error_line);
        return false;
    }
    // Only exact, locally built optional assets expose this set. The canonical catalog resrefs are validated before any
    // path is built.
    std::wstring parent = path ? path : L"";
    const auto slash = parent.find_last_of(L"/\\");
    parent = slash == std::wstring::npos ? std::wstring() : parent.substr(0, slash);
    const auto owner = parent.find_last_of(L"/\\");
    parent = owner == std::wstring::npos ? std::wstring() : parent.substr(0, owner + 1);
    auto verify_optional = [&](const Asset& a) {
        const std::string leaf = a.resref + "." + a.type;
        const std::wstring full = parent + L"Override/" + std::wstring(leaf.begin(), leaf.end());
        std::ifstream asset(full, std::ios::binary | std::ios::ate);
        if (!asset || asset.tellg() != std::streamoff(a.size)) return false;
        asset.seekg(0);
        const std::string data((std::istreambuf_iterator<char>(asset)), std::istreambuf_iterator<char>());
        return data.size() == a.size && sha256_hex(data.data(), data.size()) == a.sha256;
    };
    recipes.configure_optional_heads(verify_optional);
    if (k1_human_portraits) notef("K1HEADCC01 Human portrait arrows retail_assets=%d", int(recipes.k1_heads_ready));
    int commits = 0;
    for (const auto& r : recipes.rows) commits += r.commit;
    notef(
        "CHARGEN05 catalog ok recipes=%u commit=%d axes_rows=%u appearance=%d->%d heads=%d->%d portraits=%d->%d bindings=%u assets=%u digest=%.16s",
        unsigned(recipes.rows.size()), commits, unsigned(row_axes(recipes).size()), recipes.tables[appearance].existing,
        recipes.tables[appearance].merged, recipes.tables[heads].existing, recipes.tables[heads].merged,
        recipes.tables[portraits].existing, recipes.tables[portraits].merged, unsigned(recipes.bindings.size()),
        unsigned(recipes.assets.size()), recipes.digest.c_str());
    return true;
}

inline void load_creator_allowlist(const wchar_t* catalog_path) {
    creator_allowlist = CreatorAllowlist{};
    std::wstring file = catalog_path;
    const auto slash = file.find_last_of(L"/\\");
    file.resize(slash == std::wstring::npos ? 0 : slash + 1);
    file += L"kja_creator_allowlist_CREATORHIDE01_v001.tsv";
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in) {
        if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES) {
            const DWORD error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) return;
        }
        note("CREATORHIDE01 allowlist rejected (open); creator unfiltered");
        return;
    }
    const std::streamoff length = in.tellg();
    if (length > 0 && length <= std::streamoff(CreatorAllowlist::max_bytes)) {
        std::string bytes(static_cast<size_t>(length), '\0');
        in.seekg(0);
        in.read(&bytes[0], length);
        if (in && in.peek() == std::char_traits<char>::eof() && creator_allowlist.parse(bytes, recipes)) return;
    }
    note("CREATORHIDE01 allowlist rejected (format, catalog digest or recipe key); creator unfiltered");
}

// Optional text sidecar beside the caller-selected CHG05 catalog, read once before hook installation. No path from the
// data is executed/opened; no Override/base resource is replaced.
inline bool load_race_variants(const wchar_t* catalog_path) {
    if (!race_ui_enabled || !race_variant_requested) return true;
    if (race_extra_axes.active() || race_variant_registered) {
        note("RACE01-UI Variant reload refused");
        return false;
    }
    std::wstring path = catalog_path ? catalog_path : L"";
    const auto slash = path.find_last_of(L"/\\");
    path = (slash == std::wstring::npos ? std::wstring() : path.substr(0, slash + 1)) +
           L"kja_race_variants_RACE01UI_v001.tsv";
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        note("RACE01-UI Variant sidecar absent; axis hidden");
        return false;
    }
    const auto end = in.tellg();
    if (end <= 0 || end > std::streamoff(kja_chargen_choices::VariantTable::max_bytes)) {
        note("RACE01-UI Variant sidecar size refused; axis hidden");
        return false;
    }
    std::string bytes(size_t(end), '\0');
    in.seekg(0);
    in.read(&bytes[0], std::streamsize(bytes.size()));
    if (!in || in.peek() != std::char_traits<char>::eof() || !race_variant_table.parse(bytes) ||
        !race_variant_table.bind_catalog(recipes, race_variant_axis)) {
        notef("RACE01-UI Variant sidecar refused error=%u line=%d; axis hidden", unsigned(race_variant_table.error),
              race_variant_table.error_line);
        return false;
    }
    if (race_variant_axis.size()) {
        if (!race_extra_axes.add(race_variant_axis)) {
            note("RACE01-UI Variant registration refused; axis hidden");
            return false;
        }
        race_variant_registered = true;
    }
    notef("RACE01-UI Variant catalog races=%u bound=%u package=%.16s native_handoff=staged",
          unsigned(race_variant_table.races.size()), unsigned(race_variant_axis.size()),
          race_variant_table.package_digest.c_str());
    return true;
}

// The "Hairstyle" extra axis (value 0 = the head's own look). Adapters re-resolve the preview on every call.
inline std::string hairswap_head(const kja_chargen_choices::RowChoice& rc) {
    NativeIO io{session.original.identity.panel};
    NativeState n;
    if (session.phase != Phase::previewing || !io.snapshot(n)) return {};
    const auto* r = recipes.find(n.portrait, n.base, rc);
    if (!r) return {};
    // The independent HAIRSWAP01 override has no recipe row for its extra styles.
    if (session.creator_group_restricted(r->choice[species], r->sex)) return {};
    if (const auto* b = kja_c4::binding(r->row))
        if (b->ready && !b->fullbody && b->model && *b->model) return lower(b->model);
    const auto* h = recipes.head_def(r->head);
    const int at = recipes.tables[heads].column("head");
    return h && at >= 0 && size_t(at) < h->cells.size() ? lower(h->cells[size_t(at)]) : std::string();
}
inline uintptr_t hairswap_creature() {
    return session.phase == Phase::previewing ? session.original.identity.creature : 0;
}
inline bool hairswap_committed() {
    return session.phase == Phase::committed;
}
inline bool hairswap_rebuild(uintptr_t cc) {
    if (!on_thread() || session.phase != Phase::previewing || session.original.identity.creature != cc) return false;
    __try {
        const auto d = at<uintptr_t>(cc, creature::descriptor);
        if (!d) return false;
        at<uint32_t>(d, 0x40) = 1;
    } // native head force-rebuild field (HEADROW01)
    __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    session.dirty = true;
    return true;
} // next frame: Session::preview -> CHARGEN06 apply -> UpdateAppearance -> C4 resolve + attach
inline bool hairswap_resource(const char* model) {
    return model && *model && raw_exists(model, 2002) == 1 && raw_exists(model, 3008) == 1;
}
inline bool hairswap_registered = false;
// Call once from the bridge's initialize on the game thread, only when [kja] chargen_v2=1.
inline bool install(DWORD owner, const wchar_t* catalog_path) {
    if (installed) return true;
    if (GetCurrentThreadId() != owner) return false;
    if (!load_catalog(catalog_path)) return false;
    load_creator_allowlist(catalog_path);
    load_race_variants(catalog_path); // optional failure leaves the existing CHG05 panel usable
    if (kja_hairswap::enabled && !hairswap_registered) {
        kja_hairswap_cg::head_of = &hairswap_head;
        kja_hairswap_cg::preview_creature = &hairswap_creature;
        kja_hairswap_cg::is_preview = &preview_creature_matches;
        kja_hairswap_cg::phase_committed = &hairswap_committed;
        kja_hairswap_cg::rebuild = &hairswap_rebuild;
        kja_hairswap_cg::resource_ok = &hairswap_resource;
        hairswap_registered = race_extra_axes.add(kja_hairswap_cg::axis);
        notef("HAIRSWAP01 Hairstyle axis registered=%d styles=%u table=%.16s", int(hairswap_registered),
              unsigned(sizeof(kja_hairswap::styles) / sizeof(*kja_hairswap::styles)), kja_hairswap::table_sha);
    }
    session.bind_extras(race_extra_axes, race_choices);
    Patch sites[6] = {{va(addr::site_load), {0xe8, 0x65, 0x7f, 0xaf, 0xff}, {}, 5},
                      {va(addr::site_destroy), {0xe8, 0x3a, 0x6c, 0xaf, 0xff}, {}, 5},
                      {va(addr::slot_draw), {0x30, 0x87, 0x91, 0x00}, {}, 4},
                      {va(addr::slot_input), {0x80, 0x7c, 0x91, 0x00}, {}, 4},
                      {va(addr::site_finish), {0xe8, 0x2e, 0x0e, 0xff, 0xff}, {}, 5},
                      {va(0x9aa258), {0x60, 0x73, 0x90, 0x00}, {}, 4}};
    const uintptr_t targets[] = {
        reinterpret_cast<uintptr_t>(&finish_load), reinterpret_cast<uintptr_t>(&finish_destroy),
        reinterpret_cast<uintptr_t>(&draw),        reinterpret_cast<uintptr_t>(&input),
        reinterpret_cast<uintptr_t>(&finish),      reinterpret_cast<uintptr_t>(&main_draw)};
    const bool ok = install_patches(owner, sites, targets);
    note(
        ok ? "CHARGEN05 native hooks ready (0x917636 0x917C21 0x9AABD8 0x9AABE0 0x91650D 0x9AA258); no GUI or base data replaced by runtime"
           : "CHARGEN05 hook qualification refused (site bytes differ or protect failed); vanilla unchanged");
    return ok;
}
// Shared identity lookup for FP/TP hand and skin consumers: the saved Appearance_Type row resolves the same recipe,
// palette and hand profile in first and third person. Nullptr = native row (no KJA identity).
inline const Recipe* identity_for_appearance(int row) {
    return installed ? recipes.by_row(row) : nullptr;
}
} // namespace kja_chargen5
