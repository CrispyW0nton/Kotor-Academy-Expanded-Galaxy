//  SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <cstdint>

struct gentity_s;
enum class KJA_JetControl { Grip, Slam, Push, Pull };
bool KJA_JetstateBeginControl(gentity_s* target, gentity_s* caster,
                             KJA_JetControl owner, std::uint64_t token);
void KJA_JetstateKeepControl(gentity_s* target, KJA_JetControl owner, std::uint64_t token);
void KJA_JetstateEndControl(gentity_s* target, KJA_JetControl owner,
                           std::uint64_t token, bool ownerLanded);
