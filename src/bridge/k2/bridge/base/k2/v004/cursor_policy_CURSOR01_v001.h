#pragma once
// A fresh, value-only decision at the native cursor draw boundary. No cursor reason, scene pointer, Mouse Look option
// or RMB latch is changed.
#include <cstdint>
#include "first_person_gui_FPV08_v002.h"

namespace kja_cursor01 {
struct State {
    bool valid = false, jka = false, foreground = false;
    bool panel = false, dialogue = false, gui = false;
    uint8_t pause = 0;
    uint32_t mode = 0;
};
inline bool hide(const State& s) {
    return s.valid && s.jka && s.foreground && !s.pause && !s.panel && !s.dialogue && !s.gui &&
           (s.mode == 0 || s.mode == 4);
}
// ([kja] aim13n_cursor_fade, default 1): CSWGuiFade (vtable 0x009A044C, the full-screen fade panel) stays in the panel
// list for the whole session (13m: every "FPCONT01 gui panel" gameplay sample, slot 1, modal=0) and takes no input, so
// it kept the cursor visible in gameplay. Exactly that vtable, non-modal, is ambient; every other unknown panel still
// shows it.
inline bool aim13n_fade_ambient = true;
inline bool input_panel(uint32_t vtable, uint32_t flags, bool main_hud = false) {
    if (aim13n_fade_ambient && vtable == 0x009A044Cu && (flags & 8u) == 0) return false;
    const auto* row = kja_fpv08::find_vtable(vtable);
    // Only the actual main HUD and non-modal bark text are ambient. An unknown non-modal panel can take mouse input
    // too; it must get the stock cursor.
    return (flags & 8u) != 0 || (row ? row->panel != kja_fpv08::Panel::ignore : !main_hud);
}
// Read returns a 32-bit engine word. The native adapter protects the complete sample with SEH. A fake reader exercises
// the same pointer walk in CPU tests. expected_manager is the actual GuiRenderDispatch EBP local, or zero for the
// hardware path. Mismatches on load/GUI recreation yield stock behavior.
template <class Read> State sample(Read r, bool jka, bool foreground, uintptr_t expected_manager = 0) {
    State s;
    s.jka = jka;
    s.foreground = foreground;
    if (!jka || !foreground) return s;
    const uintptr_t app = r(0xa1b4a4), client = app ? r(app + 4) : 0, ci = client ? r(client + 4) : 0;
    const uintptr_t ig = ci ? r(ci + 0x40) : 0;
    if (!ci || !ig || !r(ci + 0x18)) return s;
    const uintptr_t manager = r(ci + 0x274);
    if (!manager || (expected_manager && manager != expected_manager)) return s;
    s.mode = r(ci + 0x9c);
    s.pause = uint8_t(r(ci + 0x1cc)); // includes raw focus pause mask 2
    s.gui = r(0xa1b4e8) != 0;
    s.dialogue = r(ig + 0xc8) != 0 || s.mode == 3;
    // Cutscene/movie/loading phase flags alone are not input panels. Actual panels, dialogue input, pause and
    // missing-world state decide visibility; K2's own movie/RMB hide reasons remain untouched.
    const uintptr_t list = r(manager + 0x88), main_hud = r(ig + 0x98); // CGuiInGame's live main interface
    const uint32_t count = r(manager + 0x8c), modals = r(manager + 0x98);
    if (count > 128 || modals > 128 || (count && !list)) return s;
    s.panel = modals != 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uintptr_t p = r(list + 4 * i);
        if (p && input_panel(r(p), r(p + 0x48), p == main_hud)) s.panel = true;
    }
    s.valid = true;
    return s;
}
}
