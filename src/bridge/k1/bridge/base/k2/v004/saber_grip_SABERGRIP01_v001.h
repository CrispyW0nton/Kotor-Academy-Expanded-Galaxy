#pragma once
// Cause: JA bolts each saber hilt to the *r_hand / *l_hand tag triangle, skinned 100% to rhang_tag_bone /
// lhang_tag_bone (forearm children; packet bones 36 / 51), and its reverse-grip clips (BOTH_STABDOWN_DUAL 908 = the
// clip logged at both live stabs, BOTH_STABDOWN 906, _STAFF 907, and the off-hand of the dual A6/R6 swings) turn those
// bones 160-177 deg against the hand. No K2 map is sourced from them: the K2 weapon dummies rhand/lhand are rest
// children of Rhand_g/Lhand_g (JA rhand 29 / lhand 42) and LightsaberHook / DeflectHook are pinned to rhand, so the K2
// hilts stayed in the standard grip (blades up through the 0.5 s stab hold). Fix, per side: JA's blade in its own hand
// frame, v = R(hand)^T R(hang) W_HANG, against the hand-rigid blade V0 (theta = angle). The shortest swing V0 -> v
// scaled by w (mode 1: w = smoothstep((theta - lo)/(hi - lo)); mode 2: w = 1) is moved into the Rhand_g/Lhand_g frame
// (off^T S off, off = the map offset rotation) and turns the dummy's local about the grip point. Descendants follow;
// Both frames cancel the global/wire frame (rotation only), so only JA-local constants are needed. The constants are
// the stock jedi_hm tags (kyle differs by 2e-6 deg) with saber_1 *blade1 NEGATIVE_X (cg_players.cpp
// CG_AddSaberBladeGo). Replay (fixtures from _humanoid.gla, tests_SABERGRIP01_v001.cpp): mode 1 leaves every frame of
// the standard clips byte-identical; the BOTH_STABDOWN_DUAL hold (clip frames 18-27) points both blades down within 1
// deg of JA. [kja] saber_grip: 0 = off, 1 = reverse-grip swing (default), 2 = JA tag blade always. [kja]
// saber_grip_lo_deg / saber_grip_hi_deg (60 / 120): the swing gate. [kja] saber_grip_pivot_mm (0, -300..300). Skipped:
// FPWEAP02 frames (fp_weight > 0), bodies with a bound WOOKIEE01 profile, maps without a rhand/lhand dummy under a
// JA-driven hand, and non-finite or degenerate packet rotations.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "pose_core_v004.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cwchar>
namespace kja_sabergrip {
using kja_pose::T;
using kja_pose::V;
using kja_pose::Map;
using kja_pose::Result;
struct Config {
    int mode = 1;
    double lo = 60 * kja_pose::pi / 180, hi = 120 * kja_pose::pi / 180, pivot_m = 0;
};
inline Config config{};
constexpr int ja_hand[2] = {29, 42}, ja_hang[2] = {36, 51}; // side 0 = right, 1 = left (kja_pose_schema_v001.h)
inline const V w_hang[2] = {{-0.0005166012018643917, 0.009600767646785885, 0.9999537781236641},
                            {-0.0005162093238145482, 0.009600698831809279, 0.9999537789867462}};
inline const V v0[2] = {{0.062031247352415525, 0.18314848047990628, -0.9811262703902103},
                        {0.06182003130248259, -0.18215665650011997, -0.9813242258410098}};
inline const V hilt_axis{
    0, 0,
    1}; // K2 hilt/blade axis in the hand dummy frame (w_Lghtsbr_001: lshandle01 net identity, blade planes along +Z)
struct Stats {
    double theta_deg = 0, w = 0;
    int32_t torso_anim = -1, legs_anim = -1;
    uint32_t frames = 0, turned = 0, npc_turned = 0;
};
inline Stats stats{}; // bridge log (once per second, reset by the reader)
struct Binding {
    int hand_g[2] = {-1, -1}, hook[2] = {-1, -1};
};
inline bool same(const char* a, const char* b) {
    if (!a || !b) return false;
    for (; *a && *b; ++a, ++b) {
        char x = *a >= 'A' && *a <= 'Z' ? char(*a + 32) : *a, y = *b >= 'A' && *b <= 'Z' ? char(*b + 32) : *b;
        if (x != y) return false;
    }
    return !*a && !*b;
}
// The K2 weapon dummy of each side: the rhand/lhand entry whose parent is sourced from JA rhand/lhand (PFBIM's
// root-level "Rhand" mesh and any undriven duplicate are skipped).
inline Binding bind(const Map& m) {
    Binding b{};
    for (int i = 0; i < m.count && m.entries; ++i) {
        const auto& e = m.entries[i];
        for (int s = 0; s < 2; ++s) {
            if (b.hook[s] >= 0 || !same(e.name, s ? "lhand" : "rhand")) continue;
            if (e.parent >= 0 && e.parent < i && m.entries[e.parent].source == ja_hand[s]) {
                b.hook[s] = i;
                b.hand_g[s] = e.parent;
            }
        }
    }
    return b;
}
inline double smooth(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * (3 - 2 * t);
}
inline bool unit_quat(const float q[4], T& out) {
    double n = 0;
    for (int c = 0; c < 4; ++c) {
        if (!std::isfinite(q[c])) return false;
        n += double(q[c]) * q[c];
    }
    if (!(n > .25 && n < 4)) return false;
    out = kja_pose::quaternion(q[0], q[1], q[2], q[3]);
    return true;
}
// Rotation taking unit a toward unit b by w of the angle between them (axis-angle; fallback axis when b ~ -a).
inline T swing(V a, V b, double w) {
    a = kja_pose::unit(a);
    b = kja_pose::unit(b);
    const double c = std::clamp(kja_pose::dot(a, b), -1.0, 1.0), th = std::acos(c) * w;
    V ax = kja_pose::cross(a, b);
    if (kja_pose::length(ax) < 1e-9) ax = kja_pose::cross(a, std::abs(a.x) < .9 ? V{1, 0, 0} : V{0, 1, 0});
    if (!(th > 0)) return T{};
    return kja_pose::axis_angle(ax, th);
}
inline T rotation_of(const T& t) {
    T r = t;
    r.p = {};
    return r;
}
// JA's blade (hand frame) and the gate for one side.
inline bool measure(const kja_pose_block_v2& p, int side, V& v, double& theta) {
    if (p.bone_count <= unsigned(ja_hang[side])) return false;
    T hand, hang;
    if (!unit_quat(p.bones[ja_hand[side]].q_xyzw, hand) || !unit_quat(p.bones[ja_hang[side]].q_xyzw, hang))
        return false;
    v = kja_pose::rotate(kja_pose::mul(kja_pose::inverse(hand), hang), w_hang[side]);
    if (!kja_pose::finite(v) || kja_pose::length(v) < .5) return false;
    theta = std::acos(std::clamp(kja_pose::dot(kja_pose::unit(v), v0[side]), -1.0, 1.0));
    return std::isfinite(theta);
}
inline double weight(const Config& c, double theta) {
    if (c.mode >= 2) return 1;
    if (!(c.hi > c.lo)) return theta >= c.hi ? 1 : 0;
    return smooth((theta - c.lo) / (c.hi - c.lo));
}
// Turns the weapon dummies of a solved Result (model + local, descendants follow). Returns the sides turned (0..2).
// max_theta/max_w (optional) receive the largest gate angle (rad) and weight seen this call.
inline int apply(const Config& c, const Map& m, const kja_pose_block_v2& p, Result& r, double* max_theta = nullptr,
                 double* max_w = nullptr) {
    if (c.mode <= 0 || m.count < 1 || m.count > kja_pose::max_nodes || !m.entries) return 0;
    const Binding b = bind(m);
    int turned = 0;
    for (int s = 0; s < 2; ++s) {
        const int hook = b.hook[s], hg = b.hand_g[s];
        if (hook < 0) continue;
        V v;
        double theta = 0;
        if (!measure(p, s, v, theta)) continue;
        const double w = weight(c, theta);
        if (max_theta) *max_theta = std::max(*max_theta, theta);
        if (max_w) *max_w = std::max(*max_w, w);
        if (!(w > 0)) continue;
        const T S = swing(v0[s], v, w), off = rotation_of(m.entries[hg].offset);
        const T G = kja_pose::mul(kja_pose::mul(kja_pose::inverse(off), S), off); // hand_g-local
        const T L = r.local[hook];
        const V pivot = L.p + kja_pose::rotate(L, hilt_axis * c.pivot_m);
        const T next = kja_pose::mul(kja_pose::about(G, pivot), L);
        const T model = kja_pose::mul(r.model[hg], next);
        if (!kja_pose::finite(next.p) || !kja_pose::finite(model.p)) continue;
        r.local[hook] = next;
        r.model[hook] = model;
        bool moved[kja_pose::max_nodes]{};
        moved[hook] = true;
        for (int i = hook + 1; i < m.count; ++i) {
            const int par = m.entries[i].parent;
            if (par >= 0 && moved[par]) {
                moved[i] = true;
                r.model[i] = kja_pose::mul(r.model[par], r.local[i]);
            }
        }
        ++turned;
    }
    return turned;
}
// Call-site rules (pose_runtime_v004.h Runtime::skin, npc_pose_ENEMY01_v002.h Slot): FPWEAP02 owns the FP hand rotation
// and WOOKIEE01 uses scale-aware offsets and its own grip.
inline bool allowed(const Config& c, float fp_weight, bool wookiee_bound) {
    return c.mode > 0 && !(fp_weight > 0.f) && !wookiee_bound;
}
inline int player(const Map& m, const kja_pose_block_v2& p, Result& r, float fp_weight, bool wookiee_bound) {
    if (!allowed(config, fp_weight, wookiee_bound)) return 0;
    double th = 0, w = 0;
    const int n = apply(config, m, p, r, &th, &w);
    ++stats.frames;
    if (n) {
        ++stats.turned;
        if (th * 180 / kja_pose::pi > stats.theta_deg) {
            stats.theta_deg = th * 180 / kja_pose::pi;
            stats.w = w;
            stats.torso_anim = p.torso_anim;
            stats.legs_anim = p.legs_anim;
        }
    }
    return n;
}
inline int npc(const Map& m, const kja_pose_block_v2& p, Result& r, bool wookiee_bound) {
    if (!allowed(config, 0.f, wookiee_bound)) return 0;
    const int n = apply(config, m, p, r);
    if (n) ++stats.npc_turned;
    return n;
}
inline Config read(const wchar_t* ini) {
    Config c{};
    c.mode = std::clamp(int(GetPrivateProfileIntW(L"kja", L"saber_grip", 1, ini)), 0, 2);
    const int lo = std::clamp(int(GetPrivateProfileIntW(L"kja", L"saber_grip_lo_deg", 60, ini)), 0, 180);
    const int hi = std::clamp(int(GetPrivateProfileIntW(L"kja", L"saber_grip_hi_deg", 120, ini)), 0, 180);
    c.lo = lo * kja_pose::pi / 180;
    c.hi = std::max(lo, hi) * kja_pose::pi / 180;
    wchar_t pv[32]{};
    GetPrivateProfileStringW(L"kja", L"saber_grip_pivot_mm", L"0", pv, 32, ini); // signed (GetPrivateProfileInt is not)
    c.pivot_m = std::clamp(int(std::wcstol(pv, nullptr, 10)), -300, 300) / 1000.0;
    return c;
}
inline void configure(const wchar_t* ini) {
    config = read(ini);
    stats = Stats{};
}
}
