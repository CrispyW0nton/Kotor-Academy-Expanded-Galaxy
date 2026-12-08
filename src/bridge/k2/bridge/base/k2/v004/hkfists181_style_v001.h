#pragma once
#include <cmath>
#include <cstdint>

namespace hkfists181 {

enum class Move : unsigned {
    none,
    retailHigh,
    retailLow,
    punch1,
    punch2,
    front,
    back,
    right,
    left,
    airFront,
    airBack,
    airRight,
    airLeft,
    spin,
    frontBack,
    rightLeft,
    grabNeutral,
    grabBack,
    grabFront,
    ucGeneric2,
    ucGeneric4,
    ucComplex3,
    count
};
enum class Form { ground, air, multi, pair };
enum class Origin { retail, jka };

struct Command {
    const char* name;
    const char* donor;
    Origin origin;
    Form form;
    float targetBearing; // degrees from the attacker's forward axis, positive to its left
};

constexpr Command commands[] = {
    {"none", "", Origin::retail, Form::ground, 0},
    {"retail_high", "g8a1", Origin::retail, Form::ground, 0},
    {"retail_low", "g8a2", Origin::retail, Form::ground, 0},
    {"punch_1", "BOTH_MELEE1", Origin::jka, Form::ground, 0},
    {"punch_2", "BOTH_MELEE2", Origin::jka, Form::ground, 0},
    {"kick_front", "BOTH_A7_KICK_F", Origin::jka, Form::ground, 0},
    {"kick_back", "BOTH_A7_KICK_B", Origin::jka, Form::ground, 180},
    {"kick_right", "BOTH_A7_KICK_R", Origin::jka, Form::ground, -90},
    {"kick_left", "BOTH_A7_KICK_L", Origin::jka, Form::ground, 90},
    {"air_front", "BOTH_A7_KICK_F_AIR", Origin::jka, Form::air, 0},
    {"air_back", "BOTH_A7_KICK_B_AIR", Origin::jka, Form::air, 180},
    {"air_right", "BOTH_A7_KICK_R_AIR", Origin::jka, Form::air, -90},
    {"air_left", "BOTH_A7_KICK_L_AIR", Origin::jka, Form::air, 90},
    {"multi_spin", "BOTH_A7_KICK_S", Origin::jka, Form::multi, 0},
    {"multi_front_back", "BOTH_A7_KICK_BF", Origin::jka, Form::multi, 0},
    {"multi_right_left", "BOTH_A7_KICK_RL", Origin::jka, Form::multi, -90},
    {"grab_neutral", "BOTH_KYLE_PA_1/BOTH_PLAYER_PA_1", Origin::jka, Form::pair, 0},
    {"grab_back", "BOTH_KYLE_PA_3/BOTH_PLAYER_PA_3", Origin::jka, Form::pair, 0},
    {"grab_front", "BOTH_KYLE_PA_2/BOTH_PLAYER_PA_2", Origin::jka, Form::pair, 0},
    {"g10a2", "g10a2", Origin::retail, Form::ground, 0},
    {"g10a4", "g10a4", Origin::retail, Form::ground, 0},
    {"c10a3", "c10a3", Origin::retail, Form::ground, 0},
};
static_assert(sizeof commands / sizeof *commands == unsigned(Move::count), "move table order");
static_assert(unsigned(Move::count) < 32, "catalog mask width");

constexpr unsigned wireBase = 0x484b1800u;
constexpr unsigned catalogReady = 1u << 23;
constexpr unsigned candidate = 1u << 24;
constexpr unsigned settleWindowMs = 220;
constexpr unsigned regripMs = 250;

constexpr uint32_t bit(Move m) {
    return 1u << unsigned(m);
}
constexpr unsigned encode(Move m) {
    return wireBase + unsigned(m);
}
constexpr Move decode(unsigned wire) {
    return wire > wireBase && wire < encode(Move::count) ? Move(wire - wireBase) : Move::none;
}
constexpr const Command& command(Move m) {
    return commands[unsigned(m)];
}

// All dimensions are in K2 metres. Height is relative to the attacker's floor. Contact uses an authored sample height
// and hull trace, with K2's mesh/roll gates downstream.
struct Pose {
    const char* clip = "";
    unsigned markerMs = 0, durationMs = 0;
    float reach = 0, height = 0, floorDelta = 0;
    const char* actorModel = "";
    const char* follow = "";
    const char* miss = "";
    const char* partner = "";
    const char* partnerModel = "";
    unsigned pairDurationMs = 0, missDurationMs = 0;
    float pairSpacing = 0, pairTolerance = 0;
};

constexpr bool named(const char* s) {
    return s && *s;
}
inline bool complete(Move m, const Pose& p) {
    if (m == Move::none || !named(p.clip) || !named(p.actorModel) || !p.markerMs || p.markerMs >= p.durationMs ||
        p.durationMs > 6000 || !std::isfinite(p.reach) || p.reach <= 0 || p.reach > 1.35f || !std::isfinite(p.height) ||
        p.height <= 0 || p.height > 2.5f || !std::isfinite(p.floorDelta) || p.floorDelta <= 0 || p.floorDelta > 3.f)
        return false;
    if (command(m).form != Form::pair) return true;
    return named(p.follow) && named(p.miss) && named(p.partner) && named(p.partnerModel) &&
           p.durationMs - p.markerMs > settleWindowMs && p.pairDurationMs && p.pairDurationMs <= 6000 &&
           p.missDurationMs && p.missDurationMs <= 6000 && std::isfinite(p.pairTolerance) && p.pairTolerance > 0 &&
           p.pairTolerance <= .12f && std::isfinite(p.pairSpacing) && p.pairSpacing > p.pairTolerance &&
           p.pairSpacing <= p.reach;
}

struct Scope {
    bool k2, actionMode, hostileHk50, npc, party, playerControlled;
    bool permits() const { return k2 && actionMode && hostileHk50 && npc && !party && !playerControlled; }
};

struct Repertoire {
    Move pending = Move::none;
    unsigned retailCursor = 0, jkaCursor = 0;
    bool preferJka = false;
    int aimStarted = 0;

