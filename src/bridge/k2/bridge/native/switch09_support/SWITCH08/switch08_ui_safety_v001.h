#pragma once
#include <cstdint>
namespace switch08 {
// Read-only exact-EXE observations captured on the native UI thread. This proof intentionally does not depend on the
// old main-menu Slot remaining attached.
struct ActionUiSafety {
    bool exact = false, ui = false, own_action_panel = false;
    std::uint32_t module_area = 0, world_state = 0, transition = 0, movie_state = 0;
    std::uint32_t load_cc = 0, load_c8 = 0, load_f0 = 0;
    bool no_world_idle() const {
        return exact && ui && own_action_panel && module_area == 0 && world_state == 1 && !(transition & 8u) &&
               movie_state == 0 && load_cc == 0 && load_c8 == 0 && load_f0 == 0;
    }
};
}
