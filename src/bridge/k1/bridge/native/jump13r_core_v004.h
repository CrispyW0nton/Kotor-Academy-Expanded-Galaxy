// Original bounded press policy and additive sidecar, no existing ABI changes.
#pragma once
#include <cstdint>
#include <cstring>
namespace kja_jump13r {
constexpr uint32_t Magic = 0x52334a4bu, Version = 1, Count = 8, WindowMs = 150;
constexpr const char* MappingName = "Local\\EGTEST01_v002.KotorJABridge.Jump.JUMP13R.v1";
enum Result : uint32_t { Empty, Buffered, Jumped, Refused };
enum Reason : uint32_t {
    Ready,
    Focus,
    Ui,
    Scene,
    Dead,
    Disabled,
    Loading,
    Helpless,
    Droid,
    NoJumpZone,
    AscentBlocked,
    NoLanding,
    InvalidRules,
    ModuleHeld,
    RulesStale,
    PeerStale,
    ModuleWait,
    Interaction,
    Airborne,
    Landing,
    Animation,
    NativePmove,
    WorldChanged,
    Superseded,
    PmoveTakeoff,
    NoAck,
    ChannelFault
};
inline const char* result_name(uint32_t r) {
    return r == Jumped ? "jumped" : r == Refused ? "refused" : "buffered";
}
inline const char* reason_name(uint32_t r) {
    static const char* names[] = {"ready",
                                  "focus",
                                  "gui_or_pause",
                                  "cutscene",
                                  "dead",
                                  "disabled",
                                  "loading",
                                  "helpless",
                                  "body_cannot_jump",
                                  "no_jump_zone_or_normal_disabled",
                                  "ascent_obstructed",
                                  "no_safe_landing",
                                  "invalid_rules",
                                  "module_held",
                                  "rules_stale",
                                  "peer_stale",
                                  "module_wait",
                                  "interaction_or_handover",
                                  "airborne",
                                  "landing_cooldown",
                                  "animation_lock",
                                  "native_pmove_gate",
                                  "world_changed",
                                  "superseded",
                                  "pmove_takeoff",
                                  "peer_no_ack",
                                  "channel_fault"};
    return r < sizeof(names) / sizeof(*names) ? names[r] : "invalid_reason";
}
inline bool hard(Reason r) {
    return (r >= Focus && r <= ModuleHeld) || r == WorldChanged || r == ChannelFault;
}
struct Press {
    uint32_t id = 0, actor = 0, epoch = 0, gate = 0;
    uint64_t qpc = 0;
};
struct Status {
    uint32_t id = 0, result = 0, reason = 0, reserved = 0;
    uint64_t qpc = 0;
};
struct Request {
    volatile uint32_t seq = 0;
    uint32_t frame = 0;
    uint64_t qpc = 0;
    uint32_t enabled = 0, physical_down = 0, actor = 0, epoch = 0, gate = 0, head = 0;
    Press presses[Count]{};
};
struct Response {
    volatile uint32_t seq = 0;
    uint32_t reserved = 0;
    Status states[Count]{};
};
struct Shared {
    uint32_t magic = 0, version = 0, size = 0, reserved = 0;
    Request k2;
    Response ja;
};
static_assert(sizeof(Press) == 24 && sizeof(Status) == 24, "JUMP13R event ABI");
static_assert(sizeof(Request) == 232 && sizeof(Response) == 200 && sizeof(Shared) == 448, "JUMP13R sidecar ABI");
inline bool within(uint64_t now, uint64_t press, uint64_t freq) {
    return freq && press && now >= press && now - press <= freq * WindowMs / 1000;
}
struct Pending {
    Press press{};
    Status status{};
    bool offered = false, rearmed = false;
    void receive(const Press& p, uint64_t now) {
        *this = Pending{};
        press = p;
        status = {p.id, hard(Reason(p.gate)) ? Refused : Buffered, p.gate, 0, now};
    }
    bool terminal() const { return status.result == Jumped || status.result == Refused; }
    bool set(Result r, Reason why, uint64_t now) {
        if (!press.id || terminal()) return false;
        bool change = status.result != uint32_t(r) || status.reason != uint32_t(why);
        status = {press.id, uint32_t(r), uint32_t(why), 0, now};
        return change;
    }
    bool gate(Reason why, uint64_t now, uint64_t freq, uint32_t actor, uint32_t epoch) {
        if (!press.id || terminal()) return false;
        if (press.actor != actor || press.epoch != epoch) {
            set(Refused, WorldChanged, now);
            return false;
        }
        if (hard(why)) {
            set(Refused, why, now);
            return false;
        }
        if (!within(now, press.qpc, freq)) {
            set(Refused, why == Ready ? NativePmove : why, now);
            return false;
        }
        if (why != Ready) set(Buffered, why, now);
        return why == Ready;
    }
};
}
