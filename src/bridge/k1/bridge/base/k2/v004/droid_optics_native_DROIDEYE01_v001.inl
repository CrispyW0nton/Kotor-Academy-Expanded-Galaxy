// Included inside the bridge namespace AFTER camera_native_FPV01_v003.h (cam_saved.wfov) and the FPV08/FPCONT01
// natives. Pure planner: droid_optics_DROIDEYE01_v001.h. Seam: kja_hud02::runtime.underlay, called by main_render's
// first-person branch inside its own __try immediately BEFORE kja_fpv01::render_hud, so the native feedback, the HUD04
// subset, the crosshair and the HUD03 selector draw on top. No new detour, no renderer-diligent code, no textures
// except kja_wheel_text's own label textures. [kja] fp_droid_optics=0 (default) = never drawn; organics, third person,
// GUI/dialogue/pause never reach it.
kja_droideye::Config droideye_cfg;
kja_droideye::State droideye_state;
kja_droideye::DrawList droideye_list;
kja_wheel_text::Label droideye_labels[3];
kja_droideye::Style droideye_style = kja_droideye::Style::off;
uint32_t droideye_family = 0;
unsigned droideye_draws = 0, droideye_faults = 0, droideye_overflows = 0;
uint32_t droideye_class_id = 0;
bool droideye_class_droid = false;
uint64_t droideye_class_ms = 0;
// Target classification for the readouts (4 Hz, cached per id): appearance.2da label contains "droid", or a PLAYDROID01
// droid profile label. Native reads as PLAYDROID01's read_unsafe (row +0x1184, 2DA table rules+0x130 -> +0x10).
bool droideye_is_droid(uintptr_t c, uint32_t id) {
    const uint64_t now = GetTickCount64();
    if (id == droideye_class_id && now - droideye_class_ms < 250) return droideye_class_droid;
    bool droid = false;
    __try {
        const auto rules = *reinterpret_cast<uintptr_t*>(0xa1b4d0),
                   arrays = rules ? kja_cb_native::field<uintptr_t>(rules, 0x130) : 0;
        const auto table = arrays ? kja_cb_native::field<uintptr_t>(arrays, 0x10) : 0;
        char label[128]{};
        if (table && kja_playdroid_native::cell(table, kja_cb_native::field<uint16_t>(c, 0x1184), "label", label,
                                                sizeof(label))) {
            char low[128]{};
            for (int i = 0; i < 127 && label[i]; ++i)
                low[i] = char(label[i] >= 'A' && label[i] <= 'Z' ? label[i] + 32 : label[i]);
            droid = strstr(low, "droid") != nullptr ||
                    kja_playdroid::classify(kja_playdroid_native::profiles, 5, "", label) != kja_playdroid::organic;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        droid = false;
    }
    droideye_class_id = id;
    droideye_class_droid = droid;
    droideye_class_ms = now;
    return droid;
}
kja_droideye::Target droideye_target(const kja_ja_block& j) {
    kja_droideye::Target t{};
    if (!kja_hud02::runtime.active || kja_hud02::runtime.target.id == kja_hud02::none) return t;
    __try {
        const auto srv = kja_cb_native::server();
        const uint32_t id = kja_hud02::runtime.target.id;
        const auto c = srv ? kja_cb_native::creature(srv, id) : 0;
        if (!c) return t;
        const kja_vec3 p = kja_cb_native::field<kja_vec3>(c, 0x94);
        if (!kja::finite(p)) return t;
        t.valid = true;
        t.id = id;
        t.feet = {p.x, p.y, p.z};
        const double rx = p.x - j.feet_k2.x, ry = p.y - j.feet_k2.y, rz = p.z - j.feet_k2.z;
        t.range_m = std::sqrt(rx * rx + ry * ry + rz * rz);
        t.droid = droideye_is_droid(c, id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        t = kja_droideye::Target{};
    }
    return t;
}
int droideye_player_hp() {
    __try {
        const auto srv = kja_cb_native::server();
        const auto pc = srv ? kja_cb_native::creature(srv, polled_equipment.player_id) : 0;
        return pc ? int(kja_cb_native::hp(pc)) : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
// GL execution of the plan: fpv01_crosshair's discipline (push all attribs, ortho on GL_VIEWPORT, units 0-3 untextured,
// no depth, blend on), then restore everything.
void droideye_draw(const kja_droideye::DrawList& dl, int vw, int vh) {
    GLint mode = 0;
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    using ActiveTex = void(APIENTRY*)(GLenum);
    const auto active = reinterpret_cast<ActiveTex>(wglGetProcAddress("glActiveTextureARB"));
    if (active) {
        for (unsigned i = 0; i < 4; ++i) {
            active(0x84c0 + i);
            glDisable(GL_TEXTURE_2D);
        }
        active(0x84c0);
    }
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, vw, 0, vh, -1, 1);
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
    glShadeModel(GL_SMOOTH);
    const HGLRC ctx = wglGetCurrentContext();
    for (unsigned i = 0; i < dl.np; ++i) {
        const auto& p = dl.p[i];
        if (p.kind ==
            kja_droideye::Kind::text) { // one cached label texture per role: left readout, right readout, LOCK
            if (!p.text[0]) continue;
            auto& L = droideye_labels[p.align < 0 ? 0 : p.align > 0 ? 1 : 2];
            if (!kja_wheel_text::make(L, p.text, p.px, ctx)) continue;
            const float x = p.align < 0 ? p.x + L.w * .5f : p.align > 0 ? p.x - L.w * .5f : p.x;
            kja_wheel_text::say(L, p.text, p.px, ctx, x, p.y, p.rgba[0], p.rgba[1], p.rgba[2], p.rgba[3]);
            continue;
        }
        if (!p.count || p.first + p.count > dl.nv) continue;
        if (p.kind == kja_droideye::Kind::lines) glLineWidth(1.f);
        glBegin(p.kind == kja_droideye::Kind::lines ? GL_LINES : GL_TRIANGLES);
        for (unsigned k = p.first; k < p.first + p.count; ++k) {
            const auto& v = dl.v[k];
            glColor4f(v.r, v.g, v.b, v.a);
            glVertex2f(v.x, v.y);
        }
        glEnd();
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(mode);
    glPopAttrib();
}
void droideye_underlay(uintptr_t, float) {
    if (GetCurrentThreadId() != game_thread || !droideye_cfg.enabled) return;
    const bool controlled = kja_playdroid_native::controlled();
    const bool gate = kja_droideye::active(droideye_cfg, controlled, kja_fpv01::wants_hud(), fpv08_gui_open());
    const uint32_t family = gate ? kja_playdroid_native::sample.family : 0u;
    const auto style = gate ? kja_droideye::resolve(droideye_cfg, family) : kja_droideye::Style::off;
    if (style != droideye_style || family != droideye_family) {
        if (style != kja_droideye::Style::off)
            log("DROIDEYE01 on family=%s style=%s strength=%d scanlines=%d readouts=%d",
                kja_droideye::family_name(family), kja_droideye::style_name(style), droideye_cfg.strength_pct,
                int(droideye_cfg.scanlines), int(droideye_cfg.readouts));
        else
            log("DROIDEYE01 off controlled=%d fp_hud=%d gui=%d draws=%u", int(controlled), int(kja_fpv01::wants_hud()),
                int(fpv08_gui_open()), droideye_draws);
        droideye_style = style;
        droideye_family = family;
        droideye_state.reset();
    }
    if (style == kja_droideye::Style::off || !wglGetCurrentContext()) return;
    GLint vp[4]{};
    glGetIntegerv(GL_VIEWPORT, vp);
    if (vp[2] < 64 || vp[3] < 64) return;
    kja_ja_block j{};
    if (!shared || !kja::read(shared->ja, j)) return;
    kja_droideye::FrameIn in{};
    in.w = vp[2];
    in.h = vp[3];
    in.now = double(GetTickCount64()) / 1000.0;
    in.style = style;
    in.cam.pos = {j.cam_pos_k2.x, j.cam_pos_k2.y, j.cam_pos_k2.z};
    in.cam.fwd = {j.cam_forward.x, j.cam_forward.y, j.cam_forward.z};
    in.cam.left = {j.cam_left.x, j.cam_left.y, j.cam_left.z};
    in.cam.up = {j.cam_up.x, j.cam_up.y, j.cam_up.z};
    in.cam.vfov_deg = cam_saved.wfov > 1 ? cam_saved.wfov : kja_cam::vertical_fov(j.fov_x_deg, float(vp[2]) / vp[3]);
    in.target = droideye_target(j);
    in.hp = droideye_player_hp();
    if (!kja_droideye::plan(droideye_cfg, in, droideye_state, droideye_list)) return;
    if (droideye_list.overflow && !droideye_overflows++)
        log("DROIDEYE01 draw list overflow (vertices=%u prims=%u); the plan was truncated", droideye_list.nv,
            droideye_list.np);
    droideye_draw(droideye_list, vp[2], vp[3]);
    ++droideye_draws;
}
void droideye_configure(const wchar_t* ini) {
    auto& c = droideye_cfg;
    c = kja_droideye::Config{};
    c.enabled = GetPrivateProfileIntW(L"kja", L"fp_droid_optics", 0, ini) != 0;
    c.strength_pct = std::clamp(int(GetPrivateProfileIntW(L"kja", L"fp_droid_optics_strength_pct", 70, ini)), 0, 100);
    c.scanlines = GetPrivateProfileIntW(L"kja", L"fp_droid_optics_scanlines", 1, ini) != 0;
    c.readouts = GetPrivateProfileIntW(L"kja", L"fp_droid_optics_readouts", 1, ini) != 0;
    wchar_t w[32]{};
    GetPrivateProfileStringW(L"kja", L"fp_droid_optics_style", L"auto", w, 32, ini);
    char s[32]{};
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, int(sizeof(s)), nullptr, nullptr);
    c.forced = kja_droideye::parse_style(s);
    droideye_state.reset();
    droideye_style = kja_droideye::Style::off;
    droideye_family = 0;
    kja_hud02::runtime.underlay = c.enabled ? droideye_underlay : nullptr;
    log("DROIDEYE01 config v001 fp_droid_optics=%d strength_pct=%d scanlines=%d readouts=%d style=%s (seam: HUD02 main_render underlay before render_hud)",
        int(c.enabled), c.strength_pct, int(c.scanlines), int(c.readouts),
        c.forced == kja_droideye::Style::off ? "auto" : kja_droideye::style_name(c.forced));
}
void droideye_status() {
    log("DROIDEYE01 status enabled=%d style=%s family=%s draws=%u faults=%u locks=%u statics=%u plans=%u vertices=%u",
        int(droideye_cfg.enabled), kja_droideye::style_name(droideye_style), kja_droideye::family_name(droideye_family),
        droideye_draws, droideye_faults, droideye_state.locks, droideye_state.statics, droideye_state.plans,
        droideye_list.nv);
}
