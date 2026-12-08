// The holstered interact prompt in JKA third and first person. Chained in front of the FPV01 overlay (crosshair + Force
// selector) as HUD02's runtime.overlay, so it runs inside HUD02's main_render on the game thread, after the native HUD
// draw. Owns no GUI object and no persistent native write.
//  - 3P (HUD02 compact): the native target panel (name label + bar, CSWGuiTargetActionMenu::Draw 0x743280) is drawn at
//    the projected point exactly as HUD02 draw_compact does for hostiles, but tinted green (creatures) or cyan (doors,
//    placeables). Hostiles keep HUD02's red compact bar and get no prompt (decision 2: a holstered click never
//    attacks).
//  - FP: the native target panel is already drawn by the HUD04/FPV03 subset for the native selection (select_now
//    forwards the INT03 pick now that resolve accepts doors); only the verb line is added, under the crosshair.
//  - Verb line: "Click: Open" / "Click: Talk" / "Click: Use" (English in c008, decision 4), or a dimmed "Move closer"
//    when the target is beyond the 4 m approach cap.
//  - Projection: creatures 0x77e970 CSWCCreature::ProjectHeadPositionToGui (HUD02's own call); doors and placeables
//    vtable +0x13C ProjectLookAtHookToScreen (CSWCObject 7f26b0 / CSWCPlaceable 843b80: lookathook, else the model).
//    Result 1 = in front; output is GUI pixels (x right, y down), as layout expects.
#pragma once
#include "hud_target_core_HUD02_v001.h"
#include "interact_native_INT03_v001.h"
#include "wheel_text_INPUT02b_v001.h"
#include <windows.h>
#include <gl/GL.h>
#include <algorithm>
#include <cmath>

