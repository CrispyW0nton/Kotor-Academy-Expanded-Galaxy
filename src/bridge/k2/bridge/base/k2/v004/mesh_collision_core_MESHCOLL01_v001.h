#pragma once
//  GPL-2.0-only. Positions and distances are K2 metres. No native IO or clocks.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <vector>
namespace kja_mesh {
struct V {
    float x = 0, y = 0, z = 0;
};
constexpr V operator+(V a, V b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
constexpr V operator-(V a, V b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
constexpr V operator*(V a, float k) {
    return {a.x * k, a.y * k, a.z * k};
}
constexpr float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
constexpr V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
constexpr float absf(float x) {
    return x < 0 ? -x : x;
}
constexpr float minf(float a, float b) {
    return a < b ? a : b;
}
constexpr float maxf(float a, float b) {
    return a > b ? a : b;
}
constexpr float component(V a, unsigned i) {
    return i == 0 ? a.x : i == 1 ? a.y : a.z;
}
inline bool finite(V v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
inline V unit(V v) {
    float s = dot(v, v);
    return s > 1e-20f ? v * (1 / std::sqrt(s)) : V{};
}
struct Triangle {
    uint32_t a = 0, b = 0, c = 0, node = 0;
};
struct Hit {
    bool hit = false, startsolid = false;
    float t = 1, u = 0, v = 0;
    V point{}, normal{};
    uint32_t triangle = 0, node = 0, bone = 0;
};
struct Bounds {
    V lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
    void add(V p) {
        lo = {minf(lo.x, p.x), minf(lo.y, p.y), minf(lo.z, p.z)};
        hi = {maxf(hi.x, p.x), maxf(hi.y, p.y), maxf(hi.z, p.z)};
    }
};
constexpr bool overlap(V al, V ah, V bl, V bh) {
    return al.x <= bh.x && al.y <= bh.y && al.z <= bh.z && ah.x >= bl.x && ah.y >= bl.y && ah.z >= bl.z;
}
// Inclusive barycentrics. The relative determinant bound rejects only degenerate triangles; both windings are queried
// (MDL meshes are not assumed watertight).
constexpr Hit segment(V from, V to, V a, V b, V c) {
    const V d = to - from, e = b - a, f = c - a, n = cross(e, f);
    if (dot(n, n) < 1e-20f) return {};
    const V h = cross(d, f);
    const float det = dot(e, h);
    if (absf(det) < 1e-12f) {
        const float tolerance = 1e-7f * (absf(n.x) + absf(n.y) + absf(n.z));
        if (absf(dot(n, from - a)) > tolerance || absf(dot(n, to - a)) > tolerance) return {};
        const unsigned drop = absf(n.x) >= absf(n.y) && absf(n.x) >= absf(n.z) ? 0 : absf(n.y) >= absf(n.z) ? 1 : 2;
        const unsigned x = drop == 0 ? 1 : 0, y = drop == 2 ? 1 : 2;
        const float ex = component(e, x), ey = component(e, y), fx = component(f, x), fy = component(f, y),
                    den = ex * fy - ey * fx;
        const V s = from - a;
        const float sx = component(s, x), sy = component(s, y);
        const float u = (sx * fy - sy * fx) / den, v = (ex * sy - ey * sx) / den;
        if (u >= 0 && v >= 0 && u + v <= 1) return {true, false, 0, u, v, from, n};
        const V starts[3] = {a, b, c}, ends[3] = {b, c, a};
        float best = 2;
        const float dx = component(d, x), dy = component(d, y);
        for (unsigned i = 0; i < 3; ++i) {
            const V edge = ends[i] - starts[i], r = starts[i] - from;
            const float jx = component(edge, x), jy = component(edge, y), rx = component(r, x), ry = component(r, y),
                        z = dx * jy - dy * jx;
            if (absf(z) > 1e-20f) {
                const float t = (rx * jy - ry * jx) / z, k = (rx * dy - ry * dx) / z;
                if (t >= 0 && t <= 1 && k >= 0 && k <= 1) best = minf(best, t);
            } else if (absf(rx * dy - ry * dx) < 1e-12f && (absf(dx) > 1e-20f || absf(dy) > 1e-20f)) {
                const float p = absf(dx) > absf(dy) ? rx / dx : ry / dy;
                const float q = absf(dx) > absf(dy) ? (rx + jx) / dx : (ry + jy) / dy;
                const float lo = minf(p, q), hi = maxf(p, q);
                if (hi >= 0 && lo <= 1) best = minf(best, maxf(0, lo));
            }
        }
        if (best > 1) return {};
        const V p = from + d * best - a;
        const float px = component(p, x), py = component(p, y);
        return {true, false, best, (px * fy - py * fx) / den, (ex * py - ey * px) / den, from + d * best, n};
    }
    const V s = from - a;
    const float u = dot(s, h) / det;
    if (u < 0 || u > 1) return {};
    const V q = cross(s, e);
    const float v = dot(d, q) / det;
    if (v < 0 || u + v > 1) return {};
    const float t = dot(f, q) / det;
    if (t < 0 || t > 1) return {};
    return {true, false, t, u, v, from + d * t, dot(n, d) > 0 ? n * -1 : n};
}
// Continuous translating axis-aligned box vs a frozen triangle. SAT axes are triangle normal, three box axes and 9
// edge/box-axis crosses. The intersection of all 13 time intervals is exact, including triangle edges/corners.
constexpr Hit swept_box(V from, V to, V half, V a, V b, V c) {
    const V d = to - from, edges[3] = {b - a, c - b, a - c}, basis[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const V face = cross(b - a, c - a);
    if (dot(face, face) < 1e-20f) return {};
    float enter = 0, leave = 1;
    V normal = face;
    bool starts = true;
    for (unsigned i = 0; i < 13; ++i) {
        const V axis = i == 0 ? face : i < 4 ? basis[i - 1] : cross(edges[(i - 4) / 3], basis[(i - 4) % 3]);
        if (dot(axis, axis) < 1e-20f) continue;
        const float p = dot(a, axis), q = dot(b, axis), r = dot(c, axis);
        const float radius = absf(axis.x) * half.x + absf(axis.y) * half.y + absf(axis.z) * half.z;
        const float lo = minf(p, minf(q, r)) - radius, hi = maxf(p, maxf(q, r)) + radius;
        const float s = dot(from, axis), speed = dot(d, axis);
        if (s < lo || s > hi) starts = false;
        if (absf(speed) < 1e-20f) {
            if (s < lo || s > hi) return {};
            continue;
        }
        float t0 = (lo - s) / speed, t1 = (hi - s) / speed;
        V n = speed > 0 ? axis * -1 : axis;
        if (t0 > t1) {
            const float tmp = t0;
            t0 = t1;
            t1 = tmp;
        }
        if (t0 > enter) {
            enter = t0;
            normal = n;
        }
        leave = minf(leave, t1);
        if (enter > leave) return {};
    }
    if (leave < 0 || enter > 1) return {};
    return {true, starts, maxf(0, enter), 0, 0, from + d * maxf(0, enter), normal};
}
constexpr V closest(V p, V a, V b, V c) {
    const V ab = b - a, ac = c - a, ap = p - a;
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return a;
    const V bp = p - b;
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + ab * (d1 / (d1 - d3));
    const V cp = p - c;
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + ac * (d2 / (d2 - d6));
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    const float sum = va + vb + vc;
    if (absf(sum) < 1e-20f) return a;
    return a + ab * (vb / sum) + ac * (vc / sum);
}
constexpr void barycentric(Hit& h, V a, V b, V c) {
    const V e = b - a, f = c - a, p = h.point - a;
    const float ee = dot(e, e), ef = dot(e, f), ff = dot(f, f), den = ee * ff - ef * ef;
    if (absf(den) > 1e-20f) {
        h.u = (dot(p, e) * ff - dot(p, f) * ef) / den;
        h.v = (dot(p, f) * ee - dot(p, e) * ef) / den;
    }
}
// Piecewise-linear blade swept surface: old blade, new blade, and two triangles joining their endpoints. Every returned
// point lies on a target triangle. It does not fill the blade's broad AABB or assume its motion is a rigid capsule.
constexpr Hit blade_surface(V oldA, V oldB, V newA, V newB, V a, V b, V c) {
    if (dot(cross(b - a, c - a), cross(b - a, c - a)) < 1e-20f) return {};
    Hit best;
    const V starts[2] = {oldA, newA}, ends[2] = {oldB, newB};
    for (unsigned j = 0; j < 2; ++j) {
        auto h = segment(starts[j], ends[j], a, b, c);
        if (h.hit) {
            h.t = float(j);
            if (!best.hit || h.t < best.t) best = h;
        }
    }
    const V s[6] = {oldA, oldB, newB, oldA, newB, newA};
    for (unsigned k = 0; k < 2; ++k) {
        const V x = s[3 * k], y = s[3 * k + 1], z = s[3 * k + 2];
        const V ts[3] = {a, b, c}, te[3] = {b, c, a};
        const V qs[3] = {x, y, z}, qe[3] = {y, z, x};
        for (unsigned j = 0; j < 3; ++j) {
            auto h = segment(qs[j], qe[j], a, b, c);
            if (!h.hit) {
                auto t = segment(ts[j], te[j], x, y, z);
                if (t.hit) {
                    h = t;
                    barycentric(h, a, b, c);
                }
            }
            if (h.hit) {
                const float ta = k == 0 ? (j == 0 ? 0.f : h.t) : h.t;
                h.t = ta;
                if (!best.hit || h.t < best.t) best = h;
            }
        }
        // Coplanar containment, including a zero-speed blade on the surface.
        for (V p : qs) {
            const V q = closest(p, a, b, c);
            if (dot(p - q, p - q) <= 1e-12f) {
                Hit h;
                h.hit = true;
                h.point = q;
                h.t = 0;
                barycentric(h, a, b, c);
                best = h;
            }
        }
        for (V p : ts) {
            const V q = closest(p, x, y, z);
            if (dot(p - q, p - q) <= 1e-12f) {
                Hit h;
                h.hit = true;
                h.point = p;
                h.t = 0;
                barycentric(h, a, b, c);
                best = h;
            }
        }
    }
    if (best.hit) {
        best.normal = cross(b - a, c - a);
        if (dot(best.normal, newB - oldB) > 0) best.normal = best.normal * -1;
    }
    return best;
}
// Finite slab test prunes ray BVH nodes; a ray's enclosing AABB alone visits most of a large creature even when the ray
// misses those nodes.
inline bool segment_bounds(V a, V b, const Bounds& box) {
    float enter = 0, leave = 1;
    const V d = b - a;
    for (unsigned j = 0; j < 3; ++j) {
        const float at = component(a, j), speed = component(d, j), lo = component(box.lo, j), hi = component(box.hi, j);
        if (std::fabs(speed) < 1e-12f) {
            if (at < lo || at > hi) return false;
            continue;
        }
        float t0 = (lo - at) / speed, t1 = (hi - at) / speed;
        if (t0 > t1) std::swap(t0, t1);
        enter = std::max(enter, t0);
        leave = std::min(leave, t1);
        if (enter > leave) return false;
    }
    return true;
}
inline float bounds_distance2(V p, const Bounds& box) {
    float total = 0;
    for (unsigned j = 0; j < 3; ++j) {
        const float x = component(p, j), d = x < component(box.lo, j)   ? component(box.lo, j) - x
                                             : x > component(box.hi, j) ? x - component(box.hi, j)
                                                                        : 0;
        total += d * d;
    }
    return total;
}
struct Branch {
    Bounds bounds;
    uint32_t begin = 0, count = 0, left = 0, right = 0;
};
struct Surface {
    std::vector<V> vertices;
    std::vector<Triangle> triangles;
    std::vector<uint32_t> order;
    std::vector<Branch> branches;
    uint32_t build(uint32_t begin, uint32_t count) {
        const uint32_t index = uint32_t(branches.size());
        branches.push_back({});
        Bounds box, centers;
        for (uint32_t i = begin; i < begin + count; ++i) {
            const auto& t = triangles[order[i]];
            box.add(vertices[t.a]);
            box.add(vertices[t.b]);
            box.add(vertices[t.c]);
            centers.add((vertices[t.a] + vertices[t.b] + vertices[t.c]) * (1.f / 3));
        }
        branches[index].bounds = box;
        branches[index].begin = begin;
        branches[index].count = count;
        if (count <= 8) return index;
        const V ext = centers.hi - centers.lo;
        const unsigned axis = ext.x >= ext.y && ext.x >= ext.z ? 0 : ext.y >= ext.z ? 1 : 2;
        const uint32_t middle = begin + count / 2;
        std::nth_element(order.begin() + begin, order.begin() + middle, order.begin() + begin + count,
                         [&](uint32_t i, uint32_t j) {
                             const auto& a = triangles[i];
                             const auto& b = triangles[j];
                             return component(vertices[a.a] + vertices[a.b] + vertices[a.c], axis) <
                                    component(vertices[b.a] + vertices[b.b] + vertices[b.c], axis);
                         });
        const auto l = build(begin, count / 2), r = build(middle, count - count / 2);
        branches[index].count = 0;
        branches[index].left = l;
        branches[index].right = r;
        return index;
    }
    void rebuild() {
        order.resize(triangles.size());
        std::iota(order.begin(), order.end(), 0u);
        branches.clear();
        branches.reserve(triangles.size() / 2 + 1);
        if (!triangles.empty()) build(0, uint32_t(triangles.size()));
    }
    // Caller proves identical triangle indices before retaining the partition. Reverse preorder visits children before
    // their parent, O(triangles).
    void refit() {
        if (branches.empty()) {
            rebuild();
            return;
        }
        for (size_t i = branches.size(); i-- > 0;) {
            auto& branch = branches[i];
            Bounds bounds;
            if (branch.count) {
                for (unsigned j = branch.begin; j < branch.begin + branch.count; ++j) {
                    const auto& t = triangles[order[j]];
                    bounds.add(vertices[t.a]);
                    bounds.add(vertices[t.b]);
                    bounds.add(vertices[t.c]);
                }
            } else {
                bounds.add(branches[branch.left].bounds.lo);
                bounds.add(branches[branch.left].bounds.hi);
                bounds.add(branches[branch.right].bounds.lo);
                bounds.add(branches[branch.right].bounds.hi);
            }
            branch.bounds = bounds;
        }
    }
    template <class Query> Hit query(const Bounds& box, Query test) const {
        Hit best;
        if (branches.empty()) return best;
        uint32_t stack[64]{}, n = 1;
        while (n) {
            const auto& branch = branches[stack[--n]];
            if (!overlap(box.lo, box.hi, branch.bounds.lo, branch.bounds.hi)) continue;
            if (!branch.count) {
                if (n + 2 > 64) return {};
                stack[n++] = branch.left;
                stack[n++] = branch.right;
                continue;
            }
            for (uint32_t i = branch.begin; i < branch.begin + branch.count; ++i) {
                const uint32_t ti = order[i];
                const auto& t = triangles[ti];
                Bounds tri;
                tri.add(vertices[t.a]);
                tri.add(vertices[t.b]);
                tri.add(vertices[t.c]);
                if (!overlap(box.lo, box.hi, tri.lo, tri.hi)) continue;
                auto h = test(vertices[t.a], vertices[t.b], vertices[t.c]);
                if (h.hit && (!best.hit || h.t < best.t)) {
                    best = h;
                    best.triangle = ti;
                    best.node = t.node;
                }
            }
        }
        if (best.hit) best.normal = unit(best.normal);
        return best;
    }
    Hit segment_query(V a, V b) const {
        Bounds box;
        box.add(a);
        box.add(b);
        return query(box, [&](V x, V y, V z) { return segment(a, b, x, y, z); });
    }
    Hit ray_query(V a, V direction, float distance) const { return segment_query(a, a + unit(direction) * distance); }
    Hit box_query(V a, V b, V half) const {
        Bounds box;
        box.add(a - half);
        box.add(a + half);
        box.add(b - half);
        box.add(b + half);
        return query(box, [&](V x, V y, V z) {
            auto h = swept_box(a, b, half, x, y, z);
            if (h.hit) {
                h.point = closest(h.point, x, y, z);
                barycentric(h, x, y, z);
            }
            return h;
        });
    }
    Hit blade_query(V a, V b, V c, V d) const {
        Bounds box;
        for (V p : {a, b, c, d}) box.add(p);
        return query(box, [&](V x, V y, V z) { return blade_surface(a, b, c, d, x, y, z); });
    }
};
}
