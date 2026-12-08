// Existing guarded DEVCON GL target and software pointer. No new graphics resources.
bool mdcomp13s1_draw(float width, float height) {
    if (console02_tab != mdcomp13s1_game::Tab) return false;
    console02_width = width;
    console02_height = height;
    console02_hits.clear();
    console02_rect({8, 12, width - 16, height - 24}, .015f, .025f, .04f, .98f);
    const float w = std::max(40.f, std::min(540.f, width - 40)), x = (width - w) * .5f, top = height - 50;
    console02_text(0, "Companion orders", x, top, devcon_cfg.font, w);
    const char* labels[] = {"Attack my target", "Regroup / follow", "Hold position", "Resume party AI"};
    for (int n = 0; n < 4; ++n)
        console02_button(unsigned(n + 1), labels[n], {x, top - 70 - float(n) * 54, w, 42}, 6131, n,
                         mdcomp13s1_game::selected == n);
    console02_text(6, "Up/Down + Enter or click | Esc/F6 closes", x, top - 305, std::max(11, devcon_cfg.font - 2), w);
    console02_text(7, "K2 party AI, combat rolls and difficulty remain authoritative.", x, top - 333,
                   std::max(11, devcon_cfg.font - 3), w);
    if (console02_mouse_x >= 0 && console02_mouse_y >= 0) {
        console02_rect({console02_mouse_x - 4, console02_mouse_y - 1, 9, 2}, .8f, .95f, 1);
        console02_rect({console02_mouse_x - 1, console02_mouse_y - 4, 2, 9}, .8f, .95f, 1);
    }
    return true;
}
