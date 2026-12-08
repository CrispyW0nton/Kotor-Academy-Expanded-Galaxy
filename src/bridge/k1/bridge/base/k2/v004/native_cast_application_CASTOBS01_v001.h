#pragma once
#include <cmath>
#include <cstdint>
#include <limits>

namespace kja_cast_application {
// Runtime::writes advances only after the complete pose transaction commits. Cache::cast_applied alone can remain true
// on a later identity/write failure.
inline bool committed(uint64_t before, uint64_t after, bool composed) {
    return composed && before != after;
}
// Diagnostic-only: callers report after the actual pose writer. No native reads, animation decisions, pointers or
// render-hook state are owned here.
struct Evidence {
    uint64_t serial = 0, requested_calls = 0, applied_calls = 0, applied_frames = 0;
    uint32_t first_frame = 0, last_frame = 0;
    float requested_peak = 0, applied_peak = 0;
    bool last_applied = false;
    void begin(uint64_t value) {
        *this = {};
        serial = value;
    }
    static void increment(uint64_t& value) {
        if (value != std::numeric_limits<uint64_t>::max()) ++value;
    }
    // True exactly once per accepted cast, on its first reported successful positive application. Duplicate cull/skin
    // calls are calls, not new frames.
    bool record(uint64_t value, uint32_t frame, float requested, bool applied) {
        last_applied = false;
        if (!serial || value != serial || !std::isfinite(requested) || requested <= 0.f || requested > 1.f)
            return false;
        increment(requested_calls);
        if (requested > requested_peak) requested_peak = requested;
        if (!applied) return false;
        last_applied = true;
        const bool first = applied_calls == 0;
        if (first) {
            first_frame = frame;
            increment(applied_frames);
        } else if (frame != last_frame)
            increment(applied_frames);
        last_frame = frame;
        increment(applied_calls);
        if (requested > applied_peak) applied_peak = requested;
        return first;
    }
};
}
