#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include "fp_perf327.h"
namespace kja_fpv01 {
using Draw = void(__thiscall*)(uintptr_t, float);
struct Hud {
    bool keep = false, disabled = false, built = false;
    bool (*hidden)() = nullptr;
    bool (*requested)() = nullptr;
    void (*subset)(uintptr_t, float) = nullptr;
    uintptr_t button[41]{};
    unsigned draws = 0, faults = 0;
};
inline Hud hud;
static void __fastcall no_draw(uintptr_t, void*, float) {}
inline bool make_button(const uintptr_t* table) {
    if (table[15] != 0x0041a0a0) return false;
    memcpy(hud.button, table, sizeof(hud.button));
    hud.button[15] = reinterpret_cast<uintptr_t>(&no_draw);
    hud.built = true;
    return true;
}
inline bool wants_hud() {
    return !hud.keep && !hud.disabled && hud.hidden && hud.hidden();
}
// Native Draw keeps refreshing portraits/action queues/HP. The global controls only its final contents block
// (0074BFxx); one earlier feedback button draws outside that block. Copy its known Render slot, retaining all
// updates/HitTest. No GUI resources, control list, or control visibility bits are changed.
inline bool render_hud(uintptr_t mi, float dt, Draw draw, volatile int32_t* contents) {
    if (hud.subset) {
        const int32_t old = *contents;
        __try {
            *contents = 0;
            draw(mi, dt);
            ++hud.draws;
        } __finally {
            *contents = old;
        }
        // Keep native feedback outside the contents block, then only the required current-instance controls. Never
        // replay a partially completed draw.
        if (old) fp327::timed(fp327::hud_subset, [&] { hud.subset(mi, dt); });
        return true;
    }
    const auto copy = reinterpret_cast<uintptr_t>(&hud.button[1]);
    auto* vp = reinterpret_cast<uintptr_t*>(mi + 0x1523c);
    const auto old_vt = *vp;
    if (!hud.built || old_vt != 0x00987a1c) {
        hud.disabled = true;
        return false;
    } // foreign direct-draw class: fail open
    const int32_t old = *contents;
    __try {
        *vp = copy;
        *contents = 0;
        draw(mi, dt);
        ++hud.draws;
    } __finally {
        // All bits of the native suppression word restore, even after SEH.
        *contents = old;
        if (*vp == copy) *vp = old_vt;
    }
    return true;
}
inline bool render_hud(uintptr_t mi, float dt, Draw draw) {
    if (!hud.subset && !hud.built && !make_button(reinterpret_cast<const uintptr_t*>(0x00987a1c - 4))) {
        hud.disabled = true;
        return false;
    }
    return render_hud(mi, dt, draw, reinterpret_cast<volatile int32_t*>(0x00a106dc));
}
}
