void grenade01_draw_rocket_reticle(int w, int h) {
    ordnance243::Aim angle;
    kja_vec3 feet{};
    if (!ordnance_host::sight(angle, nullptr, &feet)) return;
    // Project a point on the current aim line. It works with no native object under the aim and with either camera
    // mode.
    const auto aim = angle.forward();
    const kja_vec3 distant{feet.x + 24.f * aim.x, feet.y + 24.f * aim.y, feet.z + 1.45f + 24.f * aim.z};
    float x = 0.f, y = 0.f;
    if (!grenade01_project(distant, w, h, x, y)) return;
    const float amber[] = {1.f, .84f, .42f};
    kja_int03_hud::gl_text("< + >", {x, float(h) - y}, amber, .94f, w, h);
}

void grenade01_overlay(uintptr_t mi, float dt) {
    if (grenade01_previous) grenade01_previous(mi, dt);
    if (!grenade01_cfg.on || !input02_active || !party01_valid || host.gui || host.scripted_reason) return;
    grenade13n_draw_glows();
    if (!ordnance_host::admitted || !grenade01_gate(kja_script::read())) return;
    int w = 0, h = 0;
    if (!kja_int03_hud::native_gui_size(w, h)) return;
    // The chooser is drawn with the ordinary F6 overlay presentation state.
    if (ordnance_host::keyboard.picker()) return;

    const bool toast = grenade01_cfg.hud && GetTickCount64() < grenade01_toast_until;
    const bool rocket = quick_ordnance::hostedRocket(grenade01_selected);
    const bool retail = grenade01_launcher(grenade01_selected);
    if (grenade01_aiming) {
        if (rocket || (retail && kja_target02::grenade_key.id == KJA_ITEM_NONE)) grenade01_draw_rocket_reticle(w, h);
    }
    if (!toast && !grenade01_aiming) return;
    char line[128]{};
    const auto key = kja_input::key_name(grenade01_cfg.dik);
    const int row = grenade01_index(grenade01_selected);
    if (toast && grenade01_note[0])
        snprintf(line, sizeof(line), "%s", grenade01_note);
    else if (row < 0)
        snprintf(line, sizeof(line), "[%s] %s", key.c_str(), ordnance_host::hint);
    else {
        char amount[24]{};
        grenade01_format_count(grenade01_rows[row], amount);
        if (grenade01_aiming)
            snprintf(line, sizeof(line), "%s   %s   Release %s: %s", grenade01_name(grenade01_selected), amount,
                     key.c_str(),
                     retail   ? "use on target"
                     : rocket ? "fire"
                              : "throw");
        else if (grenade01_selected == quick_ordnance::flame)
            snprintf(line, sizeof(line), "%s   %s   Hold %s: spray", grenade01_name(grenade01_selected), amount,
                     key.c_str());
        else
            snprintf(line, sizeof(line), "[%s] %s   %s", key.c_str(), grenade01_name(grenade01_selected), amount);
    }
    const float color[] = {1.f, toast ? 1.f : .9f, toast ? .4f : .6f};
    (void)color;
    kja_int03_hud::gl_text(line, {float(w) * .41f, float(h) - 150.f * std::clamp(h / 1080.f, .75f, 1.5f)}, color, .9f,
                           w, h);
}
