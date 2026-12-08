//  GPL-2.0-only. Camera policy; metres, seconds. No engine or shared ABI changes.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace kja_flick01 {
struct Boom {
    bool valid = false;
    float distance = 0, clear_s = 0;
    float step(float safe, float dt, float seed) {
        safe = std::max(0.f, safe);
        dt = std::isfinite(dt) ? std::max(0.f, std::min(.05f, dt)) : 0.f;
        if (!valid) {
            valid = true;
            distance = std::max(0.f, std::min(safe, seed));
            clear_s = 0;
        }
        // Safety wins over easing when a new obstacle enters the boom. Never ease through a wall.
        if (safe < distance) {
            distance = safe;
            clear_s = 0;
        } else if (safe - distance <= .03f && clear_s < .15f)
            clear_s = 0;
        else {
            clear_s += dt;
            if (clear_s >= .15f) distance += std::min(2.f * dt, (safe - distance) * (1.f - std::exp(-dt / .15f)));
        }
        return distance;
    }
};
// QPC sampled before a read can precede publication by microseconds. Allow only 2 ms of skew.
inline bool fresh(uint64_t stamp, uint64_t now, uint64_t freq) {
    if (!stamp || !freq) return false;
    if (stamp > now) return stamp - now <= freq / 500;
    return now - stamp <= freq / 4;
}
inline bool paired(uint32_t view_frame, uint64_t view_stamp, uint32_t camera_frame, uint64_t camera_stamp) {
    return view_stamp && view_frame == camera_frame && view_stamp == camera_stamp;
}
template <class B> struct PairCache {
    B slots[2]{};
    bool have[2]{};
    unsigned next = 0;
    void remember(const B& b) {
        for (unsigned i = 0; i < 2; ++i)
            if (have[i] && slots[i].ja_frame == b.ja_frame && slots[i].qpc == b.qpc) return;
        slots[next] = b;
        have[next] = true;
        next ^= 1;
    }
    bool find(uint32_t frame, uint64_t stamp, B& b) const {
        for (unsigned i = 0; i < 2; ++i)
            if (have[i] && paired(frame, stamp, slots[i].ja_frame, slots[i].qpc)) {
                b = slots[i];
                return true;
            }
        return false;
    }
};
}
