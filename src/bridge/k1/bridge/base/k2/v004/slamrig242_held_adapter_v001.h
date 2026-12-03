#pragma once
#include "slamrig242_pose_v001.h"

namespace kja_slamrig242 {
// Phase values from SLAMHELD242's wire. Only Floor supplies collision evidence.
enum class PeerCue : unsigned {
    cancel = 32, floor = 33, impact = 34, lift = 35, hold = 36,
    flail = 37, drop = 38, down = 39, getUp = 40
};

struct HeldPresentation {
    Cast owner{};
    Phase phase = Phase::lift;
    float enteredSeconds = 0.f;
    float floorSeconds = -1.f;

    bool accept(PeerCue cue, const Cast& current, float now) {
        if (!owner.matches(current) || !std::isfinite(now) || now < enteredSeconds)
            return false;
        switch (cue) {
        case PeerCue::cancel:
            *this = {};
            return true;
        case PeerCue::floor:
            if (phase != Phase::drop || floorSeconds >= 0.f)
                return false;
            floorSeconds = now;
            return true;
        case PeerCue::lift:
            return phase == Phase::lift; // Includes the companion's acknowledged post retry.
        case PeerCue::hold:
        case PeerCue::flail:
            if (phase == Phase::hold)
                return true; // Keep one animation clock through HoldPose and FlailPose.
            if (phase != Phase::lift)
                return false;
            phase = Phase::hold;
            break;
        case PeerCue::drop:
            if (phase != Phase::hold && phase != Phase::lift)
                return false;
            phase = Phase::drop;
            break;
        case PeerCue::impact:
            return false; // Actual impact belongs to the companion settlement and effect path.
        case PeerCue::down:
            if (phase != Phase::drop || floorSeconds < 0.f)
                return false;
            phase = Phase::down;
            break;
        case PeerCue::getUp:
            if (phase != Phase::down)
                return false;
            phase = Phase::recover;
            break;
        default: return false;
        }
        enteredSeconds = now;
        return true;
    }

    Pose evaluate(const Rig& rig, const Variant& variant, const Cast& live, float now) const {
        const auto* floorOwner = floorSeconds < 0.f ? nullptr : &owner;
        const float sinceFloor = now - floorSeconds;
        const float followThrough = variant.slam.seconds - variant.slam.hit;
        if (phase == Phase::down && floorOwner && sinceFloor < followThrough)
            return sample(rig, variant, Mode::jka, Phase::drop, live, owner,
                          0.f, floorOwner, sinceFloor);
        return sample(rig, variant, Mode::jka, phase, live, owner,
                      now - enteredSeconds, floorOwner, sinceFloor);
    }
};
} // namespace kja_slamrig242
