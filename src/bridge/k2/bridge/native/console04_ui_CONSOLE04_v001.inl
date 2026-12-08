// Called only inside CONSOLE02's existing admitted GL target/state guards. Never touches engine state.
void console04_draw(float width, float height, float top, float line) {
    if (!console04_active()) {
        console02_text(4, "Editor disabled: check CONSOLE04 configuration / qualified native state", 18, height * .5f,
                       16, width - 36);
        return;
    }
    const float left = std::clamp(width * .30f, 184.f, 280.f), right = left + 24, available = width - right - 20;
    const int page = console04_ui_feature / 8, begin = page * 8;
    for (int n = begin; n < std::min(begin + 8, 16); ++n) {
        const auto& f = kja_console04::features[n];
        console02_button(8 + unsigned(n - begin), std::to_string(n + 1) + " " + f.title,
                         {18, top - line * 2.7f - float(n - begin + 1) * (line + 3), left - 18, line}, 7, n,
                         console04_ui_feature == n);
    }
    console02_button(16, "Features 1-8", {18, 105, (left - 26) * .5f, line}, 7, 0, page == 0);
    console02_button(17, "Features 9-16", {22 + (left - 26) * .5f, 105, (left - 26) * .5f, line}, 7, 8, page == 1);
    const auto& feature = kja_console04::features[console04_ui_feature];
    console02_text(18, std::string(feature.title) + " | " + feature.status + " (source only)", right, top - line * 2.6f,
                   devcon_cfg.font, available);
    console02_text(19, feature.reason, right, top - line * 3.6f, std::max(11, devcon_cfg.font - 3), available);
    std::string command, last;
    bool search = false;
    size_t cursor = 0;
    AcquireSRWLockShared(&console04_ui_lock);
    command = console04_ui_command;
    last = console04_ui_last;
    search = console04_ui_search;
    cursor = console04_ui_cursor;
    ReleaseSRWLockShared(&console04_ui_lock);
    if (cursor <= command.size() && !search) command.insert(cursor, "|");
    console02_button(20, (search ? "Command: " : "Command*: ") + command, {right, top - line * 5, available, line + 5},
                     9, 0);
    console02_button(21, (search ? "Search*: " : "Search: ") + console02_filter,
                     {right, top - line * 6.2f, available, line + 3}, 9, 1);
    console02_button(22, "Run / read", {right, top - line * 7.5f, available * .32f, line + 3}, 8, 0);
    console02_button(23, "Help", {right + available * .34f, top - line * 7.5f, available * .30f, line + 3}, 8, 1);
    console02_button(24, "Undo kind", {right + available * .66f, top - line * 7.5f, available * .34f, line + 3}, 8, 2);
    console02_button(25, "Controlled", {right, top - line * 8.8f, available * .32f, line + 3}, 8, 3);
    console02_button(26, "Player PC", {right + available * .34f, top - line * 8.8f, available * .30f, line + 3}, 8, 4);
    console02_button(27, "Who?", {right + available * .66f, top - line * 8.8f, available * .34f, line + 3}, 8, 5);
    const float y = top - line * 10;
    const int visible = std::clamp(int((y - 145) / (line + 3)), 1, 10);
    if (console04_ui_feature == 0) {
        // Rebuild the pure catalog filter only when it changes. No native C2DA call on the draw path.
        static std::string previous = "\xff";
        static std::vector<int> rows;
        if (previous != console02_filter) {
            previous = console02_filter;
            rows.clear();
            for (const auto& row : kja_console04::appearances)
                if (row.label[0] && strcmp(row.label, "****") &&
                    kja_console04::contains(std::to_string(row.id) + " " + row.label, previous))
                    rows.push_back(row.id);
        }
        console02_scroll = std::clamp(console02_scroll, 0, std::max(0, int(rows.size()) - visible));
        for (int n = 0; n < visible && console02_scroll + n < int(rows.size()); ++n) {
            const int id = rows[size_t(console02_scroll + n)];
            const auto& row = kja_console04::appearances[id];
            console02_button(40 + unsigned(n), std::to_string(id) + " " + row.label,
                             {right, y - float(n + 1) * (line + 3), available, line}, 12, id);
        }
    } else {
        std::vector<int> controls;
        for (unsigned n = 0; n < std::size(kja_console04::controls); ++n)
            if (kja_console04::controls[n].feature == console04_ui_feature) controls.push_back(int(n));
        console02_scroll = std::clamp(console02_scroll, 0, std::max(0, int(controls.size()) - visible));
        for (int n = 0; n < visible && console02_scroll + n < int(controls.size()); ++n) {
            const int id = controls[size_t(console02_scroll + n)];
            console02_button(40 + unsigned(n), kja_console04::controls[id].title,
                             {right, y - float(n + 1) * (line + 3), available, line}, 10, id);
        }
    }
    console02_text(101, last.substr(0, 250), right, 123, std::max(11, devcon_cfg.font - 3), available);
    if (last.size() > 250)
        console02_text(102, last.substr(250, 250), right, 101, std::max(11, devcon_cfg.font - 3), available);
    console02_text(
        103,
        "Click a template/appearance, edit the command, then Run. Enter runs; Tab completes. Search filters appearance rows.",
        18, 77, std::max(11, devcon_cfg.font - 3), width - 36);
    console02_text(
        104,
        "Help lists command fields. Append confirm to the first requested repeat when the result says there is no undo.",
        18, 55, std::max(11, devcon_cfg.font - 3), width - 36);
}
