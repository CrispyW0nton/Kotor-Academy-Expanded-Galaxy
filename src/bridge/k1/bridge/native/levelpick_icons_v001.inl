// Optional campaign icon cache generated from the player's effective resources. A missing or invalid cache leaves
// readable rows and selectable controls.
namespace featui01 {
constexpr int icon_side = 1024, icon_grid = 32, icon_cells = icon_grid * icon_grid;
constexpr size_t icon_header = 8, icon_name = 17;
constexpr size_t icon_pixels = icon_header + icon_name * icon_cells;
constexpr size_t icon_bytes = icon_pixels + icon_side * icon_side * 4;
inline GLuint icon_texture = 0;
inline HGLRC icon_context = nullptr;
inline std::map<std::string, int> icon_index;

inline void shutdown_icons() {
    if (icon_texture && icon_context == wglGetCurrentContext()) {
        gridleak_texture(icon_texture, icon_context, 4, icon_side, icon_side);
        glDeleteTextures(1, &icon_texture);
    }
    icon_index.clear();
    icon_texture = 0;
    icon_context = nullptr;
}

inline void prepare_icons() {
    const auto context = wglGetCurrentContext();
    if (!context || icon_context == context) return;
    shutdown_icons();
    icon_context = context;
    std::string data;
    if (!console02_read(console02_data_path(L"data\\kja_levelpick_icons_v001.bin"), data, icon_bytes) ||
        data.size() != icon_bytes || data.compare(0, icon_header, "KJALP188"))
        return;
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    if (limit < icon_side) return;
    for (int i = 0; i < icon_cells; ++i) {
        const char* name = data.data() + icon_header + i * icon_name;
        const auto n = strnlen(name, icon_name);
        if (!n) continue;
        if (n >= icon_name || !icon_index.emplace(std::string(name, n), i).second) {
            icon_index.clear();
            return;
        }
    }
    if (icon_index.empty()) return;
    glGenTextures(1, &icon_texture);
    if (!icon_texture) return;
    gridleak_texture(icon_texture, context, 1, icon_side, icon_side);
    glBindTexture(GL_TEXTURE_2D, icon_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, icon_side, icon_side, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 data.data() + icon_pixels);
    gridleak_texture(icon_texture, context, 2, icon_side, icon_side);
    glBindTexture(GL_TEXTURE_2D, 0);
    log("LEVELPICK188 icon_cache entries=%u", unsigned(icon_index.size()));
}

inline bool draw_icon(const char* name, float x, float y, float side) {
    if (!icon_texture || !name[0]) return false;
    const auto it = icon_index.find(kja_devcon::lower(name));
    if (it == icon_index.end()) return false;
    const float u = (it->second % icon_grid) / float(icon_grid), v = (it->second / icon_grid) / float(icon_grid);
    const float pad = 0.5f / icon_side, span = 1.f / icon_grid - pad;
    gridleak_texture(icon_texture, icon_context, 8, icon_side, icon_side);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, icon_texture);
    glColor4f(1, 1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(u + pad, v + span);
    glVertex2f(x, y);
    glTexCoord2f(u + span, v + span);
    glVertex2f(x + side, y);
    glTexCoord2f(u + span, v + pad);
    glVertex2f(x + side, y + side);
    glTexCoord2f(u + pad, v + pad);
    glVertex2f(x, y + side);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    return true;
}
} // namespace featui01
