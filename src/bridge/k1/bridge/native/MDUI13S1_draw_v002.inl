// Called only under the existing DEVCON GL state guard, after its tab toolbar. Reuses the console font/cache, K2-style
// teal/olive palette and existing mouse hit list.
bool md13s1_draw(float width, float height, float top, float line) {
    if (console02_tab != 5 && console02_tab != 6) return false;
    if ((console02_tab == 5 && !md13s1_guide) || (console02_tab == 6 && !md13s1_emotes)) {
        console02_changed_tab(0);
        return false;
    }
    if (width < 640 || height < 480) {
        console02_text(8, "Guide needs 640 x 480; Esc returns to console", 18, height * .5f, 14, width - 36);
        return true;
    }
    const float left = 18, bodytop = top - line * 2.3f;
    if (console02_tab == 5) {
        std::vector<std::string> lines;
        const int chars =
            (std::max)(40, (std::min)(110, int((width - 44) / float((std::max)(12, devcon_cfg.font - 1)) / .58f)));
        for (auto s : md13s1_guide_lines()) {
            while (s.size() > size_t(chars)) {
                auto pos = s.rfind(' ', size_t(chars));
                if (pos == std::string::npos || pos == 0) pos = size_t(chars);
                lines.push_back(s.substr(0, pos));
                s.erase(0, pos);
                while (!s.empty() && s.front() == ' ') s.erase(s.begin());
            }
            lines.push_back(s);
            lines.emplace_back("");
        }
        const int visible = (std::max)(1, int((bodytop - 85) / line));
        console02_scroll = std::clamp(console02_scroll, 0, (std::max)(0, int(lines.size()) - visible));
        for (int n = 0; n < visible && console02_scroll + n < int(lines.size()); ++n)
            console02_text(12 + unsigned(n), lines[size_t(console02_scroll + n)], left, bodytop - float(n) * line,
                           (std::max)(12, devcon_cfg.font - 1), width - 40);
        console02_text(114, "Combat Guide | Wheel / PgUp / PgDn scroll | Esc: Console | F6: close", left, 36,
                       (std::max)(11, devcon_cfg.font - 3), width - 36);
    } else {
        console02_text(12, "K2 EMOTES - close F6 after choosing", left, bodytop, devcon_cfg.font, width - 36);
        console02_text(13, "Third person, grounded, still, out of combat. Any combat or player action cancels.", left,
                       bodytop - line * 1.4f, (std::max)(12, devcon_cfg.font - 2), width - 36);
        const float gap = line * 1.8f, button_h = line * 1.4f, button_top = bodytop - line * 2.6f;
        const int rows = std::clamp(int((button_top - 105) / gap), 1, 4);
        console02_scroll = std::clamp(console02_scroll, 0, 4 - rows);
        for (int row = 0; row < rows; ++row) {
            const int i = console02_scroll + row;
            console02_button(20 + unsigned(row), i < 3 ? kja_mdui13s1::emotes[i].title : "Cancel emote",
                             {left, button_top - float(row) * gap - button_h, width - 36, button_h}, 70,
                             i < 3 ? i : -1);
        }
        console02_text(114, "Emotes | Wheel / PgUp / PgDn scroll | F6: close", left, 36,
                       (std::max)(11, devcon_cfg.font - 3), width - 36);
        if (!console02_notice.empty())
            console02_text(115, console02_notice, left, 70, (std::max)(11, devcon_cfg.font - 2), width - 36);
    }
    if (console02_mouse_x >= 0 && console02_mouse_y >= 0) {
        console02_rect({console02_mouse_x - 4, console02_mouse_y - 1, 9, 2}, .18f, .84f, .78f);
        console02_rect({console02_mouse_x - 1, console02_mouse_y - 4, 2, 9}, .18f, .84f, .78f);
    }
    return true;
}
