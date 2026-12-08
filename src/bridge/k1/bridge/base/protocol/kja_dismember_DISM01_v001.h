//  DISM01: additive CB01 v3 ring variant. Existing 80-byte records/layout unchanged.
//  GPL-2.0-only (OpenJK integration). K2 advertises bit 4 only when opted in.
#pragma once
#include "kja_combat_core_CB01_v001.h"
#include <cstddef>
enum { KJA_CB_DISMEMBER = 4, KJA_CB_DISMEMBER_CAPABLE = 4 };
enum kja_cut_limb {
    KJA_CUT_NONE,
    KJA_CUT_HEAD,
    KJA_CUT_LEFT_ARM,
    KJA_CUT_RIGHT_ARM,
    KJA_CUT_LEFT_LEG,
    KJA_CUT_RIGHT_LEG,
    KJA_CUT_WAIST
};
#pragma pack(push, 8)
struct kja_cut_event {
    uint32_t sequence, host_epoch, target_generation, attacker;
    uint32_t target, hit_sequence, limb, flags;
    uint32_t kind; // MUST coincide with kja_cb_event.kind; old peers reject safely.
    kja_vec3 normal, velocity, point;
    uint64_t qpc; // variant offset 72; never decode as ordinary hit timestamps.
};
#pragma pack(pop)
static_assert(sizeof(kja_cut_event) == sizeof(kja_cb_event), "cut ABI");
static_assert(offsetof(kja_cut_event, kind) == offsetof(kja_cb_event, kind), "ring discriminator");
namespace kja_dism {
inline kja_cb_event encode(const kja_cut_event& c) {
    kja_cb_event e;
    memcpy(&e, &c, sizeof(e));
    return e;
}
inline kja_cut_event decode(const kja_cb_event& e) {
    kja_cut_event c;
    memcpy(&c, &e, sizeof(c));
    return c;
}
// K2-local refusal names. 1-6 are Receipt::why (first failing record term); accept/add keep their bool results and only
// report a code through the optional trailing pointer.
enum Reason : uint8_t {
    WHY_OK = 0,
    WHY_NOT_LANDED = 1,
    WHY_NOT_ALIVE_BEFORE = 2,
    WHY_NOT_DEAD_AFTER = 3,
    WHY_DAMAGER = 4,
    WHY_WEAPON = 5,
    WHY_LATENCY = 6,
    WHY_HOST_CAPABILITY = 10,
    WHY_HOST_MODE = 11,
    WHY_EPOCH = 12,
    WHY_ATTACKER = 13,
    WHY_HOST_STALE = 14,
    WHY_INVALID = 15,
    WHY_NO_RECEIPT = 20,
    WHY_RECEIPT_MISMATCH = 21,
    WHY_CONSUMED = 22,
    WHY_FAULTED = 30,
    WHY_CORPSE_DUP = 31,
    WHY_CORPSE_FULL = 32
};
inline const char* reason_name(uint8_t r) {
    switch (r) {
        case WHY_OK: return "ok";
        case WHY_NOT_LANDED: return "not_landed";
        case WHY_NOT_ALIVE_BEFORE: return "not_alive_before";
        case WHY_NOT_DEAD_AFTER: return "not_dead_after";
        case WHY_DAMAGER: return "damager";
        case WHY_WEAPON: return "weapon";
        case WHY_LATENCY: return "latency";
        case WHY_HOST_CAPABILITY: return "host_capability";
        case WHY_HOST_MODE: return "host_mode";
        case WHY_EPOCH: return "epoch";
        case WHY_ATTACKER: return "attacker_not_player";
        case WHY_HOST_STALE: return "host_stale";
        case WHY_INVALID: return "invalid";
        case WHY_NO_RECEIPT: return "no_receipt";
        case WHY_RECEIPT_MISMATCH: return "receipt_mismatch";
        case WHY_CONSUMED: return "consumed";
        case WHY_FAULTED: return "faulted";
        case WHY_CORPSE_DUP: return "corpse_duplicate";
        case WHY_CORPSE_FULL: return "corpse_full";
        default: return "unknown";
    }
}
// First failing valid term (1 kind 2 flags 3 limb 4 adjacency 5 fresh 6 finite 7 normal 8 velocity), 0 = valid.
inline uint8_t invalid_term(const kja_cut_event& c, uint64_t now, uint64_t freq) {
    const float n = c.normal.x * c.normal.x + c.normal.y * c.normal.y + c.normal.z * c.normal.z;
    const float v = c.velocity.x * c.velocity.x + c.velocity.y * c.velocity.y + c.velocity.z * c.velocity.z;
    return uint8_t(c.kind != KJA_CB_DISMEMBER                             ? 1
                   : c.flags != 0                                         ? 2
                   : !(c.limb >= KJA_CUT_HEAD && c.limb <= KJA_CUT_WAIST) ? 3
                   : c.hit_sequence != uint32_t(c.sequence - 1) ? 4 // atomic adjacent hit/proposal reservation
                   : !kja_cb::fresh(c.qpc, now, freq)           ? 5
                   : !(kja_cb::finite(c.point) && kja_cb::finite(c.normal) && kja_cb::finite(c.velocity)) ? 6
                   : !(n > .98f && n < 1.02f)                                                             ? 7
                   : !(v <= 40000.f)                                                                      ? 8
                                                                                                          : 0);
}
inline bool valid(const kja_cut_event& c, uint64_t now, uint64_t freq) {
    return invalid_term(c, now, freq) == 0;
}
// Conservative attribution: only a synchronous alive->dead observation around the exact successful native dispatch
// qualifies. Delayed/script deaths are rejected. N=100 ms is a maximum call latency, not a permission to infer later
// causality.
struct Gate {
    struct Receipt {
        uint32_t session = 0, epoch = 0, sequence = 0, target = 0, generation = 0, attacker = 0;
        uint64_t qpc = 0;
        bool lethal = false, consumed = false;
        uint8_t why = 0;
        uint32_t damager = 0, lat_ms = 0;
    }; // Why lethal is false (Reason 1-6), observed damager, observe-qpc ms
    Receipt hits[KJA_CB_EVENTS]{};
    uint8_t sub = 0; // Detail of the last accept refusal (invalid_term / receipt field), 0 otherwise
    void record(uint32_t session, const kja_cb_event& e, bool native_landed, bool was_alive, bool is_dead,
                uint32_t last_damager, uint64_t observed, uint64_t freq) {
        auto& r = hits[e.sequence % KJA_CB_EVENTS];
        r = {session, e.host_epoch, e.sequence, e.target, e.target_generation, e.attacker, e.qpc, false, false};
        r.lethal = native_landed && was_alive && is_dead && last_damager == e.attacker &&
                   kja_blade_class(e.weapon_class) && observed >= e.qpc && freq && observed - e.qpc <= freq / 10;
        // Keep the first failing term; lethal itself is unchanged.
        const uint64_t ms = observed >= e.qpc && freq ? (observed - e.qpc) * 1000 / freq : 0xffffffffu;
        r.damager = last_damager;
        r.lat_ms = ms > 0xffffffffu ? 0xffffffffu : uint32_t(ms);
        r.why = uint8_t(r.lethal                           ? WHY_OK
                        : !native_landed                   ? WHY_NOT_LANDED
                        : !was_alive                       ? WHY_NOT_ALIVE_BEFORE
                        : !is_dead                         ? WHY_NOT_DEAD_AFTER
                        : last_damager != e.attacker       ? WHY_DAMAGER
                        : !kja_blade_class(e.weapon_class) ? WHY_WEAPON
                                                           : WHY_LATENCY);
    }
    // The receipt slot for this proposal's hit, or nullptr when the slot holds another hit (log only).
    const Receipt* receipt(uint32_t session, const kja_cut_event& c) const {
        const auto& r = hits[c.hit_sequence % KJA_CB_EVENTS];
        return r.session == session && r.epoch == c.host_epoch && r.sequence == c.hit_sequence ? &r : nullptr;
    }
    // Same checks and bool result as before; the optional reason names the first refusal.
    bool accept(uint32_t session, const kja_cut_event& c, const kja_cb_k2& host, uint64_t now, uint64_t freq,
                uint8_t* reason = nullptr) {
        auto no = [&](int why, int detail = 0) {
            sub = uint8_t(detail);
            if (reason) *reason = uint8_t(why);
            return false;
        };
        sub = 0;
        if (reason) *reason = WHY_OK;
        if (!(host.flags & KJA_CB_DISMEMBER_CAPABLE) || !(host.flags & KJA_CB_ENABLED))
            return no(WHY_HOST_CAPABILITY, (host.flags & KJA_CB_ENABLED) ? 1 : 2); // 1 not opted in, 2 combat disabled
        if (host.combat_mode != KJA_COMBAT_ACTION) return no(WHY_HOST_MODE);
        if (host.host_epoch != c.host_epoch) return no(WHY_EPOCH);
        if (host.player_id != c.attacker) return no(WHY_ATTACKER);
        if (!kja_cb::fresh(host.qpc, now, freq)) return no(WHY_HOST_STALE);
        if (const uint8_t term = invalid_term(c, now, freq)) return no(WHY_INVALID, term);
        auto& r = hits[c.hit_sequence % KJA_CB_EVENTS];
        if (r.session != session || r.epoch != c.host_epoch ||
            r.sequence != c.hit_sequence) // hit never dispatched, or slot reused
            return no(WHY_NO_RECEIPT, r.session != session ? 1 : r.epoch != c.host_epoch ? 2 : 3);
        if (r.target != c.target || r.generation != c.target_generation || r.attacker != c.attacker || r.qpc != c.qpc)
            return no(WHY_RECEIPT_MISMATCH, r.target != c.target                  ? 1
                                            : r.generation != c.target_generation ? 2
                                            : r.attacker != c.attacker            ? 3
                                                                                  : 4);
        if (r.consumed) return no(WHY_CONSUMED);
        if (!r.lethal) return no(r.why ? r.why : WHY_NOT_LANDED);
        r.consumed = true;
        return true;
    }
};
// Pointer-free corpse ledger. Renderer integration must resolve ID+model identity each frame. No callback here can
// change HP/death or manufacture a native object.
struct Corpses {
    struct Entry {
        uint32_t session = 0, area = 0;
        kja_cut_event cut{};
    };
    Entry entries[64]{};
    uint32_t count = 0, area = KJA_ITEM_NONE;
    void enter(uint32_t a) {
        if (a != area) {
            count = 0;
            area = a;
        }
    }
    bool add(uint32_t session, uint32_t a, const kja_cut_event& c, uint8_t* reason = nullptr) { // Optional reason
        enter(a);
        for (uint32_t i = 0; i < count; ++i)
            if (entries[i].cut.target == c.target && entries[i].cut.target_generation == c.target_generation) {
                if (reason) *reason = WHY_CORPSE_DUP;
                return false;
            }
        if (count == 64) {
            if (reason) *reason = WHY_CORPSE_FULL;
            return false;
        }
        entries[count++] = {session, a, c};
        return true;
    }
};
}
