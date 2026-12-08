#include "spawnui02_cache_v002.inl"

namespace su162 {
using Rect = kja_console02::Rect;

struct Color {
    float r, g, b;
};
constexpr Color rgb(unsigned hex) {
    return {float((hex >> 16) & 255) / 255, float((hex >> 8) & 255) / 255, float(hex & 255) / 255};
}

constexpr auto body = rgb(0x080f11), surface = rgb(0x0c191b), field = rgb(0x070f11);
constexpr auto row = rgb(0x112124), stripe = rgb(0x0e1b1e), selected = rgb(0x1c383a);
constexpr auto border = rgb(0x44847b), focus = rgb(0x99e0cf), gold = rgb(0xeed499);
constexpr auto text = rgb(0xe3f5ec), muted = rgb(0xa8c9bf), accent = rgb(0x9ce5d2);
constexpr auto primary = rgb(0x28514a), danger = rgb(0x382523), caution = rgb(0xffd0b2);

void fill(const Rect& r, Color c, float opacity = 1) {
    console02_rect(r, c.r, c.g, c.b, opacity);
}

// Retail WC/WE contain a top-left corner and top edge. Rotate the UVs, retaining the same thickness on all four sides
// at every aspect ratio.
void border_piece(const Rect& r, unsigned turn) {
    constexpr float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    const float xy[4][2] = {{r.x, r.y + r.h}, {r.x + r.w, r.y + r.h}, {r.x + r.w, r.y}, {r.x, r.y}};
    for (unsigned i = 0; i < 4; ++i) {
        const auto& coord = uv[(i + 4 - turn) % 4];
        glTexCoord2f(coord[0], coord[1]);
        glVertex2f(xy[i][0], xy[i][1]);
    }
}

void drawPanelFrame(const Rect& r, float scale, Color color) {
    const auto* corner = spawnui02_skin ? su02_texture(su02_art_id("uibit_brdr_16wc")) : nullptr;
    const auto* edge = spawnui02_skin ? su02_texture(su02_art_id("uibit_brdr_16we")) : nullptr;
    if (!corner || !corner->texture || !edge || !edge->texture) {
        const float t = std::max(1.f, scale);
        fill({r.x, r.y, r.w, t}, color);
        fill({r.x, r.y + r.h - t, r.w, t}, color);
        fill({r.x, r.y + t, t, r.h - 2 * t}, color);
        fill({r.x + r.w - t, r.y + t, t, r.h - 2 * t}, color);
        return;
    }
    const float n = std::min({8 * scale, r.w / 3, r.h / 3});
    const float x = r.x, y = r.y, right = x + r.w, top = y + r.h;
    const Rect sides[] = {{x + n, top - n, r.w - 2 * n, n},
                          {right - n, y + n, n, r.h - 2 * n},
                          {x + n, y, r.w - 2 * n, n},
                          {x, y + n, n, r.h - 2 * n}};
    const Rect corners[] = {{x, top - n, n, n}, {right - n, top - n, n, n}, {right - n, y, n, n}, {x, y, n, n}};
    glEnable(GL_TEXTURE_2D);
    glColor4f(color.r, color.g, color.b, 1);
    glBindTexture(GL_TEXTURE_2D, edge->texture);
    glBegin(GL_QUADS);
    for (unsigned i = 0; i < 4; ++i) border_piece(sides[i], i);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, corner->texture);
    glBegin(GL_QUADS);
    for (unsigned i = 0; i < 4; ++i) border_piece(corners[i], i);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}

enum class TextAlign { left, center, right, tail };

float advance(const kja_su02_pixels::Glyph& g, const Su02Texture& font, float height) {
    const float gh = (g.b - g.v) * font.h, gw = (g.r - g.u) * font.w;
    return gh > 0 && gw > 0 ? height * (gw / gh * .72f + .04f) : height * .34f;
}

