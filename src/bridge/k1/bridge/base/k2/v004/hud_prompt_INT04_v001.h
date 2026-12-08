// INT04: the action-selector prompt, third AND first person. INT03b's prompt (hud_target_INT03_v001.h) already draws
// its verb line in both modes (3P under the tinted native target panel, FP under the crosshair); this header only
// replaces the TEXT of an in-reach "Click:..." line with the INT04 ring for the same target.
//     "Click: Security < Open | Bash >" "Click: Bash (wheel: Open)" "Security - Missing Item"
// Installed as kja_int03_hud::api.text (chained to the previous text drawer, gl_text by default). "Move closer" (out of
// reach), hostiles (no prompt) and a ring for another target are untouched. No native call, no persistent write.
#pragma once
#include "hud_target_INT03_v001.h"
#include "actions_native_INT04_v001.h"
#include <cstring>

namespace kja_int04_hud {
using Text = void (*)(const char*, kja_int03_hud::Point, const float*, float, int, int);
inline Text next = nullptr;              // the drawer this hook chains to (kja_int03_hud::gl_text when null)
inline uint32_t (*shown)() = nullptr;    // bridge glue: kja_target02::shown.id (the prompt's target)
inline bool (*first_person)() = nullptr; // bridge glue: kja_fpv01::wants_hud
inline bool enabled = true;              // [kja] interact_prompt_actions
struct Stats {
    unsigned ring = 0, fp = 0, tp = 0, plain = 0;
};
inline Stats stats;
inline char last[192]{}; // the last text drawn (tests and the status line)
// The text to draw for the INT03 verb line `s`. Pure apart from reading kja_int04::ring.
inline const char* compose(const char* s, uint32_t target, char* buf, size_t cap) {
    if (!enabled || !s || target == kja_int04::none) return s;
    const bool distant = !strcmp(s, "Move closer");
    if (strncmp(s, "Click", 5) && !distant) return s; // "Click:" or INTERACT01 "Click/R:"
    const auto& r = kja_int04::ring;
    if (r.target != target || r.n < 1) return s;
    if (distant && (!kja_int04::cfg.mines || !r.current() || r.current()->cls != kja_int04::Cls::mine)) return s;
    kja_int04::prompt(r, buf, cap, distant ? "Move closer" : nullptr);
    return buf[0] ? buf : s;
}
inline void text(const char* s, kja_int03_hud::Point gui, const float* rgb, float alpha, int gui_w, int gui_h) {
    char buf[192];
    buf[0] = 0;
    const char* out = compose(s, shown ? shown() : kja_int04::none, buf, sizeof buf);
    if (out == buf) {
        ++stats.ring;
        if (first_person && first_person())
            ++stats.fp;
        else
            ++stats.tp;
    } else
        ++stats.plain;
    strncpy_s(last, out ? out : "", _TRUNCATE);
    (next ? next : kja_int03_hud::gl_text)(out, gui, rgb, alpha, gui_w, gui_h);
}
// Chain in front of the current INT03 text drawer (call once at configure time).
inline void install() {
    next = kja_int03_hud::api.text;
    kja_int03_hud::api.text = &text;
}
inline void status() {
    INT04_LOG("INT04 prompt enabled=%d ring=%u fp=%u 3p=%u plain=%u last=\"%s\"", int(enabled), stats.ring, stats.fp,
              stats.tp, stats.plain, last);
}
}
