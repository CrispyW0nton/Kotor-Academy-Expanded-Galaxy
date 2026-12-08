// Included at global scope by sabervfx_cut_bridge_SABERVFX03_v003.inl (after SABERVFX01). Emission:
// saberspray13m::body_hit, called ONLY from the SCORE13L accepted body-hit path (score13l_body_v003.inl, i.e. after K2
// accepted a damaging saber result and SABERVFX01 admitted its hit burst). Drawing: from sabervfx03b::draw inside the
// SABERVFX01 world overlay, textured through kja_sabervfx05_gl::render (scoped GL state, restored) or, when that scope
// refuses, as untextured discs. No native object, no K2 effect, no gameplay state, no allocation; a fixed 256-particle
// pool.
//  * The config line prints hook=SCORE13L_body_v003 only when score13l_body_v003.inl was compiled before this file (it
//    defines KJA_SABERBODY13M_SPRAY_HOOK), else hook=absent; the same word goes to the compile log through #pragma
//    message.
//  * body_hit takes flags (bit0 = incoming: the attacker is not the player). With saberspray_fp_guard=1 (default) smoke
//    puffs of incoming hits are not drawn within 1.5 m of the camera, so a hit on the player in first person puts no
//    black puff over the view; Third person (camera about 2.5 m or more away) is unchanged.
#ifdef KJA_SABERBODY13M_SPRAY_HOOK
#define KJA_SABERSPRAY13M_HOOK_TEXT "hook=" KJA_SABERBODY13M_SPRAY_HOOK
#else
#define KJA_SABERSPRAY13M_HOOK_TEXT "hook=absent"
#endif
#pragma message("SABERBODY13M SABERSPRAY13M " KJA_SABERSPRAY13M_HOOK_TEXT)
#include "saberspray_policy_SABERBODY13M_v001.h"
namespace saberspray13m {
using namespace kja_saberbody13m;
bool enabled = true, body_on = true, droid_on = true;
Gains gains{};
float stretch = 1;
Pool pool{};
Rng rng{};
unsigned char atlas[atlas_size * atlas_size * 4]{};
bool atlas_ready = false;
unsigned last_kind = 0;
uint32_t emits = 0;
bool fp_guard = true;
constexpr float fp_guard_m = 1.5f;
bool incoming[pool_size]{};
unsigned guard_last = 0;
uint32_t guarded = 0;
double seconds() {
    const auto f = kja::frequency();
    return f ? double(kja::now()) / double(f) : 0;
}
void clear() {
    pool.clear();
    for (auto& b : incoming) b = false;
}
bool any() {
    return enabled && pool.live(seconds()) > 0;
}
void body_hit(uint32_t seq, float x, float y, float z, float nx, float ny, float nz, const char* model,
              unsigned flags) {
    if (!enabled) return;
    const V3 p{x, y, z};
    if (!finite3(p)) return;
    const bool droid = droid_model(model);
    if (droid ? !droid_on : !body_on) return;
    const bool measured =
        std::isfinite(nx) && std::isfinite(ny) && std::isfinite(nz) && (nx != 0 || ny != 0 || nz != 0);
    const V3 n = measured ? unit3({nx, ny, nz}, {0, 0, 1}) : V3{0, 0, 1};
    rng.s ^= seq * 2654435761u + 0x6d2b79f5u;
    if (!rng.s) rng.s = 1;
    const double now = seconds();
    const unsigned h0 = pool.head;
    const unsigned count = droid ? spawn_droid(pool, now, p, n, rng, gains) : spawn_body(pool, now, p, n, rng, gains);
    ++emits;
    for (unsigned h = h0; h != pool.head; ++h)
        incoming[h % pool_size] = (flags & 1u) != 0; // the slots this emission took
    const unsigned kind = droid ? 2u : 1u;
    if (kind != last_kind) {
        last_kind = kind; // log on change of spray kind only
        log("SABERSPRAY13M emit v002 kind=%s seq=%u particles=%u total_emits=%u overwritten=%u route=SCORE13L_accepted_body_hit model=%s normal=%s incoming=%u",
            droid ? "droid_saber_cut" : "body_blood_sparks2", seq, count, emits, pool.overwritten,
            model && *model ? model : "-", measured ? "MESHCOLL_triangle" : "fallback_up", flags & 1u);
    }
}
V3 v3(kja_fpmuzzle::V v) {
    return {float(v.x), float(v.y), float(v.z)};
}
void vtx(V3 p) {
    glVertex3f(p.x, p.y, p.z);
}
void quad(V3 c, V3 a, V3 b, unsigned tile) {
    float s0, t0, s1, t1;
    tile_rect(tile, s0, t0, s1, t1);
    glTexCoord2f(s0, t0);
    vtx(sub(sub(c, a), b));
    glTexCoord2f(s1, t0);
    vtx(sub(add(c, a), b));
    glTexCoord2f(s1, t1);
    vtx(add(add(c, a), b));
    glTexCoord2f(s0, t1);
    vtx(add(sub(c, a), b));
}
// Untextured fallback: a soft radial fan (centre colour -> transparent rim), as SABERVFX01's disc.
void fan(V3 c, V3 a, V3 b, float r, float g, float bl, float alpha) {
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(r, g, bl, alpha);
    vtx(c);
    glColor4f(r, g, bl, 0);
    for (int i = 0; i <= 10; ++i) {
        const float x = i * 6.2831853f / 10;
        vtx(add(c, add(mul(a, std::cos(x)), mul(b, std::sin(x)))));
    }
    glEnd();
}
// Camera-facing axes of one particle: (a = half extent along its motion or rotation, b = half width), centre c.
bool shape(const Particle& x, float t, V3 eye, V3 right, V3 up, V3& c, V3& a, V3& b) {
    c = position_at(x, t);
    const V3 view = unit3(sub(c, eye), {0, 1, 0});
    const float size = size_at(x, t);
    if (x.kind == Smoke || x.kind == Steam) {
        const float ang = (x.rot0 + x.drot * t) * .0174532925f, cs = std::cos(ang), sn = std::sin(ang);
        a = mul(add(mul(right, cs), mul(up, sn)), size);
        b = mul(sub(mul(up, cs), mul(right, sn)), size);
        return true;
    }
    V3 dir = x.kind == Line ? x.tip : velocity_at(x, t);
    dir = sub(dir, mul(view, dot3(dir, view)));
    const float speed = len3(dir);
    const V3 along = speed > 1e-4f ? mul(dir, 1 / speed) : right;
    const V3 across = unit3(cross3(view, along), up);
    float half = size;
    if (x.kind == Spark)
        half = size + stretch * len3(velocity_at(x, t)) * (1.f / 60.f);
    else if (x.kind == Tail) {
        half = std::fmax(size, .5f * length_at(x, t));
        c = sub(c, mul(along, half));
    } else if (x.kind == Line) {
        half = .5f * len3(x.tip);
        c = add(x.p0, mul(x.tip, .5f));
    }
    a = mul(along, half);
    b = mul(across, size);
    return finite3(c) && finite3(a) && finite3(b);
}
void draw(const kja_fpmuzzle::Camera& cam, bool textured) {
    if (!enabled) return;
    const double now = seconds();
    const V3 eye = v3(cam.eye), fwd = unit3(v3(cam.forward), {0, 1, 0});
    const V3 right = unit3(cross3(fwd, {0, 0, 1}), {1, 0, 0}), up = unit3(cross3(right, fwd), {0, 0, 1});
    unsigned held = 0;
    for (unsigned pass = 0; pass < 2; ++pass) {
        const Blend want = pass == 0 ? Alpha : Additive; // smoke under sparks
        glBlendFunc(GL_SRC_ALPHA, want == Alpha ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE);
        if (textured) glBegin(GL_QUADS);
        for (auto& x : pool.p) {
            if (x.kind == None || x.blend != want) continue;
            const float t = float(now - x.born) - x.delay;
            if (t >= x.life) {
                x = Particle{};
                continue;
            }
            if (t < 0) continue;
            const float alpha = alpha_at(x, t);
            if (alpha <= .003f) continue;
            V3 c, a, b;
            if (!shape(x, t, eye, right, up, c, a, b)) continue;
            const float dist = len3(sub(c, eye));
            if ((x.cull > 0 && dist > x.cull) || dist < .12f)
                continue; // JKA cullrange; never a sprite inside the camera
            // Near-camera fade (first person: a hit on the player's own body must not put a 0.5 m smoke puff over the
            // view).
            const bool puff = x.kind == Smoke || x.kind == Steam;
            if (puff && fp_guard && dist < fp_guard_m && incoming[unsigned(&x - pool.p)]) {
                ++held;
                continue;
            } // S2: hit on the player, puff at the camera
            const float nearf = puff ? (dist - .3f) / .7f : (dist - .15f) / .25f;
            const float shown = alpha * (nearf < 0 ? 0 : nearf > 1 ? 1 : nearf);
            if (shown <= .003f) continue;
            if (textured) {
                glColor4f(x.r, x.g, x.b, shown);
                quad(c, a, b, puff ? 1u : 0u);
            } else
                fan(c, a, b, x.r, x.g, x.b, shown * (x.blend == Alpha ? .8f : 1.f));
        }
        if (textured) glEnd();
    }
    const unsigned held_now = held ? 1u : 0u;
    if (held) ++guarded;
    if (held_now != guard_last) {
        guard_last = held_now; // log on change only
        log("SABERSPRAY13M fp_guard v002 holding=%u puffs=%u frames=%u near_m=%.1f", held_now, held, guarded,
            fp_guard_m);
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
}
void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"kja", L"saberspray13m", 1, ini) != 0;
    body_on = GetPrivateProfileIntW(L"kja", L"saberspray_body", 1, ini) != 0;
    droid_on = GetPrivateProfileIntW(L"kja", L"saberspray_droid", 1, ini) != 0;
    auto number = [&](const wchar_t* key, const wchar_t* def, double lo, double hi) {
        wchar_t text[48]{};
        GetPrivateProfileStringW(L"kja", key, def, text, 48, ini);
        const double v = wcstod(text, nullptr);
        return float(std::isfinite(v) ? std::clamp(v, lo, hi) : wcstod(def, nullptr));
    };
    fp_guard = GetPrivateProfileIntW(L"kja", L"saberspray_fp_guard", 1, ini) != 0;
    gains.spark = number(L"saberspray_spark_gain", L"1", 0, 2);
    gains.smoke = number(L"saberspray_smoke_gain", L"1", 0, 2);
    stretch = number(L"saberspray_stretch", L"1", 0, 3);
    if (!atlas_ready) {
        make_atlas(atlas);
        atlas_ready = true;
    }
    clear();
    last_kind = 0;
    guard_last = 0;
    guarded = 0;
    log("SABERSPRAY13M config v002 enabled=%d body=%d droid=%d spark_gain=%.2f smoke_gain=%.2f stretch=%.2f fp_guard=%d/%.1fm pool=%u units_per_m=36 source=JKA_blood_sparks2+saber_cut_parameters tex=procedural_atlas_128 " KJA_SABERSPRAY13M_HOOK_TEXT,
        int(enabled), int(body_on), int(droid_on), gains.spark, gains.smoke, stretch, int(fp_guard), fp_guard_m,
        pool_size);
}
}
