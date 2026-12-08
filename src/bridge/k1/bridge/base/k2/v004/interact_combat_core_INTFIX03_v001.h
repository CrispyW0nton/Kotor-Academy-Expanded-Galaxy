#pragma once
#include <cstdint>

namespace kja_intfix03 {
constexpr uint32_t none = 0x7f000000;
constexpr uint64_t use_timeout_ms = 10000;

struct Scope {
    uint32_t actor = none, area = none, module = 0;
    bool operator==(const Scope& other) const {
        return actor == other.actor && area == other.area && module == other.module;
    }
};

enum class Threat { unknown, clear, hostile };
enum class Decision { release, already_clear, hostile, unknown, combat_action, native_hold, replaced };
inline const char* decision_name(Decision d) {
    switch (d) {
        case Decision::release: return "release";
        case Decision::already_clear: return "already_clear";
        case Decision::hostile: return "live_hostile";
        case Decision::unknown: return "unverified";
        case Decision::combat_action: return "queued_or_active_combat";
        case Decision::native_hold: return "native_hold";
        case Decision::replaced: return "combat_state_replaced";
    }
    return "unverified";
}

struct Combat {
    bool valid = false;
    uint32_t raw = 0, mode = 0, timer = 0;
    Threat threat = Threat::unknown;
    bool queue_safe = false, native_hold = false;
};

inline Decision decide(const Combat& c) {
    if (!c.valid) return Decision::unknown;
    if (c.threat == Threat::hostile) return Decision::hostile;
    if (!c.raw) return Decision::already_clear;
    if (c.raw != 1 || c.mode > 2 || c.threat != Threat::clear) return Decision::unknown;
    if (!c.queue_safe) return Decision::combat_action;
    if (c.native_hold) return Decision::native_hold;
    return Decision::release;
}

struct Flourish {
    Scope scope;
    Decision keep = Decision::release;
    uint32_t timer = 0;
    uint64_t begun = 0;
    bool active = false, bridge = false, seen_anim = false;

    bool begin(const Scope& id, const Combat& before, const Combat& after, uint64_t now, bool body_route) {
        if (active || !before.valid || before.raw || !after.valid || after.raw != 1 || after.mode != 2) return false;
        *this = {id, Decision::release, after.timer, now, true, body_route, false};
        remember(before);
        return true;
    }

    void remember(const Combat& c) {
        if (c.threat == Threat::hostile) keep = Decision::hostile;
        if (keep != Decision::release) return;
        if (!c.valid || c.threat != Threat::clear)
            keep = Decision::unknown;
        else if (!c.queue_safe)
            keep = Decision::combat_action;
        else if (c.native_hold)
            keep = Decision::native_hold;
    }

    void observe(const Combat& c) {
        remember(c);
        if (keep == Decision::release && c.raw && (c.mode != 2 || c.timer > timer)) keep = Decision::replaced;
        timer = c.timer;
    }
};

// Only confirmed non-combat queue operations can coexist with the reset. In particular, an unknown opcode or a later
// action group retains native ownership.
inline bool quiet_action(uint32_t op) {
    return op == 0x01 || op == 0x11 || op == 0x13 || op == 0x14 || op == 0x1e || op == 0x28;
}

struct Retry {
    Scope scope;
    uint32_t target = none;
    uint64_t since = 0;
    bool live = false, saw_use = false, stale_approach = false;

    void begin(const Scope& id, uint32_t object, uint64_t now, bool live_route) {
        *this = {id, object, now, live_route, false, false};
    }
    bool pending() const { return target != none; }
    bool current(const Scope& id, uint64_t now) const {
        return pending() && scope == id && now >= since && now - since <= use_timeout_ms;
    }
    void observe(const Scope& id, uint64_t now, bool scene_ok, bool approach, bool same_use, bool safe,
                 bool stale_combat) {
        if (!current(id, now) || !scene_ok || !safe || (stale_approach && !approach)) {
            *this = {};
            return;
        }
        saw_use = saw_use || same_use;
        if (approach && !stale_approach) {
            if (saw_use && stale_combat)
                stale_approach = true;
            else
                *this = {};
        }
    }
    uint32_t take(const Scope& id, uint64_t now, bool marker_cleared) {
        const uint32_t result = current(id, now) && stale_approach && marker_cleared ? target : none;
        *this = {};
        return result;
    }
};

// Dispatch is synchronous. INT04 and its INT03 fallback read this serial around the native callback so a veto cannot
// start an interaction hold.
inline uint32_t use_veto_serial = 0;
}
