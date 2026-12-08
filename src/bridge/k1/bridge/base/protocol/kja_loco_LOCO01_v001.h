#pragma once
// LOCO01 pure policy. Time: seconds; velocity: m/s; yaw: radians. FOLLOW02 names are authoritative; this API accepts
// decoded inputs only.
#include "kja_follow_FOLLOW02_v001.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace kja_loco {
enum Mode { JA, TO_K2, K2, TO_JA };
enum Band { IDLE, WALK, RUN };
inline const char* name(Mode m) {
    const char* n[] = {"JA", "TO_K2", "K2", "TO_JA"};
    return n[m];
}
struct Config {
    bool enabled = false;
    double in_s = .300, out_s = .150, settle_s = .250;
    float idle_mps = .20f, cadence_min = .5f, cadence_max = 1.6f;
};
struct Input {
    double t = 0;
    bool follow = false, torso_busy = false, ground = false, attacking = false, blocking = false, force_anim = false;
    bool kicking = false, knockdown = false, held = false, cast = false, stun = false, transform_only = false,
         allowed = true;
    kja_follow::LocoClass loco = kja_follow::LOCO_OTHER;
    float vx = 0, vy = 0, ja_yaw = 0, walk_rate = 1.7f;
    bool confirmed = false;
};
inline float speed(const Input& i) {
    return std::hypot(i.vx, i.vy);
}
inline bool eligible(const Input& i) {
    return i.allowed && i.follow && !i.torso_busy && i.ground && !i.attacking && !i.blocking && !i.force_anim &&
           !i.kicking && !i.knockdown && !i.held && !i.cast && !i.stun && !i.transform_only &&
           (i.loco == kja_follow::LOCO_IDLE || i.loco == kja_follow::LOCO_WALK || i.loco == kja_follow::LOCO_RUN) &&
           std::isfinite(i.vx) && std::isfinite(i.vy) && std::isfinite(i.ja_yaw) && std::isfinite(i.walk_rate) &&
           i.walk_rate > 0;
}
// Hard blockers never spend out_s with native body authority. Benign eligible gait changes retain the normal smooth
// entry/hysteresis; there is no combat-exit grace interval.
inline bool hard_blocked(const Input& i) {
    return !eligible(i);
}
inline Band band(Band old, float v, float walk, const Config& c) {
    if (v < c.idle_mps) return IDLE;
    if (old == IDLE && v <= c.idle_mps + .15f) return IDLE;
    if (old == RUN) return v <= 1.25f * walk ? WALK : RUN;
    return v >= 1.40f * walk ? RUN : WALK;
}
inline float smooth(double x) {
    x = std::clamp(x, 0., 1.);
    return float(x * x * (3. - 2. * x));
}
inline float arc(float a, float b, float w) {
    return a + std::remainder(b - a, 6.2831853071795864769f) * w;
}
struct Machine {
    Mode mode = JA;
    Band gait = IDLE;
    float w = 1, from = 1, heading = 0, render_yaw = 0;
    double start = 0, eligible_since = 0, last = 0;
    bool settling = false, have_heading = false, have_time = false;
};
inline float weight(const Machine& m, const Config& c, double t) {
    if (m.mode == TO_K2) return m.from * (1 - smooth(c.in_s > 0 ? (t - m.start) / c.in_s : 1));
    if (m.mode == TO_JA) return m.from + (1 - m.from) * smooth(c.out_s > 0 ? (t - m.start) / c.out_s : 1);
    return m.mode == K2 ? 0.f : 1.f;
}
inline void step(Machine& m, const Config& c, const Input& i) {
    if (!c.enabled || !i.allowed || !std::isfinite(i.t) || (m.have_time && i.t < m.last)) {
        m = Machine{};
        m.render_yaw = i.ja_yaw;
        return;
    }
    if (hard_blocked(i)) {
        m = Machine{};
        m.render_yaw = i.ja_yaw;
        return;
    }
    const double dt = m.have_time ? std::clamp(i.t - m.last, 0., .1) : 0.;
    m.last = i.t;
    m.have_time = true;
    const float v = speed(i);
    const bool ok = eligible(i);
    m.gait = band(m.gait, v, i.walk_rate, c);
    if (std::isfinite(v) && v > c.idle_mps + .15f) {
        const float h = std::atan2(i.vy, i.vx);
        if (!m.have_heading) {
            m.heading = h;
            m.have_heading = true;
        } else
            m.heading = arc(m.heading, h, float(1 - std::exp(-dt / .12)));
    }
    m.w = weight(m, c, i.t);
    if (!ok) {
        m.settling = false;
        if (m.mode == K2 || m.mode == TO_K2) {
            m.from = m.w;
            m.start = i.t;
            m.mode = TO_JA;
        }
    } else {
        if (!m.settling) {
            m.eligible_since = i.t;
            m.settling = true;
        }
        if (i.t - m.eligible_since >= c.settle_s && i.confirmed && (m.mode == JA || m.mode == TO_JA)) {
            m.from = m.w;
            m.start = i.t;
            m.mode = TO_K2;
        }
    }
    // Missing/frozen/replaced native playback is a hard safety gate, including during exit.
    if (!i.confirmed) {
        m.w = 1;
        m.mode = JA;
        m.from = 1;
    } else {
        m.w = weight(m, c, i.t);
        if (m.mode == TO_K2 && m.w <= 0) m.mode = K2;
        if (m.mode == TO_JA && m.w >= 1) m.mode = JA;
    }
    m.render_yaw = m.w >= 1 || !m.have_heading ? i.ja_yaw : arc(i.ja_yaw, m.heading, 1 - m.w);
}
inline bool warming(const Machine& m, const Config& c, const Input& i) {
    return c.enabled && eligible(i) && m.settling && i.t - m.eligible_since >= c.settle_s;
}
inline bool allowed_state(Band b, uint32_t id) {
    // Idle readback is only a submission receipt, NEVER proof. Native evaluation is checked separately.
    if (b == IDLE) return id == 10000 || id == 0x2711 || id == 0x276c;
    if (id == 10000 || id == 0x2711) return false;
    return b == WALK  ? (id == 0x2712 || id == 0x2795 || id == 0x276d)
           : b == RUN ? (id == 0x2714 || id == 0x2795 || id == 0x276e)
                      : true;
}
struct StateLease {
    bool have = false;
    Band band = IDLE;
    uint32_t accepted = 0, requested = 0;
};
inline bool needs_state(const StateLease& s, Band b, uint32_t current) {
    return !s.have || s.band != b || current != s.accepted || !allowed_state(b, current);
}
inline void accepted(StateLease& s, Band b, uint32_t requested, uint32_t current) {
    s.band = b;
    s.requested = requested;
    s.accepted = current;
    s.have = allowed_state(b, current);
}
inline float seconds_from_native_ms(float ms) {
    return ms * .001f;
}
inline float cadence_raw(float v, float dist_m, float length_ms) {
    if (!std::isfinite(v) || v < 0 || !std::isfinite(dist_m) || dist_m <= 0 || !std::isfinite(length_ms) ||
        length_ms <= 0)
        return 0;
    return v * seconds_from_native_ms(length_ms) / dist_m;
}
inline float cadence(float v, float dist_m, float length_ms, const Config& c) {
    const float x = cadence_raw(v, dist_m, length_ms);
    return x > 0 ? std::clamp(x, c.cadence_min, c.cadence_max) : 0;
}
inline bool cadence_changed(uint32_t old_id, float old_speed, uint32_t id, float speed) {
    return old_id != id || old_speed <= 0 || std::abs(speed - old_speed) > old_speed * .05f;
}
// Reposed is secondary evidence latched for this clip, because ready=false at w=0 stops Cache::apply. Cursor progress
// must remain recent; zero-weight, replaced, missing, and frozen runs fail closed.
struct Proof {
    bool have = false, reposed_seen = false;
    float cursor = 0;
    double advanced = -1;
    uint64_t reposed = 0;
    uint32_t id = 0;
};
inline bool observe(Proof& p, uint32_t id, float cursor, float native_weight, uint64_t reposed, double t,
                    float length_s = 0) {
    if (!std::isfinite(cursor) || cursor < 0 || !std::isfinite(native_weight) || native_weight < .999f ||
        !std::isfinite(t)) {
        p = Proof{};
        return false;
    }
    if (!p.have || p.id != id) {
        p = Proof{};
        p.have = true;
        p.id = id;
        p.cursor = cursor;
        p.reposed = reposed;
        return false;
    }
    const bool wrap = length_s > 0 && p.cursor > .8f * length_s && cursor < .2f * length_s && cursor < p.cursor - 1e-5f;
    if (cursor > p.cursor + 1e-5f || wrap)
        p.advanced = t;
    else if (cursor < p.cursor - 1e-5f) {
        p = Proof{};
        return false;
    } // restart/reset is not advancing playback
    p.reposed_seen = p.reposed_seen || reposed > p.reposed;
    p.reposed = reposed;
    p.cursor = cursor;
    return p.reposed_seen && p.advanced >= 0 && t >= p.advanced && t - p.advanced <= .10;
}
} // namespace kja_loco
