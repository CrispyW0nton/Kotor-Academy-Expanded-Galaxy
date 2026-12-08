#pragma once
// Pure planner: turns the current droid family, viewport, target and clock into a bounded draw list (triangles with
// per-vertex RGBA, 1 px lines, text). No GL, no native reads; the bridge glue droid_optics_native_DROIDEYE01_v001.inl
// draws the list in the GUI pass BEFORE the native HUD (the kja_hud02 underlay seam), so HUD04's minimal KOTOR HUD, the
// crosshair and the HUD03 selector stay on top and readable. Rules (design QW6): every alpha x strength_pct/100;
// nothing opaque (alpha <= max_alpha); no repeating flash; scanlines skip the bottom HUD band; readouts in the top
// corners only, refreshed at 4 Hz; damage static 120-200 ms at alpha 0.15, at most 2 per second. Coordinates are GL
// viewport pixels, y up (as fpv01_crosshair's ortho). Every geometry number is ASSUMED (live tune).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
namespace kja_droideye {
// kja_playdroid::Family (PLAYDROID01): organic, utility, assassin, protocol, mining, droid.
enum class Style : uint8_t { off, utility, assassin, protocol, mining, generic };
inline const char* style_name(Style s) {
    static const char* n[] = {"off", "utility", "assassin", "protocol", "mining", "generic"};
    return n[int(s)];
}
inline const char* family_name(uint32_t f) {
    static const char* n[] = {"organic", "utility", "assassin", "protocol", "mining", "droid"};
    return f < 6 ? n[f] : "unknown";
}
inline Style style_for_family(uint32_t f) {
    switch (f) {
        case 1: return Style::utility;
        case 2: return Style::assassin;
        case 3: return Style::protocol;
        case 4: return Style::mining;
        case 5: return Style::generic;
        default: return Style::off;
    }
}
// "auto" (or empty/unknown) = by family; otherwise the named style for every droid family.
inline Style parse_style(const char* s) {
    if (!s) return Style::off;
    for (int i = 1; i <= 5; ++i)
        if (!_stricmp(s, style_name(Style(i)))) return Style(i);
    return Style::off; // off here means "auto"
}
struct Config {
    bool enabled = false;      // [kja] fp_droid_optics (0 = exact rollback)
    int strength_pct = 70;     // [kja] fp_droid_optics_strength_pct (0..100)
    bool scanlines = true;     // [kja] fp_droid_optics_scanlines
    bool readouts = true;      // [kja] fp_droid_optics_readouts
    Style forced = Style::off; // [kja] fp_droid_optics_style (auto = off here)
};
inline Style resolve(const Config& c, uint32_t family) {
    if (!c.enabled || family == 0 || family > 5) return Style::off;
    return c.forced != Style::off ? c.forced : style_for_family(family);
}
// Gate: a PLAYDROID01 droid family is controlled, live first person wants the FP HUD, no K2 GUI over the view.
inline bool active(const Config& c, bool droid_controlled, bool fp_hud, bool gui_open) {
    return c.enabled && c.strength_pct > 0 && droid_controlled && fp_hud && !gui_open;
}
struct Look {
    float rgb[3];
    float tint_a;
    float edge_a, feather;
    int scan_px;
    float scan_a;
    bool triangles;
    const char* title;
};
inline Look look(Style s) {
    switch (s) {
        case Style::utility: return {{.55f, .85f, 1.f}, .08f, .30f, .12f, 3, .05f, false, "T3-M4 OPTIC // SYS NOMINAL"};
        case Style::assassin: return {{1.f, .45f, .25f}, .08f, .30f, .04f, 4, .06f, true, "HK TARGETING: ACTIVE"};
        case Style::protocol: return {{1.f, .82f, .45f}, .07f, .28f, .12f, 4, .04f, false, "PROTOCOL SENSOR // ONLINE"};
        case Style::mining:
            return {{1.f, .70f, .20f}, .07f, .30f, .05f, 4, .04f, false, "MINING OPTIC // DENSITY SCAN"};
        case Style::generic: return {{.55f, 1.f, .65f}, .07f, .28f, .08f, 4, .04f, false, "OPTIC FEED // NOMINAL"};
        default: return {{1, 1, 1}, 0, 0, 0, 0, 0, false, ""};
    }
}
constexpr float max_alpha = .45f; // nothing opaque
// draw list ------------------------------------------------------------------------------------------------------
struct Vtx {
    float x, y, r, g, b, a;
};
enum class Kind : uint8_t { tris, lines, text };
struct Prim {
    Kind kind = Kind::tris;
    uint32_t first = 0, count = 0;
    float x = 0, y = 0, rgba[4]{};
    int px = 0, align = 0;
    char text[64]{};
};
struct DrawList {
    static constexpr unsigned max_v = 12288, max_p = 48;
    Vtx v[max_v];
    Prim p[max_p];
    unsigned nv = 0, np = 0;
    bool overflow = false;
    void clear() {
        nv = np = 0;
        overflow = false;
    }
    Prim* begin(Kind k) {
        if (np >= max_p) {
            overflow = true;
            return nullptr;
        }
        Prim& q = p[np++];
        q = Prim{};
        q.kind = k;
        q.first = nv;
        return &q;
    }
    bool vtx(Prim* q, float x, float y, const float* rgb, float a) {
        if (!q || nv >= max_v) {
            overflow = true;
            return false;
        }
        v[nv++] = {x, y, rgb[0], rgb[1], rgb[2], std::clamp(a, 0.f, max_alpha)};
        ++q->count;
        return true;
    }
    void text(const char* s, float x, float y, int px, int align, const float* rgb, float a) {
        Prim* q = begin(Kind::text);
        if (!q) return;
        strncpy_s(q->text, s, _TRUNCATE);
        q->x = x;
        q->y = y;
        q->px = px;
        q->align = align;
        q->rgba[0] = rgb[0];
        q->rgba[1] = rgb[1];
        q->rgba[2] = rgb[2];
        q->rgba[3] = std::clamp(a, 0.f, 1.f);
    }
};
// camera projection for target brackets ---------------------------------------------------------------------------
struct V3 {
    double x = 0, y = 0, z = 0;
};
struct Camera {
    V3 pos{}, fwd{1, 0, 0}, left{0, 1, 0}, up{0, 0, 1};
    double vfov_deg = 0;
};
inline double dot(V3 a, V3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
// World point -> viewport pixel (y up). False when behind the eye or the camera is unusable.
inline bool project(const Camera& c, int w, int h, V3 p, float& px, float& py) {
    if (w <= 0 || h <= 0 || !(c.vfov_deg > 1) || !(c.vfov_deg < 170)) return false;
    const V3 d{p.x - c.pos.x, p.y - c.pos.y, p.z - c.pos.z};
    const double z = dot(d, c.fwd);
    if (!(z > .05)) return false;
    const double tv = std::tan(c.vfov_deg * 3.14159265358979323846 / 360), th = tv * double(w) / h;
    const double x = -dot(d, c.left) / (z * th), y = dot(d, c.up) / (z * tv);
    if (!std::isfinite(x) || !std::isfinite(y)) return false;
    px = float((x * .5 + .5) * w);
    py = float((y * .5 + .5) * h);
    return true;
}
struct Target {
    bool valid = false;
    uint32_t id = 0;
    bool droid = false;
    V3 feet{};
    double range_m = 0;
};
struct FrameIn {
    int w = 0, h = 0;
    double now = 0;
    Style style = Style::off;
    Camera cam{};
    Target target{};
    int hp = -1;
    float band_frac = .14f; // bottom HUD band (HUD04 backdrop height unknown here: the bottom 14%)
};
struct State {
    Style style = Style::off;
    uint32_t target = 0;
    double target_t0 = -1, lock_t0 = -1;
    char left[64]{}, right[64]{};
    double text_t = -1;
    int last_hp = -1;
    double static_t0 = -1, static_dur = 0;
    uint32_t seed = 0x9e3779b9u;
    unsigned statics = 0, locks = 0, plans = 0;
    void reset() { *this = State{}; }
};
inline uint32_t lcg(uint32_t& s) {
    s = s * 1664525u + 1013904223u;
    return s >> 8;
}
// Readout text (4 Hz). Target names are not read natively: the HUD02 native panel already shows the name; the optics
// show the classification, the range and (HK) the threat.
inline void readouts(Style s, const Target& t, char* left, size_t ln, char* right, size_t rn) {
    snprintf(left, ln, "%s", look(s).title);
    if (!t.valid) {
        snprintf(right, rn, "%s", s == Style::assassin ? "NO TARGET" : "TGT --");
        return;
    }
    const double r = std::clamp(t.range_m, 0.0, 999.0);
    switch (s) {
        case Style::assassin:
            snprintf(right, rn, "%s  RNG %.1f m  THREAT %s", t.droid ? "DROID" : "MEATBAG", r, r <= 6 ? "HIGH" : "LOW");
            break;
        case Style::utility: snprintf(right, rn, "TGT LOCK  RNG %.1f m", r); break;
        case Style::protocol: snprintf(right, rn, "SUBJECT %s  RNG %.1f m", t.droid ? "DROID" : "ORGANIC", r); break;
        case Style::mining: snprintf(right, rn, "DENSITY SCAN  RNG %.1f m", r); break;
        default: snprintf(right, rn, "TARGET  RNG %.1f m", r); break;
    }
}
// Ring between two closed paths of n points each (inner alpha ai, outer alpha ao).
inline void ring(DrawList& dl, Prim* q, const float* ix, const float* iy, const float* ox, const float* oy, int n,
                 const float* rgb, float ai, float ao) {
    for (int i = 0; i < n; ++i) {
        const int j = (i + 1) % n;
        dl.vtx(q, ix[i], iy[i], rgb, ai);
        dl.vtx(q, ox[i], oy[i], rgb, ao);
        dl.vtx(q, ox[j], oy[j], rgb, ao);
        dl.vtx(q, ix[i], iy[i], rgb, ai);
        dl.vtx(q, ox[j], oy[j], rgb, ao);
        dl.vtx(q, ix[j], iy[j], rgb, ai);
    }
}
// Elliptical / rounded-rect lens: transparent inside, feathered edge, `edge` alpha beyond (out to 3x the path).
constexpr int path_n = 64;
inline void ellipse_path(float cx, float cy, float rx, float ry, float* x, float* y) {
    for (int i = 0; i < path_n; ++i) {
        const double a = 2 * 3.14159265358979323846 * i / path_n;
        x[i] = cx + rx * float(std::cos(a));
        y[i] = cy + ry * float(std::sin(a));
    }
}
inline void rrect_path(float x0, float y0, float x1, float y1, float r, float* x, float* y) {
    r = std::max(0.f, std::min(r, std::min(x1 - x0, y1 - y0) * .5f));
    const float cxs[4] = {x1 - r, x0 + r, x0 + r, x1 - r}, cys[4] = {y1 - r, y1 - r, y0 + r, y0 + r};
    const int per = path_n / 4;
    for (int c = 0; c < 4; ++c)
        for (int k = 0; k < per; ++k) {
            const double a = 3.14159265358979323846 * .5 * (c + double(k) / (per - 1));
            x[c * per + k] = cxs[c] + r * float(std::cos(a));
            y[c * per + k] = cys[c] + r * float(std::sin(a));
        }
}
inline void lens(DrawList& dl, const float* ix, const float* iy, const float* ex, const float* ey, float cx, float cy,
                 const float* rgb, float edge) {
    Prim* q = dl.begin(Kind::tris);
    if (!q) return;
    float fx[path_n], fy[path_n];
    for (int i = 0; i < path_n; ++i) {
        fx[i] = cx + (ex[i] - cx) * 4.f;
        fy[i] = cy + (ey[i] - cy) * 4.f;
    }
    const float black[3] = {0, 0, 0};
    (void)rgb;
    ring(dl, q, ix, iy, ex, ey, path_n, black, 0.f, edge);
    ring(dl, q, ex, ey, fx, fy, path_n, black, edge, edge);
}
inline void quad(DrawList& dl, Prim* q, float x0, float y0, float x1, float y1, const float* rgb, float a0,
                 float a1) { // a0 at y0, a1 at y1
    dl.vtx(q, x0, y0, rgb, a0);
    dl.vtx(q, x1, y0, rgb, a0);
    dl.vtx(q, x1, y1, rgb, a1);
    dl.vtx(q, x0, y0, rgb, a0);
    dl.vtx(q, x1, y1, rgb, a1);
    dl.vtx(q, x0, y1, rgb, a1);
}
inline void line(DrawList& dl, Prim* q, float x0, float y0, float x1, float y1, const float* rgb, float a) {
    dl.vtx(q, x0, y0, rgb, a);
    dl.vtx(q, x1, y1, rgb, a);
}
// The plan for one frame. Returns false (empty list) when the style is off or the viewport is unusable.
inline bool plan(const Config& c, const FrameIn& in, State& st, DrawList& dl) {
    dl.clear();
    ++st.plans;
    if (in.style == Style::off || in.w < 64 || in.h < 64) {
        st.style = Style::off;
        return false;
    }
    const float k = std::clamp(c.strength_pct, 0, 100) / 100.f;
    if (!(k > 0)) return false;
    const Look L = look(in.style);
    const float W = float(in.w), H = float(in.h), cx = W * .5f, cy = H * .5f;
    if (st.style != in.style) {
        st.style = in.style;
        st.text_t = -1;
    }
    // 1. tint (whole view; the HUD draws over it)
    if (Prim* q = dl.begin(Kind::tris)) quad(dl, q, 0, 0, W, H, L.rgb, L.tint_a * k, L.tint_a * k);
    // 2. lens / frame
    const float edge = L.edge_a * k;
    float ix[path_n], iy[path_n], ex[path_n], ey[path_n];
    switch (in.style) {
        case Style::
            utility: { // single round optic: ellipse 0.92 of the screen height, 12% feather; aperture ring + 4 ticks
            const float ry = .46f * H, rx = std::min(.5f * W, 1.25f * ry), f = L.feather * H;
            ellipse_path(cx, cy, rx, ry, ex, ey);
            ellipse_path(cx, cy, std::max(1.f, rx - f), std::max(1.f, ry - f), ix, iy);
            lens(dl, ix, iy, ex, ey, cx, cy, L.rgb, edge);
            if (Prim* q = dl.begin(Kind::lines)) {
                const float rr = .45f * H * .98f, a = .22f * k;
                for (int i = 0; i < path_n; ++i) {
                    const int j = (i + 1) % path_n;
                    const double a0 = 2 * 3.14159265358979323846 * i / path_n,
                                 a1 = 2 * 3.14159265358979323846 * j / path_n;
                    line(dl, q, cx + rr * float(std::cos(a0)), cy + rr * float(std::sin(a0)),
                         cx + rr * float(std::cos(a1)), cy + rr * float(std::sin(a1)), L.rgb, a);
                }
                const float t = .025f * H;
                line(dl, q, cx, cy + rr, cx, cy + rr - t, L.rgb, a);
                line(dl, q, cx, cy - rr, cx, cy - rr + t, L.rgb, a);
                line(dl, q, cx + rr, cy, cx + rr - t, cy, L.rgb, a);
                line(dl, q, cx - rr, cy, cx - rr + t, cy, L.rgb, a);
            }
            break;
        }
        case Style::assassin: { // visor slit: feathered letterbox bars, 6% top and bottom
            if (Prim* q = dl.begin(Kind::tris)) {
                const float bar = .06f * H, f = L.feather * H, black[3] = {0, 0, 0};
                quad(dl, q, 0, H - bar, W, H, black, edge, edge);
                quad(dl, q, 0, H - bar - f, W, H - bar, black, 0, edge);
                quad(dl, q, 0, 0, W, bar, black, edge, edge);
                quad(dl, q, 0, bar, W, bar + f, black, edge, 0);
            }
            break;
        }
        case Style::protocol: { // twin optics, softly merged: one wide ellipse + a faint centre seam
            const float ry = .47f * H, rx = .49f * W, f = L.feather * H;
            ellipse_path(cx, cy, rx, ry, ex, ey);
            ellipse_path(cx, cy, std::max(1.f, rx - f), std::max(1.f, ry - f), ix, iy);
            lens(dl, ix, iy, ex, ey, cx, cy, L.rgb, edge);
            if (Prim* q = dl.begin(Kind::tris)) {
                const float black[3] = {0, 0, 0}, sw = .006f * W;
                quad(dl, q, cx - sw, H * .80f, cx + sw, H, black, 0, edge * .6f);
                quad(dl, q, cx - sw, 0, cx + sw, H * .20f, black, edge * .6f, 0);
            }
            break;
        }
        case Style::mining:
        case Style::generic: { // industrial rectangle (bolts) / rounded rectangle
            const float inset = (in.style == Style::mining ? .03f : .04f) * H, f = L.feather * H,
                        r = in.style == Style::mining ? 0.f : .10f * H;
            rrect_path(inset, inset, W - inset, H - inset, r, ex, ey);
            rrect_path(inset + f, inset + f, W - inset - f, H - inset - f, std::max(0.f, r - f), ix, iy);
            lens(dl, ix, iy, ex, ey, cx, cy, L.rgb, edge);
            if (in.style == Style::mining)
                if (Prim* q = dl.begin(Kind::tris)) {
                    const float s = .012f * H, o = inset + f * .5f;
                    const float bx[4] = {o, W - o, o, W - o}, by[4] = {o, o, H - o, H - o};
                    for (int i = 0; i < 4; ++i)
                        quad(dl, q, bx[i] - s, by[i] - s, bx[i] + s, by[i] + s, L.rgb, .25f * k, .25f * k);
                }
            break;
        }
        default: break;
    }
    // 3. scanlines: every scan_px at 1080 (scaled), above the bottom HUD band only; static (no drift, no flicker)
    const float band = std::clamp(in.band_frac, 0.f, .5f) * H;
    if (c.scanlines && L.scan_px > 0)
        if (Prim* q = dl.begin(Kind::lines)) {
            const float step = std::max(2.f, std::round(L.scan_px * H / 1080.f));
            for (float y = band + step; y < H; y += step)
                if (!dl.vtx(q, 0, y, L.rgb, L.scan_a * k) || !dl.vtx(q, W, y, L.rgb, L.scan_a * k)) break;
        }
    // 4. target brackets (HUD02 target): feet and feet + 1.8 m through the written camera
    if (in.target.valid && in.target.id != st.target) {
        st.target = in.target.id;
        st.target_t0 = in.now;
        st.lock_t0 = in.now;
        ++st.locks;
    }
    if (!in.target.valid) {
        st.target = 0;
        st.target_t0 = st.lock_t0 = -1;
    }
    if (in.target.valid) {
        float x0, y0, x1, y1;
        V3 head = in.target.feet;
        head.z += 1.8;
        if (project(in.cam, in.w, in.h, in.target.feet, x0, y0) && project(in.cam, in.w, in.h, head, x1, y1)) {
            const float hgt = std::max(8.f, std::fabs(y1 - y0)), wid = std::max(8.f, hgt * .45f), bx = (x0 + x1) * .5f,
                        by0 = std::min(y0, y1), by1 = std::max(y0, y1);
            const double age = in.now - st.target_t0, lock = in.now - st.lock_t0;
            const float ease = L.triangles ? float(std::clamp(age / .15, 0.0, 1.0)) : 1.f; // 150 ms ease-in (HK)
            const float grow = 1.f + .6f * (1.f - ease), pulse = lock >= 0 && lock < .2
                                                                     ? 1.f + .6f * float(1 - lock / .2)
                                                                     : 1.f; // single 200 ms brighten
            const float a = std::min(max_alpha, .38f * k * ease * pulse);
            const float l = std::min(wid, hgt) * .25f * grow, hx = wid * .5f * grow, cyb = (by0 + by1) * .5f,
                        hy = (by1 - by0) * .5f * grow;
            const float X0 = bx - hx, X1 = bx + hx, Y0 = cyb - hy, Y1 = cyb + hy;
            if (L.triangles) {
                if (Prim* q = dl.begin(Kind::tris)) {
                    const float s = l * .6f;
                    const float tx[4][6] = {{X0, Y1, X0 + s, Y1, X0, Y1 - s},
                                            {X1, Y1, X1 - s, Y1, X1, Y1 - s},
                                            {X0, Y0, X0 + s, Y0, X0, Y0 + s},
                                            {X1, Y0, X1 - s, Y0, X1, Y0 + s}};
                    for (auto& t : tx) {
                        dl.vtx(q, t[0], t[1], L.rgb, a);
                        dl.vtx(q, t[2], t[3], L.rgb, a);
                        dl.vtx(q, t[4], t[5], L.rgb, a);
                    }
                }
                if (pulse > 1.f && c.readouts)
                    dl.text("LOCK", bx, Y1 + .02f * H, std::clamp(int(H * .018f), 12, 28), 0, L.rgb, .8f * k);
            } else if (Prim* q = dl.begin(Kind::lines)) {
                line(dl, q, X0, Y1, X0 + l, Y1, L.rgb, a);
                line(dl, q, X0, Y1, X0, Y1 - l, L.rgb, a);
                line(dl, q, X1, Y1, X1 - l, Y1, L.rgb, a);
                line(dl, q, X1, Y1, X1, Y1 - l, L.rgb, a);
                line(dl, q, X0, Y0, X0 + l, Y0, L.rgb, a);
                line(dl, q, X0, Y0, X0, Y0 + l, L.rgb, a);
                line(dl, q, X1, Y0, X1 - l, Y0, L.rgb, a);
                line(dl, q, X1, Y0, X1, Y0 + l, L.rgb, a);
            }
        }
    }
    // 5. damage static: a health drop starts 120-200 ms of noise bands at alpha 0.15, at most 2 per second
    if (in.hp >= 0) {
        if (st.last_hp >= 0 && in.hp < st.last_hp && (st.static_t0 < 0 || in.now - st.static_t0 >= .5)) {
            st.static_t0 = in.now;
            st.static_dur = .12 + .08 * double(lcg(st.seed) % 1000) / 999.0;
            ++st.statics;
        }
        st.last_hp = in.hp;
    }
    if (st.static_t0 >= 0 && in.now - st.static_t0 >= 0 && in.now - st.static_t0 < st.static_dur)
        if (Prim* q = dl.begin(Kind::tris)) {
            uint32_t s = st.seed ^ uint32_t(int64_t(in.now * 25)); // bands change every 40 ms inside the burst only
            for (int i = 0; i < 6; ++i) {
                const float y = band + float(lcg(s) % 1000) / 1000.f * (H - band),
                            hh = (.004f + .012f * float(lcg(s) % 100) / 100.f) * H;
                quad(dl, q, 0, y, W, std::min(H, y + hh), L.rgb, .15f * k, .15f * k);
            }
        }
    // 6. readouts: top corners, 4 Hz
    if (c.readouts) {
        if (st.text_t < 0 || in.now - st.text_t >= .25 || in.now < st.text_t) {
            readouts(in.style, in.target, st.left, sizeof(st.left), st.right, sizeof(st.right));
            st.text_t = in.now;
        }
        const int px = std::clamp(int(std::lround(H * .021f)), 13, 30);
        const float y = H - .045f * H, m = .03f * W;
        dl.text(st.left, m, y, px, -1, L.rgb, .85f * k);
        dl.text(st.right, W - m, y, px, 1, L.rgb, .85f * k);
    }
    return true;
}
}
