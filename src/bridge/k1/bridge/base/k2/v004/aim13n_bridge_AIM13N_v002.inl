// 2.0-only.
// The VFX01 fp_converge chain is installed once
//  would recurse if another module wrapped the pointer after the first frame) and a re-entry guard keeps the chain finite.
//  crosshair, and we need to establish a good crosshair and hide the cursor element when we are not paused or in the menus."
//
//  1. Third-person crosshair (original line art, drawn here; first person keeps FPV01's centre cross and FPV08's HUD unchanged).
//     13m drew no 3P crosshair at all: CAM03's reticle needs a CAM03 frame AND |aim - camera elevation| > 0.5 deg, and CAM03 never
//     rendered (CAM03 status: on=0 of 73,186 frames, 57,345 unpaired; JA 029 has no CAM03 JA block), so reticle_frames=0. The
//     crosshair marks the screen centre of the camera K2 shows (CAM03 frames: CAM03's reticle row), four ticks around a dot with
//     a dark outline for the bright arenas; the gap opens with the HEAT01 spread of the next shot. States from JA's crosshair
//     ray (protocol/kja_aim_AIM13N_v001.h): hostile in range = red-orange, closed ticks and a lock ring; friendly = green; a near
//     surface = neutral; nothing within aim13n_range_m = grey, wide gap. A K2-rolled hit of the player's ranged contact flashes a
//     red hit mark, a contact K2 did not count as a hit a short white one. Saber / melee / unarmed: a small dot
//     ([kja] aim13n_crosshair_melee 0 off, 1 dot, 2 full). Dimmed to 40 % while overheated (heat01_crosshair_alpha).
//  2. The visible third-person bolt: VFX01 starts the K2 bolt at the K2 gun's muzzle but its first MOVE snaps it to JA's path
//     (vfx_native_VFX01_v003.h; only first person had a convergence, FPWEAP02). aim13n::converge (chained in front of
//     fpweap02_converge) gives third-person player bolts the same fading offset, so the bolt flies in a straight line from the
//     K2 muzzle to the point of JA's path at the depth of the crosshair point (JA's re-aimed shot passes through it).
//  3. The AIM13N K2 block JA reads (switches, limits, CAM03 rendered), and JA's crosshair-ray block.
//  4. Cursor: one line on each change of CURSOR01's hide decision, with the condition that keeps the cursor visible
//     (13m: CSWGuiFade 0x009A044C in every gameplay panel list made input_panel() true; cursor_policy_CURSOR01_v001.h now treats
//     exactly that non-modal panel as ambient, [kja] aim13n_cursor_fade; the root's CURSOR01 requested predicate keeps the stock
//     cursor while the bridge console / spawn window is open and in Classic mode, which target with the mouse).
//  Included in the bridge's anonymous namespace after camera_k2match_CAM03_v003.h, FPWEAP02 and FPV08 (uses cam03b, vfx01,
//  fpweap02_converge, fpv08_fp_on, kja_fpv01, kja_heat_native, heat01_crosshair_alpha, control, output, host, shared,
//  polled_equipment, frame, game_thread, devcon_capture, log).
#include "../../protocol/kja_aim_AIM13N_v001.h"

