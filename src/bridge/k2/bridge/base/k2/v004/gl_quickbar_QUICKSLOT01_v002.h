#pragma once
// The GL fallback Force bar (kja_wheel_text) redrawn in the quick bar's look, used only when the native quickbar-style
// selector is refused or faulted (or HUD03 runs in GL mode) and [kja] force_selector_style=1. Same state (text, ids,
// slide, castable, refusal note), same GL state save/restore and the same optional native icon path; only geometry and
// palette change: one
// moulding-style panel with quick-slot-sized frames (previous | current | next, or the current one alone in a narrow gap).
// up/down chevrons inside the current frame like a multi-entry quick slot, the Force key letter above the current frame
// and the name/cost line above it. Placement comes from the same kja_qs01::force_layout as the native selector, fed
// with the live rects (geo.lay, GUI pixels; force_selector_bridge_QUICKSLOT01_v002.inl), so the GL bar sits in the free
// gap right of the queue and left of the toggles/portrait on every resolution, aspect ratio and HUD06 work area. The
// fixed position remains only when no layout is available at all (no readable quick slot rects, or no free gap in the
// bottom row). GUI pixels = viewport pixels with y flipped. Fonts here are GDI (fallback only); the native path uses
// K2's own HUD font.
#include "wheel_text_INPUT02b_v001.h"
#include "quickslot_core_QUICKSLOT01_v002.h"
namespace kja_qs01_gl {
struct Geometry {
    bool known = false;
    float slot_w = 0, slot_h = 0, pitch = 0, row_top = 0, row_h = 0;
    kja_qs01::ForceLayout lay{};
}; // GUI pixels (y down)
inline Geometry geo{};
inline char key[8] = "F";
inline float key_alpha = .55f;
inline unsigned draws = 0, placed_draws = 0;
inline kja_wheel_text::Label labels[4];
inline void tri(float cx, float cy, float w, float h, bool up) {
    glBegin(GL_TRIANGLES);
    if (up) {
        glVertex2f(cx - w * .5f, cy - h * .5f);
        glVertex2f(cx + w * .5f, cy - h * .5f);
        glVertex2f(cx, cy + h * .5f);
    } else {
        glVertex2f(cx - w * .5f, cy + h * .5f);
        glVertex2f(cx + w * .5f, cy + h * .5f);
        glVertex2f(cx, cy - h * .5f);
    }
    glEnd();
}
// Pure geometry (GL window coordinates, y up) for tests and the draw. N frames, the current one at index center.
struct Bars {
    bool placed = false;
    int n = 3, center = 1;
    float pitch = 0;
    float panel[4], slot[3][4], up[3], down[3], key_y, caption_y, refusal_y, cx;
};
inline Bars bars(float W, float H) {
    Bars b{};
    const float s = std::clamp(H / 1080.f, .75f, 1.5f);
    const auto& L = geo.lay;
    if (L.shown && L.slots >= 1 && L.slots <= 3) {
        // The shared quick-bar layout (GUI pixels, y down) flipped into GL window coordinates.
        auto bottom = [&](const kja_qs01::Rect& r) { return H - float(r.y) - float(r.h); };
        b.placed = true;
        b.n = L.slots;
        b.center = L.center;
        b.pitch = float(L.pitch);
        b.panel[0] = float(L.panel.x);
        b.panel[1] = bottom(L.panel);
        b.panel[2] = float(L.panel.x + L.panel.w);
        b.panel[3] = b.panel[1] + float(L.panel.h);
        for (int i = 0; i < b.n; ++i) {
            const auto& r = L.slot[i];
            b.slot[i][0] = float(r.x);
            b.slot[i][1] = bottom(r);
            b.slot[i][2] = float(r.x + r.w);
            b.slot[i][3] = b.slot[i][1] + float(r.h);
        }
        const auto& c = L.slot[L.center];
        b.cx = float(c.x) + float(c.w) * .5f;
        const float aw = std::min(float(L.up.w), float(c.w) * .42f);
        b.up[0] = float(L.up.x) + float(L.up.w) * .5f;
        b.up[1] = bottom(L.up) + float(L.up.h) * .5f;
        b.up[2] = aw;
        b.down[0] = float(L.down.x) + float(L.down.w) * .5f;
        b.down[1] = bottom(L.down) + float(L.down.h) * .5f;
        b.down[2] = aw;
        b.key_y = bottom(L.key) + float(L.key.h) * .5f;
        b.caption_y = bottom(L.caption) + float(L.caption.h) * .5f;
        b.refusal_y = bottom(L.refusal) + float(L.refusal.h) * .5f;
        return b;
    }
    const float sw = geo.known && geo.slot_w > 8 ? geo.slot_w : 66 * s,
                sh = geo.known && geo.slot_h > 8 ? geo.slot_h : 103 * s;
    const float pitch = geo.known && geo.pitch >= sw ? geo.pitch : sw + 12 * s, margin = std::max(3.f, sw * .07f);
    const float row_h = geo.known && geo.row_h > sh ? geo.row_h : sh + 2 * margin;
    const float top_gui = geo.known && geo.row_top > 0 ? geo.row_top : H - row_h - 6 * s;
    const float w = 2 * margin + sw + 2 * pitch, cx = W * .708f;
    const float y0 = H - top_gui - row_h; // GL bottom of the row
    b.pitch = pitch;
    b.cx = cx;
    b.panel[0] = cx - w * .5f;
    b.panel[1] = y0;
    b.panel[2] = cx + w * .5f;
    b.panel[3] = y0 + row_h;
    const float sy0 = y0 + (row_h - sh) * .5f;
    for (int i = 0; i < 3; ++i) {
        const float x0 = b.panel[0] + margin + i * pitch;
        b.slot[i][0] = x0;
        b.slot[i][1] = sy0;
        b.slot[i][2] = x0 + sw;
        b.slot[i][3] = sy0 + sh;
    }
    const float ax = (b.slot[1][0] + b.slot[1][2]) * .5f, aw = sw * .42f, ah = sh * .11f;
    b.up[0] = ax;
    b.up[1] = b.slot[1][3] - ah * .9f;
    b.up[2] = aw;
    b.down[0] = ax;
    b.down[1] = b.slot[1][1] + ah * .9f;
    b.down[2] = aw;
    b.key_y = b.panel[3] + 11 * s;
    b.caption_y = b.key_y + 22 * s;
    b.refusal_y = b.caption_y + 20 * s;
    return b;
}
inline void draw(uintptr_t mi, float dt) {
    using namespace kja_wheel_text;
    if (!enabled || !text[0]) return;
    const HGLRC ctx = wglGetCurrentContext();
    if (!ctx) return;
    GLint viewport[4]{}, mode = 0;
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (viewport[2] < 320 || viewport[3] < 240) return;
    const float W = float(viewport[2]), H = float(viewport[3]), s = std::clamp(H / 1080.f, .75f, 1.5f);
    const uint64_t ms = GetTickCount64();
    const Bars b = bars(W, H);
    const float pitch = b.pitch;
    const int n = b.n, ci = b.center;
    const float t = slide_ms && ms >= slide_ms ? std::min(1.f, float(ms - slide_ms) / 160.f) : 1.f,
                off = (1.f - t) * float(dir) * pitch;
    const bool sliding = t < 1.f;
    const auto& P = kja_qs01::palette;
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
    glOrtho(0, W, 0, H, -1, 1);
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
    // Moulding: dark fill + teal frame (the quick bar's LBL_MOULDING3 colours).
    glColor4f(P.fill[0], P.fill[1], P.fill[2], P.fill[3]);
    rect(b.panel[0], b.panel[1], b.panel[2], b.panel[3], true);
    glLineWidth(2.f * s);
    glColor4f(P.frame[0], P.frame[1], P.frame[2], .95f);
    rect(b.panel[0], b.panel[1], b.panel[2], b.panel[3], false);
    glLineWidth(1.5f * s);
    for (int i = 0; i < n; ++i) {
        const bool center = i == ci;
        glColor4f(.0f, .0f, .0f, .35f);
        rect(b.slot[i][0], b.slot[i][1], b.slot[i][2], b.slot[i][3], true);
        if (center && castable)
            glColor4f(P.teal[0], P.teal[1], P.teal[2], .85f);
        else
            glColor4f(P.frame[0], P.frame[1], P.frame[2], center ? .9f : .6f);
        rect(b.slot[i][0], b.slot[i][1], b.slot[i][2], b.slot[i][3], false);
    }
    const float isz = (b.slot[ci][2] - b.slot[ci][0]) * .82f, iy = (b.slot[ci][1] + b.slot[ci][3]) * .5f;
    glEnable(GL_SCISSOR_TEST);
    glScissor(viewport[0] + GLint(b.slot[0][0]), viewport[1] + GLint(b.slot[0][1]),
              GLsizei(b.slot[n - 1][2] - b.slot[0][0]), GLsizei(b.slot[0][3] - b.slot[0][1]));
    const float xs[3] = {b.cx - pitch + off, b.cx + off, b.cx + pitch + off};
    const GLuint tp = draw_native_icons ? 0 : kja_wheel_text::icon(prev_id, ctx),
                 tc = draw_native_icons ? 0 : kja_wheel_text::icon(cur_id, ctx),
                 tn = draw_native_icons ? 0 : kja_wheel_text::icon(next_id, ctx);
    quad_tex(tp, xs[0], iy, isz, .35f);
    quad_tex(tn, xs[2], iy, isz, .35f);
    quad_tex(tc, xs[1], iy, isz, castable ? 1.f : .45f);
    glDisable(GL_SCISSOR_TEST);
    // Chevrons inside the current frame, olive like K2's arrows; the one in the slide direction lights teal.
    if (prev_id != 0xffffffffu || next_id != 0xffffffffu) {
        for (int u = 0; u < 2; ++u) {
            const bool lit = sliding && (u == 0 ? dir > 0 : dir < 0);
            const float* a = u == 0 ? b.up : b.down;
            if (lit)
                glColor4f(P.teal[0], P.teal[1], P.teal[2], 1.f);
            else
                glColor4f(P.arrow[0], P.arrow[1], P.arrow[2], .9f);
            tri(a[0], a[1], a[2], a[2] * .45f, u == 0);
        }
    }
    const int fpx = int(15 * s);
    say(labels[1], key, int(16 * s), ctx, b.cx, b.key_y, P.teal[0], P.teal[1], P.teal[2], key_alpha);
    say(labels[0], text, fpx, ctx, b.cx, b.caption_y, .80f, .96f, .92f, 1.f, W * .3f);
    if (!castable && note[0]) say(labels[2], note, fpx, ctx, b.cx, b.refusal_y, 1.f, .62f, .5f, 1.f, W * .3f);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(mode);
    glPopClientAttrib();
    glPopAttrib();
    ++draws;
    if (b.placed) ++placed_draws;
    if (draw_native_icons) {
        const IconFrame f{{prev_id, cur_id, next_id},
                          {xs[0], xs[1], xs[2]},
                          iy,
                          {isz, isz, isz},
                          {.35f, castable ? 1.f : .45f, .35f},
                          W,
                          H,
                          b.slot[0][0],
                          b.slot[0][1],
                          b.slot[n - 1][2] - b.slot[0][0],
                          b.slot[0][3] - b.slot[0][1]};
        draw_native_icons(mi, dt, f);
    }
}
} // namespace kja_qs01_gl