void label(unsigned slot, const std::string& source, const Rect& r, float height, Color color = text,
           TextAlign align = TextAlign::left) {
    auto value = console02_ansi(source);
    if (value.empty() || r.w <= 0) return;
    const auto* font = spawnui02_skin && su02_font_ready ? su02_texture(su02_art_id("dialogfont16x16")) : nullptr;
    const bool retail = font && font->texture;
    const auto step = [&](unsigned char c) {
        if (c == ' ') return height * .34f;
        return retail ? advance(su02_glyphs[c], *font, height) : height * .64f;
    };
    float width = 0;
    for (unsigned char c : value) width += step(c);
    if (width > r.w) {
        const float dots = step('.') * 3;
        if (dots >= r.w) return;
        size_t len = 0;
        width = dots;
        while (len < value.size()) {
            const float n = step(value[align == TextAlign::tail ? value.size() - 1 - len : len]);
            if (width + n > r.w) break;
            width += n;
            ++len;
        }
        value = align == TextAlign::tail ? "..." + value.substr(value.size() - len) : value.substr(0, len) + "...";
    }
    const float x = r.x + (align == TextAlign::center  ? (r.w - width) * .5f
                           : align == TextAlign::right ? r.w - width
                                                       : 0);
    const float y = r.y + r.h * .5f;
    if (!retail) {
        console02_text(slot, value, x, y, std::max(1, int(height)), r.x + r.w - x);
        return;
    }
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, font->texture);
    glColor4f(color.r, color.g, color.b, 1);
    glBegin(GL_QUADS);
    float cursor = x;
    for (unsigned char c : value) {
        const auto& g = su02_glyphs[c];
        const float n = step(c);
        if (c != ' ' && g.r > g.u && g.b > g.v) {
            const float right = cursor + n - height * .04f, bottom = y - height * .5f, top = y + height * .5f;
            glTexCoord2f(g.u, g.b);
            glVertex2f(cursor, bottom);
            glTexCoord2f(g.r, g.b);
            glVertex2f(right, bottom);
            glTexCoord2f(g.r, g.v);
            glVertex2f(right, top);
            glTexCoord2f(g.u, g.v);
            glVertex2f(cursor, top);
        }
        cursor += n;
    }
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
}

struct Layout {
    float scale, left, bottom, width, height;
    Layout(float w, float h) {
        scale = std::min(w / 620.f, h / 540.f);
        width = std::min(w / scale - 36, 1000.f);
        height = std::min(h / scale - 34, 550.f);
        left = (w / scale - width) * .5f;
        bottom = (h / scale - height) * .5f;
    }
    Rect rect(float x, float y, float w, float h) const {
        return {(left + x) * scale, (bottom + y) * scale, w * scale, h * scale};
    }
};

void button(const Layout& l, unsigned slot, const Rect& r, const std::string& title, int action, int index,
            bool active = false, bool major = false, bool destructive = false) {
    const bool hover = r.hit(console02_mouse_x, console02_mouse_y);
    fill(r, destructive ? danger : major ? primary : active || hover ? selected : surface);
    drawPanelFrame(r, l.scale, hover ? gold : active || major ? focus : destructive ? rgb(0x9b6354) : border);
    label(slot, title, {r.x + 4 * l.scale, r.y, r.w - 8 * l.scale, r.h}, (action == 186 ? 14 : 15) * l.scale,
          destructive       ? caution
          : active || major ? text
                            : accent,
          TextAlign::center);
    console02_hits.push_back({r, action, index});
}

int category(const char* group) {
    if (group) {
        const char* names[] = {"Droids", "Beasts", "Sith", "Mandalorians", "Bosses"};
        for (int i = 0; i < int(std::size(names)); ++i)
            if (!strcmp(group, names[i])) return i + 1;
    }
    return 0;
}

void placeholder(const Rect& r, int type, float size) {
    // Small monochrome category symbols, drawn with the existing solid-quad path.
    constexpr unsigned masks[][5] = {{4, 14, 4, 14, 31}, {4, 31, 21, 31, 14}, {21, 21, 31, 14, 4},
                                     {4, 4, 31, 4, 14},  {31, 17, 31, 21, 4}, {4, 14, 31, 14, 4}};
    const float unit = size / 5;
    const float x = r.x + (r.w - size) * .5f, y = r.y + (r.h + size) * .5f;
    for (int j = 0; j < 5; ++j) {
        for (int i = 0; i < 5; ++i)
            if (masks[type][j] & (16u >> i)) fill({x + i * unit, y - (j + 1) * unit, unit, unit}, border);
    }
}

enum class Preview { atlas, schematic, category };

