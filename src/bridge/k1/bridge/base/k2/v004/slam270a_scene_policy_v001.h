#pragma once
#include <cstdint>

namespace kja_slam270a {
struct Victim {
    uintptr_t actor;
    uint32_t target, generation, owner, caster, area, host;

    constexpr bool same(const Victim& other) const {
        return actor && actor == other.actor && target == other.target &&
            generation == other.generation && owner == other.owner &&
            caster == other.caster && area == other.area && host == other.host;
    }
};

struct Sample {
    uint64_t effect = 0;
    bool readable = false;
};

struct Contact {
    Victim victim{};
    uint64_t effect = 0;

    constexpr bool observe(const Victim& key, Sample before, Sample after, bool committed) {
        if (committed && before.readable && after.readable && after.effect &&
            after.effect != before.effect) {
            victim = key;
            effect = after.effect;
            return true;
        }
        return false;
    }

    constexpr bool matches(const Victim& key, uint64_t live_effect) const {
        return effect && effect == live_effect && victim.same(key);
    }
};
} // namespace kja_slam270a
