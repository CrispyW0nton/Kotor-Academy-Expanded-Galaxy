#pragma once
//  GPL-2.0-only. Pure policy: no Windows, no game; driven by tests_B2HANDZ_v002.cpp (synthetic walkmesh, the real kja_b2z
// Authority, the real Runtime gate) and tests_wok106_B2HANDZ_v002.cpp
//  perimeter stop points). Supersedes handback_z_B2HANDZ_v001.h (never include both).
//
// Evidence:
//    - T3's 0.400 m JA hull stops a median 0.057 m past the K2 walkmesh edge (the curtains are built for the 0.444 m human
//      hull). Live-off left the K2 creature at that xy, which has NO WOK face under it; K2 then reported z=0.000.
//    - The next K2->JA reverse logged native-ground-unavailable, the 1000 ms watchdog committed K2's feet anyway
//      (watchdog-plain), JA was handed z=0 (9.345 m under the hangar slab) and fell forever (106PER #101-#103, 001EBO #44).
//  One decision (decide) serves three call sites:
//    1. JA->K2 edge (Guard::frame/check; every edge where JA stops driving the body: F10 off, GUI, dialogue, cutscene, party
//       switch): the creature JA drove is checked; off-mesh or on another floor -> snapped onto JA's floor, committed with K2
// SetPosition. A pending edge is kept per creature (2 slots), so a party switch never drops the old leader's check.
//    2. K2->JA Runtime::to_ja gate (VERT05 live-on attempts, plain and safe mode; Guard::gate).
// 3. K2->JA Authority gate: the DL13 resume after a dialogue/cutscene/
//       GUI/pause, the INT04 lease and CM01 classic releases and the need_sync TELEPORT re-sync. In production plain mode
// (GUI03 safe_handoff=0) these hand K2's feet to JA WITHOUT Runtime::to_ja.
//  straight line anchor -> candidate has a native face within one step of the previous one (no wall, gap or other floor in
//  between). Anchors are K2-valid points sampled every sample_ms: JA-driven grounded feet K2 accepts (Reference::anchor) and
//  K2-owned feet of the player (K2Record: refreshed during KOTOR-mode travel, present after a load on valid ground). Without
//  an anchor only candidates within loose_radius qualify. "Return" goes only to the newest K2-valid anchor within return_max.
//  A hold that lasts hold_ms is reported (hold_expired) so the bridge ends Live honestly (unsafe-ground) instead of letting
//  HANDOFF02's 31 s attempt bound report ready-timeout.
//  Units: K2 metres. Every returned point is finite and K2-valid (a native face within tol under it).
#include "../../protocol/kja_handoff_VERT02_v001.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kja_b2z {
struct Config {
    bool enabled = true;
    float tol = .08f;       // K2 ground tolerance (VERT01 Rules::ground_tolerance default)
    float depth = 16.f;     // native downward ray depth for "is there any face under this xy" (VERT01 landing_depth)
    float step_up = .35f;   // accepted floor band around the reference floor: up (ramps/steps)
    float step_down = .60f; // And down; anything farther is another floor
    float radius = .80f;    // snap search radius (droid overshoot 0.02-0.20 m for 6,718 of 7,288 boundary samples)
                            // Was .60; overshoot up to .20 + the .40 K2's placement test wants from an edge
    float ring_step = .05f;
    int ring_dirs = 16;
    float ref_radius = 1.f; // K2 xy within this distance of a reference -> that floor is the reference floor
    float return_max = 8.f; // farthest "return to the newest K2-valid anchor"
    uint32_t guard_ms = 3000, retry_ms = 100;
    uint32_t ground_fresh_ms = 250; // JA counts as grounded at the edge when its last grounded sample is this recent
    float link_step = .10f;         // connectivity sample spacing anchor -> candidate
    float link_dz = .35f;    // largest floor change between consecutive samples (a stair step, not a wall/other floor)
    float anchor_max = 2.5f; // an anchor farther than this (xy) from the creature does not link
    float loose_radius =
        .80f; // no anchor: only candidates this close to the creature (GROUND50: was .30, under the .40 above)
    float loose_gap = .25f; // no anchor: the candidate's line back to the creature may lack faces only this close to it
    float slope_dz =
        .35f; // JA's feet rest at most this far above K2's face on a ramp (its box stands on the uphill edge)
    uint32_t rescue_ms = 400; // a K2->JA hold this old asks K2 for its own nearest valid point, then the newest anchor
    float rescue_ref = 2.f;   // JA's last grounded feet within this distance name the floor for that
    float rescue_radius[3] = {1.5f, 3.f, 6.f};
    int max_links = 24;       // link checks per decision (bounded native work)
    uint32_t sample_ms = 100; // anchor sampling period (JA-driven grounded feet; K2-owned player feet)
    uint32_t hold_ms = 3000;  // a K2->JA hold this long ends Live honestly (bridge: unsafe-ground)
};
inline bool valid(const Config& c) {
    return std::isfinite(c.tol) && c.tol >= 0 && c.tol <= .25f && std::isfinite(c.depth) && c.depth > 0 &&
           c.depth <= 64 && std::isfinite(c.step_up) && c.step_up >= 0 && c.step_up <= 2 &&
           std::isfinite(c.step_down) && c.step_down >= 0 && c.step_down <= 4 && std::isfinite(c.radius) &&
           c.radius > 0 && c.radius <= 3 && std::isfinite(c.ring_step) && c.ring_step >= .01f &&
           c.radius / c.ring_step <= 200 && c.ring_dirs >= 4 && c.ring_dirs <= 64 && std::isfinite(c.ref_radius) &&
           c.ref_radius > 0 && c.ref_radius <= 8 && std::isfinite(c.return_max) && c.return_max >= 0 &&
           c.return_max <= 64 && c.guard_ms <= 60000 && c.retry_ms >= 16 && c.retry_ms <= 5000 &&
           std::isfinite(c.link_step) && c.link_step >= .02f && c.link_step <= .5f && std::isfinite(c.link_dz) &&
           c.link_dz > 0 && c.link_dz <= 1.f && std::isfinite(c.anchor_max) && c.anchor_max > 0 && c.anchor_max <= 8 &&
           std::isfinite(c.loose_radius) && c.loose_radius >= 0 && c.loose_radius <= c.radius && c.max_links >= 1 &&
           c.max_links <= 256 && c.sample_ms >= 16 && c.sample_ms <= 2000 && c.hold_ms >= 250 && c.hold_ms <= 60000 &&
           std::isfinite(c.loose_gap) && c.loose_gap >= 0 && c.loose_gap <= 1.f && std::isfinite(c.slope_dz) &&
           c.slope_dz >= 0 && c.slope_dz <= 1.f && c.rescue_ms <= 60000 && std::isfinite(c.rescue_ref) &&
           c.rescue_ref > 0 && c.rescue_ref <= 8;
}
struct Anchor {
    bool valid = false;
    kja_vec3 at{};
    uint64_t when = 0;
};
// JA's last driven pose of one K2 creature (recorded where takeover writes JA feet into the creature).
struct Reference {
    bool valid = false;         // ground is a JA grounded sample of this actor/area
    bool grounded_edge = false; // set at the edge: JA stood on that floor when it let go
    kja_vec3 ground{}, last{};
    uint64_t ground_at = 0, last_at = 0, next_anchor = 0;
    uint32_t actor = 0, area = 0;
    Anchor anchor; // The last JA-driven grounded feet K2 accepted (K2-valid at their own z)
};
// The player's last K2-valid feet while K2 owned the body (KOTOR mode, dialogue, follow during a resume).
struct K2Record {
    uint32_t actor = 0, area = 0;
    Anchor at;
    uint64_t next = 0;
    bool grounded = false;
    bool have = false;
};
enum class How { none, kept, nearby, ring, ret, hold, rescue };
inline const char* name(How h) {
    static const char* n[] = {"none", "kept", "nearby", "ring", "return", "hold", "rescue"};
    return unsigned(h) < 7 ? n[unsigned(h)] : "invalid";
}
struct Landing {
    How how = How::none;
    kja_vec3 from{}, point{};
    float moved = 0, dz = 0;
    int tried = 0, links = 0;
    bool committed = false;
    const char* link = "none"; // anchor that linked the result: ja|k2|none (loose radius)
    const char* why = "";      // hold reason: no-reference|not-found|not-linked|commit-failed
};
inline float dxy(kja_vec3 a, kja_vec3 b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}
inline bool band(float z, float floor_z, const Config& c) {
    return z >= floor_z - c.step_down && z <= floor_z + c.step_up;
}
// Env concept (K2 metres, game thread in production).
//   bool face(kja_vec3 p,float up,float down,kja_vec3& out) highest native walkmesh face under (p.x,p.y), z in [p.z-down,p.z+up]
//   bool nearby(kja_vec3 hint,float radius,kja_vec3& out) CSWSArea::FindNearbyValidPosition for this creature's hull
//   bool clear(kja_vec3 p) K2 creature placement test at p
//   bool commit(kja_vec3 p) K2 SetPosition of this creature (+ client mirror when player)
// K2-valid exactly at p: the VERT03 plain-mode native_ready test (face within tol at p's own z).
template <class Env> bool grounded_at(Env& e, kja_vec3 p, const Config& c, kja_vec3* out = nullptr) {
    kja_vec3 f{};
    if (!kja_vert::finite(p) || !e.face(p, c.tol, c.depth, f) || !kja_vert::finite(f) || std::fabs(f.z - p.z) > c.tol)
        return false;
    if (out) *out = f;
    return true;
}
template <class Env> bool linked(Env& e, kja_vec3 a, kja_vec3 b, const Config& c, Landing& r) {
    ++r.links;
    const float d = dxy(a, b);
    const int n = std::max(1, int(std::ceil(d / c.link_step - 1e-4f)));
    float prev = a.z;
    for (int i = 1; i <= n; ++i) {
        const float f = float(i) / float(n);
        const kja_vec3 q{a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, prev};
        kja_vec3 g{};
        ++r.tried;
        if (!e.face(q, c.link_dz, c.link_dz, g) || !kja_vert::finite(g)) return false;
        prev = g.z;
    }
    return std::fabs(prev - b.z) <= c.tol + 1e-4f;
}
struct Links {
    const Anchor* a = nullptr;
    const char* name = "none";
};
// The anchor that may link a snap around cur: the newest valid one within anchor_max (JA-driven first on a tie).
inline Links pick(kja_vec3 cur, const Anchor* ja, const Anchor* k2, const Config& c) {
    Links l;
    auto ok = [&](const Anchor* a) {
        return a && a->valid && kja_vert::finite(a->at) && (!kja_vert::finite(cur) || dxy(a->at, cur) <= c.anchor_max);
    };
    if (ok(ja)) {
        l.a = ja;
        l.name = "ja";
    }
    if (ok(k2) && (!l.a || k2->when > l.a->when)) {
        l.a = k2;
        l.name = "k2";
    }
    return l;
}
// `budget` = link checks left for this snap (max_links per snap: the return snap gets its own budget). No anchor. The
// candidate must be one walkable stretch back to the creature: every link_step sample from the candidate toward the
// creature has a face (a wall or a void between them refuses it), except within loose_gap of the creature itself: it
// stands a little past the walkmesh edge, which is why it has no face of its own.
template <class Env> bool reach50(Env& e, kja_vec3 cand, kja_vec3 around, const Config& c, Landing& r) {
    const float d = dxy(cand, around);
    if (d <= c.loose_gap) return true;
    const int n = std::max(1, int(std::ceil(d / c.link_step - 1e-4f)));
    float prev = cand.z;
    for (int i = 1; i < n; ++i) {
        const float f = float(i) / float(n);
        if (d * (1.f - f) <= c.loose_gap) break;
        const kja_vec3 q{cand.x + (around.x - cand.x) * f, cand.y + (around.y - cand.y) * f, prev};
        kja_vec3 g{};
        ++r.tried;
        if (!e.face(q, c.link_dz, c.link_dz, g) || !kja_vert::finite(g)) return false;
        prev = g.z;
    }
    return true;
}
template <class Env>
bool accept(Env& e, kja_vec3 around, kja_vec3 cand, const Links& l, const Config& c, Landing& r, int& budget) {
    if (l.a) {
        if (budget <= 0) return false;
        --budget;
        return linked(e, l.a->at, cand, c, r);
    }
    return dxy(around, cand) <= c.loose_radius + 1e-4f && reach50(e, cand, around, c, r);
}
// Nearest K2-valid point around (x,y) on the floor at floor_z, linked to the anchor. Native nearest-valid first; its
// answer must stay on that floor and within the radius (it is not floor-aware). Then rings of native downward rays
// inside the floor
// band, each candidate passing K2's placement test and the link; the first ring with a hit wins (least |dz|, then angle).
template <class Env> bool snap(Env& e, kja_vec3 around, float floor_z, const Links& l, const Config& c, Landing& r) {
    if (!kja_vert::finite(around) || !std::isfinite(floor_z)) return false;
    const kja_vec3 hint{around.x, around.y, floor_z};
    kja_vec3 out{};
    ++r.tried;
    int budget = c.max_links;
    if (e.nearby(hint, c.radius, out) && kja_vert::finite(out) && dxy(out, hint) <= c.radius + .12f &&
        band(out.z, floor_z, c) && grounded_at(e, out, c) && accept(e, around, out, l, c, r, budget)) {
        r.how = How::nearby;
        r.point = out;
        r.link = l.name;
        return true;
    }
    const int rings = int(std::floor(c.radius / c.ring_step + 1e-4f));
    for (int k = 0; k <= rings; ++k) {
        const float rad = float(k) * c.ring_step;
        const int dirs = k ? c.ring_dirs : 1;
        kja_vec3 cand[64];
        float cdz[64];
        int n = 0;
        for (int i = 0; i < dirs; ++i) {
            const float a = 6.2831853f * float(i) / float(dirs);
            const kja_vec3 q{around.x + rad * std::cos(a), around.y + rad * std::sin(a), floor_z};
            kja_vec3 f{};
            ++r.tried;
            if (!e.face(q, c.step_up, c.step_down, f) || !kja_vert::finite(f) || !band(f.z, floor_z, c) || !e.clear(f))
                continue;
            // insertion by |dz| (stable: equal dz keeps the lower angle index first)
            const float dz = std::fabs(f.z - floor_z);
            int at = n;
            while (at > 0 && cdz[at - 1] > dz) {
                cand[at] = cand[at - 1];
                cdz[at] = cdz[at - 1];
                --at;
            }
            cand[at] = f;
            cdz[at] = dz;
            ++n;
        }
        for (int i = 0; i < n; ++i)
            if (accept(e, around, cand[i], l, c, r, budget)) {
                r.how = How::ring;
                r.point = cand[i];
                r.link = l.name;
                return true;
            }
        if (l.a && budget <= 0) break; // link budget spent: nothing farther can be accepted
    }
    return false;
}
// One decision for every call site. Cur = the creature's K2 feet now (edge: JA's last raw feet, or K2's z=0).
// Edge=false (K2->JA gates): kept only if K2 is valid at cur's own z (the same test resume_step uses). Edge=true
// (JA->K2 guard): kept if a face lies under cur; when JA stood at the edge that face must be JA's floor. Otherwise a
// replacement on the reference floor (JA's grounded feet near cur, else a K2-valid anchor near cur), linked to the
// newest anchor; else a return to the newest K2-valid anchor within return_max; else hold (never hand off / commit
// cur).
template <class Env>
Landing decide(Env& e, kja_vec3 cur, const Reference& ref, const Anchor* k2, const Config& c, bool edge) {
    Landing r;
    r.from = cur;
    const bool fin = kja_vert::finite(cur);
    if (fin) {
        kja_vec3 f{};
        if (!edge) {
            if (grounded_at(e, cur, c, &f)) {
                r.how = How::kept;
                r.point = cur;
                return r;
            }
        } else if (e.face(cur, c.tol, c.depth, f) && kja_vert::finite(f) &&
                   (!ref.valid || !ref.grounded_edge || band(f.z, ref.ground.z, c))) {
            r.how = How::kept;
            r.point = cur;
            return r;
        }
    }
    const Anchor* ja = ref.anchor.valid ? &ref.anchor : nullptr;
    const Links l = pick(cur, ja, k2, c);
    // reference floor near cur
    bool have = false;
    float floor_z = 0;
    if (ref.valid && kja_vert::finite(ref.ground) && (!fin || dxy(cur, ref.ground) <= c.ref_radius)) {
        have = true;
        floor_z = ref.ground.z;
    } else if (l.a && fin && dxy(cur, l.a->at) <= c.ref_radius) {
        have = true;
        floor_z = l.a->at.z;
    }
    bool ok = have && fin && snap(e, cur, floor_z, l, c, r);
    if (!ok) {
        // return: the newest K2-valid anchor within return_max (a point K2 itself accepted for this creature)
        const Anchor* back = nullptr;
        for (const Anchor* a : {ja, k2})
            if (a && a->valid && kja_vert::finite(a->at) && (!fin || dxy(cur, a->at) <= c.return_max) &&
                (!back || a->when > back->when))
                back = a;
        if (back) {
            // the anchor's own K2 face point (JA feet rest a few mm above it); else a linked snap around it
            const Links bl{back, back == ja ? "ja" : "k2"};
            kja_vec3 f{};
            if (grounded_at(e, back->at, c, &f) && e.clear(f)) {
                r.how = How::ret;
                r.point = f;
                r.link = bl.name;
                ok = true;
            } else if (snap(e, back->at, back->at.z, bl, c, r)) {
                r.how = How::ret;
                ok = true;
            }
        }
    }
    if (!ok) {
        r.how = How::hold;
        r.why = (!have && !l.a && !ja && !k2 && !ref.valid) ? "no-reference" : r.links ? "not-linked" : "not-found";
        return r;
    }
    r.moved = fin ? dxy(cur, r.point) : -1.f;
    r.dz = r.point.z - (have ? floor_z : r.point.z);
    return r;
}
// Last step of a K2->JA hold, never used while a snap or a return works: K2's own nearest valid point for this creature
// on the reference floor, in growing circles (the routine K2 uses for its followers); else the newest K2-valid anchor
// at any distance.
template <class Env> Landing rescue(Env& e, kja_vec3 cur, const Reference& ref, const Anchor* k2, const Config& c) {
    Landing r;
    r.from = cur;
    r.how = How::hold;
    r.why = "not-found";
    const bool fin = kja_vert::finite(cur);
    const Anchor* ja = ref.anchor.valid ? &ref.anchor : nullptr;
    const Anchor* back = nullptr;
    for (const Anchor* a : {ja, k2})
        if (a && a->valid && kja_vert::finite(a->at) && (!back || a->when > back->when)) back = a;
    bool have = false;
    float floor_z = 0;
    if (fin && ref.valid && kja_vert::finite(ref.ground) && dxy(cur, ref.ground) <= c.rescue_ref) {
        have = true;
        floor_z = ref.ground.z;
    } else if (fin && back && dxy(cur, back->at) <= c.return_max) {
        have = true;
        floor_z = back->at.z;
    }
    if (have)
        for (const float rad : c.rescue_radius) {
            const kja_vec3 hint{cur.x, cur.y, floor_z};
            kja_vec3 out{}, f{};
            ++r.tried;
            if (!e.nearby(hint, rad, out) || !kja_vert::finite(out) || dxy(out, hint) > rad + .12f) continue;
            // K2's answer is not floor-aware: its own face must lie in the floor band, and K2 must accept the point at that
            // z
            if (!e.face(kja_vec3{out.x, out.y, floor_z}, c.step_up, c.step_down, f) || !kja_vert::finite(f) ||
                !band(f.z, floor_z, c) || !grounded_at(e, f, c))
                continue;
            r.how = How::rescue;
            r.why = "";
            r.point = f;
            r.link = "k2-nearest";
            r.moved = dxy(cur, f);
            r.dz = f.z - floor_z;
            return r;
        }
    if (back) {
        kja_vec3 f{}, out{}, g{};
        bool ok = grounded_at(e, back->at, c, &f) && e.clear(f);
        if (!ok) {
            ++r.tried;
            ok = e.nearby(back->at, c.rescue_radius[0], out) && kja_vert::finite(out) &&
                 e.face(kja_vec3{out.x, out.y, back->at.z}, c.step_up, c.step_down, g) && kja_vert::finite(g) &&
                 band(g.z, back->at.z, c) && grounded_at(e, g, c);
            f = g;
        }
        if (ok) {
            r.how = How::rescue;
            r.why = "";
            r.point = f;
            r.link = back == ja ? "ja-anchor" : "k2-anchor";
            r.moved = fin ? dxy(cur, f) : -1.f;
            r.dz = 0;
        }
    }
    return r;
}
// One pending JA->K2 edge check (per creature).
struct Edge {
    bool armed = false;
    Reference ref;
    uint64_t armed_at = 0, next_try = 0;
    uint32_t tries = 0;
};
struct Guard {
    Config cfg;
    Reference ref;
    K2Record k2;
    Edge edges[2];
    bool was_owned = false;
    uint32_t edge_count = 0, kept = 0, repaired = 0, holds = 0, expired = 0, commit_failures = 0, superseded = 0;
    uint32_t gate_repairs = 0, gate_holds = 0, auth_repairs = 0, auth_holds = 0, anchors = 0, k2_samples = 0;
    uint32_t slope_anchors = 0, rescues = 0;
    // K2->JA hold timing (Runtime gate and Authority gate share it): the honest end of a hold that never resolves.
    bool holding = false;
    uint64_t hold_since = 0, hold_last = 0;
    uint32_t hold_actor = 0;
    const char* hold_why = "";
    uint32_t dropped_actor = 0; // set when frame had to supersede an armed edge (logged by the bridge)
    // takeover: JA wrote these feet into creature `actor` of `area`. Grounded samples K2 accepts become the JA anchor.
    template <class Env> void live(Env& e, uint32_t actor, uint32_t area, kja_vec3 feet, bool grounded, uint64_t now) {
        if (!kja_vert::finite(feet)) return;
        if (actor != ref.actor || area != ref.area) {
            ref = Reference{};
            ref.actor = actor;
            ref.area = area;
        }
        ref.last = feet;
        ref.last_at = now;
        if (grounded) {
            ref.ground = feet;
            ref.ground_at = now;
            ref.valid = true;
            if (now >= ref.next_anchor) {
                ref.next_anchor = now + cfg.sample_ms;
                kja_vec3 f{};
                if (grounded_at(e, feet, cfg)) {
                    ref.anchor = {true, feet, now};
                    ++anchors;
                }
                // On a ramp JA's feet rest above K2's face (0.135 m on the 262TEL ramp, tolerance 0.08), so a ramp
                // never gave an anchor. The anchor is K2's own face point under the feet.
                else if (e.face(feet, cfg.tol, cfg.slope_dz, f) && kja_vert::finite(f) && f.z <= feet.z + cfg.tol &&
                         feet.z - f.z <= cfg.slope_dz + 1e-4f && grounded_at(e, f, cfg)) {
                    ref.anchor = {true, f, now};
                    ++anchors;
                    ++slope_anchors;
                }
            }
        }
    }
    // K2 owns the player body: its feet are a K2-valid anchor when K2 accepts them (KOTOR travel, load, dialogue,
    // resume follow). Returns 1 grounded, 0 not grounded, -1 not sampled (period). `changed` = first sample of this
    // actor/area or a flip.
    template <class Env>
    int k2_sample(Env& e, uint32_t actor, uint32_t area, kja_vec3 feet, uint64_t now, bool* changed = nullptr) {
        if (changed) *changed = false;
        const bool same = k2.have && k2.actor == actor && k2.area == area;
        if (same && now < k2.next) return -1;
        if (!same) {
            k2 = K2Record{};
            k2.actor = actor;
            k2.area = area;
        }
        k2.next = now + cfg.sample_ms;
        ++k2_samples;
        const bool g = grounded_at(e, feet, cfg);
        if (changed) *changed = !k2.have || g != k2.grounded;
        k2.have = true;
        k2.grounded = g;
        if (g) k2.at = {true, feet, now};
        return g ? 1 : 0;
    }
    const Anchor* k2_for(uint32_t actor, uint32_t area) const {
        return k2.have && k2.actor == actor && k2.area == area && k2.at.valid ? &k2.at : nullptr;
    }
    void forget() {
        ref = Reference{};
        k2 = K2Record{};
        was_owned = false;
        for (auto& s : edges) s = Edge{};
        holding = false;
    }
    // Once per bridge frame after ownership is decided. Returns 1 on a new edge, 2 when a check window expired, else 0.
    int frame(bool ja_owns, uint32_t player, uint64_t now) {
        int event = 0;
        dropped_actor = 0;
        const bool fresh = ref.last_at && now - ref.last_at <= 500;
        const bool owned = ja_owns && player == ref.actor && fresh;
        if (was_owned && !owned && fresh) {
            Edge* slot = nullptr;
            for (auto& s : edges)
                if (s.armed && s.ref.actor == ref.actor && s.ref.area == ref.area) slot = &s; // same creature: re-arm
            if (!slot)
                for (auto& s : edges)
                    if (!s.armed) {
                        slot = &s;
                        break;
                    }
            if (!slot) {
                slot = edges[0].armed_at <= edges[1].armed_at ? &edges[0] : &edges[1];
                dropped_actor = slot->ref.actor;
                ++superseded;
            }
            *slot = Edge{};
            slot->armed = true;
            slot->armed_at = now;
            slot->next_try = now;
            slot->ref = ref;
            ++edge_count;
            event = 1;
            slot->ref.grounded_edge = ref.valid && ref.last_at >= ref.ground_at &&
                                      ref.last_at - ref.ground_at <= cfg.ground_fresh_ms &&
                                      dxy(ref.ground, ref.last) <= .25f;
        }
        was_owned = owned;
        // JA drives THAT body again: nothing for K2 to repair
        if (owned)
            for (auto& s : edges)
                if (s.armed && s.ref.actor == ref.actor && s.ref.area == ref.area) s.armed = false;
        for (auto& s : edges)
            if (s.armed && now - s.armed_at > cfg.guard_ms) {
                s.armed = false;
                ++expired;
                event = 2;
            }
        return event;
    }
    bool due(const Edge& s, uint64_t now) const { return s.armed && now >= s.next_try; }
    // The edge creature's current K2 feet (read natively). Commits a replacement; retries a failed commit until the
    // window ends.
    template <class Env> Landing check(Env& e, Edge& s, kja_vec3 cur, uint64_t now) {
        ++s.tries;
        Landing r = decide(e, cur, s.ref, k2_for(s.ref.actor, s.ref.area), cfg, true);
        if (r.how == How::kept) {
            s.armed = false;
            ++kept;
            return r;
        }
        if (r.how != How::hold && e.commit(r.point)) {
            r.committed = true;
            s.armed = false;
            ++repaired;
            return r;
        }
        if (r.how != How::hold) {
            ++commit_failures;
            r.why = "commit-failed";
        }
        r.how = How::hold;
        ++holds;
        s.next_try = now + cfg.retry_ms;
        return r;
    }
    // K2->JA, shared by the Runtime gate and the Authority gate. Feet is replaced by a committed repair. Kept =
    // proceed.
    template <class Env> Landing k2_to_ja(Env& e, kja_vec3& feet, uint32_t actor, uint32_t area, uint64_t now) {
        const Reference none{};
        const bool mine = ref.actor == actor && ref.area == area;
        Landing r = decide(e, feet, mine ? ref : none, k2_for(actor, area), cfg, false);
        if (r.how == How::kept) {
            holding = false;
            return r;
        }
        if (r.how != How::hold && e.commit(r.point)) {
            r.committed = true;
            feet = r.point;
            holding = false;
            return r;
        }
        if (r.how != How::hold) {
            ++commit_failures;
            r.why = "commit-failed";
        }
        r.how = How::hold;
        // a gap > 500 ms (the gate did not run: menu, blocked attempt) restarts the hold clock
        if (!holding || hold_actor != actor || now - hold_last > 500) {
            holding = true;
            hold_since = now;
            hold_actor = actor;
        }
        hold_last = now;
        hold_why = r.why;
        if (now - hold_since >= cfg.rescue_ms) { // The hold did not resolve by itself
            Landing s = rescue(e, feet, mine ? ref : none, k2_for(actor, area), cfg);
            if (s.how == How::rescue && e.commit(s.point)) {
                s.committed = true;
                s.tried += r.tried;
                s.links = r.links;
                feet = s.point;
                holding = false;
                ++rescues;
                return s;
            }
        }
        return r;
    }
    template <class Env> Landing gate(Env& e, kja_vec3& feet, uint32_t actor, uint32_t area, uint64_t now = 0) {
        Landing r = k2_to_ja(e, feet, actor, area, now);
        if (r.how == How::hold)
            ++gate_holds;
        else if (r.committed)
            ++gate_repairs;
        return r;
    }
    template <class Env> Landing authority(Env& e, kja_vec3& feet, uint32_t actor, uint32_t area, uint64_t now) {
        Landing r = k2_to_ja(e, feet, actor, area, now);
        if (r.how == How::hold)
            ++auth_holds;
        else if (r.committed)
            ++auth_repairs;
        return r;
    }
    bool hold_expired(uint64_t now) const {
        return holding && now - hold_last <= 500 && now - hold_since >= cfg.hold_ms;
    }
};
} // namespace kja_b2z
