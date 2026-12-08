//  GPL-2.0-only. GP1110: select a creature cut on the VISIBLE K2 skeleton.
#pragma once
#include "kja_dismember_DISM01_v001.h"
#include <cmath>
namespace kja_cut_query {
enum : uint32_t { Kind = 0x44534d32u, Capability = 0x20000000u };
#pragma pack(push, 8)
struct Query {
    uint32_t sequence, host_epoch, target_generation, attacker;
    uint32_t target, hit_sequence, maximum_level, flags;
    uint32_t kind;
    kja_vec3 swing, blade, point; // unit world directions, contact in K2 metres
    uint64_t qpc;
};
#pragma pack(pop)
static_assert(sizeof(Query) == sizeof(kja_cb_event), "visible-cut query ABI");
static_assert(offsetof(Query, kind) == offsetof(kja_cb_event, kind), "query discriminator");
static_assert(offsetof(Query, qpc) == offsetof(kja_cut_event, qpc), "query timestamp");
inline float dot(kja_vec3 a, kja_vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline kja_vec3 cross(kja_vec3 a, kja_vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline kja_vec3 normalized(kja_vec3 v) {
    float n = std::sqrt(dot(v, v));
    return n > .0001f ? kja_vec3{v.x / n, v.y / n, v.z / n} : kja_vec3{};
}
inline bool unit(kja_vec3 v) {
    float n = dot(v, v);
    return kja_cb::finite(v) && n > .98f && n < 1.02f;
}
inline bool valid(const Query& q, uint64_t now, uint64_t freq) {
    return q.kind == Kind && !q.flags && q.maximum_level >= 1 && q.maximum_level <= 3 &&
           q.hit_sequence == uint32_t(q.sequence - 1) && kja_cb::fresh(q.qpc, now, freq) && kja_cb::finite(q.point) &&
           unit(q.swing) && unit(q.blade) && dot(cross(q.swing, q.blade), cross(q.swing, q.blade)) > .0001f;
}
inline kja_cb_event encode(const Query& q) {
    kja_cb_event e{};
    memcpy(&e, &q, sizeof e);
    return e;
}
inline Query decode(const kja_cb_event& e) {
    Query q{};
    memcpy(&q, &e, sizeof q);
    return q;
}
inline kja_cut_event cut(const Query& q) {
    kja_cut_event c{};
    c.sequence = q.sequence;
    c.host_epoch = q.host_epoch;
    c.target_generation = q.target_generation;
    c.attacker = q.attacker;
    c.target = q.target;
    c.hit_sequence = q.hit_sequence;
    c.limb = KJA_CUT_HEAD;
    c.kind = KJA_CB_DISMEMBER;
    c.normal = normalized(cross(q.swing, q.blade));
    c.point = q.point;
    c.qpc = q.qpc;
    return c; // limb is selected only AFTER the unchanged lethal Gate accepts this receipt
}
constexpr unsigned minimum_level(unsigned limb) {
    return limb == 1 || limb == 6 ? 3 : limb == 4 || limb == 5 ? 2 : 1;
}
// g_combat.cpp:G_GetHitLocFromSurfName: both directions perpendicular to cap axis (aoa .25 head/waist, .5 limbs),
// contact near tag. Distances in K2 metres.
constexpr bool near_cut(float distance2, float radius, float swingDot, float bladeDot, unsigned limb, unsigned level) {
    const float aoa = limb == 1 || limb == 6 ? .25f : .5f;
    return limb >= 1 && limb <= 6 && level >= minimum_level(limb) && radius > 0 && distance2 >= 0 &&
           distance2 < radius * radius && swingDot < aoa && swingDot > -aoa && bladeDot < aoa && bladeDot > -aoa;
}
}
