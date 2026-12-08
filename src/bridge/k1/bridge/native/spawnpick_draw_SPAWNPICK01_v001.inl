// Draw only under DEVCON's existing target/state guards. No unguarded world GL.
bool spawnpick_overlay() {
    return spawnpick_enabled && console02_active() && spawnpick.armed >= 0 && spawnpick.admitted && !devcon_capture();
}
bool spawnpick_screen(SP::V p, float w, float h, float& x, float& y) {
    const auto& s = spawnpick;
    const SP::V d{p.x - s.eye.x, p.y - s.eye.y, p.z - s.eye.z};
    const float depth = d.x * s.forward.x + d.y * s.forward.y + d.z * s.forward.z;
    if (depth <= .1f) return false;
    const float focal = h / (2.f * tanf(s.fov * 3.14159265f / 360.f));
    x = w * .5f - (d.x * s.left.x + d.y * s.left.y + d.z * s.left.z) * focal / depth;
    y = h * .5f + (d.x * s.up.x + d.y * s.up.y + d.z * s.up.z) * focal / depth;
    return std::isfinite(x) && std::isfinite(y);
}
void spawnpick_draw(float w, float h) {
    if (!spawnpick_overlay()) return;
    console02_text(124, spawnpick_status(), 18, 82, std::max(11, devcon_cfg.font - 2), w - 36);
    console02_text(125, spawnpick_controls() + " | spawn disarm | LIVE HOSTILE (battle hold unavailable)", 18, 58,
                   std::max(11, devcon_cfg.font - 3), w - 36);
    if (!spawnpick.marker || !spawnpick.aim_ok || GetTickCount64() - spawnpick.aim_at > 300) return;
    float x[33]{}, y[33]{};
    const auto at = spawnpick.aim;
    for (int i = 0; i <= 32; ++i) {
        const float a = float(i) * 6.2831853f / 32.f;
        if (!spawnpick_screen({at.x + cosf(a) * .4f, at.y + sinf(a) * .4f, at.z + .03f}, w, h, x[i], y[i])) return;
    }
    glDisable(GL_TEXTURE_2D);
    glColor4f(.2f, 1.f, .5f, .85f);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= 32; ++i) glVertex2f(x[i], y[i]);
    glEnd();
}
