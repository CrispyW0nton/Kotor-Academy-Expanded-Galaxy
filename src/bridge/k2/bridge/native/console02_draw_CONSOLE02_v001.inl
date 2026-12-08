namespace featui01 {
inline void shutdown_icons();
}
HGLRC console02_gl_context = nullptr;
std::vector<GLuint> console02_atlases;
std::array<kja_wheel_text::Label, 128> console02_labels{};
bool console02_atlas_attempted = false;
void console02_shutdown() {
    featui01::shutdown_icons();
    spawnui_shutdown();
    // Never interpret a texture name in another context. A destroyed context owns reclamation of its names.
    const auto current = wglGetCurrentContext();
    if (current && current == console02_gl_context) {
        for (auto id : console02_atlases)
            if (id) {
                gridleak_texture(id, current, 4, 2048, 2048);
                glDeleteTextures(1, &id);
            }
        for (auto& label : console02_labels)
            if (label.tex) {
                gridleak_texture(label.tex, current, 4, label.tw, label.th);
                glDeleteTextures(1, &label.tex);
            }
    }
    console02_atlases.clear();
    for (auto& label : console02_labels) label = {};
    console02_gl_context = nullptr;
    console02_atlas_attempted = false;
}
void console02_gl_prepare() {
    const auto context = wglGetCurrentContext();
    if (console02_gl_context != context) {
        console02_shutdown();
        console02_gl_context = context;
    }
    if (console02_atlas_attempted || !context) return;
    console02_atlas_attempted = true;
    GLint limit = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    if (limit < 2048) {
        console02_notice = "Icons unavailable: GL texture limit below 2048";
        return;
    }
    console02_atlases.resize(console02_pages, 0);
    for (unsigned p = 0; p < console02_pages; ++p) {
        wchar_t name[96]{};
        swprintf_s(name, L"data\\kja_console_icons_v001_%u.tga", p);
        std::string bytes;
        if (!console02_read(console02_data_path(name), bytes, 18 + 2048 * 2048 * 4) ||
            bytes.size() != 18 + 2048 * 2048 * 4) {
            console02_notice = "Icon page missing or invalid; names remain usable";
            continue;
        }
        const auto* b = reinterpret_cast<const unsigned char*>(bytes.data());
        if (b[0] || b[1] || b[2] != 2 || b[12] != 0 || b[13] != 8 || b[14] != 0 || b[15] != 8 || b[16] != 32 ||
            b[17] != 0x28) {
            console02_notice = "Icon page header refused";
            continue;
        }
        // TGA BGRA -> universally supported GL 1.1 RGBA. No extensions or inherited pixel-store offsets.
        for (size_t i = 18; i < bytes.size(); i += 4) std::swap(bytes[i], bytes[i + 2]);
        auto& id = console02_atlases[p];
        glGenTextures(1, &id);
        gridleak_texture(id, context, 1, 2048, 2048);
        if (!id) {
            console02_notice = "Icon allocation failed; names remain usable";
            continue;
        } // never upload to texture zero
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2048, 2048, 0, GL_RGBA, GL_UNSIGNED_BYTE, bytes.data() + 18);
        gridleak_texture(id, context, 2, 2048, 2048);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}
void console02_text(unsigned slot, const std::string& text, float x, float y, int px, float width) {
    auto& l = console02_labels[slot % console02_labels.size()];
    const auto s = text.substr(0, 250);
    if (width <= 0 || !devcon_make_label(l, s.c_str(), px, wglGetCurrentContext())) return;
    const float k = std::min(1.f, width / float(l.w)), w = l.w * k, h = l.h * k, y0 = y - h * .5f;
    const float u = float(l.w) / l.tw, v = float(l.h) / l.th;
    gridleak_texture(l.tex, l.ctx, 8, l.tw, l.th);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, l.tex);
    glColor4f(1, 1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(0, v);
    glVertex2f(x, y0);
    glTexCoord2f(u, v);
    glVertex2f(x + w, y0);
    glTexCoord2f(u, 0);
    glVertex2f(x + w, y0 + h);
    glTexCoord2f(0, 0);
    glVertex2f(x, y0 + h);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}
