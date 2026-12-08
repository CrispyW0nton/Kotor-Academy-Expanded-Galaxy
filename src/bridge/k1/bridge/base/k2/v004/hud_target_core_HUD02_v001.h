// Pointer-free targeting, hysteresis and compact-panel layout. K2 metres.
#pragma once
#include "../../protocol/kja_combat_CB01_v001.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kja_hud02 {
constexpr uint32_t none = KJA_ITEM_NONE;
struct Key {
    uint32_t id = none, generation = 0;
};
inline bool operator==(Key a, Key b) {
    return a.id == b.id && a.generation == b.generation;
}
inline bool operator!=(Key a, Key b) {
    return !(a == b);
}
inline Key key(const kja_cb_entity& e) {
    return {e.object_id, e.generation};
}
inline bool finite(kja_vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
inline kja_vec3 sub(kja_vec3 a, kja_vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline float dot(kja_vec3 a, kja_vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline kja_vec3 add_scaled(kja_vec3 a, kja_vec3 b, float s) {
    return {a.x + b.x * s, a.y + b.y * s, a.z + b.z * s};
}
// Conservative centre-to-centre fallback limits. These assist selection only; JA contact detection remains the
// authority on whether an attack actually hits.
inline float fallback_range(uint32_t weapon) {
    if (weapon == KJA_W_NONE) return 1.25f;
    if (weapon == KJA_W_SHORT) return 1.5f;
    if (kja_blade_class(weapon)) return 2.f;
    return weapon >= KJA_W_PISTOL && weapon <= KJA_W_GRENADE ? 2.8f : 0.f;
}
struct View {
    kja_vec3 origin{}, forward{}, feet{};
    float fallback_m = 2.f;
};
inline bool valid(const View& v) {
    const float d = dot(v.forward, v.forward);
    return finite(v.origin) && finite(v.forward) && finite(v.feet) && d > .81f && d < 1.21f &&
           std::isfinite(v.fallback_m) && v.fallback_m >= 0 && v.fallback_m <= 3.f;
}
struct Metric {
    int kind = 3;
    float score = 0, depth = 0;
    bool eligible() const { return kind < 3; }
};
// A vertical capsule avoids preferring feet when the crosshair is on a torso/head. Direct ray/capsule hits win by entry
// depth; otherwise 3 degrees around the body. Held targets get 4.5 degrees, but never survive death, generation loss or
// a bad view.

// Exact current006 Souls rows only. These are wide/short quadrupeds or a >12m boss, outside the humanoid capsule
// assumptions below. Selection uses a finite cylinder with source-measured height, not new combat/collision dimensions.
// Build intake MUST guard each row's label/type/model against SOURCE_INTERFACE.
inline bool exact_creature_metric(const View& view, const kja_cb_entity& e, bool held, Metric& m) {
    float h = 0.f;
    const uint32_t row = e.reserved;
    if (row == 18579u && (std::fabs(e.radius - 2.43f) < .015f || std::fabs(e.radius - 2.16f) < .015f) &&
        std::fabs(e.height - 2.6f) < .015f)
        h = 2.72923017f;
    else if (row == 18586u && (std::fabs(e.radius - 1.70f) < .015f || std::fabs(e.radius - 1.50f) < .015f) &&
             std::fabs(e.height - 1.8f) < .015f)
        h = 2.99099957f;
    else if (row == 724u && std::fabs(e.radius - 1.f) < .015f && std::fabs(e.height - 2.931f) < .02f)
        h = 2.99099957f; // BORHEK_GP1110 current row
    else if (row == 18583u && std::fabs(e.radius - 4.f) < .015f && std::fabs(e.height - 5.f) < .015f)
        h = 13.7490465f;
    else
        return false;
    if (!valid(view) || e.object_id == none || !e.generation || !(e.flags & KJA_CB_ALIVE) || e.hp <= 0 ||
        !finite(e.feet))
        return true;
    const kja_vec3 d = add_scaled({}, view.forward, 1.f / std::sqrt(dot(view.forward, view.forward)));
    const kja_vec3 q = sub(view.origin, e.feet), fd = sub(e.feet, view.feet);
    if (dot(fd, fd) > 1600.f || dot(d, sub(add_scaled(e.feet, {0, 0, 1}, h * .5f), view.origin)) <= 0) return true;
    const float r = e.radius, A = d.x * d.x + d.y * d.y, B = q.x * d.x + q.y * d.y, C = q.x * q.x + q.y * q.y - r * r;
    float hit = 1e30f;
    auto offer = [&](float t) {
        if (t >= 0.f && t < hit) {
            const float z = q.z + t * d.z;
            if (z >= 0.f && z <= h) hit = t;
        }
    };
    if (C <= 0.f && q.z >= 0.f && q.z <= h) hit = 0.f;
    const float disc = B * B - A * C;
    if (A > 1e-8f && disc >= 0.f) {
        const float root = std::sqrt(disc);
        offer((-B - root) / A);
        offer((-B + root) / A);
    }
    if (std::fabs(d.z) > 1e-8f)
        for (float z : {0.f, h}) {
            const float t = (z - q.z) / d.z;
            const float x = q.x + t * d.x, y = q.y + t * d.y;
            if (x * x + y * y <= r * r) offer(t);
        }
    if (hit < 1e29f) {
        m.kind = 0;
        m.score = m.depth = hit;
        return true;
    }
    // Same angular hysteresis as the normal picker, applied to this cylinder's nearest height on the view ray. No
    // behind-camera/long-range fallback.
    const kja_vec3 centre = sub(add_scaled(e.feet, {0, 0, 1}, h * .5f), view.origin);
    const float t = dot(d, centre);
    if (t <= 0.f) return true;
    const kja_vec3 at = add_scaled(q, d, t);
    const float xy = std::max(0.f, std::sqrt(at.x * at.x + at.y * at.y) - r);
    const float zz = at.z < 0.f ? -at.z : at.z > h ? at.z - h : 0.f;
    const float angle = std::sqrt(xy * xy + zz * zz) / t;
    if (angle <= (held ? .0787017f : .0524078f)) {
        m.kind = 1;
        m.score = angle;
        m.depth = t;
    }
    return true;
}

inline Metric metric(const View& view, const kja_cb_entity& e, bool held = false) {
    Metric m;
    if (exact_creature_metric(view, e, held, m)) return m;
    if (!valid(view) || e.object_id == none || !e.generation || !(e.flags & KJA_CB_ALIVE) || e.hp <= 0 ||
        !finite(e.feet) || !std::isfinite(e.radius) || !std::isfinite(e.height) || e.radius <= 0 || e.radius > 3 ||
        e.height < 2 * e.radius || e.height > 12)
        return m;
    const kja_vec3 d = add_scaled({}, view.forward, 1.f / std::sqrt(dot(view.forward, view.forward)));
    const kja_vec3 a = sub(add_scaled(e.feet, {0, 0, 1}, e.radius), view.origin);
    const float length = e.height - 2 * e.radius, da = dot(d, a), denom = 1 - d.z * d.z;
    const float u = denom > .00001f ? std::clamp((d.z * da - a.z) / denom, 0.f, length) : 0.f;
    const kja_vec3 p = add_scaled(a, {0, 0, 1}, u);
    const float t = dot(d, p);
    const auto feet_delta = sub(e.feet, view.feet);
    const float distance2 = dot(feet_delta, feet_delta);
    if (distance2 > 40.f * 40.f || dot(d, sub(add_scaled(e.feet, {0, 0, 1}, e.height * .5f), view.origin)) <= 0)
        return m;
    if (t > 0) {
        const auto perpendicular = add_scaled(p, d, -t);
        const float r2 = dot(perpendicular, perpendicular);
        const float gap = std::max(0.f, std::sqrt(r2) - e.radius);
        m.depth = t;
        if (r2 <= e.radius * e.radius) {
            m.kind = 0;
            m.score = std::max(0.f, t - std::sqrt(e.radius * e.radius - r2));
            return m;
        }
        const float angle = gap / t;
        if (angle <= (held ? .0787017f : .0524078f)) {
            m.kind = 1;
            m.score = angle;
            return m;
        }
    }
    // Conservative nearby fallback: at most 3 m, +/-45 horizontal degrees, and <=1.5 m elevation difference. Never
    // reaches a hostile behind the PC.
    const float horizontal = feet_delta.x * feet_delta.x + feet_delta.y * feet_delta.y;
    const float forward_xy = feet_delta.x * d.x + feet_delta.y * d.y;
    const float view_xy = d.x * d.x + d.y * d.y;
    if (view.fallback_m > 0 && distance2 <= view.fallback_m * view.fallback_m && std::fabs(feet_delta.z) <= 1.5f &&
        forward_xy > 0 && view_xy > .1f && forward_xy * forward_xy >= .5f * horizontal * view_xy) {
        m.kind = 2;
        m.score = distance2;
        m.depth = std::sqrt(distance2);
    }
    return m;
}
inline bool better(Metric a, Key ak, Metric b, Key bk) {
    if (a.kind != b.kind) return a.kind < b.kind;
    if (a.score != b.score) return a.score < b.score;
    if (a.depth != b.depth) return a.depth < b.depth;
    return ak.id < bk.id;
}
inline bool decisive(Metric challenger, Metric held) {
    if (challenger.kind != held.kind) return challenger.kind < held.kind;
    if (challenger.kind == 0) return challenger.score + .6f < held.score;
    if (challenger.kind == 1) return challenger.score + .004f < held.score * .75f;
    return challenger.score + .25f < held.score * .8f;
}
struct Picker {
    Key selected{}, pending{};
    uint32_t epoch = 0;
    uint64_t since = 0, last_ms = 0;
    void reset() {
        selected = {};
        pending = {};
        since = 0;
    }
    Key step(const View& view, const kja_cb_entity* entities, uint32_t count, uint32_t context, uint64_t ms) {
        if (epoch != context || ms < last_ms) {
            reset();
            epoch = context;
        }
        last_ms = ms;
        if (!context || !valid(view) || count > KJA_CB_ENTITIES || (!entities && count)) {
            reset();
            return selected;
        }
        Key best{};
        Metric bm, hm;
        bool have_held = false;
        for (uint32_t i = 0; i < count; ++i) {
            const auto k = key(entities[i]);
            const auto m = metric(view, entities[i]);
            if (m.eligible() && better(m, k, bm, best)) {
                best = k;
                bm = m;
            }
            if (k == selected) {
                hm = metric(view, entities[i], true);
                have_held = hm.eligible();
            }
        }
        if (!have_held) {
            selected = best;
            pending = {};
            since = 0;
            return selected;
        }
        if (best.id == none || best == selected || !decisive(bm, hm)) {
            pending = {};
            since = 0;
            return selected;
        }
        if (best != pending) {
            pending = best;
            since = ms;
        } else if (ms - since >= 120) {
            selected = best;
            pending = {};
            since = 0;
        }
        return selected;
    }
};
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};
inline bool overlap(Rect a, Rect b) {
    return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
}
struct Layout {
    Rect panel{}, name{}, bar{}, keepout{};
    bool shown = false;
};
inline Layout layout(float head_x, float head_y, int screen_w, int screen_h, int font_h) {
    Layout l;
    if (!std::isfinite(head_x) || !std::isfinite(head_y) || screen_w < 320 || screen_h < 240 || screen_w > 16384 ||
        screen_h > 16384 || head_x < 0 || head_y < 0 || head_x > screen_w || head_y > screen_h)
        return l;
    const float scale = std::clamp(screen_h / 1080.f, .75f, 1.5f);
    const int width = int(220 * scale), gap = int(12 * scale), bar_h = int(12 * scale), margin = 8;
    const int nh = std::clamp(font_h, 14, 64), height = nh + bar_h + 4;
    l.keepout = {screen_w / 2 - int(40 * scale), screen_h / 2 - int(40 * scale), int(80 * scale), int(80 * scale)};
    l.panel = {std::clamp(int(head_x) - width / 2, margin, screen_w - width - margin),
               std::clamp(int(head_y) - height - gap, margin, screen_h - height - margin), width, height};
    if (overlap(l.panel, l.keepout)) l.panel.y = l.keepout.y - height - gap;
    if (l.panel.y < margin || overlap(l.panel, l.keepout)) return l;
    l.name = {0, 0, width, nh};
    l.bar = {0, nh + 4, width, bar_h};
    l.shown = true;
    return l;
}
// layout_top: the fixed place under the menu icon row (top right; in his 1920 x 1080 recording the row ends about 69 px
// down and is about 456 px wide): centred right_px from the right edge (0 = screen centre), y_px down.
inline Layout layout_top(int screen_w, int screen_h, int font_h, int y_px, int right_px) {
    Layout l;
    if (screen_w < 320 || screen_h < 240 || screen_w > 16384 || screen_h > 16384) return l;
    const float scale = std::clamp(screen_h / 1080.f, .75f, 1.5f);
    const int width = int(320 * scale), bar_h = int(14 * scale), margin = 8;
    const int nh = std::clamp(font_h, 14, 64), height = nh + bar_h + 4;
    const int cx = right_px > 0 ? screen_w - right_px : screen_w / 2;
    l.panel = {std::clamp(cx - width / 2, margin, screen_w - width - margin),
               std::clamp(y_px, margin, screen_h - height - margin), width, height};
    l.name = {0, 0, width, nh};
    l.bar = {0, nh + 4, width, bar_h};
    l.shown = true;
    return l;
}
// layout_always: above the head; a head outside the screen is clamped to the edge instead of dropping the box; a head
// that cannot be projected (behind the camera) uses the fixed top place. Never returns a hidden box on a sane screen
// size.
inline Layout layout_always(bool projected, float head_x, float head_y, int screen_w, int screen_h, int font_h,
                            int y_px, int right_px) {
    if (projected && std::isfinite(head_x) && std::isfinite(head_y) && screen_w >= 320 && screen_h >= 240 &&
        screen_w <= 16384 && screen_h <= 16384) {
        const Layout l = layout(std::clamp(head_x, 0.f, float(screen_w)), std::clamp(head_y, 0.f, float(screen_h)),
                                screen_w, screen_h, font_h);
        if (l.shown) return l;
    }
    return layout_top(screen_w, screen_h, font_h, y_px, right_px);
}
// Pure boundary policy, shared by the bridge and fixtures. Cosmetic debounce must never keep targeting active after a
// real ownership/pause/Classic/script handoff.
inline bool allowed(bool enabled, bool requested, bool active, bool foreground, bool paused, bool gui, bool script,
                    uint32_t mode, uint32_t owner) {
    return enabled && requested && active && foreground && !paused && !gui && !script && mode == KJA_COMBAT_ACTION &&
           owner == KJA_OWNER_JA;
}
}
