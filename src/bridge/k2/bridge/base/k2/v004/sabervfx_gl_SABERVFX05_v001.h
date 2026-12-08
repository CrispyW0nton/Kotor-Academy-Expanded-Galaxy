// Scoped fixed-function state for the thrown-saber look only. No retained GL IDs.
#pragma once
namespace kja_sabervfx05_gl {
inline PROC proc(const char* name) {
    const auto p = wglGetProcAddress(name);
    const auto n = reinterpret_cast<intptr_t>(p);
    return n > 3 && n != -1 ? p : nullptr;
}
inline bool extension(const char* all, const char* name) {
    if (!all) return false;
    const size_t n = strlen(name);
    for (const char* p = all; (p = strstr(p, name)); p += n)
        if ((p == all || p[-1] == ' ') && (p[n] == 0 || p[n] == ' ')) return true;
    return false;
}
inline bool room(GLenum current, GLenum maximum) {
    GLint a = 0, b = 0;
    glGetIntegerv(current, &a);
    glGetIntegerv(maximum, &b);
    return a >= 0 && b > a;
}
struct Texture {
    GLuint id = 0;
    unsigned selected = 99;
    bool bind(unsigned colour) {
        if (!id) return false;
        const unsigned index = kja_sabervfx05::family(colour);
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, id);
        if (selected != index) {
            const auto& t = kja_sabervfx05_assets::textures[index];
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, GLsizei(t.width), GLsizei(t.height), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                         t.rgba);
            selected = index;
        }
        return true;
    }
};
template <class Draw> bool render(const kja_fpmuzzle::Camera& camera, Draw&& draw) {
    if (!wglGetCurrentContext()) return false;
    const auto version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const auto ext = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    if (!version || !ext) return false;
    const bool gl2 = version[0] >= '2', gl21 = version[0] > '2' || (version[0] == '2' && version[2] >= '1');
    using Active = void(APIENTRY*)(GLenum);
    using Use = void(APIENTRY*)(GLuint);
    using Bind = void(APIENTRY*)(GLenum, GLuint);
    const auto active = reinterpret_cast<Active>(proc("glActiveTextureARB"));
    const auto use = reinterpret_cast<Use>(proc("glUseProgram"));
    auto bind = reinterpret_cast<Bind>(proc("glBindBuffer"));
    if (!bind) bind = reinterpret_cast<Bind>(proc("glBindBufferARB"));
    GLint mode = 0, unit = 0x84c0, units = 1, program = 0, unpack = 0;
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (active) {
        glGetIntegerv(0x84e0, &unit);
        glGetIntegerv(0x84e2, &units);
    }
    if (units < 1 || units > 32) return false;
    if (gl2) {
        glGetIntegerv(0x8b8d, &program);
        if (program && !use) return false;
    }
    if (gl21 || extension(ext, "GL_ARB_pixel_buffer_object")) {
        glGetIntegerv(0x88ef, &unpack);
        if (unpack && !bind) return false;
    }
    if (!room(GL_ATTRIB_STACK_DEPTH, GL_MAX_ATTRIB_STACK_DEPTH) ||
        !room(GL_CLIENT_ATTRIB_STACK_DEPTH, GL_MAX_CLIENT_ATTRIB_STACK_DEPTH) ||
        !room(GL_MODELVIEW_STACK_DEPTH, GL_MAX_MODELVIEW_STACK_DEPTH) ||
        !room(GL_PROJECTION_STACK_DEPTH, GL_MAX_PROJECTION_STACK_DEPTH))
        return false;
    if (active) active(0x84c0);
    const bool tr = room(GL_TEXTURE_STACK_DEPTH, GL_MAX_TEXTURE_STACK_DEPTH);
    if (active) active(GLenum(unit));
    if (!tr) return false;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    for (int i = 0; i < units; ++i) {
        if (active) active(0x84c0 + i);
        glDisable(GL_TEXTURE_1D);
        glDisable(GL_TEXTURE_2D);
        if (gl2 || extension(ext, "GL_EXT_texture3D")) glDisable(0x806f);
        if (gl2 || extension(ext, "GL_ARB_texture_cube_map")) glDisable(0x8513);
        if (extension(ext, "GL_ARB_texture_rectangle") || extension(ext, "GL_NV_texture_rectangle")) glDisable(0x84f5);
    }
    if (active) active(0x84c0);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadMatrixd(camera.clip.m);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();
    Texture texture{};
    bool rendered = false;
    __try {
        if (program) use(0);
        if (extension(ext, "GL_ARB_vertex_program") || extension(ext, "GL_NV_vertex_program")) glDisable(0x8620);
        if (extension(ext, "GL_ARB_fragment_program")) glDisable(0x8804);
        if (extension(ext, "GL_NV_fragment_program")) glDisable(0x8870);
        if (unpack) bind(0x88ec, 0);
        for (GLenum cap : {GL_LIGHTING, GL_FOG, GL_CULL_FACE, GL_ALPHA_TEST, GL_STENCIL_TEST, GL_SCISSOR_TEST,
                           GL_COLOR_LOGIC_OP, GL_TEXTURE_GEN_S, GL_TEXTURE_GEN_T, GL_TEXTURE_GEN_R, GL_TEXTURE_GEN_Q})
            glDisable(cap);
        for (unsigned i = 0; i < 6; ++i) glDisable(GL_CLIP_PLANE0 + i);
        glShadeModel(GL_SMOOTH);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        using Equation = void(APIENTRY*)(GLenum);
        auto equation = reinterpret_cast<Equation>(proc("glBlendEquation"));
        if (!equation) equation = reinterpret_cast<Equation>(proc("glBlendEquationEXT"));
        if (equation) equation(0x8006);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_UNPACK_SWAP_BYTES, GL_FALSE);
        glPixelStorei(GL_UNPACK_LSB_FIRST, GL_FALSE);
        glPixelTransferi(GL_MAP_COLOR, GL_FALSE);
        for (GLenum c : {GL_RED_SCALE, GL_GREEN_SCALE, GL_BLUE_SCALE, GL_ALPHA_SCALE}) glPixelTransferf(c, 1);
        for (GLenum c : {GL_RED_BIAS, GL_GREEN_BIAS, GL_BLUE_BIAS, GL_ALPHA_BIAS}) glPixelTransferf(c, 0);
        glGenTextures(1, &texture.id);
        if (texture.id) {
            glBindTexture(GL_TEXTURE_2D, texture.id);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812f /* GL_CLAMP_TO_EDGE */);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812f /* GL_CLAMP_TO_EDGE */);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
            glMatrixMode(GL_MODELVIEW);
            draw(texture);
            rendered = true;
        }
    } __finally {
        if (texture.id) glDeleteTextures(1, &texture.id);
        if (unpack) bind(0x88ec, GLuint(unpack));
        if (program) use(GLuint(program));
        glMatrixMode(GL_TEXTURE);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glPopClientAttrib();
        glPopAttrib();
        if (active) active(GLenum(unit));
        glMatrixMode(mode);
    }
    return rendered;
}
}
