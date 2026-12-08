// Kotor Academy hand grenades: settings ([kja] grenade13n*) and the tumble of the visible grenade.
#pragma once
#include "../../protocol/kja_grenade13n_GRENADE13N_v001.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
namespace kja_g13n {
struct Cfg {
    bool on = true, hold_charge = true, tap_quick = true, cook = true, arc = false, bounce = true, glow = true,
         tumble = true;
    bool npc_precheck = true, npc_windup_sync = true, npc_visual_frame = true;
    unsigned charge_ms = kja_grenade13n::ChargeMs, fuse_ms = kja_grenade13n::FuseMs, glow_max_m = 30;
    unsigned npc_retry_ms = 1500, npc_margin_cm = 100, npc_hold_ms = 600;
    float min_strength = kja_grenade13n::MinStrength;
};
inline Cfg cfg;
inline void read(const wchar_t* ini) {
    auto i = [&](const wchar_t* k, int d) { return int(GetPrivateProfileIntW(L"kja", k, d, ini)); };
    Cfg c;
    c.on = i(L"grenade13n", 1) != 0;
    c.hold_charge = i(L"grenade13n_hold_charge", 1) != 0;
    c.tap_quick = i(L"grenade13n_tap_quick", 1) != 0;
    c.cook = i(L"grenade13n_cook", 1) != 0;
    c.arc = i(L"grenade13n_arc", 0) != 0;
    c.bounce = i(L"grenade13n_bounce", 1) != 0;
    c.glow = i(L"grenade13n_glow", 1) != 0;
    c.tumble = i(L"grenade13n_tumble", 1) != 0;
    c.npc_precheck = i(L"grenade13n_npc_precheck", 1) != 0;
    c.npc_windup_sync = i(L"grenade13n_npc_windup_sync", 1) != 0;
    c.npc_visual_frame = i(L"grenade13n_npc_visual_frame", 1) != 0;
    c.charge_ms = unsigned(std::clamp(i(L"grenade13n_charge_ms", 900), 200, 4000));
    c.min_strength = std::clamp(i(L"grenade13n_min_strength_pct", 15), 5, 100) * .01f;
    c.fuse_ms = unsigned(std::clamp(i(L"grenade13n_fuse_ms", 3500), 1000, 10000));
    c.glow_max_m = unsigned(std::clamp(i(L"grenade13n_glow_max_m", 30), 5, 100));
    c.npc_retry_ms = unsigned(std::clamp(i(L"grenade13n_npc_retry_ms", 1500), 500, 12000));
    c.npc_margin_cm = unsigned(std::clamp(i(L"grenade13n_npc_margin_cm", 100), 0, 400));
    c.npc_hold_ms = unsigned(std::clamp(i(L"grenade13n_npc_hold_ms", 600), 0, 2000));
    cfg = c;
}
// Aim.reserved[0] for JA (kja_grenade13n words); 0 when the feature is off, so JA keeps 13m.
inline uint32_t aim_word(bool charged) {
    if (!cfg.on) return 0;
    uint32_t w = kja_grenade13n::WordMagic | kja_grenade13n::F_ON;
    if (charged) w |= kja_grenade13n::F_CHARGE_SPEED;
    if (cfg.bounce) w |= kja_grenade13n::F_BOUNCE;
    if (cfg.npc_hold_ms) w |= kja_grenade13n::F_NPC_HOLD;
    return w;
}
inline unsigned npc_windup_ms(unsigned tell_ms) {
    return cfg.on && cfg.npc_windup_sync ? 0u : tell_ms;
} // 0 = clip's own length
inline unsigned npc_visual_every() {
    return cfg.on && cfg.npc_visual_frame ? 0u : 150u;
}
inline unsigned tumbles_logged = 0;
// The thrown grenade turns end over end along its path: it leaves the hand spinning, loses spin with every sharp change
// of direction (a bounce), and keeps the attitude it had when it comes to rest.
struct Tumble {
    float angle = 0.f, rate = 0.f;
    kja_vec3 heading{1.f, 0.f, 0.f}, last{};
    bool has_last = false;
    uint64_t last_ms = 0;
    void reset() { *this = Tumble{}; }
    // moved = K2 metres since the previous update, dt_ms ago. Returns the direction for the model; zero means "leave it
    // as it is".
    kja_vec3 step(kja_vec3 moved, uint64_t dt_ms) {
        if (!cfg.on || !cfg.tumble) return moved;
        const float flat = std::hypot(moved.x, moved.y), dt = std::clamp(float(dt_ms) / 1000.f, 0.f, .1f);
        if (flat + std::fabs(moved.z) < 2e-4f) {
            rate = 0.f;
            return kja_vec3{0.f, 0.f, 0.f};
        }
        if (flat > 1e-4f) {
            const kja_vec3 now{moved.x / flat, moved.y / flat, 0.f};
            if (rate == 0.f)
                rate = 9.f; // the throw: about 1.4 turns a second
            else if (now.x * heading.x + now.y * heading.y < .85f)
                rate *= .55f; // a wall took some of it
            heading = now;
        }
        if (dt > 0.f && moved.z / dt > 1.2f && rate < 9.f) rate *= .8f; // kicked up off the floor
        rate = std::max(rate - 1.2f * dt, 0.f);
        angle = std::fmod(angle + rate * dt, 6.2831853f);
        if (!tumbles_logged) tumbles_logged = 1;
        return kja_vec3{heading.x * std::cos(angle), heading.y * std::cos(angle), -std::sin(angle)};
    }
    kja_vec3 step_at(const kja_vec3& p, uint64_t now_ms) {
        kja_vec3 moved{0.f, 0.f, 0.f};
        uint64_t dt = 0;
        if (has_last) {
            moved = {p.x - last.x, p.y - last.y, p.z - last.z};
            dt = now_ms > last_ms ? now_ms - last_ms : 0;
        }
        last = p;
        last_ms = now_ms;
        has_last = true;
        return step(moved, dt);
    }
};
}
