// Included after ORBIT's overlay in the sole compiled native root. CLASH13M keeps its own fixed pools), the lock break
// observer, the third-person ribbon gain, and the CLASH13M frame / boundary / configure calls.
#include "sabervfx_policy_SABERVFX01_v002.h"
#include "score13l_policy_v001.h"
#include "saberspray_policy_SABERBODY13M_v001.h"
namespace sabervfx03b {
void clear_transient();
void draw(const kja_fpmuzzle::Camera&, uint64_t);
}
namespace sabervfx01 {
using V = kja_fpmuzzle::V;
using namespace kja_sabervfx;
using namespace kja_sabervfx13m;
// 13m: the spare event fields travel with a routed event.
struct Extra {
    V end{}, vel{};
    bool alt = false, wire = false;
    uint32_t owner = 0;
    unsigned hand = 0;
    uint64_t qpc = 0;
};
}
namespace clash13m {
bool route(unsigned kind, kja_fpmuzzle::V p, kja_fpmuzzle::V n, unsigned seq, const sabervfx01::Extra& x);
void peek(const kja_vfx_event& e, const kja_loadout& gear);
void clear_transient();
void frame(bool live);
void boundary();
void configure(const wchar_t* ini);
bool ribbon_fp();
}
namespace sabervfx01 {
using namespace kja_sabervfx;
using namespace kja_sabervfx13m;
struct Setting {
    bool on = true;
    float gain = 1;
};
Setting flash, sparks, hit_flash, smoke, scorch, trail, deflect, lock_flare, fan;
Setting burn{false, 1};
bool surface_layers = true;
float ribbon_tp_gain = 1; // 13m: third-person ribbon alpha gain; first person keeps the 13l ribbons
void body_burn(uint32_t, uint32_t, kja_fpmuzzle::V, uint32_t, uint32_t);
bool enabled = true;
bool hooked = false;
kja_int03_hud::Overlay previous = nullptr;
struct Burst {
    uint64_t born = 0;
    V p{}, n{};
    unsigned kind = 0, seed = 0;
};
struct Mark {
    uint64_t born = 0;
    V p{}, n{};
    kja_score13l::Anchor skin{};
};
struct Trail {
    uint64_t qpc = 0;
    uint32_t frame = 0, epoch = 0, generation = 0;
    V base[4], tip[4];
    unsigned mask = 0;
    float gate_weight = 1;
};
Burst bursts[48]{};
Mark marks[64]{};
Trail history[32]{};
unsigned burst_head = 0, mark_head = 0, head = 0, count = 0;
Rate event_rate, hit_rate, wall_rate;
uint32_t revision = 0, actor = 0, last_session = 0, last_seq = 0;
uint64_t accept_after = 0, last_event = 0, last_status = 0;
V last_point{};
unsigned received = 0, accepted = 0, limited = 0, frames = 0, ribbon_frames = 0;
bool live() {
    return enabled && control.active && control.requested && input02_active && input02_drawn &&
           control.combat_mode == KJA_COMBAT_ACTION && output.player_owner == KJA_OWNER_JA && party01_valid &&
           !host.paused && !host.gui && !kja_script_blocked(&output) && kja_valid_loadout(&polled_equipment);
}
bool pose_allowed() {
    return live() && !kja_throw::yielding() && trail.on && trail.gain > 0;
}
uint64_t ms() {
    return GetTickCount64();
}
V unit(V v) {
    const double l = kja_fpmuzzle::length(v);
    return l > .001 ? v * (1 / l) : V{0, 0, 1};
}
V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
void vertex(V v) {
    glVertex3d(v.x, v.y, v.z);
}
void clear() {
    for (auto& b : bursts) b = {};
    for (auto& m : marks) m = {};
    head = count = 0;
    kja_sabervfx_pose::sample = {};
    accept_after = kja::now();
    sabervfx03d::clear(accept_after);
    sabervfx02::clear(accept_after);
    sabervfx03b::clear_transient();
    sabervfx03c::clear();
    last_event = 0;
    last_session = last_seq = 0;
    clash13m::clear_transient(); // 13m: transient pools only; scorch lines and ignite flares keep their own boundary
    // An inactive render also retires feel state. SABERVFX01 master-off alone must not disable the independent camera
    // comfort feature.
    if (host.paused || host.gui || !control.active || !control.requested || output.player_owner != KJA_OWNER_JA)
        sabervfx03::clear(accept_after);
}
void add(unsigned kind, V p, V n, unsigned seed, const Extra& x = Extra{}) {
    if (!live() || !kja_fpmuzzle::finite(p) || !kja_fpmuzzle::finite(n)) return;
    // 13m: a lock tick is one report per locked pair.
    if (kind == lock_tick) {
        clash13m::route(kind, p, n, seed, x);
        return;
    }
    const auto now = ms();
    // WP reports the same intersection from both blade owners. Also coalesce a projectile DEFLECT at that intersection;
    // retain existing native/audio owners.
    if (kind != hit && kind != wall && last_event && now >= last_event && now - last_event < 50 &&
        kja_fpmuzzle::length(p - last_point) < .15)
        return;
    // 13m: CLASH13M takes clash / lock / wall / bolt here, after the merge and before the 32/s limiter.
    if (kind != hit && clash13m::route(kind, p, n, seed, x)) {
        ++received;
        last_event = now;
        last_point = p;
        return;
    }
    Rate& rate = kind == hit ? hit_rate : kind == wall ? wall_rate : event_rate;
    if (!rate.take(now, kind == wall ? 20 : 32)) {
        ++limited;
        return;
    }
    bursts[burst_head++ % 48] = {now, p, unit(n), kind, seed};
    ++received;
    if (kind != hit) {
        last_event = now;
        last_point = p;
    }
    if (kind == wall && scorch.on && scorch.gain > 0) marks[mark_head++ % 64] = {now, p, unit(n)};
    log("SABERVFX01 event kind=%u seq=%u point=(%.3f,%.3f,%.3f) owner=%s", kind, seed, p.x, p.y, p.z,
        kind == hit ? "K2_accepted" : "JA_presentation");
}
bool event(const kja_vfx_event& e, const kja_loadout& gear) {
    clash13m::peek(e, gear); // 13m: observes a SABERVFX03 lock_break word; never consumes or alters it
    if (sabervfx03::event(e, gear)) return true;
    if (sabervfx03d::event(e, gear)) return true;
    if (sabervfx02::event(e, gear)) return true;
    if (e.qpc <= accept_after) return tagged13m(e.reserved2);
    if (e.kind == KJA_VFX_DEFLECT) {
        if (deflect.on && deflect.gain > 0) {
            Extra x{};
            x.vel = kja_fpmuzzle::vec(e.velocity);
            x.wire = true;
            x.owner = e.owner;
            x.qpc = e.qpc;
            add(bolt, kja_fpmuzzle::vec(e.position), {0, 0, 1}, e.sequence, x);
        }
        return false;
    }
    if (!tagged13m(e.reserved2)) return false;
    // Always consume our tag: a disabled effect must not become FP attack input.
    if (!kja_cb::fresh(e.qpc, kja::now(), kja::frequency())) return true;
    kja_loadout source = gear;
    uintptr_t cc = 0;
    if (e.owner != gear.player_id && (!vfx01.npc_source || !vfx01.npc_source(e.owner, e.revision, source, cc)))
        return true;
    const auto& w = (e.flags & KJA_VFX_LEFT) ? source.left : source.right;
    if (e.kind == KJA_VFX_SWING && e.owner == source.player_id && e.revision == source.revision &&
        e.item_id == w.object_id && e.base_item == w.base_item && e.weapon_class == w.weapon_class &&
        kja_vfx_saber(w.weapon_class)) {
        Extra x{};
        x.end = kja_fpmuzzle::vec(e.endpoint);
        x.vel = kja_fpmuzzle::vec(e.velocity);
        x.alt = (e.flags & KJA_VFX_ALT) != 0;
        x.wire = true;
        x.owner = e.owner;
        x.hand = (e.flags & KJA_VFX_LEFT) ? 1u : 0u;
        x.qpc = e.qpc;
        add(e.reserved2 & 255u, kja_fpmuzzle::vec(e.position), kja_fpmuzzle::vec(e.normal), e.sequence, x);
    }
    return true;
}
void verdict(uint32_t session, uint32_t seq, kja_vec3 p, unsigned result, int damage, bool killed, uint32_t source,
             unsigned hand, uint32_t target) {
    if (!live() || (session == last_session && seq == last_seq)) return;
    last_session = session;
    last_seq = seq;
    ++accepted;
    const auto before = received;
    add(hit, kja_fpmuzzle::vec(p), {0, 0, 1}, seq);
    if (received != before) body_burn(session, seq, kja_fpmuzzle::vec(p), source, target);
    unsigned color = 0;
    if (sabervfx03d::source_color(source, hand, color)) sabervfx03d::flash(kja_fpmuzzle::vec(p), color, "hit", seq);
    log("SABERVFX01 accepted session=%u seq=%u result=%u dmg=%d killed=%d slice_owner=SLICE01", session, seq, result,
        damage, int(killed));
}
void disc(V p, V a, V b, double radius, float red, float green, float blue, float alpha) {
    if (radius <= 0 || alpha <= 0) return;
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(red, green, blue, alpha);
    vertex(p);
    glColor4f(red, green, blue, 0);
    for (int i = 0; i <= 12; ++i) {
        const double x = i * 6.283185307179586 / 12;
        vertex(p + a * (radius * std::cos(x)) + b * (radius * std::sin(x)));
    }
    glEnd();
}
#include "score13l_body_v003.inl"
void draw_bursts(const kja_fpmuzzle::Camera& cam, uint64_t now) {
    const V right = unit(cross(cam.forward, {0, 0, 1})), up = unit(cross(right, cam.forward));
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (auto& b : bursts) {
        if (!b.born) continue;
        const double age = (now - b.born) * .001;
        if (age > 1.6) {
            b = {};
            continue;
        }
        const bool body = b.kind == hit, blocked = b.kind == bolt, locked = b.kind == lock;
        const auto f = body ? hit_flash : blocked ? deflect : locked ? lock_flare : flash;
        if (f.on && age < .15)
            disc(b.p, right, up,
                 (locked ? .32
                  : body ? .18
                         : .26) *
                     f.gain,
                 1, .75f, .35f, float((1 - age / .15) * .85));
        // SLICE already owns body sparks. This layer supplies its brief core/smoke.
        if (!body && sparks.on && sparks.gain > 0 && age < .55) {
            glLineWidth(1.5f);
            glBegin(GL_LINES);
            for (unsigned i = 0; i < 12; ++i) {
                const double angle = (i * 2.399963229728653) + double(b.seed % 97);
                const V d = unit(V{std::cos(angle), std::sin(angle), .15 + double((i * 7) % 11) / 10});
                const V tip = b.p + d * (age * (1.2 + double(i % 4) * .5));
                const V gravity{0, 0, -2.2 * age * age};
                glColor4f(1, .75f, .28f, float((1 - age / .55) * std::min(2.f, sparks.gain)));
                vertex(tip + gravity);
                glColor4f(1, .3f, .03f, 0);
                vertex(tip + gravity - d * .12);
            }
            glEnd();
        }
        if ((body || (surface_layers && b.kind == wall)) && smoke.on && smoke.gain > 0) {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            for (int i = 0; i < 3; ++i) {
                const double t = age - i * .06;
                if (t < 0) continue;
                disc(b.p + V{.02 * i, 0, t * .24}, right, up, .035 + t * .13, .35f, .32f, .29f,
                     float(std::max(0., 1 - t / 1.6) * .17 * smoke.gain));
            }
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        }
    }
}
void draw_marks(uint64_t now) {
    for (auto& m : marks) {
        if (!m.born) continue;
        const bool skin = m.skin.target != 0;
        const auto effect = skin ? burn : scorch;
        const double life = skin ? 1.6 : 4.;
        if (!effect.on || effect.gain <= 0) {
            m = {};
            continue;
        }
        if (now < m.born) {
            m = {};
            continue;
        }
        const double age = (now - m.born) * .001;
        if (age >= life || (skin && !body_position(m))) {
            m = {};
            continue;
        }
        const V a = unit(cross(m.n, std::fabs(m.n.z) > .8 ? V{1, 0, 0} : V{0, 0, 1})), b = cross(m.n, a),
                p = m.p + m.n * .008;
        const double radius = skin ? .045 : .085;
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        disc(p, a, b, radius, .035f, .025f, .02f, kja_score13l::dark(age, life) * std::min(1.f, effect.gain) * .8f);
        const float heat = surface_layers ? kja_score13l::hot(age) : float(std::max(0., 1 - age / .65));
        if (heat > 0) {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            disc(p + m.n * .001, a, b, radius * 1.18, 1, .24f, .015f, heat * .7f * effect.gain);
            if (surface_layers)
                disc(p + m.n * .002, a, b, radius * .33, 1, .95f, .7f, kja_score13l::core(age) * effect.gain);
        }
    }
}
void ribbons(uint64_t now) {
    const auto s = kja_sabervfx_pose::sample;
    const auto qpc = kja::now(), freq = kja::frequency();
    if (kja_throw::yielding() || !trail.on || trail.gain <= 0 || !pose_stream.ready || !pose_stream.lease.owned ||
        pose_stream.faulted || pose_stream.packet.torso_anim == 909 || !s.qpc || s.qpc > qpc || !freq ||
        (qpc - s.qpc) * 1000 / freq > 100 || s.frame != pose_stream.packet.frame ||
        s.epoch != pose_stream.packet.ownership_epoch || s.generation != pose_stream.packet.entity_generation) {
        head = count = 0;
        return;
    }
    const bool duel = kja_duelfx02_pose::presenting && kja_duelfx02_pose::presenting(polled_equipment.player_id);
    const bool gated = sabervfx02::gating() && !duel;
    const auto& gate = sabervfx02::state;
    if (gated && (!gate.fresh(qpc, freq) || !gate.start || gate.word & kja_sabervfx02::flight_bit ||
                  sabervfx02::trail_gate.gain <= 0)) {
        head = count = 0;
        return;
    }
    if (gated && count && history[(head + 32 - count) % 32].qpc < gate.start) {
        head = count = 0;
    }
    if (actor != polled_equipment.player_id || revision != polled_equipment.revision) {
        head = count = 0;
        actor = polled_equipment.player_id;
        revision = polled_equipment.revision;
    }
    if ((!gated || gate.append(s.qpc, qpc, freq)) && (!count || history[(head + 31) % 32].frame != s.frame)) {
        Trail f{};
        f.gate_weight = gated ? float(gate.weight(s.qpc, qpc, freq)) : 1;
        f.qpc = s.qpc;
        f.frame = s.frame;
        f.epoch = s.epoch;
        f.generation = s.generation;
        for (unsigned blade = 0; blade < 4; ++blade) {
            const unsigned side = blade / 2;
            const auto& w = side ? polled_equipment.left : polled_equipment.right;
            const bool is_staff = w.weapon_class == KJA_W_STAFF;
            const double length = s.length[blade] > 0 ? s.length[blade] : w.blade_length_mm * .001;
            if ((gated && !(kja_sabervfx02::blades(gate.word) & (1u << blade))) || !(s.mask & (1u << blade)) ||
                !(w.weapon_class == KJA_W_SABER || w.weapon_class == KJA_W_SHORT ||
                  (is_staff && sabervfx03c::staff_enabled())) ||
                length <= 0 || length > 2)
                continue;
            const auto& t = s.world[blade];
            const auto d = kja_pose::rotate(t, {0, 0, 1});
            f.base[blade] = {t.p.x, t.p.y, t.p.z};
            f.tip[blade] = f.base[blade] + V{d.x, d.y, d.z} * length;
            f.mask |= 1u << blade;
        }
        if (count) {
            const auto& old = history[(head + 31) % 32];
            if (old.epoch != f.epoch || old.generation != f.generation || f.qpc <= old.qpc ||
                double(f.qpc - old.qpc) / freq > .1)
                head = count = 0;
            for (unsigned b = 0; b < 4; ++b)
                if ((f.mask & old.mask & (1u << b)) && kja_fpmuzzle::length(f.base[b] - old.base[b]) > 2.)
                    head = count = 0;
        }
        history[head] = f;
        head = (head + 1) % 32;
        if (count < 32) ++count;
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    // 13m: the third-person gain multiplies only when it is not 1.
    const float tp = (ribbon_tp_gain != 1.f && !clash13m::ribbon_fp()) ? ribbon_tp_gain : 1.f;
    for (unsigned i = 1; i < count; ++i) {
        const auto& a = history[(head + 32 - count + i - 1) % 32];
        const auto& b = history[(head + 32 - count + i) % 32];
        const double age = double(qpc - a.qpc) * 1000 / freq, dt = double(b.qpc - a.qpc) / freq;
        if (dt <= 0 || dt > .1) continue;
        for (unsigned side = 0; side < 4; ++side) {
            if (!(a.mask & b.mask & (1u << side))) continue;
            const double speed = kja_fpmuzzle::length(b.tip[side] - a.tip[side]) / dt;
            const double end_fade =
                gated && !(gate.word & kja_sabervfx02::action_bit) ? gate.weight(b.qpc, qpc, freq) : 1.;
            const auto& w = (side / 2) ? polled_equipment.left : polled_equipment.right;
            const double gain = (gated ? sabervfx02::trail_gate.gain : 1.) *
                                (w.weapon_class == KJA_W_STAFF ? sabervfx03c::staff_opacity() : 1.);
            float alpha = float(std::min(.8, trail_alpha(age, 120, speed, trail.gain) *
                                                 std::min(a.gate_weight, b.gate_weight) * end_fade * gain));
            if (tp != 1.f) alpha *= tp;
            if (alpha <= 0) continue;
            glBegin(GL_QUADS);
            orbit01::color(side / 2, alpha * .15f);
            vertex(a.base[side]);
            vertex(b.base[side]);
            orbit01::color(side / 2, alpha);
            vertex(b.tip[side]);
            vertex(a.tip[side]);
            glEnd();
            ++ribbon_frames;
        }
    }
    (void)now;
}
void overlay(uintptr_t mi, float dt) {
    if (previous) previous(mi, dt);
    if (GetCurrentThreadId() != game_thread) return;
    if (!live()) {
        clear();
        return;
    }
    if (!wglGetCurrentContext()) return;
    const auto now = ms();
    GLint vp[4]{};
    glGetIntegerv(GL_VIEWPORT, vp);
    kja_fpmuzzle::Camera cam{};
    if (!gunworld01::camera(vp[2], vp[3], cam)) return;
    GLint mode = GL_MODELVIEW;
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadMatrixd(cam.clip.m);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    draw_marks(now);
    draw_bursts(cam, now);
    sabervfx03d::draw(cam, now);
    sabervfx03c::render_paid(cam);
    ribbons(now);
    sabervfx03c::render(now, cam);
    sabervfx03b::draw(cam, now);
    sabervfx03::draw(cam);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(mode);
    glPopAttrib();
    ++frames;
    if (!last_status || now - last_status >= 5000) {
        last_status = now;
        log("SABERVFX01 status accepted=%u events=%u limited=%u frames=%u ribbon_quads=%u caps=32_hit+32_contact+20_wall_per_s pools=48+64+32",
            accepted, received, limited, frames, ribbon_frames);
    }
}
Setting setting(const wchar_t* ini, const wchar_t* key, const wchar_t* gain) {
    Setting s{};
    s.on = GetPrivateProfileIntW(L"kja", key, 1, ini) != 0;
    wchar_t text[48]{};
    GetPrivateProfileStringW(L"kja", gain, L"1", text, 48, ini);
    const double v = wcstod(text, nullptr);
    s.gain = std::isfinite(v) ? float(std::clamp(v, 0., 2.)) : 0;
    return s;
}
}
void sabervfx01_boundary() {
    using namespace sabervfx01;
    static bool was_live = false;
    static uint32_t owner = 0, area = 0, rev = 0, epoch = 0;
    const bool on = live();
    const auto& s = combat_stream.state;
    clash13m::frame(on); // 13m: ignite edges + pose cache, BEFORE the clear below can reset the pose sample
    if (!on || !was_live || owner != polled_equipment.player_id || area != s.area_id ||
        rev != polled_equipment.revision || epoch != s.host_epoch)
        clear();
    was_live = on;
    owner = polled_equipment.player_id;
    area = s.area_id;
    rev = polled_equipment.revision;
    epoch = s.host_epoch;
    clash13m::boundary(); // 13m: persistent pools follow only area / host epoch / VFX session
    vfx01.saber_flags = on ? (0x20000000u | (sabervfx02::gating() ? kja_sabervfx02::request_flag : 0u) |
                              ((sabervfx03d::light || sabervfx03d::grains) ? kja_sabervfx03d::request_flag : 0u) |
                              ((sabervfx03d::grains && sabervfx03d::grain_gain > 0) ? kja_sabervfx03d::grain_flag : 0u))
                           : 0;
}
void sabervfx01_configure(const wchar_t* ini) {
    using namespace sabervfx01;
    enabled = GetPrivateProfileIntW(L"kja", L"sabervfx01", 1, ini) != 0;
    surface_layers = GetPrivateProfileIntW(L"kja", L"score13l_surface_layers", 1, ini) != 0;
    burn = setting(ini, L"sabervfx_skin_burn", L"sabervfx_skin_burn_gain");
    burn.on = GetPrivateProfileIntW(L"kja", L"sabervfx_skin_burn", 0, ini) !=
              0; // retain deferred gate until renderer qualification
    log("SCORE13L config layers=%d body_burn=%d/%.2f burn_route=accepted_native_triangle mark_pool=64 cooling_ms=1200",
        int(surface_layers), int(burn.on), burn.gain);
    flash = setting(ini, L"sabervfx_clash_flash", L"sabervfx_clash_flash_gain");
    sparks = setting(ini, L"sabervfx_clash_sparks", L"sabervfx_clash_sparks_gain");
    hit_flash = setting(ini, L"sabervfx_hit_flash", L"sabervfx_hit_flash_gain");
    smoke = setting(ini, L"sabervfx_hit_smoke", L"sabervfx_hit_smoke_gain");
    scorch = setting(ini, L"sabervfx_wall_scorch", L"sabervfx_wall_scorch_gain");
    trail = setting(ini, L"sabervfx_trail", L"sabervfx_trail_gain");
    deflect = setting(ini, L"sabervfx_deflect", L"sabervfx_deflect_gain");
    lock_flare = setting(ini, L"sabervfx_lock_flare", L"sabervfx_lock_flare_gain");
    fan = setting(ini, L"sabervfx_fan", L"sabervfx_fan_gain");
    {
        wchar_t text[48]{};
        GetPrivateProfileStringW(L"kja", L"sabervfx01_ribbon_tp_gain", L"0.65", text, 48, ini);
        const double v = wcstod(text, nullptr);
        ribbon_tp_gain = std::isfinite(v) ? float(std::clamp(v, 0., 2.)) : 1.f;
    }
    orbit01::presentation_enabled = !enabled || fan.on;
    orbit01::presentation_gain = enabled ? fan.gain : 1;
    kja_sabervfx_pose::allowed = pose_allowed;
    combat_stream.saber_feedback = verdict;
    vfx01.saber_event = event;
    vfx01.saber_clear = clear;
    vfx01.saber_flags = enabled ? 0x20000000u : 0;
    combat_stream.droid_impact50 = [](uint32_t target) {
        char model[33]{};
        return kja_dismdroid_native::model_seh(target, model) && kja_saberbody13m::droid_model(model);
    };
    if (!hooked) {
        previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = overlay;
        hooked = true;
    }
    log("SABERVFX01 config v001 enabled=%d clash_flash=%d/%.2f clash_sparks=%d/%.2f hit_flash=%d/%.2f hit_smoke=%d/%.2f wall_scorch=%d/%.2f trail=%d/%.2f deflect=%d/%.2f lock_flare=%d/%.2f fan=%d/%.2f deferred=dynamic_light,pitch,hit_pause skin_burn_owner=SCORE13L throw_trail_owner=SABERVFX03C camera_kick_owner=SABERVFX03 limb_glow_owner=SABERVFX03 core_glow=stock audio=JA+SLICE01",
        int(enabled), int(flash.on), flash.gain, int(sparks.on), sparks.gain, int(hit_flash.on), hit_flash.gain,
        int(smoke.on), smoke.gain, int(scorch.on), scorch.gain, int(trail.on), trail.gain, int(deflect.on),
        deflect.gain, int(lock_flare.on), lock_flare.gain, int(fan.on), fan.gain);
    log("SABERVFX01 config v002 ribbon_tp_gain=%.2f ribbon_fp=13l lock_tick_kind=6 route=clash13m_after_merge",
        ribbon_tp_gain);
    clash13m::configure(ini); // 13m: after the SABERVFX01 settings it inherits; its overlay chains after this one
}
