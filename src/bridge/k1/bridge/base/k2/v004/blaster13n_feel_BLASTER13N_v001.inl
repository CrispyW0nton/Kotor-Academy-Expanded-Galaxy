// Included by the root right after kja_charge_bridge_GUNPLAY01_v002.inl (uses gunworld01::camera and the HUD02 overlay
// chain). Presentation only; K2 keeps every attack roll, damage number, save, deflection and the fire cadence.
//  1. A MISS reads as a miss. 13m: 427 player shots, 24 K2 rolls, 4 hits (bonus -5/-9 vs defence 12/14 = natural 20
//     only). A bolt that touches a creature ends with VFX01 END (JA g_missile.cpp:516-518), which shows nothing: a K2
//     hit then gets K2's own 4024 + impact sound + damage, a K2 miss only a floating MISS - the bolt silently vanished
//     into the body. Now an END inside a creature capsule waits (at most [kja] blaster13n_hold_ms) for that contact's
//     K2 verdict and presents it: hit / crit -> a JKA hit flash, glowing chunks, sparks and smoke on top of K2's own
//     impact; miss (rolled miss, TEMPO01 defended, MESHCOLL01 triangle miss) -> the same K2 bolt model carries on past
//     the body, or dives into the floor beside the feet with K2's 4024 + impact sound + a JKA scorch; K2 deflection
//     (8/9) -> a ricochet bolt (FX01 plays K2's 4023). No verdict in time -> nothing extra (bridge 071).
//  2. JKA particle layers drawn by the bridge from the player's own JKA install (blaster13n_assets_BLASTER13N_v001.h):
//     muzzle burst (effects/blaster/muzzle_flash.efx: side flash line, front flash, glow instead of the efx light) in
//     third person only (first person keeps its own flash), a glow line + head on every K2 bolt
//     (effects/blaster/shot.efx), wall impacts with sparks / scorch / smoke (wall_impact.efx, sparks.efx), flesh
//     impacts (flesh_impact.efx). Every layer takes the colour family of the K2 bolt model K2 spawned (red / blue ion /
//     white disruptor / sonic / green bowcaster), so each weapon keeps its own native bolt and colour.
// Switches ([kja] of kja_bridge.ini, all default on unless noted): blaster13n (master), blaster13n_muzzle,
// blaster13n_glow, blaster13n_impacts, blaster13n_misses, blaster13n_incoming (NPC bolts on the player),
// blaster13n_deflects, blaster13n_viewmodel_draw (default 0), blaster13n_hold_ms 120, blaster13n_splash_pct 40,
// blaster13n_flypast_ms 320.
// blaster13n_scorch_ms 4000, blaster13n_muzzle_pct / _glow_pct / _impact_pct 100, blaster13n_tint_red|blue|white|sonic|green.
#include "blaster13n_policy_BLASTER13N_v001.h"
#include "blastfeel02_policy_v002.h"
#include "shield_native_SHIELD01_v002.h"
#include "dism_droid_native_DISMDROID01_v001.h"
#include "blaster13n_assets_BLASTER13N_v001.h"
#include "blastfx13o_scorch_BLASTFX13O_v001.h" // Alpha-correct scorch (no black squares) + card guard
extern bool fpv01_render;
#include "jet236_stock_textures.h"
namespace blaster13n {
namespace bp = kja_blaster13n;
namespace ba = kja_blaster13n_assets;
bp::Config cfg;
bp::Ledger ledger;
bool hooked = false, faulted = false, draw_faulted = false;
kja_int03_hud::Overlay previous = nullptr;
double sim = 0;
uint64_t last_q = 0, last_log_ms = 0;
uint32_t epoch = 0;
inline uint64_t sim_ms() {
    return uint64_t(sim * 1000.);
}
inline double qfreq() {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return double(f.QuadPart);
}
struct Counters {
    unsigned fired = 0, muzzle = 0, ends = 0, held = 0, verdicts = 0, hit = 0, crit = 0, flypast = 0, splash = 0,
             deflect = 0, timeout = 0, wall = 0, fx = 0, dropped = 0, draws = 0, glows = 0, camera_refused = 0,
             make_failed = 0;
} n, n_logged;
bool first_path[8]{};
inline void first(unsigned path, const char* name, uint32_t owner, uint32_t target, int result, bp::Bolt bolt) {
    if (path >= 8 || first_path[path]) return;
    first_path[path] = true;
    log("BLASTER13N path=%s owner=%08x target=%08x k2_result=%d bolt=%s (first this session)", name, owner, target,
        result, bp::bolt_name(bolt));
}
// Shot registry: the K2 bolt model of each live projectile (VFX01 FIRE), for the tint and the fly-past model.
struct Shot {
    uint32_t projectile = 0;
    bp::Bolt bolt = bp::Bolt::Unknown;
    char model[17]{};
    uint32_t owner = 0, weapon = 0;
    kja_blastfeel02::Mode mode = kja_blastfeel02::Mode::Other;
};
Shot shots[64]{};
unsigned shot_next = 0;
inline const Shot* shot(uint32_t projectile) {
    for (const auto& s : shots)
        if (s.projectile && s.projectile == projectile) return &s;
    return nullptr;
}
// END events inside a creature capsule, waiting for their K2 verdict.
struct Held {
    bool used = false;
    kja_vfx_event e{};
    kja_vfx_ammo a{};
    bp::V3 vel{};
    uint64_t since = 0, visualSession = 0;
};
Held held[16]{};
// Fly-past / splash / ricochet bolts: a native K2 bolt model moved each frame with the same native calls VFX01 uses.
struct Fly {
    bool used = false;
    uint32_t native = 0;
    bp::V3 from{}, vel{};
    double born = 0, life = 0;
    bp::Bolt bolt = bp::Bolt::Unknown;
    bool splash = false;
    bp::V3 end{};
    char impact[17]{};
};
Fly flies[16]{};
// JKA particle pool (sim-time analytic motion; drawn in the overlay).
enum Kind : unsigned char { K_SPRITE, K_BEAM, K_STREAK, K_DECAL };
enum Variant : unsigned char { V_SHAPE, V_CORE, V_PLAIN };
struct Fx {
    bool used = false;
    Kind kind = K_SPRITE;
    unsigned char tex = 0;
    Variant variant = V_SHAPE;
    bool additive = true;
    bp::V3 p{}, v{}, n{};
    double born = 0, life = 0, g = 0, s0 = 0, s1 = 0, l0 = 0, l1 = 0, a0 = 1, a1 = 0, roll = 0;
    bp::Rgb c{}, endColor{};
    bool fadeColor = false;
    signed char anchor = -1;
}; // Anchor = nozzle frame (jetAnchors)
constexpr unsigned kFx = 256, kDecals = 24;
Fx fx[kFx]{};
unsigned fx_next = 0;
inline Fx* spawn() {
    for (unsigned i = 0; i < kFx; ++i) {
        Fx& f = fx[(fx_next + i) % kFx];
        if (!f.used) {
            fx_next = (fx_next + i + 1) % kFx;
            f = Fx{};
            f.used = true;
            f.born = sim;
            ++n.fx;
            return &f;
        }
    }
    ++n.dropped;
    return nullptr;
}
std::array<Fx, 576> jetFx{};
unsigned jet_next = 0;
inline Fx* spawn_jet() {
    for (unsigned i = 0; i < jetFx.size(); ++i) {
        auto& f = jetFx[(jet_next + i) % jetFx.size()];
        if (f.used && sim - f.born <= f.life) continue;
        jet_next = (jet_next + i + 1) % jetFx.size();
        f = {};
        f.used = true;
        f.born = sim;
        return &f;
    }
    return nullptr;
}
inline Fx* spawn_decal() { // at most kDecals scorch marks: the oldest one makes room
    unsigned count = 0;
    Fx* oldest = nullptr;
    for (auto& f : fx)
        if (f.used && f.kind == K_DECAL) {
            ++count;
            if (!oldest || f.born < oldest->born) oldest = &f;
        }
    if (count >= kDecals && oldest) {
        *oldest = Fx{};
        oldest->used = true;
        oldest->born = sim;
        ++n.fx;
        return oldest;
    }
    return spawn();
}
inline bp::V3 v3(const kja_vec3& a) {
    return {a.x, a.y, a.z};
}
inline kja_vec3 k3(const bp::V3& a) {
    return {float(a.x), float(a.y), float(a.z)};
}
inline bp::Rgb tint(bp::Bolt b) {
    return cfg.tint[unsigned(b) < unsigned(bp::Bolt::Count) ? unsigned(b) : unsigned(bp::Bolt::Unknown)];
}
inline bp::Rgb mixc(bp::Rgb a, bp::Rgb b, float t) {
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}
inline void feel_reset();
struct GrenadeMark {
    jetgren236::Patch patch{};
    double born = 0.;
};
std::array<GrenadeMark, 16> grenade_marks{};
unsigned grenade_mark_head = 0;

inline void clear_all() {
    grenade_marks = {};
    jetFx = {};
    feel_reset();
    for (auto& f : flies) f = Fly{};
    for (auto& h : held) h = Held{};
    for (auto& s : shots) s = Shot{};
    for (auto& f : fx) f = Fx{};
    ledger.clear();
}
// JKA layers (JKA units -> metres at 0.025 m)
inline void side_axes(bp::V3 n, bp::V3& a, bp::V3& b) {
    bp::V3 up{0, 0, 1};
    if (!bp::unit(bp::cross(n, up), a)) a = {1, 0, 0};
    bp::unit(bp::cross(n, a), b);
}
// A flame part of a jet plume keeps its place in the nozzle's own frame (x along the exhaust, y side, z up) and is
// drawn from the nozzle's place in the frame being drawn. Two nozzles an owner; a slot is reused a second after its
// owner was last seen.
struct JetAnchor {
    uint32_t owner = 0;
    bp::V3 at{}, axis{}, side{}, up{};
    double seen = -1;
};
JetAnchor jetAnchors[48]{};
inline int jet_anchor50(uint32_t owner, unsigned nozzle, bp::V3 at, bp::V3 direction) {
    bp::V3 axis{};
    if (!owner || nozzle > 1 || !bp::unit(direction, axis)) return -1;
    int slot = -1;
    for (int i = 0; i < 48; i += 2)
        if (jetAnchors[i].owner == owner) {
            slot = i;
            break;
        }
    if (slot < 0)
        for (int i = 0; i < 48; i += 2)
            if (!jetAnchors[i].owner || sim - std::max(jetAnchors[i].seen, jetAnchors[i + 1].seen) > 1.) {
                slot = i;
                break;
            }
    if (slot < 0) return -1;
    if (jetAnchors[slot].owner != owner) {
        jetAnchors[slot] = {};
        jetAnchors[slot + 1] = {};
        jetAnchors[slot].owner = jetAnchors[slot + 1].owner = owner;
    }
    auto& a = jetAnchors[slot + nozzle];
    a.at = at;
    a.axis = axis;
    side_axes(axis, a.side, a.up);
    a.seen = sim;
    return slot + int(nozzle);
}
void muzzle_burst(bp::V3 at, bp::V3 dir, bp::Bolt bolt, uint32_t weapon, uint32_t seed, kja_blastfeel02::Mode mode) {
    bp::V3 d{};
    if (!bp::unit(dir, d)) return;
    const double k = cfg.muzzle_pct / 100. * kja_blastfeel02::tuning(mode).size *
                     (weapon == KJA_W_REPEATER || weapon == KJA_W_HEAVY ? 1.25
                      : weapon == KJA_W_PISTOL                          ? .9
                                                                        : 1.);
    if (!(k > 0)) return;
    const bp::Rgb c = tint(bolt), white{1, 1, 1};
    uint32_t s = seed;
    const double life = kja_blastfeel02::flash_seconds; // efx 30 ms; >= 2 frames at 60 fps
    const double bright = bp::range(s, .9, 1.1), scale = bp::range(s, .85, 1.15) * k;
    if (Fx* f = spawn()) {
        f->kind = K_BEAM;
        f->tex = ba::T_SIDE_FLASH;
        f->variant = V_SHAPE;
        f->p = at;
        f->n = d;
        f->life = life;
        f->l0 = f->l1 = bp::range(s, .35, .45) * scale;
        f->s0 = f->s1 = bp::range(s, .10, .13) * scale;
        f->a0 = .6 * bright;
        f->a1 = .35 * bright;
        f->c = c;
    }
    if (Fx* f = spawn()) {
        f->kind = K_BEAM;
        f->tex = ba::T_SIDE_FLASH;
        f->variant = V_CORE;
        f->p = at;
        f->n = d;
        f->life = life;
        f->l0 = f->l1 = .3 * scale;
        f->s0 = f->s1 = .07 * scale;
        f->a0 = .55;
        f->a1 = .3;
        f->c = white;
    }
    const bp::V3 front = bp::add(at, bp::mul(d, .06 * scale));
    const double roll = bp::range(s, 0., 6.2831853);
    if (Fx* f = spawn()) {
        f->kind = K_SPRITE;
        f->tex = ba::T_FRONT_FLASH;
        f->variant = V_SHAPE;
        f->p = front;
        f->life = life;
        f->s0 = bp::range(s, .12, .16) * scale;
        f->s1 = f->s0 * .85;
        f->a0 = .95 * bright;
        f->a1 = .5 * bright;
        f->roll = roll;
        f->c = c;
    }
    if (Fx* f = spawn()) {
        f->kind = K_SPRITE;
        f->tex = ba::T_FRONT_FLASH;
        f->variant = V_CORE;
        f->p = front;
        f->life = life;
        f->s0 = .11 * scale;
        f->s1 = .09 * scale;
        f->a0 = .9;
        f->a1 = .45;
        f->roll = roll;
        f->c = white;
    }
    if (Fx* f = spawn()) {
        f->kind = K_SPRITE;
        f->tex = ba::T_WHITE_GLOW;
        f->variant = V_SHAPE;
        f->p = front;
        f->life = .06;
        f->s0 = f->s1 = .45 * scale;
        f->a0 = .18;
        f->a1 = 0;
        f->c = c;
    } // efx Light
    ++n.muzzle;
}
void sparks(bp::V3 at, bp::V3 normal, bp::Bolt bolt, uint32_t seed, double k, unsigned lines, unsigned tails) {
    bp::V3 nn{};
    if (!bp::unit(normal, nn)) nn = {0, 0, 1};
    bp::V3 a{}, b{};
    side_axes(nn, a, b);
    uint32_t s = seed;
    const bp::Rgb hot = mixc({1.f, .85f, .55f}, tint(bolt), .3f);
    for (unsigned i = 0; i < lines; ++i)
        if (Fx* f = spawn()) { // sparks.efx Line: origin2 12..18 forward, +-10 lateral, life 100..200
            bp::V3 d = bp::add(bp::add(bp::mul(nn, bp::range(s, 12, 18)), bp::mul(a, bp::range(s, -10, 10))),
                               bp::mul(b, bp::range(s, -10, 10)));
            bp::V3 u{};
            bp::unit(d, u);
            f->kind = K_BEAM;
            f->tex = ba::T_SPARK;
            f->variant = V_SHAPE;
            f->p = at;
            f->n = u;
            f->life = bp::range(s, .1, .2);
            f->l0 = f->l1 = bp::len(d) * .025 * .6 * k;
            f->s0 = f->s1 = bp::range(s, .012, .02) * k;
            f->a0 = bp::range(s, .25, 1.);
            f->a1 = 0;
            f->c = hot;
        }
    for (unsigned i = 0; i < tails; ++i)
        if (Fx* f = spawn()) { // sparks.efx Tail: velocity 120..250 forward, +-80 lateral, gravity -350..-450
            f->kind = K_STREAK;
            f->tex = ba::T_SPARK;
            f->variant = V_SHAPE;
            f->p = at;
            f->v = bp::mul(bp::add(bp::add(bp::mul(nn, bp::range(s, 120, 250)), bp::mul(a, bp::range(s, -80, 80))),
                                   bp::mul(b, bp::range(s, -80, 80))),
                           .025 * k);
            f->g = -bp::range(s, 350, 450) * .025;
            f->life = bp::range(s, .5, .9);
            f->l0 = bp::range(s, 4, 10) * .025 * k;
            f->l1 = bp::range(s, .1, 1) * .025 * k;
            f->s0 = f->s1 = .01 * k;
            f->a0 = 1;
            f->a1 = .2;
            f->c = hot;
        }
}
void smoke(bp::V3 at, bp::V3 normal, unsigned count, uint32_t seed, double k, double alpha) {
    bp::V3 nn{};
    if (!bp::unit(normal, nn)) nn = {0, 0, 1};
    uint32_t s = seed ^ 0x68e31da4u;
    for (unsigned i = 0; i < count; ++i)
        if (Fx* f = spawn()) {
            f->kind = K_SPRITE;
            f->tex = ba::T_SMOKE;
            f->variant = V_PLAIN;
            f->additive = false;
            f->p = bp::add(at, bp::mul(nn, .03));
            f->v = bp::add(bp::mul(nn, bp::range(s, .3, .6)), bp::V3{0, 0, bp::range(s, .1, .3)});
            f->g = bp::range(s, .8, 2.);
            f->life = bp::range(s, .6, 1.);
            f->s0 = bp::range(s, .05, .12) * k;
            f->s1 = bp::range(s, .16, .26) * k;
            f->a0 = alpha;
            f->a1 = 0;
            f->roll = bp::range(s, 0., 6.28);
            f->c = {.55f, .55f, .55f};
        }
}
void scorch(bp::V3 at, bp::V3 normal, uint32_t seed, double k) {
    bp::V3 nn{};
    if (!bp::unit(normal, nn) || !cfg.scorch_ms) return;
    uint32_t s = seed ^ 0x1b873593u;
    if (Fx* f = spawn_decal()) {
        f->kind = K_DECAL;
        f->tex = ba::T_SCORCH;
        f->variant = V_PLAIN;
        f->additive = false;
        f->p = at;
        f->n = nn;
        f->life = cfg.scorch_ms / 1000.;
        f->s0 = f->s1 = bp::range(s, 5.5, 7.) * .025 * 1.4 * k;
        f->a0 = f->a1 = .9 * kja_blastfx13o::scorch_alpha(); /* blastfx13o_scorch_alpha_pct */
        f->roll = bp::range(s, 0., 6.28);
        f->c = {1, 1, 1};
    }
}
unsigned feelbook_hit_flash_pct = 60;
void flash(bp::V3 at, bp::Bolt bolt, double radius, double life, uint32_t seed) {
    if (!feelbook_hit_flash_pct) return;
    const double gain = feelbook_hit_flash_pct / 100.;
    const bp::Rgb c = tint(bolt);
    uint32_t s = seed ^ 0x3c6ef372u;
    const double roll = bp::range(s, 0., 6.28);
    if (Fx* f = spawn()) {
        f->kind = K_SPRITE;
        f->tex = ba::T_WHITE_GLOW;
        f->variant = V_SHAPE;
        f->p = at;
        f->life = life;
        f->s0 = radius;
        f->s1 = radius * .6;
        f->a0 = .9 * gain;
        f->a1 = 0;
        f->c = c;
    }
    if (Fx* f = spawn()) {
        f->kind = K_SPRITE;
        f->tex = ba::T_FRONT_FLASH;
        f->variant = V_CORE;
        f->p = at;
        f->life = life * .8;
        f->s0 = radius * .55;
        f->s1 = radius * .35;
        f->a0 = .95 * gain;
        f->a1 = 0;
        f->roll = roll;
        f->c = {1, 1, 1};
    }
}
void wall_fx(bp::V3 at, bp::V3 normal, bp::Bolt bolt,
             uint32_t seed) { // wall_impact.efx = sparks.efx + burnmark decal (+ a little smoke)
    if (!cfg.impacts) return;
    const double k = cfg.impact_pct / 100.;
    if (!(k > 0)) return;
    flash(at, bolt, .12 * k, .05, seed);
    sparks(at, normal, bolt, seed, k, 5, 4);
    scorch(at, normal, seed, k);
    smoke(at, normal, 1, seed, k, .3);
    ++n.wall;
    if (kja_blaster13n_hook::b63_contact)
        kja_blaster13n_hook::b63_contact(kja_vec3{float(at.x), float(at.y), float(at.z)},
                                         kja_vec3{float(normal.x), float(normal.y), float(normal.z)}, 3u);
}
void hit_fx(bp::V3 at, bp::V3 normal, bp::Bolt bolt, bool crit, uint32_t seed) { // flesh_impact.efx + a hit flash
    if (!cfg.impacts) return;
    const double k = cfg.impact_pct / 100. * (crit ? 1.4 : 1.);
    if (!(k > 0)) return;
    flash(at, bolt, (crit ? .35 : .22) * k, crit ? .11 : .07, seed);
    bp::V3 nn{};
    if (!bp::unit(normal, nn)) nn = {0, 0, 1};
    bp::V3 a{}, b{};
    side_axes(nn, a, b);
    uint32_t s = seed ^ 0x85ebca6bu;
    const unsigned chunks = unsigned(bp::range(s, 8, 12.99));
    for (unsigned i = 0; i < chunks; ++i)
        if (Fx* f = spawn()) { // glowing chunks: count 8..12, vel 40..100 forward, +-48 lateral, gravity -100..-300
            f->kind = K_SPRITE;
            f->tex = ba::T_WHITE_GLOW;
            f->variant = V_SHAPE;
            f->p = at;
            f->v = bp::mul(bp::add(bp::add(bp::mul(nn, bp::range(s, 40, 100)), bp::mul(a, bp::range(s, -48, 48))),
                                   bp::mul(b, bp::range(s, -48, 48))),
                           .025);
            f->g = -bp::range(s, 100, 300) * .025;
            f->life = bp::range(s, .5, .9);
            f->s0 = bp::range(s, .3, 1.) * .025 * 1.6 * k;
            f->s1 = 0;
            f->a0 = 1;
            f->a1 = .6;
            f->c = {1.f, float(bp::range(s, .4, 1.)), float(bp::range(s, 0., .2))};
        }
    sparks(at, nn, bolt, seed, k, 4, crit ? 5 : 2);
    smoke(at, nn, crit ? 4 : 3, seed, k, .55);
}
// A melee weapon or unarmed hit on a droid showed nothing (the DROIDFX50 effect plays inside the hidden JA scene, and
// melee contacts never carried its flag). JKA droid-impact look with this file's own emitters: blue-white flash,
// sparks, smoke.
void droid_melee_fx(bp::V3 at, bool crit, uint32_t seed) {
    if (!cfg.impacts) return;
    const double k = cfg.impact_pct / 100. * (crit ? 1.4 : 1.);
    if (!(k > 0)) return;
    flash(at, bp::Bolt::Blue, (crit ? .30 : .20) * k, crit ? .10 : .07, seed);
    sparks(at, {0, 0, 1}, bp::Bolt::White, seed, k, crit ? 12 : 8, crit ? 8 : 5);
    smoke(at, {0, 0, 1}, crit ? 3 : 2, seed, k, .4);
}
#include "blastfeel02_present_v001.inl"
// native bolts this file moves
bool launch(const char* model, bp::V3 from, bp::V3 vel, double life, bp::Bolt bolt, bool splash, bp::V3 end,
            const char* impact) {
    Fly* slot = nullptr;
    for (auto& f : flies)
        if (!f.used) {
            slot = &f;
            break;
        }
    if (!slot) return false;
    const uint32_t id = kja_vfx_native::make(model, k3(from), k3(vel));
    if (!id) {
        ++n.make_failed;
        return false;
    }
    *slot = Fly{};
    slot->used = true;
    slot->native = id;
    slot->from = from;
    slot->vel = vel;
    slot->born = sim;
    slot->life = life;
    slot->bolt = bolt;
    slot->splash = splash;
    slot->end = end;
    if (impact && kja_vfx_resref(impact)) strcpy_s(slot->impact, impact);
    return true;
}
void move_flies() {
    for (auto& f : flies) {
        if (!f.used) continue;
        const double age = sim - f.born;
        if (age >= f.life) {
            kja_vfx_native::destroy(f.native);
            if (f.splash) {
                kja_vfx_native::impactEffect(k3(f.end), false);
                if (f.impact[0]) kja_vfx_native::sound(f.impact, k3(f.end), 14);
                wall_fx(f.end, {0, 0, 1}, f.bolt, bp::mix(f.native * 2654435761u));
            }
            f = Fly{};
            continue;
        }
        if (const auto p = kja_vfx_native::projectile(f.native)) {
            const bp::V3 at = bp::add(f.from, bp::mul(f.vel, age));
            kja_vfx_native::position(p, k3(at));
            kja_vfx_native::direction(p, k3(f.vel));
            kja_vfx_native::at<uint32_t>(p, 0x120) = 250;
        } else
            f = Fly{}; // native ownership already cleaned it up (area change / fault): nothing to move
    }
}
// verdict presentation
bool target_body(uint32_t target, bp::V3& feet, double& radius, double& height) {
    const auto& st = combat_stream.state;
    if (target == st.player_id && std::isfinite(host.feet.x)) {
        feet = v3(host.feet);
        radius = .45;
        height = 1.85;
        return true;
    }
    for (uint32_t i = 0; i < st.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& e = st.entities[i];
        if (e.object_id == target && std::isfinite(e.radius) && std::isfinite(e.height)) {
            feet = v3(e.feet);
            radius = e.radius;
            height = e.height;
            return true;
        }
    }
    return false;
}
bool near_creature(bp::V3 p, uint32_t shooter) {
    const auto& st = combat_stream.state;
    const double margin = .45;
    if (shooter != st.player_id && std::isfinite(host.feet.x) && bp::near_capsule(p, v3(host.feet), .45, 1.85, margin))
        return true;
    for (uint32_t i = 0; i < st.entity_count && i < KJA_CB_ENTITIES; ++i) {
        const auto& e = st.entities[i];
        if (e.object_id == shooter) continue;
        if (bp::near_capsule(p, v3(e.feet), e.radius, e.height, margin)) return true;
    }
    return false;
}
// Copied combat bounds only; never trace or damage in JA.
bool owns_deflect(uint32_t attacker) {
    return cfg.enabled && cfg.deflects && !faulted && (cfg.incoming || attacker == polled_equipment.player_id) &&
           kja_blaster13n_hook::end && kja_blaster13n_hook::verdict &&
           kja_combat01::projectile_audio_live(vfx01.enabled, vfx01.faulted, vfx01.wasActive, vfx01.session);
}
// DROIDVFX53 uses the BLASTER13N pool and the native 3D sound path in the visible host.
void droid_arc53(bp::V3 base, bp::V3 side, double span, double rise, double delay, double scale) {
    const bp::V3 points[] = {base, bp::add(base, bp::add(bp::mul(side, span * .64), {0, 0, rise * .28})),
                             bp::add(base, bp::add(bp::mul(side, span * .37), {0, 0, rise * .63})),
                             bp::add(base, bp::add(bp::mul(side, span), {0, 0, rise}))};
    for (unsigned i = 0; i < 3; ++i) {
        const auto segment = bp::sub(points[i + 1], points[i]);
        if (Fx* f = spawn()) {
            f->kind = K_BEAM;
            f->tex = ba::T_SPARK;
            f->p = points[i];
            bp::unit(segment, f->n);
            f->born += delay;
            f->life = .22;
            f->l0 = f->l1 = bp::len(segment);
            f->s0 = .034 * scale;
            f->s1 = .015 * scale;
            f->c = {.38f, .78f, 1.f};
        }
    }
}
void droid_sound53(const char* cue, const kja_vec3& point, bool blade) {
    static bool audio_fault = false;
    if (audio_fault) return;
    __try {
        if (!kja_vfx_native::sound_gain(cue, point, 14, .65f) &&
            !kja_vfx_native::sound_gain("kbf_droid", point, 14, .65f))
            kja_vfx_native::sound_gain(blade ? "cb_pa_saber1" : "cb_pa_blast1", point, 14, .50f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        audio_fault = true;
    }
}
bool droid_present53(const kja_vec3& point, uint32_t attacker, uint32_t target, uint32_t sequence, unsigned kind,
                     bool killed) {
    if (faulted || draw_faulted || !cfg.impacts || !cfg.impact_pct || GetCurrentThreadId() != game_thread) return false;
    bp::V3 at = v3(point);
    if (!bp::finite(at) || (at.x == 0 && at.y == 0 && at.z == 0)) return false;
    const bool blade = kind == KJA_CB_SABER, bolt = kind == KJA_CB_BLASTER;
    const double scale = cfg.impact_pct / 100.;
    bp::V3 out{0, 0, 1}, feet{};
    double radius = .35, height = 1.0;
    if (target_body(target, feet, radius, height) && bp::finite(feet) && radius > 0 && height > 0) {
        const bp::V3 radial{at.x - feet.x, at.y - feet.y, 0};
        const double distance = bp::len(radial);
        radius = std::clamp(radius, .14, 1.20);
        height = std::clamp(height, .38, 3.0);
        if (distance < radius * .5) {
            bp::V3 from{};
            double source_radius = 0, source_height = 0;
            if (!target_body(attacker, from, source_radius, source_height) ||
                !bp::unit({from.x - feet.x, from.y - feet.y, 0}, out))
                out = {0, 0, 1};
        } else if (!bp::unit(radial, out))
            out = {0, 0, 1};

        // Keep a measured exterior contact. Pull a buried point outside the body bounds.
        if (distance < radius) {
            const double shift = out.z == 0 ? radius - (radial.x * out.x + radial.y * out.y) : 0.;
            at = bp::add(at, bp::mul(out, shift));
        }
        at.z = std::clamp(at.z, feet.z + .10 * height, feet.z + .95 * height);
    } else {
        radius = .35;
        height = 1.0;
    }
    at = bp::add(at, bp::mul(out, .10));

    Fx* core = spawn();
    if (!core) return false;
    core->tex = blade ? ba::T_FRONT_FLASH : ba::T_WHITE_GLOW;
    core->variant = blade ? V_CORE : V_SHAPE;
    core->p = at;
    core->life = killed ? .32 : bolt ? .25 : blade ? .17 : .19;
    core->s0 = (killed ? .52 : bolt ? .34 : blade ? .42 : .24) * scale;
    core->s1 = core->s0 * (killed ? 1.4 : bolt ? 1.25 : .55);
    core->roll = blade ? .55 : 0.;
    core->c = bolt ? bp::Rgb{.37f, .77f, 1.f} : blade ? bp::Rgb{1.f, .84f, .45f} : bp::Rgb{1.f, .55f, .22f};
    const uint32_t seed = bp::mix(sequence ^ target ^ 0x53d01d53u);
    const bp::V3 outward = bp::add(out, {0, 0, .45});
    if (bolt) {
        const bp::V3 side = out.z == 0 ? bp::V3{-out.y, out.x, 0} : bp::V3{1, 0, 0};
        const double spread = std::clamp(radius * 1.35, .30, .90) * scale;
        const double rise = std::clamp(height * .55, .32, .98) * scale;
        const auto base = bp::add(at, bp::add(bp::mul(side, -spread * .5), {0, 0, -rise * .48}));
        droid_arc53(base, side, spread, rise, 0., scale);
        droid_arc53(bp::add(base, {0, 0, .12}), bp::mul(side, -1.), spread * .62, rise * .75, .10, scale);
    }
    sparks(at, outward, bolt ? bp::Bolt::Blue : bp::Bolt::White, seed, scale * (killed ? 1.3 : 1.),
           bolt    ? 4
           : blade ? 12
                   : 8,
           killed  ? 9
           : bolt  ? 2
           : blade ? 6
                   : 3);
    if (killed)
        smoke(at, outward, 4, seed, scale * 1.65, .55);
    else if (!bolt)
        smoke(at, outward, 1, seed, scale, .28);

    const unsigned event = killed ? 3u : blade ? 0u : bolt ? 1u : 2u;
    static const char* const events[] = {"saber_hit", "blaster_hit", "melee_hit", "kill"};
    static const char* const effects[] = {"hot_cut_sparks", "blue_electric_arcs", "metal_strike", "chassis_burst"};
    static const char* const sounds[] = {"kb2_saber", "kb2_shield", "kb2_metal", "kb2_kill"};
    droid_sound53(sounds[event], k3(at), blade);
    static uint64_t next_log_ms[4]{};
    const uint64_t now = GetTickCount64();
    if (now >= next_log_ms[event]) {
        next_log_ms[event] = now + 125;
        log("DROIDVFX53 %s fx=%s target=%08x", events[event], effects[event], target);
    }
    return true;
}

double deflect_travel(bp::V3 start, bp::V3 dir, double distance, uint32_t defender) {
    const auto& st = combat_stream.state;
    if (st.player_id != defender) distance = kja_pt1deflect::clip_body(start, dir, distance, v3(host.feet), .45, 1.85);
    for (uint32_t i = 0; i < st.entity_count && i < KJA_CB_ENTITIES && distance > 0; ++i) {
        const auto& e = st.entities[i];
        if (e.object_id != defender)
            distance = kja_pt1deflect::clip_body(start, dir, distance, v3(e.feet), e.radius, e.height);
    }
    return distance;
}
void present(const Held& h, const bp::Verdict& v) {
    const Shot* s = shot(h.e.projectile);
    const bp::Bolt bolt = s ? s->bolt : bp::bolt_kind(h.a.model);
    const char* model = s && s->model[0] ? s->model : h.a.model;
    const bp::V3 p = v.projectile ? v.point : v3(h.e.position);
    bp::V3 dir{};
    const double speed = bp::len(h.vel);
    const uint32_t seed = bp::mix(h.e.projectile * 0x9e3779b1u ^ v.target ^ uint32_t(v.result + 7));
    const bool have_dir = bp::unit(h.vel, dir) && speed > 1.;
    const auto how = bp::classify(v.result);
    if (how == bp::Present::Hit ||
        how == bp::Present::Crit) { // K2's damage extras already played 4024; FX01 the ammo impact sound
        feel_contact(p, have_dir ? bp::mul(dir, -1.) : bp::V3{0, 0, 1}, bolt, feel_surface(v.target, v.damage),
                     v.result, v.damage, h.e.owner, v.target, h.e.projectile, seed,
                     s ? s->mode : kja_blastfeel02::Mode::Other, v.killed, true);
        if (how == bp::Present::Crit)
            ++n.crit;
        else
            ++n.hit;
        first(how == bp::Present::Crit ? 1 : 0, how == bp::Present::Crit ? "crit_flash" : "hit_flash", h.e.owner,
              v.target, v.result, bolt);
        return;
    }
    if (how == bp::Present::Miss && cfg.misses && have_dir) {
        bp::V3 feet{};
        double radius = .35, height = 1.8;
        const bool body = target_body(v.target, feet, radius, height);
        const bool can_splash = body && dir.z < .35 && p.z - feet.z < height + .3 &&
                                (bp::frac(bp::mix(seed ^ 0xa511e9b3u)) * 100. < cfg.splash_pct);
        const bp::V3 center = body ? bp::V3{feet.x, feet.y, p.z} : bp::sub(p, bp::mul(dir, .01));
        bp::V3 start{}, nd{};
        if (can_splash) {
            bp::V3 end{};
            if (bp::flypast(p, dir, center, radius, seed, start, nd) &&
                bp::splash_point(p, dir, feet, radius, seed, end)) {
                const bp::V3 to = bp::sub(end, start);
                const double dist = bp::len(to);
                bp::V3 u{};
                if (dist > .05 && bp::unit(to, u) &&
                    launch(model, start, bp::mul(u, speed), std::max(.016, dist / speed), bolt, true, end,
                           h.a.impact)) {
                    ++n.splash;
                    first(2, "miss_splash", h.e.owner, v.target, v.result, bolt);
                    return;
                }
            }
        }
        if (bp::flypast(p, dir, center, body ? radius : .05, seed, start, nd)) {
            const double life = std::min(cfg.flypast_ms / 1000., 25. / speed);
            if (launch(model, start, bp::mul(nd, speed), life, bolt, false, {}, nullptr)) {
                ++n.flypast;
                first(3, "miss_flypast", h.e.owner, v.target, v.result, bolt);
                return;
            }
        }
        return; // no free slot / model refused: bridge 071 (the bolt simply ends)
    }
    if (how == bp::Present::Deflect && cfg.deflects) {
        // Present the original defense. Secondary damage is reported by its own CB verdict. Sound/effect and cosmetic
        // turn are issued in this same presentation call.
        const bool audio = kja_vfx_native::deflection_sound(k3(p), seed);
        kja_vfx_native::impactEffect(k3(p), true);
        bool turned = false;
        bp::V3 rd{};
        if (have_dir && (v.aimed ? bp::unit(v.aim, rd) : bp::deflect_dir(dir, seed, rd))) {
            const bp::V3 start = bp::add(p, bp::mul(rd, .15));
            const double out_speed = speed * .8;
            const double limit = v.aimed ? std::min(v.travel - .15, out_speed * .3) : std::min(25., out_speed * .3);
            const double travel = deflect_travel(start, rd, std::max(0., limit), v.target);
            if (travel > .05 &&
                launch(model, start, bp::mul(rd, out_speed), travel / out_speed, bolt, false, {}, nullptr)) {
                turned = true;
                ++n.deflect;
                first(4, "deflect_ricochet", h.e.owner, v.target, v.result, bolt);
            }
        }
        feel_contact(p, have_dir ? bp::mul(dir, -1.) : bp::V3{0, 0, 1}, bolt, FeelSurface::Saber, v.result, v.damage,
                     h.e.owner, v.target, h.e.projectile, seed, s ? s->mode : kja_blastfeel02::Mode::Other, false,
                     false);
        static unsigned cues = 0;
        if (++cues <= 16 || cues % 100 == 0)
            log("PT1DEFLECT01 cue owner=%08x defender=%08x k2_result=%d audio=%d turned=%d projectile=%u aimed=%d n=%u",
                h.e.owner, v.target, v.result, int(audio), int(turned), h.e.projectile, int(v.aimed), cues);
    }
}
int exact_match(const Held& h, uint64_t now) {
    if (!h.visualSession || h.visualSession != vfx01.session) return -1;
    for (int i = 0; i < 32; i++) {
        const auto& v = ledger.v[i];
        if (!v.used && v.projectile == h.e.projectile && v.visualEpoch == h.e.epoch &&
            v.visualSession == h.visualSession && v.attacker == h.e.owner &&
            v.target == combat_stream.state.player_id && now >= v.ms && now - v.ms <= 400)
            return i;
    }
    return -1;
}
void resolve() {
    const uint64_t now = sim_ms();
    for (auto& h : held) {
        if (!h.used) continue;
        const int i = (h.e.flags & mdcombat01::ExactEnd) ? exact_match(h, now)
                                                         : ledger.match(h.e.owner, v3(h.e.position), now, 400, 1.6);
        if (i >= 0) {
            ledger.v[i].used = true;
            const Held copy = h;
            const bp::Verdict v = ledger.v[i];
            h = Held{};
            present(copy, v);
            continue;
        }
        if (now >= h.since && now - h.since >= cfg.hold_ms) {
            h = Held{};
            ++n.timeout;
        } // no verdict (refused contact, lifetime END): as bridge 071
    }
}
// hooks (each guarded: a fault here never latches VFX01 / CB01 off)
void fire_body(const kja_vfx_event& e, const kja_vec3& origin, const kja_vec3& velocity, const char* model, bool fp) {
    if (vfx01.epoch != epoch) {
        clear_all();
        epoch = vfx01.epoch;
    }
    if (shot(e.projectile)) return;
    Shot& s = shots[shot_next++ % 64];
    s = Shot{};
    s.projectile = e.projectile;
    s.bolt = bp::bolt_kind(model);
    s.owner = e.owner;
    s.weapon = e.weapon_class;
    if (model && kja_vfx_resref(model)) strcpy_s(s.model, model);
    ++n.fired;
    const bool player = e.owner == polled_equipment.player_id;
    const bool blaster =
        e.weapon_class == KJA_W_PISTOL || e.weapon_class == KJA_W_RIFLE || e.weapon_class == KJA_W_REPEATER;
    if (blaster && !(e.flags & KJA_VFX_HITSCAN)) {
        const bool tagged = player ? (e.reserved2 & 0xfff00000u) == 0xf1a00000u : kja_npcmodes::vfx_valid(e.reserved2);
        s.mode = kja_blastfeel02::mode(tagged ? e.reserved2 & 15u : 0u);
        if (player) blastfeel02_camera::pulse.fire(GetTickCount64(), s.mode);
        const auto mode = kja_blastfeel02::tuning(s.mode);
        if (mode.shot_sound && feel_audio_pct)
            kja_vfx_native::sound_gain(mode.shot_sound, origin, 13, float(feel_audio_pct) * .004f);
    }
    if (cfg.muzzle && !fp && !(player && fpv01_render))
        muzzle_burst(v3(origin), v3(velocity), s.bolt, e.weapon_class, bp::mix(e.projectile ^ 0x27d4eb2fu), s.mode);
}
void impact_body(const kja_vfx_event& e, const kja_vfx_ammo& a) {
    if (e.flags & KJA_VFX_HITSCAN) return;
    const Shot* s = shot(e.projectile);
    bp::V3 nn = v3(e.normal);
    if (bp::unit(nn, nn)) {
        if (!s || s->mode == kja_blastfeel02::Mode::Other) {
            wall_fx(v3(e.position), nn, s ? s->bolt : bp::bolt_kind(a.model), bp::mix(e.projectile));
            return;
        }
        feel_contact(v3(e.position), nn, s->bolt, kja_blastfeel02::world_surface(e.reserved2), 0, 0, e.owner, 0,
                     e.projectile, bp::mix(e.projectile), s->mode, false, false);
        ++n.wall;
    }
}
void end_body(const kja_vfx_event& e, const kja_vfx_ammo& a, const kja_vec3& velocity) {
    if (e.flags & KJA_VFX_HITSCAN) return;
    ++n.ends;
    const bool player = e.owner == polled_equipment.player_id;
    if (!player && !cfg.incoming) return;
    if (!(e.flags & mdcombat01::ExactEnd) && !near_creature(v3(e.position), e.owner))
        return; // a lifetime END in the open: nothing to present
    Held* slot = nullptr;
    for (auto& h : held)
        if (!h.used) {
            slot = &h;
            break;
        }
    if (!slot) return;
    slot->used = true;
    slot->e = e;
    slot->a = a;
    slot->visualSession = vfx01.session;
    slot->vel = v3(velocity);
    if (!(bp::len(slot->vel) > 1.)) slot->vel = v3(e.velocity);
    slot->since = sim_ms();
    ++n.held;
    resolve(); // CB01 ticks before VFX01: the verdict is usually already in the ledger
}
void verdict_body(uint32_t attacker, uint32_t target, const kja_vec3& point, int result, int damage, bool killed) {
    ledger.add(sim_ms(), attacker, target, v3(point), result, damage, killed);
    ++n.verdicts;
}
void prefire_glint(const kja_vec3& point, uint32_t seq) {
    if (!cfg.enabled || faulted || !cfg.muzzle || !cfg.muzzle_pct || !bp::finite(v3(point))) return;
    if (vfx01.epoch != epoch) {
        clear_all();
        epoch = vfx01.epoch;
    }
    const double scale = cfg.muzzle_pct / 100.;
    flash(v3(point), bp::Bolt::Unknown, .14 * scale, .083, seq);
}
void fire_hook(const kja_vfx_event& e, const kja_vec3& origin, const kja_vec3& velocity, const char* model, bool fp) {
    if (!cfg.enabled || faulted) return;
    __try {
        fire_body(e, origin, velocity, model, fp);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
}
void impact_hook(const kja_vfx_event& e, const kja_vfx_ammo& a, const kja_vec3&) {
    if (!cfg.enabled || faulted) return;
    __try {
        impact_body(e, a);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
}
void end_hook(const kja_vfx_event& e, const kja_vfx_ammo& a, const kja_vec3& velocity) {
    if (!cfg.enabled || faulted) return;
    __try {
        end_body(e, a, velocity);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
}
bool exact_verdict(uint32_t session, uint32_t epoch, uint32_t sequence, uint32_t attacker, uint32_t target,
                   const kja_vec3& point, int result, int damage, bool killed) {
    auto* ext = mdmove13s1_bridge::extended();
    if (!ext || !cfg.enabled || faulted) return false;
    mdcombat01::Contact c{};
    if (!mdmove13s1::read(ext->contacts[sequence % 128], c) ||
        !mdcombat01::identity(c, session, epoch, sequence, attacker, target))
        return false;
    // This event was tagged. A late or out-of-scope receipt may not enter the proximity ledger.
    if (c.session != mdmove13s1_bridge::session || c.moveArea != mdmove13s1_bridge::state.area ||
        c.moveEpoch != mdmove13s1_bridge::state.epoch || !mdmove13s1::fresh(c.qpc, kja::now(), kja::frequency()))
        return true;
    const unsigned index = ledger.next % 32;
    verdict_body(attacker, target, point, result, damage, killed);
    auto& v = ledger.v[index];
    v.projectile = c.projectile;
    v.visualEpoch = c.visualEpoch;
    v.visualSession = c.visualSession;
    v.aim = v3(c.direction);
    v.aimed = (c.aimed & 1u) && (result == 8 || result == 9) && damage == 0;
    v.travel = c.distance;
    return true;
}
// DROIDLIVE53 uses the existing draw-only flypast pool and native NPC muzzle.
void droidlive53_miss(uint32_t actor, uint32_t ownerEpoch, const kja_equipped_weapon& w, bool left,
                      const kja_vec3& feet, float yaw, unsigned serial) {
    if (!cfg.enabled || faulted || !std::isfinite(yaw)) return;
    __try {
        kja_vfx_ammo ammo{};
        const auto creature = kja_vfx_native::resolve(kja_vfx_native::client(), actor);
        if (!creature || !kja_vfx_native::ammo(w.base_item, 0, ammo) || !kja_vfx_resref(ammo.model)) return;
        const uint32_t seed = bp::mix(actor ^ ownerEpoch ^ (serial * 0x9e3779b9u));
        const double angle = yaw + kja_droidlive::miss_yaw(serial);
        const bp::V3 axis{std::cos(angle), std::sin(angle), .02};
        kja_vec3 origin = feet;
        const char* hook = nullptr;
        if (!kja_vfx_native::muzzle_npc(creature, w.object_id, left, origin, hook)) {
            origin.x += float(.52 * std::cos(yaw));
            origin.y += float(.52 * std::sin(yaw));
            origin.z += .85f;
        }
        if (!kja_cb::finite(origin)) return;
        const auto bolt = bp::bolt_kind(ammo.model);
        const auto velocity = bp::mul(axis, 27.);
        launch(ammo.model, v3(origin), velocity, .16, bolt, false, {}, nullptr);
        if (cfg.muzzle) muzzle_burst(v3(origin), axis, bolt, w.weapon_class, seed, kja_blastfeel02::Mode::Other);
        if (ammo.shot[0]) kja_vfx_native::sound(ammo.shot, origin, 13);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
}
void droid_melee_hook(const kja_vec3& point, uint32_t seed, bool crit) {
    if (!cfg.enabled || faulted || !std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z) ||
        (point.x == 0 && point.y == 0 && point.z == 0))
        return;
    __try {
        droid_melee_fx(v3(point), crit, bp::mix(seed * 2654435761u + 53u));
        static unsigned shown = 0;
        if (shown < 3) {
            ++shown;
            log("DROIDHIT53 sparks at=%.2f,%.2f,%.2f crit=%d", double(point.x), double(point.y), double(point.z),
                int(crit));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
}
void verdict_hook(uint32_t attacker, uint32_t target, const kja_vec3& point, int result, int damage, bool killed) {
    if (!cfg.enabled || faulted) return;
    __try {
        verdict_body(attacker, target, point, result, damage, killed);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        faulted = true;
    }
}
// GL (inside the HUD02 overlay; the kja_charge_gl state discipline)
struct Gl {
    HGLRC context = nullptr;
    GLuint tex[ba::Count][3]{};
    static GLuint upload(unsigned w, unsigned h, const unsigned char* la, Variant v) {
        static const unsigned char clear_la[2] = {
            0, 0}; // BLASTFX13O card guard: a layer whose border is opaque would draw a visible rectangle
        if (kja_blastfx13o::cfg.enabled && kja_blastfx13o::cfg.card_guard &&
            kja_blastfx13o::is_card(w, h, la, unsigned(v))) {
            ++kja_blastfx13o::cards;
            w = h = 1;
            la = clear_la;
            v = V_PLAIN;
        }
        std::vector<unsigned char> px(size_t(w) * h * 2);
        for (size_t i = 0, count = size_t(w) * h; i < count; ++i) {
            const unsigned char l = la[i * 2], a = la[i * 2 + 1];
            if (v == V_SHAPE) {
                px[i * 2] = 255;
                px[i * 2 + 1] = a;
            } else if (v == V_CORE) {
                px[i * 2] = 255;
                px[i * 2 + 1] = l;
            } else {
                px[i * 2] = l;
                px[i * 2 + 1] = a;
            }
        }
        GLuint t = 0;
        glGenTextures(1, &t);
        if (!t) return 0;
        glBindTexture(GL_TEXTURE_2D, t);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        if (kja_blastfx13o::cfg.enabled && kja_blastfx13o::cfg.rgba) {
            std::vector<unsigned char> rgba(size_t(w) * h * 4); // RGBA like every other bridge overlay
            for (size_t i = 0, count = size_t(w) * h; i < count; ++i) {
                rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = px[i * 2];
                rgba[i * 4 + 3] = px[i * 2 + 1];
            }
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
            return t;
        }
        glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE_ALPHA, w, h, 0, GL_LUMINANCE_ALPHA, GL_UNSIGNED_BYTE, px.data());
        return t;
    }
    GLuint jet[jet236_stock::Count]{};
    static GLuint upload_jet(const jet236_stock::Image& image) {
        GLuint tex = 0;
        glGenTextures(1, &tex);
        if (!tex) return 0;
        glBindTexture(GL_TEXTURE_2D, tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.w, image.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba);
        return tex;
    }
    GLuint texture(unsigned id, Variant variant) const {
        if (id < ba::Count) return tex[id][variant];
        return id < ba::Count + jet236_stock::Count ? jet[id - ba::Count] : 0;
    }
    bool
    ready() { // one upload per GL context (21 small textures); a new context owns new names, the old ones died with it
        const auto c = wglGetCurrentContext();
        if (!c) return false;
        if (context != c) {
            context = c;
            for (auto& t : tex)
                for (auto& v : t) v = 0;
            for (auto& t : jet) t = 0;
        }
        for (unsigned i = 0; i < ba::Count; ++i)
            for (unsigned v = 0; v < 3; ++v)
                if (!tex[i][v]) {
                    tex[i][v] = upload(ba::textures[i].w, ba::textures[i].h,
                                       kja_blastfx13o::layer_la(i, ba::T_SCORCH, ba::textures[i].la), Variant(v));
                    if (!tex[i][v]) return false;
                    if (i + 1 == ba::Count && v == 2) {
                        namespace fx = kja_blastfx13o;
                        ++fx::uploads; // one line per uploaded set (new GL context)
                        log("BLASTFX13O textures uploaded set=%u format=%s scorch=%s cards_refused=%u (scorch alpha %u..%u; an opaque-bordered layer is never drawn)",
                            fx::uploads, fx::cfg.enabled && fx::cfg.rgba ? "rgba" : "luminance_alpha",
                            fx::cfg.enabled && fx::cfg.scorch_fix ? "burnmark3_alpha" : "blaster13n_v001", fx::cards,
                            fx::scorch_alpha_min, fx::scorch_alpha_max);
                    }
                }
        for (unsigned i = 0; i < jet236_stock::Count; ++i)
            if (!jet[i]) jet[i] = upload_jet(jet236_stock::images[i]);
        return true;
    }
    static void corners(GLuint t, const bp::V3 (&q)[4], bp::Rgb c, double alpha, bool additive,
                        bool stockAdditive = false) {
        if (!t || !(alpha > 0.003)) return;
        glBindTexture(GL_TEXTURE_2D, t);
        for (
            int pass = additive && !stockAdditive ? 0 : 1; pass < 2;
            ++pass) { // additive layers: an alpha pass keeps the colour on bright scenes (GUNWORLD02 rule), then the glow
            glBlendFunc(GL_SRC_ALPHA, (additive && pass) ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
            glColor4f(c.r, c.g, c.b, float(additive && !pass ? alpha * .35 : alpha));
            glBegin(GL_QUADS);
            glTexCoord2f(0, 0);
            glVertex3d(q[0].x, q[0].y, q[0].z);
            glTexCoord2f(1, 0);
            glVertex3d(q[1].x, q[1].y, q[1].z);
            glTexCoord2f(1, 1);
            glVertex3d(q[2].x, q[2].y, q[2].z);
            glTexCoord2f(0, 1);
            glVertex3d(q[3].x, q[3].y, q[3].z);
            glEnd();
        }
    }
    void sprite(const kja_fpmuzzle::Camera& cam, unsigned t, Variant v, bp::V3 at, double r, double roll, bp::Rgb c,
                double a, bool additive) {
        if (!(r > 0) || r > 3) return;
        const bp::V3 f{cam.forward.x, cam.forward.y, cam.forward.z}, eye{cam.eye.x, cam.eye.y, cam.eye.z};
        bp::V3 right{}, up{}, toward{};
        if (bp::unit(bp::sub(eye, at), toward))
            at = bp::add(at, bp::mul(toward, std::min(.08, r * .5))); // keep it out of the surface it sits on
        if (!bp::unit(bp::cross(f, {0, 0, 1}), right)) right = {1, 0, 0};
        bp::unit(bp::cross(right, f), up);
        const double cs = std::cos(roll) * r, sn = std::sin(roll) * r;
        const bp::V3 x = bp::add(bp::mul(right, cs), bp::mul(up, sn)),
                     y = bp::add(bp::mul(right, -sn), bp::mul(up, cs));
        const bp::V3 q[4] = {bp::sub(bp::sub(at, x), y), bp::sub(bp::add(at, x), y), bp::add(bp::add(at, x), y),
                             bp::add(bp::sub(at, x), y)};
        corners(texture(t, v), q, c, a, additive, t >= ba::Count);
    }
    void beam(const kja_fpmuzzle::Camera& cam, unsigned t, Variant v, bp::V3 from, bp::V3 to, double w, bp::Rgb c,
              double a, bool additive) {
        if (!(w > 0) || w > 2) return;
        const bp::V3 eye{cam.eye.x, cam.eye.y, cam.eye.z};
        bp::V3 side{};
        if (!bp::unit(bp::cross(bp::sub(to, from), bp::sub(eye, bp::mul(bp::add(from, to), .5))), side)) return;
        side = bp::mul(side, w * .5);
        const bp::V3 q[4] = {bp::sub(from, side), bp::add(from, side), bp::add(to, side), bp::sub(to, side)};
        corners(texture(t, v), q, c, a, additive, t >= ba::Count); // t=0 (image top) at 'from'
    }
    void decal(unsigned t, bp::V3 at, bp::V3 nn, double r, double roll, bp::Rgb c, double a) {
        bp::V3 x{}, y{};
        side_axes(nn, x, y);
        at = bp::add(at, bp::mul(nn, .012));
        const double cs = std::cos(roll) * r, sn = std::sin(roll) * r;
        const bp::V3 u = bp::add(bp::mul(x, cs), bp::mul(y, sn)), w = bp::add(bp::mul(x, -sn), bp::mul(y, cs));
        const bp::V3 q[4] = {bp::sub(bp::sub(at, u), w), bp::sub(bp::add(at, u), w), bp::add(bp::add(at, u), w),
                             bp::add(bp::sub(at, u), w)};
        corners(tex[t][V_PLAIN], q, c, a, false);
    }
} gl;
#include "jetgren236_fx.inl"
inline double lerp(double a, double b, double t) {
    return a + (b - a) * t;
}
void draw_bolt(const kja_fpmuzzle::Camera& cam, bp::V3 head, bp::V3 vel, bp::Bolt bolt, kja_blastfeel02::Mode mode) {
    bp::V3 d{};
    if (!bp::unit(vel, d)) return;
    const bp::V3 eye{cam.eye.x, cam.eye.y, cam.eye.z};
    const bool blaster = mode != kja_blastfeel02::Mode::Other;
    const double close_fade_start_m = blaster ? kja_blastfeel02::close_tracer_m : 1.5;
    const double ramp = blaster ? kja_blastfeel02::tracer_fade_m : 1.5;
    const double tracer = kja_blastfeel02::tuning(mode).tracer_metres;
    const double fade = std::clamp((bp::len(bp::sub(head, eye)) - close_fade_start_m) / ramp, 0., 1.);
    if (fade <= 0) return; // never a glow wall at the lens
    const double k = cfg.glow_pct / 100.;
    if (!(k > 0)) return;
    const bp::Rgb c = tint(bolt);
    const bp::V3 forward{cam.forward.x, cam.forward.y, cam.forward.z};
    const double depth = bp::dot(bp::sub(head, eye), forward);
    const double along = bp::dot(d, forward);
    const double clearance = std::max(.27, cam.near_m + .06);
    if (blaster && depth <= clearance) return;
    const double safe_length = blaster && along > .001 ? (depth - clearance) / along : 4.;
    const double glow_length = std::min(tracer * k, safe_length);
    const double core_length = std::min(.56 * k, safe_length);
    gl.beam(cam, ba::T_WHITE_GLOW, V_SHAPE, head, bp::sub(head, bp::mul(d, glow_length)), .10 * k, c, .65 * fade,
            true); // shot.efx glow Line
    gl.beam(cam, ba::T_BOLT_BLOB, V_PLAIN, head, bp::sub(head, bp::mul(d, core_length)), .042 * k,
            mixc(c, {1, 1, 1}, .85f), .68 * fade, false);                            // shot.efx core Line
    gl.sprite(cam, ba::T_WHITE_GLOW, V_SHAPE, head, .08 * k, 0, c, .7 * fade, true); // shot.efx particle
    gl.sprite(cam, ba::T_WHITE_GLOW, V_CORE, head, .035 * k, 0, {1, 1, 1}, .8 * fade, true);
    ++n.glows;
}
void draw_all(const kja_fpmuzzle::Camera& cam) {
    draw_grenade_marks();
    if (cfg.glow) {
        const double f = qfreq();
        const uint64_t now = kja_vfx::clock();
        for (const auto& v : vfx01.visuals) {
            if (!v.id || v.ended || v.hitscan || v.fp_pending || !v.native_id) continue;
            const Shot* s = shot(v.id);
            if (!s) continue;
            const double age = now > v.qpc ? double(now - v.qpc) / f : 0.;
            const double dt = age < .1 ? age : .1; // VFX01's own extrapolation (update)
            draw_bolt(cam, bp::add(v3(v.pos), bp::mul(v3(v.velocity), dt)), v3(v.velocity), s->bolt, s->mode);
        }
        for (const auto& fl : flies)
            if (fl.used) {
                const double age = sim - fl.born;
                draw_bolt(cam, bp::add(fl.from, bp::mul(fl.vel, age)), fl.vel, fl.bolt, kja_blastfeel02::Mode::Other);
            }
    }
    auto draw = [&](Fx& f) {
        if (!f.used) return;
        const double age = sim - f.born;
        if (age > f.life + .0001) {
            f = Fx{};
            return;
        }
        if (age < 0) return; // DROIDVFX53 delayed arc
        const double t = f.life > 0 ? std::clamp(age / f.life, 0., 1.) : 1.;
        const double a = lerp(f.a0, f.a1, t);
        bp::V3 p{f.p.x + f.v.x * age, f.p.y + f.v.y * age, f.p.z + f.v.z * age + .5 * f.g * age * age};
        bp::V3 along = f.n;
        if (f.anchor >= 0 && f.anchor < 48) {
            const auto& o = jetAnchors[f.anchor]; // Nozzle frame -> world, from this frame's nozzle
            p = bp::add(o.at, bp::add(bp::mul(o.axis, p.x), bp::add(bp::mul(o.side, p.y), bp::mul(o.up, p.z))));
            along = bp::add(bp::mul(o.axis, f.n.x), bp::add(bp::mul(o.side, f.n.y), bp::mul(o.up, f.n.z)));
        }
        const auto color = f.fadeColor ? mixc(f.c, f.endColor, float(t)) : f.c;
        switch (f.kind) {
            case K_SPRITE:
                gl.sprite(cam, f.tex, f.variant, p, lerp(f.s0, f.s1, t), f.roll, color, a, f.additive);
                break;
            case K_BEAM:
                gl.beam(cam, f.tex, f.variant, p, bp::add(p, bp::mul(along, lerp(f.l0, f.l1, t))), lerp(f.s0, f.s1, t),
                        color, a, f.additive);
                break;
            case K_STREAK: {
                const bp::V3 vel{f.v.x, f.v.y, f.v.z + f.g * age};
                bp::V3 d{};
                if (bp::unit(vel, d))
                    gl.beam(cam, f.tex, f.variant, p, bp::sub(p, bp::mul(d, lerp(f.l0, f.l1, t))), f.s0, color, a,
                            f.additive);
                break;
            }
            case K_DECAL: {
                const double fade = f.life > 1 ? std::clamp((f.life - age) / 1., 0., 1.) : 1. - t;
                gl.decal(f.tex, f.p, f.n, f.s0, f.roll, color, a * fade);
                break;
            }
        }
    };
    for (auto& f : fx) draw(f);
    for (auto& f : jetFx) draw(f);
}
bool anything() {
    if (grenade_marks_live() || feel_marker_live()) return true;
    if (cfg.glow) {
        for (const auto& v : vfx01.visuals)
            if (v.id && !v.ended && v.native_id) return true;
        for (const auto& f : flies)
            if (f.used) return true;
    }
    for (const auto& f : fx)
        if (f.used) return true;
    for (const auto& f : jetFx)
        if (f.used) return true;
    return false;
}
void render_guarded(int w, int h) {
    kja_fpmuzzle::Camera cam{};
    if (!gunworld01::camera(w, h, cam)) {
        ++n.camera_refused;
        return;
    }
    GLint mode = GL_MODELVIEW;
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadMatrixd(cam.clip.m);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    if (gl.ready()) {
        draw_all(cam);
        ++n.draws;
    }
    feel_draw_marker(w, h);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(mode);
    glPopClientAttrib();
    glPopAttrib();
}
bool render_seh(int w, int h) {
    __try {
        render_guarded(w, h);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void status() { // log on change of the event counters only, at most every 5 s
    const uint64_t now = GetTickCount64();
    if (last_log_ms && now - last_log_ms < 5000) return;
    Counters a = n, b = n_logged;
    a.draws = b.draws = 0;
    a.glows = b.glows = 0;
    a.fx = b.fx = 0;
    if (!memcmp(&a, &b, sizeof a)) return;
    n_logged = n;
    last_log_ms = now;
    log("BLASTER13N status fired=%u muzzle=%u ends=%u held=%u verdicts=%u hit=%u crit=%u miss_flypast=%u miss_splash=%u deflect=%u timeout=%u wall=%u fx=%u dropped=%u draws=%u glows=%u camera_refused=%u make_failed=%u faulted=%d draw_faulted=%d",
        n.fired, n.muzzle, n.ends, n.held, n.verdicts, n.hit, n.crit, n.flypast, n.splash, n.deflect, n.timeout, n.wall,
        n.fx, n.dropped, n.draws, n.glows, n.camera_refused, n.make_failed, int(faulted), int(draw_faulted));
}
void tick_body() {
    const uint64_t q = kja_vfx::clock();
    if (last_q && q > last_q) {
        double dt = double(q - last_q) / qfreq();
        if (dt > .25) dt = .25;
        if (!host.paused) sim += dt;
    }
    last_q = q;
    if (vfx01.epoch != epoch) {
        clear_all();
        epoch = vfx01.epoch;
    } // VFX01 lifecycle change (area / player / activation): native bolts are gone
    if (!host.paused) {
        resolve();
        move_flies();
    }
    status();
}
bool tick_seh() {
    __try {
        tick_body();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
void blaster13n_overlay(uintptr_t mi, float dt) {
    namespace b = blaster13n;
    if (b::previous) b::previous(mi, dt);
    if (!b::cfg.enabled || b::faulted || b::draw_faulted || GetCurrentThreadId() != game_thread ||
        !wglGetCurrentContext())
        return;
    if (!b::cfg.viewmodel_draw && !strcmp(fpr_vm_stage_last, "presenting")) {
        if (b::feel_marker_live()) {
            GLint vp[4]{};
            glGetIntegerv(GL_VIEWPORT, vp);
            if (vp[2] >= 320 && vp[3] >= 240) b::feel_draw_marker(vp[2], vp[3]);
        }
        return;
    } // private FP viewmodel: its own depth and flash
    if (!b::anything()) return;
    GLint vp[4]{};
    glGetIntegerv(GL_VIEWPORT, vp);
    if (vp[2] < 320 || vp[3] < 240) return;
    if (!b::render_seh(vp[2], vp[3])) {
        b::draw_faulted = true;
        log("BLASTER13N draw fault: JKA layers off for this session (hit / miss presentation stays)");
    }
}
void blaster13n_tick() {
    namespace b = blaster13n;
    if (!b::cfg.enabled || b::faulted) return;
    if (!b::tick_seh()) {
        b::faulted = true;
        blastfeel02_camera::pulse.clear();
        kja_blaster13n_hook::prefire_glint = nullptr;
        kja_blaster13n_hook::exact_verdict = nullptr;
        kja_blaster13n_hook::fire = nullptr;
        kja_blaster13n_hook::impact = nullptr;
        kja_blaster13n_hook::end = nullptr;
        kja_blaster13n_hook::verdict = nullptr;
        kja_blaster13n_hook::deflect_owner = nullptr;
        log("BLASTER13N fault: presentation off for this session (bridge 071 behaviour)");
    }
}
void blaster13n_configure(const wchar_t* ini) {
    kja_shootbash53::relay.enabled = GetPrivateProfileIntW(L"kja", L"shoot_bash", 1, ini) != 0;
    kja_item_native::grenade_presentation = blaster13n::grenade_scorch;
    namespace b = blaster13n;
    namespace bp = kja_blaster13n;
    auto key = [&](const wchar_t* k, int d) { return int(GetPrivateProfileIntW(L"kja", k, d, ini)); };
    b::cfg = bp::Config{};
    b::feel_audio_pct = bp::clamp_pct(key(L"blastfeel02_audio_pct", 0), 0, 100);
    blastfeel02_camera::pulse.clear();
    blastfeel02_camera::pulse.gain = bp::clamp_pct(key(L"blastfeel02_camera_kick_pct", 0), 0, 100);
    b::feelbook_hit_flash_pct = bp::clamp_pct(key(L"feelbook_blaster_hit_flash_pct", 60), 0, 100);
    b::cfg.enabled = key(L"blaster13n", 1) != 0;
    b::cfg.muzzle = key(L"blaster13n_muzzle", 1) != 0;
    b::cfg.glow = key(L"blaster13n_glow", 1) != 0;
    b::cfg.impacts = key(L"blaster13n_impacts", 1) != 0;
    b::cfg.misses = key(L"blaster13n_misses", 1) != 0;
    b::cfg.incoming = key(L"blaster13n_incoming", 1) != 0;
    b::cfg.deflects = key(L"blaster13n_deflects", 1) != 0;
    b::cfg.viewmodel_draw = key(L"blaster13n_viewmodel_draw", 0) != 0;
    b::cfg.hold_ms = bp::clamp_pct(key(L"blaster13n_hold_ms", 120), 0, 250);
    b::cfg.splash_pct = bp::clamp_pct(key(L"blaster13n_splash_pct", 40), 0, 100);
    b::cfg.flypast_ms = bp::clamp_pct(key(L"blaster13n_flypast_ms", 320), 50, 800);
    b::cfg.scorch_ms = bp::clamp_pct(key(L"blaster13n_scorch_ms", 4000), 0, 15000);
    b::cfg.muzzle_pct = bp::clamp_pct(key(L"blaster13n_muzzle_pct", 100), 0, 200);
    b::cfg.glow_pct = bp::clamp_pct(key(L"blaster13n_glow_pct", 100), 0, 200);
    b::cfg.impact_pct = bp::clamp_pct(key(L"blaster13n_impact_pct", 100), 0, 200);
    {
        namespace fx = kja_blastfx13o;
        fx::cfg = fx::Config{};
        fx::cfg.enabled = key(L"blastfx13o", 1) != 0;
        fx::cfg.scorch_fix = key(L"blastfx13o_scorch_fix", 1) != 0;
        fx::cfg.rgba = key(L"blastfx13o_rgba", 1) != 0;
        fx::cfg.card_guard = key(L"blastfx13o_card_guard", 1) != 0;
        fx::cfg.scorch_alpha_pct = bp::clamp_pct(key(L"blastfx13o_scorch_alpha_pct", 100), 0, 150);
        log("BLASTFX13O config enabled=%d scorch_fix=%d rgba=%d card_guard=%d scorch_alpha_pct=%u scorch_src=%s alpha=%u..%u (BLASTER13N v001 scorch: A=255 everywhere = black squares)",
            int(fx::cfg.enabled), int(fx::cfg.scorch_fix), int(fx::cfg.rgba), int(fx::cfg.card_guard),
            fx::cfg.scorch_alpha_pct, fx::scorch_source, fx::scorch_alpha_min, fx::scorch_alpha_max);
    }
    static const wchar_t* const tints[] = {L"blaster13n_tint_red", L"blaster13n_tint_blue", L"blaster13n_tint_white",
                                           L"blaster13n_tint_sonic", L"blaster13n_tint_green"};
    unsigned tint_overrides = 0;
    for (unsigned i = 0; i < 5; ++i) {
        wchar_t w[32]{};
        char a[32]{};
        if (GetPrivateProfileStringW(L"kja", tints[i], L"", w, 32, ini)) {
            for (unsigned k = 0; k < 31 && w[k]; ++k) a[k] = w[k] < 128 ? char(w[k]) : '?';
            bp::Rgb c{};
            if (bp::parse_rgb(a, c)) {
                b::cfg.tint[i] = c;
                ++tint_overrides;
            }
        }
    }
    if (b::cfg.enabled && !b::hooked) {
        b::hooked = true;
        b::previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = blaster13n_overlay;
    }
    kja_blaster13n_hook::fire = b::cfg.enabled ? b::fire_hook : nullptr;
    kja_blaster13n_hook::impact = b::cfg.enabled ? b::impact_hook : nullptr;
    kja_blaster13n_hook::droid_melee = b::cfg.enabled ? b::droid_melee_hook : nullptr;
    kja_blaster13n_hook::droidlive53_miss = b::cfg.enabled ? b::droidlive53_miss : nullptr;
    combat_stream.droid_vfx53 = b::cfg.enabled && key(L"droidvfx53", 1) != 0 ? b::droid_present53 : nullptr;
    kja_blaster13n_hook::deflect_owner = b::cfg.enabled ? b::owns_deflect : nullptr;
    kja_blaster13n_hook::prefire_glint = b::cfg.enabled ? b::prefire_glint : nullptr;
    kja_blaster13n_hook::end = b::cfg.enabled ? b::end_hook : nullptr;
    kja_blaster13n_hook::verdict = b::cfg.enabled ? b::verdict_hook : nullptr;
    kja_blaster13n_hook::exact_verdict = b::cfg.enabled ? b::exact_verdict : nullptr;
    log("BLASTER13N config enabled=%d muzzle=%d glow=%d impacts=%d misses=%d incoming=%d deflects=%d viewmodel_draw=%d hold_ms=%u splash_pct=%u flypast_ms=%u scorch_ms=%u muzzle_pct=%u glow_pct=%u impact_pct=%u tint_overrides=%u jka_textures=%u native_roll=1",
        int(b::cfg.enabled), int(b::cfg.muzzle), int(b::cfg.glow), int(b::cfg.impacts), int(b::cfg.misses),
        int(b::cfg.incoming), int(b::cfg.deflects), int(b::cfg.viewmodel_draw), b::cfg.hold_ms, b::cfg.splash_pct,
        b::cfg.flypast_ms, b::cfg.scorch_ms, b::cfg.muzzle_pct, b::cfg.glow_pct, b::cfg.impact_pct, tint_overrides,
        unsigned(kja_blaster13n_assets::Count));
}
