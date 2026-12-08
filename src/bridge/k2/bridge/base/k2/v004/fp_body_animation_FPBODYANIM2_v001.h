#pragma once
// Immutable native-controller motion, applied around live contacts.
#include "pose_core_v004.h"
#include "fp_body_animation_pins_FPBODYANIM2_v001.h"
#include <vector>
#include <utility>
namespace kja_fpbodyanim {
using kja_pose::T;
using kja_pose::V;
enum Family : uint32_t { none = 0, pistol = 1, dual = 2, rifle = 3, repeater = 4, heavy = 5, sniper = 6 };
enum Action : uint32_t { off = 0, idle = 1, flourish = 2, vent = 3, release = 4, move = 5 };
inline uint32_t source_family(uint32_t f) {
    return f == repeater ? heavy : f == sniper ? rifle : f;
}
struct Key {
    float t, p[3], q[4];
};
static_assert(sizeof(Key) == 32, "fixed-width sample");
struct Clip {
    char name[32]{};
    uint32_t family = 0, action = 0, variant = 0;
    float seconds = 0;
    std::vector<Key> keys;
};
inline const char* wanted(uint32_t f, uint32_t a, uint32_t v) {
    if (v == 1) {
        if (f == pistol)
            return a == idle ? "fp_pst_idle" : a == flourish ? "fp_pst_spin" : a == vent ? "fp_pst_vent" : nullptr;
        if (f == heavy)
            return a == idle ? "fp_hvy_idle" : a == flourish ? "fp_hvy_flr" : a == vent ? "fp_hvy_vent" : nullptr;
        return nullptr;
    }
    if (v) return nullptr;
    if (f == pistol)
        return a == idle       ? "fp_pst_idle"
               : a == flourish ? "fp_pst_spin"
               : a == vent     ? "fp_pst_overheat"
               : a == move     ? "fp_pst_run"
                               : nullptr;
    if (f == dual)
        return a == idle       ? "fp_dual_idle"
               : a == flourish ? "fp_dual_spin"
               : a == vent     ? "fp_dual_overheat"
               : a == move     ? "fp_dual_run"
                               : nullptr;
    if (f == rifle)
        return a == idle       ? "fp_idle"
               : a == flourish ? "fp_inspect"
               : a == vent     ? "fp_overheat"
               : a == move     ? "fp_run"
                               : nullptr;
    if (f == heavy)
        return a == idle       ? "fp_hvy_idle"
               : a == flourish ? "fp_hvy_inspect"
               : a == vent     ? "fp_hvy_overheat"
               : a == move     ? "fp_hvy_run"
                               : nullptr;
    return nullptr;
}
inline T mix(const T& a, const T& b, double u) {
    u = std::clamp(u, 0., 1.);
    float x[4], y[4];
    kja_pose::to_quat(a, x);
    kja_pose::to_quat(b, y);
    double d = 0;
    for (unsigned k = 0; k < 4; ++k) d += double(x[k]) * y[k];
    double q[4];
    for (unsigned k = 0; k < 4; ++k) q[k] = (1 - u) * x[k] + u * y[k] * (d < 0 ? -1 : 1);
    T o = kja_pose::quaternion(q[0], q[1], q[2], q[3]);
    o.p = a.p * (1 - u) + b.p * u;
    return o;
}
inline T transform(const Key& k) {
    T t = kja_pose::quaternion(k.q[0], k.q[1], k.q[2], k.q[3]);
    t.p = {k.p[0], k.p[1], k.p[2]};
    return t;
}
inline bool identity(const T& t, double tol = 2e-5) {
    if (kja_pose::length(t.p) > tol) return false;
    T i;
    for (unsigned k = 0; k < 9; ++k)
        if (std::fabs(t.r[k] - i.r[k]) > tol) return false;
    return true;
}
struct Bank {
    std::vector<Clip> clips;
    bool ready = false;
    const Clip* exact(uint32_t f, uint32_t a, uint32_t v) const {
        if (!ready) return nullptr;
        for (const auto& c : clips)
            if (c.family == f && c.action == a && c.variant == v) return &c;
        return nullptr;
    }
    const Clip* find(uint32_t f, uint32_t a) const {
        f = source_family(f);
        // All native base idles are static. Keep the authored quiet group animation.
        if (a == idle) return exact(f == pistol || f == dual ? pistol : heavy, a, 1);
        // These restrained candidates preserve contacts and avoid the 60cm pistol arc.
        return exact(f, a, (f == pistol || f == heavy) && a != move ? 1 : 0);
    }
    bool parse(const std::vector<uint8_t>& data) {
        ready = false;
        clips.clear();
        size_t at = 0;
        auto read = [&](void* out, size_t n) {
            if (at > data.size() || n > data.size() - at) return false;
            std::memcpy(out, data.data() + at, n);
            at += n;
            return true;
        };
        char tag[8];
        uint32_t version = 0, count = 0;
        if (data.size() > 2 * 1024 * 1024 || !read(tag, 8) || std::memcmp(tag, "KJAFPBA2", 8) || !read(&version, 4) ||
            version != 2 || !read(&count, 4) || count != 22)
            return false;
        for (uint32_t j = 0; j < count; ++j) {
            Clip c;
            uint32_t n = 0;
            if (!read(c.name, 32) || !std::memchr(c.name, 0, 32) || !read(&c.family, 4) || !read(&c.action, 4) ||
                !read(&c.variant, 4) || !read(&c.seconds, 4) || !read(&n, 4))
                return false;
            const char* expect = wanted(c.family, c.action, c.variant);
            if (!expect || std::strcmp(c.name, expect) || !std::isfinite(c.seconds) || c.seconds < .1 ||
                c.seconds > 7 || n < 2 || n > 1001)
                return false;
            for (const auto& old : clips)
                if (old.family == c.family && old.action == c.action && old.variant == c.variant) return false;
            c.keys.resize(n);
            if (!read(c.keys.data(), n * sizeof(Key))) return false;
            for (uint32_t k = 0; k < n; ++k) {
                const auto& v = c.keys[k];
                if (!std::isfinite(v.t) || v.t < 0 || v.t > c.seconds + 1e-5 || (k && v.t <= c.keys[k - 1].t))
                    return false;
                double norm = 0;
                for (float q : v.q) {
                    if (!std::isfinite(q)) return false;
                    norm += double(q) * q;
                }
                for (float p : v.p)
                    if (!std::isfinite(p) || std::fabs(p) > .75) return false;
                if (std::fabs(norm - 1) > .001) return false;
            }
            if (c.keys.front().t != 0 || std::fabs(c.keys.back().t - c.seconds) > 1e-5 ||
                !identity(transform(c.keys.front())) || !identity(transform(c.keys.back())))
                return false;
            clips.push_back(std::move(c));
        }
        ready = at == data.size() && clips.size() == 22;
        return ready;
    }
};
inline T sample(const Clip& c, double time) {
    time = std::clamp(time, 0., double(c.seconds));
    auto b = std::lower_bound(c.keys.begin(), c.keys.end(), time, [](const Key& k, double t) { return k.t < t; });
    if (b == c.keys.begin()) return transform(*b);
    if (b == c.keys.end()) return transform(c.keys.back());
    const auto& a = *(b - 1);
    return mix(transform(a), transform(*b), (time - a.t) / (b->t - a.t));
}
struct Owner {
    uint32_t session = 0, epoch = 0, actor = 0, revision = 0, right = 0, left = 0, area = 0;
    uint64_t body = 0;
    bool valid() const { return session && epoch && actor && revision && right && body; }
    bool same(const Owner& o) const {
        return session == o.session && epoch == o.epoch && actor == o.actor && revision == o.revision &&
               right == o.right && left == o.left && area == o.area && body == o.body;
    }
};
struct Input {
    Owner owner;
    uint32_t frame = 0, family = 0;
    uint64_t request = 0, shot = 0;
    double now = 0, speed = 0;
    bool valid = false, paused = false, busy = false, drawn = false, stationary = false, quiet = false,
         grounded = false, movement_verified = false, heat_verified = false, hot = false;
};
struct Config {
    bool enabled = true, idle_on = true, heat_on = true, move_on = true, scope_all = true;
};
inline Config config;
inline Bank bank;
inline bool owns_breath = false, owns_handling = false, owns_move = false;
struct Output {
    T delta;
    const Clip* clip = nullptr;
    uint32_t action = off;
    bool active = false, started = false;
    double cursor = 0;
    uint64_t serial = 0;
};
class Motion {
    Owner owner_;
    uint32_t frame_ = 0xffffffffu, family_ = 0;
    uint64_t request_ = 0, shot_ = 0, serial_ = 0;
    const Clip* clip_ = nullptr;
    uint32_t action_ = off;
    double now_ = -1, cursor_ = 0, quiet_ = 0, age_ = 0;
    bool hot_seen_ = false, heat_tracking_ = false;
    T held_, release_from_, entry_from_;
    Output out_;
    void clear() {
        clip_ = nullptr;
        action_ = off;
        cursor_ = 0;
        held_ = T{};
        out_ = {};
    }
    void enter(const Clip* c) {
        entry_from_ = held_;
        clip_ = c;
        action_ = c ? c->action : off;
        cursor_ = 0;
        age_ = 0;
        ++serial_;
    }
    void yield() {
        if (action_ != off && action_ != release) {
            release_from_ = held_;
            action_ = release;
            clip_ = nullptr;
            cursor_ = 0;
        }
    }
    Output result(bool started = false) {
        out_ = {held_, clip_, action_, action_ != off, started, cursor_, serial_};
        return out_;
    }

public:
    void reset() {
        const auto serial = serial_;
        *this = Motion{};
        serial_ = serial;
    }
    const Output& current() const { return out_; }
    Output step(const Input& i, const Config& cfg, const Bank& b) {
        if (!cfg.enabled || !b.ready || !i.owner.valid() || !std::isfinite(i.now) || !std::isfinite(i.speed) ||
            i.speed < 0) {
            reset();
            return {};
        }
        if (!owner_.same(i.owner) || family_ != i.family) {
            reset();
            owner_ = i.owner;
            family_ = i.family;
            request_ = i.request;
            shot_ = i.shot;
            now_ = i.now;
        }
        if (frame_ == i.frame) return result();
        const double dt = now_ < 0 ? 0 : i.now - now_;
        now_ = i.now;
        frame_ = i.frame;
        const bool shot = i.shot != shot_, requested = i.request > request_;
        shot_ = i.shot;
        request_ = i.request;
        bool episode = false;
        if (!i.heat_verified)
            heat_tracking_ = false;
        else if (!heat_tracking_) {
            hot_seen_ = i.hot;
            heat_tracking_ = true;
        } else if (!i.hot)
            hot_seen_ = false;
        else if (!hot_seen_) {
            hot_seen_ = true;
            episode = true;
        }
        if (i.paused) return result(); // drain request/shot/heat identities, freeze time
        if (!i.valid || !i.drawn || i.busy || dt < 0 || dt > .25) {
            clear();
            quiet_ = 0;
            return result();
        }
        cursor_ += dt;
        age_ += dt;
        const bool moving = cfg.move_on && i.movement_verified && i.grounded && i.speed > .01;
        if (shot || !i.quiet || !i.stationary)
            quiet_ = 0;
        else
            quiet_ += dt;
        if (shot || (action_ == flourish && !i.stationary) || (action_ == idle && (!cfg.idle_on || !i.quiet)) ||
            (action_ == vent && (!cfg.heat_on || !i.heat_verified)))
            yield();
        if (action_ == move && !moving) {
            clear();
            quiet_ = 0;
        } // zero moving contribution at rest/airborne
        bool start = false;
        if (!shot && cfg.heat_on && episode) {
            if (auto* c = b.find(i.family, vent)) {
                enter(c);
                start = true;
                quiet_ = 0;
            }
        } else if (!shot && requested && i.stationary && action_ != vent && action_ != flourish &&
                   !(i.heat_verified && i.hot)) {
            if (auto* c = b.find(i.family, flourish)) {
                enter(c);
                start = true;
                quiet_ = 0;
            }
        }
        if (action_ == release) {
            double u = std::clamp(cursor_ / .08, 0., 1.);
            held_ = mix(release_from_, T{}, u * u * (3 - 2 * u));
            if (u >= 1) clear();
            return result();
        }
        if (clip_) {
            if (action_ == idle || action_ == move)
                cursor_ = std::fmod(cursor_, double(clip_->seconds));
            else if (cursor_ >= clip_->seconds) {
                clear();
                quiet_ = 0;
            }
        }
        if (!shot && moving && (action_ == off || action_ == idle)) {
            if (auto* c = b.find(i.family, move)) {
                enter(c);
                start = true;
            }
        }
        if (!shot && action_ == off && i.quiet && i.stationary && quiet_ >= .25 && cfg.idle_on &&
            !(i.heat_verified && i.hot)) {
            if (auto* c = b.find(i.family, idle)) {
                enter(c);
                start = true;
            }
        }
        if (clip_) {
            T target = sample(*clip_, cursor_);
            if (action_ == move) target = mix(T{}, target, std::clamp(i.speed / 5., 0., 1.));
            const double u = std::clamp(age_ / .08, 0., 1.);
            held_ = mix(entry_from_, target, u * u * (3 - 2 * u));
        }
        return result(start);
    }
};
inline Motion motion;
// Immutable anatomical locals remain those of FPGRIP/FPHUMAN. One rigid motion carries both IK targets, roots, elbow
// hints and weapon axes; the camera is read.
inline bool apply(kja_pose::ArmOverride& o, V left, V forward, V up, const T& d) {
    if (!o.use[1] || !o.rotate[1] || !(o.weight > 0) || !kja_pose::finite(left) || !kja_pose::finite(forward) ||
        !kja_pose::finite(up))
        return false;
    const V right = left * -1, pivot = o.hand[1];
    auto local = [&](V v) { return V{kja_pose::dot(v, right), kja_pose::dot(v, forward), kja_pose::dot(v, up)}; };
    auto world = [&](V v) { return right * v.x + forward * v.y + up * v.z; };
    auto point = [&](V p) { return pivot + world(kja_pose::rotate(d, local(p - pivot)) + d.p); };
    auto dir = [&](V v) { return world(kja_pose::rotate(d, local(v))); };
    auto out = o;
    for (unsigned s = 0; s < 2; ++s)
        if (out.use[s]) {
            out.root[s] = point(out.root[s]);
            out.hand[s] = point(out.hand[s]);
            out.hint[s] = point(out.hint[s]);
            out.aim[s] = dir(out.aim[s]);
            out.aim_up[s] = dir(out.aim_up[s]);
            if (out.authored[s].valid && out.authored[s].roll) {
                for (auto* t : {&out.authored[s].bicep, &out.authored[s].forearm}) {
                    // Rotate each column of the authored world-space orientation.
                    T before = *t;
                    for (unsigned c = 0; c < 3; ++c) {
                        V v = dir({before.r[c], before.r[3 + c], before.r[6 + c]});
                        t->r[c] = v.x;
                        t->r[3 + c] = v.y;
                        t->r[6 + c] = v.z;
                    }
                }
            }
            if (!kja_pose::finite(out.root[s]) || !kja_pose::finite(out.hand[s]) || !kja_pose::finite(out.hint[s]) ||
                !kja_pose::finite(out.aim[s]) || !kja_pose::finite(out.aim_up[s]))
                return false;
        }
    o = out;
    return true;
}
}