bool campaign_schematic(const Rect& r, const kja_spawnui::Meta& meta, float size) {
    // Atlas art is keyed by the exact menu ID.
    const bool sith = !strncmp(meta.utc, "k1s_", 4);
    const unsigned short* mask = nullptr;
    Color ink = accent;
    static constexpr unsigned short trooper[] = {0x0f0, 0x1f8, 0x3fc, 0x33c, 0x1f8, 0x198,
                                                 0x0f0, 0x1f8, 0x7fe, 0xfff, 0x7fe, 0x3fc};
    static constexpr unsigned short heavy[] = {0x0f0, 0x1f8, 0x3fc, 0x33c, 0x1f8, 0x198,
                                               0x0f0, 0x7fe, 0xfff, 0xfff, 0x7fe, 0x7fe};
    static constexpr unsigned short soldier[] = {0x060, 0x0f0, 0x1f8, 0x3fc, 0x0f0, 0x090,
                                                 0x0f0, 0x1f8, 0x3fc, 0x7fe, 0x7fe, 0x3fc};
    static constexpr unsigned short tukata[] = {0x000, 0x100, 0x380, 0x710, 0x7f8, 0x3ff,
                                                0x7fe, 0xff8, 0x6d8, 0x4c8, 0x484, 0x000};
    if (sith && !strcmp(meta.model, "n_sithsoldier") && meta.appearance == 28)
        mask = trooper;
    else if (sith && !strcmp(meta.model, "n_sithsoldier") && meta.appearance == 44) {
        mask = heavy;
        ink = caution;
    } else if (sith && !strcmp(meta.model, "n_sithcomm") && meta.appearance == 297)
        mask = soldier;
    else if ((!strcmp(meta.utc, "kx_4a6ce52ef1432") || !strcmp(meta.utc, "k2x4a6ce52ef1432")) &&
             !strcmp(meta.model, "c_tukata") && meta.appearance == 89)
        mask = tukata;
    if (!mask) return false;
    const float unit = size / 12, x = r.x + (r.w - size) * .5f, y = r.y + (r.h + size) * .5f;
    glColor4f(ink.r, ink.g, ink.b, 1);
    glBegin(GL_QUADS);
    for (int j = 0; j < 12; ++j) {
        for (int i = 0; i < 12; ++i) {
            if (!(mask[j] & (0x800u >> i))) continue;
            const float left = x + i * unit, right = left + unit, top = y - j * unit, bottom = top - unit;
            glVertex2f(left, bottom);
            glVertex2f(right, bottom);
            glVertex2f(right, top);
            glVertex2f(left, top);
        }
    }
    glEnd();
    return true;
}

Preview portrait(const Rect& r, const kja_spawnui::Meta& meta, int type, float glyph) {
    fill(r, field);
    if (!spawnui02_thumbnail(meta.utc, r.x, r.y, r.w)) return Preview::atlas;
    if (spawnui_thumbnails && campaign_schematic(r, meta, glyph * 1.4f)) return Preview::schematic;
    placeholder(r, type, glyph);
    return Preview::category;
}
} // namespace su162

