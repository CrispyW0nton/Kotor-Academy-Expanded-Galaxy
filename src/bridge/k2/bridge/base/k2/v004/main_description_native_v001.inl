// Included inside kja_chargen5. Reuses the unused text member of LBL_BAR1: no heap controls, constructor/dtor hooks, or
// control-list changes. Main constructor 00904A80 binds NAME +1C4, CLASS +30C, STATSBACK +2314, BAR1 +297C; scene view
// +2AC4. Native excerpts and EXE bytes are pinned.
struct MainDescriptionState {
    uintptr_t panel = 0, creature = 0;
    int row = -1;
    Rect bar{}, name{}, klass{}, view{}, top{}, last_bar{};
};
inline MainDescriptionState main_descriptions[4]{};
inline kja_ccui02::Rect ccui_rect(Rect r) {
    return {r.x, r.y, r.w, r.h};
}
inline Rect native_rect(kja_ccui02::Rect r) {
    return {r.x, r.y, r.w, r.h};
}
inline void main_description_impl(uintptr_t p) {
    if (!on_thread()) return;
    for (unsigned off : {0x1c4u, 0x30cu, 0x2314u, 0x297cu, 0x2ac4u})
        if (!member(p, p + off)) return;
    const auto cc = at<uintptr_t>(p, 0x68), st = cc ? at<uintptr_t>(cc, 0x310) : 0;
    if (!st) return;
    const int row = at<uint16_t>(st, 0x94);
    const auto* recipe = recipes.by_row(row);
    const std::string key = recipe ? recipes.axes[species].keys[recipe->choice[species]] : "human";
    const std::string label = recipe ? recipes.value_name(species, recipe->choice[species]) : "Human";
    MainDescriptionState* state = nullptr;
    for (auto& s : main_descriptions)
        if (s.panel == p) {
            state = &s;
            break;
        }
    if (!state)
        for (auto& s : main_descriptions)
            if (!s.panel) {
                state = &s;
                break;
            }
    if (!state) state = &main_descriptions[0];
    const Rect current = rect_of(p + 0x297c);
    if (state->panel != p || state->creature != cc || memcmp(&current, &state->last_bar, sizeof(Rect))) {
        *state = {};
        state->panel = p;
        state->creature = cc;
        state->row = -1;
        state->bar = current;
        state->name = rect_of(p + 0x1c4);
        state->klass = rect_of(p + 0x30c);
        state->view = rect_of(p + 0x2ac4);
        state->top = rect_of(p + 0x1b64);
        state->last_bar = current;
    }
    if (state->row == row) return;
    const auto stats = ccui_rect(rect_of(p + 0x2314));
    auto plan = kja_ccui02::layout(ccui_rect(state->bar), ccui_rect(state->name), ccui_rect(state->klass), stats,
                                   ccui_rect(state->view), 16);
    if (!plan.valid) return;
    const std::string text = kja_ccui02::description(key, label, recipe && recipe->combined_body());
    const auto object = p + 0x297c + 0xd8, params = p + 0x297c + control::label_text;
    // Native compact dialog font on the narrow retail panel preserves a useful model preview. Names/classes retain
    // their original font and reserved rows.
    const char compact_font[16] = "dialogfont10x10", normal_font[16] = "dialogfont16x16";
    reinterpret_cast<void(__thiscall*)(uintptr_t, const char*)>(va(0x416cc0))(params, plan.text.w < 320 ? compact_font
                                                                                                        : normal_font);
    reinterpret_cast<void(__thiscall*)(uintptr_t, unsigned)>(va(0x416fa0))(params, 9); // native left/top, wrapping
    Rect extent = native_rect(plan.text);
    reinterpret_cast<void(__thiscall*)(uintptr_t, const Rect*)>(va(0x417780))(object, &extent);
    set_text(params, text.c_str());
    const int height = reinterpret_cast<int(__thiscall*)(uintptr_t)>(va(0x417840))(object);
    plan = kja_ccui02::layout(ccui_rect(state->bar), ccui_rect(state->name), ccui_rect(state->klass), stats,
                              ccui_rect(state->view), height);
    if (!plan.valid) {
        set_text(params, "");
        notef("CCUI02 main_description layout_refused row=%d height=%d", row, height);
        return;
    }
    place(p + 0x297c, native_rect(plan.box));
    place(p + 0x1c4, native_rect(plan.name));
    place(p + 0x30c, native_rect(plan.klass));
    place(p + 0x2ac4, native_rect(plan.view));
    if (member(p, p + 0x1b64)) {
        Rect top = state->top;
        top.y = plan.view.y - 4;
        place(p + 0x1b64, top);
    }
    extent = native_rect(plan.text);
    reinterpret_cast<void(__thiscall*)(uintptr_t, const Rect*)>(va(0x417780))(object, &extent);
    state->row = row;
    state->last_bar = native_rect(plan.box);
    notef("CCUI02 main_description row=%d species=%s rect=%d,%d,%d,%d native_font=1", row, key.c_str(), extent.x,
          extent.y, extent.w, extent.h);
}
inline void main_description_safe(uintptr_t p) {
    __try {
        main_description_impl(p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        note("CCUI02 main_description native read refused");
    }
}
