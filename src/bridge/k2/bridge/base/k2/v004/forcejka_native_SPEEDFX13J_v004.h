#pragma once
// HUD02 post_native callback, immediately before its visible overlay chain, also on native fallback.
#include "forcejka_wire_SPEEDFX13J_v002.h"
#include "speed_policy_SPEEDFX13J_v002.h"
namespace kja_forcejka {
inline bool fx = true, slow = true, continuity = true, fov_on = true, history_on = true, wash = true,
            diagnostics = true;
inline uint32_t grace_ms = 400, tier = 0, terms = ~0u, visual_serial = 0;
inline float world = 1.f, weight = 0.f;
inline uint64_t stamp = 0;
inline uint32_t epoch = 0;
inline kja_speedfx13j::Policy policy;
inline kja_forcejka_wire::Mapping wire;
inline void (*logf)(const char*, ...) = nullptr;
inline void frame(const kja_speed_native::Sample& sample, uint32_t failed, bool cast, uint32_t player, uint32_t area,
                  uint32_t host_epoch) {
    const uint64_t now = GetTickCount64();
    const float dt = stamp && now >= stamp ? float(std::min<uint64_t>(now - stamp, 100)) * .001f : 0.f;
    stamp = now;
    if (!sample.valid) failed |= kja_speedfx13j::Sample;
    const auto previous = policy;
    const uint32_t next = policy.step(now, player, area, host_epoch, sample.tier, failed, cast, continuity, grace_ms);
    if (previous.player != player || previous.area != area || previous.epoch != host_epoch || (!next && tier)) {
        weight = 0.f;
        ++visual_serial;
    }
    epoch = host_epoch;
    weight = fx && next ? std::min(1.f, weight + dt * 5.f) : 0.f; // expiry and every real stop are immediate
    world = slow && next >= 2 ? (next == 2 ? .5f : .25f) : 1.f;
    if (diagnostics && logf && (failed != terms || next != tier || policy.lease != previous.lease))
        logf(
            "SPEEDFX13J gate failed=0x%04x native=%u tier=%u->%u cast=%d lease=%d age_ms=%llu player=%08x area=%08x epoch=%u "
            "bits=player,focus,gui,pause,loading,no_world,script,module,requested,mode,owner,dead,sample,unknown_owner",
            failed, sample.tier, tier, next, int(cast), int(policy.lease), policy.seeded ? now - policy.good : 0,
            player, area, host_epoch);
    if (next != tier && logf)
        logf("FORCEJKA speed host tier=%u->%u fx=%d world=%.2f usable=%d", tier, next, int(fx), double(world),
             int(!failed));
    terms = failed;
    tier = next;
    kja_forcejka_wire::Host h;
    h.player = player;
    h.area = area;
    h.epoch = host_epoch;
    h.tier = tier;
    h.fx = fx;
    h.slow = (slow ? 1u : 0u) |
             (policy.lease ? 2u : 0u); // version 2: bit 1 is a cosmetic/clock lease, never input ownership
    LARGE_INTEGER q{};
    QueryPerformanceCounter(&q);
    h.qpc = uint64_t(q.QuadPart);
    if (wire.open(true)) kja_forcejka_wire::write(wire.data, h);
}
inline float fov(float base) {
    if (!fx || !fov_on || !tier || !stamp || GetTickCount64() - stamp > 250 || host.gui || host.paused ||
        !host.foreground)
        return base;
    const float result = kja_speedfx13j::widen(base, weight);
    static uint32_t logged = ~0u;
    if (diagnostics && logf && weight >= .99f && logged != visual_serial) {
        logged = visual_serial;
        logf("SPEEDFX13J camera native_vfov=%.2f speed_vfov=%.2f tier=%u compare_restore=CAM01", double(base),
             double(result), tier);
    }
    return result;
}
inline uintptr_t gl_proc(const char* name) {
    const uintptr_t p = reinterpret_cast<uintptr_t>(wglGetProcAddress(name));
    return p > 3 && p != ~uintptr_t(0) ? p : 0;
}
inline void quad() {
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0);
    glVertex2f(0, 0);
    glTexCoord2f(1, 0);
    glVertex2f(1, 0);
    glTexCoord2f(1, 1);
    glVertex2f(1, 1);
    glTexCoord2f(0, 1);
    glVertex2f(0, 1);
    glEnd();
}
inline void screen(uintptr_t mi, float dt) {
    (void)mi;
    (void)dt;
    static HGLRC context = nullptr;
    static GLuint texture[3]{};
    static int width = 0, height = 0, count = 0, head = 0;
    static uint32_t serial = ~0u, proof_serial = ~0u;
    static uint64_t captured = 0, last_draw = 0;
    const uint64_t now = GetTickCount64();
    if (!fx || !tier || weight <= 0 || now - stamp > 250 || GetCurrentThreadId() != game_thread ||
        !wglGetCurrentContext() || host.gui || host.paused || !host.foreground || !host.player_valid) {
        count = 0;
        captured = last_draw = 0;
        return;
    }
    GLint vp[4]{}, mode = GL_MODELVIEW;
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    // Three RGB frames at most 36 MiB; no video readback, no unbounded allocation.
    if (vp[2] < 1 || vp[3] < 1 || uint64_t(vp[2]) * uint64_t(vp[3]) > 4194304u) return;
    if (context != wglGetCurrentContext()) {
        context = wglGetCurrentContext();
        texture[0] = texture[1] = texture[2] = 0;
        width = height = 0;
        count = 0;
    }
    if (serial != visual_serial || width != vp[2] || height != vp[3] || (last_draw && now - last_draw > 100)) {
        serial = visual_serial;
        count = 0;
        captured = 0;
    }
    last_draw = now;
    using Active = void(APIENTRY*)(GLenum);
    using Program = void(APIENTRY*)(GLuint);
    using Bind = void(APIENTRY*)(GLenum, GLuint);
    using Equation = void(APIENTRY*)(GLenum);
    const auto active = reinterpret_cast<Active>(gl_proc("glActiveTexture"));
    const auto program = reinterpret_cast<Program>(gl_proc("glUseProgram"));
    const auto bindfb = reinterpret_cast<Bind>(gl_proc("glBindFramebuffer"));
    const auto bindbuffer = reinterpret_cast<Bind>(gl_proc("glBindBuffer"));
    const auto equation = reinterpret_cast<Equation>(gl_proc("glBlendEquation"));
    GLint unit = 0, current_program = 0, drawfb = 0, readfb = 0, readbuffer = 0, drawbuffer = 0, packbuffer = 0;
    if (program) glGetIntegerv(0x8b8d, &current_program);
    if (bindfb) {
        glGetIntegerv(0x8ca6, &drawfb);
        glGetIntegerv(0x8caa, &readfb);
    }
    glGetIntegerv(GL_READ_BUFFER, &readbuffer);
    glGetIntegerv(GL_DRAW_BUFFER, &drawbuffer);
    if (bindbuffer) {
        glGetIntegerv(0x88ed, &packbuffer);
        bindbuffer(0x88eb, 0);
    }
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    if (bindfb) bindfb(0x8ca8, GLuint(drawfb)); // copy from the framebuffer we actually draw to
    glReadBuffer(GLenum(drawbuffer));
    if (program) program(0); // fixed pipeline must not inherit a Diligent GLSL program
    if (active) {
        glGetIntegerv(0x84e0, &unit);
        GLint n = 1;
        glGetIntegerv(0x84e2, &n);
        for (int i = std::min(n, 8) - 1; i >= 0; --i) {
            active(0x84c0 + i);
            glDisable(GL_TEXTURE_2D);
            glDisable(GL_TEXTURE_1D);
        }
        active(0x84c0);
    }
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, 1, 0, 1, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    for (int i = 0; i < 6; ++i) glDisable(GL_CLIP_PLANE0 + i);
    glDisable(GL_TEXTURE_GEN_S);
    glDisable(GL_TEXTURE_GEN_T);
    glDisable(GL_TEXTURE_GEN_R);
    glDisable(GL_TEXTURE_GEN_Q);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glEnable(GL_BLEND);
    if (equation) equation(0x8006);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    if (history_on && (!captured || now - captured >= 40)) {
        if (!texture[0]) glGenTextures(3, texture);
        glBindTexture(GL_TEXTURE_2D, texture[head]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812f);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812f);
        // Define each slot on its first capture after an invalidation. Never sample an uninitialised slot.
        if (count < 3)
            glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, vp[0], vp[1], vp[2], vp[3], 0);
        else
            glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, vp[0], vp[1], vp[2], vp[3]);
        width = vp[2];
        height = vp[3];
        head = (head + 1) % 3;
        count = std::min(3, count + 1);
        captured = now;
    }
    const bool proof = diagnostics && logf && proof_serial != visual_serial && weight >= .99f;
    unsigned char before_rgb[3]{}, after_rgb[3]{};
    if (proof) {
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glPixelStorei(GL_PACK_ROW_LENGTH, 0);
        glPixelStorei(GL_PACK_SKIP_ROWS, 0);
        glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_PACK_SWAP_BYTES, 0);
        glPixelStorei(GL_PACK_LSB_FIRST, 0);
        glReadPixels(vp[0] + vp[2] / 2, vp[1] + vp[3] / 2, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, before_rgb);
    }
    if (history_on && count >= 2) {
        glEnable(GL_TEXTURE_2D);
        // Skip newest (clean current image). These are actual prior-frame ghosts, about 40/80 ms old.
        for (int age = count - 1; age >= 1; --age) {
            const int slot = (head - 1 - age + 6) % 3;
            glBindTexture(GL_TEXTURE_2D, texture[slot]);
            glColor4f(.82f, .91f, 1.f, (age == 1 ? .18f : .09f) * weight);
            quad();
        }
    }
    if (wash) {
        glDisable(GL_TEXTURE_2D);
        glColor4f(.12f, .34f, .72f, .065f * weight);
        quad();
    }
    // A bounded, once-per-episode target receipt. A screenshot remains the proof of final presentation.
    if (proof) {
        proof_serial = visual_serial;
        glReadPixels(vp[0] + vp[2] / 2, vp[1] + vp[3] / 2, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, after_rgb);
        logf(
            "SPEEDFX13J draw boundary=HUD02_post_native_pre_overlay renderer=%d draw_fbo=%d read_fbo=%d buffer=0x%x viewport=%dx%d "
            "history=%d shader_saved=%d wash=%d rgb=%02x%02x%02x->%02x%02x%02x presentation=needs_capture",
            GetModuleHandleW(L"renderer-diligent-k2.dll") ? 1 : 0, drawfb, readfb, drawbuffer, vp[2], vp[3], count,
            current_program, int(wash), unsigned(before_rgb[0]), unsigned(before_rgb[1]), unsigned(before_rgb[2]),
            unsigned(after_rgb[0]), unsigned(after_rgb[1]), unsigned(after_rgb[2]));
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(mode);
    if (program) program(GLuint(current_program));
    if (bindfb) bindfb(0x8ca8, GLuint(readfb));
    glReadBuffer(GLenum(readbuffer));
    glPopClientAttrib();
    glPopAttrib();
    if (active) active(GLenum(unit));
    if (bindbuffer) bindbuffer(0x88eb, GLuint(packbuffer));
}
// Retain only the already-qualified main Render callback during an explicitly leased owner gap. Never alter child
// controls, HitTest, active/target state, input, actor ownership or module readiness.
inline void keep_screen_hook() {
    if (!fx || !tier || !policy.lease || !continuity || GetCurrentThreadId() != game_thread ||
        GetTickCount64() - stamp > 250 || kja_hud02::runtime.disabled || !kja_hud02::runtime.enabled)
        return;
    __try {
        if (kja_hud02::build()) {
            const auto mi = kja_hud::resolve_main();
            if (mi && kja_hud02::field<uintptr_t>(mi, 0) == kja_hud02::vt_main)
                kja_hud02::field<uintptr_t>(mi, 0) = kja_hud02::runtime.tables.main_copy();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        kja_hud02::fault("speedfx_screen_lease");
    }
}
inline void configure(const wchar_t* ini, void (*logger)(const char*, ...)) {
    logf = logger;
    fx = GetPrivateProfileIntW(L"kja", L"force_speed_fx", 1, ini) != 0;
    slow = GetPrivateProfileIntW(L"kja", L"force_speed_slowmo", 1, ini) != 0;
    continuity = GetPrivateProfileIntW(L"kja", L"force_speed_continuity", 1, ini) != 0;
    grace_ms = std::clamp(GetPrivateProfileIntW(L"kja", L"force_speed_grace_ms", 400, ini), 0u, 400u);
    fov_on = GetPrivateProfileIntW(L"kja", L"force_speed_fov", 1, ini) != 0;
    history_on = GetPrivateProfileIntW(L"kja", L"force_speed_afterimages", 1, ini) != 0;
    wash = GetPrivateProfileIntW(L"kja", L"force_speed_wash", 1, ini) != 0;
    diagnostics = GetPrivateProfileIntW(L"kja", L"force_speed_diagnostics", 1, ini) != 0;
    kja_hud02::runtime.post_native =
        screen; // same completed-HUD boundary as the visible overlays; FPVM/optics underlay stays intact
    if (logf)
        logf(
            "FORCEJKA config source_v001 force_speed_fx=%d force_speed_slowmo=%d ranks=1.00,0.50,0.25 player_clock=full SPEEDFX13J=v004",
            int(fx), int(slow));
    if (logf)
        logf(
            "SPEEDFX13J config v004 continuity=%d grace_ms=%u fov=%d afterimages=%d wash=%d diagnostics=%d wire=2 ranks=1,0.5,0.25",
            int(continuity), grace_ms, int(fov_on), int(history_on), int(wash), int(diagnostics));
}
}
