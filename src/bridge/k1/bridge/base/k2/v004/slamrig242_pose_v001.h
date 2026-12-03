#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kja_slamrig242 {

enum class Mode { classic, jka };
enum class Phase { lift, hold, drop, down, recover };
enum class Clock { once, loop, floor_sync };

struct Clip {
    const char* name;
    float seconds;
    float hit;
};

struct Variant {
    float headroom;
    bool enabled;
    Clip continuous;
    Clip lift;
    Clip hold;
    Clip slam;
};

struct Rig {
    const char* model;
    const char* provider;
    float inheritedScale;
    Variant variants[4];
    Clip down;
    Clip recover;
};

struct Cast {
    std::uint32_t object, generation, ownerEpoch, serial;

    bool matches(const Cast& other) const {
        return object && generation && ownerEpoch && serial &&
               object == other.object && generation == other.generation &&
               ownerEpoch == other.ownerEpoch && serial == other.serial;
    }
};

struct Pose {
    Clip clip{};
    Clock clock = Clock::once;
    float cursor = 0.f;
};

struct FootSample {
    float seconds;
    float localMetres;
};

// JKA's entity moves its collision hull. This aligns only the rendered model
// to the swept foot plane, compensating for the lift already in the take.
inline bool alignedRenderZ(float& result, float sweptFeetMetres, float inheritedScale,
                           const FootSample& before, const FootSample& after, float cursor) {
    if (!std::isfinite(sweptFeetMetres) || !std::isfinite(inheritedScale) || inheritedScale <= 0.f ||
        !std::isfinite(cursor) || !std::isfinite(before.seconds) || !std::isfinite(after.seconds) ||
        !std::isfinite(before.localMetres) || !std::isfinite(after.localMetres) ||
        before.seconds > after.seconds || cursor < before.seconds || cursor > after.seconds)
        return false;
    const float width = after.seconds - before.seconds;
    const float t = width > 0.f ? (cursor - before.seconds) / width : 0.f;
    const float foot = before.localMetres + t * (after.localMetres - before.localMetres);
    const float z = sweptFeetMetres - inheritedScale * foot;
    if (!std::isfinite(z))
        return false;
    result = z;
    return true;
}

inline const Variant* choose(const Rig& rig, float aboveFeet) {
    if (!std::isfinite(aboveFeet) || aboveFeet < 0.f ||
        !std::isfinite(rig.inheritedScale) || rig.inheritedScale <= 0.f)
        return nullptr;
    for (const auto& row : rig.variants)
        if (row.enabled && std::isfinite(row.headroom) && row.headroom > 0.f &&
            row.headroom * rig.inheritedScale + .10f <= aboveFeet)
            return &row;
    return nullptr;
}

inline bool valid(const Clip& c) {
    return c.name && *c.name && std::isfinite(c.seconds) && c.seconds > 0.f &&
           std::isfinite(c.hit) && c.hit >= 0.f && c.hit < c.seconds;
}

// A matching contact receipt is supplied by the current collision owner.
// This function evaluates presentation only. It cannot acknowledge impact or apply damage.
inline Pose sample(const Rig& rig, const Variant& v, Mode mode, Phase phase,
                   const Cast& active, const Cast& poseOwner, float elapsed,
                   const Cast* contactOwner = nullptr, float sinceContact = 0.f) {
    if (!v.enabled || !active.matches(poseOwner) || !std::isfinite(elapsed) || elapsed < 0.f)
        return {};
    const bool contact = contactOwner && active.matches(*contactOwner) &&
                         std::isfinite(sinceContact) && sinceContact >= 0.f;
    Clip clip{};
    Clock clock = Clock::once;
    if (phase == Phase::recover || phase == Phase::down) {
        if (!contact)
            return {};
        clip = phase == Phase::down ? rig.down : rig.recover;
        if (phase == Phase::down)
            clock = Clock::loop;
    } else if (mode == Mode::classic) {
        clip = v.continuous;
        clock = Clock::floor_sync;
    } else {
        switch (phase) {
        case Phase::lift: clip = v.lift; break;
        case Phase::hold: clip = v.hold; clock = Clock::loop; break;
        case Phase::drop: clip = v.slam; clock = Clock::floor_sync; break;
        default: return {};
        }
    }
    if (!valid(clip))
        return {};
    if (clock == Clock::loop)
        elapsed = std::fmod(elapsed, clip.seconds);
    else if (clock == Clock::floor_sync) {
        if (!(clip.hit > 0.f))
            return {};
        // Hold one sample shy of contact while physics still has the actor airborne.
        elapsed = contact ? clip.hit + sinceContact
                          : std::min(elapsed, std::max(0.f, clip.hit - 1.f / 30.f));
    }
    return {clip, clock, std::min(elapsed, clip.seconds)};
}

} // namespace kja_slamrig242