void console02_rect(const kja_console02::Rect& r, float red, float green, float blue, float alpha = 1) {
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    glColor4f(red, green, blue, alpha);
    kja_wheel_text::rect(r.x, r.y, r.x + r.w, r.y + r.h, true);
}
void console02_button(unsigned label, const std::string& title, const kja_console02::Rect& rect, int action, int index,
                      bool selected = false) {
    const bool hover = rect.hit(console02_mouse_x, console02_mouse_y);
    console02_rect(rect,
                   selected ? .15f
                   : hover  ? .12f
                            : .055f,
                   selected ? .3f
                   : hover  ? .2f
                            : .09f,
                   selected ? .42f
                   : hover  ? .3f
                            : .13f);
    console02_text(label, title, rect.x + 6, rect.y + rect.h * .5f, std::max(11, devcon_cfg.font - 2), rect.w - 12);
    console02_hits.push_back({rect, action, index});
}
void console02_icon(const kja_console02::Item& i, float x, float y, float side) {
    if (i.page < 0 || size_t(i.page) >= console02_atlases.size() || !console02_atlases[size_t(i.page)]) return;
    const float u = float(i.cell % 32) / 32.f, v = float(i.cell / 32) / 32.f;
    const float inset = .5f / 2048.f, span = 1.f / 32.f - inset;
    gridleak_texture(console02_atlases[size_t(i.page)], console02_gl_context, 8, 2048, 2048);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, console02_atlases[size_t(i.page)]);
    glColor4f(1, 1, 1, 1);
    // Atlas is top-down. Its first uploaded row is v=0, so the upper screen edge uses the smaller v.
    glBegin(GL_QUADS);
    glTexCoord2f(u + inset, v + span);
    glVertex2f(x, y);
    glTexCoord2f(u + span, v + span);
    glVertex2f(x + side, y);
    glTexCoord2f(u + span, v + inset);
    glVertex2f(x + side, y + side);
    glTexCoord2f(u + inset, v + inset);
    glVertex2f(x, y + side);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}
#include "console04_ui_CONSOLE04_v001.inl"

#include "spawnui_draw_SPAWNUI01_v002.inl"
#include "spawnui02_draw_v004.inl"
#include "console363_items_draw.inl"
#include "featui_draw_FEATUI01_v001.inl"
#include "mdcomp13s1_ui_v001.inl"
#include "MDUI13S1_draw_v002.inl"
bool spawnui_cache_live() {
    return su02_context || spawnui_context;
}

void partymgr50_draw(float width, float height, float top, float line) {
    using namespace partymgr50;
    const int text_size = std::max(11, devcon_cfg.font - 2);
    const float left = 18.f, usable = width - 36.f;
    const float step = line + 3.f, row_top = top - line * 3.f;
    const float controls_width = std::min(230.f, usable * .38f);
    const float table_width = usable - controls_width - 18.f;
    const float controls_x = left + table_width + 18.f;
    const float name_width = table_width * .49f, flag_width = (table_width - name_width) / 3.f;
    console02_text(16, "Party manager", left, top - line * 1.75f, devcon_cfg.font, table_width);
    constexpr const char* columns[] = {"Available", "Selectable", "In party"};
    for (int n = 0; n < 3; ++n)
        console02_text(17 + unsigned(n), columns[n], left + name_width + float(n) * flag_width, row_top + line * .48f,
                       text_size, flag_width - 4.f);
    const int visible = std::max(1, int((row_top - 97.f) / step));
    console02_scroll = std::clamp(console02_scroll, 0, std::max(0, panel.count - visible));
    for (int row = 0; row < visible && console02_scroll + row < panel.count; ++row) {
        const int slot = console02_scroll + row;
        const float y = row_top - float(row + 1) * step;
        const auto& state = panel.rows[slot];
        const unsigned label = 25 + 4 * unsigned(row);
        console02_button(label, std::to_string(slot) + "  " + panel.roster[slot].name,
                         {left, y, name_width - 8.f, line}, select_hit, slot, panel.picked == slot);
        const bool yes[] = {state.available != 0, state.available && state.selectable == 1, state.active != 0};
        for (int n = 0; n < 3; ++n)
            console02_text(label + 1 + unsigned(n), yes[n] ? "Yes" : "No", left + name_width + float(n) * flag_width,
                           y + line * .5f, text_size, flag_width - 4.f);
    }
    if (panel.count > 0) {
        const auto& row = panel.rows[panel.picked];
        console02_text(83, panel.roster[panel.picked].name, controls_x, row_top + line * .48f, devcon_cfg.font,
                       controls_width);
        if (panel.writable) {
            if (!row.available || row.selectable != 1)
                console02_button(84, row.available ? "Make selectable" : "Recruit",
                                 {controls_x, row_top - step, controls_width, line}, write_hit, 0);
            if (row.available && (row.active || row.selectable == 1))
                console02_button(85, row.active ? "Dismiss to base" : "Add to active party",
                                 {controls_x, row_top - step * 2.f, controls_width, line}, write_hit, 1);
            if (row.available && !row.active)
                console02_button(86, panel.confirm_slot == panel.picked ? "Confirm unrecruit" : "Unrecruit",
                                 {controls_x, row_top - step * 3.f, controls_width, line}, write_hit, 2,
                                 panel.confirm_slot == panel.picked);
            if (panel.confirm_slot == panel.picked)
                console02_text(87, "Recruiting again uses the standard template.", controls_x, row_top - step * 3.7f,
                               text_size, controls_width);
        }
    }
    if (!panel.blocked.empty()) console02_text(88, panel.blocked, left, 79.f, text_size, usable);
    if (!panel.notice.empty()) console02_text(89, panel.notice, left, 58.f, text_size, usable);
    console02_text(90, "Wheel or PgUp/PgDn scroll | Esc returns to console", left, 35.f, text_size, usable);
    (void)height;
}

