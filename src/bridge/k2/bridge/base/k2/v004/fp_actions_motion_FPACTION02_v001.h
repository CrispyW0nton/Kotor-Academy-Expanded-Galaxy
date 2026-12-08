#pragma once
#include "fp_weapon_actions_FPACTION01_v001.h"
#include "../../protocol/kja_heat_identity_FPACTION02_v001.h"
#include "fp_rifle_motion_FPRIFLE01_v001.h"
namespace kja_fpactions {
struct Command {
    const char* clip = nullptr;
    unsigned flags = 0;
    bool play = false;
};
// One selected native clip and one native time evaluation per simulation frame. The action layer owns no extra native
// clocks, event queues or render hooks.
class Motion {
    kja_fpaction::Motion action_;
    kja_fprifle::Motion rifle_;
    unsigned actions_ = 0;
    bool faulted_ = false;

public:
    void reset() {
        action_.reset();
        rifle_.reset();
        faulted_ = false;
    }
    void failure() {
        faulted_ = true;
        action_.native_failure();
    }
    Command step(kja_fpaction::Input input, kja_fprifle::Aim aim, uint64_t shot, bool fresh, float dt) {
        if (faulted_) return {};
        input.dt = dt;
        input.accepted_fire = fresh;
        auto a = action_.step(input);
        if (a.action != kja_fpaction::Action::none) {
            rifle_.reset();
            if (a.play) ++actions_;
            return {kja_fpaction::name(a.action), 0x42u | (a.action == kja_fpaction::Action::heat_hold ? 0u : 1u),
                    a.play};
        }
        if (a.release) rifle_.reset();
        const auto b = rifle_.step(input.available, input.paused, aim, shot, dt, fresh);
        return {kja_fprifle::name(b.clip), kja_fprifle::flags(b.clip), b.play};
    }
    const char* clip() const {
        auto a = action_.current();
        return a != kja_fpaction::Action::none ? kja_fpaction::name(a) : kja_fprifle::name(rifle_.current());
    }
    bool base_ready() const {
        return action_.current() == kja_fpaction::Action::none && rifle_.current() == kja_fprifle::Clip::idle;
    }
    bool action_owned() const { return action_.current() != kja_fpaction::Action::none; }
    unsigned action_plays() const { return actions_; }
};
// Conservative observed quiet motion. A missing/stale sample never admits quiet; a repeated still-fresh stationary
// sample retains its last result. The native caller additionally checks combat/threat and authoritative busy state.
class Quiet {
    uint64_t owner_ = 0;
    uint32_t sequence_ = 0;
    double yaw_ = 0, pitch_ = 0, x_ = 0, y_ = 0, z_ = 0;
    bool have_ = false, calm_ = false;

public:
    void reset() { *this = {}; }
    bool sample(uint64_t owner, uint32_t sequence, bool fresh, bool eligible, double yaw, double pitch, double x,
                double y, double z, double speed2) {
        const bool finite = std::isfinite(yaw) && std::isfinite(pitch) && std::isfinite(x) && std::isfinite(y) &&
                            std::isfinite(z) && std::isfinite(speed2);
        if (!owner || !fresh || !eligible || !finite || speed2 < 0) {
            reset();
            return false;
        }
        if (have_ && owner == owner_ && sequence == sequence_) return calm_;
        if (have_ && owner == owner_ && int32_t(sequence - sequence_) <= 0) {
            reset();
            return false;
        }
        double dy = std::remainder(yaw - yaw_, 6.283185307179586);
        double dx = x - x_, dz = z - z_, dypos = y - y_;
        bool calm = have_ && owner == owner_ && speed2 <= .0001 && std::fabs(dy) <= .003490658504 &&
                    std::fabs(pitch - pitch_) <= .2 && dx * dx + dypos * dypos + dz * dz <= .000001;
        owner_ = owner;
        sequence_ = sequence;
        yaw_ = yaw;
        pitch_ = pitch;
        x_ = x;
        y_ = y;
        z_ = z;
        have_ = true;
        calm_ = calm;
        return calm;
    }
};
}
