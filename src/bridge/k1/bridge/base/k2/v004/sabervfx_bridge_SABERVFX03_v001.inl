// Included after SABERVFX01 in the compiled native root. All new state is game-thread-only, fixed storage, with no
// native object/resource ownership.
#include "sabervfx_event_SABERVFX03_v001.h"
namespace sabervfx03 {
using namespace kja_sabervfx03;
bool kick = true, flash = true;
float gain = 1, flash_gain = 1;
uint64_t cutoff = 0, kick_logged = 0, pause_logged = 0;
Event impulse{};
struct Receipt {
    kja_cb_verdict verdict{};
    kja_vec3 point{};
};
Receipt accepted[KJA_CB_VERDICTS]{};
bool live();
void accept(const kja_cb_verdict& v, kja_vec3 p) {
    if (live()) accepted[(v.ordinal - 1) % KJA_CB_VERDICTS] = {v, p};
}
struct Flash {
    Event event{};
    unsigned draws = 0;
    uint32_t frame_seen = ~0u;
};
Flash flashes[8]{};
unsigned head = 0;
bool live() {
    return native_enabled && control.active && control.requested && input02_active && input02_drawn &&
           control.combat_mode == KJA_COMBAT_ACTION && output.player_owner == KJA_OWNER_JA && party01_valid &&
           !host.paused && !host.gui && !kja_script_blocked(&output) && kja_valid_loadout(&polled_equipment);
}
const char* cause_name(unsigned c) {
    return c == heavy ? "heavy" : c == kill ? "kill" : "lock_break";
}
void clear(uint64_t qpc) {
    impulse = {};
    for (auto& a : accepted) a = {};
    for (auto& f : flashes) f = {};
    head = 0;
    cutoff = qpc;
}
void camera(float& yaw, float& pitch) {
    yaw = pitch = 0;
    hitfx01::camera(yaw, pitch);
    if (!kick || gain <= 0 || !live()) return;
    const float a = amplitude(gain) * float(weight(impulse.qpc, kja::now(), kja::frequency()));
    yaw += (impulse.sequence & 1u) ? a : -a;
    pitch -= a;
}
// Native K2 accepted receipt is rechecked here; JA's heavy classification alone cannot turn a
// rejected/missed/zero-damage proposal into presentation.
bool receipt(Event& e) {
    if (e.cause == lock_break) return e.session == 0;
    const auto& s = combat_stream.state;
    for (const auto& a : accepted) {
        const auto& v = a.verdict;
        if (v.producer_session == e.session && v.event_sequence == e.sequence && v.host_epoch == s.host_epoch &&
            v.attacker == e.attacker && v.target == e.victim && v.qpc == e.qpc && v.status == KJA_CB_VS_ROLLED &&
            v.result >= 1 && v.result <= 3 && v.damage > 0) {
            e.point[0] = a.point.x;
            e.point[1] = a.point.y;
            e.point[2] = a.point.z;
            e.point_known = 1;
            const bool killed = (v.flags & KJA_CB_VF_KILLED) != 0;
            return e.cause == kill ? killed : e.cause == heavy && !killed;
        }
    }
    return false;
}
bool event(const kja_vfx_event& wire, const kja_loadout& gear) {
    if (!tagged(wire.reserved2)) return false;
    // Consume even when off/invalid; never let this SWING reach FP attack input.
    if (!live() || wire.kind != KJA_VFX_SWING || wire.qpc <= cutoff || wire.revision != gear.revision ||
        !kja_cb::fresh(wire.qpc, kja::now(), kja::frequency()))
        return true;
    Event e{};
    e.cause = wire.reserved2 & 255u;
    e.color = (wire.reserved2 >> 8) & 255u;
    e.attacker = wire.owner;
    e.victim = wire.item_id;
    e.sequence = wire.projectile;
    e.session = wire.base_item;
    e.qpc = wire.qpc;
    e.point[0] = wire.position.x;
    e.point[1] = wire.position.y;
    e.point[2] = wire.position.z;
    e.point_known = (wire.flags & KJA_VFX_ALT) ? 1u : 0u;
    if (e.cause < heavy || e.cause > lock_break || e.color > KJA_COLOR_LAST || e.attacker == e.victim ||
        (e.attacker != gear.player_id && e.victim != gear.player_id) || !receipt(e))
        return true;
    const auto now = GetTickCount64();
    if (kick && gain > 0) {
        impulse = e;
        if (!kick_logged || now - kick_logged >= 250) {
            kick_logged = now;
            log("SABERVFX03 event kind=kick cause=%s attacker=%08x victim=%08x seq=%u session=%u qpc=%llu color=%u max_deg=%.3f decay_ms=120",
                cause_name(e.cause), e.attacker, e.victim, e.sequence, e.session, e.qpc, e.color, amplitude(gain));
        }
    }
    if (flash && flash_gain > 0 && e.point_known) {
        flashes[head++ % 8] = {e, 0, ~0u};
        if (!pause_logged || now - pause_logged >= 250) {
            pause_logged = now;
            log("SABERVFX03 event kind=pause cause=%s attacker=%08x victim=%08x seq=%u session=%u qpc=%llu route=c hold_ms=0 substitute=blade_flash frames=2",
                cause_name(e.cause), e.attacker, e.victim, e.sequence, e.session, e.qpc);
        }
    }
    return true;
}
void color(unsigned c, float& r, float& g, float& b) {
    r = .25f;
    g = .65f;
    b = 1;
    switch (c) {
        case KJA_COLOR_RED:
            r = 1;
            g = .08f;
            b = .04f;
            break;
        case KJA_COLOR_ORANGE:
            r = 1;
            g = .4f;
            b = .03f;
            break;
        case KJA_COLOR_YELLOW:
            r = 1;
            g = .9f;
            b = .1f;
            break;
        case KJA_COLOR_GREEN:
            r = .15f;
            g = 1;
            b = .2f;
            break;
        case KJA_COLOR_PURPLE:
            r = .8f;
            g = .15f;
            b = 1;
            break;
        case KJA_COLOR_CYAN:
            r = .15f;
            g = 1;
            b = 1;
            break;
        case KJA_COLOR_SILVER: r = g = b = 1; break;
        case KJA_COLOR_VIRIDIAN:
            r = .45f;
            g = 1;
            b = .55f;
            break;
        case KJA_COLOR_BRONZE:
            r = 1;
            g = .65f;
            b = .25f;
            break;
        default: break;
    }
}
void draw(const kja_fpmuzzle::Camera& cam) {
    if (!live()) return;
    const auto now = kja::now(), freq = kja::frequency();
    const auto right = sabervfx01::unit(sabervfx01::cross(cam.forward, {0, 0, 1}));
    const auto up = sabervfx01::unit(sabervfx01::cross(right, cam.forward));
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (auto& f : flashes) {
        auto& e = f.event;
        if (!e.qpc) continue;
        const double age = now >= e.qpc && freq ? double(now - e.qpc) * 1000.0 / freq : -1;
        if (!flash_live(f.draws, age)) {
            f = {};
            continue;
        }
        if (f.frame_seen == frame) continue;
        f.frame_seen = frame;
        float r, g, b;
        color(e.color, r, g, b);
        const float a = (f.draws ? .45f : .85f) * std::min(1.f, flash_gain);
        const sabervfx01::V p{e.point[0], e.point[1], e.point[2]};
        sabervfx01::disc(p, right * .3, up, .26 * flash_gain, r, g, b, a);
        sabervfx01::disc(p, right, up, .055, 1, 1, 1, a);
        ++f.draws;
    }
}
void boundary() {
    static bool was = false;
    static uint32_t actor = 0, area = 0, epoch = 0, revision = 0;
    static uint64_t session = 0;
    const auto& s = combat_stream.state;
    const bool on = live();
    if (!on || !was || actor != polled_equipment.player_id || area != s.area_id || epoch != s.host_epoch ||
        revision != polled_equipment.revision || session != vfx01.session)
        clear(kja::now());
    was = on;
    actor = polled_equipment.player_id;
    area = s.area_id;
    epoch = s.host_epoch;
    revision = polled_equipment.revision;
    session = vfx01.session;
    vfx01.saber_flags |= on && (kick || flash) ? capability : 0;
}
void fp_camera(uintptr_t object) {
    float y = 0, p = 0;
    camera(y, p);
    p += blastfeel02_camera::visual_pitch();
    if (y == 0 && p == 0) return;
    // Muzzle/obstruction resolution ran in fpvm01_finish_camera on the original camera. This only changes the existing
    // render camera transaction's WXYZ.
    const double h = 3.14159265358979323846 / 360.0;
    const double a[4]{std::cos(y * h), 0, 0, std::sin(y * h)};
    const double b[4]{std::cos(p * h), std::sin(p * h), 0, 0};
    double q[4]{}, t[4]{};
    for (unsigned i = 0; i < 4; ++i) q[i] = cam_saved.written_pose[3 + i];
    auto mul = [](const double* u, const double* v, double* o) {
        o[0] = u[0] * v[0] - u[1] * v[1] - u[2] * v[2] - u[3] * v[3];
        o[1] = u[0] * v[1] + u[1] * v[0] + u[2] * v[3] - u[3] * v[2];
        o[2] = u[0] * v[2] - u[1] * v[3] + u[2] * v[0] + u[3] * v[1];
        o[3] = u[0] * v[3] + u[1] * v[2] - u[2] * v[1] + u[3] * v[0];
    };
    mul(a, q, t);
    mul(t, b, q);
    float out[4]{};
    for (unsigned i = 0; i < 4; ++i) out[i] = float(q[i]);
    memcpy(reinterpret_cast<void*>(object + 0xb4), out, 16);
    memcpy(reinterpret_cast<void*>(0xa32a70), out, 16);
    memcpy(cam_saved.written_pose + 3, out, 16);
}
void configure(const wchar_t* ini) {
    kick = GetPrivateProfileIntW(L"kja", L"sabervfx_camera_kick", 1, ini) != 0;
    flash = GetPrivateProfileIntW(L"kja", L"sabervfx_blade_flash", 1, ini) != 0;
    auto read_gain = [&](const wchar_t* key) {
        wchar_t s[48]{};
        GetPrivateProfileStringW(L"kja", key, L"1", s, 48, ini);
        const double v = wcstod(s, nullptr);
        return std::isfinite(v) ? float(std::clamp(v, 0., 2.)) : 0.f;
    };
    gain = read_gain(L"sabervfx_camera_kick_gain");
    flash_gain = read_gain(L"sabervfx_blade_flash_gain");
    clear(kja::now());
    combat_stream.saber_accepted = accept;
    vfx01.saber_clear = []() {
        sabervfx01::clear();
        sabervfx03::clear(kja::now());
    };
    log("SABERVFX03 config v001 kick=%d pause=0 route=c kick_gain=%.2f flash=%d flash_gain=%.2f max_deg=0.6 decay_ms=120 hold=unqualified",
        int(kick), gain, int(flash), flash_gain);
}
}
