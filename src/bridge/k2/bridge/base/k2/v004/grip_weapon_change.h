#pragma once
#include <array>
#include <cmath>
#include <cstdint>

namespace kja_grip_equip {
constexpr uint32_t Dominion = 32;
constexpr uint64_t WaitMs = 12000;
inline bool steerable(uint32_t spell) {
    return spell == 50 || spell == 9 || spell == 177 || spell == Dominion;
}
struct Actor {
    uint32_t id{}, generation{};
    bool operator==(const Actor& a) const { return id == a.id && generation == a.generation; }
};
struct Scope {
    uint32_t host{}, area{}, caster{};
    bool operator==(const Scope& s) const { return host == s.host && area == s.area && caster == s.caster; }
};
struct Request {
    uint32_t epoch{}, actor{}, target{}, spell{};
    bool operator==(const Request& r) const {
        return epoch == r.epoch && actor == r.actor && target == r.target && spell == r.spell;
    }
};
struct Group {
    std::array<Actor, 3> actors{};
    unsigned count{};
    void add(Actor actor) {
        if (count < actors.size()) actors[count++] = actor;
    }
    bool contains(Actor actor) const {
        for (unsigned i = 0; i < count; ++i)
            if (actors[i] == actor) return true;
        return false;
    }
};
struct Near {
    Group group{};
    std::array<float, 3> distance{};
    void offer(Actor actor, float squared) {
        if (!std::isfinite(squared) || squared < 0.f || squared > 64.f || group.contains(actor)) return;
        unsigned index = 0;
        while (index < group.count && distance[index] <= squared) ++index;
        if (index == group.actors.size()) return;
        if (group.count < group.actors.size()) ++group.count;
        for (unsigned i = group.count - 1; i > index; --i) {
            distance[i] = distance[i - 1];
            group.actors[i] = group.actors[i - 1];
        }
        distance[index] = squared;
        group.actors[index] = actor;
    }
};
enum class Equipment { ready, switching, invalid };
struct Probe {
    Equipment equipment{Equipment::ready};
    Scope scope{};
    Actor aim{};
    Group switches{};
};
enum class Outcome { idle, wait, dispatch, cancel, expired };
struct Input {
    Request request{};
    Probe captured{};
    uint64_t since{};
    bool pending{};
    Outcome poll(Request current, bool pressed, bool held, bool available, const Probe& probe, uint64_t now) {
        if (pending && (!(current == request) || !held || !available || !(probe.scope == captured.scope) ||
                        !(probe.aim == captured.aim))) {
            pending = false;
            if (!pressed) return Outcome::cancel;
        }
        if (!pending && !pressed) return Outcome::idle;
        if (!held || !available || !steerable(current.spell)) return pressed ? Outcome::dispatch : Outcome::idle;
        if (pending && (now < since || now - since >= WaitMs)) {
            pending = false;
            return Outcome::expired;
        }
        if (probe.equipment == Equipment::invalid) {
            pending = false;
            return Outcome::cancel;
        }
        if (probe.equipment == Equipment::ready) {
            pending = false;
            return Outcome::dispatch;
        }
        if (!pending) {
            request = current;
            captured = probe;
            since = now;
            pending = true;
        }
        return Outcome::wait;
    }
};
} // namespace kja_grip_equip
