#pragma once
// Pure policy, no engine calls; offline-tested by tests_BLASTER13N_v001.cpp. K2 keeps every roll: this file only
// decides how an ALREADY DECIDED K2 verdict is presented (hit flash, miss fly-past or splash beside the target, deflect
// ricochet) and which K2 bolt colour family a K2 bolt model belongs to.
#include <cstdint>
#include <cmath>
#include <cstring>
#include <cctype>
namespace kja_blaster13n {
struct V3 {
    double x = 0, y = 0, z = 0;
};
inline V3 add(V3 a, V3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V3 sub(V3 a, V3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V3 mul(V3 a, double s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline double dot(V3 a, V3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V3 cross(V3 a, V3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double len(V3 a) {
    return std::sqrt(dot(a, a));
}
inline bool finite(V3 a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
inline bool unit(V3 a, V3& out) {
    const double n = len(a);
    if (!(n > 1e-6) || !std::isfinite(n)) return false;
    out = mul(a, 1. / n);
    return true;
}

// K2 bolt families. K2's ammunitiontypes.2da (Model0 / Model1 = the power-blast bolt): 1 Blaster w_laserfire_r (red), 2
// Ion w_laserfire_b (blue), 3 Disruptor w_laserfire_w (white), 4 Sonic w_laserfire_s, 5 Bowcaster w_laserfire_bc
// (green); power-blast bolts w_lfire_pb_<x>1. Baseitems.2da ammunitiontype: blaster pistol / heavy / hold-out / carbine
// / rifle / repeating blaster / mining lasers = 1, ion blaster / rifle = 2, disruptor pistol / rifle and heavy
// repeating blaster = 3, sonic pistol / rifle = 4, bowcaster = 5. The family is read from the bolt model K2 itself
// spawns, so each weapon keeps its own native bolt and colour; the JKA layers only take that colour.
enum class Bolt : unsigned { Red, Blue, White, Sonic, Green, Unknown, Count };
inline Bolt bolt_kind(const char* model) {
    if (!model || !*model) return Bolt::Unknown;
    char low[17]{};
    size_t n = strnlen(model, 16);
    for (size_t i = 0; i < n; ++i) low[i] = char(std::tolower(static_cast<unsigned char>(model[i])));
    if (!strncmp(low, "bo_", 3)) return Bolt::Red; // Basilisk turbolaser / nose barrage
    const char* tail = strrchr(low, '_');
    if (!tail || !tail[1]) return Bolt::Unknown;
    ++tail;
    char key[8]{};
    size_t k = 0;
    for (; tail[k] && k < 7; ++k) {
        if (std::isdigit(static_cast<unsigned char>(tail[k]))) break;
        key[k] = tail[k];
    }
    if (tail[k] && !std::isdigit(static_cast<unsigned char>(tail[k]))) return Bolt::Unknown; // longer than 7 letters
    if (!strcmp(key, "r")) return Bolt::Red;
    if (!strcmp(key, "b")) return Bolt::Blue;
    if (!strcmp(key, "w")) return Bolt::White;
    if (!strcmp(key, "s")) return Bolt::Sonic;
    if (!strcmp(key, "bc") || !strcmp(key, "g")) return Bolt::Green;
    return Bolt::Unknown;
}
inline const char* bolt_name(Bolt b) {
    static const char* n[] = {"red", "blue", "white", "sonic", "green", "unknown"};
    return unsigned(b) < 6 ? n[unsigned(b)] : "?";
}
struct Rgb {
    float r = 1, g = 1, b = 1;
};
// Default tints (INI blaster13n_tint_<family>=R,G,B in 0..255): close to the K2 textures JC_FX_Laser_R1/B1/W1/G1; the
// sonic bolt (texture Fx_laser_01) has no obvious hue in the model.
inline Rgb default_tint(Bolt b) {
    switch (b) {
        case Bolt::Red: return {1.f, .22f, .12f};
        case Bolt::Blue: return {.32f, .6f, 1.f};
        case Bolt::White: return {.86f, .9f, 1.f};
        case Bolt::Sonic: return {1.f, .86f, .5f};
        case Bolt::Green: return {.3f, 1.f, .32f};
        default: return {1.f, .62f, .3f};
    }
}
inline bool parse_rgb(const char* text, Rgb& out) {
    if (!text) return false;
    int r = -1, g = -1, b = -1;
    char extra = 0;
    if (sscanf_s(text, "%d,%d,%d%c", &r, &g, &b, &extra, 1) != 3) return false;
    if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) return false;
    out = {r / 255.f, g / 255.f, b / 255.f};
    return true;
}

// Deterministic per-shot variation (skill rule: chosen once per accepted shot, never re-randomised per render pass).
inline uint32_t mix(uint32_t h) {
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return h;
}
inline double frac(uint32_t h) {
    return double(h >> 8) * (1. / 16777216.);
}
inline double range(uint32_t& seed, double lo, double hi) {
    seed = mix(seed + 0x9e3779b9u);
    return lo + (hi - lo) * frac(seed);
}

// How a K2 verdict on a blaster contact is presented. Result = K2's native result (CB01 detail.result), or the two
// bridge codes the hook passes for contacts K2 never rolled: 0 = TEMPO01 defended (presented as MISS, natural 0) and -2
// = MESHCOLL01 triangle miss (the bolt touched the coarse capsule but no triangle of the body).
enum class Present { Default, Hit, Crit, Miss, Deflect };
inline Present classify(int result) {
    if (result == 1 || result == 3) return Present::Hit;
    if (result == 2) return Present::Crit;
    if (result == 0 || result == -2 || (result >= 4 && result <= 6)) return Present::Miss;
    if (result == 8 || result == 9) return Present::Deflect;
    return Present::Default;
}
inline const char* present_name(Present p) {
    static const char* n[] = {"default", "hit", "crit", "miss", "deflect"};
    return n[unsigned(p)];
}

// Verdict ledger: the combat stream (ticked before VFX01 each frame) records every presented blaster verdict; a held
// VFX01 IMPACT of the same shooter takes the nearest unused verdict within max_dist metres and max_age ms.
struct Verdict {
    bool used = false;
    uint64_t ms = 0;
    uint32_t attacker = 0, target = 0;
    V3 point{};
    int result = 0, damage = 0;
    bool killed = false;
    uint32_t projectile = 0, visualEpoch = 0;
    uint64_t visualSession = 0;
    V3 aim{};
    double travel = 0;
    bool aimed = false;
};
struct Ledger {
    Verdict v[32]{};
    unsigned next = 0;
    void clear() {
        for (auto& x : v) x = Verdict{};
        next = 0;
    }
    void add(uint64_t now_ms, uint32_t attacker, uint32_t target, V3 point, int result, int damage,
             bool killed = false) {
        Verdict& x = v[next++ % 32];
        x = {};
        x.ms = now_ms;
        x.attacker = attacker;
        x.target = target;
        x.point = point;
        x.result = result;
        x.damage = damage;
        x.killed = killed;
    }
    int match(uint32_t owner, V3 at, uint64_t now_ms, uint64_t max_age_ms, double max_dist) const {
        int best = -1;
        double best_d = max_dist;
        for (int i = 0; i < 32; ++i) {
            const Verdict& x = v[i];
            if (x.projectile || !x.ms || x.used || x.attacker != owner || now_ms < x.ms || now_ms - x.ms > max_age_ms)
                continue;
            const double d = len(sub(x.point, at));
            if (d <= best_d) {
                best_d = d;
                best = i;
            }
        }
        return best;
    }
};

// Is a bolt impact point inside (or within margin of) a creature capsule? Only such impacts wait for a verdict; wall
// and floor impacts present at once (no added latency).
inline bool near_capsule(V3 p, V3 feet, double radius, double height, double margin) {
    if (!(radius > 0) || !(height > 0)) return false;
    const double dz = p.z - feet.z;
    if (dz < -margin || dz > height + margin) return false;
    const double dx = p.x - feet.x, dy = p.y - feet.y;
    return std::sqrt(dx * dx + dy * dy) <= radius + margin;
}

// MISS, fly-past: the bolt leaves the body silhouette on the side it touched and carries on, turned outward by a few
// degrees. P = contact point, dir = bolt direction (unit), center = body axis point at p's height, radius = body
// radius.
inline bool flypast(V3 p, V3 dir, V3 center, double radius, uint32_t seed, V3& start, V3& out_dir) {
    V3 d{};
    if (!unit(dir, d) || !finite(p) || !finite(center)) return false;
    V3 off = sub(p, center);
    off = sub(off, mul(d, dot(off, d))); // lateral offset from the axis, perpendicular to the bolt
    V3 side{};
    if (!unit(off, side)) {
        V3 up{0, 0, 1};
        if (!unit(cross(d, up), side)) side = {1, 0, 0};
        if (frac(mix(seed)) < .5) side = mul(side, -1.);
    }
    const double clear = (radius > 0 && radius < 3 ? radius : .35) + .12;
    uint32_t s = seed;
    const double lift = range(s, -.06, .10), turn = std::tan(range(s, 4., 9.) * 3.14159265358979 / 180.);
    start = add(add(center, mul(side, clear)), mul(d, dot(sub(p, center), d)));
    start.z = p.z + lift;
    V3 nd = add(d, mul(side, turn));
    nd.z += range(s, -.02, .03);
    return unit(nd, out_dir) && finite(start);
}
// MISS, splash: the bolt dives into the floor beside the target's feet, a little in front or behind.
inline bool splash_point(V3 p, V3 dir, V3 feet, double radius, uint32_t seed, V3& out) {
    V3 d{};
    if (!unit(dir, d) || !finite(feet)) return false;
    V3 flat{d.x, d.y, 0};
    V3 f{};
    if (!unit(flat, f)) f = {1, 0, 0};
    V3 side{-f.y, f.x, 0};
    uint32_t s = seed ^ 0x51ed270bu;
    const double lateral = ((radius > 0 && radius < 3) ? radius : .35) + range(s, .30, .75);
    const double sign = frac(mix(s)) < .5 ? -1. : 1.;
    const double along = range(s, -.4, 1.1);
    out = add(add(feet, mul(side, lateral * sign)), mul(f, along));
    out.z = feet.z + .02;
    (void)p;
    return finite(out);
}
// DEFLECT (K2 result 8/9, the defender's own Jedi deflection): a ricochet back and up, away from the shooter.
inline bool deflect_dir(V3 dir, uint32_t seed, V3& out) {
    V3 d{};
    if (!unit(dir, d)) return false;
    V3 up{0, 0, 1}, side{};
    if (!unit(cross(d, up), side)) side = {1, 0, 0};
    uint32_t s = seed ^ 0x2545f491u;
    const double back = range(s, .35, .85), lat = range(s, -1., 1.), rise = range(s, .25, .7);
    V3 r = add(add(mul(d, -back), mul(side, lat)), mul(up, rise));
    return unit(r, out);
}
struct Config {
    bool enabled = true, muzzle = true, glow = true, impacts = true, misses = true, incoming = true, deflects = true,
         viewmodel_draw = false;
    unsigned hold_ms = 120, splash_pct = 40, flypast_ms = 320, scorch_ms = 4000;
    unsigned muzzle_pct = 100, glow_pct = 100, impact_pct = 100;
    Rgb tint[unsigned(Bolt::Count)]{};
    Config() {
        for (unsigned i = 0; i < unsigned(Bolt::Count); ++i) tint[i] = default_tint(Bolt(i));
    }
};
inline unsigned clamp_pct(int v, unsigned lo, unsigned hi) {
    return v < int(lo) ? lo : v > int(hi) ? hi : unsigned(v);
}
}
