#pragma once
// Additive VERT02 sidecar Status flag bits and the JA echo-hold rule. Wire ABI unchanged (Request 72 / Status 56 /
// Shared 144 bytes, magic/version/mapping name unchanged). Bits 1..16 keep their VERT02 meaning (ready=1 grounded=2
// clear=4 following=8 blocked=16); bit 32 is
// PARTY02's ack_flag (protocol/kja_party_PARTY02_v002.h). An older K2 bridge masks ready|clear|following
// (and PARTY02 its ack_flag) and ignores these bits; an older JA never sets them.
#include <cstdint>
namespace kja_handoff02 {
enum : uint32_t {
    // JA is ready and following, but its hull overlaps only a body (for example the outgoing leader just after a party
    // switch), not world geometry: clear can still follow once that body moves. Set instead of clear.
    busy = 1u << 8,
    // JA echoes K2's last request although that request is older than KJA_STALE_MS (K2 itself stalled). JA is alive and
    // answering; the echo names exactly the request K2 last published.
    held = 1u << 9,
};
// VERT02 Status bits used by the HANDOFF02 helpers (asserted equal to kja_handoff:: values in the K2 tests).
constexpr uint32_t vert02_clear = 4, vert02_blocked = 16;
// JA keeps publishing Status for the last accepted request this long after it stops being fresh (250 ms).
constexpr uint32_t echo_hold_ms = 2000;
inline bool echo_allowed(double request_age_ms) {
    return request_age_ms >= 0 && request_age_ms <= double(echo_hold_ms);
}
// exact_clear = VERT02's hull test (world AND bodies); world_clear = the same hull test without bodies. Clear -> clear;
// only a body overlaps -> busy; world geometry overlaps -> blocked (VERT02 bit 16).
inline uint32_t clearance_flags(bool exact_clear, bool world_clear) {
    return exact_clear ? vert02_clear : (world_clear ? uint32_t(busy) : vert02_blocked);
}
}
