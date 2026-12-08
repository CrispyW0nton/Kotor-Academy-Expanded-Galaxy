// CONSOLE02 label/rect helpers and DEVCON GL target/state guards own every draw.
struct SpawnuiPage {
    int page = -1;
    GLuint texture = 0;
    uint64_t used = 0;
    bool failed = false;
};
SpawnuiPage spawnui_pages[2];
HGLRC spawnui_context = nullptr;
uint64_t spawnui_clock = 0;
void spawnui_shutdown() {
    if (spawnui02) spawnui02_shutdown();
    auto ctx = wglGetCurrentContext();
    if (ctx && ctx == spawnui_context)
        for (auto& p : spawnui_pages)
            if (p.texture) {
                gridleak_texture(p.texture, ctx, 4, 1024, 1024);
                glDeleteTextures(1, &p.texture);
            }
    for (auto& p : spawnui_pages) p = SpawnuiPage{};
    spawnui_context = nullptr;
}
GLuint spawnui_page(int page) {
    const auto ctx = wglGetCurrentContext();
    if (!ctx) return 0;
    if (ctx != spawnui_context) {
        spawnui_shutdown();
        spawnui_context = ctx;
    }
    ++spawnui_clock;
    for (auto& p : spawnui_pages)
        if (p.page == page) {
            p.used = spawnui_clock;
            return p.texture;
        }
    auto& p = spawnui_pages[spawnui_pages[0].used <= spawnui_pages[1].used ? 0 : 1];
    if (p.texture) {
        gridleak_texture(p.texture, ctx, 4, 1024, 1024);
        glDeleteTextures(1, &p.texture);
    }
    p = SpawnuiPage{};
    p.page = page;
    p.used = spawnui_clock;
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    if (limit < 1024) return 0;
    wchar_t name[96]{};
    swprintf_s(name, L"data\\kja_spawnui_thumbnails_v001_%u.tga", unsigned(page));
    std::string b;
    if (!console02_read(console02_data_path(name), b, 18 + 1024 * 1024 * 4) || b.size() != 18 + 1024 * 1024 * 4)
        return 0;
    auto u = reinterpret_cast<const unsigned char*>(b.data());
    if (u[0] || u[1] || u[2] != 2 || u[12] != 0 || u[13] != 4 || u[14] != 0 || u[15] != 4 || u[16] != 32 ||
        u[17] != 0x28)
        return 0;
    for (size_t k = 18; k < b.size(); k += 4) std::swap(b[k], b[k + 2]);
    glGenTextures(1, &p.texture);
    if (!p.texture) return 0;
    gridleak_texture(p.texture, ctx, 1, 1024, 1024);
    glBindTexture(GL_TEXTURE_2D, p.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1024, 1024, 0, GL_RGBA, GL_UNSIGNED_BYTE, b.data() + 18);
    gridleak_texture(p.texture, ctx, 2, 1024, 1024);
    glBindTexture(GL_TEXTURE_2D, 0);
    return p.texture;
}
bool spawnui_thumbnail(const char* utc, float x, float y, float side) {
    if (!spawnui_thumbnails) return false;
    auto i = spawnui_images.find(utc);
    if (i == spawnui_images.end()) return false;
    auto tex = spawnui_page(i->second.page);
    if (!tex) return false;
    float u = float(i->second.cell % 8) / 8.f, v = float(i->second.cell / 8) / 8.f, a = .5f / 1024.f, z = 1.f / 8.f - a;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex);
    glColor4f(1, 1, 1, 1);
    gridleak_texture(tex, spawnui_context, 8, 1024, 1024);
    glBegin(GL_QUADS);
    glTexCoord2f(u + a, v + z);
    glVertex2f(x, y);
    glTexCoord2f(u + z, v + z);
    glVertex2f(x + side, y);
    glTexCoord2f(u + z, v + a);
    glVertex2f(x + side, y + side);
    glTexCoord2f(u + a, v + a);
    glVertex2f(x, y + side);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    return true;
}
void spawnui_draw(float w, float h) {
    if (spawnui02) {
        spawnui02_draw(w, h);
        return;
    }
    spawnui_filter();
    console02_hits.clear();
    console02_rect({8, 12, w - 16, h - 24}, .015f, .045f, .047f, .98f);
    console02_rect({10, h - 57, w - 20, 43}, .06f, .20f, .20f);
    console02_text(0, "SPAWN CREATURE", 24, h - 35, devcon_cfg.font + 2, w - 170);
    console02_button(1, "Close / Esc", {w - 142, h - 51, 118, 30}, 82, 0);
    if (w < 640 || h < 480) {
        console02_text(2, "Spawn picker needs 640 x 480; F6 or Esc closes", 24, h * .5f, 14, w - 48);
        return;
    }
    console02_text(2, "Search: " + console02_filter + ((GetTickCount64() / 500) % 2 ? "|" : " "), 24, h - 79,
                   devcon_cfg.font, w - 48);
    console02_text(3,
                   std::to_string(spawnui_filtered.size()) + " / " + std::to_string(spawnui_rows.size()) +
                       " templates | " + (devcon_cfg.pause ? "console pause requested" : "LIVE: world continues") +
                       " | arrows select, Enter arms",
                   24, h - 105, std::max(11, devcon_cfg.font - 3), w - 48);
    const float rh = 76, top = h - 127, bottom = 146;
    spawnui_page_rows = std::clamp(int((top - bottom) / rh), 1, 18);
    console02_scroll = std::clamp(console02_scroll, 0, std::max(0, int(spawnui_filtered.size()) - spawnui_page_rows));
    if (spawnui_filtered.empty())
        console02_text(4, "No matching templates. Backspace edits the search.", 24, top - 35, devcon_cfg.font, w - 48);
    for (int k = 0; k < spawnui_page_rows && console02_scroll + k < int(spawnui_filtered.size()); ++k) {
        int pos = console02_scroll + k;
        const auto& r = spawnui_rows[size_t(spawnui_filtered[size_t(pos)])];
        const auto& m = *r.meta;
        bool available = spawnui_available(r), selected = pos == spawnui_selected;
        float y = top - (k + 1) * rh;
        bool hover = kja_console02::Rect{20, y, w - 62, rh - 4}.hit(console02_mouse_x, console02_mouse_y);
        console02_rect({20, y, w - 62, rh - 4},
                       selected ? .11f
                       : hover  ? .08f
                                : .035f,
                       selected ? .29f
                       : hover  ? .20f
                                : .10f,
                       selected ? .28f
                       : hover  ? .19f
                                : .105f);
        console02_rect({26, y + 5, 62, 62}, .025f, .065f, .07f);
        if (!spawnui_thumbnail(m.utc, 26, y + 5, 62))
            console02_text(10 + unsigned(k) * 4, "Preview pending", 30, y + 36, 11, 54);
        unsigned slot = 11 + unsigned(k) * 4;
        console02_text(slot,
                       console02_ansi(m.name) + "  |  Level " + std::to_string(m.level) +
                           (available ? "" : "  [unavailable here]"),
                       100, y + 53, devcon_cfg.font, w - 160);
        console02_text(slot + 1,
                       std::string(m.resref) + "  |  " + m.model + "  |  Faction " + std::to_string(m.faction), 100,
                       y + 31, std::max(11, devcon_cfg.font - 3), w - 160);
        console02_text(
            slot + 2,
            std::string(m.utc) + "  |  Appearance " + std::to_string(m.appearance) +
                (spawnui_runtime_row(r) >= 0 && spawnui_runtime_row(r) == spawnpick.armed ? "  |  ARMED" : ""),
            100, y + 12, std::max(11, devcon_cfg.font - 4), w - 160);
        console02_hits.push_back({{20, y, w - 62, rh - 4}, 80, pos});
    }
    // Visible scroll position plus click/keyboard paging; wheel clamps at either end.
    float track = top - bottom;
    console02_rect({w - 32, bottom, 8, track}, .025f, .09f, .09f);
    if (!spawnui_filtered.empty()) {
        float thumb = std::max(16.f, track * std::min(1.f, float(spawnui_page_rows) / float(spawnui_filtered.size())));
        float fraction = float(console02_scroll) / float(std::max(1, int(spawnui_filtered.size()) - spawnui_page_rows));
        console02_rect({w - 32, top - thumb - (track - thumb) * fraction, 8, thumb}, .22f, .62f, .59f);
    }
    console02_button(90, "PgUp", {w - 199, 110, 78, 28}, 84, -1);
    console02_button(91, "PgDn", {w - 113, 110, 78, 28}, 84, 1);
    console02_button(92, "-", {24, 109, 34, 29}, 81, -1);
    console02_text(93, "Count " + std::to_string(console02_spawn_count), 66, 124, devcon_cfg.font, 100);
    console02_button(94, "+", {170, 109, 34, 29}, 81, 1);
    console02_button(95, "Arm selected", {218, 109, 150, 29}, 83, 0);
    console02_text(96, spawnpick_status(), 24, 87, std::max(11, devcon_cfg.font - 2), w - 48);
    console02_text(97, console02_notice, 24, 64, std::max(11, devcon_cfg.font - 3), w - 48);
    console02_text(98,
                   "Close, then " + spawnpick_key_label(spawnpick.key[0]) +
                       " places | count 1..7 | native scope, footprint and ownership checks apply",
                   24, 37, std::max(11, devcon_cfg.font - 3), w - 48);
    if (console02_mouse_x >= 0) {
        console02_rect({console02_mouse_x - 4, console02_mouse_y - 1, 9, 2}, .8f, 1, .95f);
        console02_rect({console02_mouse_x - 1, console02_mouse_y - 4, 2, 9}, .8f, 1, .95f);
    }
    if (!spawnui_draw_logged) {
        spawnui_draw_logged = true;
        log("SPAWNUI01 drawn rows=%d viewport=%.0fx%.0f atlas_cache_pages=2 path=CONSOLE02_guarded_GL",
            spawnui_page_rows, w, h);
    }
}
