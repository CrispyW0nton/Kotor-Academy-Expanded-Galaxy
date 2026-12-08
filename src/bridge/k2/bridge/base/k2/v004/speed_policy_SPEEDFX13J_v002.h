#pragma once
#include <cstdint>
#include <algorithm>
#include <cmath>
namespace kja_speedfx13j {
// Bits name FAILED terms, not granted capabilities. Owner is the only soft term.
enum Term : uint32_t {
    Player = 1,
    Focus = 2,
    Gui = 4,
    Pause = 8,
    Loading = 16,
    NoWorld = 32,
    Script = 64,
    Module = 128,
    Requested = 256,
    Mode = 512,
    Owner = 1024,
    Dead = 2048,
    Sample = 4096,
    UnknownOwner = 8192
};
struct Policy {
    uint32_t player = 0, area = 0, epoch = 0, tier = 0;
    uint64_t good = 0;
    bool seeded = false, lease = false;
    uint32_t step(uint64_t now, uint32_t p, uint32_t a, uint32_t e, uint32_t native_tier, uint32_t failed, bool cast,
                  bool continuity, uint32_t grace_ms) {
        if (!seeded || p != player || a != area || e != epoch) {
            player = p;
            area = a;
            epoch = e;
            tier = 0;
            good = 0;
            seeded = false;
        }
        lease = false;
        if (native_tier < 1 || native_tier > 3 || !e || failed & ~uint32_t(Owner)) {
            tier = 0;
            good = 0;
            seeded = false;
            return 0;
        }
        if (!failed) {
            tier = native_tier;
            good = now;
            seeded = true;
            return tier;
        }
        // Never mask a menu/pause/death/expiry/identity change. The native power must still exist.
        if (continuity && failed == Owner && (cast || (seeded && now >= good && now - good <= grace_ms))) {
            tier = native_tier;
            lease = true;
            return tier;
        }
        tier = 0;
        good = 0;
        seeded = false;
        return 0;
    }
};
inline float ease_clock(float current, float goal, float real_seconds, bool smooth) {
    if (!smooth) return goal;
    const float step = 6.25f * std::clamp(real_seconds, 0.f, .1f); // 1 -> .25 in 120 real ms
    return current < goal ? std::min(goal, current + step) : std::max(goal, current - step);
}
inline int cadence(float scale, int real_hz) {
    // SV_Frame truncates 1000/sv_fps. This keeps its real cadence >= requested Hz.
    return int(std::ceil(float(std::clamp(real_hz, 20, 100)) / std::clamp(scale, .25f, 1.f)));
}
inline float widen(float vertical, float weight) {
    if (!std::isfinite(vertical) || vertical <= 1.f || vertical >= 179.f) return vertical;
    return vertical >= 120.f ? vertical : std::min(120.f, vertical + 12.f * std::clamp(weight, 0.f, 1.f));
}
}
