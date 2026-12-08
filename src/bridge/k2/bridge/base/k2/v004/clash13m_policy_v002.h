#pragma once
// Our own procedural saber clash / grind / parry / lock / deflect / scorch / ignite presentation. Pure C++17: no
// Windows, GL, engine object, Movie Duels or stock pixels. The bridge (clash13m_bridge_v002.inl) and the offline replay
// and CPU rasteriser compile this same header, so the offline proofs exercise the shipped emitters, integrator and quad
// layout. Presentation only: nothing here creates, changes or delays damage, rolls, input or blocking (no manual
// blocking). Fixed pools, no heap, game thread only.
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <limits>
namespace kja_clash13m {
constexpr double pi = 3.14159265358979323846;
struct V3 {
    double x = 0, y = 0, z = 0;
};
inline V3 operator+(V3 a, V3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V3 operator-(V3 a, V3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V3 operator*(V3 a, double s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline double dot(V3 a, V3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V3 cross(V3 a, V3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(V3 a) {
    return std::sqrt(dot(a, a));
}
inline bool finite(V3 a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
inline V3 unit(V3 a, V3 fallback = V3{0, 0, 1}) {
    const double l = length(a);
    return std::isfinite(l) && l > 1e-6 ? a * (1 / l) : fallback;
}
inline double clamp01(double x) {
    return x < 0 ? 0 : x > 1 ? 1 : x;
}
inline double smoothstep(double a, double b, double x) {
    if (!(b > a)) return x >= b ? 1 : 0;
    const double t = clamp01((x - a) / (b - a));
    return t * t * (3 - 2 * t);
}
inline double qnan() {
    return std::numeric_limits<double>::quiet_NaN();
}

// fixed pools (recycle the oldest through a ring head; an overwritten live item counts in `limited`) ----
constexpr unsigned spark_cap = 384, flash_cap = 24, smoke_cap = 48, glow_cap = 8, ring_cap = 4, lock_cap = 4,
                   scorch_cap = 512, ignite_cap = 8; // scorch 512: 20 contacts/s x 20 s life
// event rules ----
constexpr double merge_ms = 50, merge_m = .15; // 42 same-point merge, kept in FRONT of the burst
constexpr double grind_ms = 160, grind_m = .6, full_spacing_ms = 180;
constexpr double parry_join_ms = 150, parry_join_m = 1.5; // 22 of 23 13l K2 parries had no JA clash within 150 ms
constexpr double deflect_join_ms = 150, deflect_join_m = 1.5, deflect_dedupe_ms = 100, deflect_dedupe_m = .4;
constexpr double lock_tick_hold_ms = 200, lock_fallback_hold_ms = 650, lock_silence_ms = 1000,
                 lock_break_point_ms = 300, lock_fade_ms = 120;
constexpr double latency_cap_s = .1, dt_cap_s = .033, gravity = 9.0;
constexpr double wall_smoke_gap_s = .12, wall_continuous_s = .15;
static_assert(spark_cap >= 40 * 4 && flash_cap >= 8 && scorch_cap >= 64,
              "CLASH13M pools hold a lock break plus a burst");
static_assert(lock_fallback_hold_ms < lock_silence_ms && lock_tick_hold_ms < lock_fallback_hold_ms,
              "lock holds are ordered");
static_assert(grind_ms < full_spacing_ms && merge_ms < grind_ms && merge_m < grind_m, "merge < grind < full spacing");

struct RGB {
    float r = 1, g = 1, b = 1;
};
constexpr RGB warm{1.f, .86f, .62f};
inline RGB mix(RGB a, RGB b, double t) {
    const float u = float(clamp01(t));
    return {a.r + (b.r - a.r) * u, a.g + (b.g - a.g) * u, a.b + (b.b - a.b) * u};
}
inline RGB blend2(RGB a, double ka, RGB b, double kb) {
    return {float(a.r * ka + b.r * kb), float(a.g * ka + b.g * kb), float(a.b * ka + b.b * kb)};
}

struct Rng {
    uint32_t s = 0x13d5ab1u;
    uint32_t next() {
        uint32_t x = s;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        return s = x ? x : 0x9e3779b9u;
    }
    double uni() { return double(next() >> 8) * (1.0 / 16777216.0); }
    double range(double a, double b) { return a + (b - a) * uni(); }
    int spread(int base, int pm) { return base - pm + int(next() % unsigned(2 * pm + 1)); }
    V3 cone(V3 axis, double half_deg) {
        const double c = std::cos(half_deg * pi / 180), z = range(c, 1), a = range(0, 2 * pi),
                     r = std::sqrt(std::max(0., 1 - z * z));
        const V3 w = unit(axis), t = unit(cross(w, std::fabs(w.z) < .9 ? V3{0, 0, 1} : V3{1, 0, 0})), b = cross(w, t);
        return unit(t * (r * std::cos(a)) + b * (r * std::sin(a)) + w * z);
    }
};

// spark colour ramp (t = age/life): white-hot, yellow, orange, dying red; alpha 1 until .6 then linear ----
inline RGB spark_rgb(double t) {
    static const double k[4] = {.15, .35, .70, 1.0};
    static const RGB c[4] = {{1.f, .98f, .90f}, {1.f, .85f, .45f}, {1.f, .50f, .12f}, {.75f, .18f, .03f}};
    if (t <= k[0]) return c[0];
    for (unsigned i = 1; i < 4; ++i)
        if (t <= k[i]) return mix(c[i - 1], c[i], (t - k[i - 1]) / (k[i] - k[i - 1]));
    return c[3];
}
inline float spark_alpha(double t) {
    return t < 0 || t >= 1 ? 0.f : t < .6 ? 1.f : float(1 - (t - .6) / .4);
}
// Scorch hot line colour by age: (1,.95,.75) to .08 s, (1,.48,.08) at .6 s, (.55,.07,.01) at 1.4 s, off at glow_s.
inline float scorch_heat(double age, double glow_s, RGB& out) {
    if (age < 0 || age >= glow_s || glow_s <= 0) return 0;
    const double s = glow_s / 1.6, a = age / s; // the ramp scales with clash13m_scorch_glow_s
    if (a < .08) {
        out = {1.f, .95f, .75f};
        return 1;
    }
    if (a < .6) {
        out = mix({1.f, .95f, .75f}, {1.f, .48f, .08f}, (a - .08) / .52);
        return 1;
    }
    if (a < 1.4) {
        out = mix({1.f, .48f, .08f}, {.55f, .07f, .01f}, (a - .6) / .8);
        return float(1 - .35 * (a - .6) / .8);
    }
    out = {.55f, .07f, .01f};
    return float(.65 * (1 - (a - 1.4) / .2));
}
inline float scorch_dark(double age, double life) {
    const double fade = std::min(3., life * .15);
    return age < 0 || age >= life ? 0.f : age < life - fade ? 1.f : float((life - age) / fade);
}
// 9 Hz value-noise flicker in [.85,1], deterministic per segment phase.
inline float flicker(double t, float phase, double hz, float lo) {
    const double x = t * hz + phase * 17.0;
    const double i = std::floor(x), f = x - i;
    auto h = [](double n) {
        const uint32_t u = uint32_t(int64_t(n)) * 2654435761u;
        return double((u >> 8) & 0xffff) / 65535.0;
    };
    const double s = f * f * (3 - 2 * f);
    return float(lo + (1 - lo) * (h(i) * (1 - s) + h(i + 1) * s));
}

struct Config {
    bool enabled = true, burst = true, grind = true, parry_accent = true, embers = true, floor_glow = true,
         smoke = true, contrast = true;
    bool lock = true, lock_break_ring = true, deflect = true, scorch = true, scorch_sparks = true,
         scorch_poly_offset = true;
    bool ignite = true, ignite_fp = false, fp_streak = false, fp_air_glow = false, native_sparks = true,
         native_sparks_fp = false;
    double flash_gain = 1, sparks_gain = 1, floor_glow_gain = 1, air_glow_gain = 1;
    double lock_rate = 60, lock_glare_gain = 1, deflect_gain = 1;
    double scorch_life_s = 20, scorch_glow_s = 1.6, scorch_width_m = .026, scorch_offset_m = .008;
    double fp_scale = .6, fp_near0_m = .3, fp_near1_m = 1.0, fp_core_px = 40, fp_rim_px = 160, fp_streak_px = 200;
    double clash_03d_gain = .6; // SABERVFX03D clash/deflect sprites only; body-hit sprites keep sabervfx03_light_gain
    unsigned max_sparks = spark_cap;
    // The 13l SABERVFX01 switches still govern their layers (sabervfx_clash_flash, _clash_sparks, _lock_flare,...).
    bool legacy_flash = true, legacy_sparks = true, legacy_lock = true, legacy_deflect = true, legacy_scorch = true,
         legacy_smoke = true;
    double legacy_flash_gain = 1, legacy_sparks_gain = 1, legacy_lock_gain = 1, legacy_deflect_gain = 1,
           legacy_scorch_gain = 1, legacy_smoke_gain = 1;
};
inline double clampd(double v, double lo, double hi, double fallback) {
    return std::isfinite(v) ? std::min(hi, std::max(lo, v)) : fallback;
}
inline void sanitize(Config& c) {
    c.flash_gain = clampd(c.flash_gain, 0, 2, 1);
    c.sparks_gain = clampd(c.sparks_gain, 0, 2, 1);
    c.floor_glow_gain = clampd(c.floor_glow_gain, 0, 2, 1);
    c.air_glow_gain = clampd(c.air_glow_gain, 0, 2, 1);
    c.lock_rate = clampd(c.lock_rate, 0, 120, 60);
    c.lock_glare_gain = clampd(c.lock_glare_gain, 0, 2, 1);
    c.deflect_gain = clampd(c.deflect_gain, 0, 2, 1);
    c.scorch_life_s = clampd(c.scorch_life_s, 1, 60, 20);
    c.scorch_glow_s = clampd(c.scorch_glow_s, .2, 4, 1.6);
    c.scorch_width_m = clampd(c.scorch_width_m, .005, .08, .026);
    c.scorch_offset_m = clampd(c.scorch_offset_m, .008, .05, .008); // never below 13l's .008
    c.fp_scale = clampd(c.fp_scale, 0, 1, .6);
    c.fp_near0_m = clampd(c.fp_near0_m, 0, 2, .3);
    c.fp_near1_m = clampd(c.fp_near1_m, c.fp_near0_m + .05, 3, 1.0);
    c.fp_core_px = clampd(c.fp_core_px, 4, 200, 40);
    c.fp_rim_px = clampd(c.fp_rim_px, 8, 600, 160);
    c.fp_streak_px = clampd(c.fp_streak_px, 8, 800, 200);
    c.clash_03d_gain = clampd(c.clash_03d_gain, 0, 1, .6);
    c.max_sparks = std::min(spark_cap, std::max(32u, c.max_sparks));
}

enum : uint8_t { k_dead = 0, k_spark = 1, k_ember = 2 };
struct Spark {
    double born = 0, life = 0, floor = 0;
    V3 p, v;
    float width = .01f, phase = 0, hz = 0, grav = 1, drag = 1.6f;
    uint8_t kind = k_dead, bounces = 0;
    bool has_floor = false;
};
enum : uint8_t { f_none = 0, f_full, f_minor, f_parry, f_deflect, f_dab, f_ignite, f_retract };
struct Flash {
    double born = 0;
    V3 p, dir;
    float scale = 1, roll = 0, rim = 1;
    RGB rim_rgb, core_rgb;
    uint8_t type = f_none;
};
struct Smoke {
    double born = 0, life = 0;
    V3 p;
    float r0 = .04f, r1 = .20f, rise = .22f, peak = .14f, peak_t = .15f, roll = 0;
    bool used = false;
};
struct Glow {
    double born = 0, life = 0;
    V3 p;
    float radius = 1, alpha = .2f;
    RGB rgb;
    bool used = false;
};
struct Ring {
    double born = 0;
    V3 p;
    float r0 = .08f, r1 = .55f, dur = .14f, thick = .035f, alpha = .3f;
    RGB rgb;
    bool used = false;
};
struct Lock {
    uint32_t owner = 0;
    bool used = false, ticked = false, ending = false, has_floor = false;
    double start = 0, last = 0, last_tick = 0, end_t = 0, floor = 0, emit_acc = 0, ember_acc = 0, next_smoke = 0,
           flick_t0 = 0, flick_next = 0, rate_mul = 1;
    V3 p, target, n;
    RGB a, b;
    float flick = 1, flick_from = 1, flick_to = 1, roll = 0;
};
struct Scorch {
    double born = 0;
    V3 a, b, n;
    float width = .026f, phase = 0;
    bool used = false, joined = false;
};

struct ClashIn {
    V3 p, n{0, 0, 1}, sweep;
    double floor = qnan();
    RGB a = warm, b = warm;
    double latency = 0;
};
struct Counters {
    unsigned full = 0, grind = 0, parry_accent = 0, parry_join = 0, lock_start = 0, lock_ticks = 0, lock_fallback = 0,
             lock_end = 0, breaks = 0, deflect = 0, deflect_k2 = 0, scorch = 0, scorch_joined = 0, ignite = 0,
             retract = 0, limited = 0, peak_sparks = 0, peak_flashes = 0, parry_late = 0;
};

// drawing contract: the bridge and the CPU rasteriser draw exactly these quads, in this order ----
struct View {
    V3 eye, forward{0, 1, 0}, right{1, 0, 0}, up{0, 0, 1};
    double focal_px = 1000, near_m = .05;
    bool fp = false;
};
struct Quad {
    V3 v[4];
    float uv[4][2];
    float c[4][4];
    uint8_t blend = 1;
    bool offset = false;
}; // blend 0 = alpha, 1 = additive
enum Cell : unsigned {
    c_spark = 0,
    c_core = 1,
    c_halo = 2,
    c_streak = 3,
    c_star = 4,
    c_smoke = 5,
    c_blob = 6,
    c_line = 7
};
constexpr unsigned atlas_w = 256, atlas_h = 128, atlas_cell = 64;
inline void cell_rect(unsigned cell, float& u0, float& v0, float& u1, float& v1) {
    const float cx = float(cell % 4), cy = float(cell / 4), in = .5f;
    u0 = (cx * atlas_cell + in) / atlas_w;
    u1 = ((cx + 1) * atlas_cell - in) / atlas_w;
    v0 = (cy * atlas_cell + in) / atlas_h;
    v1 = ((cy + 1) * atlas_cell - in) / atlas_h;
}

class Sim {
public:
    Config cfg;
    Counters n;
    Rng rng;
    Spark spark[spark_cap];
    Flash flash[flash_cap];
    Smoke smoke[smoke_cap];
    Glow glow[glow_cap];
    Ring ring[ring_cap];
    Lock lock[lock_cap];
    Scorch scorch[scorch_cap];
    Flash ignite[ignite_cap]; // scorch + ignite = the persistent pools: clear_transient keeps them
    unsigned sh = 0, fh = 0, mh = 0, gh = 0, rh = 0, ch = 0, ih = 0;
    double last_update = -1, last_clash = -1, last_full = -1, last_parry = -1, last_deflect = -1, last_k2_deflect = -1,
           last_wall = -1, last_wall_smoke = -1;
    V3 last_clash_p, last_parry_p, last_deflect_p, last_k2_deflect_p;
    int last_glow = -1, last_full_flash = -1, last_deflect_flash = -1, last_accent_ring = -1, last_accent_flash = -1;

    void clear_transient() {
        for (auto& s : spark) s = {};
        for (auto& f : flash) f = {};
        for (auto& s : smoke) s = {};
        for (auto& g : glow) g = {};
        for (auto& r : ring) r = {};
        for (auto& l : lock) l = {};
        sh = fh = mh = gh = rh = 0;
        last_clash = last_full = last_parry = last_deflect = last_k2_deflect = last_wall = last_wall_smoke = -1;
        last_glow = last_full_flash = last_deflect_flash = last_accent_ring = last_accent_flash = -1;
    }
    void clear_persistent() {
        for (auto& s : scorch) s = {};
        for (auto& f : ignite) f = {};
        ch = ih = 0;
    }
    void clear_all() {
        clear_transient();
        clear_persistent();
        last_update = -1;
    }
    unsigned live_sparks() const {
        unsigned k = 0;
        for (const auto& s : spark) k += s.kind != k_dead;
        return k;
    }
    unsigned live_flashes() const {
        unsigned k = 0;
        for (const auto& f : flash) k += f.type != f_none;
        return k;
    }
    unsigned live_scorch() const {
        unsigned k = 0;
        for (const auto& s : scorch) k += s.used;
        return k;
    }
    unsigned live_locks() const {
        unsigned k = 0;
        for (const auto& l : lock) k += l.used;
        return k;
    }
    bool any_alive() const {
        for (const auto& s : spark)
            if (s.kind) return true;
        for (const auto& f : flash)
            if (f.type) return true;
        for (const auto& s : smoke)
            if (s.used) return true;
        for (const auto& g : glow)
            if (g.used) return true;
        for (const auto& r : ring)
            if (r.used) return true;
        for (const auto& l : lock)
            if (l.used) return true;
        for (const auto& s : scorch)
            if (s.used) return true;
        for (const auto& f : ignite)
            if (f.type) return true;
        return false;
    }

    // integrator: gravity 9, drag, floor bounce (restitution .32, tangential .55, max 2 bounces then gone .15 s later) ----
    static void step(Spark& s, double h, double now) {
        for (int k = 0; k < 2; ++k) {
            const double d = h * .5;
            s.v.z -= gravity * s.grav * d;
            const double keep = std::exp(-double(s.drag) * d);
            s.v = s.v * keep;
            s.p = s.p + s.v * d;
            if (s.has_floor && s.p.z < s.floor) {
                s.p.z = s.floor;
                if (s.bounces < 2) {
                    s.v.z = -s.v.z * .32;
                    s.v.x *= .55;
                    s.v.y *= .55;
                    if (++s.bounces == 2) s.life = std::min(s.life, now - s.born + .15);
                } else
                    s.v = {0, 0, 0};
            }
        }
    }
    static void advance(Spark& s, double seconds, double now) {
        for (double left = std::min(seconds, latency_cap_s); left > 1e-6; left -= dt_cap_s)
            step(s, std::min(left, dt_cap_s), now);
    }
    void update(double now) {
        if (last_update < 0 || now < last_update) last_update = now;
        const double dt = std::min(dt_cap_s, now - last_update);
        last_update = now;
        unsigned live = 0;
        for (auto& s : spark) {
            if (!s.kind) continue;
            if (now - s.born >= s.life || !finite(s.p)) {
                s = {};
                continue;
            }
            if (dt > 0) step(s, dt, now);
            ++live;
        }
        n.peak_sparks = std::max(n.peak_sparks, live);
        n.peak_flashes = std::max(n.peak_flashes, live_flashes());
        for (auto& l : lock)
            if (l.used) lock_update(l, now, dt);
        for (auto& f : flash)
            if (f.type && now - f.born > life(f)) f = {};
        for (auto& f : ignite)
            if (f.type && now - f.born > life(f)) f = {};
        for (auto& s : smoke)
            if (s.used && now - s.born > s.life) s = {};
        for (auto& g : glow)
            if (g.used && now - g.born > g.life) g = {};
        for (auto& r : ring)
            if (r.used && now - r.born > r.dur) r = {};
        for (auto& s : scorch)
            if (s.used && now - s.born > cfg.scorch_life_s) s = {};
    }
    static double life(const Flash& f) {
        return f.type == f_full || f.type == f_minor ? .110
               : f.type == f_parry                   ? .120
               : f.type == f_deflect                 ? .080
               : f.type == f_dab                     ? .120
               : f.type == f_ignite                  ? .140
               : f.type == f_retract                 ? .070
                                                     : 0;
    }

    // emitters ----
    Spark& new_spark() {
        const unsigned cap = std::max(1u, std::min(cfg.max_sparks, spark_cap));
        Spark& s = spark[sh++ % cap];
        if (s.kind) ++n.limited;
        s = {};
        return s;
    }
    int new_flash() {
        const int i = int(fh++ % flash_cap);
        if (flash[i].type) ++n.limited;
        flash[i] = {};
        return i;
    }
    Smoke& new_smoke() {
        Smoke& s = smoke[mh++ % smoke_cap];
        if (s.used) ++n.limited;
        s = {};
        s.used = true;
        return s;
    }
    int new_glow() {
        const int i = int(gh++ % glow_cap);
        if (glow[i].used) ++n.limited;
        glow[i] = {};
        glow[i].used = true;
        return i;
    }
    Ring& new_ring() {
        Ring& r = ring[rh++ % ring_cap];
        if (r.used) ++n.limited;
        r = {};
        r.used = true;
        return r;
    }
    void spawn_spark(double born, V3 p, V3 v, double life, double width, double floor, bool has_floor, double latency,
                     double now, bool ember = false) {
        Spark& s = new_spark();
        s.born = born;
        s.life = life;
        s.p = p;
        s.v = v;
        s.width = float(width);
        s.floor = floor;
        s.has_floor = has_floor && std::isfinite(floor);
        s.kind = ember ? k_ember : k_spark;
        s.grav = ember ? .25f : 1.f;
        s.drag = ember ? .8f : 1.6f;
        s.phase = float(rng.uni());
        s.hz = float(rng.range(11, 15));
        if (latency > 0) advance(s, latency, now);
    }
    bool sparks_on() const { return cfg.legacy_sparks && cfg.legacy_sparks_gain > 0 && cfg.sparks_gain > 0; }
    double spark_gain() const { return cfg.sparks_gain * std::min(2., cfg.legacy_sparks_gain); }
    bool flash_on() const { return cfg.legacy_flash && cfg.legacy_flash_gain > 0 && cfg.flash_gain > 0; }
    void floor_glow(double born, V3 p, double floor, RGB col, double radius_k, double life) {
        if (!cfg.floor_glow || cfg.floor_glow_gain <= 0 || !std::isfinite(floor)) return;
        const double h = p.z - floor;
        if (h < -.05 || h > 2.2) return;
        const int i = new_glow();
        Glow& g = glow[i];
        g.born = born;
        g.life = life;
        g.p = {p.x, p.y, floor + .01};
        g.radius = float((.9 + .45 * std::max(0., h)) * radius_k);
        g.alpha = float(.26 * (1 - std::max(0., h) / 2.4) * cfg.floor_glow_gain * std::min(1., radius_k));
        g.rgb = blend2({1.f, .62f, .30f}, .6, col, .4);
        last_glow = i;
    }
    void puff(double born, V3 p, float r0, float r1, float rise, float peak, double life) {
        if (!cfg.smoke || !cfg.legacy_smoke || cfg.legacy_smoke_gain <= 0) return;
        Smoke& s = new_smoke();
        s.born = born;
        s.life = life;
        s.p = p;
        s.r0 = r0;
        s.r1 = r1;
        s.rise = rise;
        s.peak = float(peak * std::min(1., cfg.legacy_smoke_gain));
        s.roll = float(rng.range(0, 2 * pi));
    }
    void burst(double now, const ClashIn& in, double scale, double speed_k, int base_sparks, double glow_k) {
        const double lat = std::min(latency_cap_s, std::max(0., in.latency)), t = now - lat;
        const RGB ab = mix(in.a, in.b, .5);
        if (flash_on()) {
            const int i = new_flash();
            Flash& f = flash[i];
            f.type = f_full;
            f.born = t;
            f.p = in.p;
            f.scale = float(scale * rng.range(.85, 1.15));
            f.roll = float(rng.range(-20, 20) * pi / 180);
            f.rim_rgb = blend2(warm, .55, ab, .45);
            f.core_rgb = {1.f, .97f, .90f};
            last_full_flash = i;
        }
        if (sparks_on()) {
            const V3 sw = unit(in.sweep, V3{0, 0, 0});
            const double k = std::min(1., length(in.sweep) / 3.);
            const V3 ne = unit(in.n + sw * (.6 * k), in.n);
            const int count = std::max(8, int(std::lround(rng.spread(base_sparks, 4) * spark_gain())));
            for (int i = 0; i < count; ++i) {
                V3 d;
                double sp;
                if (rng.uni() < .7) {
                    d = rng.cone(rng.uni() < .5 ? ne : ne * -1., 55);
                    sp = rng.range(2.2, 5.5);
                } else {
                    d = rng.cone({0, 0, 1}, 90);
                    if (d.z < -.2) d.z = -d.z;
                    d = unit(d);
                    sp = rng.range(1.2, 3.0);
                }
                spawn_spark(t, in.p, d * (sp * speed_k), rng.range(.30, .85), rng.range(.008, .012), in.floor, true,
                            lat, now);
            }
            if (cfg.embers) {
                const int e = rng.spread(7, 2);
                for (int i = 0; i < e; ++i) {
                    V3 d = rng.cone({0, 0, 1}, 80);
                    spawn_spark(t, in.p, d * rng.range(.5, 1.6) * speed_k, rng.range(.9, 1.5), .012, in.floor, true,
                                lat, now, true);
                }
            }
        }
        floor_glow(t, in.p, in.floor, ab, glow_k, .14);
        const int puffs = 1 + int(rng.next() % 2u);
        for (int i = 0; i < puffs; ++i)
            puff(t, in.p + V3{rng.range(-.03, .03), rng.range(-.03, .03), 0}, .04f, .20f, .22f, .14f, .9);
    }
    // JA clash after the same-point merge. Returns 1 = full burst, 2 = grind continuation, 0 = off.
    int clash(double now, const ClashIn& in) {
        if (!cfg.enabled || !cfg.burst) return 0;
        const double t = now - std::min(latency_cap_s, std::max(0., in.latency));
        const double d = last_clash >= 0 ? length(in.p - last_clash_p) : 1e9;
        const bool grind =
            cfg.grind && last_clash >= 0 && t >= last_clash && d <= grind_m &&
            (t - last_clash <= grind_ms * .001 || (last_full >= 0 && t - last_full <= full_spacing_ms * .001));
        const V3 prev = last_clash_p;
        last_clash = t;
        last_clash_p = in.p;
        if (grind) {
            ++n.grind;
            grind_fx(now, prev, in);
            return 2;
        }
        // A K2 parry accent reported <=150 ms earlier within 1.5 m belongs to this exchange (the 13l :6295 order). Its
        // small flash goes and its ring moves onto the clash point, so the exchange reads exactly like a parry that
        // joins a clash (one burst, one ring, brighter rim): no double cue.
        bool late = false;
        if (last_accent_ring >= 0 && last_parry >= 0 && now >= last_parry && now - last_parry <= parry_join_ms * .001 &&
            length(in.p - last_parry_p) <= parry_join_m) {
            Ring& r = ring[last_accent_ring];
            if (r.used && r.born == last_parry) r.p = in.p;
            if (last_accent_flash >= 0 && flash[last_accent_flash].type == f_parry &&
                flash[last_accent_flash].born == last_parry)
                flash[last_accent_flash] = {};
            last_parry_p = in.p;
            last_accent_ring = last_accent_flash = -1;
            late = true;
            ++n.parry_late;
        }
        ++n.full;
        last_full_flash = -1;
        burst(now, in, 1., 1., 26, 1.);
        last_full = t;
        if (late && last_full_flash >= 0 && flash[last_full_flash].type == f_full) flash[last_full_flash].rim = 1.15f;
        return 1;
    }
    void grind_fx(double now, V3 prev, const ClashIn& in) {
        const double lat = std::min(latency_cap_s, std::max(0., in.latency)), t = now - lat;
        if (flash_on()) {
            const int i = new_flash();
            Flash& f = flash[i];
            f.type = f_minor;
            f.born = t;
            f.p = in.p;
            f.scale = .55f;
            f.roll = 0;
            f.rim_rgb = blend2(warm, .55, mix(in.a, in.b, .5), .45);
            f.core_rgb = {1.f, .97f, .90f};
        }
        if (sparks_on()) {
            const int count = std::max(4, int(std::lround(10 * spark_gain())));
            const V3 sw = unit(in.sweep, V3{0, 0, 0});
            for (int i = 0; i < count; ++i) {
                const double u = (i + .5) / count;
                const V3 at = prev + (in.p - prev) * u;
                V3 d = rng.cone(unit(in.n + sw * .5, in.n) * (rng.uni() < .5 ? 1. : -1.), 60);
                spawn_spark(t, at, d * rng.range(1.8, 4.5), rng.range(.25, .6), rng.range(.007, .011), in.floor, true,
                            lat, now);
            }
        }
        if (last_glow >= 0 && glow[last_glow].used && now - glow[last_glow].born < glow[last_glow].life + .06)
            glow[last_glow].life += .06;
    }
    // K2-verified parry (FX01 Outcome::Parry). Never from button input.
    void parry(double now, V3 anchor, RGB defender) {
        if (!cfg.enabled || !cfg.parry_accent) return;
        if (last_clash >= 0 && now >= last_clash && now - last_clash <= parry_join_ms * .001 &&
            length(anchor - last_clash_p) <= parry_join_m) {
            ++n.parry_join;
            if (last_full_flash >= 0 && flash[last_full_flash].type == f_full) flash[last_full_flash].rim = 1.15f;
            Ring& r = new_ring();
            r.born = now;
            r.p = last_clash_p;
            r.rgb = defender;
            last_parry = now;
            last_parry_p = last_clash_p;
            last_accent_ring = last_accent_flash = -1;
            return;
        }
        ++n.parry_accent;
        last_parry = now;
        last_parry_p = anchor;
        last_accent_flash = -1;
        if (flash_on()) {
            const int i = new_flash();
            Flash& f = flash[i];
            f.type = f_parry;
            f.born = now;
            f.p = anchor;
            f.scale = .6f;
            f.rim = 1.15f;
            f.rim_rgb = blend2(warm, .5, defender, .5);
            f.core_rgb = {1.f, .97f, .90f};
            last_accent_flash = i;
        }
        Ring& r = new_ring();
        r.born = now;
        r.p = anchor;
        r.rgb = defender;
        last_accent_ring = int(&r - ring);
    }
    // LOCK13M ----
    // A tick keys on its owner (one emitter per pair); a 13l kind-3 report from either duelist joins any slot within 1
    // m.
    Lock* find_lock(uint32_t owner, V3 p, double any_m) {
        Lock* best = nullptr;
        double bd = 1.5;
        for (auto& l : lock)
            if (l.used && !l.ending) {
                const double d = length(l.target - p);
                if ((l.owner == owner && d < 1.5) || d < any_m) {
                    if (!best || d < bd) {
                        best = &l;
                        bd = d;
                    }
                }
            }
        return best;
    }
    void lock_event(double now, uint32_t owner, V3 p, V3 nrm, double floor, RGB a, RGB b, bool tick) {
        if (!cfg.enabled || !cfg.lock || !cfg.legacy_lock || cfg.legacy_lock_gain <= 0) return;
        Lock* s = find_lock(owner, p, tick ? .35 : 1.0);
        if (!s) {
            Lock* pick = nullptr;
            for (auto& l : lock)
                if (!l.used) {
                    pick = &l;
                    break;
                }
            if (!pick) {
                pick = &lock[0];
                for (auto& l : lock)
                    if (l.last < pick->last) pick = &l;
                ++n.limited;
            }
            *pick = {};
            s = pick;
            s->used = true;
            s->owner = owner;
            s->start = now;
            s->p = s->target = p;
            s->flick_t0 = now;
            s->flick_next = now;
            s->next_smoke = now + .1;
            ++n.lock_start;
        }
        s->target = p;
        s->n = unit(nrm, V3{0, 0, 1});
        s->has_floor = std::isfinite(floor);
        s->floor = floor;
        s->a = a;
        s->b = b;
        s->last = now;
        if (tick) {
            s->ticked = true;
            s->last_tick = now;
            ++n.lock_ticks;
        } else
            ++n.lock_fallback;
    }
    bool lock_alive(const Lock& l, double now) const {
        if (now - l.last > lock_silence_ms * .001) return false;
        return l.ticked ? now - l.last_tick <= lock_tick_hold_ms * .001 : now - l.last <= lock_fallback_hold_ms * .001;
    }
    void lock_update(Lock& l, double now, double dt) {
        if (!l.ending && !lock_alive(l, now)) {
            l.ending = true;
            l.end_t = now;
            ++n.lock_end;
        }
        if (l.ending) {
            if (now - l.end_t > lock_fade_ms * .001) l = {};
            return;
        }
        l.p = l.p + (l.target - l.p) * (1 - std::exp(-dt / .040));
        if (now >= l.flick_next) {
            l.flick_from = l.flick;
            l.flick_to = float(rng.range(.75, 1.15));
            l.flick_t0 = now;
            l.flick_next = now + rng.range(.07, .11);
            l.rate_mul = rng.range(.8, 1.2);
        }
        l.flick = float(l.flick_from + (l.flick_to - l.flick_from) * clamp01((now - l.flick_t0) / .03));
        l.roll += float(dt * 35 * pi / 180);
        if (!sparks_on()) return;
        const double rate = cfg.lock_rate * spark_gain() * std::min(2., cfg.legacy_lock_gain) * l.rate_mul;
        l.emit_acc += rate * dt;
        l.ember_acc += 5 * dt;
        const V3 up{0, 0, 1};
        for (int guard = 0; l.emit_acc >= 1 && guard < 16; ++guard) {
            l.emit_acc -= 1;
            V3 d;
            if (rng.uni() < .75)
                d = rng.cone(unit(l.n * (rng.uni() < .5 ? 1. : -1.) + up * .4), 28);
            else
                d = rng.cone({0, 0, -1}, 50);
            spawn_spark(now, l.p, d * rng.range(1.5, 3.8), rng.range(.22, .55), rng.range(.0064, .0096), l.floor,
                        l.has_floor, 0, now);
        }
        if (cfg.embers)
            for (int guard = 0; l.ember_acc >= 1 && guard < 4; ++guard) {
                l.ember_acc -= 1;
                spawn_spark(now, l.p, rng.cone(up, 80) * rng.range(.5, 1.4), rng.range(.8, 1.3), .012, l.floor,
                            l.has_floor, 0, now, true);
            }
        if (now >= l.next_smoke) {
            l.next_smoke = now + .35;
            puff(now, l.p, .03f, .12f, .25f, .10f, .9);
        }
    }
    // SABERVFX03 lock_break receipt (JA reports the duelists' midpoint; no blade point is invented).
    void lock_break(double now, uint32_t a, uint32_t b, V3 mid, bool known, RGB ca, RGB cb, double floor) {
        if (!cfg.enabled || !cfg.lock) return;
        Lock* s = nullptr;
        for (auto& l : lock)
            if (l.used && (l.owner == a || l.owner == b) && (!s || l.last > s->last)) s = &l;
        if (!s)
            for (auto& l : lock)
                if (l.used && length(l.target - mid) < 2.5 && (!s || l.last > s->last)) s = &l;
        V3 p = mid;
        if (s && now - s->last <= lock_break_point_ms * .001)
            p = s->p;
        else if (s)
            p.z = s->p.z;
        else if (known)
            p.z = mid.z + .6;
        if (!finite(p)) return;
        ClashIn in{};
        in.p = p;
        in.n = s ? s->n : V3{0, 0, 1};
        in.a = s ? s->a : ca;
        in.b = s ? s->b : cb;
        in.floor = s && s->has_floor ? s->floor : floor;
        ++n.breaks;
        burst(now, in, 1.35, 1.2, 40, 1.4);
        if (cfg.lock_break_ring) {
            Ring& r = new_ring();
            r.born = now;
            r.p = p;
            r.r0 = .10f;
            r.r1 = .95f;
            r.dur = .18f;
            r.thick = .06f;
            r.alpha = .35f;
            r.rgb = warm;
        }
        if (s) {
            s->ending = true;
            s->end_t = now - lock_fade_ms * .001;
            ++n.lock_end;
        } // the burst replaces the glare at once
    }
    // DEFLECT13M (VFX01 DEFLECT: velocity = the reflected bolt) ----
    void deflect(double now, V3 p, V3 out, double latency) {
        if (!cfg.enabled || !cfg.deflect || !cfg.legacy_deflect || cfg.legacy_deflect_gain <= 0) return;
        if (last_deflect >= 0 && now - last_deflect <= deflect_dedupe_ms * .001 &&
            length(p - last_deflect_p) <= deflect_dedupe_m)
            return;
        const bool k2 = last_k2_deflect >= 0 && now - last_k2_deflect <= deflect_join_ms * .001 &&
                        length(p - last_k2_deflect_p) <= deflect_join_m;
        deflect_fx(now, p, out, latency, (k2 ? 1.2 : 1.) * cfg.deflect_gain * std::min(2., cfg.legacy_deflect_gain),
                   12);
        last_deflect = now;
        last_deflect_p = p;
    }
    void deflect_fx(double now, V3 p, V3 out, double latency, double k, int base) {
        const double lat = std::min(latency_cap_s, std::max(0., latency)), t = now - lat;
        const V3 dir = unit(out, V3{0, 0, 1});
        ++n.deflect;
        if (flash_on()) {
            const int i = new_flash();
            Flash& f = flash[i];
            f.type = f_deflect;
            f.born = t;
            f.p = p;
            f.dir = dir;
            f.scale = float(k);
            f.rim_rgb = blend2({1.f, .30f, .18f}, .5, warm, .5);
            f.core_rgb = {1.f, 1.f, 1.f};
            last_deflect_flash = i;
        }
        if (sparks_on()) {
            const int count = std::max(4, int(std::lround(rng.spread(base, 2) * spark_gain() * std::min(1.5, k))));
            for (int i = 0; i < count; ++i)
                spawn_spark(t, p, rng.cone(dir, 30) * rng.range(3, 6.5), rng.range(.18, .40), rng.range(.007, .010),
                            qnan(), false, lat, now);
        }
    }
    // FX01 Outcome::Deflect (K2 verdict). A JA deflect within 150 ms gets a top-up; otherwise remember it for 150 ms.
    void deflect_verified(double now, V3 p) {
        if (!cfg.enabled || !cfg.deflect) return;
        ++n.deflect_k2;
        if (last_deflect >= 0 && now - last_deflect <= deflect_join_ms * .001 &&
            length(p - last_deflect_p) <= deflect_join_m) {
            if (last_deflect_flash >= 0 && flash[last_deflect_flash].type == f_deflect)
                flash[last_deflect_flash].scale *= 1.2f;
            if (sparks_on())
                for (int i = 0; i < 4; ++i)
                    spawn_spark(now, last_deflect_p,
                                rng.cone(flash[std::max(0, last_deflect_flash)].dir, 35) * rng.range(3, 6),
                                rng.range(.18, .35), .008, qnan(), false, 0, now);
            return;
        }
        last_k2_deflect = now;
        last_k2_deflect_p = p;
    }
    // SCORCH13M (own persistent pool) ----
    void wall(double now, V3 p, V3 nrm, V3 sweep, bool joined, V3 prev, double latency) {
        if (!cfg.enabled || !cfg.scorch || !cfg.legacy_scorch || cfg.legacy_scorch_gain <= 0) return;
        const double lat = std::min(latency_cap_s, std::max(0., latency)), t = now - lat;
        const V3 nn = unit(nrm, V3{0, 0, 1});
        Scorch& s = scorch[ch++ % scorch_cap];
        if (s.used) ++n.limited;
        s = {};
        s.used = true;
        s.born = t;
        s.n = nn;
        s.width = float(cfg.scorch_width_m);
        s.phase = float(rng.uni());
        s.joined = joined && finite(prev) && length(p - prev) <= 1.2 && length(p - prev) > .002;
        s.a = s.joined ? prev : p;
        s.b = p;
        ++n.scorch;
        n.scorch_joined += s.joined;
        if (cfg.scorch_sparks && sparks_on()) {
            const V3 sw = unit(sweep, V3{0, 0, 0});
            const V3 refl = sw - nn * (2 * dot(sw, nn));
            const V3 base = unit(refl + nn * .5, nn);
            const bool floor = nn.z > .7;
            const int count = std::max(2, int(std::lround(rng.spread(6, 2) * spark_gain())));
            for (int i = 0; i < count; ++i)
                spawn_spark(t, p + nn * .01, rng.cone(base, 40) * rng.range(1.5, 4.), rng.range(.25, .6),
                            rng.range(.007, .010), p.z, floor, lat, now);
        }
        if (flash_on()) {
            const int i = new_flash();
            Flash& f = flash[i];
            f.type = f_dab;
            f.born = t;
            f.p = p + nn * .01;
            f.scale = 1;
            f.rim_rgb = {1.f, .55f, .15f};
            f.core_rgb = {1.f, .9f, .6f};
        }
        const bool continuous = last_wall >= 0 && t - last_wall <= wall_continuous_s;
        last_wall = t;
        if (continuous && (last_wall_smoke < 0 || t - last_wall_smoke >= wall_smoke_gap_s)) {
            last_wall_smoke = t;
            puff(t, p + nn * .02, .03f, .14f, .30f, .10f, 1.1);
        } else if (!continuous)
            last_wall_smoke = t;
    }
    // IGNITE13M (third person; persistent pool so sabervfx01::clear never wipes a fresh flare) ----
    void ignite_fx(double now, V3 emitter, V3 dir, RGB blade, bool retract) {
        if (!cfg.enabled || !cfg.ignite) return;
        Flash& f = ignite[ih++ % ignite_cap];
        if (f.type) ++n.limited;
        f = {};
        f.type = retract ? f_retract : f_ignite;
        f.born = now;
        f.p = emitter + unit(dir) * (retract ? .02 : .05);
        f.dir = unit(dir);
        f.roll = float(rng.range(0, 2 * pi));
        f.rim_rgb = blend2(blade, .6, {1.f, 1.f, 1.f}, .4);
        f.core_rgb = {1.f, 1.f, 1.f};
        f.scale = 1;
        retract ? ++n.retract : ++n.ignite;
    }

    // quad layout ----
    struct Ctx {
        const View& v;
        double size_k;
        float alpha_k;
        bool fp;
    };
    static void put(float (&c)[4], RGB rgb, float a) {
        c[0] = rgb.r;
        c[1] = rgb.g;
        c[2] = rgb.b;
        c[3] = a;
    }
    double depth(const View& v, V3 p) const { return dot(p - v.eye, v.forward); }
    float near_fade(const View& v, V3 p) const {
        if (!v.fp) return 1;
        return float(smoothstep(cfg.fp_near0_m, cfg.fp_near1_m, depth(v, p)));
    }
    double clamp_px(const View& v, V3 p, double r, double min_px, double max_px) const {
        const double d = depth(v, p);
        if (d <= v.near_m || v.focal_px <= 0) return r;
        const double px = r * v.focal_px / d;
        return px < min_px ? min_px * d / v.focal_px : px > max_px ? max_px * d / v.focal_px : r;
    }
    template <class Sink>
    void billboard(Sink& sink, const View& v, unsigned cell, V3 c, double r, double roll, RGB rgb, float a,
                   uint8_t blend, double min_px, double max_px, bool pull = true) const {
        if (a <= 0.004f || r <= 0) return;
        const double d = depth(v, c);
        if (d <= v.near_m) return;
        if (pull)
            c = c -
                v.forward *
                    std::min(.6 * r,
                             .4 * d); // pulled toward the eye so bodies do not cut it; the pixel clamp is applied after
        r = clamp_px(v, c, r, min_px, max_px);
        const double cr = std::cos(roll), sr = std::sin(roll);
        const V3 x = (v.right * cr + v.up * sr) * r, y = (v.up * cr - v.right * sr) * r;
        Quad q{};
        q.blend = blend;
        q.v[0] = c - x - y;
        q.v[1] = c + x - y;
        q.v[2] = c + x + y;
        q.v[3] = c - x + y;
        uv(q, cell);
        for (auto& k : q.c) put(k, rgb, a);
        sink(q);
    }
    template <class Sink>
    void stretched(Sink& sink, const View& v, unsigned cell, V3 c, V3 axis, double half_len, double half_w, RGB rgb,
                   float a, uint8_t blend, double max_len_px, double min_w_px) const {
        if (a <= 0.004f || half_len <= 0) return;
        const double d = depth(v, c);
        if (d <= v.near_m) return;
        const V3 to_eye = unit(v.eye - c);
        V3 ax = unit(axis - to_eye * dot(axis, to_eye), v.right);
        const V3 side = unit(cross(ax, to_eye), v.up);
        half_len = clamp_px(v, c, half_len, 0, max_len_px);
        half_w = clamp_px(v, c, half_w, min_w_px, 1e9);
        Quad q{};
        q.blend = blend;
        q.v[0] = c - ax * half_len - side * half_w;
        q.v[1] = c + ax * half_len - side * half_w;
        q.v[2] = c + ax * half_len + side * half_w;
        q.v[3] = c - ax * half_len + side * half_w;
        uv_along(q, cell);
        for (auto& k : q.c) put(k, rgb, a);
        sink(q);
    }
    template <class Sink>
    void plane(Sink& sink, unsigned cell, V3 c, V3 nrm, double r, RGB rgb, float a, uint8_t blend, bool offset) const {
        if (a <= 0.004f || r <= 0) return;
        const V3 nn = unit(nrm);
        const V3 x = unit(cross(nn, std::fabs(nn.z) > .8 ? V3{1, 0, 0} : V3{0, 0, 1})) * r,
                 y = cross(nn, x * (1 / r)) * r;
        Quad q{};
        q.blend = blend;
        q.offset = offset;
        q.v[0] = c - x - y;
        q.v[1] = c + x - y;
        q.v[2] = c + x + y;
        q.v[3] = c - x + y;
        uv(q, cell);
        for (auto& k : q.c) put(k, rgb, a);
        sink(q);
    }
    template <class Sink>
    void strip(Sink& sink, unsigned cell, V3 a0, V3 b0, V3 nrm, double half_w, RGB rgb, float a, uint8_t blend,
               bool offset) const {
        if (a <= 0.004f) return;
        const V3 along = unit(b0 - a0, V3{1, 0, 0});
        const V3 side = unit(cross(unit(nrm), along)) * half_w;
        Quad q{};
        q.blend = blend;
        q.offset = offset;
        q.v[0] = a0 - side;
        q.v[1] = a0 + side;
        q.v[2] = b0 + side;
        q.v[3] = b0 - side;
        float u0, v0, u1, v1;
        cell_rect(cell, u0, v0, u1, v1);
        const float vm = (v0 + v1) * .5f;
        q.uv[0][0] = u0;
        q.uv[0][1] = vm;
        q.uv[1][0] = u1;
        q.uv[1][1] = vm;
        q.uv[2][0] = u1;
        q.uv[2][1] = vm;
        q.uv[3][0] = u0;
        q.uv[3][1] = vm; // across-profile only
        for (auto& k : q.c) put(k, rgb, a);
        sink(q);
    }
    template <class Sink>
    void annulus(Sink& sink, const View& v, V3 c, double r, double thick, RGB rgb, float a) const {
        if (a <= 0.004f || r <= 0) return;
        const double d = depth(v, c);
        if (d <= v.near_m) return;
        float u0, v0, u1, v1;
        cell_rect(c_core, u0, v0, u1, v1);
        const float uc = (u0 + u1) * .5f, vc = (v0 + v1) * .5f;
        // The OUTER edge obeys the rim cap like every billboard (first person fp_rim_px, third person 2.5x); radius and
        // band width shrink together so the ring keeps its shape.
        {
            const double out = r + thick, capped = clamp_px(v, c, out, 0, cfg.fp_rim_px * (v.fp ? 1. : 2.5));
            if (capped < out) {
                const double k = capped / out;
                r *= k;
                thick *= k;
            }
        }
        const double rin = std::max(0., r - thick), rout = r + thick;
        for (int i = 0; i < 24; ++i) {
            const double a0 = i * 2 * pi / 24, a1 = (i + 1) * 2 * pi / 24;
            const V3 d0 = v.right * std::cos(a0) + v.up * std::sin(a0),
                     d1 = v.right * std::cos(a1) + v.up * std::sin(a1);
            for (int band = 0; band < 2; ++band) {
                const double ra = band ? r : rin, rb = band ? rout : r;
                const float aa = band ? a : 0.f, ab = band ? 0.f : a;
                Quad q{};
                q.blend = 1;
                q.v[0] = c + d0 * ra;
                q.v[1] = c + d1 * ra;
                q.v[2] = c + d1 * rb;
                q.v[3] = c + d0 * rb;
                for (auto& t : q.uv) {
                    t[0] = uc;
                    t[1] = vc;
                }
                put(q.c[0], rgb, aa);
                put(q.c[1], rgb, aa);
                put(q.c[2], rgb, ab);
                put(q.c[3], rgb, ab);
                sink(q);
            }
        }
    }
    static void uv(Quad& q, unsigned cell) {
        float u0, v0, u1, v1;
        cell_rect(cell, u0, v0, u1, v1);
        q.uv[0][0] = u0;
        q.uv[0][1] = v0;
        q.uv[1][0] = u1;
        q.uv[1][1] = v0;
        q.uv[2][0] = u1;
        q.uv[2][1] = v1;
        q.uv[3][0] = u0;
        q.uv[3][1] = v1;
    }
    static void uv_along(Quad& q, unsigned cell) { // cell v axis (-1 tail.. +1 head) along the quad's long axis
        float u0, v0, u1, v1;
        cell_rect(cell, u0, v0, u1, v1);
        q.uv[0][0] = u0;
        q.uv[0][1] = v0;
        q.uv[1][0] = u0;
        q.uv[1][1] = v1;
        q.uv[2][0] = u1;
        q.uv[2][1] = v1;
        q.uv[3][0] = u1;
        q.uv[3][1] = v0;
    }

    template <class Sink> void flash_quads(Sink& sink, const View& v, const Flash& f, double now, double fps) const {
        const double age = now - f.born;
        if (age < 0) return;
        const double s = f.scale * fps * cfg.flash_gain * std::min(2., cfg.legacy_flash_gain);
        const float nf = near_fade(v, f.p);
        const double kc =
            v.fp ? 1 : 2.5; // third-person caps are 2.5x the first-person caps (camera pressed against a clash)
        const double core_px = cfg.fp_core_px * kc, rim_px = cfg.fp_rim_px * kc, streak_px = cfg.fp_streak_px * kc;
        auto fade = [&](double dur, double a0) { return age >= dur ? 0.f : float(a0 * (1 - age / dur) * nf); };
        auto ease = [&](double dur) {
            const double t = clamp01(age / dur);
            return float((1 - t) * (1 - t) * nf);
        };
        switch (f.type) {
            case f_full:
            case f_minor: {
                const bool full = f.type == f_full;
                if (full && (!v.fp || cfg.fp_air_glow))
                    billboard(sink, v, c_halo, f.p, .85 * s * cfg.air_glow_gain, 0, f.rim_rgb,
                              fade(.100, .16 * std::min(1., cfg.air_glow_gain)), 1, 0, rim_px * 2.2);
                billboard(sink, v, c_halo, f.p, .30 * s * f.rim, 0, f.rim_rgb, fade(.110, .70), 1, 0, rim_px);
                if (full && (!v.fp || cfg.fp_streak))
                    stretched(sink, v, c_streak, f.p, v.right, .42 * s, .045 * s, f.rim_rgb, fade(.090, .50), 1,
                              streak_px, 6);
                if (full)
                    billboard(sink, v, c_star, f.p, .16 * s, f.roll, {1.f, .95f, .85f}, fade(.060, .80), 1, 0, rim_px);
                billboard(sink, v, c_core, f.p, .07 * s, 0, f.core_rgb, ease(.075), 1, 9, core_px);
                break;
            }
            case f_parry:
                billboard(sink, v, c_halo, f.p, .30 * s * f.rim, 0, f.rim_rgb, fade(.120, .55), 1, 0, rim_px);
                billboard(sink, v, c_core, f.p, .07 * s, 0, f.core_rgb, ease(.080), 1, 7, core_px);
                break;
            case f_deflect: {
                const float k = float(std::min(1.5, double(f.scale)));
                if (!v.fp || cfg.fp_air_glow)
                    billboard(sink, v, c_halo, f.p, .5 * fps, 0, f.rim_rgb, fade(.070, .12 * k), 1, 0, rim_px * 1.6);
                billboard(sink, v, c_halo, f.p, .20 * fps * k, 0, f.rim_rgb, fade(.080, .75), 1, 0, rim_px);
                stretched(sink, v, c_spark, f.p + f.dir * (.3 * .225 * fps * k), f.dir, .225 * fps * k, .05 * fps,
                          {1.f, .85f, .55f}, fade(.070, .8), 1, streak_px, 4);
                billboard(sink, v, c_core, f.p, .055 * fps, 0, f.core_rgb, fade(.080, 1), 1, 8, core_px);
                break;
            }
            case f_dab:
                billboard(sink, v, c_core, f.p, .025 * fps, 0, f.core_rgb, fade(.120, .9), 1, 3, core_px);
                break;
            case f_ignite:
                billboard(sink, v, c_star, f.p, .13 * fps, f.roll, f.rim_rgb, fade(.140, .9), 1, 0, rim_px);
                billboard(sink, v, c_core, f.p, .04 * fps, 0, f.core_rgb, fade(.140, .9), 1, 4, core_px);
                break;
            case f_retract:
                billboard(sink, v, c_core, f.p, .03 * fps, 0, f.rim_rgb, fade(.070, .9), 1, 3, core_px);
                break;
            default: break;
        }
    }
    // Emits every quad of the current frame in pass order: (1) alpha + polygon offset: scorch dark; (2) alpha: smoke
    // and the spark contrast underlay; (3) additive: scorch heat, floor glow, rings, flashes, lock glare, sparks,
    // embers, ignite.
    template <class Sink>
    void build(double now, const View& v, Sink&& sink, bool transient = true, bool persistent = true) const {
        const double fps = v.fp ? cfg.fp_scale : 1.;
        const RGB dark{.05f, .035f, .03f};
        const float sg = float(std::min(1., cfg.legacy_scorch_gain));
        if (persistent)
            for (const auto& s : scorch) {
                if (!s.used) continue;
                const double age = now - s.born;
                const float a = scorch_dark(age, cfg.scorch_life_s) * sg;
                if (a <= 0) continue;
                // Cell 7 core is |u|<.2 of the half width: half width 2.5 w gives a w-wide dark core and a ~2.7 w soft edge.
                const V3 o = s.n * cfg.scorch_offset_m;
                // Joined segments are strips only (no per-joint caps: overlapping caps drew dark beads); a chain starts
                // with the single-contact blob of its first point.
                if (s.joined)
                    strip(sink, c_line, s.a + o, s.b + o, s.n, s.width * 2.5, dark, .85f * a, 0,
                          cfg.scorch_poly_offset);
                else
                    plane(sink, c_blob, s.b + o, s.n, s.width * 1.9, dark, .80f * a, 0, cfg.scorch_poly_offset);
            }
        if (transient) {
            for (const auto& m : smoke) {
                if (!m.used) continue;
                const double age = now - m.born, t = age / m.life;
                if (t < 0 || t >= 1) continue;
                const double r = m.r0 + (m.r1 - m.r0) * std::sqrt(t);
                const float a =
                    float(m.peak * (age < m.peak_t ? age / m.peak_t : 1 - (age - m.peak_t) / (m.life - m.peak_t)) *
                          near_fade(v, m.p));
                billboard(sink, v, c_smoke, m.p + V3{0, 0, m.rise * age}, r * fps, m.roll + age * .6,
                          {.42f, .40f, .38f}, a, 0, 0, 1e9, false);
            }
            // Contrast layer for bright arenas (13l: additive orange / white vanished on the near-white floor).
            // Alpha-blended dark warm fringes, wider than the additive layer they sit under; on a dark scene they
            // darken nothing visible. Tuned by the CPU proof (MDVFX's .30 / 1.7x underlay gave no pixel 0.15 darker
            // than a white background).
            if (cfg.contrast) {
                for (const auto& s : spark) {
                    if (!s.kind) continue;
                    const double t = (now - s.born) / s.life;
                    const float a = spark_alpha(t) * .55f * near_fade(v, s.p);
                    if (s.kind == k_spark)
                        spark_quad(sink, v, s, t, fps, 2.4, {.30f, .08f, .015f}, a, 0);
                    else
                        billboard(sink, v, c_halo, s.p, .03 * fps, 0, {.30f, .08f, .015f}, a * .6f, 0, 4, 20, false);
                }
                for (const auto& f : flash) {
                    if (f.type != f_full && f.type != f_minor && f.type != f_parry && f.type != f_deflect) continue;
                    const double age = now - f.born;
                    if (age < 0 || age >= .11) continue;
                    const double s = f.scale * fps * cfg.flash_gain * std::min(2., cfg.legacy_flash_gain) *
                                     (f.type == f_deflect ? .7
                                      : f.type == f_full  ? 1.
                                                          : .6);
                    billboard(sink, v, c_halo, f.p, .42 * s, 0, {.30f, .10f, .02f},
                              float(.30 * (1 - age / .11)) * near_fade(v, f.p), 0, 0,
                              (v.fp ? 1. : 2.5 * 1.3) * cfg.fp_rim_px);
                }
            }
        }
        if (persistent)
            for (const auto& s : scorch) {
                if (!s.used) continue;
                RGB h;
                const double age = now - s.born;
                float a = scorch_heat(age, cfg.scorch_glow_s, h) * sg;
                if (a <= 0) continue;
                a *= flicker(now, s.phase, 9, .85f);
                const V3 o = s.n * (cfg.scorch_offset_m + .001);
                const double hw = s.width * 2.9; // ~.030 m visible hot core for the default .026 m line
                if (s.joined) {
                    strip(sink, c_line, s.a + o, s.b + o, s.n, hw, h, a, 1, cfg.scorch_poly_offset);
                    if (age < .5)
                        strip(sink, c_line, s.a + o, s.b + o, s.n, hw * 2.2, h, a * .25f * float(1 - age / .5), 1,
                              cfg.scorch_poly_offset);
                }
                if (!s.joined) plane(sink, c_halo, s.b + o, s.n, s.width * 1.7, h, a * .8f, 1, cfg.scorch_poly_offset);
            }
        if (transient) {
            for (const auto& g : glow) {
                if (!g.used) continue;
                const double age = now - g.born;
                if (age < 0 || age >= g.life) continue;
                plane(sink, c_halo, g.p, {0, 0, 1}, g.radius * fps, g.rgb, float(g.alpha * (1 - age / g.life)), 1,
                      false);
            }
            for (const auto& l : lock) {
                if (!l.used) continue;
                const float fade = l.ending ? float(1 - clamp01((now - l.end_t) / (lock_fade_ms * .001))) : 1.f;
                if (fade <= 0) continue;
                const float gain = float(cfg.lock_glare_gain * std::min(2., cfg.legacy_lock_gain));
                const RGB col = blend2(mix(l.a, l.b, .5), .5, warm, .5);
                if (l.has_floor && l.p.z - l.floor <= 2.2)
                    plane(sink, c_halo, {l.p.x, l.p.y, l.floor + .01}, {0, 0, 1},
                          (1.1 + .4 * std::max(0., l.p.z - l.floor)) * fps, blend2({1.f, .62f, .30f}, .6, col, .4),
                          float((.12 + .08 * (l.flick - .75) / .4) * fade * cfg.floor_glow_gain *
                                (cfg.floor_glow ? 1 : 0)),
                          1, false);
                const float nf = near_fade(v, l.p);
                const double kc = v.fp ? 1 : 2.5;
                billboard(sink, v, c_halo, l.p, .22 * fps * l.flick, 0, col, .35f * fade * nf * gain, 1, 0,
                          cfg.fp_rim_px * kc);
                billboard(sink, v, c_star, l.p, .20 * fps * l.flick, l.roll, col, .65f * fade * nf * gain, 1, 0,
                          cfg.fp_rim_px * kc);
                billboard(sink, v, c_core, l.p, .06 * fps, 0, {1.f, .97f, .9f}, .9f * fade * nf, 1, 8,
                          cfg.fp_core_px * kc);
            }
            for (const auto& r : ring) {
                if (!r.used) continue;
                const double t = (now - r.born) / r.dur;
                if (t < 0 || t >= 1) continue;
                const double full = (r.r1 + r.thick) * fps,
                             k = full > 0 ? clamp_px(v, r.p, full, 0, cfg.fp_rim_px * (v.fp ? 1. : 2.5)) / full : 1.;
                annulus(sink, v, r.p, (r.r0 + (r.r1 - r.r0) * (1 - (1 - t) * (1 - t))) * fps * k, r.thick * fps * k,
                        r.rgb, float(r.alpha * (1 - t)) * near_fade(v, r.p));
            }
            for (const auto& f : flash)
                if (f.type) flash_quads(sink, v, f, now, fps);
            for (const auto& s : spark) {
                if (!s.kind) continue;
                const double t = (now - s.born) / s.life;
                float a = spark_alpha(t) * near_fade(v, s.p);
                // Ember: cell 1 bright core is .22 of the radius, so R = .027 m shows a ~.012 m ember (min 5 px, max 18
                // px R).
                if (s.kind == k_ember) {
                    a *= flicker(now, s.phase, s.hz, .75f);
                    billboard(sink, v, c_core, s.p, .027 * fps, 0, spark_rgb(std::min(1., t * .8 + .2)), a, 1, 5, 18,
                              false);
                } else
                    spark_quad(sink, v, s, t, fps, 1., spark_rgb(t), a, 1);
            }
        }
        if (persistent && (!v.fp || cfg.ignite_fp))
            for (const auto& f : ignite)
                if (f.type) flash_quads(sink, v, f, now, 1.);
    }
    template <class Sink>
    void spark_quad(Sink& sink, const View& v, const Spark& s, double t, double fps, double wk, RGB rgb, float a,
                    uint8_t blend) const {
        if (a <= 0.004f) return;
        const double sp = length(s.v);
        const double len = std::min(.14, std::max(.025, sp * .022)) * fps;
        const V3 ax = unit(s.v, V3{0, 0, -1});
        const double d = depth(v, s.p);
        if (d <= v.near_m) return;
        // Cell 0: alpha > .5 for |u| < .25, so the quad half width is twice the visible width. The pixel floor (1.6 px)
        // and cap (6 px) act on the visible width; the head sits at cell v = +.7, placed on the particle.
        const double wv = clamp_px(v, s.p, s.width * fps, 1.7, 6.), h = wv * 2 * wk,
                     half = len * .6 + h; // 1.7 px at the head keeps >= 1.6 px along the streak
        stretched(sink, v, c_spark, s.p - ax * (.7 * half), ax, half, h, rgb, a, blend, 1e9, 0);
        (void)t;
    }
};
static_assert(sizeof(Spark) <= 128 && sizeof(Scorch) <= 128, "CLASH13M fixed storage stays small");
}
