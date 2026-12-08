// Supersedes handoff_overlay_VERT05a_v001.inl (never include both). Identical drawing; the text is peer05_message_text
// (one honest message per fallback class, or "reconnecting" while HANDOFF02 retries) and it stays visible while a
// reconnect/auto-retry runs. handoff02=0 shows the VERT05a fixed fallback_message. Uses HUD02's existing qualified,
// bridge-owned main vtable copy. No new native address or detour. Arm only the main Render slot, leaving vanilla child
// controls.
kja_wheel_text::Label peer05_label;
void peer05_draw() {
    const bool restarting = peer05_snapshot.restarting;
    if (!peer05_message_visible()) return;
    {
        int gw = 0, gh = 0;
        if (kja_int03_hud::native_gui_size(gw, gh)) {
            static const float rgb[3] = {1.f, .85f, .6f};
            const char* line = restarting ? "Restarting Jedi Academy" : peer05_message_text();
            kja_int03_hud::notice(line, rgb, 1.f, gw, gh);
            if (!restarting && !peer05_message_drawn) {
                peer05_message_drawn = true;
                log("VERT05 peer fallback message=shown live=%d", int(control.active));
                if (h02_on())
                    log("HANDOFF02 message shown class=%s reconnecting=%d text=\"%s\"", kja_handoff02::name(h02.cls),
                        int(h02.reconnecting), line);
            }
            return;
        }
    }
    HGLRC ctx = wglGetCurrentContext();
    if (!ctx) return;
    GLint vp[4]{}, mode = 0;
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (vp[2] < 320 || vp[3] < 240) return;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    using Active = void(APIENTRY*)(GLenum);
    auto active = reinterpret_cast<Active>(wglGetProcAddress("glActiveTextureARB"));
    if (active) {
        for (unsigned u = 1; u < 4; ++u) {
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
    glOrtho(0, vp[2], 0, vp[3], -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    const char* text = restarting ? "Restarting Jedi Academy" : peer05_message_text();
    kja_wheel_text::say(peer05_label, text, 18, ctx, float(vp[2]) * .5f, float(vp[3]) * .18f, 1.f, .85f, .6f, 1.f,
                        float(vp[2]) * .94f);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(mode);
    glPopClientAttrib();
    glPopAttrib();
    if (!restarting && !peer05_message_drawn && peer05_label.tex) {
        peer05_message_drawn = true;
        log("VERT05 peer fallback message=shown live=%d", int(control.active));
        if (h02_on())
            log("HANDOFF02 message shown class=%s reconnecting=%d text=\"%s\"", kja_handoff02::name(h02.cls),
                int(h02.reconnecting), text);
    }
}
void __fastcall peer05_render(uintptr_t self, void* edx, float dt) {
    kja_hud02::main_render(self, edx, dt);
    if (GetCurrentThreadId() == game_thread) {
        __try {
            peer05_draw();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            log("VERT05 fallback overlay fault");
        }
    }
}
void peer05_overlay_restore() {
    if (GetCurrentThreadId() != game_thread || !kja_hud02::runtime.built) return;
    __try {
        auto mi = kja_hud::resolve_main();
        if (mi) kja_hud02::apply_at(mi, false);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void peer05_overlay_tick() {
    if (GetCurrentThreadId() != game_thread) return;
    if (!peer05_message_visible()) return;
    __try {
        if (!kja_hud02::build()) return;
        auto mi = kja_hud::resolve_main();
        if (!mi) return;
        auto& vt = kja_hud02::field<uintptr_t>(mi, 0);
        if (vt != kja_hud02::vt_main && vt != kja_hud02::runtime.tables.main_copy()) return;
        kja_hud02::runtime.tables.main[14] = reinterpret_cast<uintptr_t>(&peer05_render);
        vt = kja_hud02::runtime.tables.main_copy();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("VERT05 fallback overlay qualification refused");
    }
}
