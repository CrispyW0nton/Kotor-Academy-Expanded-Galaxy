//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "jetstate241_policy_v001.h"

struct gentity_s;

namespace jetstate241 {
enum class Offer { stun, thermal };
enum class Retirement { none, refunded, paidRetired, released, unpaidRetired };
using Retire = Retirement (*)(gentity_s*, const Cancel&);
// Return true only after reserving the real technique on this owner's feature.
using OfferAttack = bool (*)(gentity_s*, gentity_s*, Offer);
}

// Invoke from the effect owner's accepted game-thread outcome. The host
// publication adapter is for outcomes resolved on the KOTOR game thread.
bool KJA_JetstateResolvedForce(gentity_s* target,gentity_s* source,jetstate241::Hit,
                               jetstate241::Resolution);
bool KJA_JetstateAttackLocked(const gentity_s*);
bool KJA_JetstateWristWindow(const gentity_s*);
jetstate241::Retirement KJA_JetstateRetireGrenade(gentity_s*, const jetstate241::Cancel&);
bool KJA_JetstateResolvedStun(gentity_s* source,gentity_s* target,std::uint32_t cue,
                              jetstate241::Resolution);
void KJA_JetstateRegisterAttackOwner(jetstate241::AttackOwner, jetstate241::Retire,
                                      jetstate241::OfferAttack);
