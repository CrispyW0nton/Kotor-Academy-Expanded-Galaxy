// Pure production geometry. Render and compile-time tests consume the same mesh.
#pragma once
namespace kja_sabervfx05 {
struct V {
    double x = 0, y = 0, z = 0;
};
constexpr V operator+(V a, V b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
constexpr V operator-(V a, V b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
constexpr V operator*(V a, double b) {
    return {a.x * b, a.y * b, a.z * b};
}
constexpr double dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
constexpr V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
constexpr double abs(double x) {
    return x < 0 ? -x : x;
}
constexpr double clamp(double x, double lo, double hi) {
    return x < lo ? lo : x > hi ? hi : x;
}
constexpr unsigned family(unsigned packed) {
    return (packed & 255u) <= 10 ? (packed & 255u) : 0;
}
// Same enum numbering as kja_equipment_v001.h, including special crystals.
constexpr unsigned texture_family(unsigned packed) {
    return family(packed) == 0 ? 5 : family(packed);
}
struct UV {
    float u = 0, v = 0;
};
struct Quad {
    V p[4]{};
    UV uv[4]{};
    float alpha = 0;
};
struct Mesh {
    Quad quads[5]{};
    unsigned count = 0, colour = 0;
};
constexpr Quad plane(V a, V b, V across, double width, float va, float vb, float alpha) {
    return {{a - across * width, b - across * width, b + across * width, a + across * width},
            {{0, va}, {0, vb}, {1, vb}, {1, va}},
            alpha};
}
// The camera-axis shaft has the held texture's middle row. Native radial image halves close the root/tip; two axial
// caps keep an end-on blade visible.
constexpr Mesh blade(V base, V tip, V axis, V across, V cap_up, double width, double cap_length, float alpha,
                     unsigned packed) {
    Mesh m{};
    m.colour = texture_family(packed);
    m.count = 5;
    m.quads[0] = plane(base + axis * cap_length, tip - axis * cap_length, across, width, .5f, .5f, alpha);
    m.quads[1] = plane(base, base + axis * cap_length, across, width, 0, .5f, alpha);
    m.quads[2] = plane(tip - axis * cap_length, tip, across, width, .5f, 1, alpha);
    for (unsigned i = 0; i < 2; ++i) {
        const V c = i ? tip - axis * .006 : base + axis * .006;
        m.quads[3 + i] = {{c - across * width - cap_up * width, c - across * width + cap_up * width,
                           c + across * width + cap_up * width, c + across * width - cap_up * width},
                          {{0, 0}, {0, 1}, {1, 1}, {1, 0}},
                          alpha * .65f};
    }
    return m;
}
constexpr unsigned vertices(const Mesh& m) {
    return m.count * 4;
}
constexpr double projected_area(const Mesh& m, V view) {
    double area = 0;
    for (unsigned i = 0; i < m.count; ++i) {
        const auto& q = m.quads[i];
        area += abs(dot(cross(q.p[1] - q.p[0], q.p[3] - q.p[0]), view));
    }
    return area;
}
constexpr double tail_width(double t, double half_width) {
    return half_width * clamp(t, 0, 1);
}
constexpr double tail_alpha(double t) {
    return 4 * clamp(t, 0, 1) * (1 - clamp(t, 0, 1));
}
// Native scheduling identifies the right/primary item only. Left stays held.
constexpr bool thrown_hand(unsigned look, unsigned side) {
    return look == 1 || side == 0;
}
struct Settings {
    unsigned look = 2;
    double blade_width = .12, blade_min_px = 14, blade_alpha = .9;
    double spin_ms = 180, arc_ms = 45, arc_alpha = .16, arc_inner = .35;
    double ribbon_ms = 100, ribbon_width = .035, ribbon_alpha = .38;
    double hilt_length = .24, hilt_radius_gain = 1, hilt_alpha = 1;
    double moving_light_gain = .35, moving_light_radius = .30;
};
}
