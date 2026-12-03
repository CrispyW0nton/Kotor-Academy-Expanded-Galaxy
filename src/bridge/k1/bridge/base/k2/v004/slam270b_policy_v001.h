#pragma once
#include "slamrig242_held_adapter_v001.h"
#include "slam270b_wire_v001.h"
#include "slam325_release_v001.h"

namespace kja_slam270b {
using namespace kja_slamrig242;

struct Lease {
    HeldPresentation track{};
    std::uint64_t started = 0;
    std::uint32_t lastSerial = 0;
    bool retired = false;
    float heldSecondsAtDrop = -1.f;

    float time(std::uint64_t now) const {
        return now >= started ? float(now - started) * .001f : -1.f;
    }

    void cue(PeerCue event, const Cast& key, std::uint32_t serial, std::uint64_t now) {
        if (retired || !key.matches(key) || !serial) return;
        if (!track.owner.matches(track.owner)) {
            if (event != PeerCue::lift) return;
            track.owner = key;
            started = now;
        }
        if (!track.owner.matches(key) || (lastSerial && std::int32_t(serial - lastSerial) <= 0)) return;
        const float at = time(now);
        const float held = track.phase == Phase::hold ? at - track.enteredSeconds : -1.f;
        if (track.accept(event, key, at)) {
            lastSerial = serial;
            if (event == PeerCue::drop) heldSecondsAtDrop = held;
        }
    }

    void floor(const Cast& key, std::uint64_t now) {
        if (!active(key) || track.floorSeconds >= 0.f) return;
        if (!track.accept(PeerCue::floor, key, time(now))) retired = true;
    }

    bool active(const Cast& key) const { return !retired && track.owner.matches(key); }

    Pose evaluate(const Rig& rig, const Variant& variant, const Cast& key, std::uint64_t now) const {
        if (!active(key)) return {};
        const float clock = time(now);
        auto pose = track.evaluate(rig, variant, key, clock);
        if (track.phase == Phase::lift && valid(pose.clip)) {
            const float fit = float(kja_slam270b_wire::liftMs) * .001f;
            pose.cursor = std::clamp((clock - track.enteredSeconds) / fit, 0.f, 1.f) * pose.clip.seconds;
        } else if (track.phase == Phase::down && pose.clip.name == rig.down.name && valid(pose.clip)) {
            const float followEnd = track.floorSeconds + variant.slam.seconds - variant.slam.hit;
            const float downStart = std::max(followEnd, track.enteredSeconds);
            pose.cursor = std::fmod(std::max(0.f, clock - downStart), pose.clip.seconds);
        }
        if (track.phase == Phase::drop && track.floorSeconds < 0.f &&
            heldSecondsAtDrop >= 0.f && (kja_slam325::directCreature(rig) || !std::strcmp(rig.provider,"s_male01")))
            return kja_slam325::airborneRelease(variant, pose, heldSecondsAtDrop, clock - track.enteredSeconds);
        return pose;
    }
};

inline bool admits(const Rig& rig, const Variant& choice, float headroom) {
    return choice.enabled && std::isfinite(headroom) &&
        choice.headroom * rig.inheritedScale + .10f <= headroom;
}

inline bool renderZ(float& z, float sweptFeet, float scale, const FootSample* keys,
                    unsigned count, const Pose& pose) {
    if (!keys || count < 2 || !valid(pose.clip) || !std::isfinite(pose.cursor) ||
        pose.cursor < 0.f || pose.cursor > pose.clip.seconds ||
        std::fabs(keys[count - 1].seconds - pose.clip.seconds) > .002f) return false;
    const float cursor = std::min(pose.cursor, keys[count - 1].seconds);
    const auto* end = keys + count;
    const auto* after = std::lower_bound(keys + 1, end, cursor,
        [](const FootSample& key, float t) { return key.seconds < t; });
    return after != end && alignedRenderZ(z, sweptFeet, scale, after[-1], *after, cursor);
}
}
