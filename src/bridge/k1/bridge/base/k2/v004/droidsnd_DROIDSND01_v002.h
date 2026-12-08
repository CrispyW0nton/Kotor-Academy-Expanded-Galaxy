#pragma once
// Pure policy, no Windows or native calls; the native adapter is droidsnd_native_DROIDSND01_v002.h.
//
// Native facts. [M] = measured in code/data, [A] = assumed.
//  [M] A droid's servo is ONE looping 3D sound per client creature (+0x448), built from footstepsounds.Rolling (T3: row 8
//      fs_wheel_drdslow; G0-T0 and the Remote: row 9 fs_floatdroid; PitchOffset 0.3).
//  [M] UpdateRollingSound 0x0077FB10 (last call of CSWCCreature::Update, site 0x007672C2) plays it while the client animation
//      +0x48 is walk/walkinj/stealth (0x2712/0x2713/0x276D/0x2795 -> pitch 1.0) or run/runinj (0x2714/0x276E -> 1.0 + PitchOffset)
//      and stops it for every other ID, idle included.
//  [M] The player's client animation comes from UpdateDirectMovementAnimation 0x00776FE0 (site 0x00766A8F), which CSWCCreature:.
//      Update skips for a dialogue participant (0x00766A68 IsCurrentDialogParticipant -> UpdateIdleAnimationState 0x007675B0).
//      UpdateIdleAnimationState leaves a moving animation in place when server player +0x11B0 == 0 (0x007675E7). So a walk/run
//      ID left on the body at a dialogue/cutscene handback can stay, and the native servo then plays under the scene.
//  [M] The animator's own stand transition (0x007778DD): +0x4C = 1.0, idle = SelectIdleAnimation 0x007759B0 (0x2711 combat.
//      0x276C injured, else 10000), +0x3D4 = idle, SetAnimation (vtable +0x9C = 0x007ED9A0, ret 0xC)(idle, 0, 0).
//      exactly this to hand the body back with the animation K2 itself would pick at zero speed.
//  [M] The animator refuses to animate when the server player IsDead (vtable +0x94), is party-controlled with HP <= 0, or
//      GetIsDebilitated 0x006DAA00 (status subtype not 0/1/0x10: stun, paralysis, sleep, choke,...; or controlled HP < 1).
//  [M] Stealth without feat 0xC5 (+0x2EC bit 0, HasFeat 0x0084A1D0 on +0x310): forward speed clamped to the walk rate and the ID
//      is 0x2795 for both families, so the native servo is always pitch 1.0 in stealth.
//  [M] animations.2da (Override, 582 rows): Pause = 1 for pause1/2/3, pauseinj, pausestl, pausesh/brd/trd/psn, cpause1/2, choke.
//      die/dead/kd/sleep/paralyzed/getupdead are Pause 0 and not locomotion.
//  [A] In JKA Live K2's camera-relative control feeds the animator v = 0, so K2 holds the idle while JA moves the body and the
//      native switch stops the servo every frame.
//      moving body play it.
#include <cmath>
#include <cstdint>
#include <cstring>
namespace kja_droidsnd2 {
enum class Mode : int { stop = -1, walk = 0, run = 1 };
enum class Kind : uint8_t { none = 0, loop = 1, steps = 2 };
inline const char* mode_name(Mode m) {
    return m == Mode::walk ? "walk" : m == Mode::run ? "run" : "stop";
}
inline const char* kind_name(Kind k) {
    return k == Kind::loop ? "loop" : k == Kind::steps ? "steps" : "none";
}
struct Config {
    bool enabled = true; // [kja] droidsnd01
    bool anim_feed = false;
    // player, so the HK-47/step-droid path and the K2 walk/run animation feed are opt-in
    bool anim_gate = true; // [kja] droidsnd01_anim_gate (0 = drop only the client-animation class gate below)
    float start_mps =
        1.0f; // native deadzone: |v| <= 1.0 is standing (CSWPlayerControlCamRelative::Update, double 0x00986B50)
    float stop_mps = 1.0f;
    float stop_hold_ms =
        120.f; // [kja] droidsnd01_stop_hold_ms; NOT native: JA dips shorter than this keep the servo running
    float run_fraction = 0.6f;  // native: run family when v > DriveMaxSpeed * 0.6 (float 0x00A10658)
    float run_band_mps = 0.25f; // NOT native: leave the run family only below the threshold minus this band
    float stale_ms = 250.f;     // frame state older than this: the hook hands the body back (restore) itself
};
inline bool finite_positive(float v) {
    return std::isfinite(v) && v > 0.f;
}
inline float sanitize_speed(float v) {
    return std::isfinite(v) && v > 0.f ? v : 0.f;
}
inline float planar_speed(float x, float y) {
    return sanitize_speed(std::sqrt(x * x + y * y));
}
inline float run_threshold(float drive_max_speed, float fallback_run_rate, const Config& c) {
    float m = finite_positive(drive_max_speed)     ? drive_max_speed
              : finite_positive(fallback_run_rate) ? fallback_run_rate
                                                   : 5.4f;
    return m * c.run_fraction;
}
inline Mode native_mode(uint16_t anim) {
    switch (anim) {
        case 0x2712:
        case 0x2713:
        case 0x276d:
        case 0x2795: return Mode::walk;
        case 0x2714:
        case 0x276e: return Mode::run;
        default: return Mode::stop;
    }
}
inline bool locomotion(uint16_t anim) {
    return native_mode(anim) != Mode::stop;
}
inline Kind classify(int footsteptype, const char* rolling) {
    if (rolling && rolling[0] && strcmp(rolling, "****")) return Kind::loop;
    return footsteptype >= 0 ? Kind::steps : Kind::none;
}
inline float pitch(Mode m, float pitch_offset) {
    return m == Mode::run ? 1.f + (std::isfinite(pitch_offset) ? pitch_offset : 0.f) : 1.f;
}
struct Plan {
    bool override_loop = false, feed_anim = false;
};
inline Plan plan(bool has_rolling_source, bool droid_family, bool pose_mapped, const Config& c) {
    Plan p;
    if (!c.enabled) return p;
    p.override_loop = has_rolling_source;
    p.feed_anim = c.anim_feed && droid_family && !pose_mapped;
    return p;
}
// K2 state gates ----
// Hard gates stop the servo at once (no debounce) and feed the animator 0. Order = log priority.
enum class Gate : uint8_t {
    none = 0,
    paused,
    menu,
    scene,
    ja_dead,
    stale,
    ja_idle,
    k2_dead,
    k2_debilitated,
    k2_held,
    k2_knockdown,
    k2_dialog_anim,
    k2_busy_anim,
    count
};
inline const char* gate_name(Gate g) {
    switch (g) {
        case Gate::none: return "none";
        case Gate::paused: return "paused";
        case Gate::menu: return "menu";
        case Gate::scene: return "scene";
        case Gate::ja_dead: return "ja_dead";
        case Gate::stale: return "stale";
        case Gate::ja_idle: return "ja_idle";
        case Gate::k2_dead: return "k2_dead";
        case Gate::k2_debilitated: return "k2_debilitated";
        case Gate::k2_held: return "k2_held";
        case Gate::k2_knockdown: return "k2_knockdown";
        case Gate::k2_dialog_anim: return "k2_dialog_anim";
        case Gate::k2_busy_anim: return "k2_busy_anim";
        default: return "?";
    }
}
// Bridge-side state + K2-side state (sampled natively on the game thread).
struct GateInput {
    bool paused = false; // host.paused: K2 client pause mask
    bool menu = false;   // host.gui: GUI, pause menu, party screen, loading
    bool scene = false;  // k2_scripted_scene: server/client dialogue, cutscene, movie, stunt, approach
    bool ja_dead = false;
    bool peer = false;         // fresh JA link (RUNNING, age <= KJA_STALE_MS, not dead, valid pose)
    bool ja_idle = false;      // KJA_JA_PAUSED or KJA_JA_FOLLOWING (JA is not simulating the player)
    bool k2_held = false;      // Stun-family effect on the K2 player (stun_player_held)
    bool k2_knockdown = false; // Knockdown effect on the K2 player (Force push / knockdown powers)
    bool k2_sampled = false;   // the native K2 sample below is valid
    bool k2_dead = false;      // server player IsDead (vtable +0x94)
    bool k2_debilitated =
        false; // GetIsDebilitated(server player, 0): stun/paralysis/sleep/choke/... Or controlled HP < 1
    bool k2_dialog_anim = false; // AnimationDialog(+0x48)
    bool k2_free_anim = true;    // free_anim(+0x48,...) below
};
// The stand IDs K2's own animator/idle code picks (SelectIdleAnimation and its aliases 0x27A4/0x27A5) and the head-turn
// fidgets (0x2745/0x2746 -> hturnl/hturnr rows 11/10) never mean "K2 is busy": with them K2 simply thinks the player
// stands.
inline bool stand_id(uint16_t a) {
    return a == 10000 || a == 0x2711 || a == 0x276c || a == 0x27a4 || a == 0x27a5 || a == 0x2745 || a == 0x2746;
}
constexpr uint16_t k_choke =
    0x27a6; // animations row 72 choke: Pause = 1 in the 2DA, but a Force choke on the player is never "free"
// Free = locomotion, the animator's current idle pick, a stand ID, or any Animations.Pause row (native AnimationPause).
// Anything else (die/dead, kd/getup, sleep, paralyzed, choke, casts, scripted PlayAnimation, flourishes, item use)
// means K2 is playing its own animation, and native K2 stops the servo for it.
inline bool free_anim(uint16_t anim, uint16_t idle_pick, bool pause_row) {
    if (anim == k_choke) return false;
    return locomotion(anim) || anim == idle_pick || stand_id(anim) || pause_row;
}
inline Gate gate_of(const GateInput& g, const Config& c) {
    if (g.paused) return Gate::paused;
    if (g.menu) return Gate::menu;
    if (g.scene) return Gate::scene;
    if (g.ja_dead) return Gate::ja_dead;
    if (!g.peer) return Gate::stale;
    if (g.ja_idle) return Gate::ja_idle;
    if (g.k2_sampled) {
        if (g.k2_dead) return Gate::k2_dead;
        if (g.k2_debilitated) return Gate::k2_debilitated;
    }
    if (g.k2_held) return Gate::k2_held;
    if (g.k2_knockdown) return Gate::k2_knockdown;
    if (g.k2_sampled) {
        if (g.k2_dialog_anim) return Gate::k2_dialog_anim;
        if (c.anim_gate && !g.k2_free_anim) return Gate::k2_busy_anim;
    }
    return Gate::none;
}
// Gates that change nothing on the K2 side while they last (the game is paused or a menu is up): the servo stops, but
// the body's animation is left alone (K2 is not updating it). Every other gate also hands a fed walk/run back to K2's
// idle.
inline bool restores_on_gate(Gate g) {
    return g != Gate::none && g != Gate::paused && g != Gate::menu;
}
// gait ----
struct Gait {
    Mode mode = Mode::stop;
    float below_ms = 0.f;
    // forced: a hard gate (immediate stop). walk_only: native stealth (0x2795 for both families, pitch 1.0).
    Mode update(float speed, float dt_ms, float run_at, bool forced, const Config& c, bool walk_only = false) {
        speed = sanitize_speed(speed);
        if (!std::isfinite(dt_ms) || dt_ms < 0.f) dt_ms = 0.f;
        if (dt_ms > 1000.f) dt_ms = 1000.f;
        if (!finite_positive(run_at)) run_at = 5.4f * c.run_fraction;
        if (forced) {
            mode = Mode::stop;
            below_ms = 0.f;
            return mode;
        }
        if (mode == Mode::stop) {
            below_ms = 0.f;
            if (speed > c.start_mps) mode = speed > run_at ? Mode::run : Mode::walk;
        } else if (speed <= c.stop_mps) {
            below_ms += dt_ms;
            if (below_ms >= c.stop_hold_ms) {
                mode = Mode::stop;
                below_ms = 0.f;
            }
        } else {
            below_ms = 0.f;
            if (mode == Mode::walk && speed > run_at)
                mode = Mode::run;
            else if (mode == Mode::run && speed <= run_at - c.run_band_mps)
                mode = Mode::walk;
        }
        if (walk_only && mode == Mode::run) mode = Mode::walk;
        return mode;
    }
    void reset() {
        mode = Mode::stop;
        below_ms = 0.f;
    }
};
inline float feed_velocity(Mode m, float speed, float run_at, const Config& c) {
    speed = sanitize_speed(speed);
    if (!finite_positive(run_at)) run_at = 5.4f * c.run_fraction;
    if (m == Mode::stop) return 0.f;
    if (m == Mode::walk) {
        const float lo = c.start_mps < run_at ? c.start_mps : run_at * .5f;
        return speed < lo ? lo : speed > run_at ? run_at : speed;
    }
    const float hi = run_at + 0.01f;
    return speed > hi ? speed : hi;
}
// The body needs its native stand animation back when DROIDSND01 fed it into a walk/run family that is still on it.
inline bool restore_needed(bool fed_moving, uint16_t anim) {
    return fed_moving && locomotion(anim);
}
// After a hand-back whose restore did not take (SetAnimation refused), keep the native servo off while the fed walk/run
// ID is still on the body and K2's own control has not written a velocity (+0x3C8). K2's animator running or any other
// ID ends it.
inline bool guard_holds(uint16_t anim, float k2_forward) {
    return locomotion(anim) && !(std::isfinite(k2_forward) && k2_forward != 0.f);
}
struct Counters {
    uint32_t starts = 0, stops = 0, switches = 0;
};
inline void count(Counters& k, int playing_before, int mode_before, int playing_after, int mode_after) {
    if (!playing_before && playing_after)
        ++k.starts;
    else if (playing_before && !playing_after)
        ++k.stops;
    else if (playing_before && playing_after && mode_before != mode_after)
        ++k.switches;
}
} // namespace kja_droidsnd2
