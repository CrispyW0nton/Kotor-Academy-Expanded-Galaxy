namespace item363 {
inline void button(int label, const std::string& title, kja_console02::Rect r, int action, int arg = 0,
                   bool marked = false) {
    su162::fill(r, marked ? su162::selected : su162::surface);
    su162::drawPanelFrame(r, 1, marked ? su162::gold : su162::border);
    su162::label(label, title, {r.x + 8, r.y, r.w - 16, r.h}, std::clamp(r.h * .54f, 13.f, 28.f));
    console02_hits.push_back({r, action, arg});
}
inline void draw(float w, float h, float top, float line) {
    filter();
    float x = 24, s = std::clamp(h / 900.f, 1.f, 2.4f), lh = 34 * s, gap = 5 * s, detail = w * .59f,
          body = top - 3.5f * line;
    button(8, "Group: " + category, {x, body - lh, w * .26f, lh}, 3631);
    button(9, descending ? "Name Z-A" : "Name A-Z", {x + w * .26f + gap, body - lh, w * .15f, lh}, 3632);
    button(10, "Favourite", {x + w * .41f + 2 * gap, body - lh, w * .13f, lh}, 3633, 0,
           favourites.count(selected) != 0);
    body -= lh + 2 * gap;
    page_rows = std::clamp(int((body - 110 * s) / (lh + gap)), 1, 24);
    console02_scroll = std::clamp(console02_scroll, 0, std::max(0, int(matches.size()) - page_rows));
    for (int n = 0; n < page_rows && console02_scroll + n < int(matches.size()); ++n) {
        int id = matches[console02_scroll + n];
        auto& r = index->rows[id];
        button(24 + n, r.name + (r.plot ? "  [Quest]" : ""), {x, body - (n + 1) * (lh + gap), detail - x - gap, lh},
               3634, id, r.ref == selected);
    }
    float dw = w - detail - x;
    if (auto* r = find(selected)) {
        su162::label(51, r->name, {detail, body - lh, dw, lh}, 24 * s);
        su162::label(52, r->ref + "  /  " + r->group, {detail, body - 2 * lh, dw, lh}, 16 * s);
        su162::label(53, r->stat, {detail, body - 3 * lh, dw, lh}, 16 * s);
        su162::label(54, r->plot ? "Quest item - confirmation required" : "Stack limit " + std::to_string(r->stack),
                     {detail, body - 4 * lh, dw, lh}, 16 * s);
        auto icon = std::find_if(console02_items.begin(), console02_items.end(),
                                 [&](const auto& old) { return old.resref == r->ref; });
        if (icon != console02_items.end() && !icon->icon.empty()) {
            if (auto* t = su02_texture(128 + icon->page * 1024 + icon->cell); t && t->texture)
                su02_quad(t->texture, {detail, body - 7 * lh, 2.5f * lh, 2.5f * lh}, 0, 0, 1, 1, 1, 1, 1);
        }
        button(55, "Quantity: " + quantity + (quantity_focus ? " |" : ""), {detail, body - 8.4f * lh, dw, lh}, 3635, 0,
               quantity_focus);
        button(56, "Add to inventory", {detail, body - 9.65f * lh, dw, lh}, 3636);
        button(57, "Add and equip", {detail, body - 10.9f * lh, dw, lh}, 3637);
    }
    std::string summary = !index                  ? "Indexing this area..."
                          : !index->error.empty() ? index->error
                                                  : std::to_string(matches.size()) + " items";
    su162::label(59, summary, {x, 82 * s, w * .4f, lh}, 15 * s);
    button(60, "Previous", {detail, 82 * s, dw * .48f, lh}, 3638, -1);
    button(61, "Next", {detail + dw * .5f, 82 * s, dw * .48f, lh}, 3638, 1);
}
}
