#pragma once
#include "kja_combat_core_CB01_v001.h"
namespace kja_cb {
// Value-only native output: all retail reads, including HP, remain under SEH.
struct NativeVerdict {
    bool rolled = false;
    uint8_t result = 0, natural = 0;
    int8_t bonus = 0;
    uint8_t defense = 0, flags = 0;
    int16_t damage = 0, target_hp = 0;
};
inline kja_cb_verdict build_verdict(const kja_cb_event& e, uint32_t epoch, uint32_t session, bool valid, bool native,
                                    bool latched, bool fault, bool dispatched, int outcome, const NativeVerdict& d,
                                    uint64_t clock) {
    kja_cb_verdict v{};
    v.host_epoch = epoch;
    v.producer_session = session;
    v.event_sequence = e.sequence;
    v.attack_token = e.attack_token;
    v.attacker = e.attacker;
    v.target = e.target;
    v.target_generation = e.target_generation;
    v.hand = uint8_t(e.hand);
    v.qpc = clock;
    // Fault wins over a partially completed roll/effect, never reports stale success.
    v.status = uint16_t(fault                                    ? KJA_CB_VS_FAULT
                        : !valid                                 ? KJA_CB_VS_REJECTED
                        : latched                                ? KJA_CB_VS_FAULT
                        : !native                                ? KJA_CB_VS_DRY
                        : dispatched && outcome >= 0 && d.rolled ? KJA_CB_VS_ROLLED
                                                                 : KJA_CB_VS_NATIVE_REJECT);
    if (v.status == KJA_CB_VS_ROLLED) {
        v.result = d.result;
        v.natural = d.natural;
        v.bonus = d.bonus;
        v.defense = d.defense;
        v.flags = d.flags;
        v.target_hp = d.target_hp;
        v.damage = d.result >= 1 && d.result <= 3 ? d.damage : 0;
    }
    return v;
}
inline void push_verdict(kja_cb_k2& k, kja_cb_verdict v) {
    v.ordinal = ++k.verdict_head;
    k.verdicts[(v.ordinal - 1) % KJA_CB_VERDICTS] = v;
}
struct VerdictCursor {
    uint32_t epoch = 0, seen = 0, lost = 0;
    // Returns true when pending contacts must be invalidated. A backwards head within one epoch is a
    // restart/corruption, not billions of lost verdicts.
    bool sync(const kja_cb_k2& k) {
        if (epoch != k.host_epoch) {
            epoch = k.host_epoch;
            seen = k.verdict_head;
            lost = 0;
            return true;
        }
        const uint32_t n = k.verdict_head - seen;
        if (n >= 0x80000000u) {
            seen = k.verdict_head;
            return true;
        }
        if (n > KJA_CB_VERDICTS) {
            lost += n - KJA_CB_VERDICTS;
            seen = k.verdict_head - KJA_CB_VERDICTS;
        }
        return false;
    }
    bool next(const kja_cb_k2& k, uint32_t session, kja_cb_verdict& v) {
        while (seen != k.verdict_head) {
            v = k.verdicts[seen % KJA_CB_VERDICTS];
            ++seen;
            if (v.ordinal == seen && v.host_epoch == epoch && v.producer_session == session &&
                !(v.flags & KJA_CB_VF_INCOMING))
                return true;
        }
        return false;
    }
};
struct PendingKey {
    bool valid = false;
    uint32_t sequence = 0, epoch = 0, session = 0, token = 0, attacker = 0, target = 0, generation = 0, hand = 0;
};
inline PendingKey pending_key(const kja_cb_event& e, uint32_t sequence, uint32_t session) {
    return {true, sequence, e.host_epoch, session, e.attack_token, e.attacker, e.target, e.target_generation, e.hand};
}
inline bool take_pending(PendingKey& key, const kja_cb_verdict& v) {
    if (!key.valid || key.sequence != v.event_sequence || key.epoch != v.host_epoch ||
        key.session != v.producer_session || key.token != v.attack_token || key.attacker != v.attacker ||
        key.target != v.target || key.generation != v.target_generation || key.hand != v.hand)
        return false;
    key.valid = false;
    return true;
}
}
