#pragma once
#include "wristvis233_wire_v001.h"
#include <array>

namespace kja_wristvis233 {
constexpr uint64_t flight_ms = 115;
constexpr uint64_t trail_ms = 400;
constexpr uint64_t muzzle_ms = 110;
constexpr uint64_t impact_ms = 1550;
constexpr size_t max_rockets = 8;
constexpr size_t max_bursts = 16;
constexpr size_t trail_samples = 24;

struct Key {
    uint32_t projectile = 0, actor = 0, generation = 0, lease = 0, cue = 0, hand = 0;

    bool operator==(const Key& k) const {
        return projectile == k.projectile && actor == k.actor && generation == k.generation && lease == k.lease &&
               cue == k.cue && hand == k.hand;
    }
};

inline Key key(const kja_vfx_event& e) {
    return {e.projectile, e.owner, e.base_item, e.revision, e.item_id, e.flags};
}

inline bool newer(uint32_t a, uint32_t b) {
    const uint32_t distance = a - b;
    return distance && distance < 0x80000000u;
}

struct Sample {
    kja_vec3 position{}, velocity{};
    uint64_t stamp = 0;
};

inline bool moving(kja_vec3 motion) {
    constexpr float threshold = .05f;
    return motion.x * motion.x + motion.y * motion.y + motion.z * motion.z > threshold * threshold;
}

struct Flight {
    Key id{};
    std::array<Sample, trail_samples> trail{};
    uint32_t sequence = 0, sim_ms = 0, moving_sim_ms = 0;
    kja_vec3 moving_velocity{};
    size_t head = 0, count = 0;
    bool drawn = false;

    const Sample& recent(size_t age = 0) const { return trail[(head + trail.size() - age) % trail.size()]; }

    bool moving_now() const { return count && moving(recent().velocity); }

    void sample(const kja_vfx_event& e, uint64_t stamp) {
        const bool moved = moving(e.velocity);
        if (count && moved != moving_now()) count = 0;
        if (moved) {
            moving_velocity = e.velocity;
            moving_sim_ms = e.sim_ms;
        }
        if (count) head = (head + 1) % trail.size();
        trail[head] = {e.position, e.velocity, stamp};
        if (count < trail.size()) ++count;
        sequence = e.sequence;
        sim_ms = e.sim_ms;
    }
};

struct Burst {
    Key id{};
    kja_vec3 position{}, direction{};
    uint64_t born = 0;
    uint32_t kind = 0;
    bool drawn = false;
};

struct Tracks {
    std::array<Flight, max_rockets> flights{};
    std::array<Burst, max_bursts> bursts{};
    uint32_t last_fire = 0;

    void reset(bool stream_changed) {
        flights = {};
        bursts = {};
        if (stream_changed) last_fire = 0;
    }

    void expire(uint64_t now) {
        for (auto& flight : flights)
            if (flight.count && now - flight.recent().stamp > flight_ms) flight = {};
        for (auto& b : bursts)
            if (b.kind && now - b.born > (b.kind == KJA_VFX_FIRE ? muzzle_ms : impact_ms)) b = {};
    }

    Flight* find(const Key& id) {
        for (auto& flight : flights)
            if (flight.count && flight.id == id) return &flight;
        return nullptr;
    }

    void burst(const kja_vfx_event& e, uint64_t stamp) {
        auto* slot = &bursts.front();
        for (auto& b : bursts) {
            if (!b.kind) {
                slot = &b;
                break;
            }
            if (b.born < slot->born) slot = &b;
        }
        *slot = {key(e), e.position, e.kind == KJA_VFX_FIRE ? e.velocity : e.normal, stamp, e.kind};
    }

    bool accept(const kja_vfx_event& e, uint64_t stamp, uint64_t now) {
        if (!::kja_wristvis233::valid(e) || stamp > now || now - stamp > flight_ms) return false;
        expire(now);
        const auto id = key(e);
        if (e.kind == KJA_VFX_FIRE) {
            if (last_fire && !newer(id.projectile, last_fire)) return false;
            last_fire = id.projectile;
            for (auto& flight : flights) {
                if (flight.count) continue;
                flight.id = id;
                flight.sample(e, stamp);
                burst(e, stamp);
                return true;
            }
            return false;
        }
        auto* flight = find(id);
        if (!flight || !newer(e.sequence, flight->sequence) ||
            (e.sim_ms != flight->sim_ms && !newer(e.sim_ms, flight->sim_ms)) || stamp < flight->recent().stamp)
            return false;
        if (e.kind == KJA_VFX_END || e.kind == KJA_VFX_IMPACT) {
            *flight = {};
            if (e.kind == KJA_VFX_IMPACT) burst(e, stamp);
            return true;
        }
        // The reflect sample changes the frame of the next trail segment. Retain the same identity and never connect
        // across the turn.
        if (e.kind == KJA_VFX_DEFLECT) flight->count = 0;
        flight->sample(e, stamp);
        return true;
    }
};
}
