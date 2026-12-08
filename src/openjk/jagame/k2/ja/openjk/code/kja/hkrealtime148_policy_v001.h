#pragma once
#include <algorithm>
#include <cstdint>

namespace hkreal148 {
constexpr unsigned paired = 8u;
constexpr int aim_ms = 90;
constexpr int rifle_ms = 460;
constexpr int flame_tell_ms = 333;
constexpr int flame_recover_ms = 400;
constexpr int wrist_after_marker_ms = 500;

inline bool newer(uint32_t cue, uint32_t prior) {
    return cue && (!prior || (cue != prior && uint32_t(cue - prior) < 0x80000000u));
}

struct Target {
    uint32_t id = 0, generation = 0;
    bool same(Target other) const { return id == other.id && generation == other.generation; }
};

struct Gun {
    int next = 0, request = -1;
    float heat_gap = 1.f;

    bool ready(int now) const { return now >= next; }
    void arm(int now, float gap) { request = now; heat_gap = gap; }
    bool requested(int now) const { return request == now && ready(now); }
    bool created(int now) {
        if (!requested(now)) return false;
        request = -1;
        next = now + int(rifle_ms * std::clamp(heat_gap, 1.f, 3.f));
        return true;
    }
};

struct Tell {
    uint32_t cue = 0, retired = 0;
    Target target{};
    int started = 0;

    bool begin(uint32_t serial, Target selected, int now) {
        if (cue || !newer(serial, retired)) return false;
        cue = serial;
        target = selected;
        started = now;
        return true;
    }
    bool matches(uint32_t serial, Target selected) const {
        return cue && cue == serial && target.same(selected);
    }
    void retire() {
        if (cue) retired = cue;
        cue = 0;
    }
    bool release(uint32_t serial, Target selected) {
        if (!matches(serial, selected)) return false;
        retire();
        return true;
    }
};
}
