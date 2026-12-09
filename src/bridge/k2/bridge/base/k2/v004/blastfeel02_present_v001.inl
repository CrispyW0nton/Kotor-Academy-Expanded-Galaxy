inline double feel_marker_until = 0.;
inline int feel_marker_result = 0;
inline unsigned trace_budget = 0;
inline unsigned feel_audio_pct = 0;
inline double feel_confirm_at = 0.;
inline void feel_reset() {
    feel_marker_until = 0.;
    feel_marker_result = 0;
    trace_budget = 0;
    feel_confirm_at = 0.;
    blastfeel02_camera::pulse.clear();
}
inline void feel_mark(int result) {
    if (feel_marker_until > sim && feel_marker_result > result) return;
    using namespace kja_blastfeel02;
    const unsigned ms = result == 3 ? kill_marker_ms : result == 2 ? critical_marker_ms : marker_ms;
    feel_marker_result = result;
    feel_marker_until = sim + ms / 1000.;
}
inline bool feel_marker_live() {
    return sim < feel_marker_until;
}

inline kja_blastfeel02::Surface feel_surface(uint32_t target, int damage) {
    using FeelSurface = kja_blastfeel02::Surface;
    __try {
        const auto srv = kja_cb_native::server();
        const auto c = srv ? kja_cb_native::creature(srv, target) : 0;
        if (!c || kja_cb_native::field<uint32_t>(c, 0x90) != combat_stream.state.area_id) return FeelSurface::Flesh;
        if (damage == 0) {
            kja_shield::Pools pools{};
            kja_shield_native::read_pools_unsafe(c, pools);
            if (pools.known && !pools.truncated) {
                for (unsigned i = 0; i < pools.count; ++i)
                    if (pools.values[i].resistance > 0 && (pools.values[i].damage_flags & 0x1000))
                        return FeelSurface::Shield;
            }
        }
        // The active Walker has its own exact encounter identity, independent of droid model families.
        if (walker_balance::walker.matches(target, combat_stream.state.area_id, c)) return FeelSurface::Droid;
        char model[33]{};
        if (kja_dismdroid_native::model_seh(target, model)) {
            for (const char* prefix :
                 {"c_drd", "c_mk1_drd", "c_mk2_drd", "c_senball", "p_hk", "n_hk", "p_t3", "p_g0t0", "c_remote"})
                if (!_strnicmp(model, prefix, strlen(prefix))) return FeelSurface::Droid;
            for (const auto& family : kja_dismdroid_native::cfg.families)
                if (family.model == model) return FeelSurface::Droid;
        }
        kja_equipped_weapon body{};
        const auto inv = kja_cb_native::field<uintptr_t>(c, 0x1150);
        if (inv && kja_equip::weapon(inv, 0x2, body) && body.base_item >= 38 && body.base_item <= 43)
            return FeelSurface::Armor;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return FeelSurface::Flesh;
    }
    return FeelSurface::Flesh;
}

// Preserve the fixed-function HUD state. The four strokes stay separate from the permanent reticle, and their shape and
// length carry the critical cue.
inline void feel_draw_marker(int w, int h) {
    if (!feel_marker_live()) return;
    GLint matrix_mode = GL_MODELVIEW;
    glGetIntegerv(GL_MATRIX_MODE, &matrix_mode);
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0., w, 0., h, -1., 1.);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    const bool crit = feel_marker_result >= 2;
    const float scale = float(h) / 1080.f;
    const float alpha = float(std::clamp((feel_marker_until - sim) / .055, 0., 1.));
    const float x = w * .5f, y = h * .5f;
    glLineWidth(crit ? 3.f : 2.f);
    glColor4f(1.f, crit ? .72f : .98f, crit ? .32f : .95f, alpha);
    glBegin(GL_LINES);
    for (int dx : {-1, 1})
        for (int dy : {-1, 1}) {
            glVertex2f(x + dx * 7.f * scale, y + dy * 7.f * scale);
            glVertex2f(x + dx * (crit ? 18.f : 13.f) * scale, y + dy * (crit ? 18.f : 13.f) * scale);
        }
    if (feel_marker_result == 3) {
        glVertex2f(x - 5.f * scale, y - 21.f * scale);
        glVertex2f(x + 5.f * scale, y - 21.f * scale);
        glVertex2f(x - 5.f * scale, y + 21.f * scale);
        glVertex2f(x + 5.f * scale, y + 21.f * scale);
    }
    glEnd();
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(matrix_mode);
    glPopAttrib();
}

#include "blastfeel02_impact_v002.inl"
