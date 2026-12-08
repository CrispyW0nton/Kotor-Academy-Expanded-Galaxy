#pragma once
// GL fallback keeps its bar/text layout, but its icons use K2's loaded row ResRefs and resource manager, just like
// HUD03. No row-number disk cache. Included after wheel_text and force_selector_native at global scope.
namespace kja_force_gl_icons {
using namespace kja_hud03_native;
inline Owned icons[3]{};
inline uint32_t epoch = 0, built_epoch = ~0u;
inline bool fault = false;
inline uint64_t style = 0;
inline void hide() {
    if (!runtime.thread || GetCurrentThreadId() != runtime.thread) return;
    for (auto& c : icons) {
        const auto p = c.p;
        c.p = 0;
        if (p) {
            __try {
                reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(field<uintptr_t>(field<uintptr_t>(p, 0), 0))(p, 1);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                fault = true;
                note("FORCETIER01 GL native icon cleanup fault");
            }
        }
    }
    style = 0;
}
inline bool prepare(uintptr_t mi) {
    dump_donors_once(mi);
    const auto donor = mi + 0x750c;
    if (!qualified(mi, donor, false)) return false;
    uint64_t key = hash_bytes(1469598103934665603ull, donor + 4, 16);
    key = hash_bytes(key, donor + 0x98, 12); // native image tint, no pointer-owned data
    if (style == key && built_epoch == epoch) return true;
    hide();
    if (fault) return false;
    for (auto& c : icons) clone(c, donor, false);
    style = key;
    built_epoch = epoch;
    return true;
}
inline void render(uintptr_t mi, float dt, const kja_wheel_text::IconFrame& f) {
    const float background[3] = {-1, -1, -1};
    bool began = false;
    int pushed = 0;
    __try {
        api.begin();
        began = true;
        if (!api.push(0, 0, int(f.width), int(f.height), background, 0, 1.f)) __leave;
        ++pushed;
        const Rect clip{int(f.clip_x), int(f.height - f.clip_y - f.clip_h), int(f.clip_w), int(f.clip_h)};
        if (!api.push(clip.x, clip.y, clip.w, clip.h, background, 0, 1.f)) __leave;
        ++pushed;
        for (int i = 0; i < 3; ++i) {
            if (f.ids[i] == ~0u) continue;
            const auto p = icons[i].p;
            kja_hud03::resolve_icon(f.ids[i], runtime.read_icon, [p](const ResRef& r) { bind_icon(p, r); });
            const float s = f.size[i];
            place(p, {int(f.x[i] - s * .5f) - clip.x, int(f.height - f.y - s * .5f) - clip.y, int(s), int(s)});
            enabled(p, true);
            active(p, false);
            alpha(p, f.alpha[i]);
            draw_control(p, dt);
        }
    } __finally {
        while (pushed > 0) {
            --pushed;
            api.pop();
        }
        if (began) api.end();
    }
}
inline void draw(uintptr_t mi, float dt, const kja_wheel_text::IconFrame& f) {
    if (fault || !runtime.thread || GetCurrentThreadId() != runtime.thread || !runtime.read_icon) return;
    __try {
        if (prepare(mi)) render(mi, dt, f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        note("FORCETIER01 GL native icons fault; text remains available");
        hide();
    }
}
}
