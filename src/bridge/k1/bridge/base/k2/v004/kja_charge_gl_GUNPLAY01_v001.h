#pragma once
// Source-primitive port of retail JA additive sprites/lines. Not a .efx loader. Included only inside the existing
// bridge GL boundary; never called by fixtures.
#include "kja_charge_assets_GUNPLAY01_v001.h"
#include <vector>
// The purely additive sprites vanished on bright scenes (the Foundry grid is near white). Textures now carry alpha =
// their brightest channel and every quad is drawn twice: alpha-blended (holds its colour on any background), then
// additive (glow).
namespace kja_charge_gl {
using V = kja_fpmuzzle::V;
inline V cross(V a, V b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline bool unit(V v, V& out) {
    const double n = kja_fpmuzzle::length(v);
    if (!(n > 1e-8) || !std::isfinite(n)) return false;
    out = v * (1. / n);
    return true;
}
class Textures {
    HGLRC context_ = nullptr;
    GLuint ball_ = 0, line_ = 0;
    static GLuint upload(unsigned w, unsigned h, const unsigned char* rgb) {
        GLuint t = 0;
        glGenTextures(1, &t);
        if (!t) return 0;
        glBindTexture(GL_TEXTURE_2D, t);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        std::vector<unsigned char> rgba(size_t(w) * h * 4);
        for (size_t i = 0, n = size_t(w) * h; i < n; ++i) {
            const unsigned char r = rgb[i * 3], g = rgb[i * 3 + 1], b = rgb[i * 3 + 2];
            rgba[i * 4] = r;
            rgba[i * 4 + 1] = g;
            rgba[i * 4 + 2] = b;
            rgba[i * 4 + 3] = r > g ? (r > b ? r : b) : (g > b ? g : b);
        }
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        return t;
    }

public:
    bool ready() {
        const auto c = wglGetCurrentContext();
        if (!c || (context_ && context_ != c)) return false;
        if (ball_ && line_) return true;
        context_ = c;
        if (!ball_) ball_ = upload(128, 128, kja_charge_assets::bryar_charge_rgb);
        if (!line_) line_ = upload(64, 128, kja_charge_assets::disruptor_redline_rgb);
        return ball_ && line_;
    }
    void close_current() {
        if (context_ && context_ == wglGetCurrentContext()) {
            if (ball_) glDeleteTextures(1, &ball_);
            if (line_) glDeleteTextures(1, &line_);
            ball_ = line_ = 0;
            context_ = nullptr;
        }
    }
    static void quad(GLuint tex, const V (&v)[4], float alpha) {
        glBindTexture(GL_TEXTURE_2D, tex);
        for (int pass = 0; pass < 2; ++pass) { // 0 = alpha blend, 1 = additive glow
            glBlendFunc(GL_SRC_ALPHA, pass ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
            glColor4f(1.f, 1.f, 1.f, pass ? alpha * .7f : alpha);
            glBegin(GL_QUADS);
            glTexCoord2f(0, 0);
            glVertex3d(v[0].x, v[0].y, v[0].z);
            glTexCoord2f(1, 0);
            glVertex3d(v[1].x, v[1].y, v[1].z);
            glTexCoord2f(1, 1);
            glVertex3d(v[2].x, v[2].y, v[2].z);
            glTexCoord2f(0, 1);
            glVertex3d(v[3].x, v[3].y, v[3].z);
            glEnd();
        }
    }
    bool sprite(const kja_fpmuzzle::Camera& c, V at, double radius, float alpha) {
        if (!(radius > 0) || radius > .5 || !kja_fpmuzzle::finite(at)) return false;
        {
            V toward{};
            if (unit(c.eye - at, toward)) at = at + toward * .06;
        } // 6 cm toward the eye so the barrel does not swallow it
        kja_fpmuzzle::V ndc{}, rx{}, uy{};
        kja_fpmuzzle::Matrix inv{};
        if (!kja_fpmuzzle::divide(kja_fpmuzzle::transform(c.clip, {at.x, at.y, at.z, 1}), ndc) ||
            !kja_fpmuzzle::inverse(c.clip, inv))
            return false;
        if (!kja_fpmuzzle::divide(kja_fpmuzzle::transform(inv, {ndc.x + .01, ndc.y, ndc.z, 1}), rx) ||
            !kja_fpmuzzle::divide(kja_fpmuzzle::transform(inv, {ndc.x, ndc.y + .01, ndc.z, 1}), uy))
            return false;
        V right{}, up{};
        if (!unit(rx - at, right) || !unit(uy - at, up)) return false;
        right = right * radius;
        up = up * radius;
        const V corners[] = {at - right - up, at + right - up, at + right + up, at - right + up};
        quad(ball_, corners, alpha);
        return true;
    }
    bool beam(const kja_fpmuzzle::Camera& c, V from, V to, double width, float alpha) {
        if (!kja_fpmuzzle::finite(from) || !kja_fpmuzzle::finite(to) || width <= 0 || width > .5 || alpha <= 0 ||
            alpha > 1)
            return false;
        V side{};
        if (!unit(cross(to - from, c.eye - (from + to) * .5), side)) return false;
        side = side * (width * .5);
        const V corners[] = {from - side, from + side, to + side, to - side};
        quad(line_, corners, alpha);
        return true;
    }
};
template <class Draw> inline bool render(const kja_fpmuzzle::Camera& camera, Textures& textures, Draw&& draw) {
    if (!kja_fpmuzzle::valid(camera) || !wglGetCurrentContext()) return false;
    GLint mode = GL_MODELVIEW;
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadMatrixd(camera.clip.m);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    const bool ok = textures.ready();
    if (ok) draw(textures);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(mode);
    glPopClientAttrib();
    glPopAttrib();
    return ok;
}
}
