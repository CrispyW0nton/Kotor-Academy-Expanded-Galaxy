#pragma once
#include <cstdint>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <limits>
#include "../../protocol/kja_vfx_VFX01_v002.h"
namespace kja_fpmuzzle {
// Native metres. Matrices are column-major OpenGL clip transforms; no engine camera pointer, projection guess or
// previous-render sample is retained here.
struct V {
    double x = 0, y = 0, z = 0;
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    V operator*(double s) const { return {x * s, y * s, z * s}; }
};
inline double dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline double length(V a) {
    return std::sqrt(dot(a, a));
}
inline bool finite(V a) {
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}
inline V vec(kja_vec3 a) {
    return {a.x, a.y, a.z};
}
inline kja_vec3 native(V a) {
    return {float(a.x), float(a.y), float(a.z)};
}
struct Matrix {
    double m[16]{};
};
struct H {
    double x, y, z, w;
};
inline H transform(const Matrix& m, H p) {
    return {m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z + m.m[12] * p.w,
            m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z + m.m[13] * p.w,
            m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z + m.m[14] * p.w,
            m.m[3] * p.x + m.m[7] * p.y + m.m[11] * p.z + m.m[15] * p.w};
}
inline bool divide(H p, V& v) {
    if (!std::isfinite(p.w) || p.w <= 1e-8) return false;
    v = {p.x / p.w, p.y / p.w, p.z / p.w};
    return finite(v);
}
inline bool inverse(const Matrix& m, Matrix& out) {
    double a[4][8]{};
    for (unsigned r = 0; r < 4; ++r)
        for (unsigned c = 0; c < 4; ++c) {
            if (!std::isfinite(m.m[c * 4 + r])) return false;
            a[r][c] = m.m[c * 4 + r];
            a[r][c + 4] = r == c ? 1 : 0;
        }
    for (unsigned c = 0; c < 4; ++c) {
        unsigned pivot = c;
        for (unsigned r = c + 1; r < 4; ++r)
            if (std::fabs(a[r][c]) > std::fabs(a[pivot][c])) pivot = r;
        if (std::fabs(a[pivot][c]) < 1e-12) return false;
        for (unsigned k = 0; k < 8; ++k) {
            double t = a[c][k];
            a[c][k] = a[pivot][k];
            a[pivot][k] = t;
        }
        double d = a[c][c];
        for (auto& v : a[c]) v /= d;
        for (unsigned r = 0; r < 4; ++r)
            if (r != c) {
                d = a[r][c];
                for (unsigned k = 0; k < 8; ++k) a[r][k] -= d * a[c][k];
            }
    }
    for (unsigned r = 0; r < 4; ++r)
        for (unsigned c = 0; c < 4; ++c) out.m[c * 4 + r] = a[r][c + 4];
    return true;
}
struct Camera {
    Matrix clip{};
    V eye{}, forward{0, 0, 1};
    double near_m = .1;
};
inline bool valid(const Camera& c) {
    return finite(c.eye) && finite(c.forward) && std::fabs(length(c.forward) - 1) < 1e-5 && std::isfinite(c.near_m) &&
           c.near_m > 0;
}
enum class Mapping { invalid, behind, offscreen, ready };
// Project actual private-scene muzzle and lift its pixel ray through CURRENT world projection at the same forward
// depth. Both camera matrices are from the same prepared pass. Preserves screen alignment even when their FOVs differ.
inline Mapping projected_origin(V muzzle, const Camera& view, const Camera& world, V& out) {
    if (!finite(muzzle) || !valid(view) || !valid(world)) return Mapping::invalid;
    const double depth = dot(muzzle - view.eye, view.forward);
    if (depth <= view.near_m) return Mapping::behind;
    V ndc{};
    if (!divide(transform(view.clip, {muzzle.x, muzzle.y, muzzle.z, 1}), ndc)) return Mapping::behind;
    if (ndc.z < -1 || ndc.z > 1) return Mapping::behind;
    if (std::fabs(ndc.x) > 1 || std::fabs(ndc.y) > 1) return Mapping::offscreen;
    const double z = depth > world.near_m * 1.001 ? depth : world.near_m * 1.001;
    const V center = world.eye + world.forward * z;
    V center_ndc{};
    Matrix inv{};
    if (!divide(transform(world.clip, {center.x, center.y, center.z, 1}), center_ndc) || !inverse(world.clip, inv))
        return Mapping::invalid;
    if (!divide(transform(inv, {ndc.x, ndc.y, center_ndc.z, 1}), out)) return Mapping::invalid;
    return Mapping::ready;
}
inline bool blaster(uint32_t c) {
    return c >= KJA_W_PISTOL && c <= KJA_W_HEAVY;
}
struct Context {
    uint64_t session = 0, load = 0, resources = 0, appearance = 0, frame = 0;
    uint32_t epoch = 0, actor = 0, area = 0, revision = 0;
    uint32_t item[2]{};
    bool active = false, paused = false;
    bool valid() const { return active && !paused && session && load && resources && frame && epoch && actor && area; }
    bool same(const Context& b) const {
        return frame == b.frame && session == b.session && load == b.load && resources == b.resources &&
               appearance == b.appearance && epoch == b.epoch && actor == b.actor && area == b.area &&
               revision == b.revision && item[0] == b.item[0] && item[1] == b.item[1];
    }
};
struct Pending {
    bool used = false;
    Context context{};
    kja_vfx_event fire{}, latest{};
    uint64_t accepted_ms = 0;
};
enum class Resolve { wait, ready, occluded, refused };
struct Emission {
    V origin{}, velocity{}, offset{};
    double converge_m = 0;
    uintptr_t gob = 0;
    const char* hook = nullptr;
    bool flash = false;
};
inline bool representable(V v) {
    const double cap = std::numeric_limits<float>::max();
    return finite(v) && std::fabs(v.x) <= cap && std::fabs(v.y) <= cap && std::fabs(v.z) <= cap;
}
inline bool valid_emission(const Emission& e) {
    return representable(e.origin) && representable(e.velocity) && representable(e.offset) &&
           std::isfinite(e.converge_m) && e.converge_m >= 0 && e.converge_m <= std::numeric_limits<float>::max();
}
// Read-only collision authority reports obstruction. No damage trace, target or gameplay projectile is changed. An
// obstruction/unknown trace refuses the shifted prefix; the host may retain authoritative world rendering separately.
enum class Clearance { unknown, clear, blocked };
inline Resolve plan(const Pending& p, V muzzle, const Camera& view, const Camera& world, Clearance eye_to_muzzle,
                    Clearance muzzle_to_join, double join_m, Emission& out) {
    if (projected_origin(muzzle, view, world, out.origin) != Mapping::ready) return Resolve::refused;
    if (eye_to_muzzle != Clearance::clear || muzzle_to_join != Clearance::clear) return Resolve::occluded;
    const V velocity = vec(p.fire.velocity);
    const double speed = length(velocity);
    if (!finite(velocity) || !std::isfinite(join_m) || join_m <= 0 || speed < 1e-8) return Resolve::refused;
    const V from = vec(p.fire.position),
            join = (p.fire.flags & KJA_VFX_HITSCAN) ? vec(p.fire.endpoint) : from + velocity * (join_m / speed);
    V direction = join - out.origin;
    const double distance = length(direction);
    if (!finite(direction) || distance < 1e-8) return Resolve::refused;
    out.velocity = direction * ((p.fire.flags & KJA_VFX_HITSCAN) ? (1 / .06) : (speed / distance));
    out.offset = out.origin - from;
    out.converge_m = (p.fire.flags & KJA_VFX_HITSCAN) ? 0 : join_m;
    out.flash = true;
    return Resolve::ready;
}
class Queue {
    Pending slots_[64]{};

public:
    unsigned accepted = 0, duplicates = 0, discarded = 0, full = 0, emitted = 0;
    void clear() {
        for (auto& s : slots_)
            if (s.used) {
                s = {};
                ++discarded;
            }
    }
    bool contains(uint32_t id) const {
        for (const auto& s : slots_)
            if (s.used && s.fire.projectile == id) return true;
        return false;
    }
    bool submit(const kja_vfx_event& e, const Context& c, uint64_t now) {
        if (!c.valid() || e.kind != KJA_VFX_FIRE || !e.projectile || !kja_vfx_valid(&e) || !blaster(e.weapon_class) ||
            !e.item_id || e.item_id == 0x7f000000u || e.owner != c.actor || e.epoch != c.epoch ||
            e.revision != c.revision || e.item_id != c.item[(e.flags & KJA_VFX_LEFT) ? 1 : 0])
            return false;
        for (auto& s : slots_)
            if (s.used && s.fire.projectile == e.projectile) {
                ++duplicates;
                return false;
            }
        for (auto& s : slots_)
            if (!s.used) {
                s = {true, c, e, e, now};
                ++accepted;
                return true;
            }
        ++full;
        return false;
    }
    // Runtime still handles authoritative impacts/sounds; terminal events only cancel this delayed visual prefix and never
    // generate another FIRE.
    void follow(const kja_vfx_event& e) {
        for (auto& s : slots_)
            if (s.used && s.fire.projectile == e.projectile && s.context.epoch == e.epoch && s.fire.owner == e.owner &&
                s.fire.item_id == e.item_id && s.fire.revision == e.revision) {
                if (e.kind == KJA_VFX_MOVE)
                    s.latest = e;
                else if (e.kind == KJA_VFX_IMPACT || e.kind == KJA_VFX_DEFLECT || e.kind == KJA_VFX_END) {
                    s = {};
                    ++discarded;
                }
                return;
            }
    }
    template <class Resolver, class Emit>
    void consume(const Context& c, uint64_t prepared_pass, uint64_t now, Resolver&& resolve, Emit&& emit) {
        if (!c.valid()) {
            clear();
            return;
        }
        for (auto& s : slots_)
            if (s.used) {
                if (!s.context.same(c) || now < s.accepted_ms || now - s.accepted_ms > 100) {
                    s = {};
                    ++discarded;
                    continue;
                }
                if (!prepared_pass) continue;
                Emission e{};
                const Resolve r = resolve(s, prepared_pass, e);
                if (r == Resolve::wait) continue;
                const Pending owned = s;
                s = {};
                if (r == Resolve::ready && valid_emission(e)) {
                    emit(owned, e);
                    ++emitted;
                } else
                    ++discarded;
            }
    }
};
}
