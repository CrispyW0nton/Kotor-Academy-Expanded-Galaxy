//  DISM13L, GPL-2.0-only. Extends only authenticated party-source eligibility.
//  Every original epoch, timestamp, receipt, attribution, consumed and ring check remains.
#pragma once
#include "../../protocol/kja_dismember_DISM01_v001.h"
namespace kja_dism13l {
inline bool saber(uint32_t w) {
    return w == KJA_W_SABER || w == KJA_W_STAFF || w == KJA_W_SHORT;
}
struct Gate : kja_dism::Gate {
    bool party[KJA_CB_EVENTS]{};
    void record(uint32_t session, const kja_cb_event& e, bool landed, bool alive, bool dead, uint32_t damager,
                uint64_t observed, uint64_t freq, bool authenticated_party = false) {
        kja_dism::Gate::record(session, e, landed, alive, dead, damager, observed, freq);
        party[e.sequence % KJA_CB_EVENTS] = authenticated_party && saber(e.weapon_class);
    }
    bool accept(uint32_t session, const kja_cut_event& c, const kja_cb_k2& host, uint64_t now, uint64_t freq,
                uint8_t* reason = nullptr, bool current_party = false) {
        using namespace kja_dism;
        if (c.attacker == host.player_id || !current_party || !party[c.hit_sequence % KJA_CB_EVENTS])
            return kja_dism::Gate::accept(session, c, host, now, freq, reason);
        auto no = [&](int why, int detail = 0) {
            sub = uint8_t(detail);
            if (reason) *reason = uint8_t(why);
            return false;
        };
        sub = 0;
        if (reason) *reason = WHY_OK;
        if (!(host.flags & KJA_CB_DISMEMBER_CAPABLE) || !(host.flags & KJA_CB_ENABLED))
            return no(WHY_HOST_CAPABILITY, (host.flags & KJA_CB_ENABLED) ? 1 : 2);
        if (host.combat_mode != KJA_COMBAT_ACTION) return no(WHY_HOST_MODE);
        if (host.host_epoch != c.host_epoch) return no(WHY_EPOCH);
        if (!kja_cb::fresh(host.qpc, now, freq)) return no(WHY_HOST_STALE);
        if (const uint8_t term = invalid_term(c, now, freq)) return no(WHY_INVALID, term);
        auto& r = hits[c.hit_sequence % KJA_CB_EVENTS];
        if (r.session != session || r.epoch != c.host_epoch || r.sequence != c.hit_sequence)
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
}
