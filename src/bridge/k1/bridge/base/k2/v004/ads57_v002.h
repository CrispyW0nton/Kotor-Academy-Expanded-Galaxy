#pragma once
// Third-person aiming for blasters in JKA mode, a small
//  JKA-mode blaster attack bonus, a second attack bonus at full aim, a blended aim zoom and a subtle per-shot fire shake.
//  slightly in JKA mode. It will be triggered by right click on the mouse, take a look at their github but don't directly copy
// Have the camera slightly zoom during ADS as well.
//  When we fire the blaster weapons the screen should have a really subtle shake".
//  Clean-room: behaviour from KJKSTUDY55/STUDY_ADDENDUM_v003_ADS.md (our own words); no kjk source read.
//   - aim weight 0..1: rises over raise_ms while the aim is held, falls over lower_ms when it ends; camera distance, shoulder,
//     lens and spread follow the weight (no snap).
//   - zoom: the JA camera distance goes to aim_pct % of the player's own distance (default 80) and the host lens narrows by
//     fov_deg (default 4.5), both scaled by the weight.
//   - ads_attack_bonus: a second FORM02 Attack Increase term (+2) only at FULL aim (weight 1); off on lower, weapon switch,
//     stun / paralysis / stasis / sleep / choke / fear / knockdown / whirlwind (STUNBLOCK13O's guard word of the player; also ends
//     the aim) and when JKA mode stops.
//   - fire shake: the player's own blaster FIRE events (VFX01 blaster02_fire chain) give a small decaying pitch-up + yaw / roll
//     jitter of the committed camera view at the FPV01 commit (view only, never the JA aim; not when FPWEAP02 already kicked the
//     first-person view). Heavy / repeater x fire_shake_heavy; x fire_shake_aim at full aim. [blasters] fire_shake=0 turns it off.
//   - pose hook for ENEMY53's aim pose overlay: kja_ads57::weight (0..1) and kja_ads57::weapon_class (the drawn ranged
//     weapon's KJA_W_* class, 0 when not aiming-capable) through aim_weight() / aim_weapon_class() / aim_dual() (both hands ranged)
//     + full. Read-only for the consumer (agreed with ENEMY53: overlay in the bridge pre-render pass).
//  kja_bridge.ini (all code defaults; no ini row shipped). [ads57] re-read at each aim press; [blasters] fire_shake* at start-up
//  and at each aim press:
//    [ads57] enabled=1 attack_bonus=2 (0..5) ads_attack_bonus=2 (0..5) aim_pct=80 (50..100) shoulder=30 (-80..80, JA units)
//            fov_deg=4.5 (0..20) raise_ms=250 (0..1000) lower_ms=150 (0..1000) spread_pct=50 (10..100) walk=1 no_jump=1 log=1
//    [blasters] fire_shake=1 fire_shake_amplitude=0.35 (deg, 0..2) fire_shake_decay_ms=110 (30..500) fire_shake_heavy=1.6 (1..3)
//               fire_shake_aim=0.5 (0..1)
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cmath>
namespace kja_ads57 {
struct Cfg {
    bool enabled = true, walk = true, no_jump = true, log = true;
    int attack_bonus = 2, ads_attack_bonus = 2, aim_pct = 100, spread_pct = 50;
    float shoulder = 0.f, fov_deg = 5.f, raise_ms = 250.f, lower_ms = 200.f;
};
struct Shake {
    bool on = true;
    float amp_deg = .35f, decay_ms = 110.f, heavy = 1.6f, aim = .5f;
};
inline Cfg cfg;
inline Shake shake_cfg;
inline wchar_t ini[MAX_PATH]{};
inline void (*say)(const char*, ...) = nullptr;
inline volatile bool ranged = false, aiming = false, full = false, down = false, dual = false;
inline bool was = false;
inline unsigned presses = 0, fulls = 0;
inline uint64_t t0 = 0;
inline volatile float weight = 0.f;
inline volatile uint32_t weapon_class = 0; // pose hook (ENEMY53)
inline float camera_weight = 0.f;          // The camera's filtered sample of the aim ramp (lens / distance / shoulder)
inline int sent_h = -100000;               // last cg_thirdPersonHorzOffset pushed (DUELCAM13O); reset when JA restarts
inline double tf = 0, shake_t = -1;
inline float shake_amp = 0;
inline uint32_t shake_seed = 0x9e3779b9u;
inline unsigned shots = 0;
inline uint64_t down_ms = 0;
inline bool down_v = false;
inline float aim_weight() {
    return weight;
}
inline uint32_t aim_weapon_class() {
    return weapon_class;
}
inline bool aim_dual() {
    return dual;
} // both hands hold a ranged weapon (ENEMY53: dual pistol table)
inline double now_s() {
    static LONGLONG f = 0;
    LARGE_INTEGER c;
    if (!f) {
        LARGE_INTEGER q;
        QueryPerformanceFrequency(&q);
        f = q.QuadPart ? q.QuadPart : 1;
    }
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) / double(f);
}
inline float rd(const wchar_t* sec, const wchar_t* k, float d, float lo, float hi) {
    wchar_t b[32]{};
    GetPrivateProfileStringW(sec, k, L"", b, 32, ini);
    if (!b[0]) return d;
    wchar_t* e = nullptr;
    const double v = wcstod(b, &e);
    if (!e || e == b) return d;
    const float f = float(v);
    return f < lo ? lo : f > hi ? hi : f;
}
inline void read() {
    if (!ini[0]) return;
    Cfg c;
    const wchar_t* a = L"ads57";
    c.enabled = rd(a, L"enabled", 1.f, 0.f, 1.f) != 0.f;
    c.attack_bonus = int(rd(a, L"attack_bonus", 2.f, 0.f, 5.f));
    c.ads_attack_bonus = int(rd(a, L"ads_attack_bonus", 2.f, 0.f, 5.f));
    c.aim_pct = int(rd(a, L"aim_pct", 100.f, 50.f, 100.f));
    c.shoulder = rd(a, L"shoulder", 0.f, -80.f, 80.f);
    c.fov_deg = rd(a, L"fov_deg", 5.f, 0.f, 20.f);
    c.raise_ms = rd(a, L"raise_ms", 250.f, 0.f, 1000.f);
    c.lower_ms = rd(a, L"lower_ms", 200.f, 0.f, 1000.f);
    c.spread_pct = int(rd(a, L"spread_pct", 50.f, 10.f, 100.f));
    c.walk = rd(a, L"walk", 1.f, 0.f, 1.f) != 0.f;
    c.no_jump = rd(a, L"no_jump", 1.f, 0.f, 1.f) != 0.f;
    c.log = rd(a, L"log", 1.f, 0.f, 1.f) != 0.f;
    cfg = c;
    Shake s;
    const wchar_t* b = L"blasters";
    s.on = rd(b, L"fire_shake", 1.f, 0.f, 1.f) != 0.f;
    s.amp_deg = rd(b, L"fire_shake_amplitude", .35f, 0.f, 2.f);
    s.decay_ms = rd(b, L"fire_shake_decay_ms", 110.f, 30.f, 500.f);
    s.heavy = rd(b, L"fire_shake_heavy", 1.6f, 1.f, 3.f);
    s.aim = rd(b, L"fire_shake_aim", .5f, 0.f, 1.f);
    shake_cfg = s;
}
inline void configure(const wchar_t* path, void (*lf)(const char*, ...)) {
    wcscpy_s(ini, path);
    say = lf;
    read();
    if (say)
        say("ADS57 config v002+ADSCAM58 enabled=%d attack_bonus=%d ads_attack_bonus=%d(full aim) aim_pct=%d shoulder=%.0f fov_deg=%.1f raise_ms=%.0f "
            "lower_ms=%.0f spread_pct=%d walk=%d no_jump=%d fire_shake=%d amp_deg=%.2f decay_ms=%.0f heavy=%.2f aim=%.2f "
            "input=block button (RMB) or pad LT with a ranged weapon; saber/melee/unarmed keep block; ends on stun/knockdown; pose hook=weight+class",
            int(cfg.enabled), cfg.attack_bonus, cfg.ads_attack_bonus, cfg.aim_pct, double(cfg.shoulder),
            double(cfg.fov_deg), double(cfg.raise_ms), double(cfg.lower_ms), cfg.spread_pct, int(cfg.walk),
            int(cfg.no_jump), int(shake_cfg.on), double(shake_cfg.amp_deg), double(shake_cfg.decay_ms),
            double(shake_cfg.heavy), double(shake_cfg.aim));
}
// The player's helpless word (STUNBLOCK13O guard bits), read at most every 100 ms on the bridge frame thread.
inline bool down_of(uint32_t (*fx)(uint32_t), uint32_t id, uint32_t mask) {
    const uint64_t n = GetTickCount64();
    if (n - down_ms >= 100) {
        down_ms = n;
        down_v = fx && id && (fx(id) & mask) != 0;
    }
    return down_v;
}
// Integrate the linear aim ramp through a 30 ms lag so camera velocity stays continuous when a press reverses it.
inline float camera_step(float current, float from, float to, float dt) {
    if (!(dt > 0.f)) return current;
    constexpr float lag_s = .030f;
    const float a = -expm1f(-dt / lag_s);
    const float v = current + (from - current) * a + (to - from) * (1.f - lag_s * a / dt);
    if (to == 0.f && v < .0005f) return 0.f;
    if (to == 1.f && v > .9995f) return 1.f;
    return v < 0.f ? 0.f : v > 1.f ? 1.f : v;
}
inline float camera_ease() {
    const float w = camera_weight;
    return w * w * (3.f - 2.f * w);
} // Shared smoothstep
// Every input frame. Want = block button / pad LT held, is_ranged = a ranged weapon in either hand, live = JKA mode
// drives the body, is_down = stunned / knocked down (helpless word), wclass = the drawn ranged weapon's class.
inline bool frame(bool want, bool is_ranged, bool live, bool is_down, uint32_t wclass, bool is_dual = false) {
    ranged = is_ranged && live;
    down = is_down;
    weapon_class = ranged ? wclass : 0u;
    dual = ranged && is_dual;
    bool a = cfg.enabled && want && ranged && !is_down;
    if (a && !was) {
        read();
        a = cfg.enabled;
        if (a) {
            ++presses;
            t0 = GetTickCount64();
            if (say && cfg.log)
                say("ADS57 aim start #%u class=%u aim_pct=%d shoulder=%.0f fov_deg=%.1f spread_pct=%d raise_ms=%.0f attack_bonus=%d ads_attack_bonus=%d",
                    presses, wclass, cfg.aim_pct, double(cfg.shoulder), double(cfg.fov_deg), cfg.spread_pct,
                    double(cfg.raise_ms), cfg.attack_bonus, cfg.ads_attack_bonus);
        }
    }
    if (!a && was && say && cfg.log)
        say("ADS57 aim end #%u held_ms=%llu reason=%s full=%d", presses, (unsigned long long)(GetTickCount64() - t0),
            !want        ? "release"
            : !is_ranged ? "weapon"
            : !live      ? "live_off"
            : is_down    ? "stun_knockdown"
                         : "disabled",
            int(full));
    was = a;
    aiming = a;
    const double t = now_s();
    const float dt = tf > 0 && t > tf ? float(t - tf < .1 ? t - tf : .1) : 0.f;
    tf = t;
    const float previous = weight;
    float w = previous;
    if (a)
        w = cfg.raise_ms > 0.f ? w + dt * 1000.f / cfg.raise_ms : 1.f;
    else
        w = cfg.lower_ms > 0.f ? w - dt * 1000.f / cfg.lower_ms : 0.f;
    w = w < 0.f ? 0.f : w > 1.f ? 1.f : w;
    weight = w;
    camera_weight = (a ? cfg.raise_ms <= 0.f : cfg.lower_ms <= 0.f) ? w : camera_step(camera_weight, previous, w, dt);
    const bool f = a && w >= 1.f;
    if (f && !full && say && cfg.log)
        say("ADS57 full aim #%u after_ms=%llu ads_attack_bonus=%d", presses,
            (unsigned long long)(GetTickCount64() - t0), cfg.ads_attack_bonus);
    if (f) ++fulls;
    full = f;
    return a;
}
// JA camera distance while aiming: aim_pct % of the player's own distance, blended by the weight, 5 cm steps, never
// further out.
inline int cm(int own) {
    const float w = camera_ease();
    if (!(w > 0.f) || own <= 0) return own; // Eased, whole cm (no 5 cm steps)
    const float tgt = float(own) * float(cfg.aim_pct) / 100.f;
    const int v = int(lroundf(float(own) - (float(own) - tgt) * w));
    return v < own ? v : own;
}
inline int horz() {
    return int(lroundf(-cfg.shoulder * camera_ease()));
} // OpenJK viewaxis[1] points LEFT; positive shoulder = camera right
// Host lens (vertical degrees) after MOBFX13M; third person only; follows the weight.
inline float lens(float base, bool first) {
    const float d = first ? 0.f : cfg.fov_deg * camera_ease();
    if (!(d > 0.f)) return base;
    const float r = base - d;
    return r < 20.f ? (base < 20.f ? base : 20.f) : r;
}
// HEAT01 cfg block (published every bridge frame): the player's spread while aiming, blended by the weight.
template <class C> inline void spread(C& c) {
    const float w = weight;
    if (!(w > 0.f) || cfg.spread_pct >= 100) return;
    const int pct = int(lroundf(100.f - float(100 - cfg.spread_pct) * w));
    for (auto& f : c.fam) {
        f.spread_min_cdeg = f.spread_min_cdeg * pct / 100;
        f.spread_max_cdeg = f.spread_max_cdeg * pct / 100;
    }
}
// Term 1 = blaster bonus while JKA mode + a ranged weapon; term 2 = ADS bonus only at full aim and not helpless.
inline int bonus(bool live) {
    return cfg.enabled && live && ranged ? cfg.attack_bonus : 0;
}
inline int ads_bonus(bool live) {
    return cfg.enabled && live && ranged && full && !down ? cfg.ads_attack_bonus : 0;
}
// VFX01 blaster02_fire chain: one player blaster shot.
inline void fire(bool own, bool heavy) {
    if (!own || !shake_cfg.on || !(shake_cfg.amp_deg > 0.f)) return;
    shake_amp = shake_cfg.amp_deg * (heavy ? shake_cfg.heavy : 1.f) * (1.f - (1.f - shake_cfg.aim) * weight);
    shake_seed = shake_seed * 1664525u + 1013904223u;
    shake_t = now_s();
    ++shots;
}
// FPV01 commit: rotate the view basis (cam_forward / cam_left / cam_up) by a decaying pitch-up + small yaw / roll
// jitter. View only: the JA aim ray and the bridge aim block are untouched. True = the view was changed this frame.
template <class B> inline bool shake(B& v) {
    if (shake_t < 0) return false;
    const float d = shake_cfg.decay_ms * .001f, age = float(now_s() - shake_t);
    if (age < 0.f || age > d * 5.f) {
        shake_t = -1;
        return false;
    }
    const float env = expf(-age / d), k = 3.14159265f / 180.f * shake_amp * env;
    const float sy = (shake_seed & 1u) ? 1.f : -1.f, sr = (shake_seed & 2u) ? 1.f : -1.f,
                osc = cosf(2.f * 3.14159265f * 14.f * age);
    const float p = k, y = .4f * k * sy * osc, r = .25f * k * sr * osc;
    auto rot = [](auto& a, auto& b, float t) {
        const float c = cosf(t), s = sinf(t);
        const float ax = a.x * c + b.x * s, ay = a.y * c + b.y * s, az = a.z * c + b.z * s, bx = b.x * c - a.x * s,
                    by = b.y * c - a.y * s, bz = b.z * c - a.z * s;
        a.x = ax;
        a.y = ay;
        a.z = az;
        b.x = bx;
        b.y = by;
        b.z = bz;
    };
    rot(v.cam_forward, v.cam_up, p);
    rot(v.cam_forward, v.cam_left, y);
    rot(v.cam_left, v.cam_up, r);
    return true;
}
}
