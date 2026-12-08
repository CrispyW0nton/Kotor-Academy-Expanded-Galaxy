#pragma once
#include <cmath>
#include <cstdint>

namespace kja_animwire01 {
// Enable only with the newly approved paired providers.
inline constexpr bool slamAssetsApproved = false;
enum class Rig : uint32_t { none, human, hk };
constexpr uint32_t rigShift = 29;
constexpr uint32_t rigMask = 3u << rigShift;
constexpr uint32_t slamShift = 16;
constexpr uint32_t slamMask = 15u << slamShift;
constexpr uint32_t slamReady = 1u << 31;
constexpr uint32_t slamRecovery = 1u << 28;

inline Rig rig(uint32_t flags) {
    return Rig((flags & rigMask) >> rigShift);
}
inline uint32_t rigBits(Rig value) {
    return uint32_t(value) << rigShift;
}

enum class Slam : uint32_t { none, hi, md, lo, gd, down, getup };
struct Variant {
    const char* lift;
    const char* hold;
    const char* slam;
    const char* victim;
    int slamHitMs;
    int victimHitMs;
    int victimLengthMs;
};

inline constexpr Variant variants[] = {
    {"kja_fsl_lift_hi", "kja_fsl_hold_hi", "kja_fsl_slam_hi", "kja_fsl_vic_hi", 300, 1233, 1500},
    {"kja_fsl_lift_md", "kja_fsl_hold_md", "kja_fsl_slam_md", "kja_fsl_vic_md", 200, 1133, 1400},
    {"kja_fsl_lift_lo", "kja_fsl_hold_lo", "kja_fsl_slam_lo", "kja_fsl_vic_lo", 200, 1133, 1400},
    {"kja_fsl_lift_gd", "kja_fsl_hold_gd", "kja_fsl_slam_gd", "kja_fsl_vic_gd", 233, 1033, 1300},
};

inline const Variant* variant(Slam value) {
    const auto i = uint32_t(value);
    return i >= 1 && i <= 4 ? &variants[i - 1] : nullptr;
}

inline Slam clearance(Rig family, float metres) {
    constexpr float human[] = {5.67f, 3.77f, 2.57f, 1.88f, .79f};
    constexpr float hk[] = {6.34f, 4.44f, 3.28f, 2.20f, 1.20f};
    if (!std::isfinite(metres) || metres < 0 || (family != Rig::human && family != Rig::hk)) return Slam::none;
    const auto* heights = family == Rig::hk ? hk : human;
    for (unsigned i = 0; i < 5; ++i)
        if (heights[i] + .10f <= metres) return Slam(i + 1);
    return Slam::none;
}

inline uint32_t slamBits(Slam value) {
    return uint32_t(value) << slamShift;
}
inline Slam slamPose(uint32_t status) {
    const auto value = Slam((status & slamMask) >> slamShift);
    return value <= Slam::getup ? value : Slam::none;
}
inline const char* clip(Rig family, Slam value) {
    if (const auto* v = variant(value)) return v->victim;
    if (value == Slam::down) return "kja_fsl_down";
    if (value == Slam::getup && family == Rig::hk) return "g1z1";
    return nullptr;
}

inline constexpr int bashHitMs = 533;
inline constexpr int bashLengthMs = 1500;
inline constexpr int wristHitMs = 400;
inline constexpr int flameInMs = 333;
inline constexpr int flameOutMs = 400;
inline constexpr int deathMs = 500;

struct FireClock {
    int began = 0;
    int next = 0;
    unsigned clip = 0;
    bool offered = false;

    // A clip can expose several markers. Each shot still needs a brain offer.
    bool step(int now, unsigned wanted, bool offer, bool permitted, unsigned single, unsigned burst, unsigned peek) {
        if (!permitted || (clip && now < began)) {
            *this = {};
            return false;
        }
        const int duration = clip == peek ? 1300 : clip == burst ? 1000 : 500;
        if (clip && now - began >= duration) *this = {};
        if (!clip && offer) {
            began = now;
            clip = wanted;
        }
        if (!clip) return false;
        const int elapsed = now - began;
        const int marks[] = {clip == peek ? 433 : 100, clip == peek ? 700 : 367, 633};
        const int count = clip == burst ? 3 : clip == peek ? 2 : clip == single ? 1 : 0;
        if (next >= count) return false;
        offered |= offer;
        if (elapsed < marks[next]) return false;
        const bool fire = offered && elapsed - marks[next] <= 100;
        offered = false;
        while (next < count && elapsed >= marks[next]) ++next;
        return fire;
    }
};
}
