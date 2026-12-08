// F6 supplies the overlay capture and its admitted OpenGL target. This pane reads the game-thread snapshot and never
// updates the game from draw or input.
#include "levelpick_icons_v001.inl"

namespace featui01 {
// ftchrgen/pwrlvlup use a blue edge in K1. The PC _p resources use teal frames and a muted cream selection highlight in
// K2.
inline void panel_text(unsigned slot, const std::string& value, float x, float y, int px, float width) {
    su162::label(slot, value, {x, y - float(px), width, float(px * 2)}, float(px));
}

inline void panel(const kja_console02::Rect& r, bool selected = false) {
#ifdef KJA_LEVELPICK_K1
    console02_rect(r, .04f, selected ? .35f : .23f, selected ? .58f : .38f);
    console02_rect({r.x + 1, r.y + 1, r.w - 2, r.h - 2}, .015f, selected ? .17f : .055f, selected ? .30f : .12f);
#else
    console02_rect(r, selected ? .80f : .051f, selected ? .80f : .349f, selected ? .698f : .271f);
    console02_rect({r.x + 1, r.y + 1, r.w - 2, r.h - 2}, selected ? .19f : .027f, selected ? .25f : .092f,
                   selected ? .18f : .070f);
#endif
}

inline void control(unsigned label, const std::string& title, const kja_console02::Rect& rect, HitAction action,
                    bool focused = false, bool enabled = true, int id = -1, const char* icon = nullptr) {
    if (enabled) {
        panel(rect, focused);
        pane.hits.push_back({rect, action, id});
    } else {
        console02_rect(rect, .07f, .09f, .1f);
    }
    const float inset = icon ? rect.h + 7 : 8.f;
    if (icon && !draw_icon(icon, rect.x + 4, rect.y + 3, rect.h - 6))
        console02_rect({rect.x + 4, rect.y + 3, rect.h - 6, rect.h - 6}, .10f, .13f, .14f);
    panel_text(label, title, rect.x + inset, rect.y + rect.h * .5f, std::clamp(devcon_cfg.font - 2, 12, 20),
               rect.w - inset - 8);
}

inline std::vector<std::string> wrap(std::string text, size_t columns) {
    std::vector<std::string> lines;
    size_t head = 0;
    while (head < text.size()) {
        const auto newline = text.find_first_of("\r\n", head);
        const size_t paragraph_end = std::min(newline, text.size());
        if (paragraph_end == head) lines.emplace_back();
        while (head < paragraph_end) {
            size_t end = std::min(head + columns, paragraph_end);
            if (end < paragraph_end) {
                const auto last_space = text.rfind(' ', end);
                if (last_space != std::string::npos && last_space > head) end = last_space;
            }
            lines.emplace_back(text.substr(head, end - head));
            head = end;
            while (head < paragraph_end && text[head] == ' ') ++head;
        }
        if (head == text.size()) break;
        if (text[head] == '\r' && head + 1 < text.size() && text[head + 1] == '\n') ++head;
        ++head;
    }
    return lines;
}

inline void detail(float x, float y, float width, float line, int font) {
    const kja_console02::Rect bounds{x, 105, width, y - 105};
    panel(bounds);
    pane.hits.push_back({bounds, HitAction::detail, -1});
    pane.detail_limit = 0;
    if (pane.highlighted < 0) return;
    const auto id = static_cast<uint16_t>(pane.highlighted);
    const auto& row = pane.rows[id];
    const auto maximum_columns = static_cast<size_t>(std::clamp(int((width - 20) / (font * .64f)), 20, 100));
    const auto title = row.name + "  #" + std::to_string(id);
    const bool art = draw_icon(row.rule.icon, x + 8, y - line * 1.05f, line - 4);
    const float title_inset = art ? line + 10 : 10;
    panel_text(54, title, x + title_inset, y - line * .56f, font + 2, width - title_inset - 10);

    const auto why = display_requirement(id);
    const bool staged = contains(pane.selected, id);
    const auto status = why.empty() ? (staged ? "Selected" : "Available") : (staged ? "Selected. " + why : why);
    auto context = status;
    if (pane.powers && row.rule.power_slot >= 0 && !row.owned)
        context += "\nClass: " + class_line(row.rule.power_slot) +
                   "; minimum character level: " + std::to_string(row.rule.power_level) + ".";
    const auto lines = wrap(context + "\n\n" + row.description, maximum_columns);
    const int visible = std::clamp(int((y - bounds.y) / line) - 3, 1, 30);
    pane.detail_limit = std::max(0, static_cast<int>(lines.size()) - visible);
    pane.detail_scroll = std::clamp(pane.detail_scroll, 0, pane.detail_limit);
    for (int n = 0; n < visible && (n + pane.detail_scroll) < static_cast<int>(lines.size()); ++n) {
        panel_text(56 + unsigned(n), lines[pane.detail_scroll + n], x + 10, y - line * (1.7f + n), font, width - 20);
    }
    if (pane.detail_limit) {
        const auto page = std::to_string(pane.detail_scroll + 1) + "/" + std::to_string(pane.detail_limit + 1);
        panel_text(87, "Description  " + page, x + 10, 118, font - 1, width - 20);
    }
}

inline bool draw(float width, float height) {
    if (!active()) return false;
    Guard lock;
    if (!active()) return false;
    struct MatrixScope {
        GLint mode;
        explicit MatrixScope(float scale) {
            glGetIntegerv(GL_MATRIX_MODE, &mode);
            glMatrixMode(GL_MODELVIEW);
            glPushMatrix();
            GLdouble m[16];
            glGetDoublev(GL_MODELVIEW_MATRIX, m);
            // Postmultiply by diag(scale,scale,1,1), in OpenGL column-major order.
            for (int i = 0; i < 8; ++i) m[i] *= scale;
            glLoadMatrixd(m);
        }
        ~MatrixScope() {
            glMatrixMode(GL_MODELVIEW);
            glPopMatrix();
            glMatrixMode(mode);
        }
    };
    const float scale = std::clamp(height / 900.f, 1.f, 2.4f);
    MatrixScope logical_pixels(scale);
    width /= scale;
    height /= scale;
    pane.width = width;
    pane.height = height;
    pane.hits.clear();
    prepare_icons();
    const int font = std::clamp(devcon_cfg.font - 2, 13, 19);
    const float line = float(font + 8);
    console02_rect({8, 12, width - 16, height - 24}, .017f, .029f, .04f, .98f);
    if (width < 640 || height < 480) {
        panel_text(4, "The picker requires 640 x 480. F6 closes the console.", 18, height * .5f, font, width - 36);
        return true;
    }

    const float split = width * .50f;
    const float left_width = split - 26;
    const float right_width = width - split - 28;
    const float top = height - 119;
    panel_text(4, pane.powers ? "Choose Force powers" : "Choose feats", 22, height - 38, font + 7, split - 44);
    std::string actor = pane.actor_name + "  |  Level " + std::to_string(pane.actor.level);
    for (int slot = 0; slot < pane.actor.class_count; ++slot) actor += "  |  " + class_line(slot);
    panel_text(5, actor, split + 8, height - 38, font, right_width);
    control(6, "Search: " + pane.search + (pane.focus == Focus::search ? "|" : ""), {20, height - 89, left_width, line},
            HitAction::search, pane.focus == Focus::search);
    const float half = (right_width - 6) * .5f;
    control(115, "Character: " + pane.actor_name, {split + 8, height - 89, half, line}, HitAction::character);
    control(116, std::string("Group: ") + group_name(), {split + 14 + half, height - 89, half, line}, HitAction::group);
    const bool selected = pane.ready && pane.highlighted >= 0 && console04_developer() && !pane.apply_requested;
    control(117, "Add", {width - 448, 53, 98, line}, HitAction::add, false,
            selected && !pane.rows[pane.highlighted].owned);
    control(118, "Remove", {width - 342, 53, 100, line}, HitAction::remove, false,
            selected && pane.rows[pane.highlighted].owned);
    if (!pane.ready) {
        panel_text(10, "Reading choices...", 24, top - line, font, left_width - 8);
        pane.visible = 1;
    } else {
        const float row_height = line + 3;
        pane.visible = std::clamp(int((top - 108) / row_height), 1, 24);
        keep_visible();
        if (pane.filtered.empty()) panel_text(10, "No matching choices.", 24, top - line, font, left_width - 8);
        for (int n = 0; n < pane.visible && (pane.scroll + n) < static_cast<int>(pane.filtered.size()); ++n) {
            const auto id = static_cast<uint16_t>(pane.filtered[pane.scroll + n]);
            const auto& row = pane.rows[id];
            const bool staged = contains(pane.selected, id);
            const bool available = !row.owned && display_requirement(id).empty();
            const float y = top - (n + 1) * row_height;
            constexpr float pick_width = 36;
            control(10 + unsigned(n),
                    row.name + (row.owned    ? "  [Learned]"
                                : !available ? "  [Locked]"
                                             : ""),
                    {20, y, left_width - pick_width - 3, line}, HitAction::row, pane.highlighted == id, true, id,
                    row.rule.icon);
            const bool can_toggle = pane.writable && !pane.apply_requested && (available || staged);
            const auto index = std::find(pane.selected.begin(), pane.selected.end(), id);
            control(90 + unsigned(n),
                    staged      ? std::to_string(index - pane.selected.begin() + 1)
                    : available ? "+"
                                : "-",
                    {20 + left_width - pick_width, y, pick_width, line}, HitAction::pick, staged, can_toggle, id);
        }
        detail(split + 8, top, right_width, line, font);
    }

    const bool can_apply = pane.ready && pane.writable && !pane.selected.empty() && !pane.apply_requested;
    control(121, pane.apply_requested ? "Checking..." : "Apply", {width - 234, 53, 102, line}, HitAction::apply,
            pane.focus == Focus::apply, can_apply);
    control(122, "Cancel", {width - 124, 53, 104, line}, HitAction::cancel, pane.focus == Focus::cancel);
    const auto note =
        pane.message.empty() ? (pane.writable ? "Save normally after applying." : pane.write_refusal) : pane.message;
    const auto note_columns = static_cast<size_t>(std::clamp(int((width - 472) / (font * .64f)), 24, 100));
    const auto notice = wrap(note, note_columns);
    for (size_t n = 0; n < std::min<size_t>(notice.size(), 2); ++n)
        panel_text(123 + unsigned(n), notice[n], 22, 73 - n * 18.f, font - 1, width - 472);
    panel_text(
        126,
        "T character | G group | Insert add / Delete remove (developer) | Space stage | Ctrl+Enter apply | Esc back | F6 close",
        22, 29, font - 1, width - 44);
    return true;
}

inline void move_highlight(int step) {
    if (pane.filtered.empty()) return;
    const auto found = std::find(pane.filtered.begin(), pane.filtered.end(), pane.highlighted);
    const int index = found == pane.filtered.end() ? 0 : static_cast<int>(found - pane.filtered.begin());
    highlight(pane.filtered[std::clamp(index + step, 0, static_cast<int>(pane.filtered.size()) - 1)]);
    keep_visible();
    pane.hits.clear();
}

inline bool mouse_point(UINT message, LPARAM lp, float& x, float& y) {
    const auto win = static_cast<HWND>(InterlockedCompareExchangePointer(&game_window, nullptr, nullptr));
    RECT rect{};
    if (!win || !GetClientRect(win, &rect) || rect.right <= 0 || rect.bottom <= 0 || pane.width <= 0 ||
        pane.height <= 0)
        return false;
    POINT point{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
    if (message == WM_MOUSEWHEEL && !ScreenToClient(win, &point)) return false;
    x = float(point.x) * pane.width / rect.right;
    y = pane.height - float(point.y) * pane.height / rect.bottom;
    return true;
}

inline void click(float x, float y) {
    for (const auto& hit : pane.hits) {
        if (!hit.bounds.hit(x, y)) continue;
        switch (hit.action) {
            case HitAction::character: pane.next_character = true; return;
            case HitAction::group:
                pane.group = (pane.group + 1) % group_count();
                refilter();
                return;
            case HitAction::add:
            case HitAction::remove:
                if (pane.edit_row < 0) {
                    pane.edit_row = pane.highlighted;
                    pane.add_row = hit.action == HitAction::add;
                }
                return;
            case HitAction::search: pane.focus = Focus::search; return;
            case HitAction::row:
                pane.focus = Focus::list;
                highlight(hit.row);
                return;
            case HitAction::pick:
                pane.focus = Focus::list;
                highlight(hit.row);
                toggle_selected(static_cast<uint16_t>(hit.row));
                return;
            case HitAction::detail: pane.focus = Focus::detail; return;
            case HitAction::apply:
                pane.focus = Focus::apply;
                request_apply();
                return;
            case HitAction::cancel: close_locked("cancel_button"); return;
        }
    }
}

inline bool message(UINT m, WPARAM wp, LPARAM lp) {
    if (!active()) return false;
    Guard lock;
    if (!active()) return false;
    if (m == WM_LBUTTONDOWN || m == WM_MOUSEWHEEL) {
        float x = 0, y = 0;
        if (!mouse_point(m, lp, x, y)) return true;
        if (m == WM_LBUTTONDOWN) {
            click(x, y);
        } else {
            const int step = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1;
            for (const auto& hit : pane.hits) {
                if (hit.action == HitAction::detail && hit.bounds.hit(x, y)) {
                    pane.detail_scroll = std::clamp(pane.detail_scroll + step, 0, pane.detail_limit);
                    return true;
                }
            }
            move_highlight(step);
        }
        return true;
    }
    if (m == WM_CHAR || m == WM_SYSCHAR) {
        if (pane.focus == Focus::search && wp >= 32 && wp < 256 && pane.search.size() < 80) {
            pane.search += char(wp);
            refilter();
        }
        return true;
    }
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
        const bool repeated = (lp & (1L << 30)) != 0;
        if (wp == VK_ESCAPE)
            close_locked("escape");
        else if (!repeated && pane.focus != Focus::search && wp == 'T')
            pane.next_character = true;
        else if (!repeated && pane.focus != Focus::search && wp == 'G') {
            pane.group = (pane.group + 1) % group_count();
            refilter();
        } else if (!repeated && pane.focus != Focus::search && (wp == VK_INSERT || wp == VK_DELETE) && pane.ready &&
                   pane.edit_row < 0) {
            pane.edit_row = pane.highlighted;
            pane.add_row = wp == VK_INSERT;
        } else if (wp == VK_TAB) {
            const int direction = (GetKeyState(VK_SHIFT) & 0x8000) ? -1 : 1;
            pane.focus = static_cast<Focus>((static_cast<int>(pane.focus) + direction + 5) % 5);
        } else if (wp == VK_BACK && pane.focus == Focus::search && !pane.search.empty()) {
            pane.search.pop_back();
            refilter();
        } else if (wp == VK_RETURN && !repeated && ((GetKeyState(VK_CONTROL) & 0x8000) || pane.focus == Focus::apply)) {
            request_apply();
        } else if (wp == VK_RETURN && !repeated && pane.focus == Focus::cancel) {
            close_locked("cancel_key");
        } else if (wp == VK_RETURN && !repeated && pane.focus == Focus::search) {
            pane.focus = Focus::list;
        } else if ((wp == VK_SPACE || wp == VK_RETURN) && !repeated && pane.focus == Focus::list &&
                   pane.highlighted >= 0) {
            toggle_selected(static_cast<uint16_t>(pane.highlighted));
        } else if (wp == VK_DOWN || wp == VK_UP || wp == VK_PRIOR || wp == VK_NEXT || wp == VK_HOME || wp == VK_END) {
            const bool back = wp == VK_UP || wp == VK_PRIOR || wp == VK_HOME;
            if (pane.focus == Focus::detail) {
                const int distance = wp == VK_HOME || wp == VK_END     ? pane.detail_limit
                                     : wp == VK_PRIOR || wp == VK_NEXT ? 6
                                                                       : 1;
                pane.detail_scroll =
                    std::clamp(pane.detail_scroll + (back ? -distance : distance), 0, pane.detail_limit);
            } else if (pane.focus == Focus::list || pane.focus == Focus::search) {
                pane.focus = Focus::list;
                const int distance = wp == VK_HOME || wp == VK_END     ? int(pane.filtered.size())
                                     : wp == VK_PRIOR || wp == VK_NEXT ? pane.visible
                                                                       : 1;
                move_highlight(back ? -distance : distance);
            }
        }
        return true;
    }
    return (m >= WM_KEYFIRST && m <= WM_KEYLAST) || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || m == WM_INPUT;
}
} // namespace featui01
