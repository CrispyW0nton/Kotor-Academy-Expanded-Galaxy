#pragma once

#include <cmath>
#include <cstdint>

namespace hktactic181 {
constexpr float strikeReach = 1.35f, closeExit = 1.60f;
constexpr float flameEnterMin = 1.90f, flameEnterMax = 3.0f;
constexpr float flameKeepMin = 1.40f, flameKeepMax = 3.20f;
constexpr float stunMin = .75f, stunMax = 1.65f;
constexpr float retreatEnter = 2.85f, firingRange = 3.15f;
constexpr int retreatMs = 1100, crossAimMs = 90, escapeRetryMs = 2500;
constexpr unsigned strikeReady = 1u << 19, targetStunned = 1u << 20, strikeMarker = 1u << 21;
constexpr unsigned ownStun = 1u << 22;
constexpr unsigned strikeMove = 11;

struct Point {
    float x, y;
};
struct Motion {
    Point actor{}, target{};
    int sample = -1;
    float closing = 0.f;
    bool approaching = false;

    void observe(int now, Point a, Point t) {
        const int elapsed = now - sample;
        if (sample < 0 || elapsed < 0 || elapsed > 300) {
            actor = a;
            target = t;
            sample = now;
            approaching = false;
            closing = 0.f;
            return;
        }
        if (elapsed < 80) return;
        const float axisX = actor.x - target.x, axisY = actor.y - target.y;
        const float length = std::hypot(axisX, axisY);
        const float dx = t.x - target.x, dy = t.y - target.y;
        const float selfX = a.x - actor.x, selfY = a.y - actor.y;
        const float scale = 1000.f / elapsed;
        closing = 0.f;
        if (length > .10f && std::hypot(dx, dy) < 4.f && std::hypot(selfX, selfY) < 4.f) {
            const float targetClosing = (dx * axisX + dy * axisY) * scale / length;
            const float relativeClosing = ((dx - selfX) * axisX + (dy - selfY) * axisY) * scale / length;
            closing = std::fmin(targetClosing, relativeClosing);
        }
        approaching = closing >= (approaching ? .40f : .85f);
        actor = a;
        target = t;
        sample = now;
    }
};

enum class Move { gun, flame, strike, stun, retreat };
struct Input {
    int now;
    float range;
    bool active, clear, settled, stunned, flame, strike, stun;
    bool strikeClear = false;
    bool ownStun = false;
};
struct Tactics {
    Motion motion{};
    int crowdedAt = -1, retreatUntil = 0, strikeAt = 0, stunAt = 0, flameAt = 0;
    bool held = false, ownHeld = false, retreating = false, struck = false;

    // Call on a target/generation change. Actor-wide gear and tell cooldowns survive.
    void targetChanged() {
        motion = {};
        crowdedAt = -1;
        retreatUntil = 0;
        held = ownHeld = retreating = struck = false;
    }
    Move decide(Input in) {
        if (!in.active || !std::isfinite(in.range)) {
            retreating = false;
            crowdedAt = -1;
            return Move::gun;
        }
        if (in.range > closeExit) {
            crowdedAt = -1;
            struck = false;
        }
        if (crowdedAt < 0 && in.range <= strikeReach) crowdedAt = in.now;
        const bool own = in.stunned && in.ownStun;
        if (own && !ownHeld && in.range < retreatEnter) {
            retreating = true;
            retreatUntil = in.now + retreatMs;
        }
        held = in.stunned;
        ownHeld = own;
        if (retreating && (!own || in.now >= retreatUntil || (in.range >= firingRange && in.clear))) retreating = false;
        if (retreating) return Move::retreat;
        if (in.clear && !held && in.flame && in.settled && motion.approaching && in.range >= flameEnterMin &&
            in.range <= flameEnterMax && in.now >= flameAt)
            return Move::flame;
        if (in.clear && !held && in.stun && crowdedAt >= 0 && in.range >= stunMin && in.range <= stunMax &&
            in.now >= stunAt && in.now - crowdedAt >= (struck ? 360 : 700))
            return Move::stun;
        if ((in.clear || in.strikeClear) && in.strike && in.range <= strikeReach && in.now >= strikeAt)
            return Move::strike;
        return Move::gun;
    }
    void started(Move move, int now) {
        if (move == Move::strike) {
            strikeAt = now + 1200;
            struck = true;
        }
        if (move == Move::stun) stunAt = now + escapeRetryMs;
        if (move == Move::flame) {
            flameAt = now + 2600;
            motion.approaching = false;
        }
    }
    void blocked() { retreating = false; }
};

inline bool stunRange(float range) {
    return range >= stunMin && range <= stunMax;
}
inline bool flameReach(float range) {
    return range >= flameKeepMin && range <= flameKeepMax;
}
inline bool sameTarget(uint32_t expected, uint32_t generation, uint32_t id, uint32_t observedGen) {
    return expected && expected == id && generation == observedGen;
}
}
