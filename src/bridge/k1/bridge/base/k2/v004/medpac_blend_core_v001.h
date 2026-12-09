#pragma once
#include <algorithm>
#include <cstdint>

namespace kja_medpac_blend {
constexpr uint64_t clip_ms = 1500;
constexpr uint64_t fade_in_ms = 120;
constexpr uint64_t fade_out_ms = 180;
constexpr uint64_t interrupt_ms = 100;

inline float ramp(uint64_t age, uint64_t duration) {
    const float t = float((std::min)(age, duration)) / float(duration);
    return t * t * (3.f - 2.f * t);
}

struct Sample {
    float seconds = 0.f;
    float weight = 0.f;
};

struct Blend {
    Sample prior{}, current{};
    float transition = 1.f, gain = 0.f;
};

struct Clock {
    uint64_t started = 0, interrupted = 0;
    Sample prior{};

    Blend sample(uint64_t at) const {
        if (!started || at < started) return {};
        if (interrupted && at >= interrupted && at - interrupted >= interrupt_ms) return {};
        const uint64_t cursor = (interrupted && interrupted < at ? interrupted : at) - started;
        if (cursor >= clip_ms) return {};
        const float in = ramp(cursor, fade_in_ms);
        const float out = ramp(clip_ms - cursor, fade_out_ms);
        const float gain = interrupted && at >= interrupted ? 1.f - ramp(at - interrupted, interrupt_ms) : 1.f;
        return {prior, {float(cursor) * .001f, (std::min)(in, out)}, in, gain};
    }

    bool start(uint64_t now) {
        const auto current = sample(now);
        // The input guard normally spaces presses by 120 ms. An earlier use commits separately and shares the
        // transition already on screen.
        if (current.gain > 0.f && (now - started < fade_in_ms || interrupted)) return false;
        prior = current.current;
        started = now;
        interrupted = 0;
        return true;
    }

    void interrupt(uint64_t now) {
        if (!interrupted && sample(now).gain > 0.f) interrupted = now;
    }
};
}
