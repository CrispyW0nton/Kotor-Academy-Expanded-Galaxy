#include "fp_body_states_FP10_v001.h"
#include "fp_human_body_actions_FPHUMAN_v001.h"
#include "fp_super_contract_FPSUPER2_v001.h"
// Drop-in replacement for flourish_FLOURISH03_v001.h (same namespace; never include both). The bridge switches its
// include and passes the player's loadout to start_direct (research/flourish04_v001/locked_changes_v001.md). Until then
// this file is not compiled anywhere, so the running M1 build is unaffected.
//  - In Live the custom-animation patch defers X (live_x=defer) and FLOURISH03 played K2's stock g?w1 row, so his kpm_*
//    flourishes and their sound never appeared in Live (every live lease logged name=g2w1).
//  - FLOURISH04 plays the custom-animation patch's own clip for the same weapon profile (single lightsaber, single
//    one-handed blade, single pistol) by name on the body Gob with the same 0x4B native priority playback, falls back
//    to the stock row when the body chain lacks the clip, and plays the saber clip's K2 one-shot sound.
//  - Yaw: the body root followed the live JA body yaw at every blend weight, so a JA turn on input release (+44.8 deg
//    in one frame, kja_bridge.log.20261005_100030 frame 19649) rotated the still-flourishing body. The root now freezes
//    while K2's clip is visible and blends back to JA by the JA weight.
// Persistent native standing clip, evaluated-motion confirmation. See cards/FLOURISH03_report.md and retained
// 004E3270/004E1D40 evidence.
#pragma once
//  - keymap.2da row 42 "Flourish" (label action242, key X) reaches the client input switch 0x007B12C0 as event 0xF2. On
//    key-down it loads ecx = *(*(0x00A1B4A4)+4) (CClientExoApp) and calls 0x007408A0, which forwards to 0x0079F430 on
//    CClientExoApp+4 (the internal client).
//  - 0x0079F430: returns while the client creature's cooldown cc+0x464 > 0 (set to 1000 at its end); skips wield types
//    1 and 8 (anim base +0xC5); ignites the saber items with 0x007FE6C0(1,0,1,0) (quiet=0); sets the server combat
//    state
//    0x0057A560(1,2,0) (creature +0x520 = 1); then, when the CSWPlayerControlCamRelative at internal+0x2A0 (vtable
//    0x009A4818, move axes +0x10/+0x14 tested by 0x00740AC0) reports movement, it plays 0x27AD as an OVERLAY
//    (animations.2da G2F1/G3F1/G4F1/g5f1.. "Wield_Melee_To_Melee", overlay=1: upper-body flourish over the run cycle).
//    otherwise it queues 0x27AE (g2w1/g3w1/g4w1.. "Wield_Idle_To_Melee", fireforget, stationary, 1.5 s in the
//    supermodels) on the client creature with 0x007EFC40(0x27AE, 1500, 1.0f, 0, 0).
//  - IsAnimationPlaying: anim base cc+0x68, vtable slot 0x4C = 0x00860AC0 (anim id -> animations.2da name through slot
//    0x40 = 0x00860700 -> Gob query > 0; returns 0/1 in eax, ret 4). 0x007680A0 uses it the same way.
#ifndef KJA_FLOURISH02_OFFLINE
#include <windows.h>
#endif
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <string_view>
#ifndef KJA_FLOURISH02_OFFLINE
#include "saber_gate_v004u.h"
#endif

