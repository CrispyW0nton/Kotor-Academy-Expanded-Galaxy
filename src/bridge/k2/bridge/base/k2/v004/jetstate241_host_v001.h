// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "jetstate241_policy_v001.h"
#include "kja_jetfall_ack_v001.h"

namespace jetstate241 {
// Invoke after the existing d20/effect owner confirms the target-specific
// effect. Contact is the original accepted impact QPC, never dispatch time.
// The peer checks its live area, epoch, target lease and takeoff QPC.
inline bool publishForce(kja_jetfall::HitChannel& channel, Hit hit, Resolution result,
                         std::uint32_t host, std::uint32_t area, std::uint32_t target,
                         std::uint32_t generation, std::uint64_t contact) {
    return force(hit) && confirms(hit,result) && host && target && generation && contact &&
        channel.accept(host,target,generation,area,contact,static_cast<std::uint32_t>(hit));
}

// Call after the existing current, seated, fresh Calo read. Ignore these
// bits for legacy or non-pack carriers. Grant/equip code still verifies
// native inventory and ownership at dispatch.
inline Draw equipRequest(std::uint32_t status, bool ownedPack) {
    if (!ownedPack || (status&attackLock)) return Draw::none;
    switch (status & (equipMelee|equipRanged)) {
        case equipMelee: return Draw::blade;
        case equipRanged: return Draw::guns;
        default: return Draw::none;
    }
}

inline bool canOfferThermal(std::uint32_t status, bool ownedPack) {
    return ownedPack && (status&thermalWindow) &&
        !(status&(attackLock|equipMelee|equipRanged));
}
}
