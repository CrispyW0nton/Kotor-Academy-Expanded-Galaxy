#pragma once
#include "handoff_peer_VERT04_v001.h"
#include "handoff_ack_HANDOFF02_v001.h" // Config::handoff02, read only by the HANDOFF02 bridge inl
#include <cstdint>
namespace kja_peer05 {
enum class State { healthy, stale, dead, restarting, incompatible, fallback };
enum class Source { none, child, pidfile };
inline const char* name(State s) {
    static const char* n[] = {"healthy", "stale", "dead", "restarting", "incompatible", "fallback"};
    return n[unsigned(s)];
}
inline const char* name(Source s) {
    static const char* n[] = {"none", "child", "pidfile"};
    return n[unsigned(s)];
}
struct Config {
    bool autorestart = false;
    uint32_t dead_ms = 3000, restart_max = 2, window_s = 300, ready_ms = 30000, hang_kill_ms = 0, message_ms = 12000;
    kja_handoff02::Policy handoff02{}; // HANDOFF02 [peer] handoff_* keys; ignored by handoff_bridge_VERT05a_v001.inl
};
// A request's clock advances only on native-eligible frames. No absolute wall deadline can consume the user's
// menu/dialogue/load time.
struct Attempt {
    bool pending = false, fallback = false, held = false;
    uint64_t elapsed = 0, last = 0;
    void start(uint64_t now) {
        pending = true;
        fallback = false;
        elapsed = 0;
        last = now;
        held = true;
    }
    void tick(uint64_t now, bool hold) {
        if (pending && !hold && !held && now >= last) elapsed += now - last;
        last = now;
        held = hold;
    }
    bool expired(const Config& c) const { return pending && elapsed >= uint64_t(c.ready_ms) + 1000; }
    void finish(bool fail = false) {
        pending = false;
        fallback = fail;
    }
};
struct RestartBudget {
    uint64_t started = 0;
    unsigned attempts = 0;
    bool latched = false;
    void manual() {
        attempts = 0;
        started = 0;
        latched = false;
    }
    bool take(uint64_t now, const Config& c) {
        if (latched) return false;
        if (attempts && now - started >= uint64_t(c.window_s) * 1000) {
            attempts = 0;
            started = now;
        }
        if (attempts >= c.restart_max) {
            latched = true;
            return false;
        }
        if (!attempts) started = now;
        ++attempts;
        return true;
    }
};
inline bool pid_identity(bool image_matches, uint64_t created, uint64_t written) {
    return image_matches && created && written && created <= written;
}
struct Identity {
    uint32_t pid = 0, frame = 0;
    uint64_t created = 0, qpc = 0;
    bool seen = false;
    bool observe(uint32_t p, uint64_t birth, uint32_t f, uint64_t stamp) {
        const bool change =
            seen && ((p && pid && (p != pid || birth != created)) || (stamp > qpc && int32_t(f - frame) < 0));
        if (p) {
            pid = p;
            created = birth;
        }
        if (stamp >= qpc) {
            frame = f;
            qpc = stamp;
        }
        seen = true;
        return change;
    }
};
inline State classify(bool compatible, bool exited, double age, const Config& c, const kja_handoff::PeerHealth& health,
                      bool restarting) {
    if (!compatible) return State::incompatible;
    if (restarting) return State::restarting;
    if (exited || age >= c.dead_ms) return State::dead;
    return health.sample.good() ? State::healthy : State::stale;
}
}