namespace aim13n {
struct Cfg {
    bool on = true;         // [kja] aim13n (master)
    bool fire = true;       // [kja] aim13n_fire: JA re-aims third-person player shots to the crosshair point
    bool crosshair = true;  // [kja] aim13n_crosshair
    bool converge = true;   // [kja] aim13n_converge: visible 3P bolt from the K2 muzzle onto the crosshair line
    bool cursor_log = true; // [kja] aim13n_cursor_log
    bool log = true;        // [kja] aim13n_log
    int melee = 1;          // [kja] aim13n_crosshair_melee: 0 off, 1 dot, 2 full crosshair
    float range_m = 30.f;   // [kja] aim13n_range_m
    float max_deg = 35.f;   // [kja] aim13n_max_deg
    float min_m = .7f;      // [kja] aim13n_min_m
    float converge_m = 8.f; // [kja] aim13n_converge_default_m: without a fresh JA point
    float scale = 1.f;      // [kja] aim13n_crosshair_scale_pct / 100
};
Cfg cfg;
kja_aim13n::Channel channel;
kja_aim13n_ja ja{};
bool ja_fresh = false, third = false, cam03_active = false, hooked = false, chained = false, in_converge = false;
float fov_y_deg = 55.f;
void (*prev_overlay)(uintptr_t, float) = nullptr;
bool (*prev_converge)(const kja_vfx_event&, const kja_vec3&, kja_vec3&, kja_vec3&, float&) = nullptr;
// telemetry
uint32_t draws = 0, target_frames = 0, far_frames = 0, hit_marks = 0, contact_marks = 0;
uint32_t converged = 0, converged_default = 0, converge_refused = 0;
uint32_t w_draws = 0, w_converged = 0, w_hits = 0, w_aimed = 0, w_refused = 0;
uint64_t status_at = 0;
bool first_draw = false, first_converge = false, first_ja = false;
// hit marker
bool counters_seen = false;
uint32_t seen_hits = 0, seen_contacts = 0;
uint64_t mark_qpc = 0;
int mark_kind = 0;
// cursor line
int cursor_hide_logged = -1;
uint32_t cursor_why_logged = ~0u, cursor_vt_logged = ~0u, cursor_lines = 0, cursor_suppressed = 0;
uint32_t cursor_hidden_frames = 0, cursor_shown_frames = 0;
enum Look { look_neutral = 0, look_target = 1, look_friendly = 2, look_far = 3 };
inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
inline float ini_float(const wchar_t* ini, const wchar_t* key, float def, float lo, float hi) {
    wchar_t b[32] = {};
    GetPrivateProfileStringW(L"kja", key, L"", b, 32, ini);
    if (!b[0]) return def;
    const float v = float(_wtof(b));
    return std::isfinite(v) && v >= lo && v <= hi ? v : def;
}
inline bool ini_bool(const wchar_t* ini, const wchar_t* key, bool def) {
    return GetPrivateProfileIntW(L"kja", key, def ? 1 : 0, ini) != 0;
}
bool converge(const kja_vfx_event& e, const kja_vec3& muzzle, kja_vec3& velocity, kja_vec3& offset, float& conv);
void overlay(uintptr_t mi, float dt);

void configure(const wchar_t* ini) {
    cfg.on = ini_bool(ini, L"aim13n", true);
    cfg.fire = ini_bool(ini, L"aim13n_fire", true);
    cfg.crosshair = ini_bool(ini, L"aim13n_crosshair", true);
    cfg.converge = ini_bool(ini, L"aim13n_converge", true);
    cfg.cursor_log = ini_bool(ini, L"aim13n_cursor_log", true);
    cfg.log = ini_bool(ini, L"aim13n_log", true);
    cfg.melee = std::clamp(int(GetPrivateProfileIntW(L"kja", L"aim13n_crosshair_melee", 1, ini)), 0, 2);
    cfg.range_m = ini_float(ini, L"aim13n_range_m", 30.f, 2.f, 200.f);
    cfg.max_deg = ini_float(ini, L"aim13n_max_deg", 35.f, 1.f, 80.f);
    cfg.min_m = ini_float(ini, L"aim13n_min_m", .7f, 0.f, 10.f);
    cfg.converge_m = ini_float(ini, L"aim13n_converge_default_m", 8.f, 1.f, 80.f);
    cfg.scale =
        float(std::clamp(int(GetPrivateProfileIntW(L"kja", L"aim13n_crosshair_scale_pct", 100, ini)), 50, 250)) / 100.f;
    kja_cursor01::aim13n_fade_ambient = cfg.on && ini_bool(ini, L"aim13n_cursor_fade", true);
    if (!hooked) {
        prev_overlay = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = overlay;
        hooked = true;
    }
    log("AIM13N config v002 enabled=%d fire=%d crosshair=%d melee=%d converge=%d cursor_fade=%d cursor_log=%d range_m=%.1f max_deg=%.1f "
        "min_m=%.2f converge_default_m=%.1f scale=%.2f (3P shots to the crosshair point; JA side needs the AIM13N JA build)",
        int(cfg.on), int(cfg.fire), int(cfg.crosshair), cfg.melee, int(cfg.converge),
        int(kja_cursor01::aim13n_fade_ambient), int(cfg.cursor_log), double(cfg.range_m), double(cfg.max_deg),
        double(cfg.min_m), double(cfg.converge_m), double(cfg.scale));
}

// Third person, Live JA control in Action mode, unpaused, no K2 GUI, no bridge console: the crosshair is drawn.
bool owns_reticle() {
    return cfg.on && cfg.crosshair && hooked && third && !kja_fpv01::wants_hud() && !fpv08_fp_on() &&
           kja_hud02::runtime.enabled && initialized && !failed && control.requested && control.active &&
           control.combat_mode == KJA_COMBAT_ACTION && output.player_owner == KJA_OWNER_JA &&
           !kja_script_blocked(&output) && !host.paused && !host.gui && host.foreground && !devcon_capture();
}

// CURSOR01's decision, read the way its draw hooks read it, plus the first panel that keeps the cursor (0xFFFFFFFF = a
// modal).
bool cursor_sample(kja_cursor01::State& s, uint32_t& vt) {
    vt = 0;
    __try {
        const bool req = kja_cursor01_native::io.requested && kja_cursor01_native::io.requested();
        const bool fg = kja_cursor01_native::io.foreground && kja_cursor01_native::io.foreground();
        s = kja_cursor01::sample(kja_cursor01_native::Read{}, req, fg, 0);
        if (s.valid && s.panel) {
            kja_cursor01_native::Read r;
            const uintptr_t app = r(0xa1b4a4), client = app ? r(app + 4) : 0, ci = client ? r(client + 4) : 0,
                            ig = ci ? r(ci + 0x40) : 0;
            const uintptr_t manager = ci ? r(ci + 0x274) : 0;
            if (manager && ig) {
                const uintptr_t list = r(manager + 0x88), main_hud = r(ig + 0x98);
                const uint32_t count = r(manager + 0x8c), modals = r(manager + 0x98);
                if (modals)
                    vt = 0xffffffffu;
                else if (count <= 128)
                    for (uint32_t i = 0; i < count; ++i) {
                        const uintptr_t p = r(list + 4 * i);
                        if (p && kja_cursor01::input_panel(r(p), r(p + 0x48), p == main_hud)) {
                            vt = r(p);
                            break;
                        }
                    }
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void cursor_line() {
    kja_cursor01::State s{};
    uint32_t vt = 0;
    const bool ok = cursor_sample(s, vt);
    const bool hide = ok && kja_cursor01::hide(s);
    if (hide)
        ++cursor_hidden_frames;
    else
        ++cursor_shown_frames;
    if (!cfg.cursor_log) return;
    const uint32_t why = !ok             ? 9u
                         : hide          ? 0u
                         : !s.jka        ? 1u
                         : !s.foreground ? 2u
                         : !s.valid      ? 3u
                         : s.pause       ? 4u
                         : s.dialogue    ? 5u
                         : s.gui         ? 6u
                         : s.panel       ? 7u
                                         : 8u;
    if (int(hide) == cursor_hide_logged && why == cursor_why_logged && vt == cursor_vt_logged) return;
    cursor_hide_logged = int(hide);
    cursor_why_logged = why;
    cursor_vt_logged = vt;
    if (++cursor_lines > 400) {
        ++cursor_suppressed;
        return;
    }
    static const char* names[] = {"gameplay", "not_jka", "background", "no_gui_state", "paused",
                                  "dialogue", "gui",     "panel",      "mode",         "fault"};
    log("AIM13N cursor hide=%d why=%s panel_vt=%08x mode=%u pause=%u fade_ambient=%d (CURSOR01 decision)", int(hide),
        names[why], vt, s.mode, unsigned(s.pause), int(kja_cursor01::aim13n_fade_ambient));
}

// Once per KjaFrame on the game thread, after pause02_tick and before vfx01.tick (this frame's bolts see this frame's
// JA point).
void tick_frame() {
    if (GetCurrentThreadId() != game_thread) return;
    if (!chained && cfg.on && cfg.converge) {
        chained = true;
        if (vfx01.fp_converge != converge) {
            prev_converge = vfx01.fp_converge;
            vfx01.fp_converge = converge;
        }
    }
    const uint64_t now = kja::now(), freq = kja::frequency();
    third = false;
    if (shared) {
        kja_ja_block b{};
        if (kja::read(shared->ja, b) && (b.flags & KJA_JA_RUNNING) &&
            kja::age_ms(b.qpc, now, freq) <= double(KJA_STALE_MS)) {
            third = (b.flags & KJA_JA_THIRD_PERSON) != 0 && b.fov_x_deg > 0.f;
            if (std::isfinite(b.fov_y_deg) && b.fov_y_deg > 5.f && b.fov_y_deg < 170.f) fov_y_deg = b.fov_y_deg;
        }
    }
    cam03_active = cam03b::state_code == 1 && (cam03b::rendered_frame == frame || cam03b::rendered_frame + 1 == frame);
    ja_fresh = false;
    if (cfg.on && channel.open(true, GetTickCount64())) {
        kja_aim13n_k2 k{};
        k.qpc = kja_aim13n::qpc_now();
        k.k2_frame = frame;
        k.flags = KJA_AIM13N_K2_ON | (cfg.fire ? KJA_AIM13N_K2_FIRE : 0u) |
                  (cfg.crosshair || cfg.converge ? KJA_AIM13N_K2_PROBE : 0u) |
                  (cam03_active ? KJA_AIM13N_K2_CAM03 : 0u) | (cfg.log ? KJA_AIM13N_K2_LOG : 0u);
        k.range_m = cfg.range_m;
        k.max_deg = cfg.max_deg;
        k.min_m = cfg.min_m;
        channel.write_k2(k);
        kja_aim13n_ja b{};
        if (channel.read_ja(b) && kja_aim13n::fresh(b.qpc, kja_aim13n::qpc_now(), kja_aim13n::qpc_freq())) {
            ja = b;
            ja_fresh = true;
            if (!first_ja && cfg.log) {
                first_ja = true;
                log("AIM13N ja block first flags=0x%x dist_m=%.1f aimed=%u refused=%u (JA crosshair ray live)",
                    ja.flags, double(ja.dist_m), ja.aimed, ja.refused);
            }
        }
    }
    cursor_line();
    // Status: every 10 s, only when something moved (draws, bolts, hits, JA re-aims).
    if (cfg.log && now >= status_at) {
        status_at = now + freq * 10;
        const bool moved = draws != w_draws || converged != w_converged || hit_marks != w_hits || ja.aimed != w_aimed ||
                           ja.refused != w_refused;
        if (moved)
            log("AIM13N status draws=%u target_frames=%u far_frames=%u hit_marks=%u contact_marks=%u converged=%u converged_default=%u "
                "converge_refused=%u ja_aimed=%u ja_refused=%u ja_last_refusal=%s ja_last_deg=%.1f cursor_hidden_frames=%u cursor_shown_frames=%u",
                draws, target_frames, far_frames, hit_marks, contact_marks, converged, converged_default,
                converge_refused, ja.aimed, ja.refused, kja_aim13n_refusal_name(ja.last_refusal),
                ja.last_deg_x100 / 100.0, cursor_hidden_frames, cursor_shown_frames);
        w_draws = draws;
        w_converged = converged;
        w_hits = hit_marks;
        w_aimed = ja.aimed;
        w_refused = ja.refused;
    }
}

// VFX01 fp_converge chain: first person stays FPWEAP02's; third-person player bolts converge from the K2 muzzle.
bool converge(const kja_vfx_event& e, const kja_vec3& muzzle, kja_vec3& velocity, kja_vec3& offset, float& conv) {
    if (in_converge) return false; // a module that wrapped this pointer later calls back into it: stop here
    in_converge = true;
    const bool first_person = prev_converge && prev_converge(e, muzzle, velocity, offset, conv);
    in_converge = false;
    if (first_person) return true;
    if (!cfg.on || !cfg.converge || !third || cam03_active || fpv08_fp_on() || kja_fpv01::wants_hud()) return false;
    const float vx = velocity.x, vy = velocity.y, vz = velocity.z, speed = std::sqrt(vx * vx + vy * vy + vz * vz);
    if (!std::isfinite(speed) || speed < 1.f) return false;
    const float dx = vx / speed, dy = vy / speed, dz = vz / speed;
    float d = cfg.converge_m;
    bool from_ja = false;
    if (ja_fresh && (ja.flags & KJA_AIM13N_JA_VALID)) {
        const float px = ja.point_k2[0] - e.position.x, py = ja.point_k2[1] - e.position.y,
                    pz = ja.point_k2[2] - e.position.z;
        const float along = px * dx + py * dy + pz * dz; // depth of the crosshair point along JA's bolt
        if (std::isfinite(along) && along > .5f) {
            d = along;
            from_ja = true;
        }
    }
    d = clampf(d, 1.f, 80.f);
    const kja_vec3 q{e.position.x + dx * d, e.position.y + dy * d, e.position.z + dz * d};
    const float sx = q.x - muzzle.x, sy = q.y - muzzle.y, sz = q.z - muzzle.z,
                len = std::sqrt(sx * sx + sy * sy + sz * sz);
    if (!std::isfinite(len) || len < .25f || (sx * dx + sy * dy + sz * dz) / len < .9f) {
        ++converge_refused;
        return false;
    }
    velocity = {sx / len * speed, sy / len * speed, sz / len * speed};
    offset = {muzzle.x - e.position.x, muzzle.y - e.position.y, muzzle.z - e.position.z};
    conv = d;
    ++converged;
    if (!from_ja) ++converged_default;
    if (!first_converge && cfg.log) {
        first_converge = true;
        log("AIM13N converge first base=%u from=%s conv_m=%.2f offset_m=%.3f (3P bolt: K2 muzzle -> JA path at the crosshair depth)",
            e.base_item, from_ja ? "ja_point" : "default", double(d),
            double(std::sqrt(offset.x * offset.x + offset.y * offset.y + offset.z * offset.z)));
    }
    return true;
}

struct Rgba {
    float r, g, b, a;
};
inline void quad(float x0, float y0, float x1, float y1) {
    glVertex2f(x0, y0);
    glVertex2f(x1, y0);
    glVertex2f(x1, y1);
    glVertex2f(x0, y0);
    glVertex2f(x1, y1);
    glVertex2f(x0, y1);
}
// A tick from radius r0 to r1 along (ux, uy), half width hw, as two triangles.
inline void tick(float cx, float cy, float ux, float uy, float r0, float r1, float hw) {
    const float nx = -uy * hw, ny = ux * hw;
    const float ax = cx + ux * r0, ay = cy + uy * r0, bx = cx + ux * r1, by = cy + uy * r1;
    glVertex2f(ax + nx, ay + ny);
    glVertex2f(bx + nx, by + ny);
    glVertex2f(bx - nx, by - ny);
    glVertex2f(ax + nx, ay + ny);
    glVertex2f(bx - nx, by - ny);
    glVertex2f(ax - nx, ay - ny);
}
inline void ring(float cx, float cy, float r, float hw) {
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= 32; ++i) {
        const float a = float(i) * 3.14159265f / 16.f, c = std::cos(a), s = std::sin(a);
        glVertex2f(cx + (r - hw) * c, cy + (r - hw) * s);
        glVertex2f(cx + (r + hw) * c, cy + (r + hw) * s);
    }
    glEnd();
}
void draw(float vw, float vh, float cx, float cy, bool full, Look st, float spread_px, float alpha, int mark,
          float mark_t) {
    const float sc = clampf(vh / 1080.f, .75f, 2.f) * cfg.scale;
    const Rgba col = st == look_target     ? Rgba{1.f, .33f, .22f, 1.f}
                     : st == look_friendly ? Rgba{.55f, 1.f, .62f, .9f}
                     : st == look_far      ? Rgba{.80f, .82f, .84f, .55f}
                                           : Rgba{.86f, 1.f, 1.f, .92f};
    float gap = (5.f + (st == look_far ? 3.f : st == look_target ? -1.5f : 0.f)) * sc + spread_px;
    gap = clampf(gap, 3.f * sc, 60.f * sc);
    const float len = 7.f * sc, hw = 1.f * sc, ow = 1.f * sc, dot = 1.5f * sc;
    const float dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int pass = 0; pass < 2; ++pass) { // 0: dark outline, 1: colour
        const float o = pass == 0 ? ow : 0.f;
        if (pass == 0)
            glColor4f(0.f, 0.f, 0.f, .55f * alpha * col.a);
        else
            glColor4f(col.r, col.g, col.b, col.a * alpha);
        glBegin(GL_TRIANGLES);
        quad(cx - dot - o, cy - dot - o, cx + dot + o, cy + dot + o);
        if (full)
            for (const auto& d : dirs) tick(cx, cy, d[0], d[1], gap - o, gap + len + o, hw + o);
        glEnd();
        if (full && st == look_target) ring(cx, cy, gap + len + 4.f * sc, (pass == 0 ? .9f : .5f) * sc);
    }
    if (mark) { // hit (1) / contact (2) mark: four diagonal ticks that grow and fade
        const float k = clampf(mark_t, 0.f, 1.f), r0 = gap + 2.f * sc + 4.f * sc * k,
                    r1 = r0 + (mark == 1 ? 7.f : 4.f) * sc;
        const float a = (1.f - k) * alpha, s = .70710678f;
        const float dg[4][2] = {{s, s}, {-s, s}, {s, -s}, {-s, -s}};
        for (int pass = 0; pass < 2; ++pass) {
            if (pass == 0)
                glColor4f(0.f, 0.f, 0.f, .5f * a);
            else if (mark == 1)
                glColor4f(1.f, .25f, .18f, a);
            else
                glColor4f(1.f, 1.f, 1.f, .8f * a);
            glBegin(GL_TRIANGLES);
            for (const auto& d : dg)
                tick(cx, cy, d[0], d[1], r0 - (pass == 0 ? ow : 0.f), r1 + (pass == 0 ? ow : 0.f),
                     hw * 1.2f + (pass == 0 ? ow : 0.f));
            glEnd();
        }
    }
    (void)vw;
}

// HUD02 overlay chain: the rest of the chain first, then the crosshair on top.
void overlay(uintptr_t mi, float dt) {
    if (prev_overlay) prev_overlay(mi, dt);
    // Hit / contact marks follow the HEAT01 player counters (K2-rolled ranged contacts), whichever view is up.
    const auto& out = kja_heat_native::rt.out;
    if (!counters_seen) {
        counters_seen = true;
        seen_hits = out.hits;
        seen_contacts = out.contacts;
    }
    if (out.hits != seen_hits) {
        mark_kind = 1;
        mark_qpc = kja::now();
        ++hit_marks;
    } else if (out.contacts != seen_contacts && mark_kind != 1) {
        mark_kind = 2;
        mark_qpc = kja::now();
        ++contact_marks;
    }
    seen_hits = out.hits;
    seen_contacts = out.contacts;
    {
        static uint32_t seen_bash = 0, bash_told = 0;
        if (kja_bashlive::mark_serial != seen_bash) {
            seen_bash = kja_bashlive::mark_serial;
            if (kja_bashlive::mark_damage) {
                mark_kind = 1;
                mark_qpc = kja::now();
                ++hit_marks;
            } else if (mark_kind != 1) {
                mark_kind = 2;
                mark_qpc = kja::now();
                ++contact_marks;
            }
            if (bash_told < 4) {
                ++bash_told;
                log("HITMARK53 shoot-to-bash mark kind=%d damage=%d", mark_kind, int(kja_bashlive::mark_damage));
            }
        }
    }
    if (!owns_reticle() || !wglGetCurrentContext()) return;
    const bool ranged = kja_blaster::ranged(polled_equipment.right.weapon_class) ||
                        kja_blaster::ranged(polled_equipment.left.weapon_class);
    if (!ranged && cfg.melee == 0) return;
    const bool full = ranged || cfg.melee == 2;
    GLint viewport[4]{}, mode = 0;
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (viewport[2] <= 0 || viewport[3] <= 0) return;
    const float vw = float(viewport[2]), vh = float(viewport[3]);
    const float cy = cam03_active ? vh * (1.f - clampf(cam03b::reticle_y, .02f, .98f)) : vh * .5f, cx = vw * .5f;
    Look st = look_neutral;
    if (ja_fresh && (ja.flags & KJA_AIM13N_JA_VALID)) {
        const bool in = (ja.flags & KJA_AIM13N_JA_HIT) && (ja.flags & KJA_AIM13N_JA_IN_RANGE);
        st = !in                                  ? look_far
             : (ja.flags & KJA_AIM13N_JA_HOSTILE) ? look_target
             : (ja.flags & KJA_AIM13N_JA_NPC)     ? look_friendly
                                                  : look_neutral;
    }
    float spread_px = 0.f;
    if (full && kja_heat_native::status_fresh(kja::now(), kja::frequency()) &&
        kja_heat_native::rt.status.spread_cdeg > 0) {
        const float s = float(kja_heat_native::rt.status.spread_cdeg) * .01f * 3.14159265f / 180.f;
        const float h = std::tan(clampf(fov_y_deg, 10.f, 150.f) * .5f * 3.14159265f / 180.f);
        spread_px = clampf(std::tan(s) / h * vh * .5f, 0.f, vh * .08f);
    }
    float mark_t = 0.f;
    int mark = 0;
    if (mark_kind && full) {
        const double ms = kja::age_ms(mark_qpc, kja::now(), kja::frequency()), life = mark_kind == 1 ? 180.0 : 110.0;
        if (ms >= 0 && ms < life) {
            mark = mark_kind;
            mark_t = float(ms / life);
        } else
            mark_kind = 0;
    }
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
    draw(vw, vh, cx, cy, full, st, spread_px, heat01_crosshair_alpha(), mark, mark_t);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(mode);
    glPopAttrib();
    ++draws;
    if (st == look_target)
        ++target_frames;
    else if (st == look_far)
        ++far_frames;
    if (!first_draw && cfg.log) {
        first_draw = true;
        log("AIM13N crosshair first draw full=%d state=%d at=(%.0f,%.0f) viewport=%dx%d cam03=%d ja=%d (third-person crosshair live)",
            int(full), int(st), double(cx), double(cy), viewport[2], viewport[3], int(cam03_active), int(ja_fresh));
    }
}
} // namespace aim13n

// Entry points (declared in native/bridge_root_registration_JR01_v001.cpp and camera_k2match_CAM03_v003.h).
bool aim13n_owns_reticle() {
    return aim13n::owns_reticle();
}
void aim13n_configure(const wchar_t* ini) {
    aim13n::configure(ini);
}
void aim13n_tick() {
    aim13n::tick_frame();
}
