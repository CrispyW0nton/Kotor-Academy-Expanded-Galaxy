// Per-context capabilities; no cached extension pointers cross contexts.
bool devcon_extension(const char* all, const char* name) {
    if (!all) return false;
    const size_t n = strlen(name);
    for (const char* p = all; (p = strstr(p, name)) != nullptr; p += n)
        if ((p == all || p[-1] == ' ') && (p[n] == 0 || p[n] == ' ')) return true;
    return false;
}
PROC devcon_gl_proc(const char* name) {
    const auto p = wglGetProcAddress(name);
    const auto n = reinterpret_cast<intptr_t>(p);
    return n > 3 && n != -1 ? p : nullptr;
}
struct DevconCaps {
    using Active = void(APIENTRY*)(GLenum);
    Active active = nullptr;
    int major = 0, minor = 0;
    GLint units = 1;
    bool usable = true;
    const char* extensions = nullptr;
    bool version(int a, int b) const { return major > a || (major == a && minor >= b); }
    bool has(const char* n) const { return devcon_extension(extensions, n); }
    DevconCaps() {
        const char* v = reinterpret_cast<const char*>(glGetString(GL_VERSION));
        if (!v || sscanf_s(v, "%d.%d", &major, &minor) != 2) {
            usable = false;
            return;
        }
        extensions = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
        if (version(1, 3) || has("GL_ARB_multitexture")) {
            if (version(1, 3)) active = reinterpret_cast<Active>(devcon_gl_proc("glActiveTexture"));
            if (!active) active = reinterpret_cast<Active>(devcon_gl_proc("glActiveTextureARB"));
            if (!active) {
                usable = false;
                return;
            }
            glGetIntegerv(0x84e2, &units);
            if (units < 1 || units > 32) usable = false;
        }
    }
};
// Framebuffer, shader and buffer bindings are outside the attribute stacks.
struct DevconTarget {
    using Bind = void(APIENTRY*)(GLenum, GLuint);
    using Program = void(APIENTRY*)(GLuint);
    Bind framebuffer = nullptr, buffer = nullptr;
    Program program = nullptr;
    GLint draw_fbo = 0, read_fbo = 0, pack = 0, unpack = 0, shader = 0;
    bool split = false, valid = true;
    explicit DevconTarget(bool use_default_framebuffer = true) {
        DevconCaps c;
        if (!c.usable) {
            valid = false;
            return;
        }
        split = c.version(3, 0) || c.has("GL_ARB_framebuffer_object") || c.has("GL_EXT_framebuffer_blit");
        const bool fbo = c.version(3, 0) || c.has("GL_ARB_framebuffer_object") || c.has("GL_EXT_framebuffer_object");
        const bool pbo = c.version(2, 1) || c.has("GL_ARB_pixel_buffer_object") || c.has("GL_EXT_pixel_buffer_object");
        const bool shaders = c.version(2, 0);
        if (fbo) {
            framebuffer = reinterpret_cast<Bind>(devcon_gl_proc("glBindFramebuffer"));
            if (!framebuffer) framebuffer = reinterpret_cast<Bind>(devcon_gl_proc("glBindFramebufferEXT"));
            if (!framebuffer) valid = false;
        }
        if (pbo) {
            buffer = reinterpret_cast<Bind>(devcon_gl_proc("glBindBuffer"));
            if (!buffer) buffer = reinterpret_cast<Bind>(devcon_gl_proc("glBindBufferARB"));
            if (!buffer) valid = false;
        }
        if (shaders) {
            program = reinterpret_cast<Program>(devcon_gl_proc("glUseProgram"));
            if (!program) valid = false;
        }
        if (!valid) {
            framebuffer = nullptr;
            buffer = nullptr;
            program = nullptr;
            return;
        }
        if (framebuffer) {
            glGetIntegerv(0x8ca6, &draw_fbo);
            if (split) glGetIntegerv(0x8caa, &read_fbo);
            if (use_default_framebuffer) framebuffer(0x8d40, 0);
        }
        if (buffer) {
            glGetIntegerv(0x88ed, &pack);
            glGetIntegerv(0x88ef, &unpack);
            buffer(0x88eb, 0);
            buffer(0x88ec, 0);
        }
        if (program) {
            glGetIntegerv(0x8b8d, &shader);
            program(0);
        }
    }
    ~DevconTarget() {
        if (program) program(GLuint(shader));
        if (buffer) {
            buffer(0x88eb, GLuint(pack));
            buffer(0x88ec, GLuint(unpack));
        }
        if (framebuffer) {
            if (split) {
                framebuffer(0x8ca9, GLuint(draw_fbo));
                framebuffer(0x8ca8, GLuint(read_fbo));
            } else
                framebuffer(0x8d40, GLuint(draw_fbo));
        }
    }
};
// GRIDLEAK: the screenshot path must never pop a stack whose push was refused.
struct DevconCaptureState {
    bool valid = false;
    DevconCaptureState() {
        GLint a = 0, amax = 0, c = 0, cmax = 0;
        glGetIntegerv(GL_ATTRIB_STACK_DEPTH, &a);
        glGetIntegerv(GL_MAX_ATTRIB_STACK_DEPTH, &amax);
        glGetIntegerv(GL_CLIENT_ATTRIB_STACK_DEPTH, &c);
        glGetIntegerv(GL_MAX_CLIENT_ATTRIB_STACK_DEPTH, &cmax);
        if (a >= amax || c >= cmax) return;
        glPushAttrib(GL_PIXEL_MODE_BIT);
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        valid = true;
    }
    ~DevconCaptureState() {
        if (valid) {
            glPopClientAttrib();
            glPopAttrib();
        }
    }
};
struct DevconErrors {
    static void drain(const char* phase) {
        GLenum first = GL_NO_ERROR;
        unsigned count = 0;
        for (unsigned i = 0; i < 32; ++i) {
            const auto e = glGetError();
            if (e == GL_NO_ERROR) break;
            if (!count) first = e;
            ++count;
        }
        static bool reported = false;
        // One entry/exit error receipt per console serial; entry errors remain inherited evidence.
        static LONG gridleak_error_serial = -1;
        static unsigned gridleak_error_phases = 0;
        if (gridleak_error_serial != consolefix4_open_serial) {
            gridleak_error_serial = consolefix4_open_serial;
            gridleak_error_phases = 0;
        }
        const unsigned phase_bit = !strcmp(phase, "entry") ? 1u : 2u;
        if (count && !(gridleak_error_phases & phase_bit)) {
            gridleak_error_phases |= phase_bit;
            log("GRIDLEAK state serial=%ld phase=error_%s first=0x%04x count=%u entry_is_inherited=1",
                consolefix4_open_serial, phase, unsigned(first), count);
        }
        if (count && !reported) {
            reported = true;
            log("DEVCON01 GL error phase=%s first=0x%04x count=%u (drained)", phase, unsigned(first), count);
        }
    }
    DevconErrors() { drain("entry"); }
    ~DevconErrors() { drain("exit"); }
};
// K2 may already occupy the two-entry texture/projection stacks. Never push them. Refuse before touching state if the
// server/client attribute stacks are full.
struct DevconGlState {
    DevconCaps caps;
    bool valid = false;
    GLint mode = GL_MODELVIEW, unit = 0x84c0;
    GLdouble texture[16]{}, projection[16]{}, model[16]{};
    DevconGlState() {
        if (!caps.usable) return;
        GLint a = 0, amax = 0, c = 0, cmax = 0;
        glGetIntegerv(GL_ATTRIB_STACK_DEPTH, &a);
        glGetIntegerv(GL_MAX_ATTRIB_STACK_DEPTH, &amax);
        glGetIntegerv(GL_CLIENT_ATTRIB_STACK_DEPTH, &c);
        glGetIntegerv(GL_MAX_CLIENT_ATTRIB_STACK_DEPTH, &cmax);
        if (a >= amax || c >= cmax) return;
        glGetIntegerv(GL_MATRIX_MODE, &mode);
        if (caps.active) glGetIntegerv(0x84e0, &unit);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        if (caps.active) caps.active(0x84c0);
        glGetDoublev(GL_TEXTURE_MATRIX, texture);
        glGetDoublev(GL_PROJECTION_MATRIX, projection);
        glGetDoublev(GL_MODELVIEW_MATRIX, model);
        // Texture targets and texgen are per unit. Disable all fixed-function units.
        for (GLint u = 0; u < caps.units; ++u) {
            if (caps.active) caps.active(0x84c0 + u);
            glDisable(GL_TEXTURE_1D);
            glDisable(GL_TEXTURE_2D);
            if (caps.version(1, 2) || caps.has("GL_EXT_texture3D")) glDisable(0x806f);
            if (caps.version(1, 3) || caps.has("GL_ARB_texture_cube_map") || caps.has("GL_EXT_texture_cube_map"))
                glDisable(0x8513);
            if (caps.version(3, 1) || caps.has("GL_ARB_texture_rectangle") || caps.has("GL_EXT_texture_rectangle") ||
                caps.has("GL_NV_texture_rectangle"))
                glDisable(0x84f5);
            glDisable(GL_TEXTURE_GEN_S);
            glDisable(GL_TEXTURE_GEN_T);
            glDisable(GL_TEXTURE_GEN_R);
            glDisable(GL_TEXTURE_GEN_Q);
        }
        if (caps.active) caps.active(0x84c0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);
        // Advertisements alone are insufficient: require the extension's entry point too.
        if (caps.has("GL_ARB_vertex_program") && devcon_gl_proc("glBindProgramARB")) glDisable(0x8620);
        if (caps.has("GL_ARB_fragment_program") && devcon_gl_proc("glBindProgramARB")) glDisable(0x8804);
        glPixelStorei(GL_UNPACK_SWAP_BYTES, GL_FALSE);
        glPixelStorei(GL_UNPACK_LSB_FIRST, GL_FALSE);
        valid = true;
    }
    ~DevconGlState() {
        if (!valid) return;
        if (caps.active) caps.active(0x84c0);
        glMatrixMode(GL_TEXTURE);
        glLoadMatrixd(texture);
        glMatrixMode(GL_PROJECTION);
        glLoadMatrixd(projection);
        glMatrixMode(GL_MODELVIEW);
        glLoadMatrixd(model);
        glMatrixMode(mode);
        glPopClientAttrib();
        glPopAttrib();
        if (caps.active) caps.active(GLenum(unit));
    }
};
