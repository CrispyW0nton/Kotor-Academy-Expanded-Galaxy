#pragma once

struct gentity_s;
#include "../game/bg_public.h"
#include "jetstate241_owner_v001.h"

enum class KJA_JetpackHit { Pull, Saber, Grapple };

// A flight motor registers after its first powered step and supplies its stop callback.
bool KJA_JetpackPullKnown();
bool KJA_JetpackCanFly(const gentity_s* actor);
bool KJA_JetpackBegin(gentity_s* actor, void (*stopMotor)(gentity_s*));
void KJA_JetpackEnd(gentity_s* actor);
bool KJA_JetpackForceFall(gentity_s* target, gentity_s* player, KJA_JetpackHit cause);

bool KJA_JetpackBeforeMove(pmove_t* move);
void KJA_JetpackAfterMove(pmove_t* move);