    void clear() { pending = Move::none; }

    Move offer(Scope scope, uint32_t fit, uint32_t preferredJka) const {
        if (!scope.permits()) return Move::none;
        const Move retail[] = {Move::ucGeneric2, Move::ucGeneric4, Move::ucComplex3, Move::retailHigh, Move::retailLow};
        constexpr unsigned retailCount = sizeof retail / sizeof *retail;
        const Move jka[] = {Move::punch1,    Move::punch2,      Move::front,    Move::back,
                            Move::right,     Move::left,        Move::airFront, Move::airBack,
                            Move::airRight,  Move::airLeft,     Move::spin,     Move::frontBack,
                            Move::rightLeft, Move::grabNeutral, Move::grabBack, Move::grabFront};
        Move local = Move::none, adapted = Move::none;
        for (unsigned i = 0; i < retailCount; ++i) {
            const auto m = retail[(retailCursor + i) % retailCount];
            if (fit & bit(m)) {
                local = m;
                break;
            }
        }
        const uint32_t choices = fit & preferredJka ? fit & preferredJka : fit;
        constexpr unsigned jkaCount = sizeof jka / sizeof *jka;
        for (unsigned i = 0; i < jkaCount; ++i) {
            const auto m = jka[(jkaCursor + i) % jkaCount];
            if (choices & bit(m)) {
                adapted = m;
                break;
            }
        }
        if (adapted != Move::none && (preferJka || local == Move::none)) return adapted;
        return local;
    }

    void started(Move m) {
        if (command(m).origin == Origin::jka) {
            jkaCursor = unsigned(m) - unsigned(Move::punch1) + 1;
            preferJka = false;
        } else {
            retailCursor = m >= Move::ucGeneric2 ? unsigned(m) - unsigned(Move::ucGeneric2) + 1
                                                 : unsigned(m) - unsigned(Move::retailHigh) + 4;
            preferJka = true;
        }
        clear();
    }
};

struct Contact {
    uint64_t markedAt = 0, eventStamp = 0;
    uint32_t eventSequence = 0;
    bool marked = false;

    void observe(bool crossed, uint64_t now) {
        if (crossed && !marked) {
            marked = true;
            markedAt = now;
        }
    }
    bool open(uint64_t now) const { return marked && now >= markedAt && now - markedAt <= settleWindowMs; }
    bool admit(uint64_t now, uint32_t sequence, uint64_t stamp) {
        if (!open(now) || !sequence || !stamp) return false;
        // CB02 can revisit the same ring record while mesh confirmation is pending.
        if (!eventSequence) {
            eventSequence = sequence;
            eventStamp = stamp;
        }
        return eventSequence == sequence && eventStamp == stamp;
    }
};

} // namespace hkfists181
