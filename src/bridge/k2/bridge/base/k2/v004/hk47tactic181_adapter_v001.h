#pragma once

#include "hktactic181_policy_v001.h"

namespace hk47tactic181 {
using hktactic181::Move;

struct Actor {
    uint32_t host = 0, area = 0, id = 0, generation = 0;
    uintptr_t creature = 0;
    bool operator==(const Actor& other) const {
        return host == other.host && area == other.area && id == other.id && generation == other.generation &&
               creature == other.creature;
    }
};

struct Target {
    uint32_t id = 0, generation = 0;
    uintptr_t creature = 0;
    bool operator==(const Target& other) const {
        return id == other.id && generation == other.generation && creature == other.creature;
    }
};

struct StunReceipt {
    uint32_t spell = 0;
    uint64_t prior = 0, serial = 0, until = 0;
    void committed(uint32_t castSpell, uint64_t previous, uint64_t now) {
        *this = {castSpell, previous, 0, now + 1000};
    }
    bool live(uint64_t now, bool held, uint64_t observed) {
        if (serial) {
            if (held && serial == observed) return true;
            *this = {};
            return false;
        }
        if (!spell || now >= until) {
            *this = {};
            return false;
        }
        if (!held || !observed || observed == prior) return false;
        serial = observed;
        return true;
    }
};

struct State {
    Actor actor{};
    Target target{};
    hktactic181::Tactics tactics{};
    StunReceipt stunReceipt{};
    bool retreatIssued = false;
    bool strikeSpent = true;

    void observe(Actor nextActor, Target nextTarget) {
        if (!(actor == nextActor)) {
            *this = {};
            actor = nextActor;
        }
        if (target == nextTarget) return;
        target = nextTarget;
        tactics.targetChanged();
        stunReceipt = {};
        retreatIssued = false;
        strikeSpent = true;
    }

    Move decide(int now, float range, hktactic181::Point self, hktactic181::Point enemy, bool idle, bool clear,
                bool stunned, bool ownStun, bool ranged, bool flame, bool strike, bool stun) {
        if (!target.id) return Move::gun;
        tactics.motion.observe(now, self, enemy);
        if (!ownStun) retreatIssued = false;
        hktactic181::Input input{now, range, true, clear, true, stunned, flame && !stunned, strike, stun && !stunned};
        input.ownStun = ownStun && ranged;
        const auto selected = tactics.decide(input);
        if (!idle || (selected == Move::retreat && retreatIssued)) return Move::gun;
        return selected;
    }

    void started(Move move, int now) {
        tactics.started(move, now);
        if (move == Move::retreat) retreatIssued = true;
        if (move == Move::strike) strikeSpent = false;
    }

    bool takeHit(Target current, bool marker) {
        if (strikeSpent || !current.id || !(target == current) || !marker) return false;
        strikeSpent = true;
        return true;
    }
};
}
