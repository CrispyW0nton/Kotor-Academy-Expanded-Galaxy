#pragma once
#include <cstdint>

namespace kja_holster_npc {
constexpr unsigned ambient_capacity = 16;
constexpr uint64_t discover_ms = 250;
constexpr uint64_t native_settle_ms = 320;
constexpr uint64_t ally_contact_ms = 200;

struct FollowInput {
    uint64_t now = 0;
    unsigned order = 1;
    bool enabled = false;
    bool suspended = false;
    bool leader_known = false;
    bool leader_drawn = true;
    bool danger = false;
};

struct Follow {
    bool drawn = true;
    bool settling = false;
    uint64_t since = 0;

    constexpr bool step(FollowInput in) {
        if (!in.enabled || !in.leader_known || in.danger) {
            *this = {};
        } else if (!in.suspended) {
            if (in.leader_drawn) {
                *this = {};
            } else if (!settling || in.now < since) {
                settling = true;
                since = in.now;
            } else if (in.now - since >= (in.order == 1 ? 280u : 420u)) {
                drawn = false;
            }
        }
        return drawn;
    }
};

enum class Ambient { native, ready, calm };

constexpr Ambient ambient(bool alive, bool armed, bool keep_drawn, bool scene,
                          bool hostile, bool combat, bool scripted, bool incoming) {
    if (!alive || !armed || keep_drawn || scene) return Ambient::native;
    if (hostile || combat || incoming) return Ambient::ready;
    return scripted ? Ambient::native : Ambient::calm;
}
}
