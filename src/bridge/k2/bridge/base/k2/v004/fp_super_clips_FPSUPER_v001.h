#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "fp_super_contract_FPSUPER2_v001.h"
#include "fp_human_body_actions_FPHUMAN_v001.h"
namespace kja_fpsuper {
inline bool enabled = false, resources = false;
inline bool trace = true, fire = false;
inline int eye_back_cm_w = 0, eye_up_cm_w = 0;
inline bool pin = true; // [kja] fp_super_pin (1 = chest pinned to the READY hand while a clip plays)
inline bool heat_untagged =
    true; // [kja] fp_super_heat_untagged (1 = an untagged fresh HEAT01 status of the drawn family counts)
inline double pin_settle_s =
    .35; // [kja] fp_super_pin_settle_ms: the pin reference follows the blended pose until the native cursor passes this
inline bool collars =
    true; // [kja] fp_super_collars: rcollar_g / rcollar_dum / lcollar_g / lcollar_dum take the clip too
inline float motion_now = 1.f, motion_loop = .25f,
             motion_action =
                 1.f; // Share of the clip hand motion the pin keeps (fp_super_pin_motion_loop / _action, percent)
inline bool proc =
    true; // [kja] fp_super_proc: the clips only select the action; the ready presentation plays it (arms keep the ready IK and grips)
inline unsigned proc_action = 0;
inline double proc_t = 0;
inline int proc_family = 0; // Written by the selector every frame (0 = no action)
inline double
    spin = 0,
    spin_pivot_y = .03,
    spin_pivot_z =
        .02; // Pistol flourish spin (rad) of the rhand weapon hook about hook +X through the trigger finger (m)
inline bool proc_clip =
    true; // [kja] fp_super_proc_clip: in proc mode the authored clip moves the WEAPON (hands follow with the ready grips)
inline double
    motion_idle = .5,
    motion_move =
        0; // Share of the clip weapon motion for idle (fp_super_motion_idle) and walk / run (fp_super_motion_move), percent
inline unsigned flr_proc_mask =
    0x27u; // [kja] fp_super_flourish_proc: bit (family-1) set = that family keeps the procedural flourish (pistol, dual, rifle, sniper)
inline bool delta_ok = false;
inline double delta_r[9]{1, 0, 0, 0, 1, 0, 0, 0, 1},
    delta_p[3]{}; // Clip hand motion since the settled reference (hand-local), from the pose cache
inline bool
    x_moving = true,
    vent_proc =
        true; // [kja] fp_super_x_moving (X starts the flourish while moving), fp_super_vent_proc (procedural vent on every overheat, dual included)
inline int delta_frame = 1;
inline double
    delta_gain = 1.,
    delta_peak_deg = 0,
    delta_peak_cm =
        0; // fp_super_delta_frame (1 pelvis, 0 chest), fp_super_delta_gain (percent); peak of the running action
inline bool arm_node(const char* n) {
    if (!n) return false;
    static const char* const names[] = {"rbicep_g",   "rbicepl_g", "rforearm_g", "rhand_g",   "lbicep_g",  "lbicepl_g",
                                        "lforearm_g", "lhand_g",   "rdfngrb_g",  "rdfngrt_g", "rcfngrb_g", "rcfngrt_g",
                                        "rbfngrb_g",  "rbfngrt_g", "rafngrb_g",  "rafngrt_g", "rthumbb_g", "rthumbt_g",
                                        "ldfngrb_g",  "ldfngrt_g", "lcfngrb_g",  "lcfngrt_g", "lbfngrb_g", "lbfngrt_g",
                                        "lafngrb_g",  "lafngrt_g", "lthumbb_g",  "lthumbt_g"};
    if (collars && (!_stricmp(n, "rcollar_g") || !_stricmp(n, "rcollar_dum") || !_stricmp(n, "lcollar_g") ||
                    !_stricmp(n, "lcollar_dum")))
        return true;
    for (const char* x : names)
        if (!_stricmp(n, x)) return true;
    return false; // Outfit models name arm bones in mixed case (Rforearm_g, RbicepL_g, RdFngrB_g)
}
enum Action : unsigned { none, idle, flourish, overheat, run, walk, fire_right, fire_left };
struct Owner {
    uint64_t session = 0, epoch = 0, actor = 0, revision = 0, right = 0, left = 0, area = 0, body = 0;
    bool same(const Owner& b) const {
        return session == b.session && epoch == b.epoch && actor == b.actor && revision == b.revision &&
               right == b.right && left == b.left && area == b.area && body == b.body;
    }
};
struct Input {
    Owner owner{};
    uint64_t frame = 0, request = 0, shot = 0;
    double now = 0;
    unsigned family = 0;
    bool valid = false, paused = false, busy = false, quiet = false, moving = false, heat_verified = false, hot = false;
    double speed = 0;
    bool fire_on = false;
    unsigned hand = 0;
};
struct Clip {
    const char* name;
    float seconds;
    bool loop;
};
inline Clip clip(unsigned f, Action a) {
    static const Clip table[4][8] = {{{nullptr, 0, false},
                                      {"kfp_pst_idle", 4, true},
                                      {"kfp_pst_flr", 6, false},
                                      {"kfp_pst_overheat", 2, false},
                                      {"kfp_pst_run", .8f, true},
                                      {"kfp_pst_walk", .8f, true},
                                      {"kfp_pst_fire", 1.f / 3.f, false},
                                      {"kfp_pst_fire", 1.f / 3.f, false}},
                                     {{nullptr, 0, false},
                                      {"kfp_dual_idle", 4, true},
                                      {"kfp_dual_flr", 6, false},
                                      {"kfp_dual_overheat", 2, false},
                                      {"kfp_dual_run", .8f, true},
                                      {"kfp_dual_walk", .8f, true},
                                      {"kfp_dual_fire_r", 1.f / 3.f, false},
                                      {"kfp_dual_fire_l", 1.f / 3.f, false}},
                                     {{nullptr, 0, false},
                                      {"kfp_rfl_idle", 4, true},
                                      {"kfp_rfl_flr", 6, false},
                                      {"kfp_rfl_overheat", 2, false},
                                      {"kfp_rfl_run", .8f, true},
                                      {"kfp_rfl_walk", .8f, true},
                                      {"kfp_rfl_fire", 1.f / 3.f, false},
                                      {"kfp_rfl_fire", 1.f / 3.f, false}},
                                     {{nullptr, 0, false},
                                      {"kfp_hvy_idle", 4, true},
                                      {"kfp_hvy_flr", 4, false},
                                      {"kfp_hvy_overheat", 2, false},
                                      {"kfp_hvy_run", .8f, true},
                                      {"kfp_hvy_walk", .8f, true},
                                      {"kfp_hvy_fire", 1.f / 3.f, false},
                                      {"kfp_hvy_fire", 1.f / 3.f, false}}};
    if (f == 5 && a == flourish && kja_fphuman::heavy_flourish)
        return kja_fphuman::heavy_tipup
                   ? Clip{"fp_hvy13l", 2.4f, false}
                   : Clip{"fp_hvy_flr", 1.8f, false}; // Only heavy, all other family/action contracts retained
    if (f < 1 || f > 6 || a > fire_left) return {nullptr, 0, false};
    const unsigned row = f == 1 ? 0 : f == 2 ? 1 : (f == 4 || f == 5) ? 3 : 2;
    return table[row][a];
}
struct Output {
    Action action = none;
    Clip selected{nullptr, 0, false};
    bool start = false, stop = false;
    float weight = 0;
    uint64_t serial = 0;
};
class Motion {
    Owner owner_{};
    uint64_t frame_ = 0, request_ = 0, shot_ = 0, serial_ = 0;
    double last_ = 0, elapsed_ = 0, quiet_ = 0, returning_ = 0;
    float return_weight_ = 0;
    unsigned family_ = 0;
    Action action_ = none;
    bool hot_ = false, heat_known_ = false, faulted_ = false;
    Output out_{};
    float native_seconds_ = 0;
    double exit_elapsed_ = 0;
    const char* reason_ = "selector.unseen";
    double retry_at_ = 0;
    Action retry_action_ = none;
    bool heat_pending_ = false; // Overheat edge kept until the clip starts or the weapon is cool again
    void heat_latch(const Input& i) {
        if (heat_known_ && i.heat_verified && i.hot && !hot_) heat_pending_ = true;
        if (i.heat_verified && !i.hot) heat_pending_ = false;
    }
    float duration() const { return native_seconds_ > 0 ? native_seconds_ : clip(family_, action_).seconds; }
    Output enter(Action a, bool restart = false) {
        const bool changed = a != action_ || restart;
        if (changed) {
            exit_elapsed_ = elapsed_;
            action_ = a;
            elapsed_ = 0;
            native_seconds_ = 0;
            ++serial_;
        }
        auto c = clip(family_, a);
        if (native_seconds_ > 0) c.seconds = native_seconds_;
        out_ = {a, c, changed && a != none, changed && a == none, 0, serial_};
        return out_;
    }

public:
    const Output& current() const { return out_; }
    double elapsed() const { return elapsed_; }
    double exit_elapsed() const { return exit_elapsed_; }
    bool faulted() const { return faulted_; }
    const char* reason() const { return reason_; }
    void started(float seconds) {
        native_seconds_ = seconds;
        out_.selected.seconds = seconds;
    }
    void reset() { *this = {}; }
    void fail() {
        faulted_ = true;
        action_ = none;
        out_ = {};
        reason_ = "selector.submit_exception";
    }
    void refuse(double now, bool exception = false) {
        if (exception) {
            fail();
            return;
        }
        retry_action_ = action_;
        retry_at_ = now + 2.;
        action_ = none;
        out_ = {};
        returning_ = 0;
        reason_ = "selector.retry_wait";
    }
    Output step(const Input& i) {
        const bool changed = !owner_.same(i.owner) || family_ != i.family;
        if (changed) {
            reset();
            owner_ = i.owner;
            family_ = i.family;
            request_ = i.request;
            shot_ = i.shot;
            last_ = i.now;
        }
        if (frame_ == i.frame) {
            out_.start = out_.stop = false;
            return out_;
        }
        const bool backwards = frame_ && i.frame < frame_;
        frame_ = i.frame;
        bool request = i.request > request_;
        const bool shot = i.shot > shot_;
        request_ = i.request;
        shot_ = i.shot;
        double dt = i.now - last_;
        last_ = i.now;
        if (!std::isfinite(dt) || dt < 0 || dt > .5 || backwards) {
            reason_ = !std::isfinite(dt) ? "selector.dt_finite"
                      : dt < 0           ? "selector.clock_backwards"
                      : dt > .5          ? "selector.hitch"
                                         : "selector.frame_backwards";
            return enter(none);
        } // Skip this frame only (it used to fault the selector until the weapon or body changed)
        if (!i.valid || i.busy || !i.frame || faulted_) {
            retry_at_ = 0;
            retry_action_ = none;
            if (!faulted_) reason_ = !i.valid ? "selector.valid" : i.busy ? "selector.busy" : "selector.frame_zero";
            heat_latch(i);
            hot_ = i.heat_verified && i.hot;
            heat_known_ = i.heat_verified;
            quiet_ = 0;
            return enter(none);
        }
        if (i.paused) {
            reason_ = "selector.paused";
            heat_latch(i);
            hot_ = i.heat_verified && i.hot;
            heat_known_ = i.heat_verified;
            out_.start = out_.stop = false;
            return out_;
        }
        Action retry = none;
        if (retry_at_ > 0) {
            if (shot || i.moving) {
                retry_action_ = none;
            }
            if (i.now < retry_at_) {
                reason_ = "selector.retry_wait";
                out_.start = out_.stop = false;
                return out_;
            }
            retry = retry_action_;
            retry_at_ = 0;
            retry_action_ = none;
            // Replay a refused optional request only while it is still relevant. Accepted FIRE events are never replayed two
            // seconds after the shot.
            if (retry == flourish && !shot && !i.moving && i.quiet) request = true;
        }
        elapsed_ += dt;
        bool heat = heat_known_ && i.heat_verified && i.hot && !hot_;
        heat_known_ = i.heat_verified;
        if (i.heat_verified)
            hot_ = i.hot;
        else
            hot_ = true; // unknown heat cannot create a later false edge
        if (retry == overheat && i.heat_verified && i.hot && !shot) heat = true;
        // The LOCKED status arrives on the frame of the shot that caused it, and that frame went to the shot, so the
        // one-frame edge was lost.
        if (heat) heat_pending_ = true;
        if (i.heat_verified && !i.hot) heat_pending_ = false;
        if (heat_pending_ && i.heat_verified && i.hot && action_ != overheat) {
            heat_pending_ = false;
            returning_ = 0;
            quiet_ = 0;
            reason_ = "selector.overheat";
            enter(overheat);
            out_.weight = 0;
            return out_;
        }
        heat = false;
        Action next = action_;
        if (shot && (!i.fire_on || i.hand > 1) && action_ != none) {
            reason_ = "selector.shot_return";
            returning_ = .08;
            return_weight_ = out_.weight;
            quiet_ = 0;
        }
        if (shot && i.fire_on && i.hand < 2) {
            returning_ = 0;
            quiet_ = 0;
            reason_ = "selector.fire";
            enter(family_ == 2 && i.hand == 1 ? fire_left : fire_right, true);
            next = action_;
        } else if (request && returning_ > 0) {
            returning_ = 0;
        } // An X during a release / shot-return fade cancels the fade and is not lost
        else if (returning_ > 0) {
            returning_ = (std::max)(0., returning_ - dt);
            out_.start = false;
            out_.stop = false;
            out_.weight = return_weight_ * float(returning_ / .08);
            if (returning_ <= 0) return enter(none);
            return out_;
        }
        if (shot && i.fire_on && i.hand < 2) {
        } else if (shot) {
            reason_ = "selector.shot";
            next = none;
            quiet_ = 0;
        } else if (heat) {
            reason_ = "selector.overheat";
            next = overheat;
            quiet_ = 0;
        } else if (request) {
            reason_ = "selector.flourish";
            next = flourish;
            quiet_ = 0;
        } else if ((action_ == flourish || action_ == overheat || action_ == fire_right || action_ == fire_left) &&
                   elapsed_ < duration()) {
            reason_ = "selector.active";
        } else if (i.moving) {
            reason_ = "selector.moving";
            next = i.speed < 2.8 ? walk : run;
            quiet_ = 0;
        } else {
            quiet_ = i.quiet ? quiet_ + dt : 0;
            next = quiet_ >= .25 ? idle : none;
            reason_ = !i.quiet ? "selector.quiet" : quiet_ < .25 ? "selector.quiet_wait" : "selector.idle";
        }
        const bool fire_start = shot && i.fire_on && i.hand < 2;
        // A loop that ends (stopped walking, view moved) fades out over 80 ms like a shot return instead of snapping to READY
        if (!fire_start && next == none && (action_ == idle || action_ == walk || action_ == run) && out_.weight > 0) {
            reason_ = "selector.release";
            returning_ = .08;
            return_weight_ = out_.weight;
            out_.start = false;
            out_.stop = false;
            return out_;
        }
        if (!fire_start)
            enter(next,
                  proc && request && next == flourish && action_ == flourish); // A new X restarts a running flourish
        if (action_ != none) {
            auto c = clip(family_, action_);
            c.seconds = duration();
            double w = elapsed_ / .08;
            if (!c.loop) w = (std::min)(w, (c.seconds - elapsed_) / .08);
            out_.weight = float((std::max)(0., (std::min)(1., w)));
        }
        return out_;
    }
};
}
