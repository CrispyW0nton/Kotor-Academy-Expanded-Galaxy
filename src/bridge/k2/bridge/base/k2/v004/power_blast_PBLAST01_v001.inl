// PBLAST01 source only. Included after gunplay01/gunworld01 declarations. K2 presentation only: accepted VFX events
// never create attacks or damage.
namespace pblast01 {
using V = kja_fpmuzzle::V;
bool enabled = false, light_enabled = false;
struct Shot {
    uint32_t id = 0, epoch = 0, owner = 0, revision = 0, item = 0, level = 0;
    uint64_t tail_born = 0;
};
struct Burst {
    bool active = false, impact = false;
    V at{}, normal{};
    uint64_t born = 0;
    unsigned level = 0;
};
Shot shots[64]{};
Burst bursts[32]{};
unsigned burst_cursor = 0;
unsigned releases = 0, impacts = 0, lights = 0, light_failures = 0, charge_frames = 0, bolt_frames = 0,
         burst_frames = 0;
uint64_t next_log = 0;
void clear() {
    for (auto& s : shots) s = {};
    for (auto& b : bursts) b = {};
}
bool power(const kja_vfx_event& e) {
    return (e.reserved2 & 0xfff0000fu) == 0xf1a00003u && ((e.reserved2 >> 4) & 15u) >= 3u &&
           ((e.reserved2 >> 4) & 15u) <= 5u && (e.flags & KJA_VFX_HITSCAN) == 0;
}
Shot* find(uint32_t id) {
    for (auto& s : shots)
        if (s.id == id) return &s;
    return nullptr;
}
void burst(V at, V normal, unsigned level, bool impact) {
    bursts[burst_cursor++ % 32] = {true, impact, at, normal, GetTickCount64(), level};
}
void observe(const kja_vfx_event& e, const kja_vec3& origin) {
    if (!enabled) return;
    auto s = find(e.projectile);
    if (e.kind == KJA_VFX_FIRE) {
        if (s || !power(e) || e.owner != polled_equipment.player_id || e.revision != polled_equipment.revision) return;
        const auto& w = (e.flags & KJA_VFX_LEFT) ? polled_equipment.left : polled_equipment.right;
        if (e.item_id != w.object_id || e.base_item != w.base_item) return;
        for (auto& slot : shots)
            if (!slot.id) {
                s = &slot;
                break;
            }
        if (!s) return;
        *s = {e.projectile, e.epoch, e.owner, e.revision, e.item_id, (e.reserved2 >> 4) & 15u, kja_vfx::clock()};
        burst(kja_fpmuzzle::vec(origin), {}, s->level, false);
        ++releases;
        if (releases <= 12)
            log("PBLAST01 release projectile=%u level=%u muzzle=(%.3f,%.3f,%.3f) viewmodel=%d", e.projectile, s->level,
                origin.x, origin.y, origin.z, int(!strcmp(fpr_vm_stage_last, "presenting")));
        return;
    }
    if (!s || s->epoch != e.epoch || s->owner != e.owner || s->revision != e.revision || s->item != e.item_id) return;
    if (e.kind == KJA_VFX_DEFLECT) {
        s->tail_born = kja_vfx::clock();
        return;
    }
    if (e.kind == KJA_VFX_IMPACT) {
        V normal{};
        kja_charge_gl::unit(kja_fpmuzzle::vec(e.normal), normal);
        const V at = kja_fpmuzzle::vec(e.position) + normal * .035;
        burst(at, normal, s->level, true);
        ++impacts;
        if (light_enabled) {
            // Own tiny light-only model; native timed ownership expires it even if presentation stops. No stock/global
            // model is modified.
            const bool ok = kja_vfx_native::make("kpb1_hit", kja_fpmuzzle::native(at), {}, 1, 160) != 0;
            lights += ok ? 1u : 0u;
            light_failures += ok ? 0u : 1u;
        }
        if (impacts <= 12)
            log("PBLAST01 impact projectile=%u level=%u light_enabled=%d lights=%u light_failures=%u", e.projectile,
                s->level, int(light_enabled), lights, light_failures);
        *s = {};
    } else if (e.kind == KJA_VFX_END)
        *s = {};
}
// Camera-plane axes give the charge sparks a readable silhouette in either view.
bool axes(const kja_fpmuzzle::Camera& c, V at, V& right, V& up) {
    V forward{};
    if (!kja_charge_gl::unit(c.eye - at, forward)) return false;
    if (!kja_charge_gl::unit(kja_charge_gl::cross(forward, {0, 0, 1}), right) &&
        !kja_charge_gl::unit(kja_charge_gl::cross(forward, {0, 1, 0}), right))
        return false;
    return kja_charge_gl::unit(kja_charge_gl::cross(right, forward), up);
}
void charge(kja_charge_gl::Textures& gl, const kja_fpmuzzle::Camera& c, V at, unsigned elapsed) {
    const double t = std::min(1., double(elapsed) / 1000.), smooth = t * t * (3. - 2. * t),
                 radius = .045 + .12 * smooth;
    gl.sprite(c, at, radius * 1.35, float(.35 + .35 * t));
    gl.sprite(c, at, radius, float(.65 + .3 * t));
    gl.sprite(c, at, .018 + .032 * t, 1.f);
    V right{}, up{};
    if (axes(c, at, right, up))
        for (unsigned i = 0, n = 4u + unsigned(8 * t); i < n; ++i) {
            const double angle = 6.283185307179586 * double(i) / n + double(elapsed) * .006;
            const V radial = right * std::cos(angle) + up * std::sin(angle);
            const double phase = double((elapsed + i * 23u) % 160u) / 160.;
            const V tip = at + radial * (radius * (.9 + .75 * phase));
            gl.beam(c, at + radial * (radius * .5), tip, .006 + .008 * t, float((1. - phase) * (.5 + .45 * t)));
        }
    ++charge_frames;
}
bool visible(uint64_t now) {
    for (auto& b : bursts)
        if (b.active) {
            const unsigned life = b.impact ? 220u : 100u;
            if (now < b.born || now - b.born >= life)
                b = {};
            else
                return true;
        }
    for (auto& s : shots)
        if (s.id) {
            const auto v = vfx01.find(s.id);
            if (v && !v->ended && !v->fp_pending) return true;
            s = {};
        }
    return false;
}
void draw(kja_charge_gl::Textures& gl, const kja_fpmuzzle::Camera& c, uint64_t now) {
    LARGE_INTEGER freq{};
    QueryPerformanceFrequency(&freq);
    if (freq.QuadPart <= 0) return;
    const uint64_t qpc = kja_vfx::clock();
    for (auto& s : shots)
        if (s.id) {
            const auto v = vfx01.find(s.id);
            if (!v || v->ended) {
                s = {};
                continue;
            }
            if (v->fp_pending) continue;
            if (qpc < v->qpc || qpc < s.tail_born) continue;
            const double age = double(qpc - v->qpc) / double(freq.QuadPart);
            if (age > .2) {
                s = {};
                continue;
            }
            const V velocity = kja_fpmuzzle::vec(v->velocity),
                    at = kja_fpmuzzle::vec(v->pos) + velocity * std::min(age, .1);
            V direction{};
            const double width = .08 + .01 * double(s.level - 3u);
            if (kja_charge_gl::unit(velocity, direction)) {
                // JA FX_BryarAltProjectileThink shortens the first 75 ms of tail.
                const double ramp = std::min(1., double(qpc - s.tail_born) / double(freq.QuadPart) / .075);
                const double tail = (.45 + .10 * double(s.level - 3u)) * ramp;
                if (tail > .005) {
                    gl.beam(c, at - direction * tail, at, width, .9f);
                    gl.beam(c, at - direction * (tail * .6), at, width * .45, 1.f);
                }
            }
            gl.sprite(c, at, width * .7, .95f);
            ++bolt_frames;
        }
    for (auto& b : bursts)
        if (b.active) {
            const double life = b.impact ? 220. : 100.;
            if (now < b.born || double(now - b.born) >= life) {
                b = {};
                continue;
            }
            const double t = double(now - b.born) / life;
            const float alpha = float((1. - t) * (1. - t));
            const double radius = b.impact ? (.10 + .25 * t) : (.12 + .10 * t);
            gl.sprite(c, b.at, radius, alpha);
            gl.sprite(c, b.at, radius * .38, std::min(1.f, alpha * 1.6f));
            V right{}, up{};
            if (axes(c, b.at, right, up))
                for (unsigned i = 0, n = b.impact ? 12u : 6u; i < n; ++i) {
                    const double angle = 6.283185307179586 * double(i) / n + double(b.level) * .37;
                    const V radial = right * std::cos(angle) + up * std::sin(angle);
                    const V out = radial * (radius * (1. + 1.5 * t)) + b.normal * (b.impact ? .15 * t : 0.);
                    gl.beam(c, b.at + out * .55, b.at + out, .008, alpha);
                }
            ++burst_frames;
        }
    if (now >= next_log) {
        next_log = now + 5000;
        log("PBLAST01 status charge_frames=%u releases=%u bolt_frames=%u impacts=%u burst_frames=%u lights=%u light_failures=%u",
            charge_frames, releases, bolt_frames, impacts, burst_frames, lights, light_failures);
    }
}
} // namespace pblast01
void pblast01_configure(bool enabled, bool light) {
    pblast01::enabled = enabled && gunplay01::enabled && gunplay01::resources_admitted;
    pblast01::light_enabled = light;
    pblast01::clear();
    vfx01.power_event = pblast01::observe;
    vfx01.power_clear = pblast01::clear;
}