void console02_draw(float width, float height) {
    if (!console02_active() || !InterlockedCompareExchange(&devcon_open, 0, 0)) return;
    console02_width = width;
    console02_height = height;
    console02_hits.clear();
    if (featui01::active()) {
        const auto ctx = wglGetCurrentContext();
        if (console02_gl_context != ctx) {
            console02_shutdown();
            console02_gl_context = ctx;
        }
        spawnui02_gl_service();
        if (featui01::draw(width, height)) return;
    }
    if (mdcomp13s1_draw(width, height)) return;
    // The shared labels also back the Spawn text fallback.
    const auto context = wglGetCurrentContext();
    if (console02_gl_context != context) {
        console02_shutdown();
        console02_gl_context = context;
    }
    if (spawnui_enabled && spawnpick_enabled && console02_tab == 3) {
        if (spawnui02) spawnui02_gl_service();
        spawnui_draw(width, height);
        return;
    }
    const float top = height - 12, line = float(devcon_cfg.font + 6), padding = 12;
    if (console02_tab) console02_rect({8, 12, width - 16, height - 24}, .015f, .025f, .04f, .98f);
    int md13s1_tabs[8] = {0, 1, 2, 3, 4, partymgr50::tab, 0, 0}, md13s1_count = 6;
    if (md13s1_guide) md13s1_tabs[md13s1_count++] = 5;
    if (md13s1_emotes) md13s1_tabs[md13s1_count++] = 6;
    const float md13s1_tabw = std::min(90.f, (width - 36) / float(md13s1_count));
    float tabx = std::max(18.f, width - 18 - md13s1_tabw * float(md13s1_count));
    for (int n = 0; n < md13s1_count; ++n) {
        const int tab = md13s1_tabs[n];
        const char* titles[] = {"Console", "Items", "Cheats", "Spawn", "Editor", "Guide", "Emotes", "Party"};
        console02_button(unsigned(n), titles[tab],
                         {tabx + float(n) * md13s1_tabw, top - line, md13s1_tabw - 4, line - 2}, 1, tab,
                         console02_tab == tab);
    }
    if (md13s1_draw(width, height, top, line)) return;
    if (console02_tab) {
        if (width < 640 || height < 480) {
            console02_text(4, "Browser needs a viewport of at least 640 x 480; F6/Esc closes", 18, height * .5f, 14,
                           width - 40);
            return;
        }
        if (console02_tab == partymgr50::tab) {
            partymgr50_draw(width, height, top, line);
            return;
        }
        console02_text(4, "F6 console - type help, items, spawn", 18, top - line * .5f, devcon_cfg.font,
                       std::max(30.f, tabx - 30));
        if (spawnpick_enabled && console02_tab == 3)
            console02_rect({14, top - line * 2.23f, width - 28, line * 1.05f}, .04f, .08f, .12f);
        if (console02_tab != 4)
            console02_text(5,
                           std::string(spawnpick_enabled && console02_tab == 3 ? "Search NPCs: " : "Filter: ") +
                               console02_filter + ((GetTickCount64() / 500) % 2 ? "|" : " "),
                           18, top - line * 1.7f, devcon_cfg.font,
                           spawnpick_enabled && spawnnear_enabled && console02_tab == 3 ? width - 220 : width - 40);
        if (console02_tab != 4)
            console02_text(
                6,
                (spawnpick_enabled && console02_tab == 3
                     ? (spawnnear_enabled
                            ? "Type to search | Click arms | Enter / Spawn near me places | Wheel/PgUp/PgDn | Esc: Console"
                            : "Type to search | Click arms | Spawn key places after F6 close | Wheel/PgUp/PgDn | Esc: Console")
                     : (console02_tab == 1
                            ? "Type to search | Arrows select | Enter add | E with Ctrl equip | Tab quantity | Esc close"
                            : "Choose a control | PgUp/PgDn scroll | Esc back")),
                18, 35, std::max(11, devcon_cfg.font - 3), width - 40);
        if (console02_tab != 4 && !console02_notice.empty())
            console02_text(7, console02_notice, 18, 58, std::max(11, devcon_cfg.font - 2), width - 40);
        if (console02_tab == 4) {
            console04_draw(width, height, top, line);
        } else if (console02_tab == 1) {
            spawnui02_gl_service();
            item363::draw(width, height, top, line);
        } else if (console02_tab == 2) {
            const int columns = width >= 900 ? 3 : 2;
            const float cw = (width - 40) / columns;
            const float y = top - line * 3;
            const int visible = std::max(1, int((y - 110) / (line + 8))),
                      total = int((std::size(kja_console03::buttons) + columns - 1) / columns);
            console02_scroll = std::clamp(console02_scroll, 0, std::max(0, total - visible));
            for (unsigned n = 0; n < std::size(kja_console03::buttons); ++n) {
                const int row = int(n) / columns - console02_scroll;
                if (row < 0 || row >= visible) continue;
                console02_button(24 + n, kja_console03::buttons[n].title,
                                 {18 + float(n % columns) * cw, y - float(row + 1) * (line + 8), cw - 8, line + 3}, 6,
                                 int(n));
            }
            console02_text(110, "Wheel/PgUp/PgDn: more cheats | Type help fp / help givepower for custom values", 18,
                           88, std::max(11, devcon_cfg.font - 2), width - 40);
        } else if (console02_tab == 3) {
            if (spawnpick_enabled && spawnnear_enabled)
                console02_button(123, "Spawn near me", {width - 190, top - line * 2, 170, line}, 44, 0);
            float x = 18;
            for (int n = 1; n <= 7; ++n)
                console02_button(8 + unsigned(n), std::to_string(n), {x + float(n - 1) * 44, top - line * 3, 40, line},
                                 5, n, console02_spawn_count == n);
            if (consolefix3_enabled)
                console02_button(
                    20,
                    consolefix3_test_page
                        ? "Back to covered bodies"
                        : "Test bodies (" +
                              std::to_string(kja_e09_k2::cfg.rows.size() + kja_e09_k2::cfg.flyer_rows.size()) + ")",
                    {350, top - line * 3, 230, line}, 42, 0, consolefix3_test_page);
            std::vector<int> rows;
            for (unsigned n = 0; n < console02_spawn_rows.size(); ++n) {
                const auto& s = console02_spawn_rows[n];
                if ((!consolefix3_enabled || ((s.group.compare(0, 11, "Test bodies") == 0) == consolefix3_test_page)) &&
                    console02_spawn_visible(n) && kja_spawnall::group_match(s.group, console_spawnall_group) &&
                    kja_spawnall::search(s.utc.c_str(), s.name + " " + s.utc + " " + s.group, console02_filter))
                    rows.push_back(int(n));
            }
            if (!consolefix3_test_page) {
                const float cw = (width - 36) / float(std::size(kja_spawnall::groups));
                const char* labels[] = {"All", "Beasts", "Droids", "Sith", "Mandalorians", "Mercenaries", "Bosses"};
                for (unsigned n = 0; n < std::size(kja_spawnall::groups); ++n)
                    console02_button(44 + n, labels[n], {18 + cw * n, top - line * 4, cw - 4, line}, 43, int(n),
                                     console_spawnall_group == int(n));
            }
            const int count = std::clamp(int((height - line * 5 - 110) / (line + 5)), 1, 19);
            console02_scroll = std::clamp(console02_scroll, 0, std::max(0, int(rows.size()) - count));
            for (int row = 0; row < count && console02_scroll + row < int(rows.size()); ++row) {
                const int index = rows[size_t(console02_scroll + row)];
                const auto& s = console02_spawn_rows[size_t(index)];
                const auto& group = s.group;
                const auto* arena = kja_spawnall::find(s.utc.c_str());
                const std::string title =
                    group + " | " + s.name + (arena ? " | " + console02_ansi(arena->display) : " | " + s.utc);
                console02_button(24 + unsigned(row), title,
                                 {18, top - line * 4.5f - float(row + 1) * (line + 5), width - 40, line + 2}, 4, index);
            }
        }
    } else {
        console02_text(120, kja_console02::help(devcon_editor.line), 18,
                       height - std::min(height * .48f, line * 21) + line * .6f, std::max(11, devcon_cfg.font - 3),
                       width - 40);
    }
    // Software pointer: no native cursor ownership, desktop input injection or capture changes.
    if (console02_mouse_x >= 0 && console02_mouse_y >= 0) {
        console02_rect({console02_mouse_x - 4, console02_mouse_y - 1, 9, 2}, .8f, .95f, 1);
        console02_rect({console02_mouse_x - 1, console02_mouse_y - 4, 2, 9}, .8f, .95f, 1);
    }
}
