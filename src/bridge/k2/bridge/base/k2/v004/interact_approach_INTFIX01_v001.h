#pragma once
#include <cmath>
#include <cstdint>

namespace kja_intfix01 {
constexpr uint64_t stale_ms = 500;
constexpr uint64_t max_sample_gap_ms = 250;
constexpr unsigned stale_frames = 8;
constexpr float still_radius_sq = .005f * .005f;

struct ApproachSample {
    bool eligible = false, empty = false;
    uint32_t actor = 0, area = 0;
    float feet[3]{};
};
struct Ages {
    uint64_t approach_ms = 0, empty_ms = 0, still_ms = 0;
    unsigned empty_frames = 0;
};

struct Watchdog {
    ApproachSample origin{};
    uint64_t last = 0, approach_since = 0, empty_since = 0, still_since = 0;
    unsigned empty_frames = 0;
    bool attempted = false;

    bool step(const ApproachSample& sample, uint64_t now, Ages& ages) {
        ages = {};
        if (!sample.eligible || !std::isfinite(sample.feet[0]) ||
            !std::isfinite(sample.feet[1]) || !std::isfinite(sample.feet[2])) {
            *this = {};
            return false;
        }
        if (!origin.eligible || origin.actor != sample.actor || origin.area != sample.area ||
            now < last || now - last > max_sample_gap_ms) {
            *this = {};
            origin = sample;
            approach_since = now;
        }
        last = now;
        if (attempted) return false;
        if (!sample.empty) {
            empty_frames = 0;
            return false;
        }

        const float dx = sample.feet[0] - origin.feet[0];
        const float dy = sample.feet[1] - origin.feet[1];
        const float dz = sample.feet[2] - origin.feet[2];
        if (!empty_frames) empty_since = now;
        if (!empty_frames || dx*dx + dy*dy + dz*dz >= still_radius_sq) {
            origin = sample;
            still_since = now;
        }
        ++empty_frames;
        ages = {now - approach_since, now - empty_since, now - still_since, empty_frames};
        return ages.empty_ms >= stale_ms && ages.still_ms >= stale_ms &&
            ages.empty_frames >= stale_frames;
    }
};

inline bool owns_saber(bool requested, bool active, bool ja_owner, bool classic_cursor,
                      bool native_scene) {
    return requested && active && ja_owner && !classic_cursor && !native_scene;
}
}