void spawnui02_draw(float w, float h) {
    using namespace su162;
    console02_hits.clear();
    spawnui02_track = {};
    spawnui02_thumb = {};
    if (w <= 0 || h <= 0) return;
    if (!spawnui_built) {
        console02_text(0, "Preparing NPC catalog (Esc closes)", 24, h * .5f, 16, w - 48);
        return;
    }
    spawnui_filter(); // Cached by the existing query key.
    const Layout l(w, h);
    const float s = l.scale, W = l.width, H = l.height;
    const auto R = [&](float x, float y, float width, float height) { return l.rect(x, y, width, height); };
    const auto put = [&](unsigned slot, const std::string& value, float x, float y, float width, float height, float px,
                         Color color = text, TextAlign align = TextAlign::left) {
        label(slot, value, R(x, y, width, height), px * s, color, align);
    };
    fill({0, 0, w, h}, body, .46f);
    fill(R(0, 0, W, H), body, .985f);
    drawPanelFrame(R(0, 0, W, H), s, border);
    put(0, "Spawn NPC", 18, H - 46, W - 316, 34, 26);
    put(94, "Slots left " + std::to_string(spawnui02_left), W - 276, H - 43, 153, 28, 16, accent, TextAlign::right);
    button(l, 1, R(W - 113, H - 43, 95, 28), "Close / Esc", 82, 0);

    const auto search = R(18, H - 79, W - 36, 30);
    fill(search, field);
    drawPanelFrame(search, s, spawnui02_quantity_focus ? border : focus);
    const float searchWidth = 86;
    put(2, "Search", 29, H - 79, searchWidth - 10, 30, 16, accent);
    const std::string query = console02_filter.empty() ? "Name, template, category or level"
                                                       : console02_filter + (spawnui02_quantity_focus ? "" : "|");
    put(3, query, 18 + searchWidth, H - 79, W - 58 - searchWidth, 30, 17, console02_filter.empty() ? muted : text,
        TextAlign::tail);

    const char* categories[] = {"All",          "Humanoids", "Droids",    "Beasts", "Sith",
                                "Mandalorians", "Bosses",    "Favorites", "Recent"};
    constexpr float weights[] = {.58f, 1.19f, .82f, .88f, .61f, 1.59f, .91f, 1.17f, .94f};
    constexpr float totalWeight = 8.69f;
    float x = 18;
    for (int i = 0; i < int(std::size(categories)); ++i) {
        const float width = (W - 36 - 8 * 4) * weights[i] / totalWeight;
        button(l, 4 + unsigned(i), R(x, H - 147, width, 25), categories[i], 186, i, spawnui02_category == i);
        x += width + 4;
    }
    const int count = int(spawnui_filtered.size());
    const SpawnuiRow* item = nullptr;
    if (count) {
        spawnui_selected = std::clamp(spawnui_selected, 0, count - 1);
        item = &spawnui_rows[size_t(spawnui_filtered[size_t(spawnui_selected)])];
    }
    const auto* meta = item ? item->meta : nullptr;
    const auto* info = meta ? spawnui02_info(meta->utc) : nullptr;
    const bool favorite = meta && std::find(spawnui02_favorites.begin(), spawnui02_favorites.end(), meta->utc) !=
                                      spawnui02_favorites.end();
    const auto why = item ? spawnui02_reason(*item) : std::string{};
    button(l, 13, R(18, H - 180, 115, 25),
           spawnui02_order            ? "Sort / Level"
           : console02_filter.empty() ? "Sort / Name"
                                      : "Sort / Match",
           187, 0);
    button(l, 14, R(139, H - 180, 101, 25), "Min level " + std::to_string(spawnui02_minlevel), 190, 0);
    button(l, 15, R(246, H - 180, 137, 25), favorite ? "Unfavorite" : "Add favorite", 188, 0, favorite);
    // The two tables are one switch on its own row under the search box; the number is how many NPCs each table offers
    // under the current search.
    {
        constexpr int order[] = {1, 2, 0};
        const bool roomy = W >= 800;
        const char* tables[] = {"Both games", roomy ? "KOTOR I enemies" : "KOTOR I",
                                roomy ? "KOTOR II enemies" : "KOTOR II"};
        const float tabWidth = (W - 36 - 8) / 3;
        for (int k = 0; k < 3; ++k) {
            const int i = order[k];
            const bool on = static_cast<int>(spawnui02_campaign) == i;
            button(l, 58 + unsigned(k), R(18 + (tabWidth + 4) * k, H - 114, tabWidth, 29),
                   std::string(tables[i]) + "  (" + std::to_string(spawnui02_table_rows[i]) + ")", 192, i, on, on);
        }
    }
    put(16, std::to_string(count) + (count == 1 ? " result" : " results"), 389, H - 180, W - 407, 25, 16, muted,
        TextAlign::right);

    constexpr float listX = 18, listBottom = 100, rowStep = 40;
    const float top = H - 188, contentH = top - listBottom; // One row lower
    const float detailW = std::clamp(W * .29f, 200.f, 285.f);
    const float detailX = W - 18 - detailW, listW = detailX - listX - 12;
    const auto list = R(listX, listBottom, listW, contentH);
    const auto detail = R(detailX, listBottom, detailW, contentH);
    fill(list, field);
    fill(detail, surface);
    drawPanelFrame(list, s, border);
    drawPanelFrame(detail, s, border);

    spawnui_page_rows = std::max(1, int((contentH - 10) / rowStep));
    console02_scroll = std::clamp(console02_scroll, 0, std::max(0, count - spawnui_page_rows));
    const bool scrollable = count > spawnui_page_rows;
    const float rowW = listW - (scrollable ? 27 : 12), listStart = top - 5;
    // Request the selected page first through the existing bounded texture cache.
    if (meta) {
        const float side = std::min({detailW - 34, contentH - 156, 142.f});
        const float imageY = top - 33 - side;
        put(70, "Selected NPC", detailX + 14, top - 31, detailW - 28, 25, 15, accent);
        const auto well = R(detailX + (detailW - side) * .5f, imageY, side, side);
        const auto* projected = item->campaign;
        const char* sourceGroup = projected ? projected->group : info ? info->group : nullptr;
        const auto preview = portrait(well, *meta, category(sourceGroup), side * .34f * s);
        drawPanelFrame(well, s, border);
        if (preview != Preview::atlas)
            put(71, preview == Preview::schematic ? "Schematic preview" : "Category preview", detailX + 14, imageY + 5,
                detailW - 28, 19, 14, muted, TextAlign::center);
        else if (spawnui02_thumbnail_similar(meta->utc))
            put(71, "Similar NPC shown", detailX + 14, imageY + 5, detailW - 28, 19, 14, muted, TextAlign::center);
        const std::string name = meta->name;
        const auto suffix = name.rfind(" (");
        if (suffix != name.npos) {
            put(72, name.substr(0, suffix), detailX + 14, imageY - 28, detailW - 28, 24, 19);
            put(79, name.substr(suffix + 1), detailX + 14, imageY - 46, detailW - 28, 19, 14, muted);
        } else
            put(72, name, detailX + 14, imageY - 29, detailW - 28, 24, 19);
        const std::string group = sourceGroup && *sourceGroup ? sourceGroup : "NPC";
        put(73, group, detailX + 14, imageY - 66, detailW - 28, 20, 15, accent);
        const int hp = projected ? projected->hp : info ? info->hp : 0;
        put(74, "Level " + std::to_string(meta->level) + (hp > 0 ? "   /   HP " + std::to_string(hp) : ""),
            detailX + 14, imageY - 85, detailW - 28, 19, 16);
        const auto* legacy = spawnui02_source(meta->utc);
        put(75, std::string(meta->resref) + "  /  " + meta->utc, detailX + 14, imageY - 103, detailW - 28, 18, 14,
            muted);
        const char* provenance = projected ? projected->origin_label
                                 : legacy  ? legacy->source
                                 : info    ? info->origins
                                           : nullptr;
        if (provenance && *provenance) put(77, provenance, detailX + 14, imageY - 121, detailW - 28, 18, 14, muted);
    } else {
        put(70, "Selected NPC", detailX + 14, top - 31, detailW - 28, 25, 15, accent);
        put(71, "No NPC selected", detailX + 14, top - 68, detailW - 28, 23, 16, muted);
        put(17, "No matching NPCs", listX + 16, top - 44, listW - 32, 32, 19);
        put(18, "Change the search or filters.", listX + 16, top - 67, listW - 32, 25, 16, muted);
    }

    for (int k = 0; k < spawnui_page_rows && console02_scroll + k < count; ++k) {
        const int pos = console02_scroll + k;
        const auto& itemRow = spawnui_rows[size_t(spawnui_filtered[size_t(pos)])];
        const auto& m = *itemRow.meta;
        const auto* mInfo = spawnui02_info(m.utc);
        const bool chosen = pos == spawnui_selected;
        const float y = listStart - (k + 1) * rowStep;
        const auto rowRect = R(listX + 6, y, rowW, rowStep - 3);
        const bool hover = rowRect.hit(console02_mouse_x, console02_mouse_y);
        fill(rowRect, chosen || hover ? selected : k % 2 ? stripe : row);
        if (chosen || hover) drawPanelFrame(rowRect, s, chosen ? gold : focus);
        if (chosen) fill(R(listX + 7, y + 5, 3, rowStep - 13), gold);
        portrait(R(listX + 13, y + 4, 32, 32), m,
                 category(itemRow.campaign ? itemRow.campaign->group
                          : mInfo          ? mInfo->group
                                           : nullptr),
                 16 * s);
        const float nameX = listX + 53;
        put(20 + 3 * unsigned(k), testmap01_row(m.utc) ? std::string(m.name) + " [Foundry only]" : std::string(m.name),
            nameX, y + 16, rowW - 51, 22, 18);
        const std::string identity = itemRow.campaign && !strncmp(m.utc, "k1s_", 4)
                                         ? std::string(m.resref) + " / " + itemRow.campaign->origin_label
                                         : m.resref;
        put(21 + 3 * unsigned(k), identity, nameX, y + 1, rowW - 115, 17, 14, muted);
        if (m.level > 0)
            put(22 + 3 * unsigned(k), "Lv " + std::to_string(m.level), listX + rowW - 59, y + 1, 56, 17, 14,
                chosen ? gold : accent, TextAlign::right);
        console02_hits.push_back({rowRect, 80, pos});
    }
    if (scrollable) {
        spawnui02_track = R(listX + listW - 18, listBottom + 6, 12, contentH - 12);
        const float thumbH =
            std::min(spawnui02_track.h, std::max(24 * s, spawnui02_track.h * spawnui_page_rows / count));
        const float fraction = float(console02_scroll) / (count - spawnui_page_rows);
        spawnui02_thumb = {spawnui02_track.x, spawnui02_track.y + (spawnui02_track.h - thumbH) * (1 - fraction),
                           spawnui02_track.w, thumbH};
        fill(spawnui02_track, surface);
        fill(spawnui02_thumb, border);
    }

    if (const auto* preset = spawnui02_testmap01_selected())
        put(91, "Qty " + std::to_string(preset->count), 18, 66, 126, 26, 16, accent);
    else {
        button(l, 90, R(18, 66, 27, 26), "-", 81, -1);
        button(l, 91, R(49, 66, 64, 26), "Qty " + spawnui02_quantity + (spawnui02_quantity_focus ? "|" : ""), 184, 0,
               spawnui02_quantity_focus);
        button(l, 92, R(117, 66, 27, 26), "+", 81, 1);
    }
    button(l, 93, R(152, 66, 119, 26), spawnui02_player ? "Team / Player" : "Team / Enemy", 185, 0, spawnui02_player);
    button(l, 95, R(W - 244, 66, 87, 26), "Undo last", 189, 0);
    button(l, 96, R(W - 151, 66, 133, 26), "Remove my spawns", 189, 1, false, false, true);
    const float actionW = (W - 44) * .5f;
    const std::string firstAction = spawnui02_direct ? "Spawn nearby / Enter" : "Arm NPC / Enter";
    const std::string secondAction = spawnui02_direct ? "Spawn at crosshair" : "Arm for placement";
    button(l, 97, R(18, 28, actionW, 31), firstAction, 183, 1, false,
           meta && why.empty() && (!spawnui02_direct || spawnui02_left > 0));
    button(l, 98, R(26 + actionW, 28, actionW, 31), secondAction, 183, 0, false,
           meta && why.empty() && (!spawnui02_direct || spawnui02_left > 0));
    std::string status = why.empty() ? console02_notice : why;
    if (why.empty() && meta && spawnui02_direct && spawnui02_left <= 0)
        status = spawnui02_capacity == "capacity read pending"
                     ? "Waiting for the current area and creature count."
                     : "No free creature slots. Use Remove my spawns or choose another area.";
    if (status.empty() || status.find("Click a row or press Enter") == 0)
        status = spawnui02_direct ? "Click to spawn / Right-click or arrows to inspect"
                                  : "Click to arm / Right-click or arrows to inspect";
    if (!spawnui02_ai_on) status = "AI off / New spawns held  |  " + status;
    const float limitsW = 211;
    put(99, status, 18, 4, W - 44 - limitsW, 20, 14, muted);
    put(100, spawnui02_capacity, W - 18 - limitsW, 4, limitsW, 20, 14, muted, TextAlign::right);

    if (!spawnui_draw_logged) {
        spawnui_draw_logged = true;
        const bool retail = spawnui02_skin && su02_font_ready;
        log("SPAWNUI02 drawn rows=%d viewport=%.0fx%.0f scale=%.2f skin=%s font=%s file_io_in_draw=0",
            spawnui_page_rows, w, h, s,
            retail           ? "retail"
            : spawnui02_skin ? "fallback"
                             : "disabled",
            retail ? "dialogfont16x16" : "console");
        log("SPAWNPRESENT162 rows=%d body=opaque_retail frame=wc_we", spawnui_page_rows);
    }
}
