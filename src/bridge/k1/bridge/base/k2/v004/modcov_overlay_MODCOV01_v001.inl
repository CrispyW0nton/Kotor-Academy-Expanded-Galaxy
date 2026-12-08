// The coverage notice on screen + the VERT05 wait-term hook. 2.0-only.
//  Included in the bridge's anonymous namespace right after handoff_overlay_VERT05a_v001.inl (uses peer05_render,
//  peer05_wait_default, module_rt, modrt_reason_injected, control, gui03_*). Drawing reuses the VERT05 fallback-message path
//  exactly: HUD02's qualified bridge-owned main vtable copy, Render slot 14, kja_wheel_text on the game thread, restored by
//  peer05_overlay_restore() at the top of every KjaFrame. modcov_render chains peer05_render (which chains HUD02's
//  main_render), so a VERT05 message and this notice can both show; this line sits above VERT05's (24% vs 18% height).
//  No new native address, detour or hook byte. [kja] module_notice=0 (default): nothing is drawn, NOTE lines are still logged.
kja_wheel_text::Label modcov_label;
uint32_t modcov_drawn_serial = 0;
const char* (*modcov_wait_note)() = nullptr; // LIVEKEEP01 uses this same qualified line and Render slot
bool modcov_wait_drawn = false;
void modcov_black52() { // Full-screen black over the world and the HUD while the K1 wake-up scene is not ready yet
    HGLRC ctx = wglGetCurrentContext();
    if (!ctx) return;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    using Active = void(APIENTRY*)(GLenum);
    auto active = reinterpret_cast<Active>(wglGetProcAddress("glActiveTextureARB"));
    if (active) {
        for (unsigned u = 1; u < 4; ++u) {
            active(0x84C0 + u);
            glDisable(GL_TEXTURE_2D);
        }
        active(0x84C0);
    }
    GLint mode = 0;
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, 1, 0, 1, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glDisable(GL_SCISSOR_TEST);
    glColor4f(0.f, 0.f, 0.f, 1.f);
    glBegin(GL_QUADS);
    glVertex2f(0.f, 0.f);
    glVertex2f(1.f, 0.f);
    glVertex2f(1.f, 1.f);
    glVertex2f(0.f, 1.f);
    glEnd();
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(mode);
    glPopAttrib();
}
void modcov_draw() {
    if (kja_bunk50::black52_active()) {
        modcov_black52();
        return;
    }
    const auto& n = module_rt.notice;
    const char* waiting =
        modcov_wait_note && !trask52_held ? modcov_wait_note() : nullptr; // No JKA note in the KOTOR I opening
    if (!waiting && !n.visible(GetTickCount64())) {
        modcov_wait_drawn = false;
        return;
    }
    {
        int gw = 0, gh = 0;
        if (kja_int03_hud::native_gui_size(gw, gh)) {
            static const float rgb[3] = {1.f, .85f, .6f};
            kja_int03_hud::notice(waiting ? waiting : n.text, rgb, 1.f, gw, gh);
            if (waiting) {
                if (!modcov_wait_drawn) log("LIVEKEEP01 note shown module=%s text=%s", module_rt.module, waiting);
                modcov_wait_drawn = true;
            } else if (modcov_drawn_serial != n.serial) {
                modcov_wait_drawn = false;
                modcov_drawn_serial = n.serial;
                log("MODCOV01 NOTE shown serial=%u module=%s live=%d", n.serial,
                    module_rt.module[0] ? module_rt.module : "none", int(control.active));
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
    kja_wheel_text::say(modcov_label, waiting ? waiting : n.text, 18, ctx, float(vp[2]) * .5f, float(vp[3]) * .24f, 1.f,
                        .85f, .6f, 1.f, float(vp[2]) * .94f);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(mode);
    glPopClientAttrib();
    glPopAttrib();
    if (waiting) {
        if (!modcov_wait_drawn && modcov_label.tex)
            log("LIVEKEEP01 note shown module=%s text=%s", module_rt.module, waiting);
        modcov_wait_drawn = true;
    } else if (modcov_drawn_serial != n.serial && modcov_label.tex) {
        modcov_wait_drawn = false;
        modcov_drawn_serial = n.serial;
        log("MODCOV01 NOTE shown serial=%u module=%s live=%d", n.serial,
            module_rt.module[0] ? module_rt.module : "none", int(control.active));
    }
}
void __fastcall modcov_render(uintptr_t self, void* edx, float dt) {
    peer05_render(self, edx, dt); // HUD02 main_render + the VERT05 fallback message (draws nothing when idle)
    if (GetCurrentThreadId() == game_thread) {
        __try {
            modcov_draw();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            log("MODCOV01 notice overlay fault");
        }
    }
}
void modcov_overlay_tick() {
    if (GetCurrentThreadId() != game_thread) return;
    const bool waiting = modcov_wait_note && modcov_wait_note();
    if (!waiting && !module_rt.notice.visible(GetTickCount64()) && !kja_bunk50::black52_active()) {
        modcov_wait_drawn = false;
        return;
    } // Also for the black hold
    __try {
        if (!kja_hud02::build()) return;
        auto mi = kja_hud::resolve_main();
        if (!mi) return;
        auto& vt = kja_hud02::field<uintptr_t>(mi, 0);
        if (vt != kja_hud02::vt_main && vt != kja_hud02::runtime.tables.main_copy()) return;
        kja_hud02::runtime.tables.main[14] = reinterpret_cast<uintptr_t>(&modcov_render);
        vt = kja_hud02::runtime.tables.main_copy();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        log("MODCOV01 notice overlay qualification refused");
    }
}
// VERT05 "live-on waiting=" term: the module gate's own LOADING reason is named as such, everything else as VERT05
// names it.
const char* modcov_wait_term(const kja::HostState& h, bool ja_dead) {
    if (modrt_reason_injected && h.scripted_reason == KJA_SCRIPT_LOADING && !h.gui && !h.paused && !h.dialogue &&
        !h.cutscene)
        return module_rt.wait_term();
    return peer05_wait_default(h, ja_dead);
}
// TRASK52's hold kept JKA REQUESTED but waiting, and in that state the player model was invisible through the opening.
// Now JKA mode is switched OFF in memory for the KOTOR I opening (the LiveCombat preference on disk is not touched, no
// toggle note) and switched back ON at Trask's first line - the opening runs exactly as classic mode.
void trask52_frame() {
    static bool suspended = false;
    if (!gui03_enabled) return;
    const bool held = trask52_hold();
    if (held && !suspended && gui03_preference.live) {
        suspended = true;
        gui03_preference.changed(false);
        if (gui03_off_request) gui03_off_request();
        gui03_reconcile();
        log("TRASK52 JKA mode off for the KOTOR I opening (LiveCombat preference on disk unchanged)");
    } else if (!held && suspended) {
        suspended = false;
        if (!gui03_preference.live) {
            gui03_preference.changed(true);
            gui03_reconcile();
            log("TRASK52 JKA mode back on after Trask's first line");
        }
    }
}
// Once per KjaFrame, after peer05_overlay_tick: notice policy (logs MODCOV01 NOTE) and, while one is visible, the
// overlay.
void modcov_frame() {
    trask52_frame();
    peer05_wait_term = modcov_wait_term;
    if (!module_rt.enabled) {
        if (kja_bunk50::black52_active()) modcov_overlay_tick();
        return;
    }
    module_rt.notice_step(control.requested || (gui03_enabled && gui03_read()), GetTickCount64());
    modcov_overlay_tick();
}
