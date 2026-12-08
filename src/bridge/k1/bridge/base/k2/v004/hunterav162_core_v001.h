#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hunterav162 {
constexpr unsigned npcSlots = 7, playerSlot = npcSlots, slots = npcSlots + 1;
enum Phase : uint32_t { idle, powered, coast, landed, canceled };
struct Key {
    uint32_t host = 0, actor = 0, generation = 0, epoch = 0;
    bool valid() const { return host && actor && generation && epoch; }
    bool operator==(const Key& b) const {
        return host == b.host && actor == b.actor && generation == b.generation && epoch == b.epoch;
    }
};
struct Flight {
    uint32_t serial = 0;
    Phase phase = idle;
    void ignite() {
        if (++serial == 0) ++serial;
        phase = powered;
    }
    void cancel() {
        if (phase == powered || phase == coast) phase = canceled;
    }
};
struct Position {
    float x = 0, y = 0, z = 0;
};
inline bool finite(Position p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
struct Gains {
    float left = 0, right = 0;
};
inline Gains stereo(Position at, Position eye, Position right) {
    const Position d{at.x - eye.x, at.y - eye.y, at.z - eye.z};
    const float distance = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (!std::isfinite(distance) || distance >= 24.f) return {};
    const float pan =
        std::clamp((d.x * right.x + d.y * right.y + d.z * right.z) / std::max(1.f, distance), -.95f, .95f);
    const float falloff = (1.f - distance / 24.f) / (1.f + .07f * distance * distance);
    return {falloff * std::sqrt(.5f * (1.f - pan)), falloff * std::sqrt(.5f * (1.f + pan))};
}
struct Playback {
    Key key{};
    uint32_t serial = 0;
    bool running = false, landingTail = false;

    template <class Sink> void sample(Sink& sink, Key current, uint32_t id, Phase phase, bool allowed, Position at) {
        if (current.valid() && !(key == current)) {
            cut(sink);
            key = current;
            serial = 0;
        }
        if (!allowed || !finite(at) || !current.valid()) {
            cut(sink);
            if (current.valid() && newer(id)) serial = id;
            return;
        }
        if (!id || (id != serial && !newer(id))) return;
        if (id != serial) {
            cut(sink);
            serial = id;
            if (phase == powered) {
                running = true;
                sink.start(at);
            }
            return;
        }
        if (running && phase == landed) {
            cut(sink);
            landingTail = true;
            sink.land(at);
        } else if (running && phase == coast) {
            cut(sink);
            landingTail = true;
            sink.land(at);
        } else if (phase == canceled || phase == idle) {
            cut(sink);
        } else if (running) {
            sink.move(at);
        }
    }

    bool newer(uint32_t id) const { return id && (!serial || (id != serial && uint32_t(id - serial) < 0x80000000u)); }

    template <class Sink> void cut(Sink& sink) {
        if (running || landingTail) sink.stop();
        running = landingTail = false;
    }
};

struct PlayerFlight {
    Flight flight;
    bool airborne = false, previousThrust = false;
    void sample(bool acceptsThrust, bool onGround, bool authorized) {
        if (!authorized) {
            flight.cancel();
            airborne = previousThrust = false;
            return;
        }
        const bool ignition = acceptsThrust && !previousThrust;
        previousThrust = acceptsThrust;
        if (ignition) {
            flight.ignite();
            airborne = !onGround;
        }
        if (flight.phase != powered && flight.phase != coast) return;
        if (!onGround) airborne = true;
        if (onGround && airborne)
            flight.phase = landed;
        else if (!acceptsThrust)
            flight.phase = onGround ? canceled : coast;
    }
};
} // namespace hunterav162
