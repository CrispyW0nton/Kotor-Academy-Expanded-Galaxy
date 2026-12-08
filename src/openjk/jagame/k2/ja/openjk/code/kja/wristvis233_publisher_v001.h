//  GPL-2.0-only. Wrist publication bookkeeping shared with the detached fixture.
#pragma once
#include <array>
#include <cstddef>
#include <cstring>
#include "wristvis233_peer_v001.h"
#include "wristvis233_wire_v001.h"

namespace kja_wristvis233::peer {
constexpr std::size_t flight_quota = 8;
constexpr uint64_t freshness_ms = 115;

struct Stream {
    uint32_t epoch = 0, player = 0, area = 0;
    uint64_t session = 0;

    bool matches(const Stream& other) const {
        return epoch && epoch == other.epoch && player == other.player &&
               area == other.area && session == other.session;
    }
};

inline Stream stream(const kja_vfx_request& req, uint32_t ringEpoch, uint64_t session,
                     uint32_t player) {
    constexpr auto flags = KJA_VFX_ACTIVE | request_flag;
    if ((req.flags & flags) != flags || !req.epoch || req.epoch != ringEpoch ||
        !session || !player || req.player_id != player || !req.area_id) return {};
    return {req.epoch, player, req.area_id, session};
}

// The paid issuers give their live missile a count token and a distinct.
// static classname pointer. Neither native reflect nor Catch rewrites them.
struct Incarnation {
    int entity = -1;
    uint32_t token = 0;
    const char* marker = nullptr;

    bool operator==(const Incarnation& other) const {
        return marker && entity == other.entity && token == other.token && marker == other.marker;
    }
};

inline bool changed(kja_vec3 before, kja_vec3 after) {
    return before.x != after.x || before.y != after.y || before.z != after.z;
}

template<std::size_t Entities>
class Publisher {
    struct Flight {
        Incarnation missile{};
        Stream stream{};
        kja_vfx_event seed{};
        uint64_t stamp = 0;
        int lastMove = 0;
        kja_vec3 lastPosition{}, lastVelocity{};
        bool moved = false, impacted = false;

        bool live(const Stream& current, uint64_t now, uint64_t limit) const {
            return seed.projectile && !impacted && stream.matches(current) && now >= stamp &&
                   now - stamp <= limit;
        }
    };

    std::array<Incarnation, Entities> seen{};
    std::array<Flight, flight_quota> flights{};

    bool indexed(const Incarnation& id) const {
        return id.marker && id.token && id.entity > 0 && std::size_t(id.entity) < Entities;
    }

    const Flight* find(const Incarnation& id) const {
        if (!indexed(id)) return nullptr;
        for (const auto& flight : flights)
            if (flight.missile == id) return &flight;
        return nullptr;
    }

    Flight* find(const Incarnation& id) {
        return const_cast<Flight*>(static_cast<const Publisher&>(*this).find(id));
    }

    template<class Emit>
    static void emitEnd(kja_vfx_event e, kja_vec3 position, Emit emit) {
        e.kind = KJA_VFX_END;
        e.position = position;
        e.velocity = {};
        if (valid(e)) emit(e);
    }

public:
    template<class Position, class Emit>
    void close(const Stream& current, uint64_t now, uint64_t limit, Position position, Emit emit) {
        for (auto& flight : flights) {
            const auto previous = flight;
            flight = {};
            kja_vec3 origin{};
            if (previous.live(current, now, limit) && position(previous.missile, origin))
                emitEnd(previous.seed, origin, emit);
        }
    }

    void observe(const Stream& current, uint64_t now, uint64_t limit) {
        for (auto& flight : flights)
            if (flight.seed.projectile && !flight.live(current, now, limit)) flight = {};
    }

    bool live(const Incarnation& id, const Stream& current, uint64_t now, uint64_t limit) const {
        const auto* flight = find(id);
        return flight && flight->live(current, now, limit);
    }

    bool impactPublished(const Incarnation& id) const {
        const auto* flight = find(id);
        return flight && flight->impacted;
    }

    template<class Emit>
    bool fire(const Incarnation& id, const Stream& current, const Launch& launch,
              kja_vec3 position, kja_vec3 velocity, uint64_t now, uint64_t limit,
              uint32_t& serial, Emit emit) {
        if (!indexed(id) || seen[id.entity] == id) return false;
        // A launch skipped at quota, or with the reader absent, cannot be retried
        // as a new FIRE when capacity or the reader comes back.
        if (auto* old = find(seen[id.entity])) *old = {};
        seen[id.entity] = id;
        if (!current.epoch || launch.player != current.player || launch.area != current.area)
            return false;

        observe(current, now, limit);
        for (auto& flight : flights) {
            if (flight.seed.projectile) continue;
            kja_vfx_event e{};
            e.kind = KJA_VFX_FIRE;
            e.projectile = serial + 1u;
            if (!e.projectile) ++e.projectile;
            e.owner = launch.actor;
            e.base_item = launch.generation;
            e.revision = launch.authority;
            e.item_id = launch.cue;
            e.weapon_class = KJA_W_UNKNOWN;
            e.flags = launch.left ? uint32_t(KJA_VFX_LEFT) : 0u;
            e.reserved2 = event_tag;
            e.position = position;
            e.velocity = velocity;
            if (!valid(e)) return false;
            serial = e.projectile;
            flight = {id, current, e, now};
            emit(e);
            return true;
        }
        return false;
    }

    template<class Emit>
    bool sample(const Incarnation& id, const Stream& current, uint32_t kind,
                kja_vec3 position, kja_vec3 velocity, kja_vec3 normal,
                int simTime, uint64_t now, uint64_t limit, Emit emit) {
        auto* flight = find(id);
        if (!flight || flight->impacted) return false;
        if (!flight->live(current, now, limit)) {
            *flight = {};
            return false;
        }
        if (kind == KJA_VFX_MOVE && flight->moved && flight->lastMove == simTime &&
            !changed(flight->lastPosition, position) && !changed(flight->lastVelocity, velocity)) return false;
        auto e = flight->seed;
        e.kind = kind;
        e.position = position;
        e.velocity = velocity;
        e.normal = normal;
        if (!valid(e)) return false;
        flight->stamp = now;
        if (kind == KJA_VFX_MOVE || kind == KJA_VFX_DEFLECT) {
            flight->lastMove = simTime;
            flight->lastPosition = position;
            flight->lastVelocity = velocity;
            flight->moved = true;
        }
        if (kind == KJA_VFX_IMPACT) flight->impacted = true;
        emit(e);
        return true;
    }

    template<class Emit>
    bool retire(const Incarnation& id, const Stream& current, kja_vec3 position,
                uint64_t now, uint64_t limit, Emit emit) {
        if (!indexed(id) || !(seen[id.entity] == id)) return false;
        seen[id.entity] = {};
        auto* flight = find(id);
        if (!flight) return true;
        const auto previous = *flight;
        *flight = {};
        if (!previous.live(current, now, limit)) return true;
        emitEnd(previous.seed, position, emit);
        return true;
    }
};
}
