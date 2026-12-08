// Draw after the stock title panel in the same native UI callback.
inline void switch350_draw_notice() {
    if (!switch350_message[0] || !wglGetCurrentContext()) return;
    if (GetTickCount64() >= switch350_display_until) {
        switch13_clear_caption();
        return;
    }
    GLint vp[4]{};
    devcon_viewport(vp);
    if (vp[2] < 160 || vp[3] < 100) return;
    DevconGlState state;
    if (!state.valid) return;
    glMatrixMode(GL_TEXTURE);
    glLoadIdentity();
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, vp[2], 0, vp[3], -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_LIGHTING);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    std::string remaining = switch350_message;
    const size_t columns = std::clamp<size_t>(vp[2] / 12, 24, 80);
    const float margin = float(vp[2]) * .07f;
    const int px = std::clamp(vp[3] / 37, 14, 28);
    const float top = float(vp[3]) * .28f;
    float y = top;
    unsigned row = 0;
    while (!remaining.empty()) {
        size_t cut = std::min(columns, remaining.size());
        if (cut < remaining.size()) {
            auto space = remaining.rfind(' ', cut);
            if (space != std::string::npos && space > 0) cut = space;
        }
        glDisable(GL_TEXTURE_2D);
        glColor4f(.015f, .025f, .04f, .96f);
        kja_wheel_text::rect(margin * .8f, y - px * .72f, float(vp[2]) - margin * .8f, y + px * .72f, true);
        devcon_text(16 + row, remaining.substr(0, cut), margin, y, px, float(vp[2]) - margin * 2);
        remaining.erase(0, cut);
        while (!remaining.empty() && remaining.front() == ' ') remaining.erase(0, 1);
        y -= px * 1.4f;
        ++row;
    }
}
