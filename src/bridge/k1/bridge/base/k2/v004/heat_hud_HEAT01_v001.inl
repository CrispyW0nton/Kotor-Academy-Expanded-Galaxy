#include "playfix_policy_v001.h"
// Heat arc at the crosshair. Included once by bridge_v004.cpp in the bridge namespace (after
// first_person_bridge_FPV08_v002.inl, which calls heat01_overlay from fpv01_overlay after its crosshair, before the
// Force selector). Geometry and colours: kja_heat::arc_layout / arc_colour (protocol/kja_heat_HEAT01_v001.h,
// CTest-covered at 1887x999, 1920x1080 and 4:3). A thin arc of 10 segments over 80 deg hugging the right of the aim
// reticle; KOTOR HUD neutral below heat 60, amber from 60, red with a 2 Hz pulse from 85 (shape + motion back up the
// colour); locked/venting: solid red draining to 30 and the crosshair dimmed to 40 %. Drawn only while a heat weapon is
// drawn (JA status fam != 0); fades 1 s after heat reaches 0; frozen while K2 pauses. [kja] heat01_hud 0 off, 1 arc, 2
// arc + percentage. Nothing is drawn on the quick-slot bar or near the HUD03 Force selector. GL state is saved and
// restored exactly as fpv01_crosshair.
kja_heat::Fade heat01_fade;
uint64_t heat01_last_qpc = 0;
uint32_t heat01_draws = 0, heat01_draws_3p = 0;
// True while it is drawn this frame (the predicate cam03_overlay itself uses), with its reticle_y (0 top.. 1 bottom).
bool cam03_reticle_live(float& reticle_y);
bool heat01_locked() {
    if (!kja_heat_keys::on() || kja_heat_keys::k().hud <= 0) return false;
    const uint64_t now = kja::now(), freq = kja::frequency();
    if (!kja_heat_native::status_fresh(now, freq) && !(host.paused || host.gui)) return false;
    const auto& s = kja_heat_native::rt.status;
    return s.fam != 0 && (s.state == kja_heat::S_LOCKED || s.state == kja_heat::S_VENTING);
}
float heat01_crosshair_alpha() {
    return kja_heat::crosshair_alpha(heat01_locked());
}
// Seven-segment digits (own line art, no font asset) for heat01_hud=2.
void heat01_digit(float x, float y, float w, float h, int d) {
    static const unsigned char seg[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    if (d < 0 || d > 9) return;
    const unsigned m = seg[d];
    glBegin(GL_LINES);
    if (m & 1) {
        glVertex2f(x, y + h);
        glVertex2f(x + w, y + h);
    }
    if (m & 2) {
        glVertex2f(x + w, y + h);
        glVertex2f(x + w, y + h * .5f);
    }
    if (m & 4) {
        glVertex2f(x + w, y + h * .5f);
        glVertex2f(x + w, y);
    }
    if (m & 8) {
        glVertex2f(x, y);
        glVertex2f(x + w, y);
    }
    if (m & 16) {
        glVertex2f(x, y);
        glVertex2f(x, y + h * .5f);
    }
    if (m & 32) {
        glVertex2f(x, y + h * .5f);
        glVertex2f(x, y + h);
    }
    if (m & 64) {
        glVertex2f(x, y + h * .5f);
        glVertex2f(x + w, y + h * .5f);
    }
    glEnd();
}
// MDCOMBAT01 uses the same overlay entry in first and third person, on saber frames too.
#ifdef KJA_MDC_HUD
#include "stamina_draw_K1PLAYFIX01_v001.inl"
#endif
void heat01_overlay(float dt) {
#ifdef KJA_MDC_HUD
    mdc_hud_draw();
#endif
    const auto& K = kja_heat_keys::k();
    if (!K.enabled || K.hud <= 0) {
        heat01_fade = kja_heat::Fade{};
        return;
    }
    if (!wglGetCurrentContext()) return;
    const uint64_t now = kja::now(), freq = kja::frequency();
    const bool paused = host.paused || host.gui;
    const bool fresh = kja_heat_native::status_fresh(now, freq);
    const auto& s = kja_heat_native::rt.status;
    const bool weapon = (fresh || paused) && s.fam != 0;
    const float heat = kja_heat::clampf(s.heat_x100 * .01f, 0.f, 100.f);
    const bool locked = weapon && (s.state == kja_heat::S_LOCKED || s.state == kja_heat::S_VENTING);
    const float ms = dt > 0.f && dt < 1.f ? dt * 1000.f : 16.f;
    const float alpha = kja_heat::hud_alpha(heat01_fade, weapon, heat, ms, paused);
    if (alpha <= 0.f) return;
    GLint viewport[4]{}, mode = 0;
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (viewport[2] <= 0 || viewport[3] <= 0) return;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    using ActiveTex = void(APIENTRY*)(GLenum);
    const auto active = reinterpret_cast<ActiveTex>(wglGetProcAddress("glActiveTextureARB"));
    if (active) {
        for (unsigned i = 0; i < 4; ++i) {
            active(0x84c0 + i);
            glDisable(GL_TEXTURE_2D);
        }
        active(0x84c0);
    }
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
    // Else the screen centre.
    float reticle_y = .5f;
    const bool at_3p = !kja_fpv01::wants_hud() && cam03_reticle_live(reticle_y);
    const float vw = float(viewport[2]), vh = float(viewport[3]);
    const kja_heat::Arc a =
        at_3p ? kja_heat::arc_layout_at(vw, vh, kja_heat::reticle_cy(vh, reticle_y)) : kja_heat::arc_layout(vw, vh);
    const int lit = kja_heat::lit_segments(heat);
    const kja_heat::Rgba on = kja_heat::arc_colour(heat, locked, uint32_t(GetTickCount())),
                         off = kja_heat::unlit_colour();
    const float rad = 3.14159265f / 180.f, r0 = a.radius - a.thickness * .5f, r1 = a.radius + a.thickness * .5f;
    for (int i = 0; i < a.segments; ++i) {
        float s0 = 0.f, s1 = 0.f;
        kja_heat::segment_span(a, i, s0, s1);
        const kja_heat::Rgba& c = i < lit ? on : off;
        glColor4f(c.r, c.g, c.b, c.a * alpha);
        glBegin(GL_TRIANGLE_STRIP);
        for (int k = 0; k <= 4; ++k) {
            const float t = (s0 + (s1 - s0) * float(k) / 4.f) * rad;
            glVertex2f(a.cx + r0 * cosf(t), a.cy + r0 * sinf(t));
            glVertex2f(a.cx + r1 * cosf(t), a.cy + r1 * sinf(t));
        }
        glEnd();
    }
    if (K.hud >= 2) {
        const int pct = int(heat + .5f);
        const float h = 9.f * a.scale, w = 5.f * a.scale, gap = 2.f * a.scale;
        float x = a.box[2] + 4.f * a.scale;
        const float y = a.cy - h * .5f;
        glLineWidth(1.25f * a.scale);
        glColor4f(on.r, on.g, on.b, .9f * alpha);
        if (pct >= 100) {
            heat01_digit(x, y, w, h, 1);
            x += w + gap;
        }
        if (pct >= 10) {
            heat01_digit(x, y, w, h, (pct / 10) % 10);
            x += w + gap;
        }
        heat01_digit(x, y, w, h, pct % 10);
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(mode);
    glPopAttrib();
    ++heat01_draws;
    if (at_3p) ++heat01_draws_3p;
    heat01_last_qpc = now;
}
void heat01_status() {
    const auto& rt = kja_heat_native::rt;
    const auto& s = rt.status;
    log("HEAT01 hud=%d draws=%u draws_3p=%u fresh=%d fam=%s state=%s heat=%.0f lock_left_ms=%d spread_cdeg=%d tier=%u vent_presses=%u vfx=%u vfx_fault=%d",
        kja_heat_keys::k().hud, heat01_draws, heat01_draws_3p,
        int(kja_heat_native::status_fresh(kja::now(), kja::frequency())), kja_heat::fam_name(s.fam),
        kja_heat::state_name(s.state), s.heat_x100 * .01, s.lockout_remaining_ms, s.spread_cdeg, rt.tier,
        rt.vent_presses, rt.vfx_played, int(rt.vfx_fault));
}
