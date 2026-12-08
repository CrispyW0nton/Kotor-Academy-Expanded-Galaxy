#pragma once
// KOTOR's own unarmed strikes, guard, parry and hit reaction over the JKA pose, for the player, followers and enemies,
// in KOTOR I and KOTOR II. Its own layer: no pair lock, no native run, no damage, no link to the saber duels. The chest
// and the arms take the retail motion; legs, feet, root, head and fingers stay JKA. Kicks and grapples stay JKA.
#include "pose_core_v004.h"
#include "unarmed355_clips_v001.h"
#include <algorithm>
#include <cctype>
namespace kja_unarmed355 {
using namespace kja_pose;
inline int enabled = 1;                               // [kja] unarmed355: 0 = off, 1 = on
inline double strike_weight = 1., guard_weight = .85; // [kja] unarmed355_strike_pct / unarmed355_guard_pct
inline bool (*bare)(uint32_t) = nullptr;              // both hands empty; id 0 = the player
inline bool (*fighting)(uint32_t) = nullptr;          // a guard is wanted
inline uint32_t (*player)() = nullptr;
inline void (*logger)(const char*, ...) = nullptr;
inline bool rigid_head = true; // [kja] rigid_head, the same key as the pose policy
inline constexpr int melee1 = 122, melee2 = 123;
struct Strike {
    int clip;
    double start, contact, end;
};
// left, right, left, right... Windows of the retail clips that keep facing the target (no spins, no ducks); the fist is
// farthest forward at `contact`
inline constexpr Strike strikes[] = {{0, .15, .33, .52}, {1, .08, .20, .40}, {2, .78, .90, .98}, {3, .42, .52, .82},
                                     {4, .80, .90, .98}, {0, .58, .73, .90}, {0, .15, .36, .54}, {5, .06, .15, .24}};
inline constexpr int strike_count = sizeof(strikes) / sizeof(strikes[0]);
inline constexpr int guard_clip = 6, hurt_clip = 7;
inline constexpr double yaw_limit = .62, lean_limit = .40; // The chest against the hips (radians, soft)
inline constexpr double lead = .14, tail = .40, strike_in = .06, strike_out = .18;
struct Event {
    uint32_t id = 0;
    int kind = 0;
    double at = -1;
}; // 1 = hit, 2 = defended
inline Event events[16];
inline unsigned event_next = 0;
inline unsigned strikes_seen = 0, events_seen = 0;
inline void note(uint32_t target, int kind, double now) {
    if (!enabled) return;
    if (player && target == player()) target = 0;
    events[event_next++ % 16] = {target, kind, now};
    ++events_seen;
}
struct State {
    int map_count = 0;
    const Entry* bound = nullptr;
    int node[joint_count]{};
    int pelvis = -1, head = -1;
    bool usable = false;
    int anim = -1;
    double time = 0, began = -10;
    int variant = -1, next = 0;
    double carry = 0;
    double guard = 0, last = 0, react_at = -10;
    int react = 0;
    double seen = -1;
    void reset() { *this = State{}; }
};
inline bool same(const char* a, const char* b) {
    for (; *a && *b; ++a, ++b)
        if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b))) return false;
    return *a == *b;
}
inline double ease(double x) {
    x = std::clamp(x, 0., 1.);
    return x * x * (3 - 2 * x);
}
struct Pose {
    double q[joint_count][4]{};
};
inline void sample(int clip, double t, Pose& out) {
    const auto& c = clips[clip];
    double f = std::clamp(t * 30., 0., double(c.count - 1));
    const int i = std::min(int(f), c.count - 2);
    f -= i;
    for (int j = 0; j < joint_count; ++j) {
        double n = 0;
        for (int k = 0; k < 4; ++k) {
            out.q[j][k] = double(keys[c.first + i][j][k]) * (1 - f) + double(keys[c.first + i + 1][j][k]) * f;
            n += out.q[j][k] * out.q[j][k];
        }
        n = std::sqrt(std::max(n, 1e-9));
        for (double& v : out.q[j]) v /= n;
    }
}
inline void mix(Pose& a, const Pose& b, double w) {
    for (int j = 0; j < joint_count; ++j) {
        double d = 0, n = 0;
        for (int k = 0; k < 4; ++k) d += a.q[j][k] * b.q[j][k];
        const double s = d < 0 ? -1 : 1;
        for (int k = 0; k < 4; ++k) {
            a.q[j][k] = a.q[j][k] * (1 - w) + b.q[j][k] * s * w;
            n += a.q[j][k] * a.q[j][k];
        }
        n = std::sqrt(std::max(n, 1e-9));
        for (double& v : a.q[j]) v /= n;
    }
}
inline T turn(const double* q) {
    return quaternion(q[1], q[2], q[3], q[0]);
}
inline T rotation(const T& a) {
    T o = a;
    o.p = {};
    return o;
}
inline T between(const T& a, const T& b, double w) { // rotation of a towards b, position of a
    float x[4], y[4];
    to_quat(a, x);
    to_quat(b, y);
    double d = 0;
    for (int i = 0; i < 4; ++i) d += x[i] * y[i];
    const double s = d < 0 ? -1 : 1;
    T o = quaternion(x[0] * (1 - w) + y[0] * s * w, x[1] * (1 - w) + y[1] * s * w, x[2] * (1 - w) + y[2] * s * w,
                     x[3] * (1 - w) + y[3] * s * w);
    o.p = a.p;
    return o;
}
inline void bind(State& s, const Map& m) {
    s.bound = m.entries;
    s.map_count = m.count;
    s.usable = true;
    for (int j = 0; j < joint_count; ++j) {
        s.node[j] = -1;
        for (int i = 0; i < m.count; ++i)
            if (same(m.entries[i].name, joints[j].name)) {
                s.node[j] = i;
                break;
            }
    }
    s.pelvis = s.head = -1;
    for (int i = 0; i < m.count; ++i) {
        if (s.pelvis < 0 && same(m.entries[i].name, "pelvis_g")) s.pelvis = i;
        if (s.head < 0 && same(m.entries[i].name, "headhook")) s.head = i;
    }
    for (int j : {0, 1, 3, 5, 6, 8, 10, 11})
        if (s.node[j] < 0) s.usable = false; // chest, upper chest, and bicep / forearm / hand of both arms
}
// result = the solved pose (gob space). Correction = map to gob.
inline void run(State& s, const Map& m, Result& r, const T& correction, int torso_anim, double torso_time, double now,
                uint32_t id, bool allowed) {
    if (!enabled || m.count < 1 || m.count > max_nodes || !std::isfinite(now)) return;
    if (s.bound != m.entries || s.map_count != m.count) {
        s.reset();
        bind(s, m);
    }
    if (!s.usable) return;
    if (now < s.last || now - s.last > .5) {
        s.began = s.react_at = -10;
        s.guard = 0;
        s.anim = -1;
        s.seen = now;
    }
    const double dt = std::clamp(now - s.last, 0., .1);
    s.last = now;
    const bool empty = allowed && bare && bare(id);
    const bool punch = torso_anim == melee1 || torso_anim == melee2;
    if (empty && punch && (s.anim != torso_anim || torso_time + .04 < s.time)) {
        const double since = now - s.began;
        s.carry = since < lead + tail ? 1. : 0.;
        if (since > 1.6) s.next = 0; // a new exchange starts with the left
        s.variant = s.next;
        s.next = (s.next + 1) % strike_count;
        s.began = now;
        ++strikes_seen;
        if (logger && strikes_seen <= 40)
            logger("UNARMED355 strike id=%08x clip=%s at=%.2f anim=%d map=%s", id, clips[strikes[s.variant].clip].name,
                   strikes[s.variant].contact, torso_anim, m.name ? m.name : "-");
    }
    s.anim = punch ? torso_anim : -1;
    s.time = torso_time;
    for (const auto& e : events)
        if (e.kind && e.id == id && e.at > s.seen) {
            s.react = e.kind;
            s.react_at = e.at;
        }
    s.seen = now;
    if (!allowed) {
        s.began = s.react_at = -10;
    }
    // strike
    double ws = 0;
    Pose strike;
    const double age = now - s.began;
    if (s.variant >= 0 && age >= 0 && age < lead + tail && empty) {
        const auto& k = strikes[s.variant];
        const double t = age < lead ? k.start + (k.contact - k.start) * ease(age / lead)
                                    : k.contact + (k.end - k.contact) * ((age - lead) / tail);
        sample(k.clip, t, strike);
        ws = strike_weight * std::max(s.carry, ease(age / strike_in)) * ease((lead + tail - age) / strike_out);
        if (age > strike_in) s.carry = 0;
    }
    // reaction
    double wr = 0;
    Pose hurt;
    const double ra = now - s.react_at;
    if (s.react && ra >= 0 && empty &&
        (punch || (torso_anim >= 915 && torso_anim <= 930))) { // not over kicks, grabs and throws
        if (s.react == 1 && ra < .34) {
            sample(hurt_clip, ra * .9, hurt);
            wr = .9 * ease(ra / .04) * ease((.34 - ra) / .14);
        }
        if (s.react == 2 && ra < .45) {
            sample(guard_clip, .2 + ra, hurt);
            wr = .95 * ease(ra / .07) * ease((.45 - ra) / .2);
        }
    }
    if (ws > .35 && s.react == 2) wr = 0; // a parry never breaks the body's own strike
    // guard
    const bool idle = torso_anim >= 915 && torso_anim <= 930;
    const double want = empty && idle && fighting && fighting(id) ? 1. : 0.;
    s.guard += std::clamp(want - s.guard, -dt / .2, dt / .28);
    const double wg = guard_weight * ease(s.guard);
    if (ws <= .001 && wr <= .001 && wg <= .001) return;
    Pose pose;
    double w = 0;
    if (wg > .001) {
        const double len = double(clips[guard_clip].count - 1) / 30.;
        sample(guard_clip, std::fmod(now, len), pose);
        w = wg;
    }
    const auto add = [&](const Pose& p, double a) {
        if (a <= .001) return;
        if (w <= .001) {
            pose = p;
            w = a;
        } else {
            mix(pose, p, a);
            w = std::max(w, a);
        }
    };
    add(hurt, wr);
    add(strike, ws);
    w = std::clamp(w, 0., 1.);
    // solve, parents first; nothing outside the chest and arms changes locally
    static thread_local T local[max_nodes], next[max_nodes];
    int joint_of[max_nodes];
    for (int i = 0; i < m.count; ++i) {
        joint_of[i] = -1;
        const int p = m.entries[i].parent;
        if (p >= i) return;
        local[i] = p < 0 ? r.model[i] : mul(inverse(r.model[p]), r.model[i]);
    }
    for (int j = 0; j < joint_count; ++j)
        if (s.node[j] >= 0) joint_of[s.node[j]] = j;
    const T frame = rotation(correction);
    T aim[joint_count];
    bool have[joint_count]{}; // the retail body's own directions, in gob space
    for (int j = 0; j < joint_count; ++j) {
        if (s.node[j] < 0) continue;
        const T bind = rotation(m.entries[s.node[j]].bind);
        const int a = joints[j].ancestor;
        if (a < 0)
            aim[j] = mul(frame, mul(turn(pose.q[j]), bind));
        else {
            if (!have[a]) continue;
            aim[j] = mul(aim[a], mul(mul(inverse(rotation(m.entries[s.node[a]].bind)), bind), turn(pose.q[j])));
        }
        have[j] = true;
    }
    for (int i = 0; i < m.count; ++i) {
        const int p = m.entries[i].parent;
        next[i] = p < 0 ? local[i] : mul(next[p], local[i]);
        // With rigid_head the head model sits rigid on torsoUpr_g (its neck ring held at rest by NECKLOCK364, the
        // collar skinned to torsoUpr_g): headhook keeps its rest place on the moved chest, else the neck seam opens.
        if (i == s.head && p >= 0) {
            if (rigid_head) continue;
            const V at = next[i].p;
            next[i] = between(next[i], r.model[i], .7 * w);
            next[i].p = at;
            continue;
        } // The head keeps looking where it looked
        const int j = joint_of[i];
        if (j < 0 || !have[j]) continue;
        T target = aim[j];
        if (j < 2) { // chest: the turn against the hips, limited
            const T bind = rotation(m.entries[i].bind);
            T hips{};
            if (s.pelvis >= 0 && s.pelvis < i)
                hips = mul(mul(inverse(frame), rotation(next[s.pelvis])), inverse(rotation(m.entries[s.pelvis].bind)));
            hips.p = {};
            const T rel =
                mul(inverse(hips), mul(mul(inverse(frame), aim[1]), inverse(rotation(m.entries[s.node[1]].bind))));
            float q[4];
            to_quat(rel, q);
            double sg = q[3] < 0 ? -1. : 1.;
            double x = q[0] * sg, y = q[1] * sg, z = q[2] * sg, c = q[3] * sg;
            const double tn = std::sqrt(z * z + c * c);
            double tz = tn > 1e-6 ? z / tn : 0., tc = tn > 1e-6 ? c / tn : 1.;
            const T twist = quaternion(0, 0, tz, tc);
            T swing = mul(rel, inverse(twist));
            swing.p = {};
            double psi = 2 * std::atan2(tz, tc);
            psi = yaw_limit * std::tanh(psi / yaw_limit);
            float sq[4];
            to_quat(swing, sq);
            const double ss = sq[3] < 0 ? -1. : 1.;
            const V ax{sq[0] * ss, sq[1] * ss, sq[2] * ss};
            const double sl = std::sqrt(ax.x * ax.x + ax.y * ax.y + ax.z * ax.z);
            double theta = 2 * std::atan2(sl, double(sq[3]) * ss);
            theta = lean_limit * std::tanh(theta / lean_limit);
            const double k = j == 0 ? .5 : 1.; // half of it in the lower chest
            const double h = theta * k * .5, f = sl > 1e-6 ? std::sin(h) / sl : 0.;
            const T lim = mul(quaternion(ax.x * f, ax.y * f, ax.z * f, std::cos(h)),
                              quaternion(0, 0, std::sin(psi * k * .5), std::cos(psi * k * .5)));
            target = mul(frame, mul(hips, mul(lim, bind)));
        } else if (same(joints[j].name, "rcollar_g") ||
                   same(joints[j].name, "lcollar_g")) { // collars follow the limited chest
            const int a = s.node[joints[j].ancestor];
            target = mul(rotation(next[a]),
                         mul(mul(inverse(rotation(m.entries[a].bind)), rotation(m.entries[i].bind)), turn(pose.q[j])));
        }
        target.p = {};
        const T old = next[i];
        next[i] = between(old, target, w);
        next[i].p = old.p;
        if (!finite(next[i].p)) return;
    }
    for (int i = 0; i < m.count; ++i) {
        const int p = m.entries[i].parent;
        r.model[i] = next[i];
        r.local[i] = p < 0 ? next[i] : mul(inverse(next[p]), next[i]);
    }
}
}
