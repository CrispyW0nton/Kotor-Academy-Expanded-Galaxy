#pragma once
#include "fp_rifle_motion_FPRIFLE01_v001.h"
#include "../../protocol/kja_vfx_VFX01_v002.h"
namespace kja_fpauthored {
struct Shot {
    uint64_t serial = 0;
    unsigned hand = 0;
};
enum class FireRefusal : unsigned { none, event, loadout, epoch, actor, revision, item, base, weapon_class };
struct FireMatch {
    unsigned hand = 0;
    FireRefusal refusal = FireRefusal::event;
    bool ok() const { return refusal == FireRefusal::none; }
};
// Same accepted event contract for animation and muzzle presentation. This neither admits a model nor replaces VFX's
// producer/session/freshness checks.
inline FireMatch match_fire(const kja_vfx_event& e, const kja_loadout& gear, uint32_t epoch) {
    const unsigned hand = (e.flags & KJA_VFX_LEFT) ? 1u : 0u;
    auto refuse = [&](FireRefusal r) { return FireMatch{hand, r}; };
    if (e.kind != KJA_VFX_FIRE || !kja_vfx_valid(&e) || e.weapon_class < KJA_W_PISTOL || e.weapon_class > KJA_W_HEAVY)
        return refuse(FireRefusal::event);
    if (!kja_valid_loadout(&gear) || !gear.player_id || gear.player_id == KJA_ITEM_NONE || !gear.revision)
        return refuse(FireRefusal::loadout);
    if (!epoch || e.epoch != epoch) return refuse(FireRefusal::epoch);
    if (e.owner != gear.player_id) return refuse(FireRefusal::actor);
    if (e.revision != gear.revision) return refuse(FireRefusal::revision);
    const auto& item = hand ? gear.left : gear.right;
    if (!item.object_id || item.object_id == KJA_ITEM_NONE || e.item_id != item.object_id ||
        (hand && item.object_id == gear.right.object_id))
        return refuse(FireRefusal::item);
    if (e.base_item != item.base_item) return refuse(FireRefusal::base);
    if (e.weapon_class != item.weapon_class) return refuse(FireRefusal::weapon_class);
    return {hand, FireRefusal::none};
}

// One coherent accepted-event sequence across BOTH hands. The most recent accepted shot before a pose evaluation wins
// visually; never queue old recoil.
template <class Snapshot> class HandShotLatch : public kja_fprifle::ShotLatch<Snapshot> {
    using Base = kja_fprifle::ShotLatch<Snapshot>;
    unsigned hand_ = 0;

public:
    void clear() {
        Base::clear();
        hand_ = 0;
    }
    bool submit(const Snapshot& s, uint64_t session, uint32_t epoch, uint32_t sequence, uint64_t now, unsigned hand) {
        if (hand > 1 || (!s.hands[hand].id || s.hands[hand].id == 0x7f000000u)) {
            ++this->rejected;
            return false;
        }
        if (!Base::submit(s, session, epoch, sequence, now)) return false;
        hand_ = hand;
        return true;
    }
    Shot take(const Snapshot& s, uint64_t session, uint32_t epoch, bool visible, bool paused, Shot previous,
              uint64_t now) {
        const auto n = Base::take(s, session, epoch, visible, paused, previous.serial, now);
        return n != previous.serial ? Shot{n, hand_} : previous;
    }
};
}
