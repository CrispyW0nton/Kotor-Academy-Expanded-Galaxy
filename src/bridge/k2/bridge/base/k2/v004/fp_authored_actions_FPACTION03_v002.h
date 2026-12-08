#pragma once
// The automatic quiet flourish/fidget is unchanged.
namespace kja_fprifle01_x {
inline bool manual_moving = true;
}
#include "fp_run_motion_FPRUN01_v001.h"
#include <cmath>
#include <cstdint>
namespace kja_fpauthored {
using Family = kja_fprun::Family;
enum class Action : unsigned {
    none,
    idle,
    fire,
    draw,
    holster,
    inspect,
    spin,
    heat_in,
    heat_hold,
    heat_out,
    run,
    overheat,
    fire_right,
    fire_left,
    holstered_idle,
    holstered_run,
    fidget,
    flourish_disruptor,
    flourish_bowcaster,
    count
};
inline const char* name(Family f, Action a) {
    static const char* names[4][unsigned(Action::count)] = {
        {nullptr, "fp_idle", "fp_fire", "fp_draw", "fp_holster", "fp_inspect", "fp_rfl_flr", "fp_vent_in", "fp_vent",
         "fp_vent_out", "fp_run", "fp_overheat", nullptr, nullptr, "fp_holstered_idle", "fp_holstered_run", "fp_fidget",
         "fp_dsr_flr", "fp_bow_flr"},
        {nullptr, "fp_pst_idle", "fp_pst_fire", "fp_pst_draw", "fp_pst_holster", "fp_pst_inspect", "fp_pst_spin",
         "fp_pst_vent_in", "fp_pst_vent", "fp_pst_vent_out", "fp_pst_run", "fp_pst_overheat", nullptr, nullptr,
         "fp_holstered_idle", "fp_holstered_run", "fp_pst_fidget", nullptr, nullptr},
        {nullptr, "fp_dual_idle", "fp_dual_fire", "fp_dual_draw", "fp_dual_holster", "fp_dual_inspect", "fp_dual_spin",
         "fp_dual_vent_in", "fp_dual_vent", "fp_dual_vent_out", "fp_dual_run", "fp_dual_overheat", "fp_dual_fire_r",
         "fp_dual_fire_l", "fp_holstered_idle", "fp_holstered_run", "fp_dual_fidget", nullptr, nullptr},
        {nullptr, "fp_hvy_idle", "fp_hvy_fire", "fp_hvy_draw", "fp_hvy_holster", "fp_hvy_inspect", "fp_hvy_flr",
         "fp_hvy_vent_in", "fp_hvy_vent", "fp_hvy_vent_out", "fp_hvy_run", "fp_hvy_overheat", nullptr, nullptr,
         "fp_holstered_idle", "fp_holstered_run", "fp_hvy_fidget", nullptr, nullptr}};
    return unsigned(f) < 4 && unsigned(a) < unsigned(Action::count) ? names[unsigned(f)][unsigned(a)] : nullptr;
}
inline bool loop(Action a) {
    return a == Action::idle || a == Action::heat_hold || a == Action::run || a == Action::holstered_idle ||
           a == Action::holstered_run;
}
inline unsigned flags(Action a) {
    return loop(a) ? 0x42u : 0x43u;
}
// Only transport syntax: NOT asset, contact, skin, duration or art admission.
inline bool transport(const char* clip, unsigned f) {
    for (unsigned family = 0; family < 4; ++family)
        for (unsigned action = 1; action < unsigned(Action::count); ++action)
            if (kja_fprun::eq(clip, name(Family(family), Action(action))) && f == flags(Action(action))) return true;
    return false;
}
inline double quiet_timeout = 18.;
inline bool idle_fidgets = true;
struct Clip {
    bool reviewed = false, native_verified = false;
    double seconds = 0;
};
struct Binding {
    kja_fprun::Binding equipment{};
    uint64_t revision = 0;
    Clip clips[unsigned(Action::count)]{};
    // True only with an established lifecycle that retains the old owned scene after gameplay holsters it. Existing FPVM
    // visible does NOT supply this.
    bool holster_lifecycle_verified = false, unarmed_lifecycle_verified = false;
    bool production_states = false; // extended native registry carries FP19A clips
};
inline bool clip_ok(const Binding& b, Action a) {
    if (a == Action::none || !name(b.equipment.family, a)) return false;
    const auto& c = b.clips[unsigned(a)];
    return c.reviewed && c.native_verified && std::isfinite(c.seconds) && c.seconds > 0 && c.seconds <= 30;
}
// Neutral release remains in the current private owner; do not keep a spin or arm-swing loop running after the action
// policy yields to a busy owner.
inline const char* release_clip(const Binding& b, bool drawn) {
    const auto a = drawn ? Action::idle : Action::holstered_idle;
    if (!drawn && (!b.holster_lifecycle_verified || !b.unarmed_lifecycle_verified)) return nullptr;
    return clip_ok(b, a) ? name(b.equipment.family, a) : nullptr;
}
struct Event {
    kja_fpaction::Owner owner{};
    uint64_t serial = 0;
    unsigned hand = 0;
    bool accepted_current = false; // current native acceptance/freshness verified by caller
};
struct Input {
    kja_fprun::Equipment equipment{};
    uint64_t frame = 0;
    double dt = 0;
    bool visible = false, drawn = false, paused = false, busy = false;
    bool quiet_verified = false, run_verified = false, heat_verified = false, overheated = false;
    Event shot{}, draw{};
    uint64_t flourish_request = 0;
    bool flourish_stationary = true;
};
struct Command {
    const char* clip = nullptr;
    unsigned flags = 0;
    bool play = false, release = false, retain_holstered_scene = false;
    Action action = Action::none;
    double cursor = 0;
};
// One call per simulation frame before the EXISTING native pose clock. The selector never advances the model, consumes
// controls or creates shot/heat data.
class Motion {
    kja_fpaction::Owner owner_{};
    uint64_t asset_ = 0, cache_ = 0, binding_ = 0, frame_ = 0, shot_ = 0, draw_ = 0, flourish_ = 0;
    Family family_ = Family::rifle;
    Action action_ = Action::none;
    double elapsed_ = 0, quiet_ = 0, cooldown_ = 0;
    bool last_drawn_ = false, spin_next_ = false, faulted_ = false, hot_seen_ = false, manual_flourish_ = false;
    Command command(bool play = false, bool release = false) const {
        return {name(family_, action_), flags(action_), play, release, action_ == Action::holster, action_, elapsed_};
    }
    Command enter(Action a, bool force = false) {
        bool changed = a != action_ || force;
        action_ = a;
        if (changed) {
            elapsed_ = 0;
            manual_flourish_ = false;
        }
        return command(changed && a != Action::none, changed && a == Action::none);
    }
    bool consume(const Event& e, uint64_t& serial) {
        if (e.hand > 1 || (!owner_.left_weapon && e.hand) || !e.accepted_current || !e.owner.same(owner_) ||
            !e.serial || e.serial <= serial)
            return false;
        serial = e.serial;
        return true;
    }

public:
    void reset() { *this = {}; }
    Action current() const { return action_; }
    double cursor() const { return elapsed_; }
    void failure() {
        faulted_ = true;
        action_ = Action::none;
    }
    Command step(const Input& i, const Binding& b) {
        const bool had = action_ != Action::none;
        // Reuse exact effective-resource/cache admission; run_clip_verified is its historical completeness bit. No caller may
        // set it from filename existence.
        if (!i.frame || !b.revision || !kja_fprun::admitted(i.equipment, b.equipment) || !clip_ok(b, Action::idle) ||
            !(b.equipment.family == Family::dual ? (clip_ok(b, Action::fire_right) && clip_ok(b, Action::fire_left))
                                                 : clip_ok(b, Action::fire)) ||
            !std::isfinite(i.dt) || i.dt < 0 || i.dt > .5) {
            reset();
            auto c = command();
            c.release = had;
            return c;
        }
        const bool changed = !owner_.same(i.equipment.owner) || asset_ != i.equipment.asset_revision ||
                             cache_ != i.equipment.cache_revision || binding_ != b.revision ||
                             family_ != b.equipment.family;
        if (changed) {
            reset();
            owner_ = i.equipment.owner;
            asset_ = i.equipment.asset_revision;
            cache_ = i.equipment.cache_revision;
            binding_ = b.revision;
            family_ = b.equipment.family;
            last_drawn_ = i.drawn;
            flourish_ = i.flourish_request;
        }
        if (faulted_) return {};
        if (frame_ == i.frame) return command();
        if (frame_ && i.frame < frame_) {
            failure();
            return {nullptr, 0, false, had};
        }
        frame_ = i.frame;
        // Drain once even while paused/busy. Never replay a shot or draw on resume.
        const bool shot = consume(i.shot, shot_), draw = consume(i.draw, draw_);
        const bool flourish = i.flourish_request > flourish_;
        flourish_ = i.flourish_request;
        const bool holstered = last_drawn_ && !i.drawn;
        last_drawn_ = i.drawn;
        if (!i.visible || i.busy) {
            quiet_ = 0;
            cooldown_ = 18;
            return enter(Action::none);
        }
        if (i.paused) {
            if (changed) {
                auto c = enter(Action::none);
                c.release = had;
                return c;
            }
            return command();
        }
        elapsed_ += i.dt;
        cooldown_ = cooldown_ > i.dt ? cooldown_ - i.dt : 0;
        if (!i.drawn) {
            quiet_ = 0;
            cooldown_ = 18;
            if (holstered && b.holster_lifecycle_verified && clip_ok(b, Action::holster)) return enter(Action::holster);
            if (action_ == Action::holster && elapsed_ < b.clips[unsigned(Action::holster)].seconds) return command();
            if (b.unarmed_lifecycle_verified && clip_ok(b, Action::holstered_idle))
                return enter(i.run_verified && clip_ok(b, Action::holstered_run) ? Action::holstered_run
                                                                                 : Action::holstered_idle);
            return enter(Action::none);
        }
        // Accepted gameplay fire wins even during a draw, spin or heat transition.
        if (shot) {
            quiet_ = 0;
            cooldown_ = 18;
            return enter(
                family_ == Family::dual ? (i.shot.hand ? Action::fire_left : Action::fire_right) : Action::fire, true);
        }
        if (draw && clip_ok(b, Action::draw)) {
            quiet_ = 0;
            cooldown_ = 18;
            return enter(Action::draw, true);
        }
        if (action_ == Action::fire || action_ == Action::fire_left || action_ == Action::fire_right ||
            action_ == Action::draw) {
            if (elapsed_ < b.clips[unsigned(action_)].seconds) return command();
        }
        // A single authored overheat is a presentation once per observed hot episode. Finishing its duration never clears
        // native heat or unlocks gameplay firing.
        if (i.heat_verified && !i.overheated) hot_seen_ = false;
        if (!(b.production_states && clip_ok(b, Action::heat_in) && clip_ok(b, Action::heat_hold) &&
              clip_ok(b, Action::heat_out)) &&
            clip_ok(b, Action::overheat)) {
            if (action_ == Action::overheat) {
                if (!i.heat_verified) return enter(Action::idle);
                if (elapsed_ < b.clips[unsigned(Action::overheat)].seconds) return command();
            }
            if (i.heat_verified && i.overheated && !hot_seen_) {
                hot_seen_ = true;
                quiet_ = 0;
                cooldown_ = 18;
                return enter(Action::overheat);
            }
            if (i.heat_verified && i.overheated) {
                quiet_ = 0;
                cooldown_ = 18;
                return enter(Action::idle);
            }
        }
        if (i.heat_verified && i.overheated && clip_ok(b, Action::heat_in) && clip_ok(b, Action::heat_hold)) {
            quiet_ = 0;
            cooldown_ = 18;
            if (action_ == Action::heat_hold) return command();
            if (action_ == Action::heat_in)
                return elapsed_ >= b.clips[unsigned(action_)].seconds ? enter(Action::heat_hold) : command();
            const bool seen = hot_seen_;
            hot_seen_ = true;
            return enter(seen ? Action::heat_hold : Action::heat_in);
        }
        if (action_ == Action::heat_in || action_ == Action::heat_hold) {
            if (i.heat_verified && clip_ok(b, Action::heat_out)) return enter(Action::heat_out);
            return enter(Action::idle); // stale heat is not inferred cooldown
        }
        if (action_ == Action::heat_out && elapsed_ < b.clips[unsigned(action_)].seconds) return command();
        // Manual X is cancellable and never changes accepted-shot authority.
        if (flourish && (kja_fprifle01_x::manual_moving || (!i.run_verified && i.flourish_stationary))) {
            const auto a =
                !b.production_states
                    ? ((family_ == Family::single || family_ == Family::dual) && clip_ok(b, Action::spin)
                           ? Action::spin
                           : Action::inspect)
                : family_ == Family::rifle && b.equipment.base[0] == 21 && clip_ok(b, Action::flourish_disruptor)
                    ? Action::flourish_disruptor
                : family_ == Family::rifle && b.equipment.base[0] == 19 && clip_ok(b, Action::flourish_bowcaster)
                    ? Action::flourish_bowcaster
                : clip_ok(b, Action::spin) ? Action::spin
                                           : Action::inspect;
            if (clip_ok(b, a)) {
                quiet_ = 0;
                cooldown_ = 18;
                auto c = enter(a, true);
                manual_flourish_ = true;
                return c;
            }
        }
        if (manual_flourish_ &&
            (action_ == Action::spin || action_ == Action::inspect || action_ == Action::flourish_disruptor ||
             action_ == Action::flourish_bowcaster) &&
            (kja_fprifle01_x::manual_moving || (!i.run_verified && i.flourish_stationary))) {
            if (elapsed_ < b.clips[unsigned(action_)].seconds) return command();
            quiet_ = 0;
            cooldown_ = 30;
        }
        if (action_ == Action::fidget) {
            if (i.quiet_verified && elapsed_ < b.clips[unsigned(Action::fidget)].seconds) return command();
            quiet_ = 0;
            cooldown_ = 0;
            return enter(Action::idle);
        }
        if (!i.quiet_verified) {
            quiet_ = 0;
            cooldown_ = 18;
        }
        if ((action_ == Action::inspect || action_ == Action::spin) && i.quiet_verified) {
            if (elapsed_ < b.clips[unsigned(action_)].seconds) return command();
            quiet_ = 0;
            cooldown_ = 30;
        }
        if (i.run_verified && clip_ok(b, Action::run)) return enter(Action::run);
        if (i.quiet_verified) {
            quiet_ += i.dt;
            if (quiet_ >= (b.production_states && clip_ok(b, Action::fidget) ? quiet_timeout : 12) && cooldown_ <= 0) {
                const Action next = b.production_states && clip_ok(b, Action::fidget)
                                        ? (idle_fidgets ? Action::fidget : Action::none)
                                    : spin_next_ && clip_ok(b, Action::spin) ? Action::spin
                                                                             : Action::inspect;
                if (clip_ok(b, next)) {
                    quiet_ = 0;
                    spin_next_ = !spin_next_;
                    return enter(next);
                }
            }
        }
        return enter(Action::idle);
    }
};
}
