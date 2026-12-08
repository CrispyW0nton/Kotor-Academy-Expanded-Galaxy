#pragma once
#include "hurl_mesh139.h"
// OpenGL geometry only. The caller owns the camera, depth buffer and state scope.
namespace forcevisible139 {
inline Point operator+(Point a, Point b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline Point operator-(Point a, Point b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline Point operator*(Point a, float k) {
    return {a.x * k, a.y * k, a.z * k};
}
inline Point cross(Point a, Point b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Point unit(Point a) {
    const float length = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
    return length > .0001f ? a * (1.f / length) : Point{};
}
inline void vertex(Point p) {
    glVertex3f(p.x, p.y, p.z);
}
inline void arc_segment(Point a, Point b, Point eye, float width) {
    auto side = unit(cross(b - a, eye - a)) * width;
    vertex(a + side);
    vertex(a - side);
    vertex(b - side);
    vertex(b + side);
}
inline void draw_lightning(const Sample& s, Point eye, float t, unsigned seed, bool destruction = false) {
    const Point direction = s.b - s.a;
    const Point lateral = unit(cross(direction, eye - s.a));
    const Point vertical = unit(cross(direction, lateral));
    const float alpha = 1.f - t * .8f;
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (unsigned layer = 0; layer < 2; ++layer) {
        const bool core = layer == 1;
        if (destruction)
            glColor4f(core ? .88f : .53f, core ? .78f : .29f, 1.f, alpha * (core ? .92f : .66f));
        else
            glColor4f(1.f, core ? .95f : .68f, core ? .68f : .09f, alpha * (core ? .92f : .66f));
        glBegin(GL_QUADS);
        Point a = s.a;
        for (unsigned i = 1; i <= 16; ++i) {
            const float f = i / 16.f, fade = std::sin(f * 3.14159265f);
            const float phase = float(i * 83 + seed % 97);
            const auto b = s.a + direction * f +
                           lateral * (fade * std::sin(phase + t * 52.f) * (.12f + s.size * .025f)) +
                           vertical * (fade * std::cos(phase + t * 41.f) * (.08f + s.size * .02f));
            arc_segment(a, b, eye, core ? .027f : .046f);
            a = b;
        }
        glEnd();
    }
}
inline void draw_repulse(const Sample& s, float t) {
    const auto n = unit(s.b);
    const auto u = unit(cross(n, std::fabs(n.z) > .7f ? Point{1, 0, 0} : Point{0, 0, 1}));
    const auto v = cross(n, u);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (unsigned layer = 0; layer < 2; ++layer) {
        const float radius = s.size * (.08f + .92f * t) * (layer ? .75f : 1.f);
        const float width = layer ? .1f : .17f;
        glBegin(GL_TRIANGLE_STRIP);
        for (unsigned i = 0; i <= 64; ++i) {
            const float phase = i * (6.28318531f / 64.f);
            const auto ray = u * std::cos(phase) + v * std::sin(phase);
            glColor4f(.27f, .66f, 1.f, (1.f - t) * (layer ? .48f : .9f));
            vertex(s.a + ray * radius + n * .035f);
            glColor4f(.65f, .88f, 1.f, 0.f);
            vertex(s.a + ray * (radius + width) + n * .23f);
        }
        glEnd();
    }
}
inline void draw_sample(const Sample& s, Point eye, uint32_t now, unsigned seed) {
    const float age = float(now - s.stamp);
    if (s.stage == judgment) {
        draw_lightning(s, eye, age / 410.f, seed);
        return;
    }
    if (s.stage == repulse) {
        draw_repulse(s, age / 625.f);
        return;
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (s.stage == flight) {
        kja_hurl_mesh139::draw(0, s.a.x, s.a.y, s.a.z, s.size, float(now % 10000) * .012f, 1.f);
    } else if (s.stage == shatter) {
        const float t = age * .001f;
        for (unsigned i = 0; i < 12; ++i) {
            const float angle = i * 2.39996323f;
            const auto outgoing = Point{std::cos(angle), std::sin(angle), .65f + (i % 4) * .21f} + s.b * .35f;
            const auto p = s.a + outgoing * (t * (1.9f + i * .14f)) + Point{0, 0, -3.6f * t * t};
            kja_hurl_mesh139::draw(1, p.x, p.y, p.z, .037f + s.size * (.12f + float(i % 3) * .04f), angle + t * 12.f,
                                   1.f - age / 460.f);
        }
    }
}
}
