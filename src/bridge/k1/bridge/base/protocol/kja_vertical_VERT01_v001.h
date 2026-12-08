// Portable policy shared by player and future ENEMY01..03 adapters.
#pragma once
#include "kja_protocol.h"
#include <cmath>
#include <cstring>
#include <algorithm>
namespace kja_vert {
constexpr unsigned max_volumes = 32;
struct Box {
    kja_vec3 lo, hi;
};
struct Rules {
    uint32_t global_cap = 2, module_cap = 2, mastery_level = 2, safe_landing_only = 1;
    float normal_scale = 0.65f;
    uint32_t volume_count = 0;
    Box volumes[max_volumes]{};
    float ground_tolerance = 0.08f, search_radius = 12.f, search_step = 0.25f;
    uint32_t airborne_timeout_ms = 2000;
    float landing_depth = 16.f, trace_step_s = 0.025f, trace_seconds = 4.f;
};
inline bool finite(kja_vec3 p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline float distance2(kja_vec3 a, kja_vec3 b) {
    float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x * x + y * y + z * z;
}
inline bool valid(const Rules& r) {
    if (r.global_cap > 3 || r.module_cap > 3 || r.mastery_level < 2 || r.mastery_level > 3 || r.safe_landing_only > 1 ||
        !std::isfinite(r.normal_scale) || r.normal_scale < 0 || r.normal_scale > 2 || r.volume_count > max_volumes ||
        !std::isfinite(r.ground_tolerance) || r.ground_tolerance < 0 || r.ground_tolerance > 0.25f ||
        !std::isfinite(r.search_radius) || r.search_radius <= 0 || r.search_radius > 64 ||
        !std::isfinite(r.search_step) || r.search_step < 0.1f || r.search_step > 2 ||
        r.search_radius / r.search_step > 64 || !r.airborne_timeout_ms || r.airborne_timeout_ms > 10000 ||
        !std::isfinite(r.landing_depth) || r.landing_depth <= 0 || r.landing_depth > 64 ||
        !std::isfinite(r.trace_step_s) || r.trace_step_s < 0.01f || r.trace_step_s > 0.05f ||
        !std::isfinite(r.trace_seconds) || r.trace_seconds < 0.5f || r.trace_seconds > 8)
        return false;
    for (unsigned i = 0; i < r.volume_count; ++i) {
        auto b = r.volumes[i];
        if (!finite(b.lo) || !finite(b.hi) || b.lo.x > b.hi.x || b.lo.y > b.hi.y || b.lo.z > b.hi.z) return false;
    }
    return true;
}
// Controlled Jedi without the Guardian feat chain get the configured base JKA jump. Feats still upgrade it; the same
// global/module caps constrain both. This policy argument changes no shared-memory layout or native K2 feats.
inline bool force_user_class(unsigned id) {
    return (id >= 3 && id <= 5) || (id >= 11 && id <= 16);
}
inline unsigned jump_rank(bool feat101, bool feat102, bool feat103, const Rules& r, unsigned base_rank = 0) {
    if (!valid(r)) return 0;
    unsigned rank = feat103 ? r.mastery_level : feat102 ? 2u : feat101 ? 1u : 0u;
    if (base_rank <= 3) rank = std::max(rank, base_rank);
    return std::min(rank, std::min(r.global_cap, r.module_cap));
}
inline bool no_jump(kja_vec3 feet, float radius, float height, const Rules& r) {
    if (!finite(feet) || !valid(r) || !std::isfinite(radius) || !std::isfinite(height) || radius < 0 || height <= 0)
        return true;
    for (unsigned i = 0; i < r.volume_count; ++i) {
        auto b = r.volumes[i];
        if (feet.x + radius >= b.lo.x && feet.x - radius <= b.hi.x && feet.y + radius >= b.lo.y &&
            feet.y - radius <= b.hi.y && feet.z + height >= b.lo.z && feet.z <= b.hi.z)
            return true;
    }
    return r.normal_scale == 0;
}
struct Surface {
    kja_vec3 point{};
    int room = -1, face = -1;
};
enum class Reason { ground, airborne, off_mesh, urgent, timeout, no_clear, world_changed };
enum class Action { wait, move, release, refuse };
struct Decision {
    Action action = Action::refuse;
    Reason reason = Reason::no_clear;
    Surface target{};
};
// Callback contract: project BELOW the requested z (+ tolerance); query clearance afresh for the current actor radius
// and all three native blocker classes.
template <class Query> bool exact(Query& q, kja_vec3 p, const Rules& r, Surface& s) {
    return finite(p) && q.project(p, r.ground_tolerance, s) && finite(s.point) && s.room >= 0 && s.face >= 0 &&
           s.point.x == p.x && s.point.y == p.y && s.point.z <= p.z + r.ground_tolerance && q.clear(s.point);
}
// Nearest of a bounded square lattice, with full 3D distance scoring. This is deliberately NOT advertised as the
// mathematical nearest point on arbitrary meshes.
template <class Query> bool nearest(Query& q, kja_vec3 p, const Rules& r, Surface& best) {
    if (!valid(r) || !finite(p)) return false;
    bool found = false;
    float d = INFINITY;
    int n = int(std::ceil(r.search_radius / r.search_step));
    for (int x = -n; x <= n; ++x)
        for (int y = -n; y <= n; ++y) {
            kja_vec3 a{p.x + x * r.search_step, p.y + y * r.search_step, p.z};
            const float xy = (a.x - p.x) * (a.x - p.x) + (a.y - p.y) * (a.y - p.y);
            if (xy > r.search_radius * r.search_radius || xy >= d) continue;
            Surface s;
            if (!exact(q, a, r, s)) continue;
            float dd = distance2(s.point, p);
            if (dd < d) {
                best = s;
                d = dd;
                found = true;
            }
        }
    return found;
}
struct Handoff {
    bool pending = false;
    uint32_t epoch = 0;
    uint64_t since_ms = 0;
    void reset() { *this = Handoff{}; }
    template <class Query>
    Decision step(Query& q, kja_vec3 feet, bool grounded, bool urgent, uint32_t world_epoch, uint64_t now_ms,
                  const Rules& r) {
        if (!world_epoch || !valid(r) || !finite(feet)) {
            reset();
            return {};
        }
        if (pending && epoch != world_epoch) {
            reset();
            return {Action::refuse, Reason::world_changed, {}};
        }
        if (!pending) {
            pending = true;
            epoch = world_epoch;
            since_ms = now_ms;
        }
        const bool expired = now_ms < since_ms || now_ms - since_ms >= r.airborne_timeout_ms;
        if (!grounded && !urgent && !expired) return {Action::wait, Reason::airborne, {}};
        Surface s;
        if (grounded && exact(q, feet, r, s) && std::fabs(feet.z - s.point.z) <= r.ground_tolerance) {
            reset();
            return {Action::release, Reason::ground, s};
        }
        if (!nearest(q, feet, r, s)) return {Action::refuse, Reason::no_clear, {}};
        if (urgent || expired) {
            reset();
            return {Action::release, urgent ? Reason::urgent : Reason::timeout, s};
        }
        // Caller must perform a collision-driven JA walk/hop, then call again on actual ground contact. A timer or
        // requested destination is never arrival.
        return {Action::move, Reason::off_mesh, s};
    }
};
// Sidecar is rules only. FP02 Request.jump_rank remains the only player rank wire.
constexpr uint32_t magic = 0x31545256u, version = 1;
constexpr const char* mapping_name = "Local\\EGTEST01_v002.KotorJABridge.Vertical.VERT01.v1";
struct Packet {
    volatile uint32_t seq;
    uint32_t frame;
    uint64_t qpc;
    uint32_t enabled, epoch, actor, area;
    char module[32];
    Rules rules;
};
struct Shared {
    uint32_t magic, version, size, reserved;
    Packet k2;
};
static_assert(sizeof(Box) == 24, "VERT01 AABB ABI");
static_assert(sizeof(Rules) == 820, "VERT01 rules ABI");
static_assert(sizeof(Packet) == 888, "VERT01 packet ABI");
} // namespace kja_vert
