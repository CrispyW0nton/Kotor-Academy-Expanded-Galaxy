// No new native hook, no UI resource replacement; the text is drawn by the bridge (kja_hud02 overlay chain, own label
// cache).
//  - One line at the top centre shows it for 4.5 s. Reason: K2's floating text over a hostile beast never reached the
//    player (faction broadcast), and over the player it sits above the first-person camera. Logs: "TAME13N watch
//    armed...", "TAME13N tame result...", "TAME13N watch expired..." (kja_tame_native).
//  - [kja] cast_busy_hold_ms (default 1000, 0..2000, 0 = off): kja_force02 holds a busy-refused F press
//    (force_DROIDWHEEL01_v001.h).
//    on expiry this file shows "Busy". Logs: "TAME13N busy hold armed|fired|dropped|cancelled|expired...".
std::vector<uint32_t> tame13n_spells{182, 184};
kja_int03_hud::Overlay tame13n_previous = nullptr;
kja_wheel_text::Label
    tame13n_label; // own cache: kja_int03_hud::gl_text's shared label would rebuild every frame next to RMODE02's
char tame13n_line[200]{};
float tame13n_rgb[3]{1.f, .45f, .2f};
uint64_t tame13n_until = 0, tame13n_busy_seen = 0;
uint32_t tame13n_seq = 0;
// Same drawing as kja_int03_hud::gl_text (dark plate, 1 px frame in the line colour), with tame13n_label.
void tame13n_text(const char* s, kja_int03_hud::Point gui, const float* rgb, int gui_w, int gui_h) {
    const HGLRC ctx = wglGetCurrentContext();
    if (!ctx || !s || !s[0]) return;
    GLint viewport[4]{}, mode = 0;
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (viewport[2] < 320 || viewport[3] < 240) return;
    const kja_int03_hud::Point p = kja_int03_hud::to_gl(gui, gui_w, gui_h, viewport[2], viewport[3]);
    const float sc = std::clamp(viewport[3] / 1080.f, .75f, 1.5f);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    using ActiveTex = void(APIENTRY*)(GLenum);
    static ActiveTex active = reinterpret_cast<ActiveTex>(wglGetProcAddress("glActiveTextureARB"));
    if (active) {
        for (GLenum u = 3; u >= 1; --u) {
            active(0x84C0 + u);
            glDisable(GL_TEXTURE_2D);
        }
        active(0x84C0);
    }
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, viewport[2], 0, viewport[3], -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    const int px = int(19 * sc);
    if (kja_wheel_text::make(tame13n_label, s, px, ctx)) {
        const float hw = tame13n_label.w * .5f + 12 * sc, hh = tame13n_label.h * .5f + 5 * sc;
        glColor4f(.02f, .07f, .08f, .75f);
        kja_wheel_text::rect(p.x - hw, p.y - hh, p.x + hw, p.y + hh, true);
        glLineWidth(1.f);
        glColor4f(rgb[0], rgb[1], rgb[2], .85f);
        kja_wheel_text::rect(p.x - hw, p.y - hh, p.x + hw, p.y + hh, false);
        kja_wheel_text::say(tame13n_label, s, px, ctx, p.x, p.y, rgb[0], rgb[1], rgb[2], 1.f);
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(mode);
    glPopClientAttrib();
    glPopAttrib();
}
void tame13n_overlay(uintptr_t mi, float dt) {
    if (tame13n_previous) tame13n_previous(mi, dt);
    if (!tame13n_until || GetTickCount64() >= tame13n_until || !tame13n_line[0]) return;
    if (!input02_active || host.gui || host.paused || host.scripted_reason) return;
    int w = 0, h = 0;
    if (!kja_int03_hud::native_gui_size(w, h)) return;
    // Top centre, under K2's target panel and above the crosshair / heat arc.
    tame13n_text(tame13n_line,
                 kja_int03_hud::Point{float(w) * .5f, kja_int03_hud::notice_y(kja_int03_hud::notice_line(), h)},
                 tame13n_rgb, w, h);
}
void tame13n_configure(const wchar_t* ini) {
    namespace t = kja_tame_native::t13n;
    t::feedback = GetPrivateProfileIntW(L"kja", L"beast_tame_feedback", 1, ini) != 0;
    t::weardown = GetPrivateProfileIntW(L"kja", L"beast_tame_weardown", 1, ini) != 0;
    kja_force02::cast_hold_ms =
        uint32_t(std::clamp(int(GetPrivateProfileIntW(L"kja", L"cast_busy_hold_ms", 1000, ini)), 0, 2000));
    wchar_t text[96]{};
    GetPrivateProfileStringW(L"kja", L"beast_tame_spells", L"182,184", text, 96, ini);
    tame13n_spells.clear();
    for (const wchar_t* p = text; *p;) {
        while (*p && (*p < L'0' || *p > L'9')) ++p;
        if (!*p) break;
        unsigned v = 0;
        while (*p >= L'0' && *p <= L'9') {
            if (v < 100000) v = v * 10 + unsigned(*p - L'0');
            ++p;
        }
        if (v < 0xFFFu && tame13n_spells.size() < 8) tame13n_spells.push_back(v);
    }
    if (t::feedback || kja_force02::cast_hold_ms) {
        tame13n_previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = tame13n_overlay;
    }
    std::string list;
    for (const auto s : tame13n_spells) {
        if (!list.empty()) list += ',';
        list += std::to_string(s);
    }
    log("TAME13N config v001 feedback=%d weardown=%d spells=%s busy_hold_ms=%u notice=bridge_text(0.50w,0.30h,4.5s)",
        int(t::feedback), int(t::weardown), list.empty() ? "none" : list.c_str(), kja_force02::cast_hold_ms);
}
void tame13n_show(const char* s, float r, float g, float b, uint32_t ms) {
    strncpy_s(tame13n_line, s, _TRUNCATE);
    tame13n_rgb[0] = r;
    tame13n_rgb[1] = g;
    tame13n_rgb[2] = b;
    tame13n_until = GetTickCount64() + ms;
}
// Root, every frame right after kja_force02::tick (cast_before = hud_cast_at before the tick).
void tame13n_frame(uint64_t cast_before) {
    namespace t = kja_tame_native::t13n;
    if (kja_force02::hud_cast_at && kja_force02::hud_cast_at != cast_before && !kja_force02::cast_self &&
        kja_force02::cast_target != 0x7f000000u &&
        std::find(tame13n_spells.begin(), tame13n_spells.end(), kja_force02::cast_spell) != tame13n_spells.end() &&
        kja_tame_native::t13n_arm(kja_force02::cast_target, kja_force02::cast_spell))
        log("TAME13N watch armed spell=%u target=%08x already_tamed=%d", kja_force02::cast_spell,
            kja_force02::cast_target, int(t::watch.was_member));
    if (t::report.seq != tame13n_seq) {
        tame13n_seq = t::report.seq;
        const auto& r = t::report;
        char s[200]{};
        const int wounds = t::weardown && r.hp_max > 0 && r.hp >= 0 && r.hp < r.hp_max
                               ? std::min(9, ((r.hp_max - r.hp) * 10) / r.hp_max)
                               : 0;
        const int tries = t::weardown ? std::min(6, 2 * r.fails) : 0;
        const char* name = "?";
        switch (r.outcome) {
            case t::Resisted:
                name = "resisted";
                if (!t::weardown) {
                    if (r.will >= 0)
                        snprintf(s, sizeof s, "Beast Tame resisted: DC %d vs Will +%d", r.dc, r.will);
                    else
                        snprintf(s, sizeof s, "Beast Tame resisted: DC %d", r.dc);
                } else if (r.will >= 0)
                    snprintf(s, sizeof s,
                             "Beast Tame resisted: DC %d vs Will +%d. Weaken it first (wounds +%d, tries +%d)", r.dc,
                             r.will, wounds, tries);
                else
                    snprintf(s, sizeof s, "Beast Tame resisted: DC %d. Weaken it first (wounds +%d, tries +%d)", r.dc,
                             wounds, tries);
                tame13n_show(s, 1.f, .45f, .2f, 4500);
                break;
            case t::Immune:
                name = "immune";
                tame13n_show("This beast is immune to Beast Tame", 1.f, .3f, .3f, 4500);
                break;
            case t::Cap:
                name = "cap";
                tame13n_show("Beast Tame: two beasts already fight for you in this module", 1.f, .45f, .2f, 4500);
                break;
            case t::Unsafe:
                name = "unsafe_faction";
                tame13n_show("Beast Tame: this beast cannot change sides", 1.f, .45f, .2f, 4500);
                break;
            case t::NotReady:
                name = "not_ready";
                tame13n_show("Beast Tame is not ready yet - try again in a moment", 1.f, .45f, .2f, 3000);
                break;
            case t::NotLeader:
                name = "not_leader";
                tame13n_show("Only the controlled leader can tame beasts", 1.f, .45f, .2f, 3000);
                break;
            case t::Tamed:
                name = "tamed";
                tame13n_show("Tamed! It fights for you until it dies or you leave", .45f, 1.f, .5f, 4500);
                break;
            case t::Already:
                name = "already_tamed";
                tame13n_show("Already tamed - it fights for you", .45f, 1.f, .5f, 3000);
                break;
            default: break;
        }
        log("TAME13N tame result target=%08x outcome=%s dc=%d will=%d fails=%d hp=%d/%d wounds=+%d tries=+%d weardown=%d shown=\"%s\"",
            r.target, name, r.dc, r.will, r.fails, r.hp, r.hp_max, wounds, tries, int(t::weardown), tame13n_line);
    }
    if (kja_force02::hold_busy_at != tame13n_busy_seen) {
        tame13n_busy_seen = kja_force02::hold_busy_at;
        if (tame13n_busy_seen) tame13n_show("Busy - finish the current action, then cast again", 1.f, .45f, .2f, 1500);
    }
}
