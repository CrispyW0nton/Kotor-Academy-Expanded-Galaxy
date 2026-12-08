#pragma once
#include <array>
#include <cmath>
#include <cstdint>

namespace jetgren236 {
struct V {
    double x = 0, y = 0, z = 0;
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    V operator*(double k) const { return {x * k, y * k, z * k}; }
};
inline bool finite(V p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline double length(V v) {
    return std::hypot(std::hypot(v.x, v.y), v.z);
}
inline V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline bool nozzle_pair(V l, V r, V ld, V rd) {
    if (!finite(l) || !finite(r) || !finite(ld) || !finite(rd)) return false;
    const auto separation = length(l - r), a = length(ld), b = length(rd);
    return separation >= .08 && separation <= .55 && a >= .98 && a <= 1.02 && b >= .98 && b <= 1.02;
}

constexpr double radius = .69; // stock thermal EFX's 25.5–29 units at 40 units/m
constexpr double maxBelow = .85, maxAbove = .065;
struct Vertex {
    V pos;
    float u = 0, v = 0;
};
struct Patch {
    std::array<Vertex, 9> vertices{};
    std::array<unsigned char, 24> indexes{};
    unsigned count = 0;
};

template <class Trace, class Connected> Patch conform(V blast, Trace trace, Connected connected) {
    Patch patch;
    if (!finite(blast)) return patch;
    std::array<bool, 9> found{};
    for (int i = 0; i < 9; ++i) {
        const auto x = blast.x + (i % 3 - 1) * radius, y = blast.y + (i / 3 - 1) * radius;
        double z = 0;
        if (!trace(V{x, y, blast.z + maxAbove}, V{x, y, blast.z - maxBelow}, z) || !std::isfinite(z) ||
            z > blast.z + maxAbove || z < blast.z - maxBelow)
            continue;
        found[i] = true;
        patch.vertices[i] = {{x, y, z}, float(i % 3) * .5f, float(i / 3) * .5f};
    }
    if (!found[4]) return {};
    const auto center = patch.vertices[4].pos;
    for (int i = 0; i < 9; ++i)
        if (i != 4 && found[i]) found[i] = connected(center, patch.vertices[i].pos);
    V normal{};
    if (found[1] && found[3] && found[5] && found[7])
        normal = cross(patch.vertices[5].pos - patch.vertices[3].pos, patch.vertices[7].pos - patch.vertices[1].pos);
    else
        normal = {0, 0, 1};
    const auto norm = length(normal);
    if (!(norm > 1.e-5 && normal.z / norm >= .8)) return {};
    normal = normal * (1. / norm);
    auto near_plane = [&](int i) { return found[i] && std::abs(dot(patch.vertices[i].pos - center, normal)) <= .055; };
    auto triangle = [&](int a, int b, int c) {
        if (!near_plane(a) || !near_plane(b) || !near_plane(c)) return;
        const auto n =
            cross(patch.vertices[b].pos - patch.vertices[a].pos, patch.vertices[c].pos - patch.vertices[a].pos);
        if (!(dot(n, normal) > .8 * length(n))) return;
        for (int i : {a, b, c}) patch.indexes[patch.count++] = static_cast<unsigned char>(i);
    };
    for (int i : {0, 1, 3, 4}) {
        triangle(i, i + 1, i + 4);
        triangle(i, i + 4, i + 3);
    }
    // Let the host draw depth-tested marks with a very small surface offset.
    for (auto& v : patch.vertices) v.pos = v.pos + normal * .004;
    return patch;
}

inline bool burns(uint32_t spell) {
    return spell == 87 || spell == 89 || spell == 94;
}
}
