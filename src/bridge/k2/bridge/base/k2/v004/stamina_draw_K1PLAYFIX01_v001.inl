void mdc_hud_draw() {
    int cur = 0, cap = 0, guard = 0;
    if (!::mdmove13s1_bridge::hud_values(cur, cap, guard) || !wglGetCurrentContext()) return;
    if (cur == cap && guard == 0) return;
    GLint vp[4], old;
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_MATRIX_MODE, &old);
    if (vp[2] <= 0 || vp[3] <= 0) return;
    const auto r = kja_playfix::meter_rect(vp[2], vp[3]);
    const float s = r.scale;
    const auto colour = kja_playfix::meter_colour(cur, cap, guard);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, vp[2], 0, vp[3], -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const auto quad = [](float x, float y, float w, float h) {
        glBegin(GL_QUADS);
        glVertex2f(x, y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x, y + h);
        glEnd();
    };
    glColor4f(.13f, .42f, .50f, 1.f);
    quad(r.x, r.y, r.width, r.height);
    glColor4f(.025f, .075f, .10f, .96f);
    quad(r.x + s, r.y + s, r.width - 2 * s, r.height - 2 * s);
    if (colour == 2)
        glColor4f(.90f, .24f, .19f, .95f);
    else if (colour == 1)
        glColor4f(.90f, .58f, .23f, .93f);
    else
        glColor4f(.19f, .67f, .66f, .92f);
    quad(r.x + 3 * s, r.y + 3 * s, (r.width - 6 * s) * float(cur) / cap, 4 * s);
    if (guard == 3) quad(r.x + 3 * s, r.y + 3 * s, r.width - 6 * s, 2 * s);
    const int pct = int(100LL * cur / cap);
    const int digits = pct == 100 ? 3 : pct >= 10 ? 2 : 1;
    float x = r.x + (r.width - (digits * 6.f - 2.f) * s) * .5f;
    glColor4f(.91f, .98f, .97f, 1.f);
    glLineWidth(std::max(1.f, s));
    const auto digit = [&](int n) {
        heat01_digit(x, r.y + 9 * s, 4 * s, 8 * s, n);
        x += 6 * s;
    };
    if (pct == 100) digit(1);
    if (pct >= 10) digit((pct / 10) % 10);
    digit(pct % 10);
    if (guard == 1 || guard == 2)
        for (int i = 0; i < guard; ++i) quad(r.x + r.width - (7 + 5 * i) * s, r.y + 10 * s, 2 * s, 6 * s);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(old);
    glPopAttrib();
}
