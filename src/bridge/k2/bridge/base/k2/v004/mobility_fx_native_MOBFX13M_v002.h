#pragma once
// Sprint / dash feedback in the K2 window; JA runs hidden, so everything the player sees is drawn or spawned here.
// Policy and comfort clamps: mobility_fx_policy_MOBFX13M_v002.h. Included by the root right after
// forcejka_native_SPEEDFX13J_v004.h (it reads kja_forcejka::tier/weight to yield, and the same host/game_thread/HUD02
// globals).
//
// Read side: pose slot 0 header (96 bytes, seqlock) through FOOTSTEP01's existing read-only view of KJA_POSE_SHM_NAME;
// the word is reserved[1]. No new mapping, no write. Lens: lens wraps kja_forcejka::fov at the two existing camera
// commit sites. The written value lands in cam_saved.wfov, so camera_restore_CAM01's compare/restore is unchanged. Only
// one of the two writers commits a frame. QPC clock throughout. Screen: underlay is chained AFTER the existing HUD02
// underlay (FPVM01 + DROIDEYE01), so it draws over the world and the first-person viewmodel and under every native and
// KJA HUD element. Immediate-mode quads with SPEEDFX13J's GL save/restore set; no framebuffer copy (the optional edge
// blur is not built) and no readback by default (mobility_fx_draw_probe=0; 1 = one 1-pixel probe per logged episode). A
// fault in the previous underlay chain goes to HUD02's own handler (null + count + fault), as before. Dust:
// visualeffects.2da row mobility_fx_dust_row (merge fragment KJA_IMP_MOB_DUST, model fx_step_dust) through the
// client-area AreaVfx 0x007A7AC0 (FX01 / SLICE01 / VFX01 path) at the feet; refused when the row is not in
// Override/visualeffects.2da.
#include "mobility_fx_policy_MOBFX13M_v002.h"

