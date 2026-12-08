#pragma once
#include "fp_flash_FP7_v001.h"
#include <windows.h>
#include <gl/GL.h>
#include <cstring>
namespace kja_fp7 {
inline void flash_pixels(unsigned char (&pixels)[32 * 32 * 4]) {
    for (unsigned y = 0; y < 32; ++y)
        for (unsigned x = 0; x < 32; ++x) {
            const double u = (double(x) + .5 - 16) / 16, v = (double(y) + .5 - 16) / 16;
            const double r = std::sqrt(u * u + v * v), star = std::max(0., 1 - r) * std::max(0., 1 - r);
            const double rays = std::max(std::max(0., 1 - std::fabs(u) * 7), std::max(0., 1 - std::fabs(v) * 7));
            const unsigned i = (y * 32 + x) * 4;
            pixels[i] = 255;
            pixels[i + 1] = 215;
            pixels[i + 2] = 145;
            pixels[i + 3] = static_cast<unsigned char>(255 * std::min(1., star * (.55 + rays * .45)));
        }
}
inline bool gl_extension(const char* all, const char* name) {
    if (!all) return false;
    const size_t n = std::strlen(name);
    for (const char* p = all; (p = std::strstr(p, name)); p += n)
        if ((p == all || p[-1] == ' ') && (p[n] == 0 || p[n] == ' ')) return true;
    return false;
}
inline PROC gl_proc(const char* name) {
    auto p = wglGetProcAddress(name);
    const auto v = reinterpret_cast<intptr_t>(p);
    return v > 3 && v != -1 ? p : nullptr;
}
inline bool gl_stack_room(GLenum used, GLenum maximum) {
    GLint u = 0, m = 0;
    glGetIntegerv(used, &u);
    glGetIntegerv(maximum, &m);
    return u >= 0 && m > u;
}
// A texture billboard in the private viewmodel presentation pass, after its native scene returns and before HUD/optics.
// Projection uses that scene's prepared camera and hand muzzle. Never borrow restored world/HUD depth: obstruction
// already approved the flash; this small glow is an overlay. No new native Gob/emitter ownership or world VFX call is
// introduced.
template <class Plan> inline bool render_flashes(Plan&& plan) {
    if (!wglGetCurrentContext()) return false;
    const auto version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const auto ext = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    if (!version || !ext) return false;
    const bool gl2 = version[0] >= '2', gl21 = version[0] > '2' || (version[0] == '2' && version[2] >= '1');
    using Active = void(APIENTRY*)(GLenum);
    using Use = void(APIENTRY*)(GLuint);
    const auto active = reinterpret_cast<Active>(gl_proc("glActiveTextureARB"));
    const auto use = reinterpret_cast<Use>(gl_proc("glUseProgram"));
    GLint mode = 0, active_unit = 0x84c0, units = 1, program = 0, unpack = 0;
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (active) {
        glGetIntegerv(0x84e0, &active_unit);
        glGetIntegerv(0x84e2, &units);
    }
    if (units < 1 || units > 32) return false;
    if (gl2) {
        glGetIntegerv(0x8b8d, &program);
        if (program && !use) return false;
    }
    // A client pointer is not a PBO offset. Refuse an inherited unpack buffer.
    if (gl21 || gl_extension(ext, "GL_ARB_pixel_buffer_object")) {
        glGetIntegerv(0x88ef, &unpack);
        if (unpack) return false;
    }
    if (!gl_stack_room(GL_ATTRIB_STACK_DEPTH, GL_MAX_ATTRIB_STACK_DEPTH) ||
        !gl_stack_room(GL_CLIENT_ATTRIB_STACK_DEPTH, GL_MAX_CLIENT_ATTRIB_STACK_DEPTH) ||
        !gl_stack_room(GL_MODELVIEW_STACK_DEPTH, GL_MAX_MODELVIEW_STACK_DEPTH) ||
        !gl_stack_room(GL_PROJECTION_STACK_DEPTH, GL_MAX_PROJECTION_STACK_DEPTH))
        return false;
    if (active) active(0x84c0);
    const bool texture_room = gl_stack_room(GL_TEXTURE_STACK_DEPTH, GL_MAX_TEXTURE_STACK_DEPTH);
    if (active) active(GLenum(active_unit));
    if (!texture_room) return false;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    const bool cube = gl_extension(ext, "GL_ARB_texture_cube_map") || gl2;
    for (int i = 0; i < units; ++i) {
        if (active) active(0x84c0 + i);
        glDisable(GL_TEXTURE_1D);
        glDisable(GL_TEXTURE_2D);
        if (cube) glDisable(0x8513);
    }
    if (active) active(0x84c0);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();
    GLuint texture = 0;
    bool result = false;
    __try {
        if (program) use(0);
        if (gl_extension(ext, "GL_ARB_vertex_program")) glDisable(0x8620);
        if (gl_extension(ext, "GL_ARB_fragment_program")) glDisable(0x8804);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_UNPACK_SWAP_BYTES, GL_FALSE);
        glPixelStorei(GL_UNPACK_LSB_FIRST, GL_FALSE);
        glPixelTransferi(GL_MAP_COLOR, GL_FALSE);
        for (GLenum c : {GL_RED_SCALE, GL_GREEN_SCALE, GL_BLUE_SCALE, GL_ALPHA_SCALE}) glPixelTransferf(c, 1);
        for (GLenum c : {GL_RED_BIAS, GL_GREEN_BIAS, GL_BLUE_BIAS, GL_ALPHA_BIAS}) glPixelTransferf(c, 0);
        unsigned char pixels[32 * 32 * 4]{};
        flash_pixels(pixels);
        glGenTextures(1, &texture);
        if (texture) {
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 32, 32, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
            glEnable(GL_TEXTURE_2D);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
            for (GLenum cap : {GL_LIGHTING, GL_ALPHA_TEST, GL_CULL_FACE, GL_FOG, GL_SCISSOR_TEST, GL_STENCIL_TEST,
                               GL_DEPTH_TEST, GL_TEXTURE_GEN_S, GL_TEXTURE_GEN_T, GL_TEXTURE_GEN_R, GL_TEXTURE_GEN_Q})
                glDisable(cap);
            for (unsigned i = 0; i < 6; ++i) glDisable(GL_CLIP_PLANE0 + i);
            glDepthMask(GL_FALSE);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            plan([](const FlashQuad& q) {
                glColor4f(1, 1, 1, float(q.alpha));
                glBegin(GL_QUADS);
                glTexCoord2f(0, 0);
                glVertex3d(q.x - q.rx, q.y - q.ry, q.z);
                glTexCoord2f(1, 0);
                glVertex3d(q.x + q.rx, q.y - q.ry, q.z);
                glTexCoord2f(1, 1);
                glVertex3d(q.x + q.rx, q.y + q.ry, q.z);
                glTexCoord2f(0, 1);
                glVertex3d(q.x - q.rx, q.y + q.ry, q.z);
                glEnd();
            });
            result = true;
        }
    } __finally {
        if (texture) glDeleteTextures(1, &texture);
        if (program) use(GLuint(program));
        glMatrixMode(GL_TEXTURE);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(mode);
        glPopClientAttrib();
        glPopAttrib();
        if (active) active(GLenum(active_unit));
    }
    return result;
}
}
