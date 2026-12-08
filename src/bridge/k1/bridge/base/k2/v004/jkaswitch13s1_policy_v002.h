#pragma once
// Bounded scheduling only. Never confers ownership or readiness.
#include <cstdint>
namespace kja_switch13s1 {
constexpr uint32_t hold_cap_ms = 250, warm_msec = 17; // <=59 world/client ticks/s
inline uint32_t hold_limit(uint32_t value) {
    return value < hold_cap_ms ? value : hold_cap_ms;
}
inline bool prepare(bool enabled, bool native, bool runtime) {
    return enabled && native && runtime;
}
inline int cadence(bool enabled, bool hidden, bool fresh, bool off, bool paired) {
    return enabled && hidden && fresh && off && paired ? int(warm_msec) : 0;
}
}
