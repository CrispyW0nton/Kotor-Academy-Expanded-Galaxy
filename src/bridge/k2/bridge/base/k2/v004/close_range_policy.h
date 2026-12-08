#pragma once
#include <cmath>
#include <cstdint>
#include "jetstate241_host_v001.h"
#include "jetstate241_equip_v001.h"

struct kja_npc_grant;
namespace {
namespace kja_calo_host {
unsigned jetStatus(unsigned i, const kja_npc_grant& grant);
bool jetPowered(unsigned i, const kja_npc_grant& grant);
}
}

// Pure policy. No engine calls, pointers, resource creation or global state.
namespace kja_npcr {
enum class Mode : uint8_t { none, ranged, melee };
struct Key {
    uint32_t area = 0, actor = 0, generation = 0, host = 0;
    bool operator==(const Key& r) const {
        return area == r.area && actor == r.actor && generation == r.generation && host == r.host;
    }
};
struct Config {
    float enter_m = 4.f, leave_m = 7.f, vertical_m = 2.5f;
    uint64_t dwell_ms = 800, request_ms = 3000, retry_ms = 2500;
    bool valid() const {
        return std::isfinite(enter_m) && std::isfinite(leave_m) && std::isfinite(vertical_m) && enter_m >= 1.f &&
               leave_m > enter_m + .5f && leave_m <= 20.f && vertical_m > 0 && vertical_m <= 5.f && dwell_ms >= 250 &&
               dwell_ms <= 5000 && request_ms >= 500 && request_ms <= 10000 && retry_ms >= 500 && retry_ms <= 10000;
    }
};
struct Hands {
    uint32_t right = 0, left = 0;
    bool operator==(const Hands& other) const { return right == other.right && left == other.left; }
};
struct In {
    Key key{};
    uint64_t now = 0;
    Mode actual = Mode::none;
    float distance_m = 0, height_m = 0;
    bool qualified = false, held = false, committed_melee = false;
    Hands wielded{};
    bool jetDirected = false;
    Mode jetOrder = Mode::none;
    uint32_t own_gun = 0; // A gun the blade-holding actor carries in its own inventory (0 = none)
};
struct State {
    Key key{};
    bool initialized = false;
    Mode actual = Mode::none, pending = Mode::none;
    uint64_t changed_at = 0, pending_at = 0, retry_at = 0, last_at = 0;
    uint32_t requests = 0, confirmed = 0, timeouts = 0;
    Hands original_guns{}, expected_hands{};
    uint32_t release_epoch = 0;
    uint32_t visit = 0, sidearm = 0;
    uintptr_t native_actor = 0;
    uint64_t rebind_at = 0;
    Hands melee_hands{};

    bool release_acked = false;
};
constexpr uint32_t drop_bit = 1u << 3;
inline bool droppable(uint32_t flags) {
    return (flags & drop_bit) != 0;
}
inline uint32_t without_drop(uint32_t flags) {
    return flags & ~drop_bit;
}
inline bool can_resume(const State& s, uintptr_t actor, uint32_t visit, Hands observed, bool melee, bool ranged) {
    if (!s.initialized || !s.original_guns.right || !actor || s.native_actor != actor || !visit || s.visit != visit)
        return false;
    if (s.pending == Mode::melee) return melee && observed == s.expected_hands;
    if (s.pending == Mode::ranged) return ranged && observed == s.expected_hands;
    return s.actual == Mode::melee && melee && observed == s.melee_hands;
}
inline Mode step(const Config& c, const In& in, State& s) {
    if (!c.valid() || !in.qualified || !std::isfinite(in.distance_m) || !std::isfinite(in.height_m) ||
        in.distance_m < 0)
        return Mode::none;
    // Only an observed ranged actor starts this behavior. A pre-existing melee enemy must never acquire a gun because
    // it happens to share a profile.
    if (!s.initialized || !(s.key == in.key) || in.now < s.last_at) {
        s = {};
        // A blade-holding enemy that carries its own gun starts too (KOTOR draws it beyond 3 m); that carried gun is
        // its original pair. Never a created or borrowed gun.
        if (in.actual != Mode::ranged && !(in.actual == Mode::melee && in.own_gun)) return Mode::none;
        s.initialized = true;
        s.key = in.key;
        s.actual = in.actual;
        if (in.actual == Mode::melee) {
            s.original_guns = {in.own_gun, 0};
            s.melee_hands = in.wielded;
        }
        s.changed_at = s.last_at = in.now;
    }
    if (in.held) return Mode::none;
    s.last_at = in.now;
    if (s.pending != Mode::none) {
        if (in.actual == s.pending && (!s.expected_hands.right || s.expected_hands == in.wielded)) {
            s.actual = in.actual;
            s.pending = Mode::none;
            s.changed_at = in.now;
            ++s.confirmed;
            if (s.expected_hands.right && in.actual == Mode::ranged) {
                s.original_guns = {};
                s.melee_hands = {};
                s.sidearm = 0;
            } else if (s.expected_hands.right && in.actual == Mode::melee)
                s.melee_hands = in.wielded;
            s.expected_hands = {};
            s.release_epoch = 0;
            s.release_acked = false;
        } else if (in.now - s.pending_at >= c.request_ms) {
            s.pending = Mode::none;
            s.expected_hands = {};
            s.retry_at = in.now + c.retry_ms;
            ++s.timeouts;
        } else
            return Mode::none;
    }
    if (in.actual != s.actual) {
        // Inventory changed outside this request. Stop managing the actor.
        s = {};
        return Mode::none;
    }
    if (in.actual == Mode::none || in.now < s.retry_at || in.now - s.changed_at < c.dwell_ms ||
        (!in.jetDirected && std::fabs(in.height_m) > c.vertical_m) || in.committed_melee)
        return Mode::none;
    Mode want = Mode::none;
    if (in.jetDirected) {
        if (in.jetOrder != in.actual) want = in.jetOrder;
    } else {
        if (in.actual == Mode::ranged && in.distance_m <= c.enter_m) want = Mode::melee;
        if (in.actual == Mode::melee && in.distance_m >= c.leave_m) want = Mode::ranged;
    }
    if (want != Mode::none) {
        s.pending = want;
        s.pending_at = in.now;
        ++s.requests;
    }
    return want;
}
}