namespace kja_flourish {
constexpr bool saber_weapon(uint32_t cls) {
    return cls == KJA_W_SABER || cls == KJA_W_SHORT || cls == KJA_W_STAFF;
}
constexpr bool melee_weapon(uint32_t cls) {
    return saber_weapon(cls) || cls == KJA_W_MELEE || cls == KJA_W_MELEE_STAFF;
}
constexpr bool melee_loadout(uint32_t right, uint32_t left) {
    return (melee_weapon(right) || melee_weapon(left)) && (right == KJA_W_NONE || melee_weapon(right)) &&
           (left == KJA_W_NONE || melee_weapon(left));
}
// Only sabers require a specific wield family here. Leave other melee to the engine's existing mapped row, including
// two-handed and dual melee.
constexpr int saber_wield(uint32_t right, uint32_t left) {
    if (!saber_weapon(right) && !saber_weapon(left)) return 0;
    if (right == KJA_W_STAFF || left == KJA_W_STAFF) return 3;
    return right != KJA_W_NONE && left != KJA_W_NONE ? 4 : 2;
}
// Authored draw_weapon times measured on the shipped 1.5 s stock clips.
constexpr float stock_saber_ignite_cue(std::string_view clip, float length) {
    if (!(length > 1.49f && length < 1.51f)) return 0.f;
    if (clip == "g4w1") return .300f;
    if (clip == "g3w1") return .533333f;
    if (clip == "g2w1") return .266667f;
    return 0.f;
}
constexpr bool confirmed_manual_draw(bool before, bool after, bool manual) {
    return manual && !before && after;
}
struct DrawIdentity {
    uint32_t player = 0, area = 0, revision = 0, right = 0, left = 0;
    constexpr bool matches(const DrawIdentity& other) const {
        return player == other.player && area == other.area && revision == other.revision && right == other.right &&
               left == other.left;
    }
};
// Without HOLSTER13S1, a draw goes over the existing request/ack path to JA.
struct DrawIntent {
    DrawIdentity identity{};
    uint64_t sent = 0;
    bool pending = false;
    constexpr bool sample(const DrawIdentity& current, uint64_t now, uint64_t window, bool eligible, bool request,
                          bool acknowledged_drawn) {
        if (!eligible || (pending && (!identity.matches(current) || now < sent || now - sent > window)))
            pending = false;
        if (eligible && request && !acknowledged_drawn) {
            identity = current;
            sent = now;
            pending = true;
        }
        if (!pending || !acknowledged_drawn) return false;
        pending = false;
        return true;
    }
};

enum Phase : int { idle = 0, pending = 1, blend_in = 2, hold = 3, blend_out = 4 };
inline const char* phase_name(int p) {
    static const char* n[] = {"idle", "pending", "in", "hold", "out"};
    return p >= 0 && p < 5 ? n[p] : "?";
}
enum Request : int { req_none = 0, req_native = 1, req_resync = 2 };
constexpr bool wait_for_saber_cue(int phase, bool draw, bool seen, float cursor, float cue) {
    return draw && (phase == pending || ((phase == blend_in || phase == hold) && cue > 0.f && (!seen || cursor < cue)));
}
struct Config {
    bool enabled = true, ignite = true; // [kja] flourish, flourish_ignite
    bool running = true;                // [kja] flourish_run: sparse native upper clip over JA locomotion
    double in_s = .2, out_s = .25,
           length_s = 1.5;     // [kja] flourish_in_ms, flourish_out_ms, flourish_ms (K2 g?w1 = 1.5 s)
    double settle_s = 1.5;     // pending: bounded wait for JA ground friction; old .45s could drop running presses
    double confirm_s = .3;     // K2 animation must be seen playing within this time, else blend back
    float settle_speed = .05f; // m/s: nearly stopped; prevent a stationary K2 clip sliding on JA motion
    // [kja] flourish_custom: 0 = stock g?w1 row (FLOURISH03), 1 = the custom patch's sparse *_upper clip over K2's
    // ready base, 2 = the full-body kpm_* clip.
    int custom = 1;
    bool custom_alt = true;   // [kja] flourish_custom_alt: 1-in-2 alternate (kpm_flurry2*, ~6 s) as in KOTOR mode
    bool custom_audio = true; // [kja] flourish_custom_audio: saber clip sound through K2's CExoSound one-shot
    bool fp_block_stock =
        true; // [kja] flourish_fp_block_third_person: first person + blaster plays a first-person clip or nothing
    double max_s = 8.0;    // [kja] flourish_max_ms: hard cap on a custom clip's hold (the alternate is 6.0 s)
    bool draw_free = true; // [kja] flourish_draw_free (DRAWMOVE53): a draw flourish never roots the player
};
struct Input {
    double t = 0;
    bool active = false, x_edge = false, cancel_edge = false, grounded = false;
    float speed = 0;
    int playing = -1;
    bool run_ok = false, moving = false, attack_edge = false, draw_edge = false;
    bool move_input = false, attack_input = false;
}; // Movement intent (keys or stick); a real attack press (no JA weapon timer)
struct Machine {
    int phase = idle;
    double t_press = 0, t_start = 0, t_out = 0, t_seen = 0;
    float w = 1.f, w_from = 1.f;
    bool anim_seen = false;
    int seen_id = 0;
    uint32_t queued = 0; // extra physical X edges, played after this blend completes
    uint32_t started = 0, cancelled = 0, skipped = 0, refused = 0, early = 0;
    bool upper = false, draw = false;
    // JA keys and mouse buttons (not mouse look) are withheld from JA while K2 plays: the JA player stands still.
    bool withhold() const {
        return !upper && (phase == pending || phase == blend_in || phase == hold || (phase == blend_out && queued));
    }
};
inline float smooth(double x) {
    if (!(x > 0)) return 0.f;
    if (x >= 1) return 1.f;
    return float(x * x * (3 - 2 * x));
}
// The JA share most recently computed by weight. The bridge calls weight for the render frame immediately before
// takeover, so flourish_gob_yaw sees this frame's crossfade weight.
inline float last_weight = 1.f;
// JA share of the body pose at time t (seconds): 1 = JA solve, 0 = K2's own animation.
inline float weight_of(const Machine& m, const Config& c, double t) {
    switch (m.phase) {
        // The crossfade starts when K2's animation is first seen playing, not at the key press. Before that the K2 body has
        // no animation of its own, so a falling JA weight showed K2's bind pose (arms out) for ~0.5 s whenever K2 queued
        // the flourish late or not at all.
        case blend_in: return m.anim_seen ? 1.f - smooth((t - m.t_seen) / c.in_s) : 1.f;
        case hold: return 0.f;
        case blend_out: return m.w_from + (1.f - m.w_from) * smooth((t - m.t_out) / c.out_s);
        default: return 1.f;
    }
}
// Same value as FLOURISH03's weight; also remembered for the root yaw latch.
inline float weight(const Machine& m, const Config& c, double t) {
    const float r = weight_of(m, c, t);
    last_weight = m.upper ? 1.f : r;
    return r;
}
inline void begin_out(Machine& m, const Config& c, double t) {
    m.w_from = weight(m, c, t);
    m.t_out = t;
    m.phase = blend_out;
}
inline void reset(Machine& m) {
    m.phase = idle;
    m.w = m.w_from = 1.f;
    m.anim_seen = false;
    m.seen_id = 0;
    m.queued = 0;
    m.upper = m.draw = false;
}
// Pure state machine (no native access). The caller performs req_native (call_native, then started) and req_resync
// (blade back to the JA state after K2's flourish ignite).
inline int step(Machine& m, const Config& c, const Input& in) {
    int req = req_none;
    if (!c.enabled || !in.active) {
        if (m.phase != idle) {
            const bool k2_played = m.phase >= blend_in;
            reset(m);
            if (k2_played) req |= req_resync;
        }
        return req;
    }
    if (in.x_edge && m.phase != idle && m.queued != UINT32_MAX) ++m.queued;
    if (in.playing > 0 && m.phase >= blend_in) {
        if (!m.anim_seen) m.t_seen = in.t;
        m.anim_seen = true;
        m.seen_id = in.playing;
    }
    // A draw flourish never roots the player: with an upper clip for the loadout it plays over JA's own movement,
    // standing or moving, and JA's own draw timer does not cancel it; a loadout that only has a full-body draw clip
    // plays it from a standstill and any movement input ends it.
    const bool atk = m.draw && c.draw_free ? in.attack_input : in.attack_edge;
    const bool free_move = m.draw && c.draw_free && in.move_input;
    switch (m.phase) {
        case idle:
            if (in.x_edge) {
                m.phase = pending;
                m.t_press = in.t;
                m.anim_seen = false;
                m.seen_id = 0;
                m.draw = in.draw_edge;
                m.upper = c.running && in.run_ok && (in.draw_edge ? c.draw_free : in.moving);
                if (!m.draw && c.running && in.moving && in.attack_edge) {
                    reset(m);
                    ++m.cancelled;
                } else if (m.draw && !m.upper && c.draw_free && in.move_input) {
                    reset(m);
                    ++m.skipped;
                } // No stop for a full-body draw clip
                else if (m.draw && in.grounded && (m.upper || in.speed <= c.settle_speed))
                    req |= req_native;
            }
            break;
        case pending:
            if ((m.upper && (atk || !in.run_ok)) || (!m.upper && (in.cancel_edge || free_move))) {
                reset(m);
                ++m.cancelled;
                break;
            }
            if (in.grounded && (m.upper || in.speed <= c.settle_speed))
                req |= req_native;
            else if (in.t - m.t_press > c.settle_s) {
                reset(m);
                ++m.skipped;
            }
            break;
        case blend_in:
        case hold:
            if ((m.upper && (atk || !in.run_ok)) || (!m.upper && (in.cancel_edge || free_move))) {
                m.queued = 0;
                begin_out(m, c, in.t);
                ++m.cancelled;
                break;
            }
            if (m.phase == blend_in && m.anim_seen && in.t - m.t_seen >= c.in_s) m.phase = hold;
            if (m.anim_seen && in.t - m.t_seen >= c.length_s - c.out_s)
                begin_out(m, c, in.t); // end: back to JA as K2 finishes
            else if (m.anim_seen && in.playing == 0) {
                begin_out(m, c, in.t);
                ++m.early;
            } // K2 ended or replaced it
            else if (!m.anim_seen && in.t - m.t_start >= c.confirm_s) {
                begin_out(m, c, in.t);
                ++m.refused;
            } // never ran (or unreadable)
            break;
        case blend_out:
            if (m.upper ? atk : in.cancel_edge) m.queued = 0;
            if (in.t - m.t_out >= c.out_s) {
                const uint32_t q = m.queued;
                reset(m);
                req |= req_resync;
                if (q) {
                    m.queued = q - 1;
                    m.phase = pending;
                    m.t_press = in.t;
                    m.upper = c.running && in.run_ok && in.moving;
                }
            }
            break;
    }
    m.w = weight(m, c, in.t);
    return req;
}
inline void started(Machine& m, double t, bool ok) {
    if (ok) {
        m.phase = blend_in;
        m.t_start = m.t_seen = t;
        m.anim_seen = false;
        m.seen_id = 0;
        m.w = 1.f;
        ++m.started;
    } else {
        reset(m);
        ++m.refused;
    }
}

// Gob::PlayAnimation: 01 one-shot, 02 no native transition, 08 priority channel, 40 fresh cursor. The STANDING g?w1
// resource still keys the full body.
// 004E3270 inserts ordinary base requests AFTER runs with bit 08; deleting
// older base runs cannot delete this run. 004E1D40 evaluates it last.
constexpr unsigned direct_flags = 0x4b;
struct MotionProof {
    bool have = false, moving = false;
    float cursor = 0, delta = 0;
    float sample[7]{};
    unsigned samples = 0, changes = 0;
};
// Retain every-frame evidence while printing at most two regular samples per stage/second, plus phase and first-moving
// transitions.
struct BoneLog {
    double at[4]{-1, -1, -1, -1};
    int phase[4]{-1, -1, -1, -1};
    bool moving[4]{};
    uint32_t frames = 0, moving_frames = 0;
    double max_yaw_error = 0, hold_min = 0, hold_max = 0;
    bool have_hold = false;
    bool due(unsigned stage, double t, int p, bool motion) {
        if (stage >= 4 || !std::isfinite(t)) return false;
        const bool yes =
            at[stage] < 0 || t < at[stage] || t - at[stage] >= .5 || phase[stage] != p || (!moving[stage] && motion);
        if (yes) {
            at[stage] = t;
            phase[stage] = p;
            moving[stage] = motion;
        }
        return yes;
    }
    void sample(bool confirm, bool motion, int p, double yaw, double expected) {
        if (confirm) {
            ++frames;
            if (motion) ++moving_frames;
        }
        if (!std::isfinite(yaw) || !std::isfinite(expected)) return;
        max_yaw_error = (std::max)(max_yaw_error, std::abs(std::remainder(yaw - expected, 6.283185307179586)));
        if (confirm && p == hold) {
            if (!have_hold) {
                hold_min = hold_max = yaw;
                have_hold = true;
            } else {
                hold_min = (std::min)(hold_min, yaw);
                hold_max = (std::max)(hold_max, yaw);
            }
        }
    }
};
// Pre-JA native rhand model position + quaternion. Hemisphere-safe; a rigid rhand/headhook LOCAL is expected, so motion
// proof uses the hand's full chain.
inline bool observe(MotionProof& p, float cursor, const float s[7]) {
    if (!std::isfinite(cursor) || cursor < 0) return false;
    for (int i = 0; i < 7; ++i)
        if (!std::isfinite(s[i])) return false;
    double norm = 0;
    for (int i = 3; i < 7; ++i) norm += double(s[i]) * s[i];
    if (std::abs(norm - 1) > .1) return false;
    double dot = 0, delta = 0;
    for (int i = 3; i < 7; ++i) dot += double(p.sample[i]) * s[i];
    for (int i = 0; i < 7; ++i) {
        const double d = s[i] * (i >= 3 && dot < 0 ? -1 : 1) - p.sample[i];
        delta += d * d;
    }
    p.delta = p.have ? float(std::sqrt(delta)) : 0;
    if (p.have && cursor > p.cursor + 0.00001f && p.delta > 0.0001f) {
        p.moving = true;
        ++p.changes;
    }
    for (int i = 0; i < 7; ++i) p.sample[i] = s[i];
    p.cursor = cursor;
    p.have = true;
    ++p.samples;
    return true;
}
// One coordinate convention throughout the blend; packet pairing also runs at zero weight. The measured discovery
// offset is not a flourish input. The root yaw follows JA only while JA fully owns the body (weight 1) and is frozen
// once K2's clip shows. The visible yaw is latch + w * shortest(live - latch): continuous, no overshoot, exactly the
// live JA yaw again when the JA weight reaches 1. pose_runtime's skin keeps the JA share at JA's world yaw, so the
// mixed pose turns by about (2w - w^2) * delta instead of snapping. legsYaw is not wrapped, hence std::remainder.
struct YawLatch {
    bool have = false;
    float yaw = 0;
};
inline YawLatch yaw_latch;
inline float flourish_gob_yaw(float body_yaw) {
    const float w = last_weight < 0.f ? 0.f : (last_weight > 1.f ? 1.f : last_weight);
    if (!yaw_latch.have || w >= 1.f) {
        yaw_latch.yaw = body_yaw;
        yaw_latch.have = true;
    }
    const float d = float(std::remainder(double(body_yaw) - double(yaw_latch.yaw), 6.283185307179586));
    return yaw_latch.yaw + w * d - 1.5707963267948966f;
}
inline void reset_yaw() {
    yaw_latch = {};
    last_weight = 1.f;
}

// The custom-animation patch's flourish profiles (CustomAnimationK2PlayerAnimations IsCustomFlourishProfile /
// UpperAnimationForProfile), decided here from the bridge's own loadout instead of the patch's PlayAnimation-pairing
// guess (which can read a companion or a nearby saber NPC). Weapon class numbers are kja_weapon_class
// (protocol/kja_equipment_v001.h); anim wield is the anim base +0xC5 family digit (2 = one one-handed melee weapon, 5 =
// one pistol). Exactly one weapon, in the right hand.
enum CustomProfile : int { cp_none = 0, cp_saber = 1, cp_blade = 2, cp_pistol = 3, cp_first_person = 4, cp_heavy = 5 };
#ifdef KJA_EQUIPMENT_V001_H
static_assert(KJA_W_NONE == 0 && KJA_W_SABER == 1 && KJA_W_SHORT == 3 && KJA_W_MELEE == 4 && KJA_W_PISTOL == 6,
              "FLOURISH04 weapon classes");
#endif
inline int custom_profile(int wield, bool valid, uint32_t right, uint32_t left) {
    if (!valid || left != 0) return cp_none;
    if (wield == 2 && (right == 1 || right == 3)) return cp_saber; // KJA_W_SABER, KJA_W_SHORT
    if (wield == 2 && right == 4) return cp_blade;                 // KJA_W_MELEE (wield 2 = one-handed)
    if (wield == 5 && right == 6) return cp_pistol;
    if (kja_fphuman::heavy_flourish && (wield == 7 || wield == 8) && right == KJA_W_HEAVY)
        return cp_heavy; // Live g7; card wield8, right heavy only
    return cp_none;
}
inline const char* custom_profile_name(int p) {
    switch (p) {
        case cp_saber: return "lightsaber";
        case cp_blade: return "blade";
        case cp_pistol: return "single-pistol";
        case cp_first_person: return "first-person-body";
        case cp_heavy: return kja_fphuman::heavy_tipup ? "heavy-tipup13l" : "heavy-repeater13k";
        default: return "none";
    }
}
// Clip names registered by custom-animation-k2-player-animations (ids 65002-65014, Override S_Female02/S_Female03).
// Audio = the patch's K2 resrefs (16 characters max: kpm_flurry2_saber has a 16-character copy kpm_flurry2_sabr).
struct CustomClip {
    const char* upper;
    const char* full;
    const char* audio;
};
inline const CustomClip& custom_clip(int profile, bool alternate) {
    static const CustomClip saber[2] = {{"kpm_flurry_saber_upper", "kpm_flurry_saber", "kpm_flurry_saber"},
                                        {"kpm_flurry2_saber_upper", "kpm_flurry2_saber", "kpm_flurry2_sabr"}};
    static const CustomClip blade[2] = {{"kpm_flurry_upper", "kpm_flurry", nullptr},
                                        {"kpm_flurry2_upper", "kpm_flurry2", nullptr}};
    static const CustomClip pistol = {"kpm_pistol_flourish_upper", "kpm_pistol_flourish", nullptr};
    static const CustomClip heavy = {"tp_hvy_flr_upper", "tp_hvy_flr", nullptr};
    static const CustomClip tipup = {"tp_hvy13l_upper", "tp_hvy13l", nullptr};
    if (profile == cp_heavy) return kja_fphuman::heavy_tipup ? tipup : heavy;
    if (profile == cp_saber) return saber[alternate ? 1 : 0];
    if (profile == cp_blade) return blade[alternate ? 1 : 0];
    return pistol;
}
// Hold length of one shot. A stock row keeps the [kja] flourish_ms cap; a custom clip runs to its own end (bounded by
// max_s) so the 6.0 s / 5.8 s clips are not faded out at 1.25 s. Remaining = clip time left minus the safety margin.
template <class Lease> inline double shot_length(const Config& c, const Lease& lease, double remaining) {
    if (lease.profile)
        return (std::min)((std::max)(c.out_s, remaining), c.max_s); // parenthesised: windows.h min/max macros
    return (std::min)(c.length_s, (std::max)(c.out_s, remaining));
}

#ifndef KJA_FLOURISH02_OFFLINE
// native side (game thread only, every pointer re-resolved per call, SEH) -------------------------------------
inline uintptr_t client_app() {
    const uintptr_t app = *reinterpret_cast<uintptr_t*>(0xa1b4a4);
    return app ? *reinterpret_cast<uintptr_t*>(app + 4) : 0;
}
inline uintptr_t client_creature(uintptr_t client) {
    using F = uintptr_t(__thiscall*)(uintptr_t);
    return client ? reinterpret_cast<F>(0x73f450)(client) : 0; // internal->0x0078CEE0
}
struct NativeResult {
    bool ok = false, fault = false, axes_zeroed = false, awaiting_draw_wield = false;
    int cooldown_before = 0, cooldown_after = 0, wield = -1;
    float axis_f = 0, axis_s = 0;
};
// K2's own key-down path for "Flourish": 0x007408A0(CClientExoApp). The camera-relative move axes are cleared first so
// 0x00740AC0 selects the standing animation (0x27AE) rather than the overlay over a run cycle (0x27AD); K2 rewrites them
// from its own key state every frame in 0x007AC470 (slot 0 / slot 2 setters 0x00865380 / 0x008653C0 store +0x10 /
// +0x14). Ignite: K2's flourish ignites the player's sabers through the saber gate (forced quiet, no K2 saber
// sound/hum).
inline NativeResult call_native(bool ignite) {
    NativeResult r{};
    __try {
        const uintptr_t client = client_app();
        const uintptr_t cc = client_creature(client);
        const uintptr_t internal = client ? *reinterpret_cast<uintptr_t*>(client + 4) : 0;
        if (!cc || !internal) return r;
        r.cooldown_before = *reinterpret_cast<int*>(cc + 0x464);
        if (const uintptr_t anim = *reinterpret_cast<uintptr_t*>(cc + 0x68))
            r.wield = *reinterpret_cast<uint8_t*>(anim + 0xc5);
        const uintptr_t ctl = *reinterpret_cast<uintptr_t*>(internal + 0x2a0);
        if (ctl && *reinterpret_cast<uintptr_t*>(ctl) == 0x9a4818) {
            float* ax = reinterpret_cast<float*>(ctl + 0x10);
            r.axis_f = ax[0];
            r.axis_s = ax[1];
            ax[0] = 0.f;
            ax[1] = 0.f;
            r.axes_zeroed = true;
        }
        kja_saber_gate::bridge_call = ignite;
        kja_saber_gate::force_quiet = ignite;
        reinterpret_cast<void(__thiscall*)(uintptr_t)>(0x7408a0)(client);
        kja_saber_gate::bridge_call = false;
        kja_saber_gate::force_quiet = false;
        r.cooldown_after = *reinterpret_cast<int*>(cc + 0x464);
        r.ok = r.cooldown_before <= 0 && r.cooldown_after > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        kja_saber_gate::bridge_call = false;
        kja_saber_gate::force_quiet = false;
        r.fault = true;
        r.ok = false;
    }
    return r;
}
// 1 unknown (no anim base or unexpected vtable), 0 no flourish animation, else the playing id (0x27AE or 0x27AD).
inline int anim_playing() {
    __try {
        const uintptr_t cc = client_creature(client_app());
        if (!cc) return -1;
        const uintptr_t anim = *reinterpret_cast<uintptr_t*>(cc + 0x68);
        if (!anim) return -1;
        const uintptr_t vt = *reinterpret_cast<uintptr_t*>(anim);
        if (!vt || *reinterpret_cast<uintptr_t*>(vt + 0x4c) != 0x860ac0) return -1;
        using Playing = int(__thiscall*)(uintptr_t, uint32_t);
        const auto f = reinterpret_cast<Playing>(0x860ac0);
        if (f(anim, 0x27ae) & 0xff) return 0x27ae;
        if (f(anim, 0x27ad) & 0xff) return 0x27ad;
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

// Bypass CSWCObject's timed queue in Action mode. Native 00777E30 only consumes it when 007EF500(current +48) finds
// Looping=1. Gob 004E3270 reuses a same-name run's cursor unless flags include 0x40. 0x41 = fresh, base-channel,
// non-looping in FLOURISH02. FLOURISH03 uses 0x4B to survive base requests and avoid a second transition beneath the
// JA/K2 crossfade. Only scalar identity is kept. All engine pointers are re-resolved under SEH.
struct DirectLease {
    bool active = false, unarmed = false, heavy = false;
    uint32_t player = 0, revision = 0;
    char name[33]{}, model[33]{};
    MotionProof motion{};
    BoneLog diagnostic{};
    float cursor = 0, native_weight = 0;
    unsigned flags = 0;
    unsigned row = 0, current = 0, queue = 0;
    int wield = 0, looping = -1;
    double start = 0;
    float length = 0;
    // Custom clip evidence for the bridge log. Profile 0 = the stock row played.
    int profile = cp_none;
    bool alternate = false;
    const char* why = "off"; // why: static strings only
    const char* audio = "none";
    int audio_result = -3; // 3 not played, -2 fault, -1 no sound manager
};
inline bool direct_anim(uintptr_t cc, uintptr_t& anim, unsigned& row, int& wield, bool qualified_unarmed = false,
                        bool qualified_heavy = false) {
    anim = *reinterpret_cast<uintptr_t*>(cc + 0x68);
    if (!anim) return false;
    const uintptr_t vt = *reinterpret_cast<uintptr_t*>(anim);
    if (!vt || *reinterpret_cast<uintptr_t*>(vt + 0x40) != 0x860700 ||
        *reinterpret_cast<uintptr_t*>(vt + 0x4c) != 0x860ac0 ||
        (*reinterpret_cast<uintptr_t*>(vt + 0x54) != 0x860ca0 &&
         *reinterpret_cast<uintptr_t*>(vt + 0x54) != 0x8694c0) ||
        *reinterpret_cast<uintptr_t*>(vt + 0xe0) != 0x863650 || *reinterpret_cast<uintptr_t*>(vt + 0x38) != 0x860610)
        return false;
    if (!*reinterpret_cast<uintptr_t*>(anim + 0xb8) || *reinterpret_cast<uint8_t*>(anim + 0xc6) != 1) return false;
    wield = *reinterpret_cast<uint8_t*>(anim + 0xc5);
    if (!kja_fp10_body::flourish_wield(wield, qualified_unarmed) && !(qualified_heavy && wield == 8)) return false;
    using Map = uint16_t(__thiscall*)(uintptr_t, uint32_t);
    row = reinterpret_cast<Map>(0x863650)(anim, 0x27ae);
    return (row != 0x27ae && row != 0) || (qualified_heavy && wield == 8); // Named heavy only, never stock fallback
}
inline void play_direct(uintptr_t anim, unsigned row, float cursor) {
    // Preserve the virtual dispatch into the humanoid subclass (+F0), including its attached model handling; 00860DC0
    // ultimately calls Gob::PlayAnimation.
    using Play = void(__thiscall*)(uintptr_t, uint32_t, float, uint32_t, float);
    const uintptr_t vt = *reinterpret_cast<uintptr_t*>(anim);
    reinterpret_cast<Play>(*reinterpret_cast<uintptr_t*>(vt + 0x54))(anim, row, 1.f, direct_flags, cursor);
}
// Gob::PlayAnimation 0x004E3270 (name, rate, flags, start) on the body Gob only: exactly the call
// custom-animation-core's ExecuteBodyAnimation makes on this body in KOTOR mode, and its PlayAnimation detour still
// sees it. stop_direct removes it (0x80) as before.
inline bool play_named(uintptr_t gob, const char* name, unsigned flags, float cursor) {
    if (!gob || !*reinterpret_cast<uintptr_t*>(gob)) return false;
    using Play = void(__thiscall*)(uintptr_t, const char*, float, unsigned, float);
    reinterpret_cast<Play>(0x4e3270)(gob, name, 1.f, flags, cursor);
    return true;
}
// CExoSound::PlayOneShotSound 0x0070BA40 on *(CExoSound**)0x00A1B494 with priority group 21 (Single_Shot_Global:
// non-positional, K2 Sound Effects volume, no variance), delay 0, volume 0 (= group volume): exactly the custom patch's
// native audio call (NativeSoundGameThreadTick). Game thread only.
struct SoundRef {
    char n[16];
};
inline int play_oneshot(const char* resref) {
    __try {
        const uintptr_t s = *reinterpret_cast<uintptr_t*>(0xa1b494);
        if (!s || !*reinterpret_cast<uintptr_t*>(s)) return -1;
        SoundRef r{};
        reinterpret_cast<void*(__thiscall*)(void*, const char*)>(0x710840)(&r, resref);
        using F = int(__thiscall*)(uintptr_t, const SoundRef*, uint32_t, uint32_t, uint32_t, float, float);
        return reinterpret_cast<F>(0x70ba40)(s, &r, 21u, 0u, 0u, 0.f, 0.f);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -2;
    }
}
inline uint32_t random_bits() {
    static uint32_t s = 0;
    if (!s) {
        LARGE_INTEGER q{};
        QueryPerformanceCounter(&q);
        s = uint32_t(q.QuadPart ^ (q.QuadPart >> 32)) | 1u;
    }
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}
// No engine pointer is retained by a lease. Walk the current body's bounded run list each time. Capture the ACTUAL
// native name after virtual dispatch, including a name remap by an existing custom-animation owner.
inline uintptr_t owned_run(uintptr_t gob, const char* name, bool fresh = false) {
    const unsigned n = *reinterpret_cast<unsigned*>(gob + 0xe0);
    const uintptr_t runs = *reinterpret_cast<uintptr_t*>(gob + 0xdc);
    if (n > 64 || (!runs && n)) return 0;
    for (unsigned i = 0; i < n; ++i) {
        const uintptr_t run = *reinterpret_cast<uintptr_t*>(runs + 4 * i);
        if (!run) continue;
        if (*reinterpret_cast<unsigned*>(run + 8) != direct_flags) continue;
        const uintptr_t clip = *reinterpret_cast<uintptr_t*>(run);
        if (!clip) continue;
        const char* actual = reinterpret_cast<const char*>(clip + 8);
        if (fresh) {
            if (*reinterpret_cast<float*>(run + 0x10) == .001f) return run;
        } else if (!strncmp(actual, name, 32))
            return run;
    }
    return 0;
}
inline bool lease_body(const DirectLease& lease, uintptr_t& gob, bool check_wield = true) {
    const uintptr_t cc = client_creature(client_app());
    uintptr_t anim = 0;
    unsigned row = 0;
    int wield = 0;
    if (!cc || *reinterpret_cast<uint32_t*>(cc + 4) != lease.player) return false;
    if (check_wield) {
        if (!direct_anim(cc, anim, row, wield, lease.unarmed, lease.heavy) || row != lease.row || wield != lease.wield)
            return false;
    } else {
        // Cleanup after an equipment swap may now be unarmed. Still require the same current player/body class/model;
        // never chase an old Gob.
        anim = *reinterpret_cast<uintptr_t*>(cc + 0x68);
        if (!anim) return false;
        const uintptr_t vt = *reinterpret_cast<uintptr_t*>(anim);
        if (!vt || *reinterpret_cast<uintptr_t*>(vt + 0x4c) != 0x860ac0) return false;
    }
    gob = *reinterpret_cast<uintptr_t*>(anim + 0xb8);
    if (!gob) return false;
    const uintptr_t model = *reinterpret_cast<uintptr_t*>(gob + 0x84);
    return model && !strncmp(reinterpret_cast<const char*>(model + 8), lease.model, 32);
}
inline bool sample_run(DirectLease& lease, uintptr_t expected_body = 0) {
    __try {
        uintptr_t gob = 0;
        if (!lease.active || !lease_body(lease, gob) || (expected_body && gob != expected_body)) return false;
        const uintptr_t run = owned_run(gob, lease.name);
        if (!run) return false;
        lease.cursor = *reinterpret_cast<float*>(run + 0x10);
        lease.native_weight = *reinterpret_cast<float*>(run + 0x14);
        lease.flags = *reinterpret_cast<unsigned*>(run + 8);
        return std::isfinite(lease.cursor) && lease.cursor >= 0 && std::isfinite(lease.native_weight) &&
               lease.native_weight >= .999f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline void stop_direct(DirectLease& lease) {
    __try {
        uintptr_t gob = 0;
        if (lease.active && lease_body(lease, gob, false) && owned_run(gob, lease.name)) {
            // 80 removes this named run only. Do not clear the native base or the CSWCObject queue. Fresh was used only
            // for the initial submit.
            const uintptr_t vt = *reinterpret_cast<uintptr_t*>(gob);
            using Play = void(__thiscall*)(uintptr_t, const char*, float, unsigned, float);
            reinterpret_cast<Play>(*reinterpret_cast<uintptr_t*>(vt + 0x18))(gob, lease.name, 1.f, 0x80, 0.f);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    lease = {};
    reset_yaw(); // A party switch/swap/area change never carries a stale yaw latch
}
inline int confirmed_playing(DirectLease& lease) {
    return sample_run(lease) && lease.motion.moving ? 0x27ae : 0;
}
// The player's loadout from the bridge (polled_equipment).
struct Equip {
    bool valid = false;
    uint32_t right = 0, left = 0;
    bool first_person = false;
};
// Custom clip on the body Gob; true = a fresh 0x4B run with exactly that name exists. A missing clip (body chain
// without it) creates no run; a run under another name is ours (fresh 0x4B) and is removed.
inline uintptr_t start_custom(uintptr_t gob, const char* name, const char*& why) {
    if (!play_named(gob, name, direct_flags, .001f)) {
        why = "no body Gob";
        return 0;
    }
    const uintptr_t run = owned_run(gob, nullptr, true);
    if (!run) {
        why = "clip not in this body's model chain";
        return 0;
    }
    const uintptr_t clip = *reinterpret_cast<uintptr_t*>(run);
    if (!clip || strncmp(reinterpret_cast<const char*>(clip + 8), name, 32)) {
        if (clip) {
            char actual[33]{};
            memcpy(actual, reinterpret_cast<const void*>(clip + 8), 32);
            play_named(gob, actual, 0x80, 0.f);
        }
        why = "native run name differs";
        return 0;
    }
    return run;
}
inline NativeResult start_direct(DirectLease& lease, const Config& c, double t, uint32_t revision, const Equip& e,
                                 bool upper_only = false, const kja_loadout* draw = nullptr) {
    NativeResult r{};
    stop_direct(lease);
    const bool old_bridge = kja_saber_gate::bridge_call, old_quiet = kja_saber_gate::force_quiet;
    __try {
        const uintptr_t client = client_app(), cc = client_creature(client);
        if (!cc) return r;
        uintptr_t anim = 0;
        unsigned row = 0;
        const bool unarmed = e.valid && e.first_person && e.right == 0 && e.left == 0;
        const bool heavy = kja_fphuman::heavy_flourish && e.valid && e.right == KJA_W_HEAVY && e.left == KJA_W_NONE &&
                           (c.custom || (kja_fphuman::body_clip_route && e.first_person));
        if (e.valid && !melee_loadout(e.right, e.left)) return r;
        if (draw) {
            constexpr uint32_t object_mask = 0x7fffffffu;
            if ((*reinterpret_cast<uint32_t*>(cc + 4) & object_mask) != (draw->player_id & object_mask)) return r;
            using Slot = uint32_t(__thiscall*)(uintptr_t, int);
            const auto slot = reinterpret_cast<Slot>(0x76e610);
            const auto right = slot(cc, 0x10) & object_mask, left = slot(cc, 0x20) & object_mask;
            if (right != (draw->right.object_id & object_mask) || left != (draw->left.object_id & object_mask)) {
                r.awaiting_draw_wield = true;
                return r;
            }
        }
        const bool ready = direct_anim(cc, anim, row, r.wield, unarmed, heavy);
        const int expected = draw ? saber_wield(e.right, e.left) : 0;
        if (expected && r.wield >= 0 && r.wield != expected) {
            r.awaiting_draw_wield = true;
            return r;
        }
        if (!ready) return r;
        lease.unarmed = unarmed && r.wield == 1;
        lease.heavy = heavy;
        const uintptr_t server = reinterpret_cast<uintptr_t(__thiscall*)(uintptr_t)>(0x77d800)(cc);
        if (!server || *reinterpret_cast<int*>(server + 0x2e4)) return r;
        using Dead = int(__thiscall*)(uintptr_t);
        const uintptr_t sv = *reinterpret_cast<uintptr_t*>(server);
        if (reinterpret_cast<Dead>(*reinterpret_cast<uintptr_t*>(sv + 0x94))(server)) return r;
        using Length = float(__thiscall*)(uintptr_t, uint32_t);
        const float length = heavy && r.wield == 8 ? (kja_fphuman::heavy_tipup ? 2.4f : 1.8f)
                                                   : reinterpret_cast<Length>(0x860610)(anim, row) * .001f;
        if (!std::isfinite(length) || length <= .05f) return r;
        lease.player = *reinterpret_cast<uint32_t*>(cc + 4);
        lease.revision = revision;
        lease.row = row;
        lease.wield = r.wield;
        lease.start = t;
        lease.length = length;
        lease.current = *reinterpret_cast<uint16_t*>(cc + 0x48);
        lease.queue = *reinterpret_cast<uint8_t*>(cc + 0x60);
        using Loop = bool(__thiscall*)(uintptr_t, uint32_t);
        lease.looping = reinterpret_cast<Loop>(0x7ef500)(cc, lease.current) ? 1 : 0;
        const uintptr_t internal = *reinterpret_cast<uintptr_t*>(client + 4);
        const uintptr_t ctl = internal ? *reinterpret_cast<uintptr_t*>(internal + 0x2a0) : 0;
        if (!upper_only && ctl && *reinterpret_cast<uintptr_t*>(ctl) == 0x9a4818) {
            float* ax = reinterpret_cast<float*>(ctl + 0x10);
            r.axis_f = ax[0];
            r.axis_s = ax[1];
            ax[0] = ax[1] = 0;
            r.axes_zeroed = true;
        }
        const uintptr_t gob = *reinterpret_cast<uintptr_t*>(anim + 0xb8);
        uintptr_t run = 0;
        const char* audio = nullptr;
        const bool fp_named = kja_fphuman::body_clip_route && e.valid && e.first_person;
        const int profile = c.custom ? custom_profile(r.wield, e.valid, e.right, e.left) : cp_none;
        // In first person with a blaster in either hand (KJA_W_PISTOL 6.. KJA_W_HEAVY 10) only a first-person body clip
        // may play. K2's own row (g6w1...) and the kpm_* clips are third-person animations of the whole body; they are
        // withheld until the first-person body clip for the loadout exists.
        if (!fp_named && c.fp_block_stock && e.valid && e.first_person &&
            ((e.right >= 6 && e.right <= 10) || (e.left >= 6 && e.left <= 10))) {
            lease.why = "CLAUDEFIX12R first-person blaster: third-person flourish withheld";
            return r;
        }
        if (fp_named) {
            const char* wanted = kja_fphuman::flourish_clip(e.right, e.left);
            if (!wanted) {
                lease.why = "FPHUMAN no first-person body clip contract for loadout";
                return r;
            }
            const char* why = "";
            run = start_custom(gob, wanted, why);
            if (!run) {
                lease.why = why;
                return r;
            } // never substitute a third-person clip
            lease.profile = cp_first_person;
            lease.why = "FPHUMAN first-person body clip";
        } else if (!c.custom)
            lease.why = "flourish_custom=0";
        else if (profile == cp_none)
            lease.why = e.valid ? "weapon profile has no custom flourish" : "loadout not valid";
        else {
            const bool alternate =
                c.custom_alt && profile != cp_pistol && profile != cp_heavy && (random_bits() & 0x100u) != 0;
            const CustomClip& clip = custom_clip(profile, alternate);
            const char* why = "";
            const char* wanted = c.custom == 2 ? clip.full : clip.upper;
            if (profile == cp_heavy) {
                const uintptr_t body_model = *reinterpret_cast<uintptr_t*>(gob + 0x84);
                if (!body_model) return r;
                if (kja_fpsuper::body_class_w(reinterpret_cast<const char*>(body_model + 8)))
                    wanted = kja_fphuman::heavy_tipup ? (c.custom == 2 ? "tp_hvy13l_w" : "tp_hvy13l_upper_w")
                                                      : (c.custom == 2 ? "tp_hvy_flr_w" : "tp_hvy_flr_upper_w");
            }
            run = start_custom(gob, wanted, why);
            if (run) {
                lease.profile = profile;
                lease.alternate = alternate;
                lease.why = "";
                audio = clip.audio;
            } else
                lease.why = why;
        }
        if (!run) {
            if (upper_only || profile == cp_heavy) return r; // missing heavy named clip fails closed; never replay g7w1
            play_direct(anim, row, .001f);                   // positive cursor makes IsAnimationPlaying unambiguous
            // A native submission alone is NOT confirmation; the next frame queries actual playback.
            run = owned_run(gob, nullptr, true);
        }
        if (!run) return r;
        const uintptr_t clip = *reinterpret_cast<uintptr_t*>(run), model = *reinterpret_cast<uintptr_t*>(gob + 0x84);
        if (!clip || !model) return r;
        memcpy(lease.name, reinterpret_cast<const void*>(clip + 8), 32);
        lease.name[32] = 0;
        memcpy(lease.model, reinterpret_cast<const void*>(model + 8), 32);
        lease.model[32] = 0;
        lease.active = true;
        const float actual_length = *reinterpret_cast<float*>(clip + 0x50);
        if (!std::isfinite(actual_length) || actual_length <= .05f) {
            stop_direct(lease);
            return r;
        }
        lease.length = actual_length;
        // Change draw/power state only after a usable clip exists. In particular, a refused running flourish must not
        // ignite a holstered saber.
        reinterpret_cast<void(__thiscall*)(uintptr_t, int, int, int)>(0x57a560)(server, 1, 2, 0);
        // Manual draws use the frame's paired per-hand power update at shot start.
        if (c.ignite && !draw) {
            kja_saber_gate::bridge_call = true;
            kja_saber_gate::force_quiet = true;
            reinterpret_cast<void(__thiscall*)(uintptr_t, int, int, int)>(0x77db10)(cc, 1, 1, 1);
        }
        kja_saber_gate::bridge_call = old_bridge;
        kja_saber_gate::force_quiet = old_quiet;
        r.ok = true;
        // The saber clip's own sound, once, only for a custom clip that is now playing (never over the stock row). A
        // cancel does not stop it, as in KOTOR mode. The bridge keeps the K2 ignite quiet (JKA saber sounds stay); the
        // custom patch defers X in Live, so the sound is never doubled.
        if (audio && c.custom_audio) {
            lease.audio = audio;
            lease.audio_result = play_oneshot(audio);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        r.fault = true;
        r.ok = false;
        stop_direct(lease);
    }
    kja_saber_gate::bridge_call = old_bridge;
    kja_saber_gate::force_quiet = old_quiet;
    return r;
}
// FLOURISH03 signature: stock row only (custom off, no loadout). Kept so an unchanged caller still compiles.
inline NativeResult start_direct(DirectLease& lease, bool ignite, double t, uint32_t revision) {
    Config c;
    c.ignite = ignite;
    c.custom = 0;
    return start_direct(lease, c, t, revision, Equip{});
}
// No pre-render replay: a missing/changed run fails closed to JA. Ordinary idle/run updates preserve bit 08; an
// explicit cancel must not be fought.
inline int maintain_direct(DirectLease& lease, double, uint32_t revision) {
    return revision == lease.revision && sample_run(lease) ? 0 : -1;
}

#endif
}
