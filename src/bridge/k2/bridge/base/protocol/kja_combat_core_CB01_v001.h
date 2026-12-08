#pragma once
#include "kja_combat_CB01_v001.h"
#include <cmath>
#include <cstring>
namespace kja_cb {
inline bool fresh(uint64_t qpc, uint64_t now, uint64_t freq) {
    return qpc && freq && qpc <= now && now - qpc <= freq * KJA_STALE_MS / 1000;
}
inline bool finite(kja_vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
inline bool valid(const kja_cb_entity& e) {
    return e.object_id != KJA_ITEM_NONE && e.generation && (e.flags & KJA_CB_ALIVE) && e.hp > 0 && finite(e.feet) &&
           std::isfinite(e.yaw) && std::isfinite(e.radius) && e.radius >= .1f && e.radius <= 5.f &&
           std::isfinite(e.height) && e.height >= .2f && e.height <= 12.f;
}
inline uint32_t kind(uint32_t w) {
    if (kja_blade_class(w)) return w <= KJA_W_SHORT ? KJA_CB_SABER : KJA_CB_MELEE;
    if (w == KJA_W_NONE) return KJA_CB_MELEE;
    if (w >= KJA_W_PISTOL && w <= KJA_W_HEAVY) return KJA_CB_BLASTER;
    return 0; // Grenade/Force retain their own dispatch contracts.
}
// Unsigned differences intentionally support sequence wrap. Ring never overwrites unacknowledged records: backpressure
// drops NEW contacts, with an explicit counter.
inline bool push(kja_cb_ja& out, const kja_cb_k2& peer, kja_cb_event e) {
    const uint32_t ack = peer.ack_session == out.producer_session ? peer.ack_sequence : 0;
    if (uint32_t(out.head - ack) >= KJA_CB_EVENTS) {
        ++out.dropped;
        return false;
    }
    e.sequence = out.head + 1;
    out.events[(e.sequence - 1) % KJA_CB_EVENTS] = e;
    out.head = e.sequence;
    return true;
}
struct Cursor {
    uint32_t session = 0, sequence = 0;
    bool next(const kja_cb_ja& in, kja_cb_event& e) {
        if (!in.producer_session) return false;
        if (session != in.producer_session) {
            session = in.producer_session;
            sequence = 0;
        }
        const uint32_t n = in.head - sequence;
        if (!n) return false;
        if (n > KJA_CB_EVENTS) {
            sequence = in.head;
            return false;
        } // corrupted/foreign producer: discard
        e = in.events[sequence % KJA_CB_EVENTS];
        if (e.sequence != sequence + 1) {
            sequence = in.head;
            return false;
        }
        ++sequence; // advance BEFORE native code; never retry an ambiguous SEH fault
        return true;
    }
};
struct DamageRequest {
    uint32_t attacker, target, item_id, hand, critical_hint, kind, location;
    kja_vec3 point;
    uint32_t target_flags, target_weapon;
    uint32_t ranged_family = 0, source = KJA_ITEM_NONE; // BLASTER01 local-only native context
};
inline bool request(const kja_cb_event& e, const kja_cb_k2& host, const kja_loadout& gear, uint64_t now, uint64_t freq,
                    DamageRequest& out) {
    if (!(host.flags & KJA_CB_ENABLED) || host.combat_mode != KJA_COMBAT_ACTION || !fresh(host.qpc, now, freq) ||
        !fresh(e.qpc, now, freq) || e.host_epoch != host.host_epoch || !kja_valid_loadout(&gear) ||
        e.attacker != host.player_id || gear.player_id != e.attacker || e.target == e.attacker || e.hand > 1 ||
        e.location > KJA_CB_LEG || e.critical_hint > 1 || e.result != KJA_CB_LANDED || !finite(e.point) ||
        e.loadout_revision != gear.revision)
        return false;
    const kja_equipped_weapon& w = e.hand ? gear.left : gear.right;
    if (e.weapon_class != w.weapon_class || e.item_id != w.object_id || !kind(w.weapon_class) ||
        e.kind != kind(w.weapon_class))
        return false;
    if (host.entity_count > KJA_CB_ENTITIES) return false;
    for (uint32_t i = 0; i < host.entity_count; ++i) {
        const auto& t = host.entities[i];
        if (t.object_id == e.target && t.generation == e.target_generation && valid(t)) {
            out = {e.attacker, e.target,   e.item_id, e.hand,  e.critical_hint,
                   e.kind,     e.location, e.point,   t.flags, t.weapon_class};
            return true;
        }
    }
    return false;
}
// Format native EffectDamage from K2's ALREADY MITIGATED attack data. Parameter 19=1 is essential: ApplyEffect's
// handler otherwise reduces the same hit twice.
struct DamageEffect {
    int32_t ints[22];
};
inline bool format_damage(const int16_t types[15], int total, DamageEffect& out) {
    if (total < 0 || total > 32767) return false;
    out = {};
    for (int i = 0; i < 15; ++i) {
        if (types[i] < -1) return false;
        out.ints[i] = types[i];
    }
    out.ints[14] = total;
    out.ints[16] = 0;
    out.ints[19] = 1;
    out.ints[20] = 0; // allow K2 damage shields (006e3650)
    out.ints[21] = 0; // script/effect reactions; no delayed combat-round record
    return true;
}
}
