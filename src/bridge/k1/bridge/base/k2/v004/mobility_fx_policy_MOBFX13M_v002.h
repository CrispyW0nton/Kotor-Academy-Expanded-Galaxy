#pragma once
// Pure (no Windows, no GL, no K2 calls), so the same header runs in the x86 bridge and in the offline fixtures. The
// native adapter is mobility_fx_native_MOBFX13M_v002.h. The default stride is 500 cm, clamp 400..800 cm; a resync frame
// emits no begin event; the 2DA check reads binary V2.b and text V2.0. The native clock is QPC.
//
// Input every K2 frame: JA's mobility word (pose slot 0 reserved[1], kja_mobfx_word_MOBFX13M_v001.h) plus identity and
// K2 gates. Output: a lens delta (vertical degrees, added after Force Speed's lens), screen weights (dash edge streaks,
// sprint vignette, optional speed lines), a sprint bob weight and dust events. JA keeps all motion; K2 keeps all rules.
// Nothing here changes either.
//
// Look (third person defaults), clearly not Force Speed (blue wash, 40/80 ms afterimages, +12 deg held, slowed world).
//  dash +5 deg lens punch: smoothstep up in 90 ms, ease-out down in 250 ms (whole punch 340 ms); warm-white radial edge streaks.
//         alpha 0.18 x (1 - t/160 ms)^2, heavier on the trailing side for B/L/R dashes; dust at the feet at begin and end.
//  sprint +3.5 deg lens eased in over 250 ms and out over 300 ms; a dark neutral vignette (corner alpha 0.10) following the sprint
//         weight; 1 cm vertical camera bob (third person, free and grounded boom only; one bob per stride/2 = 2.5 m by default).
// Comfort (hard clamps, independent of the ini): lens delta <= +6 deg, lens rate <= 60 deg/s, never past the 120 deg
// cap, dash visuals <= 340 ms, streak alpha <= 0.20 for <= 180 ms, vignette alpha <= 0.12, bob <= 1.5 cm, at most one
// dash punch per second. Every cue stops AT ONCE (no ease) on: pause, menu/GUI, focus loss, dialogue/cutscene/script,
// death, hand-back, classic cursor, identity/area/epoch change, a stale (> 250 ms), not-owned or untagged word, and
// (lens/screen/bob only) while Force Speed shows. A serial jump after a gap is latched, never replayed; one punch per
// single serial step.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../protocol/kja_mobfx_word_MOBFX13M_v001.h"

