#pragma once
#include "../../protocol/kja_baton_BATON01_runtime_v001.h"
namespace kja_baton {
// Proposed BASH01 transaction boundary, exercised OFFLINE ONLY. No native callback is implemented here. In particular,
// begin never grants ownership.
struct BashIdentity {
    uint32_t actor = KJA_ITEM_NONE, area = KJA_ITEM_NONE, target = KJA_ITEM_NONE;
    uint32_t equipment = 0, owner_epoch = 0;
};
inline bool same(const BashIdentity& a, const BashIdentity& b) {
    return a.actor == b.actor && a.area == b.area && a.target == b.target && a.equipment == b.equipment &&
           a.owner_epoch == b.owner_epoch;
}
enum class BashPhase { Idle, Prepared, Dispatched, Returning, Quarantined };
struct BashTransaction {
    BashPhase phase = BashPhase::Idle;
    BashIdentity identity{};
    uint32_t token = 0;
    bool release_required = false;
    bool begin(const BashIdentity& now, bool edge, bool native_qualified) {
        if (phase != BashPhase::Idle || release_required || !edge || !native_qualified || now.actor == KJA_ITEM_NONE ||
            now.area == KJA_ITEM_NONE || now.target == KJA_ITEM_NONE || now.target == now.actor || !now.equipment ||
            !now.owner_epoch)
            return false;
        identity = now;
        if (++token == 0) ++token;
        phase = BashPhase::Prepared;
        release_required = true;
        return true;
    }
    // Commit BEFORE invoking the qualified native callback. An exception after this point is ambiguous, never
    // permission to retry or play vanilla again.
    bool commit(const BashIdentity& now) {
        if (phase != BashPhase::Prepared) return false;
        if (!same(identity, now)) {
            phase = BashPhase::Returning;
            return false;
        }
        phase = BashPhase::Dispatched;
        return true;
    }
    void poll(const BashIdentity& now, bool completed, bool cancelled, bool fault) {
        if (phase == BashPhase::Idle) return;
        if (fault) {
            phase = BashPhase::Quarantined;
            return;
        }
        if (phase != BashPhase::Quarantined && (!same(identity, now) || completed || cancelled))
            phase = BashPhase::Returning;
    }
    bool returned(bool ownership_ack, bool button_up) {
        if (phase != BashPhase::Returning || !ownership_ack || !button_up) return false;
        phase = BashPhase::Idle;
        release_required = false;
        identity = {};
        return true;
    }
};
}
