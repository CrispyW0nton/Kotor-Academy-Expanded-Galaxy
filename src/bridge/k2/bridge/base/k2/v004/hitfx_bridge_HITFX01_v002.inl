// Original procedural impact art; included after SABERVFX03 in the compiled root. NO input02_drawn requirement, so a
// holstered player sees it), screen takes a colour, edge alpha = max(hit, lowhp). The low-health colour is AMBER, never
// the red of the hit edge or of the red-flash unblockable warning. First person off by default (lowhp13m_fp=0).
#include "hitfx_policy_HITFX01_v001.h"
namespace hitfx01 {
using V = kja_fpmuzzle::V;
bool enabled = true, impact = true, sound = true, kick = true, edge = true;
kja_int03_hud::Overlay previous = nullptr;
struct Pulse {
    uint64_t born = 0;
    V point{};
    float power = 0;
    unsigned seed = 0;
    kja_hitfx::Material material = kja_hitfx::Blood;
};
Pulse particles[16]{}, feel{};
unsigned head = 0;
struct LowHp {
    bool on = true, fp = false, low = false;
    float enter = .20f, leave = .24f, gain = 1, rgb[3]{.95f, .55f, .08f};
    uint64_t edge = 0;
    float from = 0, level = 0;
    unsigned shown = 0;
};
LowHp lowhp{};
bool live() {
    return enabled && native_enabled && control.active && control.requested && input02_active && input02_drawn &&
           control.combat_mode == KJA_COMBAT_ACTION && output.player_owner == KJA_OWNER_JA && party01_valid &&
           !host.paused && !host.gui && !kja_script_blocked(&output) && kja_valid_loadout(&polled_equipment);
}
void clear() {
    for (auto& p : particles) p = {};
    feel = {};
    head = 0;
}
void boundary() {
    static uint32_t actor = 0, area = 0, epoch = 0;
    static uint64_t session = 0;
    const auto& s = combat_stream.state;
    if (!live() || actor != polled_equipment.player_id || area != s.area_id || epoch != s.host_epoch ||
        session != vfx01.session)
        clear();
    actor = polled_equipment.player_id;
    area = s.area_id;
    epoch = s.host_epoch;
    session = vfx01.session;
}
// Existing APPEAR01 inventory lookup + FCAST01's qualified armour category call.
void armour(uint32_t target, bool& worn, bool& rigid) {
    worn = rigid = false;
    __try {
        auto c = kja_cb_native::creature(kja_cb_native::server(), target);
        if (!c) return;
        const auto inv = kja_vfx_native::at<uintptr_t>(c, 0x1150);
        worn = inv && reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t, uint32_t)>(0x6d0620)(inv, 2) != 0;
        rigid = (reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x58ad80)(c) & 0x3fu) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        worn = rigid = false;
    }
}
bool play(const char* cue, kja_vec3 point, float gain) {
    __try {
        return kja_vfx_native::sound_gain(cue, point, 15, gain);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool accepted(void*, const kja_cr_strike& st, int damage, bool killed) {
    boundary();
    if (!live() || GetCurrentThreadId() != game_thread || st.target != polled_equipment.player_id) return false;
    auto& layer = kja_cr02_bridge::layer;
    if (st.slot >= KJA_CR_SLOTS) return false;
    const auto& slot = layer.s[st.slot];
    if (slot.cr < 0 || slot.id != st.attacker) return false;
    const auto& c = layer.T.cr[size_t(slot.cr)];
    const auto* move = st.attack_id < layer.T.at.size() ? &layer.T.at[st.attack_id] : nullptr;
    const bool bite =
        move && (move->id.find("bite") != std::string::npos || move->id.find("chomp") != std::string::npos);
    const V point = kja_fpmuzzle::vec(st.contact);
    if (!kja_fpmuzzle::finite(point)) return false;
    bool worn = false, rigid = false;
    armour(st.target, worn, rigid);
    const float power = kja_hitfx::strength(damage, c.hull_h, c.hull_r, c.rider_large());
    const Pulse p{GetTickCount64(), point, power, st.seq, kja_hitfx::material(worn, rigid, bite)};
    // CRSOUND clips peak at -2 dBFS or lower: 1.25 preserves their measured headroom.
    const float audio_gain = std::min(1.25f, kja_hitfx::gain(power));
    if (impact) particles[head++ % 16] = p;
    if (kick || edge) feel = p;
    bool played = false;
    const char* cue = "none";
    // The heavy thud and bite cues already belong to CRSOUND's local allowlist. Replace the accepted-hit one-shot only
    // when this one actually plays.
    if (sound) {
        const auto* bank = kja_crsound::bank(c.id.c_str());
        cue = bank ? bank->file[bite ? kja_crsound::Chomp : kja_crsound::Hit] : nullptr;
        if (!cue) cue = "kjac_fx_hit";
        if (c.rider_large() && !bite) cue = "kjac_rc_hit";
        played = play(cue, st.contact, audio_gain);
    }
    log("HITFX01 hit seq=%u attacker=%08x target=%08x profile=%s damage=%d killed=%d material=%u point=%.3f,%.3f,%.3f power=%.2f kick=%d edge=%d cue=%s gain=%.2f played=%d",
        st.seq, st.attacker, st.target, c.id.c_str(), damage, int(killed), unsigned(p.material), st.contact.x,
        st.contact.y, st.contact.z, power, int(kick), int(edge), cue, audio_gain, int(played));
    return played;
}
void camera(float& yaw, float& pitch) {
    if (!live() || !kick) return;
    const float a = kja_hitfx::kick(feel.power) * kja_hitfx::decay(feel.born, GetTickCount64(), 140);
    yaw += a * ((feel.seed & 1u) ? .35f : -.35f);
    pitch -= a;
}
void world(const kja_fpmuzzle::Camera& cam, uint64_t now) {
    const V right = sabervfx01::unit(sabervfx01::cross(cam.forward, {0, 0, 1}));
    const V up = sabervfx01::unit(sabervfx01::cross(right, cam.forward));
    for (auto& p : particles) {
        const float fade = kja_hitfx::decay(p.born, now, 320);
        if (fade <= 0) {
            p = {};
            continue;
        }
        const double age = double(now - p.born) * .001, scale = .7 + p.power * .5;
        const bool sparks = p.material == kja_hitfx::Sparks, blood = p.material == kja_hitfx::Blood;
        glBlendFunc(GL_SRC_ALPHA, sparks ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
        if (!sparks) {
            for (unsigned i = 0; i < 6; ++i) {
                const double a = i * 2.399963 + double(p.seed % 31);
                const V d = right * std::cos(a) + up * std::sin(a);
                const V at = p.point + d * (age * (.35 + i * .08) * scale) + V{0, 0, (blood ? -2. : .15) * age * age};
                sabervfx01::disc(at, right, up, (blood ? .012 : .035 + age * .12) * scale, blood ? .48f : .48f,
                                 blood ? .025f : .40f, blood ? .02f : .31f, fade * (blood ? .8f : .32f));
            }
        } else {
            glLineWidth(1.5f);
            glBegin(GL_LINES);
            for (unsigned i = 0; i < 9; ++i) {
                const double a = i * 2.399963 + double(p.seed % 31);
                const V d = right * std::cos(a) + up * std::sin(a);
                const V tip = p.point + d * (.025 + age * (.8 + i * .13) * scale) + V{0, 0, -2 * age * age};
                glColor4f(1, .78f, .32f, fade);
                sabervfx01::vertex(tip);
                glColor4f(1, .25f, .025f, 0);
                sabervfx01::vertex(tip - d * .08);
            }
            glEnd();
        }
    }
}
void screen(float w, float h, float alpha, float r = .75f, float g = .025f, float b = .015f) {
    // Four edge-to-clear gradients; the central 72 percent stays clear.
    const float x = w * .14f, y = h * .14f;
    auto band = [&](float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy) {
        glBegin(GL_QUADS);
        glColor4f(r, g, b, alpha);
        glVertex2f(ax, ay);
        glVertex2f(bx, by);
        glColor4f(r, g, b, 0);
        glVertex2f(cx, cy);
        glVertex2f(dx, dy);
        glEnd();
    };
    band(0, 0, 0, h, x, h, x, 0);
    band(w, h, w, 0, w - x, 0, w - x, h);
    band(w, 0, 0, 0, 0, y, w, y);
    band(0, h, w, h, w, h - y, 0, h - y);
}
// K2's own HP (CB01 state, set from the native creature each frame). Enter below 20 %, leave above 24 %; fade in 250
// ms, out 400 ms; a slow 0.9 Hz pulse that grows as HP falls; presentation only.
bool lowhp_gate() {
    return lowhp.on && control.active && control.requested && control.combat_mode == KJA_COMBAT_ACTION &&
           output.player_owner == KJA_OWNER_JA && !host.paused && !host.gui && !kja_script_blocked(&output);
}
float lowhp_level(uint64_t now) {
    if (!lowhp.on) return 0;
    const auto& s = combat_stream.state;
    const bool gate = lowhp_gate() && s.player_max_hp > 0 && s.player_hp > 0;
    const float f = gate ? float(s.player_hp) / float(s.player_max_hp) : 1.f;
    const bool want = gate && (lowhp.low ? f < lowhp.leave : f < lowhp.enter);
    if (want != lowhp.low) {
        lowhp.from = lowhp.level;
        lowhp.low = want;
        lowhp.edge = now;
        if (want) ++lowhp.shown;
        log("LOWHP13M state=%s hp=%d max=%d enter_pct=%.0f leave_pct=%.0f fp=%d colour=%.2f,%.2f,%.2f shown=%u",
            want ? "on" : "off", int(s.player_hp), int(s.player_max_hp), lowhp.enter * 100, lowhp.leave * 100,
            int(lowhp.fp), lowhp.rgb[0], lowhp.rgb[1], lowhp.rgb[2], lowhp.shown);
    }
    const float span = lowhp.low ? 250.f : 400.f, t = std::min(1.f, float(now - lowhp.edge) / span);
    const float env = lowhp.low ? lowhp.from + (1 - lowhp.from) * t : lowhp.from * (1 - t);
    lowhp.level = env;
    if (env <= 0) return 0;
    const double ph = double(now % 100000ull) * .001, frac = std::clamp(double(f), 0., .2);
    const double pulse = std::clamp(
        (.10 + .08 * (.5 + .5 * std::sin(2 * 3.14159265358979 * .9 * ph))) * (1 + 1.5 * (.2 - frac) / .2), 0., .28);
    if (!lowhp.fp && fpv01_hud_hidden()) return 0; // first person keeps its 13l look unless lowhp13m_fp=1
    return float(pulse) * env * lowhp.gain;
}
void overlay(uintptr_t mi, float dt) {
    if (previous) previous(mi, dt);
    boundary();
    const bool hit_live = live();
    if (GetCurrentThreadId() != game_thread || !wglGetCurrentContext()) return;
    const auto now = GetTickCount64();
    const float low = lowhp_level(now);
    const bool cable = kja_bhabil_classic::cable_live(now);
    if (!hit_live && low <= 0 && !cable) return;
    GLint vp[4]{}, mode = 0;
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_MATRIX_MODE, &mode);
    if (vp[2] <= 0 || vp[3] <= 0) return;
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
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    kja_fpmuzzle::Camera cam{};
    if (((hit_live && impact) || cable) && gunworld01::camera(vp[2], vp[3], cam)) {
        glMatrixMode(GL_PROJECTION);
        glLoadMatrixd(cam.clip.m);
        glMatrixMode(GL_MODELVIEW);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        if (hit_live && impact) world(cam, now);
        if (cable) kja_bhabil_classic::cable_draw(now);
    }
    const float alpha = hit_live ? (.1f + feel.power * .13f) * kja_hitfx::decay(feel.born, now, 220) : 0.f;
    const bool hit_edge = hit_live && edge && kja_fpv01::wants_hud() && alpha > 0;
    if (hit_edge || low > 0) {
        glDisable(GL_DEPTH_TEST);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0, vp[2], 0, vp[3], -1, 1);
        glMatrixMode(GL_MODELVIEW);
        if (hit_edge && alpha >= low)
            screen(float(vp[2]), float(vp[3]), alpha); // the 13l red hit edge wins while it is stronger
        else
            screen(float(vp[2]), float(vp[3]), std::max(hit_edge ? alpha : 0.f, low), lowhp.rgb[0], lowhp.rgb[1],
                   lowhp.rgb[2]);
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(mode);
    glPopAttrib();
}
void configure(const wchar_t* ini) {
    enabled = GetPrivateProfileIntW(L"kja", L"hitfx01", 1, ini) != 0;
    impact = GetPrivateProfileIntW(L"kja", L"hitfx01_impact", 1, ini) != 0;
    sound = GetPrivateProfileIntW(L"kja", L"hitfx01_sound", 1, ini) != 0;
    kick = GetPrivateProfileIntW(L"kja", L"hitfx01_camera", 1, ini) != 0;
    edge = GetPrivateProfileIntW(L"kja", L"hitfx01_edge", 1, ini) != 0;
    lowhp.on = GetPrivateProfileIntW(L"kja", L"lowhp13m", 1, ini) != 0;
    lowhp.fp = GetPrivateProfileIntW(L"kja", L"lowhp13m_fp", 0, ini) != 0;
    {
        const int pct = int(GetPrivateProfileIntW(L"kja", L"lowhp13m_threshold_pct", 20, ini));
        lowhp.enter = float(std::clamp(pct, 5, 60)) / 100.f;
        const int out = int(GetPrivateProfileIntW(L"kja", L"lowhp13m_release_pct", 24, ini));
        lowhp.leave = std::max(lowhp.enter + .02f, float(std::clamp(out, 6, 70)) / 100.f);
        wchar_t text[64]{};
        GetPrivateProfileStringW(L"kja", L"lowhp13m_gain", L"1", text, 64, ini);
        const double g = wcstod(text, nullptr);
        lowhp.gain = std::isfinite(g) ? float(std::clamp(g, 0., 2.)) : 1.f;
        GetPrivateProfileStringW(L"kja", L"lowhp13m_rgb", L"0.95,0.55,0.08", text, 64, ini);
        float c[3]{.95f, .55f, .08f};
        if (swscanf_s(text, L"%f,%f,%f", &c[0], &c[1], &c[2]) == 3 && std::isfinite(c[0]) && std::isfinite(c[1]) &&
            std::isfinite(c[2])) {
            // Refuse a red-dominant colour: the low-health cue must never read as the red-flash warning or the hit edge.
            if (!(c[0] > .5f && c[1] < .25f && c[2] < .25f))
                for (unsigned i = 0; i < 3; ++i) lowhp.rgb[i] = std::clamp(c[i], 0.f, 1.f);
        }
        lowhp.low = false;
        lowhp.level = lowhp.from = 0;
    }
    log("LOWHP13M config v001 enabled=%d fp=%d enter_pct=%.0f leave_pct=%.0f gain=%.2f colour=%.2f,%.2f,%.2f gate=action_no_drawn_requirement combine=max route=hitfx01_overlay",
        int(lowhp.on), int(lowhp.fp), lowhp.enter * 100, lowhp.leave * 100, lowhp.gain, lowhp.rgb[0], lowhp.rgb[1],
        lowhp.rgb[2]);
    clear();
    kja_cr02_bridge::layer.ops.hit_feedback = accepted;
    previous = kja_hud02::runtime.overlay;
    kja_hud02::runtime.overlay = overlay;
    log("HITFX01 config v001 enabled=%d impact=%d sound=%d camera=%d edge=%d comfort=hitfx01_camera kick_max_deg=1.1 kick_ms=140 edge_ms=220 pool=16 art=procedural audio=CRSOUND",
        int(enabled), int(impact), int(sound), int(kick), int(edge));
}
}
