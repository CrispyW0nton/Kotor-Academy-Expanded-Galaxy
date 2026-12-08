#pragma once
#include <cmath>
#include <cstdint>

namespace kja_bhkitbeta {
// Only the paired beta handler interprets these bits. Calo and HK keep their existing ready values and the shared
// structure layout stays unchanged.
enum Ability : uint32_t { flame = 1, rocket = 2, bolt = 4, hook = 8, leftHook = 16, flight = 32 };
constexpr uint32_t abilities = flame | rocket | bolt | hook;
constexpr uint32_t readyTag = 0x42480000u;
constexpr uint32_t hunterWrist = 0x100u;
constexpr uint32_t namedKit = 0x10000u;
// Status.busy is already a non-zero reservation. Bit 8 additionally attests that this exact mounted cue has a current,
// post-marker peer corridor.
constexpr uint32_t mountedCorridor = 0x100u;
constexpr uint32_t mountedRocketReserve = 0x0080u;    // paired Host.ready feature
constexpr uint32_t mountedRocketPrepared = 0x575201u; // HitWindow preflight, not damage
constexpr uint32_t mountedRocketPreparedFields = 4;
constexpr uint32_t mountedRocketCancelled = 0x575202u;
constexpr uint32_t releasedDuringFall = 1u << 27;
constexpr int mountedRocketReserveMs = 220;
// The Calo sideband and NPC status share the producer's publication QPC. A newer main snapshot may have revoked a cue
// even if the sideband was fresh.
inline bool currentTell(bool peerReady, uint64_t tellQpc, uint64_t statusQpc) {
    return peerReady && statusQpc && tellQpc >= statusQpc;
}
inline bool mountedFresh(uint64_t stamp, uint64_t now, uint64_t frequency) {
    return frequency && stamp && stamp <= now && now - stamp <= frequency * 90 / 1000;
}
inline bool clearCorridor(bool solid, bool noImpact, float fraction, int contact, int target) {
    return !solid && !noImpact && std::isfinite(fraction) && fraction >= 0.f &&
           (fraction == 1.f || (fraction < 1.f && contact == target));
}
constexpr uint32_t namedGear(uint32_t word) {
    return (word >> 9) & (abilities | leftHook);
}
constexpr uint32_t ready(uint32_t mask) {
    return readyTag | (mask & (abilities | leftHook | flight));
}
constexpr uint32_t capabilities(uint32_t word) {
    return (word & 0xffff0000u) == readyTag ? word & (abilities | leftHook | flight) : 0u;
}

struct MoveRule {
    uint32_t ability, attack;
    unsigned minimumCm, maximumCm, chance, rearmMs, tellMs;
};
constexpr MoveRule rules[] = {
    {flame, 5, 160, 300, 50, 5400, 420},
    {rocket, 6, 500, 1800, 45, 8500, 540},
    {bolt, 8, 280, 850, 50, 4250, 400},
    {hook, 9, 250, 680, 32, 7500, 480},
};
constexpr unsigned ruleCount = sizeof(rules) / sizeof(rules[0]);
constexpr unsigned scanMs = 1100, tellExpiryMs = 1100, settleExpiryMs = 2450;
constexpr uint32_t reserveMs = 1800;
// Only the Action-mode Bendak carrier selects this profile. Other consumers use rules.
constexpr MoveRule bendakRocket = {rocket, 6, 600, 3000, 100, 12000, rules[1].tellMs};
inline const MoveRule& actionRule(const MoveRule& rule, bool bendak) {
    return bendak && rule.ability == rocket ? bendakRocket : rule;
}
inline const MoveRule* find(uint32_t attack, bool bendak = false) {
    for (const auto& rule : rules)
        if (rule.attack == attack) return &actionRule(rule, bendak);
    return nullptr;
}
inline bool inRange(const MoveRule& rule, float metres) {
    return metres >= rule.minimumCm * .01f && metres <= rule.maximumCm * .01f;
}
inline unsigned roll(uint32_t actor, uint32_t generation, uint32_t offer, uint32_t ability) {
    uint32_t n = actor ^ (generation * 0x9e3779b9u) ^ (offer * 0x85ebca6bu) ^ ability;
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    n ^= n >> 16;
    return n % 100;
}
inline bool targetMatches(uint32_t player, uint32_t target, uint32_t offered, uint32_t live) {
    return target == player ? offered == 0 : offered != 0 && offered == live;
}

inline bool continuingBolt(bool paid, uint32_t remaining, uint64_t now, uint64_t until, uint32_t cue, uint32_t peerCue,
                           uint32_t target, uint32_t peerTarget, uint32_t generation, uint32_t peerGeneration) {
    return paid && remaining && now <= until && cue && cue == peerCue && target && target == peerTarget &&
           generation == peerGeneration;
}

struct HitPermit {
    uint32_t cue = 0, attack = 0, target = 0, targetGen = 0;
    uint64_t until = 0;

    bool consume(uint32_t mask, uint64_t now, uint32_t serial, uint32_t move, unsigned count, uint32_t victim,
                 uint32_t generation) {
        const auto* rule = find(move);
        const bool valid = rule && (mask & rule->ability) && cue && serial == cue && attack == move && now <= until &&
                           count == 1 && victim == target && generation == targetGen;
        attack = 0;
        return valid;
    }
};
}
