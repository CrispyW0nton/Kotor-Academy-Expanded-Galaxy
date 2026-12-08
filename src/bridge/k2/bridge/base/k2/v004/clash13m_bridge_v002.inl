// Included right after sabervfx_bridge_SABERVFX01_v002.inl in the compiled root. Our own procedural clash / grind /
// parry / lock / deflect / scorch / ignite VFX (kja_clash13m::Sim in clash13m_policy_v002.h), drawn from its own HUD02
// overlay in a scoped GL state that binds ONLY its own atlas texture (generated at configure from formulas; never
// kja_sabervfx05_gl::Texture::bind, which uploads retail K2 pixels) and restores every texture enable, binding and
// blend state afterwards. Presentation only: no damage, roll, input or block. Transient pools follow sabervfx01::clear;
// scorch lines and ignite flares follow only area / host epoch / VFX session.
#include "clash13m_policy_v002.h"
#include "clash13m_atlas_v001.h"
#include "sabervfx_event_SABERVFX03_v001.h"
namespace clash13m {
using V = kja_fpmuzzle::V;
using kja_clash13m::V3;
using kja_clash13m::RGB;
kja_clash13m::Sim sim;
bool hooked = false;
kja_int03_hud::Overlay previous = nullptr;
uint64_t base_qpc = 0, cutoff = 0, upload_us = 0, upload_peak_us = 0, last_status = 0;
uint32_t area = 0, epoch = 0, last_break = 0, atlas_hash = 0;
uint64_t session = 0;
uint8_t atlas[kja_clash13m_atlas::bytes];
unsigned frames = 0, uploads = 0, quads = 0, quads_peak = 0, native_played = 0, native_faults = 0, ignite_dropped = 0,
         ignite_fp_skipped = 0, persist_clears = 0;
bool native_faulted = false, logged[12]{}, refusal_logged = false;
uint32_t status_sig = 0;
unsigned refusals = 0, native_fp_skipped = 0;
kja_sabervfx::Rate native_rate;
struct PoseCache {
    uint64_t qpc = 0, filled = 0;
    V3 p[4], d[4];
    unsigned mask = 0;
};
PoseCache cache{};
uint64_t pending_ignite = 0;
bool was_base = false, was_drawn = false;
V3 v3(V v) {
    return {v.x, v.y, v.z};
}
double now_s() {
    const auto f = kja::frequency();
    const auto q = kja::now();
    return f && q >= base_qpc ? double(q - base_qpc) / double(f) : 0;
}
double latency(uint64_t qpc) {
    const auto f = kja::frequency(), q = kja::now();
    return qpc && f && qpc <= q ? double(q - qpc) / double(f) : 0;
}
bool fp() {
    return fpv01_hud_hidden();
}
bool ribbon_fp() {
    return fpv01_hud_hidden();
}
void first(unsigned slot, const char* what) {
    if (slot >= 12 || logged[slot]) return;
    logged[slot] = true;
    log("CLASH13M first event=%s route=%s fp=%d owner=JA_presentation+K2_verdicts", what,
        slot == 9 ? "overlay_persistent" : "sabervfx01_after_merge", int(fp()));
}
RGB family_rgb(unsigned color) {
    const unsigned fam = kja_sabervfx03d::family(KJA_COLOR_ENUM(color));
    const auto& c = kja_sabervfx03d::rgb[fam];
    return {c[0], c[1], c[2]};
}
bool owner_rgb(uint32_t owner, unsigned hand, RGB& out) {
    unsigned color = 0;
    if (!sabervfx03d::source_color(owner, hand & 1u, color) &&
        !sabervfx03d::source_color(owner, (hand & 1u) ^ 1u, color))
        return false;
    out = family_rgb(color);
    return true;
}
// Colour B: the nearest OTHER saber wielder within 2.5 m (player or CB entity); otherwise warm white.
bool partner(V3 p, uint32_t owner, RGB& out, uint32_t& id) {
    double best = 2.5;
    bool ok = false;
    auto consider = [&](uint32_t who, double fx, double fy) {
        if (who == owner || !std::isfinite(fx) || !std::isfinite(fy)) return;
        const double d = std::hypot(p.x - fx, p.y - fy);
        if (!(d < best)) return;
        RGB c;
        if (!owner_rgb(who, 0, c)) return;
        best = d;
        out = c;
        id = who;
        ok = true;
    };
    consider(polled_equipment.player_id, host.feet.x, host.feet.y);
    const auto& s = combat_stream.state;
    for (unsigned i = 0; i < s.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& e = s.entities[i];
        if (kja_cb::valid(e) && kja_vfx_saber(e.weapon_class)) consider(e.object_id, e.feet.x, e.feet.y);
    }
    return ok;
}
// Floor: (a) the JA floor trace (ALT + endpoint); (b) the lowest feet of the player and the nearest CB entity within 3
// m; (c) none. A contact more than 2.5 m above the estimate gets no floor (stairs, ledges).
double floor_z(V3 p, const sabervfx01::Extra& x) {
    if (x.alt && kja_fpmuzzle::finite(x.end)) {
        const double h = p.z - x.end.z;
        if (h >= -.1 && h <= 2.5) return x.end.z;
    }
    double f = kja_clash13m::qnan(), bd = 3;
    if (std::isfinite(host.feet.x) && std::hypot(p.x - host.feet.x, p.y - host.feet.y) <= 3) f = host.feet.z;
    const auto& s = combat_stream.state;
    const kja_cb_entity* nearest = nullptr;
    for (unsigned i = 0; i < s.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& e = s.entities[i];
        if (!kja_cb::valid(e)) continue;
        const double d = std::hypot(p.x - e.feet.x, p.y - e.feet.y);
        if (d <= bd) {
            bd = d;
            nearest = &e;
        }
    }
    if (nearest) f = std::isfinite(f) ? std::min(f, double(nearest->feet.z)) : double(nearest->feet.z);
    return std::isfinite(f) && p.z - f >= -.1 && p.z - f <= 2.5 ? f : kja_clash13m::qnan();
}
int native_call(V3 p, uint32_t owner, uint32_t target) {
    const kja_vec3 k{float(p.x), float(p.y), float(p.z)};
    __try {
        return kja_fb::runtime.slice_body(k, owner, target, combat_stream.state.area_id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        native_faulted = true;
        ++native_faults;
        return -1;
    }
}
// Optional native accent: visualeffects.2da row 4004 (VFX_SPARKS_SABER) through FX01's qualified AreaVfx adapter, the
// route SLICE01 already uses for accepted hits. Full bursts only, at most 4 per second, latched off on any fault.
void native_spark(V3 p, uint32_t owner, uint32_t target) {
    if (!sim.cfg.native_sparks || native_faulted || !kja_fb::runtime.slice_enabled || kja_fb::runtime.slice_faulted ||
        GetCurrentThreadId() != game_thread)
        return;
    if (fp() && !sim.cfg.native_sparks_fp) {
        ++native_fp_skipped;
        return;
    } // No retail spark model in first person by default
    if (!native_rate.take(GetTickCount64(), 4)) return;
    const int r = native_call(p, owner, target == 0 ? KJA_ITEM_NONE : target);
    if (r > 0) {
        ++native_played;
        first(10, "native_4004");
    }
    if (native_faulted) log("CLASH13M native_4004 fault latched_off faults=%u", native_faults);
}
bool route(unsigned kind, V p, V n, unsigned seq, const sabervfx01::Extra& x) {
    using namespace kja_sabervfx;
    using namespace kja_sabervfx13m;
    (void)seq;
    auto& c = sim.cfg;
    if (!c.enabled || GetCurrentThreadId() != game_thread) return false;
    const double now = now_s(), lat = x.wire ? latency(x.qpc) : 0;
    const V3 P = v3(p), N = v3(n);
    RGB a = kja_clash13m::warm, b = kja_clash13m::warm;
    uint32_t other = 0;
    switch (kind) {
        case clash: {
            if (!c.burst) return false;
            owner_rgb(x.owner, x.hand, a);
            partner(P, x.owner, b, other);
            kja_clash13m::ClashIn in{};
            in.p = P;
            in.n = N;
            in.sweep = v3(x.vel);
            in.floor = floor_z(P, x);
            in.a = a;
            in.b = b;
            in.latency = lat;
            const int r = sim.clash(now, in);
            if (r == 1) {
                first(0, "clash_burst");
                native_spark(P, x.owner, other);
            } else if (r == 2)
                first(1, "grind");
            return true;
        }
        case lock:
        case lock_tick: {
            if (!c.lock) return kind == lock_tick;
            owner_rgb(x.owner, x.hand, a);
            partner(P, x.owner, b, other);
            sim.lock_event(now, x.owner, P, N, floor_z(P, x), a, b, kind == lock_tick);
            first(kind == lock_tick ? 3 : 2, kind == lock_tick ? "lock_tick" : "lock_fallback");
            return true;
        }
        case wall: {
            if (!c.scorch) return false;
            const V3 E = v3(x.end);
            const bool joined = x.alt && kja_clash13m::finite(E) &&
                                kja_clash13m::length(P - E) <= join_limit_m(kja_clash13m::length(v3(x.vel)), .12);
            sim.wall(now, P, N, v3(x.vel), joined, E, lat);
            first(joined ? 5 : 4, joined ? "scorch_line" : "scorch_point");
            return true;
        }
        case bolt: {
            if (!c.deflect) return false;
            sim.deflect(now, P, v3(x.vel), lat);
            first(6, "deflect");
            return true;
        }
        default: return false;
    }
}
// SABERVFX03 lock_break word (JA's native lock-break transition; session 0, midpoint of the duelists). Observed only:
// SABERVFX03::event still consumes it and keeps its own kick / flash.
void peek(const kja_vfx_event& e, const kja_loadout& gear) {
    if (!kja_sabervfx03::tagged(e.reserved2) || (e.reserved2 & 255u) != kja_sabervfx03::lock_break) return;
    if (!sim.cfg.enabled || !sim.cfg.lock || !sabervfx01::live() || GetCurrentThreadId() != game_thread ||
        e.kind != KJA_VFX_SWING || e.qpc <= cutoff || e.revision != gear.revision || e.base_item != 0 ||
        e.sequence == last_break || !kja_cb::fresh(e.qpc, kja::now(), kja::frequency()))
        return;
    const uint32_t a = e.owner, b = e.item_id;
    if (a == b || (a != gear.player_id && b != gear.player_id)) return;
    const V3 mid = v3(kja_fpmuzzle::vec(e.position));
    if (!kja_clash13m::finite(mid)) return;
    last_break = e.sequence;
    RGB ca = kja_clash13m::warm, cb = kja_clash13m::warm;
    const unsigned color = (e.reserved2 >> 8) & 255u;
    if (color && color <= KJA_COLOR_LAST) {
        const auto& c = kja_sabervfx03d::rgb[kja_sabervfx03d::family(color)];
        ca = {c[0], c[1], c[2]};
    }
    owner_rgb(b, 0, cb);
    sabervfx01::Extra none{};
    sim.lock_break(now_s(), a, b, mid, (e.flags & KJA_VFX_ALT) != 0, ca, cb, floor_z(mid + V3{0, 0, .6}, none));
    first(7, "lock_break");
}
// FX01 classified a real K2 parry (never button input). Anchor: the defender's blade when it is the player's posed
// blade.
void parry(kja_vec3 point, uint32_t defender, unsigned color) {
    if (!sim.cfg.enabled || !sabervfx01::live() || GetCurrentThreadId() != game_thread) return;
    V3 anchor{point.x, point.y, point.z};
    if (!kja_clash13m::finite(anchor)) return;
    const auto q = kja::now(), f = kja::frequency();
    if (defender == polled_equipment.player_id && cache.mask && f && q >= cache.qpc &&
        (q - cache.qpc) * 1000 / f <= 100) {
        double best = 1e9;
        V3 pick = anchor;
        for (unsigned bl = 0; bl < 4; ++bl) {
            if (!(cache.mask & (1u << bl))) continue;
            const auto& w = (bl / 2) ? polled_equipment.left : polled_equipment.right;
            const double len = std::clamp(double(w.blade_length_mm) * .001, .3, 1.6);
            const V3 d = cache.d[bl];
            const double t = std::clamp(kja_clash13m::dot(anchor - cache.p[bl], d), 0., len);
            const V3 at = cache.p[bl] + d * t;
            const double dist = kja_clash13m::length(at - anchor);
            if (dist < best) {
                best = dist;
                pick = at;
            }
        }
        if (best < 1.5) anchor = pick;
    }
    sim.parry(now_s(), anchor, family_rgb(color));
    first(8, "parry_k2");
}
void deflect_verified(kja_vec3 point) {
    if (!sim.cfg.enabled || !sabervfx01::live() || GetCurrentThreadId() != game_thread) return;
    const V3 p{point.x, point.y, point.z};
    if (kja_clash13m::finite(p)) sim.deflect_verified(now_s(), p);
}
float sprite_gain(bool clash) {
    const auto& c = sim.cfg;
    return c.enabled && (clash ? c.burst : c.deflect) ? float(c.clash_03d_gain) : 1.f;
}
void clear_transient() {
    sim.clear_transient();
    cutoff = kja::now();
}
// Ignite / retract (third person). Called from sabervfx01_boundary BEFORE its clear: the pose cache holds the last
// valid player sample, so the retract flare survives the clear and the ignite waits for the first fresh sample (<=150
// ms).
void spawn_ignite(bool retract) {
    if (fp() && !sim.cfg.ignite_fp) {
        ++ignite_fp_skipped;
        return;
    }
    const double now = now_s();
    unsigned made = 0;
    for (unsigned bl = 0; bl < 4; ++bl) {
        if (!(cache.mask & (1u << bl))) continue;
        const auto& w = (bl / 2) ? polled_equipment.left : polled_equipment.right;
        if (!kja_vfx_saber(w.weapon_class)) continue;
        sim.ignite_fx(now, cache.p[bl], cache.d[bl], family_rgb(w.color), retract);
        ++made;
    }
    if (made)
        first(retract ? 11 : 9, retract ? "retract" : "ignite");
    else
        ++ignite_dropped;
}
void frame(bool live_now) {
    (void)live_now;
    const auto q = kja::now(), f = kja::frequency();
    if (!f) return;
    const auto& s = kja_sabervfx_pose::sample;
    if (s.qpc && s.mask && s.qpc <= q && (q - s.qpc) * 1000 / f <= 100 && s.qpc != cache.qpc) {
        PoseCache c{};
        c.qpc = s.qpc;
        c.filled = q;
        for (unsigned bl = 0; bl < 4; ++bl) {
            if (!(s.mask & (1u << bl))) continue;
            const auto& t = s.world[bl];
            const auto d = kja_pose::rotate(t, {0, 0, 1});
            const V3 p{t.p.x, t.p.y, t.p.z}, dd = kja_clash13m::unit(V3{d.x, d.y, d.z});
            if (!kja_clash13m::finite(p)) continue;
            c.p[bl] = p;
            c.d[bl] = dd;
            c.mask |= 1u << bl;
        }
        if (c.mask) cache = c;
    }
    const bool base = sabervfx01::enabled && control.active && control.requested && input02_active &&
                      control.combat_mode == KJA_COMBAT_ACTION && output.player_owner == KJA_OWNER_JA &&
                      party01_valid && !host.paused && !host.gui && !kja_script_blocked(&output) &&
                      kja_valid_loadout(&polled_equipment);
    const bool saber =
        kja_vfx_saber(polled_equipment.right.weapon_class) || kja_vfx_saber(polled_equipment.left.weapon_class);
    if (sim.cfg.enabled && sim.cfg.ignite && base && was_base && saber && GetCurrentThreadId() == game_thread) {
        if (input02_drawn && !was_drawn) pending_ignite = q;
        if (!input02_drawn && was_drawn) {
            pending_ignite = 0;
            if (cache.mask && q >= cache.filled && (q - cache.filled) * 1000 / f <= 150)
                spawn_ignite(true);
            else
                ++ignite_dropped;
        }
    }
    if (pending_ignite) {
        if (cache.mask && cache.filled > pending_ignite) {
            pending_ignite = 0;
            spawn_ignite(false);
        } else if ((q - pending_ignite) * 1000 / f > 150) {
            pending_ignite = 0;
            ++ignite_dropped;
        }
    }
    was_base = base;
    was_drawn = input02_drawn;
}
void boundary() {
    const auto& s = combat_stream.state;
    if (s.area_id != area || s.host_epoch != epoch || vfx01.session != session) {
        if (sim.live_scorch()) {
            ++persist_clears;
            log("CLASH13M persistent clear reason=%s scorch=%u clears=%u",
                s.area_id != area       ? "area"
                : s.host_epoch != epoch ? "host_epoch"
                                        : "vfx_session",
                sim.live_scorch(), persist_clears);
        }
        sim.clear_persistent();
        area = s.area_id;
        epoch = s.host_epoch;
        session = vfx01.session;
    }
    if (!sim.cfg.enabled) sim.clear_persistent();
}
// scoped GL (the SABERVFX05 pattern, own atlas only) ----
namespace gl {
const char* why = ""; // The reason of the last refused render, logged once by refused
inline bool fail(const char* w) {
    why = w;
    return false;
}
inline PROC proc(const char* name) {
    const auto p = wglGetProcAddress(name);
    const auto n = reinterpret_cast<intptr_t>(p);
    return n > 3 && n != -1 ? p : nullptr;
}
inline bool extension(const char* all, const char* name) {
    if (!all) return false;
    const size_t n = strlen(name);
    for (const char* p = all; (p = strstr(p, name)); p += n)
        if ((p == all || p[-1] == ' ') && (p[n] == 0 || p[n] == ' ')) return true;
    return false;
}
inline bool room(GLenum current, GLenum maximum) {
    GLint a = 0, b = 0;
    glGetIntegerv(current, &a);
    glGetIntegerv(maximum, &b);
    return a >= 0 && b > a;
}
struct Batch {
    int blend = -1, offset = -1;
    bool open = false;
    unsigned quads = 0;
    void put(const kja_clash13m::Quad& q) {
        if (q.blend != blend || int(q.offset) != offset) {
            if (open) {
                glEnd();
                open = false;
            }
            if (q.blend != blend) {
                glBlendFunc(GL_SRC_ALPHA, q.blend ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
                blend = q.blend;
            }
            if (int(q.offset) != offset) {
                if (q.offset) {
                    glEnable(GL_POLYGON_OFFSET_FILL);
                    glPolygonOffset(-1.f, -2.f);
                } else
                    glDisable(GL_POLYGON_OFFSET_FILL);
                offset = int(q.offset);
            }
        }
        if (!open) {
            glBegin(GL_QUADS);
            open = true;
        }
        for (unsigned i = 0; i < 4; ++i) {
            glColor4f(q.c[i][0], q.c[i][1], q.c[i][2], q.c[i][3]);
            glTexCoord2f(q.uv[i][0], q.uv[i][1]);
            glVertex3d(q.v[i].x, q.v[i].y, q.v[i].z);
        }
        ++quads;
    }
    void end() {
        if (open) glEnd();
        open = false;
    }
};
template <class Draw> bool render(const kja_fpmuzzle::Camera& camera, Draw&& draw) {
    if (!wglGetCurrentContext()) return fail("no_context");
    const auto version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const auto ext = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    if (!version || !ext) return fail("no_gl_strings");
    const bool gl2 = version[0] >= '2', gl21 = version[0] > '2' || (version[0] == '2' && version[2] >= '1');
    using Active = void(APIENTRY*)(GLenum);
    using Use = void(APIENTRY*)(GLuint);
    using Bind = void(APIENTRY*)(GLenum, GLuint);
    const auto active = reinterpret_cast<Active>(proc("glActiveTextureARB"));
    const auto use = reinterpret_cast<Use>(proc("glUseProgram"));
    auto bind = reinterpret_cast<Bind>(proc("glBindBuffer"));
    if (!bind) bind = reinterpret_cast<Bind>(proc("glBindBufferARB"));
    GLint mode = 0, unit = 0x84c0, units = 1, program = 0, unpack = 0;
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (active) {
        glGetIntegerv(0x84e0, &unit);
        glGetIntegerv(0x84e2, &units);
    }
    if (units < 1 || units > 32) return fail("texture_units");
    if (gl2) {
        glGetIntegerv(0x8b8d, &program);
        if (program && !use) return fail("no_glUseProgram");
    }
    if (gl21 || extension(ext, "GL_ARB_pixel_buffer_object")) {
        glGetIntegerv(0x88ef, &unpack);
        if (unpack && !bind) return fail("no_glBindBuffer");
    }
    if (!room(GL_ATTRIB_STACK_DEPTH, GL_MAX_ATTRIB_STACK_DEPTH) ||
        !room(GL_CLIENT_ATTRIB_STACK_DEPTH, GL_MAX_CLIENT_ATTRIB_STACK_DEPTH) ||
        !room(GL_MODELVIEW_STACK_DEPTH, GL_MAX_MODELVIEW_STACK_DEPTH) ||
        !room(GL_PROJECTION_STACK_DEPTH, GL_MAX_PROJECTION_STACK_DEPTH))
        return fail("stack_depth");
    if (active) active(0x84c0);
    const bool tr = room(GL_TEXTURE_STACK_DEPTH, GL_MAX_TEXTURE_STACK_DEPTH);
    if (active) active(GLenum(unit));
    if (!tr) return fail("texture_stack");
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    for (int i = 0; i < units; ++i) {
        if (active) active(0x84c0 + i);
        glDisable(GL_TEXTURE_1D);
        glDisable(GL_TEXTURE_2D);
        if (gl2 || extension(ext, "GL_EXT_texture3D")) glDisable(0x806f);
        if (gl2 || extension(ext, "GL_ARB_texture_cube_map")) glDisable(0x8513);
        if (extension(ext, "GL_ARB_texture_rectangle") || extension(ext, "GL_NV_texture_rectangle")) glDisable(0x84f5);
    }
    if (active) active(0x84c0);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadMatrixd(camera.clip.m);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();
    GLuint id = 0;
    bool rendered = false;
    __try {
        if (program) use(0);
        if (extension(ext, "GL_ARB_vertex_program") || extension(ext, "GL_NV_vertex_program")) glDisable(0x8620);
        if (extension(ext, "GL_ARB_fragment_program")) glDisable(0x8804);
        if (extension(ext, "GL_NV_fragment_program")) glDisable(0x8870);
        if (unpack) bind(0x88ec, 0);
        for (GLenum cap :
             {GL_LIGHTING, GL_FOG, GL_CULL_FACE, GL_ALPHA_TEST, GL_STENCIL_TEST, GL_SCISSOR_TEST, GL_COLOR_LOGIC_OP,
              GL_TEXTURE_GEN_S, GL_TEXTURE_GEN_T, GL_TEXTURE_GEN_R, GL_TEXTURE_GEN_Q, GL_POLYGON_OFFSET_FILL})
            glDisable(cap);
        for (unsigned i = 0; i < 6; ++i) glDisable(GL_CLIP_PLANE0 + i);
        glShadeModel(GL_SMOOTH);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        using Equation = void(APIENTRY*)(GLenum);
        auto equation = reinterpret_cast<Equation>(proc("glBlendEquation"));
        if (!equation) equation = reinterpret_cast<Equation>(proc("glBlendEquationEXT"));
        if (equation) equation(0x8006);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_UNPACK_SWAP_BYTES, GL_FALSE);
        glPixelStorei(GL_UNPACK_LSB_FIRST, GL_FALSE);
        glPixelTransferi(GL_MAP_COLOR, GL_FALSE);
        for (GLenum c : {GL_RED_SCALE, GL_GREEN_SCALE, GL_BLUE_SCALE, GL_ALPHA_SCALE}) glPixelTransferf(c, 1);
        for (GLenum c : {GL_RED_BIAS, GL_GREEN_BIAS, GL_BLUE_BIAS, GL_ALPHA_BIAS}) glPixelTransferf(c, 0);
        glGenTextures(1, &id);
        if (id) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, id);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812f);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812f);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
            const auto t0 = kja::now();
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, GLsizei(kja_clash13m_atlas::width),
                         GLsizei(kja_clash13m_atlas::height), 0, GL_RGBA, GL_UNSIGNED_BYTE, atlas);
            const auto f = kja::frequency();
            upload_us = f ? (kja::now() - t0) * 1000000 / f : 0;
            upload_peak_us = std::max(upload_peak_us, upload_us);
            ++uploads;
            glMatrixMode(GL_MODELVIEW);
            draw();
            rendered = true;
        }
    } __finally {
        if (id) glDeleteTextures(1, &id);
        if (unpack) bind(0x88ec, GLuint(unpack));
        if (program) use(GLuint(program));
        glMatrixMode(GL_TEXTURE);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glPopClientAttrib();
        glPopAttrib();
        if (active) active(GLenum(unit));
        glMatrixMode(mode);
    }
    if (!rendered) why = "gen_textures";
    return rendered;
}
}
bool view(const kja_fpmuzzle::Camera& cam, int w, int h, kja_clash13m::View& v) {
    using namespace kja_fpmuzzle;
    v.eye = v3(cam.eye);
    v.forward = kja_clash13m::unit(v3(cam.forward));
    v.right = kja_clash13m::unit(kja_clash13m::cross(v.forward, {0, 0, 1}), V3{1, 0, 0});
    v.up = kja_clash13m::unit(kja_clash13m::cross(v.right, v.forward));
    v.near_m = std::max(.05, cam.near_m);
    v.fp = fp();
    const V a = cam.eye + cam.forward * 1.0, b = a + V{v.right.x, v.right.y, v.right.z} * .01;
    V pa{}, pb{};
    if (!divide(transform(cam.clip, {a.x, a.y, a.z, 1}), pa) || !divide(transform(cam.clip, {b.x, b.y, b.z, 1}), pb))
        return false;
    v.focal_px = std::hypot((pb.x - pa.x) * w * .5, (pb.y - pa.y) * h * .5) * 100;
    return std::isfinite(v.focal_px) && v.focal_px > 1;
}
void status() {
    const auto now = GetTickCount64();
    if (last_status && now - last_status < 5000) return;
    last_status = now;
    const auto& n = sim.n;
    const uint32_t sig = n.full * 7919u + n.grind * 31u + n.lock_ticks * 131u + n.lock_fallback * 17u +
                         n.breaks * 101u + n.deflect * 13u + n.scorch * 29u + n.ignite * 37u + n.retract * 41u +
                         n.parry_accent * 43u + n.parry_join * 47u + n.limited * 53u + n.deflect_k2 * 59u +
                         native_played * 61u + ignite_dropped * 67u + n.parry_late * 71u + native_fp_skipped * 73u;
    if (sig == status_sig) return;
    status_sig = sig; // log on change only
    log("CLASH13M status live=%u peak=%u flashes=%u peak_flashes=%u scorch=%u locks=%u limited=%u upload_us=%llu/%llu quads_peak=%u full=%u grind=%u parry=%u/%u/%u lock=%u/%u/%u/%u breaks=%u deflect=%u/%u scorch_n=%u/%u ignite=%u/%u/%u/%u native=%u/%u/fpskip%u frames=%u refusals=%u",
        sim.live_sparks(), n.peak_sparks, sim.live_flashes(), n.peak_flashes, sim.live_scorch(), sim.live_locks(),
        n.limited, upload_us, upload_peak_us, quads_peak, n.full, n.grind, n.parry_accent, n.parry_join, n.parry_late,
        n.lock_start, n.lock_ticks, n.lock_fallback, n.lock_end, n.breaks, n.deflect, n.deflect_k2, n.scorch,
        n.scorch_joined, n.ignite, n.retract, ignite_dropped, ignite_fp_skipped, native_played, native_faults,
        native_fp_skipped, frames, refusals);
}
// A refused frame used to be silent (only `frames=` stopped rising). Every refusal is counted (status refusals=) and
// the first reason is logged once.
void refused(const char* why, bool transient, bool persistent) {
    ++refusals;
    if (refusal_logged) return;
    refusal_logged = true;
    log("CLASH13M render refused reason=%s transient=%d persistent=%d fp=%d first_only=1",
        why && *why ? why : "unknown", int(transient), int(persistent), int(fp()));
}
void overlay(uintptr_t mi, float dt) {
    if (previous) previous(mi, dt);
    if (!sim.cfg.enabled || GetCurrentThreadId() != game_thread || !wglGetCurrentContext()) return;
    const double now = now_s();
    sim.update(now);
    status();
    const bool transient = sabervfx01::live();
    // Scorch lines and ignite flares: camera + area validity only (never input02_drawn); hidden, not wiped, under a
    // GUI.
    const bool persistent = !host.gui && area != 0 && combat_stream.state.area_id == area;
    if ((!transient && !persistent) || !sim.any_alive()) return;
    GLint vp[4]{};
    glGetIntegerv(GL_VIEWPORT, vp);
    if (vp[2] <= 0 || vp[3] <= 0) {
        refused("viewport", transient, persistent);
        return;
    }
    kja_fpmuzzle::Camera cam{};
    if (!gunworld01::camera(vp[2], vp[3], cam)) {
        refused("camera", transient, persistent);
        return;
    }
    kja_clash13m::View v{};
    if (!view(cam, vp[2], vp[3], v)) {
        refused("view_focal", transient, persistent);
        return;
    }
    gl::Batch batch{};
    gl::why = "";
    const bool ok = gl::render(cam, [&] {
        sim.build(now, v, [&](const kja_clash13m::Quad& q) { batch.put(q); }, transient, persistent);
        batch.end();
    });
    if (ok) {
        ++frames;
        quads_peak = std::max(quads_peak, batch.quads);
    } else
        refused(gl::why, transient, persistent);
}
double fkey(const wchar_t* ini, const wchar_t* key, double fallback) {
    wchar_t text[48]{}, def[48]{};
    swprintf_s(def, L"%g", fallback);
    GetPrivateProfileStringW(L"kja", key, def, text, 48, ini);
    const double v = wcstod(text, nullptr);
    return std::isfinite(v) ? v : fallback;
}
bool bkey(const wchar_t* ini, const wchar_t* key, bool fallback) {
    return GetPrivateProfileIntW(L"kja", key, fallback ? 1 : 0, ini) != 0;
}
void configure(const wchar_t* ini) {
    auto& c = sim.cfg;
    c = kja_clash13m::Config{};
    c.enabled = bkey(ini, L"clash13m", true);
    c.burst = bkey(ini, L"clash13m_burst", true);
    c.grind = bkey(ini, L"clash13m_grind", true);
    c.parry_accent = bkey(ini, L"clash13m_parry_accent", true);
    c.embers = bkey(ini, L"clash13m_embers", true);
    c.floor_glow = bkey(ini, L"clash13m_floor_glow", true);
    c.smoke = bkey(ini, L"clash13m_smoke", true);
    c.contrast = bkey(ini, L"clash13m_contrast", true);
    c.lock = bkey(ini, L"clash13m_lock", true);
    c.lock_break_ring = bkey(ini, L"clash13m_lock_break_ring", true);
    c.deflect = bkey(ini, L"clash13m_deflect", true);
    c.scorch = bkey(ini, L"clash13m_scorch", true);
    c.scorch_sparks = bkey(ini, L"clash13m_scorch_sparks", true);
    c.scorch_poly_offset = bkey(ini, L"clash13m_scorch_polygon_offset", true);
    c.ignite = bkey(ini, L"clash13m_ignite", true);
    c.ignite_fp = bkey(ini, L"clash13m_ignite_fp", false);
    c.fp_streak = bkey(ini, L"clash13m_fp_streak", false);
    c.fp_air_glow = bkey(ini, L"clash13m_fp_air_glow", false);
    c.native_sparks = bkey(ini, L"clash13m_native_sparks", true);
    c.native_sparks_fp = bkey(ini, L"clash13m_native_sparks_fp", false);
    c.flash_gain = fkey(ini, L"clash13m_flash_gain", 1);
    c.sparks_gain = fkey(ini, L"clash13m_sparks_gain", 1);
    c.floor_glow_gain = fkey(ini, L"clash13m_floor_glow_gain", 1);
    c.air_glow_gain = fkey(ini, L"clash13m_air_glow_gain", 1);
    c.lock_rate = fkey(ini, L"clash13m_lock_rate", 60);
    c.lock_glare_gain = fkey(ini, L"clash13m_lock_glare_gain", 1);
    c.deflect_gain = fkey(ini, L"clash13m_deflect_gain", 1);
    c.scorch_life_s = fkey(ini, L"clash13m_scorch_life_s", 20);
    c.scorch_glow_s = fkey(ini, L"clash13m_scorch_glow_s", 1.6);
    c.scorch_width_m = fkey(ini, L"clash13m_scorch_width_m", .026);
    c.scorch_offset_m = fkey(ini, L"clash13m_scorch_offset_m", .008);
    c.fp_scale = fkey(ini, L"clash13m_fp_scale", .6);
    c.fp_near0_m = fkey(ini, L"clash13m_fp_near0_m", .3);
    c.fp_near1_m = fkey(ini, L"clash13m_fp_near1_m", 1.0);
    c.fp_core_px = fkey(ini, L"clash13m_fp_core_px", 40);
    c.fp_rim_px = fkey(ini, L"clash13m_fp_rim_px", 160);
    c.fp_streak_px = fkey(ini, L"clash13m_fp_streak_px", 200);
    c.clash_03d_gain = fkey(ini, L"clash13m_03d_gain", .6);
    c.max_sparks = unsigned(std::max(0, int(GetPrivateProfileIntW(L"kja", L"clash13m_max_sparks", 384, ini))));
    using namespace sabervfx01; // the 13l SABERVFX01 switches keep governing their layers
    c.legacy_flash = flash.on;
    c.legacy_flash_gain = flash.gain;
    c.legacy_sparks = sparks.on;
    c.legacy_sparks_gain = sparks.gain;
    c.legacy_lock = lock_flare.on;
    c.legacy_lock_gain = lock_flare.gain;
    c.legacy_deflect = deflect.on;
    c.legacy_deflect_gain = deflect.gain;
    c.legacy_scorch = scorch.on;
    c.legacy_scorch_gain = scorch.gain;
    c.legacy_smoke = smoke.on;
    c.legacy_smoke_gain = smoke.gain;
    kja_clash13m::sanitize(c);
    sim.clear_all();
    base_qpc = kja::now();
    cutoff = base_qpc;
    kja_clash13m_atlas::generate(atlas);
    uint32_t h = 2166136261u;
    for (auto b : atlas) {
        h ^= b;
        h *= 16777619u;
    }
    atlas_hash = h;
    if (c.enabled && !hooked) {
        previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = overlay;
        hooked = true;
    }
    log("CLASH13M config v002 enabled=%d burst=%d grind=%d parry_accent=%d lock=%d deflect=%d scorch=%d ignite=%d/fp%d embers=%d floor_glow=%d smoke=%d contrast=%d native_4004=%d/fp%d gains=%.2f/%.2f/%.2f/%.2f lock_rate=%.0f scorch=%.0fs/%.2fs/%.3fm/off%.3fm/poly%d fp=%.2f/%.2f-%.2fm/streak%d/air%d caps_px=%.0f/%.0f/%.0f 03d_clash_gain=%.2f pools=%u/24/48/8/4/4/%u/8 ring_cap_px=fp%.0f/tp%.0f atlas=procedural_256x128_fnv%08x merge=50ms_0.15m grind=160ms_0.6m parry_join=150ms",
        int(c.enabled), int(c.burst), int(c.grind), int(c.parry_accent), int(c.lock), int(c.deflect), int(c.scorch),
        int(c.ignite), int(c.ignite_fp), int(c.embers), int(c.floor_glow), int(c.smoke), int(c.contrast),
        int(c.native_sparks), int(c.native_sparks_fp), c.flash_gain, c.sparks_gain, c.floor_glow_gain, c.air_glow_gain,
        c.lock_rate, c.scorch_life_s, c.scorch_glow_s, c.scorch_width_m, c.scorch_offset_m, int(c.scorch_poly_offset),
        c.fp_scale, c.fp_near0_m, c.fp_near1_m, int(c.fp_streak), int(c.fp_air_glow), c.fp_core_px, c.fp_rim_px,
        c.fp_streak_px, c.clash_03d_gain, c.max_sparks, kja_clash13m::scorch_cap, c.fp_rim_px, c.fp_rim_px * 2.5,
        atlas_hash);
}
}