namespace kja_int03_hud {
using kja_int03::Kind;
using kja_interact::field;
constexpr uint32_t none = kja_int03::none;
// pure ----
inline bool key_hint = false; // "Click/R:..." when the R interact key is bound
inline char key_text[4][32] = {"Click/R: Talk", "Click/R: Open", "Click/R: Disarm",
                               "Click/R: Use"}; // Set from the bound interact key
struct Style {
    const char* text = nullptr;
    float rgb[3]{1, 1, 1};
    float alpha = 1.f;
    bool dim = false;
};
constexpr float creature_rgb[3] = {.30f, 1.f, .42f}; // green: talk
constexpr float object_rgb[3] = {.25f, .90f, 1.f};   // cyan: doors and placeables
constexpr float mine_rgb[3] = {1.f, .62f, .18f};     // Amber: mines (K2's own Disable/Recover labels via INT04)
inline Style style(Kind kind, bool hostile, bool in_reach) {
    Style s;
    const auto v = kja_int03::verb(kind, hostile);
    if (v == kja_int03::Verb::none) return s;
    const float* c = kind == Kind::creature ? creature_rgb : kind == Kind::mine ? mine_rgb : object_rgb;
    for (unsigned i = 0; i < 3; ++i) s.rgb[i] = c[i];
    if (!in_reach) {
        s.text = "Move closer";
        s.alpha = .55f;
        s.dim = true;
        return s;
    }
    if (key_hint)
        s.text = key_text[v == kja_int03::Verb::talk     ? 0
                          : v == kja_int03::Verb::open   ? 1
                          : v == kja_int03::Verb::disarm ? 2
                                                         : 3];
    else
        s.text = v == kja_int03::Verb::talk     ? "Click: Talk"
                 : v == kja_int03::Verb::open   ? "Click: Open"
                 : v == kja_int03::Verb::disarm ? "Click: Disarm"
                                                : "Click: Use";
    return s;
}
struct Point {
    float x = 0, y = 0;
};
// GUI coordinates (y down). Below the tinted panel when it is drawn, otherwise under the crosshair.
inline Point anchor(const kja_hud02::Layout& l, int gui_w, int gui_h) {
    const float s = std::clamp(gui_h / 1080.f, .75f, 1.5f);
    if (l.shown) return {l.panel.x + l.panel.w * .5f, l.panel.y + l.panel.h + 14 * s};
    return {gui_w * .5f, gui_h * .5f + 52 * s};
}
// GUI pixels -> GL window pixels (y up) for a viewport of view_w x view_h.
inline Point to_gl(Point p, int gui_w, int gui_h, int view_w, int view_h) {
    if (gui_w <= 0 || gui_h <= 0) return {};
    return {p.x * view_w / float(gui_w), view_h - p.y * view_h / float(gui_h)};
}
// what the glue supplies each overlay call ----
struct View {
    bool active = false, drawn = false, compact = true, fp = false;
    uint32_t hud_target = none; // kja_hud02::runtime.target.id (what select_now forwarded)
    kja_int03::Shown shown{};   // kja_target02::shown
};
using Overlay = void (*)(uintptr_t, float);
struct Api {
    View (*view)() = nullptr;                   // bridge glue (kja_target02/kja_hud02/kja_fpv01)
    uintptr_t (*object)(uint32_t id) = nullptr; // client object for a server id (default below)
    uint8_t(__thiscall* project_creature)(uintptr_t, kja_vec3*) =
        reinterpret_cast<uint8_t(__thiscall*)(uintptr_t, kja_vec3*)>(0x77e970);
    bool (*gui_size)(int& w, int& h) = nullptr; // GUI manager +0x6C/+0x6E (default below)
    void (*panel)(uintptr_t mi, float dt, const kja_hud02::Layout&,
                  const float* rgb) = nullptr; // tinted native target panel
    void (*text)(const char* s, Point gui, const float* rgb, float alpha, int gui_w, int gui_h) = nullptr;
    Overlay previous = nullptr;            // fpv01_overlay
    const char* (*drawn_text)() = nullptr; // "R: Use" with a weapon drawn
};
inline Api api;
struct Stats {
    unsigned overlays = 0, panels = 0, texts = 0, projected = 0, unprojected = 0, faults = 0;
    bool disabled = false;
};
inline Stats stats;
inline bool enabled = true; // [kja] interact_prompt
constexpr unsigned slot_project_lookat = 0x13c;
// The projection a kind uses. Creatures: the client creature (As cast +0x2C) through 0x77e970 with the native head
// height; doors/placeables: their own vtable +0x13C. Returns true only for "in front" (1).
inline bool project(uintptr_t obj, Kind kind, kja_vec3& out) {
    out = {};
    if (!obj || kind == Kind::none) return false;
    if (kind == Kind::creature) {
        const auto cc = kja_interact::vcast(obj, kja_int03::slot_as_creature);
        return cc && api.project_creature(cc, &out) == 1;
    }
    using Project = uint8_t(__thiscall*)(uintptr_t, kja_vec3*);
    return reinterpret_cast<Project>(field<uintptr_t>(field<uintptr_t>(obj, 0), slot_project_lookat))(obj, &out) == 1;
}
// retail defaults ----
inline uintptr_t native_object(uint32_t id) {
    kja_int03::Native n;
    if (!kja_int03::native(n)) return 0;
    return kja_int03::client_object(n, id);
}
inline bool native_gui_size(int& w, int& h) {
    kja_int03::Native n;
    if (!kja_int03::native(n)) return false;
    const auto manager = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x0073fea0)(n.cl);
    if (!manager) return false;
    w = field<int16_t>(manager, 0x6c);
    h = field<int16_t>(manager, 0x6e);
    return w >= 320 && h >= 240;
}
// Versioned copy of HUD02 draw_at (hud_target_FPV01_v003.h) with the bar border tint as a parameter instead of red.
// Same controls (+0x19C4 name, +0x187C, +0x1734, +0x1B0C bar), same panel rect +0x1714, every value restored.
constexpr unsigned kept_offsets[4] = {0x19c4, 0x187c, 0x1734, 0x1b0c};
inline void extent_at(uintptr_t ctl, const kja_hud02::Rect& r) {
    reinterpret_cast<void(__thiscall*)(uintptr_t, const kja_hud02::Rect*)>(
        field<uintptr_t>(field<uintptr_t>(ctl, 0), 4))(ctl, &r);
}
inline void native_panel(uintptr_t mi, float dt, const kja_hud02::Layout& l, const float* tint) {
    using kja_hud02::Rect;
    if (!l.shown) return;
    Rect old_panel = field<Rect>(mi, 0x1714), old[4]{};
    for (unsigned i = 0; i < 4; ++i) old[i] = field<Rect>(mi, kept_offsets[i] + 4);
    const uintptr_t rgb = mi + 0x1b0c + 0xe4 + 0x28;
    const kja_vec3 old_rgb = field<kja_vec3>(rgb, 0);
    unsigned changed = 0;
    __try {
        field<Rect>(mi, 0x1714) = l.panel;
        for (unsigned i = 0; i < 4; ++i) {
            ++changed;
            extent_at(mi + kept_offsets[i], (i == 0 || i == 3) ? l.bar : l.name);
        }
        field<kja_vec3>(rgb, 0) = {tint[0], tint[1], tint[2]};
        reinterpret_cast<void(__thiscall*)(uintptr_t, float)>(0x00743280)(mi + 0xcc, dt);
    } __finally {
        field<kja_vec3>(rgb, 0) = old_rgb;
        field<Rect>(mi, 0x1714) = old_panel;
        for (unsigned i = 0; i < changed; ++i) extent_at(mi + kept_offsets[i], old[i]);
    }
}
inline kja_wheel_text::Label label;
inline void gl_text_label(kja_wheel_text::Label& label, const char* s, Point gui, const float* rgb, float alpha,
                          int gui_w, int gui_h) {
    const HGLRC ctx = wglGetCurrentContext();
    if (!ctx || !s || !s[0]) return;
    GLint viewport[4]{}, mode = 0;
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (viewport[2] < 320 || viewport[3] < 240) return;
    const Point p = to_gl(gui, gui_w, gui_h, viewport[2], viewport[3]);
    const float sc = std::clamp(viewport[3] / 1080.f, .75f, 1.5f);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    using ActiveTex = void(APIENTRY*)(GLenum);
    static ActiveTex active = reinterpret_cast<ActiveTex>(wglGetProcAddress("glActiveTextureARB"));
    if (active) {
        for (GLenum u = 3; u >= 1; --u) {
            active(0x84C0 + u);
            glDisable(GL_TEXTURE_2D);
        }
        active(0x84C0);
    }
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, viewport[2], 0, viewport[3], -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    const int px = int(17 * sc);
    // Same backing as the HUD03 selector bar (dark teal plate, 1 px frame in the verb colour).
    if (kja_wheel_text::make(label, s, px, ctx)) {
        // The retail tooltip panel; a red caller keeps K2's warning red, everything else the game's own HUD colours.
        const float hw = std::min(label.w * .5f + 10 * sc, viewport[2] * .48f), hh = label.h * .5f + 4 * sc;
        const float x = std::clamp(p.x, hw + 6 * sc, viewport[2] - hw - 6 * sc);
        const bool warn = rgb[0] > .7f && rgb[1] < .62f && rgb[2] < .55f;
        static constexpr float red_frame[3] = {.74f, .11f, .0f}, red_text[3] = {1.f, .55f, .42f};
        const auto& look = kja_wheel_text::look355;
        const float* ink = warn ? red_text : look.text;
        kja_wheel_text::frame355(x - hw, p.y - hh, x + hw, p.y + hh, 7 * sc, warn ? red_frame : look.frame, alpha);
        kja_wheel_text::say(label, s, px, ctx, x, p.y, ink[0], ink[1], ink[2], alpha, viewport[2] * .46f);
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(mode);
    glPopClientAttrib();
    glPopAttrib();
}
inline void gl_text(const char* s, Point gui, const float* rgb, float alpha, int gui_w, int gui_h) {
    gl_text_label(label, s, gui, rgb, alpha, gui_w, gui_h);
}
// One stack at the top centre. The first notice drawn in a frame takes the top line, the next one the line under it.
inline uint32_t notice_stamp = ~0u;
inline int notice_lines = 0;
inline int notice_line() {
    if (notice_stamp != frame) {
        notice_stamp = frame;
        notice_lines = 0;
    }
    return notice_lines++;
}
inline float notice_y(int line, int h) {
    const float s = std::clamp(h / 1080.f, .75f, 1.5f);
    return (44.f + 34.f * float(line)) * s;
}
inline void notice(const char* s, const float* rgb, float alpha, int w, int h) {
    static kja_wheel_text::Label lines[6];
    const int i = notice_line();
    if (i >= 6 || !s || !s[0]) return;
    gl_text_label(lines[i], s, {float(w) * .5f, notice_y(i, h)}, rgb, alpha, w, h);
}
// the overlay ----
// Returns what it drew: 0 nothing, 1 verb only, 2 panel + verb.
inline int draw(uintptr_t mi, float dt) {
    if (!enabled || stats.disabled || !api.view) return 0;
    const View v = api.view();
    const auto& s = v.shown;
    if (v.active && v.drawn && api.drawn_text) { // The drawn R line under the crosshair (no panel: HUD02 owns it)
        const char* t = api.drawn_text();
        if (!t || !t[0]) return 0;
        int w = 0, h = 0;
        if (!(api.gui_size ? api.gui_size(w, h) : native_gui_size(w, h))) return 0;
        const kja_hud02::Layout none_layout{};
        (api.text ? api.text : gl_text)(t, anchor(none_layout, w, h), object_rgb, .85f, w, h);
        ++stats.texts;
        return 1;
    }
    if (!v.active || v.drawn || s.id == none || s.id != v.hud_target) return 0;
    const Style st = style(s.kind, s.hostile, s.in_reach);
    if (!st.text) return 0;
    int gw = 0, gh = 0;
    if (!(api.gui_size ? api.gui_size(gw, gh) : native_gui_size(gw, gh))) return 0;
    const auto obj = api.object ? api.object(s.id) : native_object(s.id);
    if (!obj) return 0;
    kja_hud02::Layout l;
    if (!v.fp && v.compact &&
        (field<uint32_t>(mi, 0x1c78) & 1)) { // the native target menu is up (draw_compact's own test)
        kja_vec3 p{};
        if (project(obj, s.kind, p)) {
            ++stats.projected;
            l = kja_hud02::layout(p.x, p.y, gw, gh, field<int>(mi, 0x1744));
            if (l.shown) {
                (api.panel ? api.panel : native_panel)(mi, dt, l, st.rgb);
                ++stats.panels;
            }
        } else
            ++stats.unprojected;
    }
    (api.text ? api.text : gl_text)(st.text, anchor(l, gw, gh), st.rgb, st.alpha, gw, gh);
    ++stats.texts;
    return l.shown ? 2 : 1;
}
inline void overlay(uintptr_t mi, float dt) {
    ++stats.overlays;
    __try {
        draw(mi, dt);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ++stats.faults;
        stats.disabled = true;
        INT03_LOG("INT03 prompt fault=%u: prompt disabled, HUD unchanged", stats.faults);
    }
    if (api.previous)
        api.previous(mi, dt); // always exactly once: the crosshair and the Force selector never depend on INT03
}
inline Overlay chain(Overlay previous) {
    api.previous = previous;
    return &overlay;
}
inline void status() {
    INT03_LOG(
        "INT03 prompt enabled=%d overlays=%u panels=%u texts=%u projected=%u unprojected=%u faults=%u disabled=%d",
        int(enabled), stats.overlays, stats.panels, stats.texts, stats.projected, stats.unprojected, stats.faults,
        int(stats.disabled));
}
}
