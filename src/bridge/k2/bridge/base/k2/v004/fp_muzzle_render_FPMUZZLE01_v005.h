#pragma once
#include "fp_flash_render_FP7_v002.h"
#include "fp_muzzle_flash_FPMUZZLE01_v007.h"
#include "muzzle_atlas_FPMUZZLE01_generated_v002.h"
namespace kja_muzzle2 {
using kja_fp7::gl_proc;
using kja_fp7::gl_stack_room;
using kja_fp7::gl_extension;
template <class Plan> inline bool render_flashes_v2(Plan&& plan) {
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
    GLuint textures[9]{};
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
        for (GLenum cap : {GL_LIGHTING, GL_ALPHA_TEST, GL_CULL_FACE, GL_FOG, GL_SCISSOR_TEST, GL_STENCIL_TEST,
                           GL_DEPTH_TEST, GL_TEXTURE_GEN_S, GL_TEXTURE_GEN_T, GL_TEXTURE_GEN_R, GL_TEXTURE_GEN_Q})
            glDisable(cap);
        for (unsigned i = 0; i < 6; ++i) glDisable(GL_CLIP_PLANE0 + i);
        glDepthMask(GL_FALSE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);

        glEnable(GL_TEXTURE_2D);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        plan([&](const Quad& q) {
            if (q.style >= 9 || q.variant > 3 || q.layer > 3) return;
            if (!textures[q.style]) {
                static unsigned char alpha[9][65536]{};
                static bool ready[9]{};
                if (!ready[q.style]) ready[q.style] = atlas_pixels(alpha[q.style], q.style);
                if (!ready[q.style]) return;
                glGenTextures(1, &textures[q.style]);
                if (!textures[q.style]) return;
                glBindTexture(GL_TEXTURE_2D, textures[q.style]);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, 256, 256, 0, GL_ALPHA, GL_UNSIGNED_BYTE, alpha[q.style]);
            } else
                glBindTexture(GL_TEXTURE_2D, textures[q.style]);
            glBlendFunc(GL_SRC_ALPHA, q.layer == 3 ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE);
            glColor4f(q.colour.r, q.colour.g, q.colour.b, float(q.alpha));
            const double co = std::cos(q.rotation), si = std::sin(q.rotation);
            const double u0 = q.variant * .25, v0 = q.layer * .25, u1 = u0 + .25, v1 = v0 + .25;
            const double xy[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}},
                         uv[4][2] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
            glBegin(GL_QUADS);
            for (unsigned i = 0; i < 4; ++i) {
                const double x = xy[i][0], y = xy[i][1];
                glTexCoord2d(uv[i][0], uv[i][1]);
                glVertex3d(q.x + (x * co - y * si) * q.rx, q.y + (x * si + y * co) * q.ry, q.z);
            }
            glEnd();
            result = true;
        });
    } __finally {
        for (auto texture : textures)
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
