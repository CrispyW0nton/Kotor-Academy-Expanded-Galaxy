#pragma once
// Original portable C++17 draw/math contract. NO native detour/GL/D3D calls. A qualified compositor must implement the
// ordered passes in INTEGRATION.
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace kja_menuimpl03 {
constexpr double tau = 6.283185307179586476925286766559;
struct Settings {
    double galaxy_period_seconds = 300.0; // [kja] menu_galaxy_period_seconds
    bool galaxy_enabled = true;           // [kja] menu_galaxy_enabled
    bool reduce_motion = false;           // [kja] menu_reduce_motion
};
inline bool valid(const Settings& s) {
    return std::isfinite(s.galaxy_period_seconds) && s.galaxy_period_seconds >= 120.0 &&
           s.galaxy_period_seconds <= 1800.0;
}

// Strict [kja] reader; invalid/truncated input uses the defaults. No locale-dependent float parser, frame-count clock
// or scene-loop restart.
inline double galaxy_period_value(const wchar_t* text) {
    if (!text) return 300.0;
    const wchar_t* p = text;
    while (*p == L' ' || *p == L'\t') ++p;
    double value = 0.0, scale = 1.0;
    unsigned digits = 0;
    while (*p >= L'0' && *p <= L'9') {
        value = value * 10.0 + double(*p++ - L'0');
        if (++digits > 5) return 300.0;
    }
    if (!digits) return 300.0;
    if (*p == L'.') {
        ++p;
        unsigned fraction = 0;
        while (*p >= L'0' && *p <= L'9') {
            scale *= 0.1;
            value += double(*p++ - L'0') * scale;
            if (++fraction > 6) return 300.0;
        }
        if (!fraction) return 300.0;
    }
    while (*p == L' ' || *p == L'\t') ++p;
    return !*p && std::isfinite(value) && value >= 120.0 && value <= 1800.0 ? value : 300.0;
}
inline bool galaxy_bool_value(const wchar_t* text, bool fallback) {
    if (!text) return fallback;
    while (*text == L' ' || *text == L'\t') ++text;
    const wchar_t value = *text;
    if (value != L'0' && value != L'1') return fallback;
    ++text;
    while (*text == L' ' || *text == L'\t') ++text;
    return !*text ? value == L'1' : fallback;
}
#ifdef _WIN32
// Include windows.h at file scope above this namespace, never inside it.
inline Settings read_galaxy_settings(const wchar_t* ini) {
    Settings out;
    if (!ini || !*ini) return out;
    wchar_t text[64]{};
    DWORD count = GetPrivateProfileStringW(L"kja", L"menu_galaxy_period_seconds", L"", text, 64, ini);
    if (count < 63) out.galaxy_period_seconds = kja_menuimpl03::galaxy_period_value(text);
    count = GetPrivateProfileStringW(L"kja", L"menu_galaxy_enabled", L"", text, 64, ini);
    if (count < 63) out.galaxy_enabled = kja_menuimpl03::galaxy_bool_value(text, true);
    count = GetPrivateProfileStringW(L"kja", L"menu_reduce_motion", L"", text, 64, ini);
    if (count < 63) out.reduce_motion = kja_menuimpl03::galaxy_bool_value(text, false);
    return out;
}
#endif

// Persist unwrapped angle for this menu lifetime; no frame-count/16s loop link. Re-entry creates a fresh epoch.
// Pausing/reduce-motion retains phase; resuming resets the timestamp baseline and cannot create a large angle jump.
class GalaxyClock {
    double last_ = 0, angle_ = 0;
    bool have_ = false;

public:
    double update(double monotonic_seconds, const Settings& s, bool active) {
        if (!std::isfinite(monotonic_seconds) || monotonic_seconds < 0 || !valid(s)) return angle_;
        if (!have_) {
            last_ = monotonic_seconds;
            have_ = true;
            return angle_;
        }
        if (monotonic_seconds < last_) {
            last_ = monotonic_seconds;
            return angle_;
        }
        const double dt = monotonic_seconds - last_;
        last_ = monotonic_seconds;
        if (active && s.galaxy_enabled && !s.reduce_motion) {
            // Long suspend/alt-tab is not rendered as a single huge turn.
            if (dt <= 1.0) angle_ = std::fmod(angle_ + dt * tau / s.galaxy_period_seconds, tau);
        }
        return angle_;
    }
    double angle() const { return angle_; }
};
struct Vec2 {
    double x, y;
};
struct Rect {
    double x, y, w, h;
};
struct Vertex {
    double x, y, u, v;
};
struct GalaxyDraw {
    std::array<Vertex, 4> vertices{}; // TL,TR,BR,BL conservative rotated bounds
    double fade_start_y = 0, fade_end_y = 0;
    bool visible = false;
};
inline Vec2 galaxy_uv(double x, double y, double width, double height, double angle) {
    const double t = 24.0 * tau / 360.0, c = std::cos(t), s = std::sin(t);
    const double dx = x - 760.0 * width / 1920.0, dy = y - 330.0 * height / 1080.0;
    const double diameter = 1150.0 * width / 1920.0;
    const double a = (c * dx + s * dy) / diameter, b = (-s * dx + c * dy) / (diameter * .4);
    return {.5 + std::cos(angle) * a - std::sin(angle) * b, .5 + std::sin(angle) * a + std::cos(angle) * b};
}
inline GalaxyDraw galaxy_draw(double width, double height, double angle, const Settings& settings) {
    GalaxyDraw d;
    if (!valid(settings) || !settings.galaxy_enabled || !std::isfinite(width) || !std::isfinite(height) ||
        width < 640 || height < 480 || width > 5120 || height > 2880 || !std::isfinite(angle))
        return d;
    const double diameter = 1150.0 * width / 1920.0, t = 24.0 * tau / 360.0;
    const double rx = (std::abs(std::cos(t)) + std::abs(std::sin(t)) * .4) * diameter * .5;
    const double ry = (std::abs(std::sin(t)) + std::abs(std::cos(t)) * .4) * diameter * .5;
    const double cx = 760.0 * width / 1920.0, cy = 330.0 * height / 1080.0;
    const std::array<Vec2, 4> p = {Vec2{cx - rx, cy - ry}, Vec2{cx + rx, cy - ry}, Vec2{cx + rx, cy + ry},
                                   Vec2{cx - rx, cy + ry}};
    for (std::size_t i = 0; i < p.size(); ++i) {
        auto uv = galaxy_uv(p[i].x, p[i].y, width, height, angle);
        d.vertices[i] = {p[i].x, p[i].y, uv.x, uv.y};
    }
    d.fade_start_y = 440.0 * height / 1080.0;
    d.fade_end_y = 640.0 * height / 1080.0;
    d.visible = true;
    return d;
}
inline double fog_fade(double y, const GalaxyDraw& d) {
    return std::fmax(0.0, std::fmin(1.0, (d.fade_end_y - y) / (d.fade_end_y - d.fade_start_y)));
}
// Match preview ImageChops.screen: decode sRGB storage as encoded UNORM here, perform this equation, and avoid a second
// sRGB decode/encode. This is a visual-reference mode, not a physically linear light equation.
inline double screen_blend(double backdrop, double galaxy, double alpha) {
    return backdrop + (1.0 - backdrop) * galaxy * alpha;
}
// Clamp-to-border transparent; never wrap out-of-disc UV. One radial mask is stored in e3_gal alpha. Multiply it by
// fog_fade exactly once, then blend.

struct Qualification {
    bool exact_exe_and_hook_bytes = false, ui_lifetime = false, transparent_model_pass = false;
    bool native_input_and_callbacks = false, typed_gui_roundtrip = false, screen_mapping = false;
    bool profile_admission = false, scene_calibration = false;
};
inline bool admitted(const Qualification& q) {
    return q.exact_exe_and_hook_bytes && q.ui_lifetime && q.transparent_model_pass && q.native_input_and_callbacks &&
           q.typed_gui_roundtrip && q.screen_mapping && q.profile_admission && q.scene_calibration;
}
enum class Pass {
    backdrop,
    galaxy,
    live_model_and_original_emitters,
    optional_drift_fog,
    gradient,
    focus,
    native_controls
};
constexpr std::array<Pass, 7> pass_order = {
    Pass::backdrop,           Pass::galaxy,   Pass::live_model_and_original_emitters,
    Pass::optional_drift_fog, Pass::gradient, Pass::focus,
    Pass::native_controls};
// A false qualification leaves the current native menu untouched. Do not hide its art or callbacks until the complete
// replacement is ready atomically.
} // namespace kja_menuimpl03
