#pragma once
#include <cmath>
#include <cstdint>

namespace kja_hy245 {

struct Seat {
    static constexpr uint64_t freshness_ms = 250;
    uint32_t actor = 0, area = 0;
    uint64_t next = 0, seen = 0, resync_at = 0;
    int phase = 0, reason = 0;
    bool resync = false;

    bool same(uint32_t id, uint32_t room) const { return actor == id && area == room && id && room; }
    bool active() const { return phase >= 1 && phase <= 3; }
    bool owned(uint64_t now) const { return active() && now >= seen && now - seen <= freshness_ms; }
    // A missed read cannot authorize the peer on the first frame after a long engine gap.
    bool holds_native(uint64_t now) const { return active() && (phase <= 2 || !owned(now)); }
    bool may_resync(uint64_t now) const {
        return resync && phase == 3 && owned(now) && now >= resync_at && now - resync_at <= freshness_ms;
    }
    void observe(int value, int diagnostic, uint64_t now) {
        if (phase != value || !owned(now)) resync = false;
        phase = value;
        reason = diagnostic;
        seen = now;
    }
};
inline Seat seat;

enum class Body { normal, allow, staging, stale, discontinuity };

inline Body movement(const Seat& scope, uint32_t id, uint32_t area, uint64_t now, double sample_ms,
                     double freshness_limit, float dx, float dy, float dz) {
    if (!scope.same(id, area) || !scope.active()) return Body::normal;
    if (scope.holds_native(now)) return Body::staging;
    if (!std::isfinite(sample_ms) || sample_ms < 0. || sample_ms > freshness_limit) return Body::stale;
    // Only physical writes during this small scripted lesson are subject to this bound. The legitimate stage warp
    // belongs to native NWScript, outside peer takeover.
    const float displacement2 = dx * dx + dy * dy + dz * dz;
    return std::isfinite(displacement2) && displacement2 <= 36.f ? Body::allow : Body::discontinuity;
}

}
