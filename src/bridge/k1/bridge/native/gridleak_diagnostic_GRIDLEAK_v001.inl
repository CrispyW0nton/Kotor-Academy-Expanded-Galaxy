// No hooks, native writes, texture rebinding/readback, or idle-closed GL queries.
struct GridleakTexture {
    GLuint name = 0;
    HGLRC context = nullptr;
    unsigned ops = 0;
    int w = 0, h = 0;
};
GridleakTexture gridleak_textures[512]{};
unsigned gridleak_count = 0, gridleak_overflow = 0;
volatile LONG gridleak_open_pending = 0, gridleak_close_pending = 0;
LONG gridleak_serial = 0;
bool gridleak_collecting = false;
void gridleak_request(bool open, LONG serial) {
    // Called by the existing input route: bookkeeping only; GL stays on the frame safe point.
    if (open)
        InterlockedExchange(&gridleak_open_pending, serial);
    else
        InterlockedExchange(&gridleak_close_pending, serial);
}
bool gridleak_pending(bool open) {
    return InterlockedCompareExchange(open ? &gridleak_open_pending : &gridleak_close_pending, 0, 0) != 0;
}
void gridleak_texture(GLuint name, HGLRC context, unsigned op, int w = 0, int h = 0) {
    if (!gridleak_collecting) return;
    for (unsigned n = 0; n < gridleak_count; ++n) {
        auto& t = gridleak_textures[n];
        if (t.name == name && t.context == context) {
            t.ops |= op;
            if (w) t.w = w;
            if (h) t.h = h;
            return;
        }
    }
    if (gridleak_count == std::size(gridleak_textures)) {
        ++gridleak_overflow;
        return;
    }
    gridleak_textures[gridleak_count++] = {name, context, op, w, h};
}
void gridleak_inventory(); // declared before font/browser includes; defined beside their caches
uint32_t gridleak_hash(const void* bytes, size_t size) {
    auto p = static_cast<const unsigned char*>(bytes);
    uint32_t h = 2166136261u;
    while (size--) {
        h ^= *p++;
        h *= 16777619u;
    }
    return h;
}
struct GridleakUnit {
    GLint binding[5]{}, enabled[9]{}, env = 0, shape[3]{};
    GLdouble matrix[16]{}, coord[4]{};
};
struct GridleakState {
    GLint active = 0x84c0, client = 0x84c0, mode = 0, units = 0, program = 0, draw = 0, read = 0;
    GLint pack = 0, unpack = 0, array = 0, element = 0, viewport[4]{}, scissor[4]{}, polygon[2]{}, stencil[4]{},
          pixel[12]{}, flags[11]{}, blend[6]{}, write_mask[5]{}, arb_program[2]{}, buffers[2]{}, list = 0;
    void* vertex = nullptr;
    void* texcoord = nullptr;
    GLdouble model[16]{}, projection[16]{}, color[4]{};
    GridleakUnit unit[32]{};
};
bool gridleak_snapshot(GridleakState& s) {
    DevconCaps c;
    if (!c.usable) return false;
    memset(&s, 0, sizeof(s));
    s.active = s.client = 0x84c0;
    s.units = c.units;
    if (c.active) glGetIntegerv(0x84e0, &s.active);
    glGetIntegerv(GL_MATRIX_MODE, &s.mode);
    glGetIntegerv(GL_VIEWPORT, s.viewport);
    glGetIntegerv(GL_SCISSOR_BOX, s.scissor);
    glGetIntegerv(GL_POLYGON_MODE, s.polygon);
    glGetIntegerv(GL_LIST_INDEX, &s.list);
    glGetIntegerv(GL_STENCIL_FUNC, s.stencil);
    glGetIntegerv(GL_STENCIL_REF, s.stencil + 1);
    glGetIntegerv(GL_STENCIL_VALUE_MASK, s.stencil + 2);
    glGetIntegerv(GL_STENCIL_WRITEMASK, s.stencil + 3);
    const GLenum f[] = {GL_DEPTH_TEST,      GL_STENCIL_TEST, GL_SCISSOR_TEST,       GL_BLEND,
                        GL_ALPHA_TEST,      GL_LIGHTING,     GL_CULL_FACE,          GL_FOG,
                        GL_POLYGON_STIPPLE, GL_VERTEX_ARRAY, GL_TEXTURE_COORD_ARRAY};
    for (unsigned n = 0; n < std::size(f); ++n) s.flags[n] = glIsEnabled(f[n]);
    glGetIntegerv(GL_BLEND_SRC, s.blend);
    glGetIntegerv(GL_BLEND_DST, s.blend + 1);
    glGetIntegerv(GL_DEPTH_WRITEMASK, s.write_mask);
    glGetIntegerv(GL_COLOR_WRITEMASK, s.write_mask + 1);
    glGetIntegerv(GL_DRAW_BUFFER, s.buffers);
    glGetIntegerv(GL_READ_BUFFER, s.buffers + 1);
    s.blend[2] = s.blend[0];
    s.blend[3] = s.blend[1];
    if (c.version(1, 4) || c.has("GL_EXT_blend_func_separate")) {
        glGetIntegerv(0x80cb, s.blend + 2);
        glGetIntegerv(0x80ca, s.blend + 3);
    }
    if (c.version(1, 4) || c.has("GL_EXT_blend_minmax") || c.has("GL_EXT_blend_subtract"))
        glGetIntegerv(0x8009, s.blend + 4);
    s.blend[5] = s.blend[4];
    if (c.version(2, 0) || c.has("GL_EXT_blend_equation_separate")) glGetIntegerv(0x883d, s.blend + 5);
    if (c.has("GL_ARB_vertex_program") && devcon_gl_proc("glBindProgramARB")) s.arb_program[0] = glIsEnabled(0x8620);
    if (c.has("GL_ARB_fragment_program") && devcon_gl_proc("glBindProgramARB")) s.arb_program[1] = glIsEnabled(0x8804);
    const GLenum px[] = {GL_PACK_ALIGNMENT,   GL_PACK_ROW_LENGTH,    GL_PACK_SKIP_ROWS,    GL_PACK_SKIP_PIXELS,
                         GL_PACK_SWAP_BYTES,  GL_PACK_LSB_FIRST,     GL_UNPACK_ALIGNMENT,  GL_UNPACK_ROW_LENGTH,
                         GL_UNPACK_SKIP_ROWS, GL_UNPACK_SKIP_PIXELS, GL_UNPACK_SWAP_BYTES, GL_UNPACK_LSB_FIRST};
    for (unsigned n = 0; n < std::size(px); ++n) glGetIntegerv(px[n], s.pixel + n);
    glGetDoublev(GL_MODELVIEW_MATRIX, s.model);
    glGetDoublev(GL_PROJECTION_MATRIX, s.projection);
    glGetDoublev(GL_CURRENT_COLOR, s.color);
    glGetPointerv(GL_VERTEX_ARRAY_POINTER, &s.vertex);
    glGetPointerv(GL_TEXTURE_COORD_ARRAY_POINTER, &s.texcoord);
    if (c.version(1, 3) || c.has("GL_ARB_multitexture")) glGetIntegerv(0x84e1, &s.client);
    if (c.version(1, 5) || c.has("GL_ARB_vertex_buffer_object")) {
        glGetIntegerv(0x8894, &s.array);
        glGetIntegerv(0x8895, &s.element);
    }
    if (c.version(2, 1) || c.has("GL_ARB_pixel_buffer_object") || c.has("GL_EXT_pixel_buffer_object")) {
        glGetIntegerv(0x88ed, &s.pack);
        glGetIntegerv(0x88ef, &s.unpack);
    }
    if (c.version(2, 0)) glGetIntegerv(0x8b8d, &s.program);
    if (c.version(3, 0) || c.has("GL_ARB_framebuffer_object") || c.has("GL_EXT_framebuffer_object")) {
        glGetIntegerv(0x8ca6, &s.draw);
        s.read = s.draw;
        if (c.version(3, 0) || c.has("GL_ARB_framebuffer_object") || c.has("GL_EXT_framebuffer_blit"))
            glGetIntegerv(0x8caa, &s.read);
    }
    for (GLint n = 0; n < s.units; ++n) {
        if (c.active) c.active(0x84c0 + n);
        auto& u = s.unit[n];
        glGetIntegerv(GL_TEXTURE_BINDING_1D, u.binding);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, u.binding + 1);
        u.enabled[0] = glIsEnabled(GL_TEXTURE_1D);
        u.enabled[1] = glIsEnabled(GL_TEXTURE_2D);
        if (c.version(1, 2) || c.has("GL_EXT_texture3D")) {
            glGetIntegerv(0x806a, u.binding + 2);
            u.enabled[2] = glIsEnabled(0x806f);
        }
        if (c.version(1, 3) || c.has("GL_ARB_texture_cube_map") || c.has("GL_EXT_texture_cube_map")) {
            glGetIntegerv(0x8514, u.binding + 3);
            u.enabled[3] = glIsEnabled(0x8513);
        }
        if (c.version(3, 1) || c.has("GL_ARB_texture_rectangle") || c.has("GL_EXT_texture_rectangle") ||
            c.has("GL_NV_texture_rectangle")) {
            glGetIntegerv(0x84f6, u.binding + 4);
            u.enabled[4] = glIsEnabled(0x84f5);
        }
        const GLenum gen[] = {GL_TEXTURE_GEN_S, GL_TEXTURE_GEN_T, GL_TEXTURE_GEN_R, GL_TEXTURE_GEN_Q};
        for (unsigned k = 0; k < 4; ++k) u.enabled[5 + k] = glIsEnabled(gen[k]);
        glGetTexEnviv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, &u.env);
        glGetDoublev(GL_TEXTURE_MATRIX, u.matrix);
        glGetDoublev(GL_CURRENT_TEXTURE_COORDS, u.coord);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, u.shape);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, u.shape + 1);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, u.shape + 2);
    }
    if (c.active) c.active(GLenum(s.active));
    return true;
}
void gridleak_dump(const char* phase, const GridleakState& s) {
    unsigned bits = 0;
    for (unsigned n = 0; n < std::size(s.flags); ++n)
        if (s.flags[n]) bits |= 1u << n;
    log("GRIDLEAK state serial=%ld phase=%s ctx=%p thread=%lu active=%x client=%x mode=%x program=%d fbo=%d/%d pbo=%d/%d vbo=%d/%d viewport=%d,%d,%d,%d scissor=%d,%d,%d,%d polygon=%x/%x list=%d flags=%08x stencil=%x,%d,%x,%x blend=%x/%x pixel=%08x model=%08x projection=%08x color=%08x arrays=%p/%p",
        gridleak_serial, phase, wglGetCurrentContext(), GetCurrentThreadId(), s.active, s.client, s.mode, s.program,
        s.draw, s.read, s.pack, s.unpack, s.array, s.element, s.viewport[0], s.viewport[1], s.viewport[2],
        s.viewport[3], s.scissor[0], s.scissor[1], s.scissor[2], s.scissor[3], s.polygon[0], s.polygon[1], s.list, bits,
        s.stencil[0], s.stencil[1], s.stencil[2], s.stencil[3], s.blend[0], s.blend[1],
        gridleak_hash(s.pixel, sizeof(s.pixel)), gridleak_hash(s.model, sizeof(s.model)),
        gridleak_hash(s.projection, sizeof(s.projection)), gridleak_hash(s.color, sizeof(s.color)), s.vertex,
        s.texcoord);
    log("GRIDLEAK state serial=%ld phase=%s flags_order=depth,stencil,scissor,blend,alpha,lighting,cull,fog,stipple,vertex_array,texcoord_array depth_write=%d color_write=%d%d%d%d arb_vp_fp=%d/%d draw_read_buffer=%x/%x blend_alpha=%x/%x equation=%x/%x pack=%d,%d,%d,%d,%d,%d unpack=%d,%d,%d,%d,%d,%d",
        gridleak_serial, phase, s.write_mask[0], s.write_mask[1], s.write_mask[2], s.write_mask[3], s.write_mask[4],
        s.arb_program[0], s.arb_program[1], s.buffers[0], s.buffers[1], s.blend[2], s.blend[3], s.blend[4], s.blend[5],
        s.pixel[0], s.pixel[1], s.pixel[2], s.pixel[3], s.pixel[4], s.pixel[5], s.pixel[6], s.pixel[7], s.pixel[8],
        s.pixel[9], s.pixel[10], s.pixel[11]);
    for (GLint n = 0; n < s.units; ++n) {
        const auto& u = s.unit[n];
        log("GRIDLEAK state serial=%ld phase=%s unit=%d tex=%u/%u/%u/%u/%u enable=%d%d%d%d%d texgen=%d%d%d%d env=%x tex2d_size=%dx%d format=%x matrix=%08x coord=%08x",
            gridleak_serial, phase, n, unsigned(u.binding[0]), unsigned(u.binding[1]), unsigned(u.binding[2]),
            unsigned(u.binding[3]), unsigned(u.binding[4]), u.enabled[0], u.enabled[1], u.enabled[2], u.enabled[3],
            u.enabled[4], u.enabled[5], u.enabled[6], u.enabled[7], u.enabled[8], u.env, u.shape[0], u.shape[1],
            u.shape[2], gridleak_hash(u.matrix, sizeof(u.matrix)), gridleak_hash(u.coord, sizeof(u.coord)));
    }
}
void gridleak_dump_textures(const char* phase) {
    log("GRIDLEAK state serial=%ld phase=%s texture_count=%u overflow_events=%u ops=gen1,upload2,delete4,bind8,live16",
        gridleak_serial, phase, gridleak_count, gridleak_overflow);
    // Eight name/context records per line; no unbounded per-frame logging or pixel readback.
    for (unsigned n = 0; n < gridleak_count;) {
        std::string chunk;
        for (unsigned stop = std::min(gridleak_count, n + 8); n < stop; ++n) {
            const auto& t = gridleak_textures[n];
            const int exists = t.context == wglGetCurrentContext() && t.name ? int(glIsTexture(t.name)) : -1;
            char item[100]{};
            snprintf(item, sizeof(item), " %u@%p:ops%u:%dx%d:exists%d", t.name, t.context, t.ops, t.w, t.h, exists);
            chunk += item;
        }
        log("GRIDLEAK state serial=%ld phase=%s textures%s", gridleak_serial, phase, chunk.c_str());
    }
}
struct GridleakDrawProbe {
    bool first = false, captured = false;
    HGLRC context = nullptr;
    GridleakState before{};
    explicit GridleakDrawProbe(bool open) {
        if (open) {
            const LONG serial = InterlockedExchange(&gridleak_open_pending, 0);
            if (!serial) return;
            // A prior close without an admitted frame cannot be sampled retroactively.
            const LONG skipped = InterlockedExchange(&gridleak_close_pending, 0);
            if (skipped) log("GRIDLEAK state serial=%ld phase=close_skipped next_open=%ld", skipped, serial);
            gridleak_serial = serial;
            gridleak_count = gridleak_overflow = 0;
            gridleak_collecting = true;
            first = true;
            context = wglGetCurrentContext();
            gridleak_inventory();
            captured = gridleak_snapshot(before);
            if (captured)
                gridleak_dump("open_before", before);
            else
                log("GRIDLEAK state serial=%ld phase=open_before unavailable=capabilities", gridleak_serial);
            gridleak_dump_textures("open_inventory");
        } else {
            const LONG serial = InterlockedExchange(&gridleak_close_pending, 0);
            if (!serial) return;
            gridleak_serial = serial;
            gridleak_inventory();
            GridleakState closed{};
            if (gridleak_snapshot(closed))
                gridleak_dump("after_close", closed);
            else
                log("GRIDLEAK state serial=%ld phase=after_close unavailable=capabilities", gridleak_serial);
            gridleak_dump_textures("after_close");
            gridleak_collecting = false;
            InterlockedExchange(&gridleak_open_pending, 0);
        }
    }
    ~GridleakDrawProbe() {
        if (!first) return;
        if (context != wglGetCurrentContext()) {
            log("GRIDLEAK state serial=%ld phase=open_after_restore unavailable=context_changed", gridleak_serial);
            return;
        }
        GridleakState after{};
        const bool ok = gridleak_snapshot(after);
        if (ok) gridleak_dump("open_after_restore", after);
        log("GRIDLEAK state serial=%ld phase=restore_compare available=%d equal=%d scope=first_draw", gridleak_serial,
            int(captured && ok), int(captured && ok && !memcmp(&before, &after, sizeof(before))));
    }
};
