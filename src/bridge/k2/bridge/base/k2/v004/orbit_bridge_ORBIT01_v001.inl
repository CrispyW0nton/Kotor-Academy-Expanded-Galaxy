// Included after kja_charge_bridge_GUNPLAY01_v002.inl in the compiled native root.
namespace orbit01 {
using V = kja_fpmuzzle::V;
struct Frame {
    V base[2], tip[2];
    uint64_t qpc = 0;
    uint32_t frame = 0, epoch = 0, generation = 0;
};
Frame history[64]{};
unsigned head = 0, count = 0;
uint32_t actor = 0, revision = 0;
unsigned trail_ms = 200;
kja_int03_hud::Overlay previous = nullptr;
bool hooked = false;
bool presentation_enabled = true;
float presentation_gain = 1; // SABERVFX01 fan controls, pose/contact unchanged
bool dual() {
    const auto& e = polled_equipment;
    auto saber = [](uint32_t c) { return c == KJA_W_SABER || c == KJA_W_SHORT; };
    return control.requested && control.combat_mode == KJA_COMBAT_ACTION && input02_active && input02_drawn &&
           party01_valid && !host.paused && !host.gui && !k2_scripted_scene && kja_valid_loadout(&e) &&
           saber(e.right.weapon_class) && saber(e.left.weapon_class);
}
void clear() {
    head = count = 0;
    kja_orbit_pose::sample = {};
}
void color(unsigned side, float alpha) {
    static const float rgb[][3] = {{.15f, .45f, 1.f}, {1.f, .08f, .04f}, {1.f, .4f, .05f},  {1.f, .9f, .1f},
                                   {.1f, 1.f, .2f},   {.15f, .35f, 1.f}, {.65f, .15f, 1.f}, {.2f, 1.f, 1.f},
                                   {.85f, .9f, 1.f},  {.4f, 1.f, .65f},  {.8f, .45f, .15f}};
    const unsigned c = KJA_COLOR_ENUM(side ? polled_equipment.left.color : polled_equipment.right.color);
    const auto& r = rgb[c <= KJA_COLOR_LAST ? c : 0];
    glColor4f(r[0], r[1], r[2], alpha);
}
void vertex(V v) {
    glVertex3d(v.x, v.y, v.z);
}
void overlay(uintptr_t mi, float dt) {
    if (previous) previous(mi, dt);
    if (GetCurrentThreadId() != game_thread || !wglGetCurrentContext()) return;
    const auto now = kja::now(), freq = kja::frequency();
    const auto s = kja_orbit_pose::sample;
    if (!presentation_enabled || presentation_gain <= 0 || !kja_orbit_pose::enabled || !dual() ||
        !pose_stream.enabled || !pose_stream.lease.owned || pose_stream.faulted ||
        pose_stream.packet.torso_anim != 909 || s.actor_id != polled_equipment.player_id ||
        s.frame != pose_stream.packet.frame || s.epoch != pose_stream.packet.ownership_epoch ||
        s.generation != pose_stream.packet.entity_generation || !s.qpc || s.qpc > now || !freq ||
        (now - s.qpc) * 1000 / freq > 250) {
        clear();
        return;
    }
    if (actor != polled_equipment.player_id || revision != polled_equipment.revision) {
        head = count = 0;
        actor = polled_equipment.player_id;
        revision = polled_equipment.revision;
    }
    if (count) {
        const auto& old = history[(head + 63) % 64];
        if (old.epoch != s.epoch || old.generation != s.generation || s.qpc < old.qpc ||
            kja_fpmuzzle::length(V{s.world[0].p.x, s.world[0].p.y, s.world[0].p.z} - old.base[0]) > 3.)
            head = count = 0;
    }
    if (!count || history[(head + 63) % 64].frame != s.frame) {
        Frame f{};
        f.qpc = s.qpc;
        f.frame = s.frame;
        f.epoch = s.epoch;
        f.generation = s.generation;
        for (int side = 0; side < 2; ++side) {
            const auto& t = s.world[side];
            f.base[side] = {t.p.x, t.p.y, t.p.z};
            const auto d = kja_pose::rotate(t, {0, 0, 1});
            const double len = (side ? polled_equipment.left : polled_equipment.right).blade_length_mm * .001;
            if (!(len > 0 && len <= 2)) {
                clear();
                return;
            }
            f.tip[side] = f.base[side] + V{d.x, d.y, d.z} * len;
        }
        history[head] = f;
        head = (head + 1) % 64;
        if (count < 64) ++count;
    }
    GLint vp[4]{};
    glGetIntegerv(GL_VIEWPORT, vp);
    kja_fpmuzzle::Camera cam{};
    if (!gunworld01::camera(vp[2], vp[3], cam)) return;
    GLint mode = GL_MODELVIEW;
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadMatrixd(cam.clip.m);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    for (unsigned i = 1; i < count; ++i) {
        const auto& a = history[(head + 64 - count + i - 1) % 64];
        const auto& b = history[(head + 64 - count + i) % 64];
        const double age = double(now - a.qpc) * 1000. / double(freq);
        if (age > trail_ms || b.qpc < a.qpc || (b.qpc - a.qpc) * 1000 / freq > 100) continue;
        const float alpha = float(std::min(.9, .45 * presentation_gain * (1. - age / trail_ms)));
        for (unsigned side = 0; side < 2; ++side) {
            glBegin(GL_QUADS);
            color(side, alpha * .25f);
            vertex(b.base[side]);
            vertex(a.base[side]);
            color(side, alpha);
            vertex(a.tip[side]);
            vertex(b.tip[side]);
            glEnd();
        }
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(mode);
    glPopAttrib();
}
}
void orbit01_configure(const wchar_t* ini) {
    kja_orbit_pose::enabled = GetPrivateProfileIntW(L"kja", L"orbit01", 1, ini) != 0;
    kja_orbit_pose::allowed = orbit01::dual;
    kja_orbit_pose::actor = []() { return polled_equipment.player_id; };
    orbit01::trail_ms = std::clamp(unsigned(GetPrivateProfileIntW(L"kja", L"orbit01_trail_ms", 200, ini)), 50u, 300u);
    if (kja_orbit_pose::enabled && !orbit01::hooked) {
        orbit01::previous = kja_hud02::runtime.overlay;
        kja_hud02::runtime.overlay = orbit01::overlay;
        orbit01::hooked = true;
    }
    log("ORBIT01 config enabled=%d trail_ms=%u clip=BOTH_A6_SABERPROTECT tag_translation=1",
        int(kja_orbit_pose::enabled), orbit01::trail_ms);
}
