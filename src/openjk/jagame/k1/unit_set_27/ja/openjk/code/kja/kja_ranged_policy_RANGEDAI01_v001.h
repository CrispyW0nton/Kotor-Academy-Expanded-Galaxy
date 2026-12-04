#pragma once

namespace kja_ranged01 {
enum class Phase { Hold, Aim, Burst, Recover, Advance, Relocate, UseItem };
enum class Reason { Hold, NoLane, Crowded, Flanked, Pinned };

struct Tuning {
    int aim = 450;
    int burst = 2400;
    int pause = 1100;
    int blocked = 850;
    int leg = 1300;
    int dwell = 1000;
    int relocations = 2;
    int shots = 2;
    int gap = 150;
    int pin = 2700;
    int spacing = 2; // metres
    int move = 3; // metres
    int heal = 30; // percent of native max HP
    int tell = 850;
};

struct State {
    Phase phase = Phase::Hold;
    int until = 0;
    int nextPlan = 0;
    int blockedAt = -1;
    int shotCount = 0;
    int legs = 0;

    void enter(Phase next, int now, int duration = 0) {
        phase = next;
        until = now + duration;
    }
    void interrupt(int now, const Tuning& tune) {
        enter(Phase::Recover, now, tune.pause);
        blockedAt = -1;
    }
    void sight(bool clear, int now) {
        if (clear) blockedAt = -1;
        else if (blockedAt < 0) blockedAt = now;
    }
    Reason moveReason(bool clear, bool crowded, bool flanked, bool pinned, int now, const Tuning& tune) const {
        if (legs >= tune.relocations || now < nextPlan) return Reason::Hold;
        if (!clear) return blockedAt >= 0 && now - blockedAt >= tune.blocked ? Reason::NoLane : Reason::Hold;
        if (crowded) return Reason::Crowded;
        if (flanked) return Reason::Flanked;
        return pinned ? Reason::Pinned : Reason::Hold;
    }
    void plan(Reason reason, bool found, int now, const Tuning& tune) {
        nextPlan = now + tune.dwell;
        if (!found) return;
        ++legs;
        enter(reason == Reason::NoLane ? Phase::Advance : Phase::Relocate, now, tune.leg);
    }
    void stopMoving(int now, const Tuning& tune) {
        nextPlan = now + tune.dwell;
        enter(Phase::Recover, now, tune.dwell);
    }
    void aim(int now, const Tuning& tune) {
        shotCount = 0;
        enter(Phase::Aim, now, tune.aim);
    }
    bool ownsFire() const { return phase == Phase::Aim || phase == Phase::Burst; }
    bool moving() const { return phase == Phase::Advance || phase == Phase::Relocate; }
    bool shot(int now, const Tuning& tune) {
        if (phase != Phase::Burst || now >= until) return false;
        if (++shotCount >= tune.shots) enter(Phase::Recover, now, tune.pause);
        return true;
    }
};

inline bool candidate(float fromRange, float toRange, float fromSpacing, float toSpacing, Reason reason) {
    if (toRange > fromRange + .20f) return false;
    if (reason == Reason::Crowded && toSpacing < fromSpacing + .40f) return false;
    return toSpacing >= 1.15f;
}

inline int fireLimit(int difficulty) { return difficulty <= 0 ? 1 : 2; }
inline int healLimit(int difficulty) { return difficulty <= 1 ? 1 : 2; }

inline const char* name(Phase phase) {
    switch (phase) {
    case Phase::Hold: return "hold";
    case Phase::Aim: return "aim";
    case Phase::Burst: return "burst";
    case Phase::Recover: return "pause";
    case Phase::Advance: return "advance_to_line";
    case Phase::Relocate: return "relocate";
    case Phase::UseItem: return "use_item";
    }
    return "unknown";
}
}
