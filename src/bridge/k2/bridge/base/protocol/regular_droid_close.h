#pragma once

#include <cstdint>

namespace kja_droid_close {

// Existing NPCMODES actor payload on qualified regular airborne-free droids. Other native weapon and crew routes retain
// their original values.
constexpr unsigned BashOffer = 0x44433201u;
constexpr unsigned RetreatOffer = 0x44433202u;
constexpr unsigned PendingOffer = 0x44433203u;
constexpr unsigned BashTell = 0x44433204u;
constexpr unsigned RecoveryOffer = 0x44433205u;
constexpr unsigned ReadyMs = 4000;
constexpr unsigned EffectMs = 4600;
constexpr unsigned RetreatMs = 1850;
constexpr unsigned RearmMs = 5200;
constexpr float RangedDistance = 3.25f;

inline float contact_reach(float floor) {
    const float reach = floor + .32f;
    return reach > 1.40f ? reach : 1.40f;
}

inline float ranged_distance(float reach) {
    const float desired = reach + 1.35f;
    return desired > RangedDistance ? desired : RangedDistance;
}

struct Identity {
    uint32_t host = 0, area = 0, actor = 0, generation = 0;
    uint32_t target = 0, target_generation = 0, rifle = 0;

    bool operator==(const Identity& other) const {
        return host == other.host && area == other.area && actor == other.actor && generation == other.generation &&
               target == other.target && target_generation == other.target_generation && rifle == other.rifle;
    }
};

enum class Phase { Ready, Bashing, CloseChecked, Pending, ObserveEffect, Retreat, Recovery };

struct State {
    Identity identity{};
    Phase phase = Phase::Ready;
    uint64_t until = 0;
    uint64_t cooldown = 0;
    uint64_t older_effect = 0;
    uint64_t touched = 0;
    uint32_t stun_spell = 0;

    void recover(uint64_t now) {
        phase = Phase::Recovery;
        until = now + RearmMs;
        cooldown = until;
    }

    bool update(const Identity& next, bool valid, uint64_t now, float range, float reach = 1.4f) {
        if (!valid) {
            *this = {};
            return false;
        }
        if (!(identity == next)) {
            const bool same_actor = identity.host == next.host && identity.area == next.area &&
                                    identity.actor == next.actor && identity.generation == next.generation;
            auto held_cooldown = same_actor ? cooldown : 0;
            if (same_actor && phase != Phase::Ready && phase != Phase::Recovery && held_cooldown < now + RearmMs)
                held_cooldown = now + RearmMs;
            *this = {};
            identity = next;
            cooldown = held_cooldown;
            if (now < held_cooldown) phase = Phase::Recovery;
            until = held_cooldown;
        }
        touched = now;
        if (phase == Phase::Recovery) {
            if (now >= until) phase = Phase::Ready;
        } else if ((phase == Phase::Retreat && range >= ranged_distance(reach)) ||
                   (phase != Phase::Ready && now >= until)) {
            recover(now);
        }
        return true;
    }

    unsigned offer() const {
        switch (phase) {
            case Phase::Ready:
            case Phase::Bashing: return BashOffer;
            case Phase::CloseChecked:
            case Phase::Pending:
            case Phase::ObserveEffect: return PendingOffer;
            case Phase::Retreat: return RetreatOffer;
            case Phase::Recovery: return RecoveryOffer;
        }
        return 0;
    }

    bool begin_bash(uint64_t now, float range, float reach = 1.4f) {
        if (phase != Phase::Ready || now < cooldown || range > reach) return false;
        phase = Phase::Bashing;
        until = now + 1250;
        return true;
    }

    bool bash_contact(uint64_t now) {
        if (phase != Phase::Bashing || now >= until) return false;
        phase = Phase::CloseChecked;
        until = now + ReadyMs;
        return true;
    }

    bool reserve_stun(uint64_t now, uint32_t spell, uint64_t previous_effect) {
        if (phase != Phase::CloseChecked || now >= until || (spell != 116 && spell != 117)) return false;
        phase = Phase::Pending;
        until = now + 1500;
        stun_spell = spell;
        older_effect = previous_effect;
        return true;
    }

    bool dispatched(uint64_t now, bool queued) {
        if (phase != Phase::Pending) return false;
        if (!queued || now >= until) {
            recover(now);
            return false;
        }
        phase = Phase::ObserveEffect;
        until = now + EffectMs;
        return true;
    }

    bool effect(uint64_t now, uint32_t caster, uint32_t target, uint32_t generation, uint32_t spell, uint64_t id,
                bool stunned) {
        if (phase != Phase::ObserveEffect || now >= until || !stunned || !id || id == older_effect ||
            caster != identity.actor || target != identity.target || generation != identity.target_generation ||
            spell != stun_spell)
            return false;
        phase = Phase::Retreat;
        until = now + RetreatMs;
        return true;
    }
};

}
