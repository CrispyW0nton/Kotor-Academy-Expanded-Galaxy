#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace kja_ua_frame {
enum Flag : uint32_t {
    Completed = 1u << 0,
    WriterOwned = 1u << 1,
    MappingValid = 1u << 2,
    NativeEnabled = 1u << 3,
    HandoffQualified = 1u << 4,
    RawInputReady = 1u << 5,
    InputTableValid = 1u << 6,
    PeerIdentified = 1u << 7,
    PeerFresh = 1u << 8,
    BlockPublished = 1u << 9,
    PoseEnabled = 1u << 10,
    AutoRestartOff = 1u << 11,
    PlayerValid = 1u << 12,
    PollCompleted = 1u << 13,
    PollForeground = 1u << 14,
    PollBackground = 1u << 15
};
enum Fatal : uint32_t {
    InitFailed = 1,
    WrongThread = 2,
    PoseFault = 4,
    ClassicFault = 8,
    VfxFault = 16,
    ObserverFault = 32
};
enum Phase : uint32_t { Unbound = 0, Observed = 1, BootstrapReady = 2, Failed = 3 };
constexpr uint32_t Magic = 0x31465255, Version = 1, BootstrapMask = (1u << 12) - 1;
constexpr uint32_t AttendedPollingMask = (BootstrapMask & ~RawInputReady) | PollCompleted;
inline uint32_t required_for(uint32_t profile) {
    return profile == 1 ? BootstrapMask : profile == 2 ? AttendedPollingMask : 0;
}
// Readiness observes completion of the existing path, never input delivery.
inline uint32_t polling_witness(bool requested_raw, bool raw_active, bool raw_thread, bool right_thread,
                                bool table_valid, uint32_t frame, uint32_t completed, bool foreground) {
    if (requested_raw || raw_active || raw_thread || !right_thread || !table_valid || !frame || completed != frame)
        return 0;
    return PollCompleted | (foreground ? PollForeground : PollBackground);
}
inline bool backend_ok(uint32_t profile, uint32_t observed) {
    if (profile == 1) return true; // Exact original raw mask is still enforced by phase.
    const auto kind = observed & (PollForeground | PollBackground);
    return profile == 2 && !(observed & RawInputReady) && (kind == PollForeground || kind == PollBackground);
}
// Bootstrap describes a functioning frame path at the menu. It does not prove loaded world, live combat, feature/art
// acceptance, or authorize any input.
#pragma pack(push, 4)
struct Record {
    uint32_t magic = Magic, version = Version, size = sizeof(Record);
    int32_t seq = 0;
    uint32_t phase = Unbound, profile = 0, pid = 0, game_thread = 0;
    uint64_t created = 0, qpc = 0;
    uint32_t frame = 0, observed = 0, required = BootstrapMask, fatal = 0;
    uint32_t peer_pid = 0, peer_generation = 0;
    uint64_t peer_created = 0, peer_qpc = 0;
    uint32_t protocol = 0, shared_size = 0;
    char run_uuid[40]{}, module[32]{};
    uint32_t module_epoch = 0, player_id = 0;
};
#pragma pack(pop)
static_assert(sizeof(Record) == 176, "UA frame layout");
static_assert(offsetof(Record, seq) == 12 && offsetof(Record, run_uuid) == 96, "UA frame offsets");
inline bool uuid_ok(const char* s) {
    if (!s) return false;
    for (unsigned i = 0; i < 36; ++i) {
        const char c = s[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (c != '-') return false;
        } else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return false;
    }
    return s[36] == 0;
}
inline uint32_t phase(const Record& r) {
    if (r.magic != Magic || r.version != Version || r.size != sizeof r || !required_for(r.profile) ||
        !uuid_ok(r.run_uuid) || !r.pid || !r.created)
        return Unbound;
    if (r.fatal) return Failed;
    if (r.frame && r.qpc && r.game_thread && r.peer_pid && r.peer_created && r.peer_qpc && r.protocol &&
        r.shared_size && r.required == required_for(r.profile) && backend_ok(r.profile, r.observed) &&
        (r.observed & r.required) == r.required)
        return BootstrapReady;
    return Observed;
}
struct Expected {
    uint32_t pid = 0, peer_pid = 0, protocol = 0, shared_size = 0;
    uint32_t profile = 1; // Old callers retain raw-profile-only admission.
    uint64_t created = 0, peer_created = 0, now = 0, max_age_ticks = 0;
    char run_uuid[40]{};
};
inline bool fresh(uint64_t value, uint64_t now, uint64_t max_age) {
    return value && now >= value && now - value <= max_age;
}
// Only the pure identity/freshness portion of a supervisor check. Caller must read via original owned process handles,
// bracket with two identical even seq reads, pin the effective payload, and prove progress over successive samples.
inline bool matches(const Record& r, const Expected& e) {
    return r.profile == e.profile && !(r.seq & 1) && r.phase == BootstrapReady && phase(r) == BootstrapReady &&
           uuid_ok(e.run_uuid) && std::memcmp(r.run_uuid, e.run_uuid, 37) == 0 && r.pid == e.pid &&
           r.created == e.created && r.peer_pid == e.peer_pid && r.peer_created == e.peer_created &&
           r.protocol == e.protocol && r.shared_size == e.shared_size && e.max_age_ticks &&
           fresh(r.qpc, e.now, e.max_age_ticks) && fresh(r.peer_qpc, e.now, e.max_age_ticks);
}
}