namespace kja_mobfx {
using kja_mobfx_word::Word;

// Hard comfort limits (also the ini clamp ranges).
constexpr float kMaxLensDeg = 6.f, kMaxRateDps = 60.f, kLensCapDeg = 120.f, kMaxDashMs = 340.f;
constexpr float kMaxStreakAlpha = .20f, kMaxStreakMs = 180.f, kMaxVignetteAlpha = .12f, kMaxBobCm = 1.5f,
                kMaxSpeedlineAlpha = .06f;
constexpr uint32_t kStaleMs = 250, kMinPunchGapMs = 1000;
constexpr float kMinBobStrideM = 4.f, kMaxBobStrideM = 8.f; // <= 5 Hz at the 13l sprint speed

struct Config {
    bool enabled = true;         // [kja] mobility_fx
    bool fov = true;             // mobility_fx_fov
    float dash_fov_deg = 5.f;    // mobility_fx_dash_fov_deg 0..6
    float dash_rise_ms = 90.f;   // mobility_fx_dash_rise_ms 40..150
    float dash_fall_ms = 250.f;  // mobility_fx_dash_fall_ms 120..(340 - rise)
    float sprint_fov_deg = 3.5f; // mobility_fx_sprint_fov_deg 0..5
    float sprint_in_ms = 250.f;  // mobility_fx_sprint_in_ms 100..600
    float sprint_out_ms = 300.f; // mobility_fx_sprint_out_ms 100..600
    float rate_dps = 60.f;       // mobility_fx_fov_rate_dps 10..60
    bool fp = false;             // mobility_fx_fp: first person gets lens/screen/bob (default off: FP look unchanged)
    float fp_scale = .5f;        // mobility_fx_fp_scale 0..1
    bool streak = true;          // mobility_fx_streak
    float streak_alpha = .18f;   // mobility_fx_streak_alpha 0..0.20
    float streak_ms = 160.f;     // mobility_fx_streak_ms 0..180
    bool edge_blur =
        false; // mobility_fx_edge_blur: not built (needs a framebuffer readback receipt under Diligent) -> always 0
    bool vignette = true;        // mobility_fx_vignette
    float vignette_alpha = .10f; // mobility_fx_vignette_alpha 0..0.12
    bool speedlines = false;     // mobility_fx_speedlines (16 faint lines while sprinting)
    bool bob = true;    // mobility_fx_bob (third person: the FPV01 CAM01 3P write, or CAM03; free grounded boom only)
    float bob_cm = 1.f; // mobility_fx_bob_cm 0..1.5
    float bob_stride_m = 5.f; // mobility_fx_bob_stride_cm / 100, 4.0..8.0 m: two bobs per stride
    bool dust = true;         // mobility_fx_dust
    uint32_t dust_row = 9250; // mobility_fx_dust_row (visualeffects.2da row label of the merged KJA_IMP_MOB_DUST row)
    bool breath = false;      // mobility_fx_breath: no assets -> always 0
    float breath_gain = .40f; // mobility_fx_breath_gain (parsed for the config line only)
    bool force_speed_yield = true; // mobility_fx_force_speed_yield
    bool comfort = false;          // mobility_fx_comfort: half lens, no streaks, no bob
    bool diagnostics = true;       // mobility_fx_diagnostics
};

template <class T> constexpr T clampv(T v, T lo, T hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
inline float finite_or(float v, float d) {
    return std::isfinite(v) ? v : d;
}
// Every ini value goes through here; NaN falls back to the default, the comfort limits always hold.
inline Config clamp(Config c) {
    const Config d{};
    c.dash_fov_deg = clampv(finite_or(c.dash_fov_deg, d.dash_fov_deg), 0.f, kMaxLensDeg);
    c.dash_rise_ms = clampv(finite_or(c.dash_rise_ms, d.dash_rise_ms), 40.f, 150.f);
    c.dash_fall_ms = clampv(finite_or(c.dash_fall_ms, d.dash_fall_ms), 120.f, 400.f);
    if (c.dash_rise_ms + c.dash_fall_ms > kMaxDashMs) c.dash_fall_ms = kMaxDashMs - c.dash_rise_ms;
    c.sprint_fov_deg = clampv(finite_or(c.sprint_fov_deg, d.sprint_fov_deg), 0.f, 5.f);
    c.sprint_in_ms = clampv(finite_or(c.sprint_in_ms, d.sprint_in_ms), 100.f, 600.f);
    c.sprint_out_ms = clampv(finite_or(c.sprint_out_ms, d.sprint_out_ms), 100.f, 600.f);
    c.rate_dps = clampv(finite_or(c.rate_dps, d.rate_dps), 10.f, kMaxRateDps);
    c.fp_scale = clampv(finite_or(c.fp_scale, d.fp_scale), 0.f, 1.f);
    c.streak_alpha = clampv(finite_or(c.streak_alpha, d.streak_alpha), 0.f, kMaxStreakAlpha);
    c.streak_ms = clampv(finite_or(c.streak_ms, d.streak_ms), 0.f, kMaxStreakMs);
    c.edge_blur = false;
    c.vignette_alpha = clampv(finite_or(c.vignette_alpha, d.vignette_alpha), 0.f, kMaxVignetteAlpha);
    c.bob_cm = clampv(finite_or(c.bob_cm, d.bob_cm), 0.f, kMaxBobCm);
    c.bob_stride_m = clampv(finite_or(c.bob_stride_m, d.bob_stride_m), kMinBobStrideM, kMaxBobStrideM);
    c.breath = false;
    c.breath_gain = clampv(finite_or(c.breath_gain, d.breath_gain), 0.f, 1.f);
    if (c.dust_row < 1000u || c.dust_row > 99999u) c.dust_row = d.dust_row;
    return c;
}

inline float smoothstep01(float u) {
    u = clampv(u, 0.f, 1.f);
    return u * u * (3.f - 2.f * u);
}
// Dash punch envelope 0..1 at t ms after the dash begin: smoothstep up over rise, ease-out quad down over fall, 0
// after.
inline float dash_envelope(float t, float rise, float fall) {
    if (!(t >= 0.f)) return 0.f;
    if (t < rise) return smoothstep01(t / rise);
    const float u = (t - rise) / fall;
    if (u >= 1.f) return 0.f;
    return (1.f - u) * (1.f - u); // ease-out quad of the fall: 1 - (1 - (1-u)^2)
}
// Streak alpha factor 0..1 at t ms after the begin: (1 - t/ms)^2.
inline float streak_envelope(float t, float ms) {
    if (!(t >= 0.f) || !(ms > 0.f) || t >= ms) return 0.f;
    const float u = 1.f - t / ms;
    return u * u;
}

// K2 gate bits (any bit = everything off at once). The bridge maps SPEEDFX13J's speed_terms into the low bits
// unchanged.
enum Gate : uint32_t {
    G_PLAYER = 1u << 0,
    G_FOCUS = 1u << 1,
    G_GUI = 1u << 2,
    G_PAUSE = 1u << 3,
    G_LOADING = 1u << 4,
    G_NO_WORLD = 1u << 5,
    G_SCENE = 1u << 6,
    G_MODULE = 1u << 7,
    G_NOT_REQUESTED = 1u << 8,
    G_NOT_ACTION = 1u << 9,
    G_OWNER = 1u << 10,
    G_DEAD = 1u << 11,
    G_UNKNOWN_OWNER = 1u << 13,
    G_CLASSIC = 1u << 16,
    G_JA_PAUSED = 1u << 17,
    G_JA_DEAD = 1u << 18,
    G_NO_JA = 1u << 19
};

struct Key {
    uint32_t player = 0, area = 0, epoch = 0, generation = 0, pose_epoch = 0;
    bool operator==(const Key& o) const {
        return player == o.player && area == o.area && epoch == o.epoch && generation == o.generation &&
               pose_epoch == o.pose_epoch;
    }
    bool operator!=(const Key& o) const { return !(*this == o); }
};

struct Frame {
    uint64_t now_ms = 0;
    bool present = false, owned = false,
         fresh = false; // pose slot 0 header read / KJA_POSE_JA_OWNED / qpc age <= 250 ms
    uint32_t word = 0;
    Key key;
    uint32_t gate = 0; // Gate bits
    bool first_person = false;
    bool force_speed = false; // kja_forcejka::tier > 0 or its weight > 0 (Force Speed owns the look)
    float speed_mps = 0.f;    // horizontal JA feet speed (bob phase)
};

enum class Why { none, off, absent, not_owned, stale, untagged, gated, arm, rearm, live, resync };
inline const char* why_name(Why w) {
    switch (w) {
        case Why::off: return "off";
        case Why::absent: return "absent";
        case Why::not_owned: return "not_owned";
        case Why::stale: return "stale";
        case Why::untagged: return "untagged";
        case Why::gated: return "gated";
        case Why::arm: return "arm";
        case Why::rearm: return "rearm";
        case Why::live: return "live";
        case Why::resync: return "resync";
        default: return "none";
    }
}

struct Events {
    bool dash_begin = false, dash_end = false, sprint_begin = false, punch = false;
    uint32_t dir = 0, dash_serial = 0;
};

struct Visual {
    float lens_deg = 0.f; // slewed lens delta to add (vertical degrees, before the first-person scale)
    float dash_deg = 0.f, sprint_deg = 0.f; // unslewed parts (diagnostics)
    float streak = 0.f;                     // streak alpha (already x streak_alpha)
    float vignette = 0.f;                   // vignette corner alpha
    float speedlines = 0.f;                 // speed line alpha
    float bob_m = 0.f;                      // bob amplitude in metres (x sprint weight)
    float bob_phase = 0.f;                  // radians
    float screen_scale = 1.f;               // first-person scale for the screen cues
    uint32_t dir = 0;                       // latest dash direction (streak side)
    bool first_person = false, yielded = false;
    Why why = Why::none;
};

struct Counters {
    uint32_t dashes = 0, punches = 0, sprints = 0, resyncs = 0, arms = 0, gated = 0, yields = 0, skipped_fast = 0;
};

struct State {
    bool armed = false;
    Key key;
    uint32_t dash_serial = 0, sprint_serial = 0;
    bool dashing = false, sprinting = false;
    bool punch_live = false;
    uint64_t punch_t0 = 0, last_punch = 0;
    bool any_punch = false;
    float sprint_p = 0.f; // linear sprint phase 0..1 (smoothstep -> weight)
    float lens_out = 0.f; // slewed lens delta
    uint64_t last_ms = 0;
    float walked_m = 0.f; // horizontal distance while the sprint weight is > 0 (bob phase)
    uint32_t dir = 0;
    Counters c;
    void zero_visual() {
        punch_live = false;
        sprint_p = 0.f;
        lens_out = 0.f;
        walked_m = 0.f;
    }
};

// One K2 frame. Ev receives this frame's events (dust, logs). Returns the visual to present this frame.
inline Visual step(State& s, const Frame& f, const Config& cfg, Events& ev) {
    ev = Events{};
    Visual v;
    const uint64_t dt_ms =
        s.last_ms && f.now_ms >= s.last_ms ? (f.now_ms - s.last_ms > 100 ? 100 : f.now_ms - s.last_ms) : 0;
    s.last_ms = f.now_ms;
    const Word w = kja_mobfx_word::decode(f.word);
    auto stop = [&](Why why) {
        s.armed = false;
        s.zero_visual();
        s.dashing = s.sprinting = false;
        v.why = why;
        return v;
    };
    if (!cfg.enabled) return stop(Why::off);
    if (!f.present) return stop(Why::absent);
    if (!f.owned) return stop(Why::not_owned);
    if (!f.fresh) return stop(Why::stale);
    if (!w.tagged) return stop(Why::untagged);
    if (f.gate) {
        ++s.c.gated;
        return stop(Why::gated);
    }
    if (!s.armed || s.key != f.key) { // latch: never replay a serial from before this identity was armed
        const bool rearm = s.armed;
        s.zero_visual();
        s.armed = true;
        s.key = f.key;
        s.dash_serial = w.dash_serial;
        s.sprint_serial = w.sprint_serial;
        s.dashing = w.dashing;
        s.sprinting = w.sprinting;
        s.dir = w.dir;
        ++s.c.arms;
        v.why = rearm ? Why::rearm : Why::arm;
        return v;
    }
    // Serials: exactly one step = one event; a larger jump (a hitch or a gap the gates did not see) is latched
    // silently.
    const uint32_t dd = kja_mobfx_word::serial_step(s.dash_serial, w.dash_serial);
    const uint32_t ds = kja_mobfx_word::serial_step(s.sprint_serial, w.sprint_serial);
    v.why = Why::live;
    const bool resync = dd > 1 || ds > 1; // A resync frame emits no begin event
    if (resync) {
        ++s.c.resyncs;
        v.why = Why::resync;
    }
    if (!resync && dd == 1 && w.dashing) {
        ev.dash_begin = true;
        ev.dir = w.dir;
        ev.dash_serial = w.dash_serial;
        ++s.c.dashes;
        if (!s.any_punch || f.now_ms - s.last_punch >= kMinPunchGapMs) {
            s.punch_live = true;
            s.punch_t0 = f.now_ms;
            s.last_punch = f.now_ms;
            s.any_punch = true;
            ev.punch = true;
            ++s.c.punches;
        } else
            ++s.c.skipped_fast;
    }
    if (dd == 0 && s.dashing && !w.dashing) {
        ev.dash_end = true;
        ev.dir = w.dir;
        ev.dash_serial = w.dash_serial;
    }
    if (!resync && ds == 1) {
        ev.sprint_begin = true;
        ++s.c.sprints;
    }
    s.dash_serial = w.dash_serial;
    s.sprint_serial = w.sprint_serial;
    s.dashing = w.dashing;
    s.sprinting = w.sprinting;
    s.dir = w.dir;

    // Envelopes (always advance, so a yield or first person does not freeze them).
    const float dtf = float(dt_ms);
    if (s.sprinting)
        s.sprint_p = clampv(s.sprint_p + dtf / cfg.sprint_in_ms, 0.f, 1.f);
    else
        s.sprint_p = clampv(s.sprint_p - dtf / cfg.sprint_out_ms, 0.f, 1.f);
    if (s.sprint_p < 1e-4f)
        s.sprint_p = 0.f;
    else if (s.sprint_p > 1.f - 1e-4f)
        s.sprint_p = 1.f; // float drift never leaves a residue
    const float sprint_w = smoothstep01(s.sprint_p);
    const float t = s.punch_live ? float(f.now_ms - s.punch_t0) : -1.f;
    if (s.punch_live && t >= cfg.dash_rise_ms + cfg.dash_fall_ms) s.punch_live = false;
    const float dash_k = s.punch_live ? dash_envelope(t, cfg.dash_rise_ms, cfg.dash_fall_ms) : 0.f;
    const float comfort = cfg.comfort ? .5f : 1.f;
    v.dash_deg = cfg.fov ? cfg.dash_fov_deg * dash_k * comfort : 0.f;
    v.sprint_deg = cfg.fov ? cfg.sprint_fov_deg * sprint_w * comfort : 0.f;
    float target = clampv(v.dash_deg > v.sprint_deg ? v.dash_deg : v.sprint_deg, 0.f, kMaxLensDeg);
    if (target < 1e-3f) target = 0.f;
    if (s.sprinting && f.speed_mps > 0.f && std::isfinite(f.speed_mps)) s.walked_m += f.speed_mps * dtf * .001f;
    if (sprint_w <= 0.f)
        s.walked_m = 0.f;
    else if (s.walked_m > 1000.f)
        s.walked_m = std::fmod(s.walked_m, cfg.bob_stride_m * .5f); // Phase-exact wrap

    // Force Speed owns lens and screen while it shows: yield at once (sounds and dust are JA / events and still play).
    if (cfg.force_speed_yield && f.force_speed) {
        s.lens_out = 0.f;
        v.yielded = true;
        ++s.c.yields;
        return v;
    }
    // Rate limit (comfort): the lens delta moves at most rate_dps; a punch reaches its peak a few ms after rise_ms.
    const float max_step = cfg.rate_dps * dtf * .001f;
    if (dt_ms == 0)
        s.lens_out = s.lens_out < target ? s.lens_out : target; // first frame never jumps up
    else if (target > s.lens_out)
        s.lens_out = (target - s.lens_out > max_step) ? s.lens_out + max_step : target;
    else
        s.lens_out = (s.lens_out - target > max_step) ? s.lens_out - max_step : target;
    v.first_person = f.first_person;
    if (f.first_person && !cfg.fp) return v; // first person untouched by default: no lens, screen or bob
    v.screen_scale = f.first_person ? cfg.fp_scale : 1.f;
    v.lens_deg = s.lens_out;
    v.dir = s.dir;
    if (cfg.streak && !cfg.comfort && s.punch_live)
        v.streak = cfg.streak_alpha * streak_envelope(t, cfg.streak_ms) * v.screen_scale;
    if (cfg.vignette) v.vignette = cfg.vignette_alpha * sprint_w * v.screen_scale;
    if (cfg.speedlines) v.speedlines = kMaxSpeedlineAlpha * sprint_w * v.screen_scale;
    if (cfg.bob && !cfg.comfort && !f.first_person) {
        v.bob_m = cfg.bob_cm * .01f * sprint_w;
        v.bob_phase = 6.2831853f * s.walked_m / (cfg.bob_stride_m * .5f);
    }
    return v;
}

// The lens the camera writes: base (already Force Speed's) + delta, never past the 120 deg cap and never below base.
inline float compose_lens(float base, float delta_deg) {
    if (!std::isfinite(base) || base <= 1.f || !std::isfinite(delta_deg) || delta_deg <= 0.f) return base;
    if (base >= kLensCapDeg) return base;
    const float d = delta_deg > kMaxLensDeg ? kMaxLensDeg : delta_deg;
    const float r = base + d;
    return r > kLensCapDeg ? kLensCapDeg : r;
}
// Vertical bob offset in metres for the third-person camera write (0 while the boom is shortened or reframed).
inline float bob_offset(const Visual& v, bool boom_free) {
    if (!boom_free || !(v.bob_m > 0.f)) return 0.f;
    const float a = v.bob_m > kMaxBobCm * .01f ? kMaxBobCm * .01f : v.bob_m;
    return a * std::sin(v.bob_phase);
}
// The free-boom test for the FPV01 CAM01 third-person write, which receives only JA's final camera (JA's CAM01 boom
// retracts at
// once on a hit and eases back out). boom_m = |camera - (feet + kBoomFocusM up)|. Free = within 6 % of the recent longest boom (the
// reference follows a longer boom at once and a shorter one with a 4 s time constant, so a lasting range change
// re-arms) and the boom not moving faster than 0.6 m/s. A gap > 250 ms re-seeds (not free that frame); a non-finite or
// < 0.3 m boom resets (not free).
constexpr float kBoomFocusM = 1.5f, kBoomFreeRatio = .94f, kBoomRelaxMs = 4000.f, kBoomMaxRateMps = .6f;
struct BoomGate {
    bool have = false;
    float ref = 0.f, last = 0.f;
    uint64_t last_ms = 0;
};
inline bool boom_free_step(BoomGate& g, float boom_m, uint64_t now_ms) {
    if (!std::isfinite(boom_m) || boom_m < .3f) {
        g = BoomGate{};
        return false;
    }
    if (!g.have || now_ms < g.last_ms || now_ms - g.last_ms > 250u) {
        g.have = true;
        g.ref = g.last = boom_m;
        g.last_ms = now_ms;
        return false;
    }
    const float dt = float(now_ms - g.last_ms);
    const float rate = dt > 0.f ? std::fabs(boom_m - g.last) / (dt * .001f) : 0.f;
    if (boom_m >= g.ref)
        g.ref = boom_m;
    else
        g.ref -= (g.ref - boom_m) * (dt >= kBoomRelaxMs ? 1.f : dt / kBoomRelaxMs);
    if (dt > 0.f) {
        g.last = boom_m;
        g.last_ms = now_ms;
    }
    return boom_m >= kBoomFreeRatio * g.ref && rate <= kBoomMaxRateMps;
}
// Bob gain 0..1: up over 150 ms while free, down over 60 ms when not (no pop when the boom closes or the feet leave the
// ground).
inline float bob_gain_step(float gain, bool free, float dt_ms) {
    if (!std::isfinite(gain)) gain = 0.f;
    if (!(dt_ms > 0.f)) return clampv(gain, 0.f, 1.f);
    return clampv(gain + (free ? dt_ms / 150.f : -dt_ms / 60.f), 0.f, 1.f);
}

// Streak weight per wedge: 1.0 on the trailing side, 0.4 on the leading side (F dash: all 1.0). Screen x right, y up. L
// dash (moving left): the world streams right, trailing side = right; R mirrored; B: trailing side = bottom (ground).
inline float streak_side_weight(uint32_t dir, float cx, float cy) {
    float tx = 0.f, ty = 0.f;
    switch (dir & 3u) {
        case kja_mobfx_word::D_L: tx = 1.f; break;
        case kja_mobfx_word::D_R: tx = -1.f; break;
        case kja_mobfx_word::D_B: ty = -1.f; break;
        default: return 1.f;
    }
    const float d = tx * cx + ty * cy; // cx, cy = unit wedge direction
    return .4f + .6f * (d + 1.f) * .5f;
}
// Vignette alpha at a screen point (u, v in -1..1, aspect-free; corners r = 1): 0 inside r = 0.55, corner alpha at the
// corners.
inline float vignette_alpha_at(float corner_alpha, float u, float v) {
    const float r = std::sqrt((u * u + v * v) * .5f);
    return corner_alpha * smoothstep01((r - .55f) / (1.f - .55f));
}

// Minimal 2DA V2.b row-label scan (the merged visualeffects.2da in Override): true when a row named row_label exists
// and its "label" column equals label_value. Bounds-checked; any malformed byte = false.
inline bool twoda_has_row(const unsigned char* b, size_t n, const char* row_label, const char* label_value) {
    if (!b || n < 13 || std::memcmp(b, "2DA V2.b\n", 9) != 0) return false;
    size_t p = 9, cols = 0, label_col = size_t(-1), start = p;
    for (; p < n && b[p] != 0; ++p) {
        if (b[p] == '\t') {
            if (p - start == 5 && std::memcmp(b + start, "label", 5) == 0) label_col = cols;
            ++cols;
            start = p + 1;
        }
    }
    if (p >= n || !cols || label_col == size_t(-1)) return false;
    ++p;
    if (p + 4 > n) return false;
    const uint32_t rows =
        uint32_t(b[p]) | uint32_t(b[p + 1]) << 8 | uint32_t(b[p + 2]) << 16 | uint32_t(b[p + 3]) << 24;
    p += 4;
    if (rows > 100000u) return false;
    size_t hit = size_t(-1), rl = std::strlen(row_label);
    for (uint32_t r = 0; r < rows; ++r) {
        start = p;
        while (p < n && b[p] != '\t') ++p;
        if (p >= n) return false;
        if (p - start == rl && std::memcmp(b + start, row_label, rl) == 0 && hit == size_t(-1)) hit = r;
        ++p;
    }
    const size_t cells = size_t(rows) * cols;
    if (p + cells * 2 + 2 > n) return false;
    const size_t offs = p;
    p += cells * 2;
    const size_t size = size_t(b[p]) | size_t(b[p + 1]) << 8;
    p += 2;
    if (p + size > n || hit == size_t(-1)) return false;
    const size_t k = offs + (hit * cols + label_col) * 2;
    const size_t o = size_t(b[k]) | size_t(b[k + 1]) << 8;
    if (o >= size) return false;
    const size_t lv = std::strlen(label_value);
    return o + lv < size && std::memcmp(b + p + o, label_value, lv) == 0 && b[p + o + lv] == 0;
}
// K2 also loads a text 2DA: "2DA V2.0", a default line, the column line, then "<row label> <cells...>" lines; cells are
// blank/tab separated, a "quoted" cell is one token. Bounded; a missing label column or short row = false.
inline const char* twoda_format(const unsigned char* b, size_t n) {
    if (b && n >= 9 && std::memcmp(b, "2DA V2.b\n", 9) == 0) return "V2.b";
    if (b && n >= 8 && std::memcmp(b, "2DA V2.0", 8) == 0) return "V2.0";
    return "unknown";
}
inline size_t twoda_token(const unsigned char* b, size_t& p, size_t end, size_t& len) {
    while (p < end && (b[p] == ' ' || b[p] == '\t' || b[p] == '\r')) ++p;
    if (p >= end) {
        len = 0;
        return p;
    }
    if (b[p] == '"') {
        const size_t s = ++p;
        while (p < end && b[p] != '"') ++p;
        len = p - s;
        if (p < end) ++p;
        return s;
    }
    const size_t s = p;
    while (p < end && b[p] != ' ' && b[p] != '\t' && b[p] != '\r') ++p;
    len = p - s;
    return s;
}
inline bool twoda_text_has_row(const unsigned char* b, size_t n, const char* row_label, const char* label_value) {
    if (!b || n < 8 || std::memcmp(b, "2DA V2.0", 8) != 0) return false;
    const size_t rl = std::strlen(row_label), lv = std::strlen(label_value);
    size_t p = 0, line = 0, label_col = size_t(-1);
    while (p < n) {
        size_t end = p;
        while (end < n && b[end] != '\n') ++end;
        size_t q = p, len = 0;
        if (line == 2) {
            for (size_t col = 0;; ++col) {
                const size_t s = twoda_token(b, q, end, len);
                if (!len) break;
                if (len == 5 && std::memcmp(b + s, "label", 5) == 0) {
                    label_col = col;
                    break;
                }
            }
            if (label_col == size_t(-1)) return false;
        } else if (line > 2) {
            const size_t s = twoda_token(b, q, end, len);
            if (len == rl && std::memcmp(b + s, row_label, rl) == 0)
                for (size_t col = 0;; ++col) {
                    size_t l2 = 0;
                    const size_t s2 = twoda_token(b, q, end, l2);
                    if (!l2) return false;
                    if (col == label_col) return l2 == lv && std::memcmp(b + s2, label_value, lv) == 0;
                }
        }
        ++line;
        p = end + 1;
    }
    return false;
}
inline bool twoda_any_has_row(const unsigned char* b, size_t n, const char* row_label, const char* label_value) {
    return twoda_has_row(b, n, row_label, label_value) || twoda_text_has_row(b, n, row_label, label_value);
}

} // namespace kja_mobfx
