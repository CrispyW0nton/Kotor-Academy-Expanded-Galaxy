// FP01 independent Force mailbox, v1. No changes to movement/equipment/pose ABI.
#pragma once
#include "kja_protocol.h"
#include "kja_force_map_FP02_v001.h"
#include <stddef.h>
#include <string.h>
#include <initializer_list>
#define KJA_FORCE_NAME "Local\\EGTEST01_v002.KotorJABridge.Force.FP02.v2"
#define KJA_FORCE_MAGIC 0x32305046u
#define KJA_FORCE_VERSION 2u
#define KJA_FORCE_EVENTS 128u
#define KJA_FORCE_KNOWN_WORDS 16u
namespace kja_force {
enum Flags { Enabled = 1, NativeValidated = 2, CostCommitted = 4 };
enum Command { None, Begin, Cancel };
enum EventKind { Started = 1, Target, Finished, Rejected };
enum Result {
    Ok = 0,
    Inactive,
    UnknownSpell,
    NotKnown,
    Armor,
    NotCommitted,
    BadRequest,
    Busy,
    NativeRefused,
    Overflow
};
struct Request {
    volatile uint32_t seq;
    uint32_t frame;
    uint64_t qpc;
    uint32_t flags, epoch, actor, actor_generation, command_seq, command, spell;
    uint32_t known[KJA_FORCE_KNOWN_WORDS];
    uint32_t item_mask;
    int32_t fp_before, fp_cost;
    uint32_t duration_ms, event_ack;
    // Guardian Force Jump feat rank, read by K2; disabled legacy rows don't grant it.
    uint32_t jump_rank;
};
struct Event {
    uint32_t sequence, epoch, cast, spell, kind, result, actor, target, target_generation;
    int32_t ja_power;
    uint32_t ja_rank, ja_time;
    kja_vec3 feet, velocity;
};
struct Motion {
    uint32_t object_id, generation, epoch, cast, lease_ms;
    kja_vec3 feet, velocity;
};
struct Response {
    volatile uint32_t seq;
    uint32_t frame;
    uint64_t qpc;
    uint32_t epoch, ack_command, last_event, overflow, active_spell, active_cast;
    uint32_t native_starts, native_targets, active_bits, force_pool;
    uint32_t ranks[15];
    uint32_t motion_count;
    Motion motions[KJA_MAX_ENTITIES];
    Event events[KJA_FORCE_EVENTS];
};
struct Shared {
    uint32_t magic, version, size, reserved[13];
    Request k2;
    Response ja;
};
inline bool known(const Request& r, uint32_t id) {
    return id < KJA_FORCE_KNOWN_WORDS * 32 && (r.known[id / 32] & (1u << (id % 32)));
}
// Acquisition, not affordability, gates native saber throw. The native loadout and WP_SaberLaunch still enforce
// saber-in-hand/throwability.
inline uint32_t throw_rank(const Request& r) {
    for (uint32_t id : {4u, 49u}) {
        const Spell* s = lookup(id);
        if (known(r, id) && s && !s->disabled && !(r.item_mask & s->forbid_mask) &&
            (r.item_mask & s->require_mask) == s->require_mask)
            return id == 4 ? 3u : 1u;
    }
    return 0;
}
inline bool native_body(uint32_t id) {
    return id == 9 || id == 50;
}
inline Result validate(const Request& r) {
    if (!(r.flags & Enabled)) return Inactive;
    const Spell* s = lookup(r.spell);
    if (!s || s->disabled || s->route == Excluded || s->route == Passive) return UnknownSpell;
    if (!known(r, r.spell)) return NotKnown;
    if ((r.item_mask & s->forbid_mask) || ((r.item_mask & s->require_mask) != s->require_mask)) return Armor;
    if ((r.flags & (NativeValidated | CostCommitted)) != (NativeValidated | CostCommitted)) return NotCommitted;
    if (!r.epoch || !r.actor_generation || !r.command_seq || r.fp_cost < 0 || r.fp_before < r.fp_cost ||
        !r.duration_ms || r.duration_ms > 60000 || r.jump_rank > 3)
        return BadRequest;
    return Ok;
}
inline void ranks(const Request& r, uint32_t (&out)[15]) {
    memset(out, 0, sizeof(out));
    for (uint32_t i = 0; i < spell_count; ++i) {
        const Spell& s = spells[i];
        if (s.disabled || s.route < Push || !known(r, i) || (r.item_mask & s.forbid_mask) ||
            (r.item_mask & s.require_mask) != s.require_mask)
            continue;
        if (s.rank > out[s.route]) out[s.route] = s.rank;
    }
    out[Jump] = r.jump_rank <= 3 ? r.jump_rank : 0;
}
// Consumer must stop/reconcile on a ring gap; never apply a plausible later event after a loss.
inline bool event_at(const Response& r, uint32_t wanted, Event& out) {
    if (!wanted || wanted > r.last_event || r.last_event - wanted >= KJA_FORCE_EVENTS) return false;
    out = r.events[(wanted - 1) % KJA_FORCE_EVENTS];
    return out.sequence == wanted;
}
static_assert(sizeof(Event) == 72, "FP01 event ABI");
static_assert(sizeof(Motion) == 44, "FP01 motion ABI");
static_assert(offsetof(Shared, k2) == 64, "FP01 header ABI");
} // namespace kja_force
