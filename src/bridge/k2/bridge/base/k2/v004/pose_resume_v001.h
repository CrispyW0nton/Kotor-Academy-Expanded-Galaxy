#pragma once
#include <cstdint>
#include <cstring>

// Slot-zero extension PR01. The peer writes the echo inside the existing slot-zero seqlock. All data is fixed-width. No
// additional mapping, hook or native handle.
namespace kja_pose_resume {
constexpr uint32_t tag = 0x31305250u;
constexpr uint32_t renew = 1u << 28;
constexpr uint32_t odd_epoch = 1u << 29;
constexpr uint32_t request_mask = renew | odd_epoch;

struct Echo {
    uint32_t version, host_frame;
    uint64_t host_qpc;
    uint32_t actor, flags;
};
static_assert(sizeof(Echo) == 24 && offsetof(Echo, host_qpc) == 8, "PR01 layout");

// The requested parity is opposite the last accepted epoch. A coalesced real handback can therefore drive a fresh
// producer edge without replaying authority. Repeated reads of the same request leave the producer epoch unchanged.
inline uint32_t request(bool due, uint32_t accepted_epoch) {
    return due ? renew | ((accepted_epoch & 1u) ? 0u : odd_epoch) : 0u;
}
inline bool needs_renewal(uint32_t flags, uint32_t epoch) {
    return (flags & renew) && ((epoch & 1u) != uint32_t((flags & odd_epoch) != 0));
}
inline bool published_handback(bool party_pending, bool native_owner, bool script_blocked) {
    return !party_pending && (native_owner || script_blocked);
}
inline bool bound(const Echo& echo, uint32_t actor, uint64_t barrier, uint64_t pose_qpc, uint64_t now,
                  uint64_t frequency) {
    if (echo.version != tag || echo.actor != actor || !echo.host_qpc || !frequency || echo.host_qpc <= barrier ||
        echo.host_qpc > pose_qpc || pose_qpc > now)
        return false;
    return double(now - echo.host_qpc) * 1000.0 / frequency <= KJA_STALE_MS;
}
inline void stamp(kja_pose_shared_v2& shm, const Echo& echo) {
    static_assert(sizeof(echo) <= sizeof(shm.reserved0), "PR01 header capacity");
    std::memcpy(shm.reserved0, &echo, sizeof(echo));
}
inline bool read_echo(const kja_pose_shared_v2& shm, uint32_t seq, Echo& echo) {
    // Caller already copied and validated the slot's even seqlock sequence.
    const auto* src = reinterpret_cast<const volatile unsigned char*>(shm.reserved0);
    auto* dst = reinterpret_cast<unsigned char*>(&echo);
    for (size_t i = 0; i < sizeof(echo); ++i) dst[i] = src[i];
    MemoryBarrier();
    return !(seq & 1u) && seq == shm.entities[0].seq;
}
}
