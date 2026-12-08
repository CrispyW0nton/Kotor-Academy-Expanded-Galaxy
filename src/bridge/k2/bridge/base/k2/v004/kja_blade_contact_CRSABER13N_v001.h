#pragma once
// 2.0-only. Swept saber blade against one frozen K2 triangle.
//  with the visible blade core radius. Byte-identical copies: bridge base/k2/v004/ and JA kja/ (next to
//  the identical mesh_collision_core_MESHCOLL01_v001.h). Pure math in K2 metres: no IO, clocks or state
//  other than the configured radius.
//  A contact is the exact MESHCOLL01 swept-quad crossing (kja_mesh::blade_surface, previous blade to
//  current blade) or, when that misses, the swept quad passing within `radius` of the triangle. Every
//  returned point lies on the target triangle; exact crossings always order before radius contacts.
#include "mesh_collision_core_MESHCOLL01_v001.h"
namespace kja_crsaber {
using kja_mesh::V;
using kja_mesh::Hit;
using kja_mesh::dot;
using kja_mesh::cross;
inline float radius_m = 0.f; // each side sets it from [kja] crsaber13n_blade_radius_mm; 0 until configured
inline float unit_clamp(float x) {
    return x < 0 ? 0 : x > 1 ? 1 : x;
}
// Closest points of segments p1-q1 and p2-q2 (Ericson, Real-Time Collision Detection 5.1.9); squared distance.
inline float segment_segment(V p1, V q1, V p2, V q2, V& c1, V& c2) {
    const V d1 = q1 - p1, d2 = q2 - p2, r = p1 - p2;
    const float a = dot(d1, d1), e = dot(d2, d2), f = dot(d2, r), eps = 1e-12f;
    float s = 0, t = 0;
    if (a <= eps && e <= eps) {
        c1 = p1;
        c2 = p2;
        return dot(c1 - c2, c1 - c2);
    }
    if (a <= eps) {
        t = unit_clamp(f / e);
    } else {
        const float c = dot(d1, r);
        if (e <= eps) {
            s = unit_clamp(-c / a);
        } else {
            const float b = dot(d1, d2), den = a * e - b * b;
            s = den > eps ? unit_clamp((b * f - c * e) / den) : 0.f;
            t = (b * s + f) / e;
            if (t < 0) {
                t = 0;
                s = unit_clamp(-c / a);
            } else if (t > 1) {
                t = 1;
                s = unit_clamp((b - c) / a);
            }
        }
    }
    c1 = p1 + d1 * s;
    c2 = p2 + d2 * t;
    return dot(c1 - c2, c1 - c2);
}
// Squared distance between triangle x,y,z and target triangle a,b,c for NON-intersecting triangles (the caller tested
// crossings first): the minimum over vertex-face and edge-edge pairs. onTarget = the target-side closest point.
// Degenerate quad halves give NaN candidates, which never compare smaller.
inline float triangle_triangle(V x, V y, V z, V a, V b, V c, V& onTarget) {
    float best = 3.0e38f;
    const V q[3] = {x, y, z}, t[3] = {a, b, c};
    for (V p : q) {
        const V k = kja_mesh::closest(p, a, b, c);
        const float d = dot(p - k, p - k);
        if (d < best) {
            best = d;
            onTarget = k;
        }
    }
    for (V p : t) {
        const V k = kja_mesh::closest(p, x, y, z);
        const float d = dot(p - k, p - k);
        if (d < best) {
            best = d;
            onTarget = p;
        }
    }
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 0; j < 3; ++j) {
            V c1{}, c2{};
            const float d = segment_segment(q[i], q[(i + 1) % 3], t[j], t[(j + 1) % 3], c1, c2);
            if (d < best) {
                best = d;
                onTarget = c2;
            }
        }
    return best;
}
inline Hit blade_near(V oldA, V oldB, V newA, V newB, V a, V b, V c, float radius) {
    Hit h = kja_mesh::blade_surface(oldA, oldB, newA, newB, a, b, c);
    if (h.hit || !(radius > 0)) return h;
    const V n = cross(b - a, c - a);
    if (dot(n, n) < 1e-20f) return {};
    V p1{}, p2{};
    const float d1 = triangle_triangle(oldA, oldB, newB, a, b, c, p1),
                d2 = triangle_triangle(oldA, newB, newA, a, b, c, p2);
    const bool first = d1 <= d2 || !(d2 == d2);
    const float d = first ? d1 : d2;
    if (!(d <= radius * radius)) return {};
    Hit out;
    out.hit = true;
    out.point = first ? p1 : p2;
    out.t = 1.f + std::sqrt(d); // after every exact crossing; nearer first
    kja_mesh::barycentric(out, a, b, c);
    out.normal = n;
    if (dot(out.normal, newB - oldB) > 0) out.normal = out.normal * -1;
    return out;
}
// Surface::blade_query with the broad phase inflated by the radius (same BVH, same triangle set).
inline Hit blade_query(const kja_mesh::Surface& s, V a, V b, V c, V d, float radius) {
    if (!(radius > 0)) return s.blade_query(a, b, c, d);
    kja_mesh::Bounds box;
    for (V p : {a, b, c, d}) box.add(p);
    const V r{radius, radius, radius};
    box.lo = box.lo - r;
    box.hi = box.hi + r;
    return s.query(box, [&](V x, V y, V z) { return blade_near(a, b, c, d, x, y, z, radius); });
}
}
