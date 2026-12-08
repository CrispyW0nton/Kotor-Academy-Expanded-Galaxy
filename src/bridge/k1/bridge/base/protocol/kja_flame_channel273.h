#pragma once

#include <cmath>
#include <cstdint>

namespace flamelive273 {

constexpr std::uint32_t tickMs = 250;
constexpr std::uint32_t tapMs = 125;
constexpr std::uint32_t chargeMs = 2000;
constexpr unsigned ticksPerCharge = chargeMs / tickMs;
constexpr std::uint32_t paymentTimeoutMs = 750;
constexpr float rangeMetres = 128.f / 36.f;
constexpr float halfAngleCos = .9510565163f; // 18 degrees
constexpr unsigned maxVictims = 64;

struct Vec {
    float x, y, z;
};

inline double dot(Vec a, Vec b) {
    return double(a.x) * b.x + double(a.y) * b.y + double(a.z) * b.z;
}

inline bool inCone(Vec origin, Vec forward, Vec point, float range) {
    const Vec delta{point.x - origin.x, point.y - origin.y, point.z - origin.z};
    const double dist2 = dot(delta, delta);
    const double axis2 = dot(forward, forward);
    const double projection = dot(delta, forward);
    return std::isfinite(range) && range > 0 && std::isfinite(dist2) && std::isfinite(axis2) && axis2 > 0 &&
           dist2 > 0 && dist2 <= double(range) * range && projection > 0 &&
           projection * projection >= halfAngleCos * halfAngleCos * axis2 * dist2;
}

enum class State { Idle, Wind, Spray, Stop };
enum class Stop : std::uint32_t {
    None,
    Release,
    WrongItem,
    Unequip,
    Load,
    Death,
    Knockdown,
    Grip,
    Menu,
    Dialogue,
    Focus,
    Empty,
    Untrained,
    Classic,
    Refused,
    Timeout,
    Authority,
    Pose,
    Transport
};

inline const char* reason(Stop stop) {
    switch (stop) {
        case Stop::None: return "none";
        case Stop::Release: return "release";
        case Stop::WrongItem: return "wrong_item";
        case Stop::Unequip: return "unequip";
        case Stop::Load: return "load";
        case Stop::Death: return "death";
        case Stop::Knockdown: return "knockdown";
        case Stop::Grip: return "grip";
        case Stop::Menu: return "menu";
        case Stop::Dialogue: return "dialogue";
        case Stop::Focus: return "focus_loss";
        case Stop::Empty: return "empty";
        case Stop::Untrained: return "untrained";
        case Stop::Classic: return "classic";
        case Stop::Refused: return "refused";
        case Stop::Timeout: return "payment_timeout";
        case Stop::Authority: return "authority";
        case Stop::Pose: return "pose";
        case Stop::Transport: return "transport";
    }
    return "invalid";
}

struct Event {
    bool request = false;
    bool start = false;
    bool tick = false;
    unsigned index = 0;
    Stop stop = Stop::None;
};

// Call once per accepted command, and cancel on any authority/epoch boundary. A payment token is unique within the
// adapter's identity. Zero means pending.
struct Channel {
    State state = State::Idle;
    Stop stopped = Stop::None;
    std::uint32_t askedAt = 0, paidAt = 0, charge = 0, lastClock = 0;
    unsigned nextTick = 0;
    bool lastCharge = false, firstTap = false;

    Event cancel(Stop why) {
        if (state == State::Idle || state == State::Stop) return {};
        state = State::Stop;
        stopped = why;
        Event event{};
        event.stop = why;
        return event;
    }

    Event step(std::uint32_t now, bool pressed, bool held, Stop gate, std::uint32_t receipt = 0, bool last = false,
               bool sustained = true, Stop refusal = Stop::None) {
        if (state == State::Stop) {
            if (!pressed) return {};
            state = State::Idle;
        }
        if (state == State::Idle) {
            if (!pressed) return {};
            state = State::Wind;
            askedAt = lastClock = now;
            charge = 0;
            firstTap = !held;
            if (gate != Stop::None) return cancel(gate);
            Event event{};
            event.request = true;
            return event;
        }
        if (gate != Stop::None) return cancel(gate);
        if (now - lastClock > 0x7fffffffu) return cancel(Stop::Load);
        lastClock = now;
        if (state == State::Wind) {
            if (!held && (charge || (!firstTap && now - askedAt >= tickMs))) return cancel(Stop::Release);
            if (!held) firstTap = true;
            if (refusal != Stop::None) return cancel(refusal);
            if (now - askedAt >= paymentTimeoutMs) return cancel(Stop::Timeout);
            if (!receipt || receipt == charge) return {};
            const bool opening = charge == 0;
            state = State::Spray;
            charge = receipt;
            paidAt = now;
            nextTick = 1;
            lastCharge = last;
            return {false, opening, true};
        }
        if (firstTap) return now - paidAt >= tapMs ? cancel(Stop::Release) : Event{};
        if (!held) return cancel(Stop::Release);
        const auto elapsed = now - paidAt;
        if (elapsed >= chargeMs) {
            if (lastCharge) return cancel(Stop::Empty);
            if (!sustained) return cancel(Stop::Release);
            state = State::Wind;
            askedAt = now;
            Event event{};
            event.request = true;
            return event;
        }
        const unsigned index = elapsed / tickMs;
        if (index < nextTick) return {};
        // A late frame can sample only the current cone. Never replay missed ticks.
        nextTick = index + 1;
        return {false, false, true, index};
    }
};

struct Victim {
    std::uint32_t id = 0, generation = 0;
    unsigned seen = 0, verdict = 0, budget = 0;
    bool settled = false;
};

struct Victims {
    std::uint32_t charge = 0;
    Victim entries[maxVictims]{};

    void reset(std::uint32_t token) {
        charge = token;
        for (auto& entry : entries) entry = {};
    }

    Victim* claim(std::uint32_t token, std::uint32_t id, std::uint32_t generation, unsigned tick) {
        if (!token || token != charge || !id || id == 0x7f000000u || !generation || tick >= ticksPerCharge)
            return nullptr;
        Victim* free = nullptr;
        for (auto& victim : entries) {
            if (!victim.id) {
                if (!free) free = &victim;
            } else if (victim.id == id && victim.generation == generation) {
                const unsigned bit = 1u << tick;
                if (victim.seen & bit) return nullptr;
                victim.seen |= bit;
                return &victim;
            }
        }
        if (free) *free = {id, generation, 1u << tick};
        return free;
    }
};

constexpr unsigned damageAt(unsigned total, unsigned tick) {
    return tick < ticksPerCharge ? total * (tick + 1) / ticksPerCharge - total * tick / ticksPerCharge : 0;
}

} // namespace flamelive273
