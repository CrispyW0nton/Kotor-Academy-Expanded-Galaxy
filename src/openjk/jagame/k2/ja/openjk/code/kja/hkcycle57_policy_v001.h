#pragma once
#include <cmath>
#include <cstdint>

// "switches to unarmed combat, uses a stun ray and flamethrower then creates distance and switches back to ranged when he
// successfully stuns an enemy. When he creates distance after a stun he should use wrist rockets and ranged abilities"
// RANGED -> (target <= closeEnter for enterMs) CLOSE -> (own stun confirmed) DISENGAGE -> RANGED_BURST -> RANGED.
// CLOSE -> (2 stun tries without success, or closeCapMs) DISENGAGE (timeout) -> RANGED. CLOSE -> (>= closeLeave for leaveMs) RANGED.
// Every return to RANGED locks CLOSE for lockMs, so the 4 m line cannot flicker. Pure logic: no engine types.

namespace hkcycle57 {
constexpr float closeEnter = 4.0f; // shipped kja_enemy_ai.ini [close_range] enter_cm 400 (generic melee switch)
constexpr float closeLeave = 7.0f; // shipped [close_range] leave_cm 700
constexpr int enterMs = 300; // three 100 ms JA NPC thinks
constexpr int leaveMs = 800; // shipped [close_range] dwell_ms 800
constexpr float strikeStop = 1.20f; // approach legs stop inside hktactic181::strikeReach 1.35
constexpr float burstBand = 8.0f; // hk147::rocket_range minimum
constexpr int stunTries = 2;
constexpr int stunWaitMs = 2500; // hktactic181::escapeRetryMs
constexpr int closeCapMs = 8000; // 2 x 2500 stun retries + 3 s for the approach
constexpr int disengageCapMs = 2750; // HKSTUN57 stun 1.25 s + one rocket cast (spells.2da 190: conj 170 + cast 1330 ms)
constexpr int burstMs = 3500; // rocket cast 1.5 s + bolt tell (flame_tell 900 ms) + 3 pulses 88 ms apart + margin
constexpr int lockMs = 4000;

enum class State { ranged, close, disengage, burst };
enum class Why { none, enter, gap, stun, timeout, band, cap, blocked, burst_done };

inline const char* name(State s) {
    switch (s) {
        case State::close: return "CLOSE";
        case State::disengage: return "DISENGAGE";
        case State::burst: return "RANGED_BURST";
        default: return "RANGED";
    }
}
inline const char* name(Why w) {
    switch (w) {
        case Why::enter: return "enter";
        case Why::gap: return "gap";
        case Why::stun: return "stun";
        case Why::timeout: return "timeout";
        case Why::band: return "band";
        case Why::cap: return "cap";
        case Why::blocked: return "blocked";
        case Why::burst_done: return "burst_done";
        default: return "none";
    }
}

struct Cycle {
    State state = State::ranged;
    int since = 0, inSince = -1, outSince = -1, lockUntil = 0, tries = 0, lastTry = -1, lastMove = 0;
    uint32_t cue = 0;
    bool afterStun = false, stunning = false, rocketFired = false, boltFired = false, gunFired = false;

    void enter(State next, int now, Why why, Why& out) {
        state = next; since = now; inSince = outSince = -1; out = why;
        if (next == State::close) { tries = 0; lastTry = -1; stunning = false; lastMove = 0; }
        if (next == State::disengage) afterStun = why == Why::stun;
        if (next == State::burst) rocketFired = boltFired = gunFired = false;
        if (next == State::ranged) lockUntil = now + lockMs;
    }
    // Caller: the retreat leg found no feature or stalled.
    bool blocked(int now, Why& out) {
        if (state != State::disengage) return false;
        enter(afterStun ? State::burst : State::ranged, now, Why::blocked, out);
        return true;
    }
    // One JA think. newStun = a newer own-stun cue confirmed by the host this frame. Returns true on a state change.
    bool step(int now, float range, bool visible, bool standing, bool newStun, bool stunActive, Why& out) {
        out = Why::none;
        if (!std::isfinite(range)) return false;
        const State before = state;
        if (newStun && state != State::disengage && state != State::burst) {
            enter(State::disengage, now, Why::stun, out);
            return true;
        }
        switch (state) {
            case State::ranged:
                if (visible && standing && range <= closeEnter && now >= lockUntil) {
                    if (inSince < 0) inSince = now;
                    if (now - inSince >= enterMs) enter(State::close, now, Why::enter, out);
                } else inSince = -1;
                break;
            case State::close:
                if (stunActive && !stunning) { ++tries; lastTry = now; }
                stunning = stunActive;
                if (now - since >= closeCapMs || (tries >= stunTries && !stunActive && now - lastTry >= stunWaitMs)) {
                    enter(State::disengage, now, Why::timeout, out);
                    break;
                }
                if (range >= closeLeave) {
                    if (outSince < 0) outSince = now;
                    if (now - outSince >= leaveMs) enter(State::ranged, now, Why::gap, out);
                } else outSince = -1;
                break;
            case State::disengage:
                if (range >= burstBand) enter(afterStun ? State::burst : State::ranged, now, Why::band, out);
                else if (now - since >= disengageCapMs) enter(afterStun ? State::burst : State::ranged, now, Why::cap, out);
                break;
            case State::burst:
                if (now - since >= burstMs || (rocketFired && boltFired)) enter(State::ranged, now, Why::burst_done, out);
                break;
        }
        return state != before;
    }
};
}
