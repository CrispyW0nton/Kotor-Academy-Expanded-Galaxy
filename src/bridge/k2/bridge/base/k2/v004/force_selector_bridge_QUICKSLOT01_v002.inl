// Supersedes force_selector_bridge_HUD03_v003.inl (never include both) and the unmerged
// force_selector_bridge_QUICKSLOT01_v001.inl. Needs qs01_cfg (quickslot_bridge_QUICKSLOT01_v002.inl, included right
// before this file). Included after force/input adapters in the bridge's anonymous namespace.
uint32_t hud03_context = 0, hud03_host_epoch = ~0u, hud03_force_epoch = ~0u, hud03_equipment = ~0u;
void hud03_log(const char* text) {
    log("%s", text);
}
void hud03_icon(uint32_t spell, kja_hud03::ResRef& out) {
    if (const auto item = kja_force02::droid_items.get(spell)) {
        memcpy(out.data, item->icon, sizeof(out.data));
        return;
    }
    const auto row = kja_throw::spell_row(spell);
    if (row) memcpy(out.data, reinterpret_cast<const void*>(row + 0x14), sizeof(out.data));
}
uint32_t hud03_strref(kja_input02::Refusal r) {
    switch (r) {
        case kja_input02::Refusal::cost: return 0x96d5;
        case kja_input02::Refusal::forbidden: return 0x96d6;
        case kja_input02::Refusal::required: return 0x96d7;
        case kja_input02::Refusal::range: return 0xa5b6;
        default: return 0;
    }
}
bool hud03_visible() {
    if (forcewheel50::use_radial()) return false;
    if (fpv03_paused())
        return (kja_hud03_native::runtime.enabled || kja_hud03_native::runtime.gl) && !kja_force02::faulted &&
               !kja_force02::wheel.ids.empty() && kja_force02::shown.key == kja_force02::wheel.selected;
    return kja_hud03::visible({kja_hud03_native::runtime.enabled || kja_hud03_native::runtime.gl,
                               control.requested && control.active && output.player_owner == KJA_OWNER_JA,
                               kja_hud02::fresh(), host.foreground, host.paused, host.gui,
                               k2_scripted_scene || kja_script_blocked(&output) != 0,
                               kja_wheel_text::enabled && !kja_force02::wheel.ids.empty(), kja_force02::faulted});
}
bool hud03_snapshot(kja_hud03_native::Frame& f) {
    if (!hud03_visible() || !*reinterpret_cast<const int*>(0xa106dc)) return false;
    auto& power_wheel = kja_force02::wheel;
    auto at = std::find(power_wheel.ids.begin(), power_wheel.ids.end(), power_wheel.selected);
    if (at == power_wheel.ids.end() || *at != power_wheel.selected) return false;
    // Show the entry tick judged against the FTGT01/cone F-cast target (as the GL bar does), not a second inspect of
    // the raw selection. hud03_visible needs kja_wheel_text::enabled, set only after this frame's shown.
    const kja_force02::Entry& entry = kja_force02::shown;
    if (entry.key != power_wheel.selected) return false;
    f.ids = power_wheel.ids.data();
    f.count = int(power_wheel.ids.size());
    f.index = int(at - power_wheel.ids.begin());
    f.epoch = hud03_context;
    f.scroll_serial = kja_force02::hud_scroll_serial;
    f.steps = kja_force02::hud_steps;
    f.scroll_position = kja_force02::hud_scroll_position;
    f.cast_at = kja_force02::hud_cast_at;
    f.cast_spell = kja_force02::hud_cast_spell;
    f.castable = !fpv03_paused() && entry.refusal == kja_input02::Refusal::ok && !kja_force02::busy_ms;
    if (entry.from_item && entry.item.stealth)
        sprintf_s(f.caption, "%.190s  toggle", entry.name);
    else if (entry.from_item) {
        if (entry.item.cost_kind == 7 || entry.item.cost_kind == 13)
            sprintf_s(f.caption, "%.190s  unlimited", entry.name);
        else
            sprintf_s(f.caption, "%.190s  %u uses", entry.name, unsigned(entry.item.uses));
    } else if (entry.hp_cost)
        sprintf_s(f.caption, "%.190s  %d FP + %d HP", entry.name, entry.cost, entry.hp_cost);
    else
        sprintf_s(f.caption, "%.190s  %d FP", entry.name, entry.cost);
    if (md13s1_hud) {
        char original[sizeof(f.caption)]{};
        strcpy_s(original, f.caption);
        sprintf_s(f.caption, "Ability: %.190s", original);
    }
    if (fpv03_paused()) {
        strcpy_s(f.refusal, "Paused - native quickbar available");
        return true;
    }
    auto reason = entry.refusal;
    const auto now = GetTickCount64();
    if (kja_force02::hud_refused_at && now >= kja_force02::hud_refused_at && now - kja_force02::hud_refused_at < 1200)
        reason = kja_force02::hud_refusal;
    if (entry.from_item && reason == kja_input02::Refusal::cost) {
        strcpy_s(f.refusal, "No uses remaining");
        return true;
    }
    const auto ref = hud03_strref(reason);
    if (ref) {
        const auto cl = kja_target02::client();
        if (cl) kja_force02::localized(cl, ref, f.refusal, sizeof(f.refusal));
    } else
        strcpy_s(f.refusal, kja_force02::friendly(reason));
    return true;
}
// The quick-bar GL fallback reads BTN_ACTION0/1 and LBL_MOULDING3 rects (GUI pixels) for its size and row, and the full
// live layout inputs, so it is placed in the same free gap as the native selector.
void qs01_cast_key(char (&out)[8]) { // the resolved INPUT01 Force cast key (default F); no SEH in this helper
    const int k = input01.special("cast");
    strncpy_s(out, kja_input::key_name(k).c_str(), _TRUNCATE);
    if (md13s1_hud && md13s1_pad_live() && md13s1_pad_used && GetTickCount64() - md13s1_pad_used < 4000)
        strcpy_s(out, "LB"); // Force is on LB since patch_v001
}
// kja_hud03_qs::collect + kja_qs01::force_layout, SEH-guarded (this runs exactly when the native path refused or
// faulted). No donor qualification is needed: only rects are read, nothing is cloned.
bool qs01_gl_collect(uintptr_t mi, kja_qs01::ForceLayout& out) { // no SEH here: qs01_gl_layout guards it
    kja_hud03_qs::Collected c{};
    char why[128]{}; // never copied: c.in.blockers points into c
    if (!kja_hud03_qs::collect(mi, c, why, sizeof(why))) return false;
    out = kja_qs01::force_layout(c.in);
    return out.shown;
}
void qs01_gl_layout(uintptr_t mi, kja_qs01::ForceLayout& out) {
    out = {};
    __try {
        qs01_gl_collect(mi, out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = {};
    }
}
void qs01_gl_geometry(uintptr_t mi) {
    auto& g = kja_qs01_gl::geo;
    g = {};
    __try {
        const auto b0 = kja_hud03_native::field<kja_hud03::Rect>(mi + 0x733c, 4),
                   b1 = kja_hud03_native::field<kja_hud03::Rect>(mi + 0x733c + 0x750, 4);
        const auto m = kja_hud03_native::field<kja_hud03::Rect>(mi + 0x1dec, 4);
        if (kja_hud03::valid(b0) && b0.w < 512 && b0.h < 512) {
            g.known = true;
            g.slot_w = float(b0.w);
            g.slot_h = float(b0.h);
            g.pitch = kja_hud03::valid(b1) && b1.x - b0.x >= b0.w && b1.x - b0.x <= 2 * b0.w ? float(b1.x - b0.x) : 0.f;
            if (kja_hud03::valid(m) && m.h >= b0.h && m.h < 2 * b0.h) {
                g.row_top = float(m.y);
                g.row_h = float(m.h);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g = {};
    }
    qs01_gl_layout(mi, g.lay); // Same gap as the native selector (fixed 70.8% only without a layout)
    kja_qs01_gl::key_alpha =
        float(md13s1_hud ? (std::max)(85, qs01_cfg.label_alpha_pct) : qs01_cfg.label_alpha_pct) / 100.f;
}
void hud03_gl(uintptr_t mi, float dt) {
    if (!hud03_visible()) return;
    char md13s1_saved_text[sizeof(kja_wheel_text::text)]{};
    strcpy_s(md13s1_saved_text, kja_wheel_text::text);
    if (md13s1_hud && md13s1_saved_text[0]) sprintf_s(kja_wheel_text::text, "Ability: %.190s", md13s1_saved_text);
    const bool enabled = kja_wheel_text::enabled, castable = kja_wheel_text::castable;
    __try {
        if (fpv03_paused()) {
            kja_wheel_text::enabled = true;
            kja_wheel_text::castable = false;
        }
        if (qs01_cfg.force_style) {
            qs01_gl_geometry(mi);
            kja_qs01_gl::draw(mi, dt);
        } // (key letter set by hud03_overlay)
        else
            kja_wheel_text::draw(mi, dt);
    } __finally {
        strcpy_s(kja_wheel_text::text, md13s1_saved_text);
        kja_wheel_text::enabled = enabled;
        kja_wheel_text::castable = castable;
    }
}

namespace forcewheel50 {
using namespace kja_hud03_native;
struct HudSlot {
    Owned button, icon;
};
std::vector<HudSlot> slots;
std::vector<uint32_t> art_ids;
Owned caption, cost_label;
uintptr_t hud_panel = 0;
uint64_t hud_style = 0;
bool hud_reported = false;

void drop(Owned& control) {
    const auto p = control.p;
    control.p = 0;
    if (!p) return;
    __try {
        reinterpret_cast<void(__thiscall*)(uintptr_t, int)>(field<uintptr_t>(field<uintptr_t>(p, 0), 0))(p, 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        hud_fault = true;
    }
}
void drop_hud() {
    for (auto& s : slots) {
        drop(s.button);
        drop(s.icon);
    }
    slots.clear();
    art_ids.clear();
    drop(caption);
    drop(cost_label);
    hud_panel = 0;
    hud_style = 0;
    hud_reported = false;
}
bool prepare_art(uintptr_t mi) {
    const uintptr_t button = mi + 0x733c, icon = mi + 0x750c, label = mi + 0xa66c;
    if (!kja_hud03_native::qualified(mi, button, false) || !kja_hud03_native::qualified(mi, icon, false) ||
        !kja_hud03_native::qualified(mi, label, true))
        return false;
    auto style = hash_bytes(1469598103934665603ull, button + 4, 16);
    style = hash_bytes(style, icon + 0x98, 12);
    if (hud_panel == mi && hud_style == style && art_ids == entries) return true;
    drop_hud();
    if (hud_fault) return false;
    slots.resize(entries.size());
    art_ids = entries;
    clone(caption, label, true);
    clone(cost_label, label, true);
    for (size_t i = 0; i < slots.size(); ++i) {
        clone(slots[i].button, button, false);
        clone(slots[i].icon, icon, false);
        const auto p = slots[i].icon.p;
        kja_hud03::resolve_icon(entries[i], hud03_icon, [p](const ResRef& r) { bind_icon(p, r); });
    }
    hud_panel = mi;
    hud_style = style;
    return true;
}
void pointer_mark(float cx, float cy, float radius, int width, int height) {
    GLint mode = 0;
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    using ActiveTex = void(APIENTRY*)(GLenum);
    const auto tex = reinterpret_cast<ActiveTex>(wglGetProcAddress("glActiveTextureARB"));
    if (tex)
        for (int i = 3; i >= 0; --i) {
            tex(0x84c0 + i);
            glDisable(GL_TEXTURE_2D);
        }
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, width, height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const float px = cx + x * radius, py = cy - y * radius;
    const auto& p = kja_qs01::palette;
    glColor4f(p.teal[0], p.teal[1], p.teal[2], .9f);
    glLineWidth(2.f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(px - 4, py);
    glVertex2f(px, py - 4);
    glVertex2f(px + 4, py);
    glVertex2f(px, py + 4);
    glEnd();
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(mode);
    glPopAttrib();
}
bool render(uintptr_t mi, float dt) {
    runtime.label_vt = kja_hud::copy_vt(kja_hud::state(), kja_hud::CLS_LABEL);
    if (!prepare_art(mi)) return false;
    Rect screen{};
    api.panel_extent(mi, &screen);
    if (screen.w < 240 || screen.h < 200) return false;
    const int count = int(entries.size());
    const int inner = ring_inner(count), outer = count - inner;
    const float cx = screen.w * .5f, cy = screen.h * .5f, radius = float((std::min)(screen.w, screen.h)) * .36f;
    const float inner_pitch = 2.f * radius * (count <= 12 ? .76f : .47f) * std::sin(pi / float((std::max)(2, inner)));
    const float outer_pitch = outer ? 1.8f * radius * std::sin(pi / float((std::max)(2, outer))) : inner_pitch;
    const int size =
        (std::max)(4, int((std::min)(radius * .40f, (std::min)(inner_pitch, outer_pitch) * .92f))); // Was .27 / .66
    const int icon_size = (std::max)(3, size * 9 / 10);                                             // Was 4/5
    const int label_width = (std::min)(screen.w, int(radius * 2.45f));
    const int label_top = int(cy + radius + size * .62f); // Below the lowest (now larger) button; was cy+radius*1.04
    const int label_h = (std::max)(13, int((std::min)(24.f, (screen.h - label_top) * .45f)));
    kja_force02::Entry details{};
    const uint32_t shown_id = hovered >= 0 ? entries[size_t(hovered)] : active;
    char title[256]{}, cost_text[96]{};
    if (shown_id != ~0u && kja_force02::inspect(shown_id, kja_input02::none, true, details) && details.name[0]) {
        sprintf_s(title, "%.220s%s", details.name, shown_id == active ? "  [Active]" : "");
        if (details.hp_cost)
            sprintf_s(cost_text, "%d FP + %d HP", details.cost, details.hp_cost);
        else
            sprintf_s(cost_text, "%d FP", details.cost);
    }
    bool began = false, pushed = false;
    const float none[3] = {-1, -1, -1};
    __try {
        api.begin();
        began = true;
        pushed = api.push(screen.x, screen.y, screen.w, screen.h, none, 0, 1.f);
        if (pushed) {
            for (int i = 0; i < count; ++i) {
                float sx = 0, sy = 0;
                slot(i, count, sx, sy);
                const int px = int(cx + sx * radius), py = int(cy - sy * radius);
                const bool hot = i == hovered, selected = entries[size_t(i)] == active;
                const auto button = slots[size_t(i)].button.p, icon = slots[size_t(i)].icon.p;
                place(button, {px - size / 2, py - size / 2, size, size});
                enabled(button, hot || selected);
                kja_hud03_native::active(button, selected);
                alpha(button, hot || selected ? 1.f : .72f);
                draw_control(button, dt);
                place(icon, {px - icon_size / 2, py - icon_size / 2, icon_size, icon_size});
                enabled(icon, true);
                kja_hud03_native::active(icon, false);
                alpha(icon, hot ? 1.f : .80f);
                draw_control(icon, dt);
            }
            const int label_left = int(cx) - label_width / 2;
            place(caption.p, {label_left, label_top, label_width, label_h});
            place(cost_label.p, {label_left, label_top + label_h, label_width, label_h});
            set_text(caption.p + 0xf0, title);
            set_text(cost_label.p + 0xf0, cost_text);
            draw_control(caption.p, dt);
            draw_control(cost_label.p, dt);
            pointer_mark(cx, cy, radius, screen.w, screen.h);
        }
    } __finally {
        if (pushed) api.pop();
        if (began) api.end();
    }
    if (pushed && !hud_reported) {
        hud_reported = true;
        log("FORCEWHEEL50 hud native count=%d screen=%dx%d center=%.1f,%.1f", count, screen.w, screen.h, double(cx),
            double(cy));
    }
    return pushed;
}
void draw(uintptr_t mi, float dt) {
    if (!runtime.thread || GetCurrentThreadId() != runtime.thread) return;
    if (!capturing) {
        if (hud_panel) drop_hud();
        return;
    }
    bool ok = false;
    __try {
        ok = render(mi, dt);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    if (!ok) {
        hud_fault = true;
        drop_hud();
        stop("hud_donor_or_draw");
    }
}
}
void hud03_overlay(uintptr_t mi, float dt) {
    forcewheel50::draw(mi, dt);
    if (forcewheel50::use_radial()) return;
    qs01_cast_key(kja_hud03_qs::st.key);
    qs01_cast_key(kja_qs01_gl::key); // also refresh GL-only mode
    // HUD02 has already checked game thread, current ownership and fresh peer.
    if (kja_hud03_native::runtime.gl) {
        hud03_gl(mi, dt);
        return;
    }
    kja_hud03_native::runtime.label_vt = kja_hud::copy_vt(kja_hud::state(), kja_hud::CLS_LABEL);
    if (qs01_cfg.force_style) { // Quick-bar-style native selector; the Force key letter shares the digits' alpha
        qs01_cast_key(kja_hud03_qs::st.key);
        qs01_cast_key(kja_qs01_gl::key);
        kja_hud03_qs::draw(
            mi, dt, float(md13s1_hud ? (std::max)(85, qs01_cfg.label_alpha_pct) : qs01_cfg.label_alpha_pct) / 100.f);
        if (kja_hud03_qs::st.refused || kja_hud03_qs::st.fault) hud03_gl(mi, dt);
        return;
    }
    kja_hud03_native::draw(mi, dt);
    // A refused or faulted native selector falls back to the GL icon bar, never to nothing.
    if (kja_hud03_native::runtime.layout_refused || kja_hud03_native::runtime.fault) hud03_gl(mi, dt);
}
void hud03_lifetime() {
    if (!forcewheel50::capturing && forcewheel50::hud_panel && GetCurrentThreadId() == game_thread)
        forcewheel50::drop_hud();
    auto& r = kja_hud03_native::runtime;
    const bool changed = hud03_host_epoch != combat_stream.state.host_epoch ||
                         hud03_force_epoch != kja_force02::epoch || hud03_equipment != polled_equipment.revision;
    if (changed) {
        hud03_host_epoch = combat_stream.state.host_epoch;
        hud03_force_epoch = kja_force02::epoch;
        hud03_equipment = polled_equipment.revision;
        ++hud03_context;
        kja_force02::hud_cast_at = kja_force02::hud_refused_at = 0;
        kja_hud03_native::hide();
    }
    kja_force_gl_icons::epoch = hud03_context;
    if (changed || !r.gl || !hud03_visible()) kja_force_gl_icons::hide();
    if (r.gl || r.fault || !hud03_visible()) kja_hud03_native::hide();
    if (changed || r.gl || !qs01_cfg.force_style || !hud03_visible()) kja_hud03_qs::hide(); // Same lifetime rules
    if (qs01_cfg.force_style) kja_hud03_native::dispose();
}
