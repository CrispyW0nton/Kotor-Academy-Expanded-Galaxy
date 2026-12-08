#pragma once
#include "c4_bindings_generated_v001.h"
#include "c4_wookiee_rules_v020.h"
namespace kja_c4_preview {
struct Center {
    float x, y, z;
};
// Visible MDL/MDX rest bounds, in metres, read from the published fp6f payload. Root transforms are zero; gameplay
// height/scale and model geometry stay native.
inline bool center(unsigned row, Center& value) {
    const auto* b = kja_c4::binding(row);
    if (!kja_c4_wookiee::player(row) || !b || !b->fullbody) return false;
    value =
        b->sex ? Center{-0.000026673f, 0.038444722f, 0.985133976f} : Center{0.000002533f, -0.027933768f, 1.071326017f};
    return true;
}
}
