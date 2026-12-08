// Kotor Academy hand grenades: the fuse light drawn over every live grenade near the player (thrown by the player or by
// an enemy).

struct Grenade13nLive {
    uint32_t token = 0;
    uint64_t thrown = 0;
    uint32_t fuse = 0;
    bool fused = false, logged = false;
};
Grenade13nLive grenade13n_player_live, grenade13n_npc_live;
unsigned grenade13n_glows = 0, grenade13n_glow_frames = 0;
bool grenade13n_tumble_reported = false;

bool grenade13n_fused(uint16_t spell) {
    const auto* s = kja_grenade::spec(spell);
    if (!s) return false;
    return !s->impact || (kja_g13n::cfg.bounce && !s->sticky);
}
// Track one live grenade (token changes = a new throw): thrown time, its fuse, one log line per grenade.
void grenade13n_track(Grenade13nLive& g, bool live, uint32_t token, uint32_t fuse, bool fused, const char* owner,
                      uint32_t id, uint16_t spell) {
    if (!live) {
        g = {};
        return;
    }
    if (g.token == token && g.thrown) return;
    g = {};
    g.token = token;
    g.thrown = GetTickCount64();
    g.fuse = fuse;
    g.fused = fused;
    if (fused && kja_g13n::cfg.glow) {
        ++grenade13n_glows;
        g.logged = true;
        log("GRENADE13N glow owner=%s id=%08x token=%u spell=%u fuse_ms=%u", owner, id, token, unsigned(spell), fuse);
    }
}
void grenade13n_glow_at(const kja_vec3& p, float bright, int vw, int vh, float sc) {
    float x = 0, y = 0, ppm = 0;
    if (!grenade01_project_ppm(p, vw, vh, x, y, ppm)) return;
    // About 0.28 m across; never smaller than a few pixels so a far grenade still reads.
    const float r = std::clamp(.14f * ppm, 3.f, 34.f) * sc * (.85f + .3f * bright);
    constexpr int N = 20;
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(1.f, .80f, .25f, .45f * bright);
    glVertex2f(x, y);
    glColor4f(1.f, .65f, .10f, 0.f);
    for (int k = 0; k <= N; ++k) {
        const float t = 6.2831853f * k / N;
        glVertex2f(x + std::cos(t) * r * 2.4f, y + std::sin(t) * r * 2.4f);
    }
    glEnd();
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(1.f, 1.f, .80f, .95f * bright);
    glVertex2f(x, y);
    glColor4f(1.f, .86f, .30f, 0.f);
    for (int k = 0; k <= N; ++k) {
        const float t = 6.2831853f * k / N;
        glVertex2f(x + std::cos(t) * r, y + std::sin(t) * r);
    }
    glEnd();
}
void grenade13n_draw_glows_unsafe() {
    if (!kja_g13n::cfg.on) return;
    if (!grenade13n_tumble_reported && kja_g13n::tumbles_logged) {
        grenade13n_tumble_reported = true;
        log("GRENADE13N tumble active");
    }
    // The player's IT01 grenade (G key or K2 quick slot).
    namespace it = kja_item_runtime;
    const bool player = it::pending.waiting && kja_items::kind(it::pending.request) == kja_items::Grenade &&
                        it::visual_id && GetTickCount64() - it::visual_clock < 250;
    const uint16_t pspell = uint16_t(it::inflight.spell);
    const uint32_t ptoken = it::pending.request.token;
    const uint32_t pcook = ptoken && ptoken == grenade13n_token ? grenade13n_cook : 0u;
    const auto* pspec = kja_grenade::spec(pspell);
    const uint32_t pfuse = uint32_t(kja_g13n::cfg.bounce && pspec && !pspec->sticky
                                        ? kja_grenade13n::fuse_after_cook(kja_g13n::cfg.fuse_ms, pcook)
                                        : kja_grenade::fuse_after_cook(pspec, pcook));
    grenade13n_track(grenade13n_player_live, player, ptoken, pfuse, grenade13n_fused(pspell), "player",
                     polled_equipment.player_id, pspell);
    // The squad's grenade while JA flies it.
    auto& rt = kja_enemy::runtime;
    const bool npc =
        rt.nm_slot >= 0 && rt.nm_slot < int(KJA_NPC_SLOTS) && rt.nm_phase == kja_npcmodes::G_THROWN && rt.nm_tx.token;
    const uint16_t nspell = npc ? uint16_t(rt.nm_use.spell) : 0;
    grenade13n_track(grenade13n_npc_live, npc, npc ? rt.nm_tx.token : 0, kja_g13n::cfg.fuse_ms,
                     grenade13n_fused(nspell), "npc", npc ? rt.nm_use.actor : 0, nspell);
    if (!kja_g13n::cfg.glow || !camera_valid || !wglGetCurrentContext()) return;
    const bool draw_p = player && grenade13n_player_live.fused, draw_n = npc && grenade13n_npc_live.fused;
    if (!draw_p && !draw_n) return;
    GLint vp[4]{}, mode = 0;
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (vp[2] < 320 || vp[3] < 240) return;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();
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
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glShadeModel(GL_SMOOTH);
    const float sc = std::clamp(vp[3] / 1080.f, .75f, 1.5f),
                far2 = float(kja_g13n::cfg.glow_max_m) * float(kja_g13n::cfg.glow_max_m);
    const uint64_t now = GetTickCount64();
    const auto one = [&](const kja_vec3& p, const Grenade13nLive& g) {
        const float dx = p.x - camera_observed.x, dy = p.y - camera_observed.y, dz = p.z - camera_observed.z;
        if (dx * dx + dy * dy + dz * dz > far2) return;
        grenade13n_glow_at(p, kja_grenade13n::glow(uint32_t(std::min<uint64_t>(now - g.thrown, 60000)), g.fuse), vp[2],
                           vp[3], sc);
    };
    if (draw_p) one(it::visual_position, grenade13n_player_live);
    if (draw_n) one(rt.nm_peer.actors[rt.nm_slot].point, grenade13n_npc_live);
    ++grenade13n_glow_frames;
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(mode);
    glPopAttrib();
}
void grenade13n_draw_glows() {
    __try {
        grenade13n_draw_glows_unsafe();
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void grenade13n_status() {
    const auto& rt = kja_enemy::runtime;
    log("GRENADE13N status on=%d hold_charge=%d charged_throws=%u quick_taps=%u bounce=%d fuse_ms=%u glows=%u glow_frames=%u tumble=%u npc_prechecked=%u npc_refunds=%u windup_sync=%d npc_hold_ms=%u",
        int(kja_g13n::cfg.on), int(kja_g13n::cfg.hold_charge), grenade13n_throws, grenade13n_quick,
        int(kja_g13n::cfg.bounce), kja_g13n::cfg.fuse_ms, grenade13n_glows, grenade13n_glow_frames,
        kja_g13n::tumbles_logged, rt.g13n_prechecked, rt.g13n_refunds, int(kja_g13n::cfg.npc_windup_sync),
        kja_g13n::cfg.npc_hold_ms);
}
