#pragma once
#include <cmath>
#include <cstdint>
namespace kja_fpaction {
// Presentation only. This helper never consumes input, schedules shots, changes heat, or supplies damage. The caller
// must qualify current native ownership.
struct Owner {
    uint64_t session = 0;
    uint32_t epoch = 0, actor = 0, equip_revision = 0, weapon = 0;
    unsigned hand = 0;
    uint32_t left_weapon = 0;
    bool valid() const { return session && epoch && actor && equip_revision && weapon && hand < 2; }
    bool same(const Owner& b) const {
        return session == b.session && epoch == b.epoch && actor == b.actor && equip_revision == b.equip_revision &&
               weapon == b.weapon && hand == b.hand && left_weapon == b.left_weapon;
    }
};
enum class Action { none, inspect, heat_in, heat_hold, heat_out };
inline const char* name(Action a) {
    switch (a) {
        case Action::inspect: return "fp_inspect";
        case Action::heat_in: return "fp_heat_in";
        case Action::heat_hold: return "fp_heat";
        case Action::heat_out: return "fp_heat_out";
        default: return nullptr;
    }
}
inline double length(Action a) {
    switch (a) {
        case Action::inspect: return 2.8;
        case Action::heat_in: return .4;
        case Action::heat_hold: return 1.;
        case Action::heat_out: return .4;
        default: return 0;
    }
}
struct Input {
    Owner owner{};
    double dt = 0;
    bool available = false, armed = false, paused = false, busy = false;
    bool quiet_verified = false;                    // no motion, turn, recent combat, target threat or UI ownership
    bool accepted_fire = false;                     // already deduplicated, current owner, game accepted it
    bool heat_verified = false, overheated = false; // current weapon, epoch, fresh actual HEAT01 status
};
struct Request {
    Action action = Action::none;
    bool play = false, release = false;
    double cursor = 0;
};
class Motion {
    Owner owner_{};
    Action action_ = Action::none;
    double elapsed_ = 0, quiet_ = 0, cooldown_ = 0;
    bool faulted_ = false;
    Request enter(Action next, bool release = false) {
        const bool change = next != action_;
        action_ = next;
        if (change) elapsed_ = 0;
        return {action_, change && next != Action::none, release || (change && next == Action::none), elapsed_};
    }

public:
    void reset() {
        owner_ = {};
        action_ = Action::none;
        elapsed_ = quiet_ = cooldown_ = 0;
        faulted_ = false;
    }
    void native_failure() {
        faulted_ = true;
        action_ = Action::none;
        elapsed_ = quiet_ = 0;
    }
    Action current() const { return action_; }
    Request step(const Input& in) {
        if (!in.owner.valid() || !std::isfinite(in.dt) || in.dt < 0 || in.dt > .5) {
            const bool owned = action_ != Action::none;
            reset();
            return {Action::none, false, owned, 0};
        }
        bool retire = false;
        if (!owner_.same(in.owner)) {
            retire = action_ != Action::none;
            reset();
            owner_ = in.owner;
        }
        if (faulted_) return {Action::none, false, retire, 0};
        if (!in.available || !in.armed || in.busy) {
            quiet_ = 0;
            cooldown_ = 18;
            return enter(Action::none, retire);
        }
        // Preserve the displayed pose and game-time timers. Caller drains event latches during pause; a paused accepted_fire
        // input is deliberately never queued.
        if (in.paused) return {action_, false, retire, elapsed_};
        cooldown_ = cooldown_ > in.dt ? cooldown_ - in.dt : 0;
        if (in.accepted_fire) {
            quiet_ = 0;
            cooldown_ = 18;
            return enter(Action::none, retire);
        }
        const bool hot = in.heat_verified && in.overheated;
        if (hot) {
            quiet_ = 0;
            cooldown_ = 18;
            if (action_ != Action::heat_in && action_ != Action::heat_hold) return enter(Action::heat_in, retire);
            elapsed_ += in.dt;
            if (action_ == Action::heat_in && elapsed_ + 1e-9 >= length(action_))
                return enter(Action::heat_hold, retire);
            // Loop is native; do not resubmit a fresh clip each frame or each second.
            return {action_, false, retire, elapsed_};
        }
        if (action_ == Action::heat_in || action_ == Action::heat_hold) {
            // Missing/stale evidence cannot mean cooldown completed. Release ownership.
            if (!in.heat_verified) return enter(Action::none, true);
            return enter(Action::heat_out, retire);
        }
        if (action_ == Action::heat_out) {
            elapsed_ += in.dt;
            if (elapsed_ + 1e-9 >= length(action_)) return enter(Action::none, true);
            return {action_, false, retire, elapsed_};
        }
        if (!in.quiet_verified) {
            quiet_ = 0;
            cooldown_ = 18;
            return enter(Action::none, retire);
        }
        if (action_ == Action::inspect) {
            elapsed_ += in.dt;
            if (elapsed_ + 1e-9 >= length(action_)) {
                quiet_ = 0;
                cooldown_ = 30;
                return enter(Action::none, true);
            }
            return {action_, false, retire, elapsed_};
        }
        quiet_ += in.dt;
        if (quiet_ + 1e-9 >= 12 && cooldown_ <= 0) {
            quiet_ = 0;
            return enter(Action::inspect, retire);
        }
        return {Action::none, false, retire, 0};
    }
};
}