namespace kja_mobfx {
inline Config cfg{};
inline State st{};
inline Visual vis{};
inline uint64_t stamp = 0;
inline void (*logf)(const char*, ...) = nullptr;
inline void (*previous_underlay)(uintptr_t, float) = nullptr;
inline bool dust_row_ok = false, dust_faulted = false, draw_faulted = false, prev_faulted = false, probe = true;
inline const char* dust_state = "unchecked";
inline const char* dust_format =
    "none"; // Format of Override/visualeffects.2da (V2.b binary / V2.0 text both load in K2)
inline uint32_t dust_ok = 0, dust_fail = 0, draws = 0, probes = 0, last_area = 0;
inline int dust_last = -1;
inline Why why_logged = Why::none;
inline uint32_t episode = 0; // +1 per dash punch / sprint begin: once-per-episode receipts
inline uint32_t camera_logged = ~0u, draw_logged = ~0u;
constexpr uint32_t kLogEpisodesPerArea = 3;
inline uint32_t area_episodes = 0;
inline bool episode_logs() {
    return logf && cfg.diagnostics && area_episodes <= kLogEpisodesPerArea;
}
inline uint64_t qpc_ms() {
    const uint64_t f = kja::frequency(), n = kja::now();
    return f ? (n / f) * 1000u + (n % f) * 1000u / f : GetTickCount64();
}
// Dust heading of the current dash (the end puff reuses it).
inline float bob_gain = 0.f, last_speed = 0.f, dust_dx = 1.f, dust_dy = 0.f;
inline uint64_t bob_ms = 0;
inline BoomGate boom{};
inline uint32_t bob_logged = ~0u;

inline bool force_speed_shows() {
    return kja_forcejka::tier > 0 || kja_forcejka::weight > 0.f;
}
inline bool host_open() {
    return !host.gui && !host.paused && host.foreground;
}
inline bool live_now() {
    return cfg.enabled && stamp && qpc_ms() - stamp <= kStaleMs && host_open();
}

// dust (K2 visual effect)
inline int area_vfx_raw(uint32_t row, float x, float y, float z) {
    __try {
        const auto cc = kja_vfx_native::creature(kja_vfx_native::client());
        const auto area = cc ? kja_vfx_native::at<uintptr_t>(cc, 0x20) : 0;
        if (!area) return 0;
        return reinterpret_cast<int(__thiscall*)(void*, uint32_t, float, float, float)>(0x7a7ac0)(
                   kja_vfx_native::ptr(area), row, x, y, z) != 0
                   ? 1
                   : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
inline void dust(const char* kind, const kja_vec3& feet, float dx, float dy, bool begin, uint32_t serial) {
    if (!cfg.dust || !dust_row_ok || dust_faulted || GetCurrentThreadId() != game_thread) return;
    if (!kja::finite(feet) || !std::isfinite(dx) || !std::isfinite(dy)) return;
    int ok = 1, puffs = 0;
    const float px = -dy, py = dx; // perpendicular (left of the dash)
    if (begin) {                   // 2 puffs 0.25 m behind the dash direction, +-0.15 m to the sides
        for (int side = -1; side <= 1; side += 2) {
            const int r = area_vfx_raw(cfg.dust_row, feet.x - .25f * dx + .15f * side * px,
                                       feet.y - .25f * dy + .15f * side * py, feet.z);
            if (r < 0) {
                dust_faulted = true;
                ok = -1;
                break;
            }
            ok &= r;
            ++puffs;
        }
    } else { // 1 puff 0.2 m ahead where the dash planted
        const int r = area_vfx_raw(cfg.dust_row, feet.x + .2f * dx, feet.y + .2f * dy, feet.z);
        if (r < 0) {
            dust_faulted = true;
            ok = -1;
        } else {
            ok = r;
            puffs = 1;
        }
    }
    if (ok > 0)
        ++dust_ok;
    else
        ++dust_fail;
    if (logf && cfg.diagnostics && (ok != dust_last || dust_faulted)) {
        logf("MOBFX13M dust row=%u ok=%d kind=%s serial=%u puffs=%d feet=(%.2f,%.2f,%.2f) ok_total=%u fail_total=%u%s",
             cfg.dust_row, ok, kind, serial, puffs, double(feet.x), double(feet.y), double(feet.z), dust_ok, dust_fail,
             dust_faulted ? " faulted=1 (dust off)" : "");
        dust_last = ok;
    }
}

// per K2 frame
// Called from KjaFrameBody right after kja_forcejka::frame (same speed_terms gate set + the classic cursor bit).
inline void tick(const kja_ja_block* jb, uint32_t terms, uint32_t player, uint32_t area, uint32_t host_epoch) {
    const uint64_t now = qpc_ms();
    stamp = now;
    Frame f;
    f.now_ms = now;
    f.gate = terms;
    kja_vec3 feet{NAN, NAN, NAN};
    float yaw = 0.f, vx = 0.f, vy = 0.f;
    const bool fresh_j = jb && kja::age_ms(jb->qpc, kja::now(), kja::frequency()) <= KJA_STALE_MS;
    if (!fresh_j)
        f.gate |= G_NO_JA;
    else {
        if (jb->flags & KJA_JA_PAUSED) f.gate |= G_JA_PAUSED;
        if (jb->flags & KJA_JA_DEAD) f.gate |= G_JA_DEAD;
        f.first_person = (jb->flags & KJA_JA_THIRD_PERSON) == 0;
        vx = jb->velocity_k2.x;
        vy = jb->velocity_k2.y;
        f.speed_mps = std::hypot(vx, vy);
        feet = jb->feet_k2;
        yaw = jb->view_yaw_k2;
    }
    kja_pose_block_v2 h{};
    const kja_pose_shared_v2* view = cfg.enabled ? kja_footstep_native::view() : nullptr;
    if (view && kja_footstep_native::mapping_ok(*view) && kja_footstep_native::read_header(view->entities[0], h)) {
        f.present = true;
        f.owned = (h.flags & KJA_POSE_JA_OWNED) != 0;
        f.fresh = kja_footstep_native::fresh(h.qpc, kja::now(), kja::frequency(), kStaleMs);
        f.word = h.reserved[1];
        f.key.player = player;
        f.key.area = area;
        f.key.epoch = host_epoch;
        f.key.generation = h.entity_generation;
        f.key.pose_epoch = h.ownership_epoch;
    }
    f.force_speed = force_speed_shows();
    Events ev;
    vis = step(st, f, cfg, ev);
    last_speed = f.speed_mps;
    // Log on change only; the arm -> live step that follows every (re)arm one frame later is expected and stays silent.
    if (vis.why == Why::live && (why_logged == Why::arm || why_logged == Why::rearm)) why_logged = Why::live;
    if (logf && cfg.diagnostics && vis.why != why_logged && vis.why != Why::resync) {
        const Word w = kja_mobfx_word::decode(f.word);
        logf(
            "MOBFX13M word %s->%s tag=%d sprint=%d dash=%d dash_serial=%u sprint_serial=%u dir=%s gate=0x%05x first=%d word=%08x",
            why_name(why_logged), why_name(vis.why), int(w.tagged), int(w.sprinting), int(w.dashing), w.dash_serial,
            w.sprint_serial, kja_mobfx_word::dir_name(w.dir), f.gate, int(f.first_person), f.word);
        why_logged = vis.why;
    }
    if (area != last_area) {
        last_area = area;
        dust_last = -1;
        area_episodes = 0;
    } // the first dust result and episodes of each area log again
    if (ev.dash_begin || ev.sprint_begin) {
        ++episode;
        ++area_episodes;
    }
    if (ev.dash_begin &&
        std::isfinite(yaw)) { // Heading = the word's direction on the begin view yaw (the K2 velocity is
        const float fx = std::cos(yaw), fy = std::sin(yaw), lx = -fy,
                    ly = fx; // still the pre-dash heading on a side dash)
        switch (ev.dir) {
            case kja_mobfx_word::D_B:
                dust_dx = -fx;
                dust_dy = -fy;
                break;
            case kja_mobfx_word::D_L:
                dust_dx = lx;
                dust_dy = ly;
                break;
            case kja_mobfx_word::D_R:
                dust_dx = -lx;
                dust_dy = -ly;
                break;
            default: dust_dx = fx; dust_dy = fy;
        }
    }
    const bool surface_dust = !::mdmove13s1_bridge::mdcombat || (fresh_j && (jb->flags & KJA_JA_ON_GROUND));
    if ((ev.dash_begin || ev.dash_end) && surface_dust && kja::finite(feet))
        dust(ev.dash_begin ? "begin" : "end", feet, dust_dx, dust_dy, ev.dash_begin,
             ev.dash_serial); // the end puff reuses the begin heading
    if (episode_logs() && (ev.dash_begin || ev.sprint_begin))
        logf(
            "MOBFX13M event kind=%s dash_serial=%u dir=%s punch=%d first=%d fp_fx=%d yield=%d speed_mps=%.2f punches=%u skipped_fast=%u resyncs=%u",
            ev.dash_begin ? "dash" : "sprint", ev.dash_serial, kja_mobfx_word::dir_name(ev.dir), int(ev.punch),
            int(f.first_person), int(cfg.fp), int(vis.yielded), double(f.speed_mps), st.c.punches, st.c.skipped_fast,
            st.c.resyncs);
}

// camera
// base = the lens after Force Speed (kja_forcejka::fov). Returns base unchanged whenever anything is off or Force Speed
// shows.
inline float lens(float base, bool first) {
    if (!cfg.fov || !live_now() || !(vis.lens_deg > 0.f)) return base;
    if (cfg.force_speed_yield && force_speed_shows()) return base;
    if (first && !cfg.fp) return base;
    const float d = vis.lens_deg * (first ? cfg.fp_scale : 1.f);
    const float r = compose_lens(base, d);
    if (episode_logs() && camera_logged != episode) {
        const float comfort = cfg.comfort ? .5f : 1.f;
        // 0.8 of the punch.
        const bool dash_peak = vis.dash_deg > 0.f && vis.lens_deg >= .80f * cfg.dash_fov_deg * comfort;
        const bool sprint_full =
            vis.dash_deg <= 0.f && vis.sprint_deg > 0.f && vis.lens_deg >= .99f * cfg.sprint_fov_deg * comfort;
        if (dash_peak || sprint_full) {
            camera_logged = episode;
            logf(
                "MOBFX13M camera kind=%s base_vfov=%.2f vfov=%.2f delta=%.2f first=%d rate_dps=%.0f cap=%.0f compare_restore=CAM01",
                dash_peak ? "dash" : "sprint", double(base), double(r), double(r - base), int(first),
                double(cfg.rate_dps), double(kLensCapDeg));
        }
    }
    return r;
}
inline bool bob_allowed() {
    return cfg.bob && live_now() && !(cfg.force_speed_yield && force_speed_shows());
}
inline void bob_reset() {
    bob_gain = 0.f;
    bob_ms = qpc_ms();
}
// The gain-slewed offset; one receipt per sprint episode once the bob is at full amplitude (the in-game check reads
// this line).
inline float bob_apply(bool free, const char* writer, float boom_m, float ref_m) {
    const uint64_t now = qpc_ms();
    const float dt = bob_ms && now >= bob_ms ? float(now - bob_ms > 100u ? 100u : now - bob_ms) : 0.f;
    bob_ms = now;
    bob_gain = bob_gain_step(bob_gain, free && vis.bob_m > 0.f, dt);
    const float z = bob_gain * bob_offset(vis, true);
    if (episode_logs() && bob_logged != episode && bob_gain >= .999f && vis.bob_m >= .99f * cfg.bob_cm * .01f) {
        bob_logged = episode;
        logf(
            "MOBFX13M bob writer=%s amp_cm=%.2f stride_cm=%.0f speed_mps=%.2f hz=%.2f boom_m=%.2f boom_ref_m=%.2f gain=%.2f clock=qpc",
            writer, double(vis.bob_m * 100.f), double(cfg.bob_stride_m * 100.f), double(last_speed),
            double(last_speed / (cfg.bob_stride_m * .5f)), double(boom_m), double(ref_m), double(bob_gain));
    }
    return z;
}
// CAM03 position offset (metres, +z). boom_free = no collision pull/rise/hit and no CAM02 combat reframe this frame.
inline float bob_z(bool boom_free) {
    if (!bob_allowed()) {
        bob_reset();
        return 0.f;
    }
    return bob_apply(boom_free, "CAM03", NAN, NAN);
}
// The live third-person writer. It gets JA's final camera, so the boom is judged here: free (policy boom_free_step) and
// grounded (ground_entity >= 0), else the gain falls to 0 within 60 ms.
inline float bob_z_free(const kja_ja_block& j) {
    if (!bob_allowed() || !kja::finite(j.cam_pos_k2) || !kja::finite(j.feet_k2)) {
        bob_reset();
        boom = BoomGate{};
        return 0.f;
    }
    const float dx = j.cam_pos_k2.x - j.feet_k2.x, dy = j.cam_pos_k2.y - j.feet_k2.y,
                dz = j.cam_pos_k2.z - (j.feet_k2.z + kBoomFocusM);
    const float b = std::sqrt(dx * dx + dy * dy + dz * dz);
    const bool free = boom_free_step(boom, b, qpc_ms()) && j.ground_entity >= 0;
    return bob_apply(free, "CAM01", b, boom.ref);
}

// screen (HUD02 underlay)
inline uint32_t hash32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}
inline float hash01(uint32_t a, uint32_t b) {
    return float(hash32(a * 0x9e3779b9u ^ (b + 0x632be5abu)) & 0xffffu) / 65535.f;
}
// Space: x in [-aspect, aspect], y in [-1, 1]; ortho 0..1 like SPEEDFX13J.
inline void vtx(float x, float y, float aspect) {
    glVertex2f(.5f + .5f * x / aspect, .5f + .5f * y);
}
inline void draw_vignette(float corner_alpha) {
    if (!(corner_alpha > 0.f)) return;
    constexpr int N = 16;
    glBegin(GL_QUADS);
    for (int i = 0; i < N; ++i)
        for (int k = 0; k < N; ++k) {
            const float u0 = -1.f + 2.f * i / N, u1 = -1.f + 2.f * (i + 1) / N, v0 = -1.f + 2.f * k / N,
                        v1 = -1.f + 2.f * (k + 1) / N;
            const float a00 = vignette_alpha_at(corner_alpha, u0, v0), a10 = vignette_alpha_at(corner_alpha, u1, v0);
            const float a11 = vignette_alpha_at(corner_alpha, u1, v1), a01 = vignette_alpha_at(corner_alpha, u0, v1);
            if (a00 <= 0.f && a10 <= 0.f && a11 <= 0.f && a01 <= 0.f) continue;
            glColor4f(.03f, .025f, .02f, a00);
            glVertex2f(.5f + .5f * u0, .5f + .5f * v0);
            glColor4f(.03f, .025f, .02f, a10);
            glVertex2f(.5f + .5f * u1, .5f + .5f * v0);
            glColor4f(.03f, .025f, .02f, a11);
            glVertex2f(.5f + .5f * u1, .5f + .5f * v1);
            glColor4f(.03f, .025f, .02f, a01);
            glVertex2f(.5f + .5f * u0, .5f + .5f * v1);
        }
    glEnd();
}
// count radial wedges from r0 (fraction of the half-diagonal) past the screen edge; warm white for streaks, neutral for
// lines.
inline void draw_wedges(int count, float alpha, float r0, uint32_t seed, uint32_t dir, float aspect, float red,
                        float green, float blue, float width) {
    if (!(alpha > 0.f)) return;
    const float diag = std::sqrt(aspect * aspect + 1.f), inner = r0 * diag, outer = 1.08f * diag;
    const float step = 6.2831853f / float(count);
    glBegin(GL_TRIANGLES);
    for (int k = 0; k < count; ++k) {
        const float th = step * (float(k) + .8f * (hash01(seed, uint32_t(k)) - .5f));
        const float cx = std::cos(th), cy = std::sin(th);
        const float a = alpha * streak_side_weight(dir, cx, cy) * (.7f + .3f * hash01(seed + 17u, uint32_t(k)));
        const float hw = width * (.6f + .8f * hash01(seed + 41u, uint32_t(k)));
        const float r_in = inner * (1.f + .12f * hash01(seed + 73u, uint32_t(k)));
        glColor4f(red, green, blue, 0.f);
        vtx(cx * r_in, cy * r_in, aspect);
        glColor4f(red, green, blue, a);
        vtx(std::cos(th - hw) * outer, std::sin(th - hw) * outer, aspect);
        vtx(std::cos(th + hw) * outer, std::sin(th + hw) * outer, aspect);
    }
    glEnd();
}
inline void draw_screen() {
    if (!cfg.enabled || GetCurrentThreadId() != game_thread || !wglGetCurrentContext() || !live_now() ||
        !host.player_valid)
        return;
    if (cfg.force_speed_yield && force_speed_shows()) return;
    const float streak = vis.streak, vignette = vis.vignette, lines = vis.speedlines;
    if (!(streak > 0.f) && !(vignette > 0.f) && !(lines > 0.f)) return;
    GLint vp[4]{}, mode = GL_MODELVIEW;
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (vp[2] < 1 || vp[3] < 1) return;
    const float aspect = float(vp[2]) / float(vp[3]);
    // SPEEDFX13J's save/restore set (forcejka_native_SPEEDFX13J_v004.h:62-89,118-122) minus the framebuffer copy
    // bindings.
    using Active = void(APIENTRY*)(GLenum);
    using Program = void(APIENTRY*)(GLuint);
    using Bind = void(APIENTRY*)(GLenum, GLuint);
    using Equation = void(APIENTRY*)(GLenum);
    const auto active = reinterpret_cast<Active>(kja_forcejka::gl_proc("glActiveTexture"));
    const auto program = reinterpret_cast<Program>(kja_forcejka::gl_proc("glUseProgram"));
    const auto bindbuffer = reinterpret_cast<Bind>(kja_forcejka::gl_proc("glBindBuffer"));
    const auto equation = reinterpret_cast<Equation>(kja_forcejka::gl_proc("glBlendEquation"));
    GLint unit = 0, current_program = 0, packbuffer = 0;
    if (program) glGetIntegerv(0x8b8d, &current_program);
    const bool do_probe =
        probe && episode_logs() && draw_logged != episode && probes < 4; // Probe default off (no readback)
    if (do_probe && bindbuffer) {
        glGetIntegerv(0x88ed, &packbuffer);
        bindbuffer(0x88eb, 0);
    }
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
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
    glShadeModel(GL_SMOOTH);
    glEnable(GL_BLEND);
    if (equation) equation(0x8006);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glDisable(GL_TEXTURE_2D);
    // Probe point: a corner for the vignette, a mid-right edge point for streaks/lines (where the effect actually
    // draws).
    const int px = vp[0] + (vignette > 0.f ? vp[2] / 50 : vp[2] - 1 - vp[2] / 50),
              py = vp[1] + (vignette > 0.f ? vp[3] / 50 : vp[3] / 2);
    unsigned char before_rgb[3]{}, after_rgb[3]{};
    if (do_probe) {
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glPixelStorei(GL_PACK_ROW_LENGTH, 0);
        glPixelStorei(GL_PACK_SKIP_ROWS, 0);
        glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_PACK_SWAP_BYTES, 0);
        glPixelStorei(GL_PACK_LSB_FIRST, 0);
        glReadPixels(px, py, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, before_rgb);
    }
    draw_vignette(vignette);
    if (lines > 0.f) draw_wedges(16, lines, .70f, 0x5157u, 0u, aspect, .86f, .86f, .86f, .0035f);
    if (streak > 0.f)
        draw_wedges(28, streak, .62f, st.dash_serial * 131u + 7u, vis.dir, aspect, 1.f, .96f, .90f, .006f);
    ++draws;
    if (episode_logs() && draw_logged != episode) {
        draw_logged = episode;
        if (do_probe) {
            ++probes;
            glReadPixels(px, py, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, after_rgb);
        }
        logf(
            "MOBFX13M draw boundary=underlay_after_fpvm01_droideye kind=%s viewport=%dx%d shader_saved=%d streak=%.3f vignette=%.3f lines=%.3f "
            "dir=%s probe=%d rgb=%02x%02x%02x->%02x%02x%02x first=%d renderer=%d presentation=needs_capture",
            streak > 0.f ? "dash" : "sprint", vp[2], vp[3], current_program, double(streak), double(vignette),
            double(lines), kja_mobfx_word::dir_name(vis.dir), int(do_probe), unsigned(before_rgb[0]),
            unsigned(before_rgb[1]), unsigned(before_rgb[2]), unsigned(after_rgb[0]), unsigned(after_rgb[1]),
            unsigned(after_rgb[2]), int(vis.first_person), GetModuleHandleW(L"renderer-diligent-k2.dll") ? 1 : 0);
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(mode);
    if (program) program(GLuint(current_program));
    glPopClientAttrib();
    glPopAttrib();
    if (active) active(GLenum(unit));
    if (do_probe && bindbuffer) bindbuffer(0x88eb, GLuint(packbuffer));
}
// No catch here. A fault in the previous chain (FPVM01 / DROIDEYE01) reaches HUD02 main_render's own handler, which
// nulls runtime.underlay, counts it and calls fault("underlay") exactly as before MOBFX chained in (prev_faulted stays
// false).
inline void call_previous(uintptr_t self, float dt) {
    previous_underlay(self, dt);
}
inline void draw_guarded() {
    __try {
        draw_screen();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        draw_faulted = true;
    }
}
// HUD02 main_render underlay: the previous chain first (FPVM01 + DROIDEYE01, unchanged), then the mobility quads.
inline void underlay(uintptr_t self, float dt) {
    if (previous_underlay) call_previous(self, dt);
    if (!draw_faulted) {
        draw_guarded();
        if (draw_faulted && logf)
            logf("MOBFX13M draw faulted: screen cues off for this session (lens, bob and dust continue)");
    }
}

// configuration
inline float ini_float(const wchar_t* key, float fallback, const wchar_t* ini) {
    wchar_t text[64]{};
    wchar_t def[32]{};
    swprintf_s(def, L"%g", double(fallback));
    GetPrivateProfileStringW(L"kja", key, def, text, 64, ini);
    wchar_t* end = nullptr;
    const double v = wcstod(text, &end);
    return end && end != text ? float(v) : fallback;
}
inline bool ini_bool(const wchar_t* key, bool fallback, const wchar_t* ini) {
    return GetPrivateProfileIntW(L"kja", key, fallback ? 1 : 0, ini) != 0;
}
// The merged visualeffects.2da must carry the row: <patches>\..\Override\visualeffects.2da (K2's Override wins over the
// BIF copy).
inline bool check_dust_row(const wchar_t* ini, wchar_t* path, size_t cap) {
    wchar_t dir[MAX_PATH]{};
    wcsncpy_s(dir, ini, _TRUNCATE);
    if (wchar_t* slash = wcsrchr(dir, L'\\'))
        *slash = 0;
    else if (wchar_t* s2 = wcsrchr(dir, L'/'))
        *s2 = 0;
    else
        dir[0] = 0;
    swprintf_s(path, cap, L"%s\\..\\Override\\visualeffects.2da", dir);
    const HANDLE file =
        CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        dust_state = "override_2da_missing";
        return false;
    }
    LARGE_INTEGER size{};
    bool ok = false;
    if (GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= (4 << 20)) {
        unsigned char* data = static_cast<unsigned char*>(HeapAlloc(GetProcessHeap(), 0, size_t(size.QuadPart)));
        DWORD got = 0;
        if (data && ReadFile(file, data, DWORD(size.QuadPart), &got, nullptr) && got == DWORD(size.QuadPart)) {
            char label[16]{};
            sprintf_s(label, "%u", cfg.dust_row);
            ok = twoda_any_has_row(data, got, label, "KJA_IMP_MOB_DUST");
            dust_format = twoda_format(data, got);
            dust_state = ok ? "row_ok" : "row_missing";
        } else
            dust_state = "read_failed";
        if (data) HeapFree(GetProcessHeap(), 0, data);
    } else
        dust_state = "bad_size";
    CloseHandle(file);
    return ok;
}
inline void configure(const wchar_t* ini, void (*logger)(const char*, ...)) {
    logf = logger;
    Config c;
    c.enabled = ini_bool(L"mobility_fx", true, ini);
    c.fov = ini_bool(L"mobility_fx_fov", true, ini);
    c.dash_fov_deg = ini_float(L"mobility_fx_dash_fov_deg", 5.f, ini);
    c.dash_rise_ms = ini_float(L"mobility_fx_dash_rise_ms", 90.f, ini);
    c.dash_fall_ms = ini_float(L"mobility_fx_dash_fall_ms", 250.f, ini);
    c.sprint_fov_deg = ini_float(L"mobility_fx_sprint_fov_deg", 3.5f, ini);
    c.sprint_in_ms = ini_float(L"mobility_fx_sprint_in_ms", 250.f, ini);
    c.sprint_out_ms = ini_float(L"mobility_fx_sprint_out_ms", 300.f, ini);
    c.rate_dps = ini_float(L"mobility_fx_fov_rate_dps", 60.f, ini);
    c.fp = ini_bool(L"mobility_fx_fp", false, ini);
    c.fp_scale = ini_float(L"mobility_fx_fp_scale", .5f, ini);
    c.streak = ini_bool(L"mobility_fx_streak", true, ini);
    c.streak_alpha = ini_float(L"mobility_fx_streak_alpha", .18f, ini);
    c.streak_ms = ini_float(L"mobility_fx_streak_ms", 160.f, ini);
    c.edge_blur = ini_bool(L"mobility_fx_edge_blur", false, ini);
    const bool blur_requested = c.edge_blur;
    c.vignette = ini_bool(L"mobility_fx_vignette", true, ini);
    c.vignette_alpha = ini_float(L"mobility_fx_vignette_alpha", .10f, ini);
    c.speedlines = ini_bool(L"mobility_fx_speedlines", false, ini);
    c.bob = ini_bool(L"mobility_fx_bob", true, ini);
    c.bob_cm = ini_float(L"mobility_fx_bob_cm", 1.f, ini);
    c.bob_stride_m = ini_float(L"mobility_fx_bob_stride_cm", 500.f, ini) * .01f;
    c.dust = ini_bool(L"mobility_fx_dust", true, ini);
    c.dust_row = GetPrivateProfileIntW(L"kja", L"mobility_fx_dust_row", 9250, ini);
    c.breath = ini_bool(L"mobility_fx_breath", false, ini);
    const bool breath_requested = c.breath;
    c.breath_gain = ini_float(L"mobility_fx_breath_gain", .40f, ini);
    c.force_speed_yield = ini_bool(L"mobility_fx_force_speed_yield", true, ini);
    c.comfort = ini_bool(L"mobility_fx_comfort", false, ini);
    c.diagnostics = ini_bool(L"mobility_fx_diagnostics", true, ini);
    probe = ini_bool(L"mobility_fx_draw_probe", false, ini); // No readback by default
    cfg = clamp(c);
    st = State{};
    vis = Visual{};
    why_logged = Why::none;
    bob_reset();
    boom = BoomGate{};
    area_episodes = 0;
    wchar_t row_path[MAX_PATH * 2]{};
    dust_row_ok = cfg.enabled && cfg.dust && check_dust_row(ini, row_path, MAX_PATH * 2);
    if (!cfg.enabled || !cfg.dust) dust_state = "off";
    // Chain after whatever FPVM01/DROIDEYE01 installed this configure pass (configure runs right after
    // fpvm01_configure).
    if (cfg.enabled) {
        if (kja_hud02::runtime.underlay != underlay) previous_underlay = kja_hud02::runtime.underlay;
        kja_hud02::runtime.underlay = underlay;
    } else if (kja_hud02::runtime.underlay == underlay) {
        kja_hud02::runtime.underlay = previous_underlay;
        previous_underlay = nullptr;
    }
    if (logf)
        logf(
            "MOBFX13M config v002 enabled=%d fov=%d dash_fov_deg=%.2f dash_rise_ms=%.0f dash_fall_ms=%.0f sprint_fov_deg=%.2f sprint_in_ms=%.0f "
            "sprint_out_ms=%.0f rate_dps=%.0f fp=%d fp_scale=%.2f streak=%d streak_alpha=%.3f streak_ms=%.0f edge_blur=0%s vignette=%d "
            "vignette_alpha=%.3f speedlines=%d bob=%d bob_cm=%.2f bob_stride_m=%.2f bob_writer=CAM01_3P+CAM03 dust=%d dust_row=%u dust_state=%s dust_format=%s breath=0%s breath_gain=%.2f "
            "force_speed_yield=%d comfort=%d diagnostics=%d draw_probe=%d underlay_previous=%d clock=qpc log_episodes_per_area=%u word=pose0.reserved1 tag=0x%02x caps=lens<=%.0f,rate<=%.0f,"
            "cap=%.0f,dash_ms<=%.0f,streak<=%.2f/%.0fms,vignette<=%.2f,bob<=%.1fcm",
            int(cfg.enabled), int(cfg.fov), double(cfg.dash_fov_deg), double(cfg.dash_rise_ms),
            double(cfg.dash_fall_ms), double(cfg.sprint_fov_deg), double(cfg.sprint_in_ms), double(cfg.sprint_out_ms),
            double(cfg.rate_dps), int(cfg.fp), double(cfg.fp_scale), int(cfg.streak), double(cfg.streak_alpha),
            double(cfg.streak_ms), blur_requested ? "(requested:not_built)" : "", int(cfg.vignette),
            double(cfg.vignette_alpha), int(cfg.speedlines), int(cfg.bob), double(cfg.bob_cm), double(cfg.bob_stride_m),
            int(cfg.dust), cfg.dust_row, dust_state, dust_format, breath_requested ? "(requested:no_assets)" : "",
            double(cfg.breath_gain), int(cfg.force_speed_yield), int(cfg.comfort), int(cfg.diagnostics), int(probe),
            previous_underlay ? 1 : 0, kLogEpisodesPerArea, unsigned(kja_mobfx_word::Tag), double(kMaxLensDeg),
            double(kMaxRateDps), double(kLensCapDeg), double(kMaxDashMs), double(kMaxStreakAlpha), double(kMaxStreakMs),
            double(kMaxVignetteAlpha), double(kMaxBobCm));
}
} // namespace kja_mobfx
