#pragma once
// K2->JA reverse hand-off robustness policy. Pure logic, no Win32/native calls. Used by the VERT02 runtime (stall-aware
// ack window, opt-in via Runtime::stall_aware), by handoff_bridge_HANDOFF02_v001.inl (reconnect backoff, fallback
// class, honest message, auto-retry) and by tests_HANDOFF02_v001.cpp.
#include <cstdint>
#include <cstring>
#include "../../protocol/kja_handoff_HANDOFF02_v001.h"
namespace kja_handoff02 {
struct WindowConfig {
    uint32_t window_ms = 1000;   // credited time before watchdog-plain (VERT03's 1000 ms)
    uint32_t frame_cap_ms = 100; // one K2 frame credits at most this much: a stall cannot exhaust the window
    uint32_t stall_ms = 250;     // a gap longer than JA's request freshness (KJA_STALE_MS) is a stall
    uint32_t settle_frames = 3;  // after a stall: frames (or one fresh echo) before the watchdog may fire
    uint32_t busy_ms = 1000;     // extra credited time while JA reports busy (body overlap, clear may follow)
};
// Credited, frame-capped ack window for one reverse attempt (one token). Wall time is still logged.
struct AckWindow {
    uint64_t started = 0, last = 0, credited = 0, max_gap = 0;
    uint32_t frames = 0, since_stall = 0, stalls = 0, echo_flags = 0;
    bool echoed = false, echo_since_stall = false;
    void start(uint64_t t) {
        *this = AckWindow{};
        started = last = t;
    }
    // Returns the gap when this frame followed a stall, else 0.
    uint64_t step(uint64_t t, const WindowConfig& c) {
        const uint64_t dt = t >= last ? t - last : 0;
        last = t;
        ++frames;
        if (dt > max_gap) max_gap = dt;
        credited += dt < c.frame_cap_ms ? dt : c.frame_cap_ms;
        if (dt > c.stall_ms) {
            ++stalls;
            since_stall = 0;
            echo_since_stall = false;
            return dt;
        }
        ++since_stall;
        return 0;
    }
    // A fresh Status that names this attempt's epoch/actor/area/token with ready set.
    void echo(uint32_t flags) {
        echoed = echo_since_stall = true;
        echo_flags = flags;
    }
    bool settled(const WindowConfig& c) const { return since_stall >= c.settle_frames || echo_since_stall; }
    uint64_t need(const WindowConfig& c) const { return uint64_t(c.window_ms) + ((echo_flags & busy) ? c.busy_ms : 0); }
    bool expired(const WindowConfig& c) const { return credited >= need(c) && settled(c); }
    uint64_t wall(uint64_t t) const { return t >= started ? t - started : 0; }
};
// Exponential delay: base<<n, capped.
inline uint32_t backoff(uint32_t base_ms, uint32_t cap_ms, unsigned n) {
    const uint64_t d = uint64_t(base_ms) << (n < 20 ? n : 20);
    return uint32_t(d < cap_ms ? d : cap_ms);
}
struct Policy {
    bool enabled = true;
    WindowConfig window{};
    uint32_t retries = 4; // in-attempt reconnects while the JA heartbeat is healthy
    uint32_t backoff_ms = 250, backoff_cap_ms = 4000;
    bool auto_retry = true; // re-request Live after a fallback once the peer is healthy (no F10 needed)
    uint32_t auto_max = 3;  // per K2 epoch (module load / leader swap resets)
    uint32_t auto_ms = 3000, auto_cap_ms = 30000, healthy_ms = 1000;
};
enum class Class { none, not_running, incompatible, unavailable, handoff };
inline const char* name(Class c) {
    static const char* n[] = {"none", "not-running", "incompatible", "unavailable", "handoff"};
    return n[unsigned(c)];
}
// Reasons come from peer05_fallback: incompatible (sidecar header/version), no-sidecar (HANDOFF02: after every
// reconnect JA never wrote a sidecar Status at all = a JA build without the VERT02 writer), unqualified (K2-side
// prerequisites), ready-timeout (31 s attempt bound), incompatible-sidecar (a Status exists but never named this
// attempt) / sidecar-stale (HANDOFF02: JA echoed this attempt but the echo was stale at completion), and
// disabled/exit/timeout/crash-loop/restart refusals (JA process not running).
inline Class classify(const char* reason, bool peer_healthy) {
    if (!reason) return Class::not_running;
    if (!strcmp(reason, "incompatible") || !strcmp(reason, "no-sidecar")) return Class::incompatible;
    if (!strcmp(reason, "unqualified")) return Class::unavailable;
    // K2 refused to hand JA a groundless point for handback_z_hold_ms (K2-side, peer healthy).
    if (!strcmp(reason, "unsafe-ground")) return Class::unavailable;
    if (!strcmp(reason, "incompatible-sidecar") || !strcmp(reason, "sidecar-stale") || !strcmp(reason, "ready-timeout"))
        return peer_healthy ? Class::handoff : Class::not_running;
    return Class::not_running;
}
// The peer-lost boundary is reserved for a peer that is actually gone or incompatible.
inline bool peer_lost(Class c) {
    return c == Class::not_running || c == Class::incompatible;
}
inline bool auto_retryable(Class c) {
    return c == Class::handoff || c == Class::not_running;
}
// Re-request Live after a fallback, only while the peer heartbeat has been healthy for healthy_ms and the backoff has
// elapsed. Bounded per epoch; never fires while blocked (menus, dialogue, loading...).
struct AutoRetry {
    unsigned count = 0;
    uint64_t due = 0, healthy_since = 0;
    uint32_t epoch = 0;
    bool armed = false, healthy = false;
    void reset(uint32_t e) {
        count = 0;
        due = 0;
        healthy_since = 0;
        epoch = e;
        armed = false;
        healthy = false;
    }
    void arm(uint64_t now, const Policy& p) {
        armed = p.auto_retry && count < p.auto_max;
        due = now + backoff(p.auto_ms, p.auto_cap_ms, count);
        healthy = false;
        healthy_since = 0;
    }
    void disarm() {
        armed = false;
        healthy = false;
        healthy_since = 0;
    }
    bool poll(uint64_t now, bool peer_healthy, bool blocked, const Policy& p) {
        if (!armed || count >= p.auto_max) return false;
        if (!peer_healthy || blocked) {
            healthy = false;
            healthy_since = 0;
            return false;
        }
        if (!healthy) {
            healthy = true;
            healthy_since = now;
        }
        if (now - healthy_since < p.healthy_ms || now < due) return false;
        ++count;
        armed = false;
        return true;
    }
};
}
