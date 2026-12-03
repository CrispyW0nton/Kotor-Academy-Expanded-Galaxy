#pragma once
// GRIP02 (c007 F5, 2026-10-06): versioned API of kja_grip_GRIP01_v002.h. The GRIP01 declarations are unchanged, so callers
// that still include kja_grip_GRIP01_v002.h (kja_npc_ENEMY01_v002.cpp) link against kja_grip_GRIP02_v001.cpp unchanged.
#include "../../../../protocol/kja_grip_GRIP02_v001.h"
struct gentity_s;typedef struct gentity_s gentity_t;
namespace kja_stun_body {struct State;}
struct KJA_GripNpcSample {bool usable,copied;uint32_t combatEpoch,controlledPlayer;};
void KJA_GripFrame(const kja_k2_block&,const kja_npc_k2&,KJA_GripNpcSample);
bool KJA_GripBody(int,gentity_t*,const kja_npc_grant&,kja_stun_body::State&);
void KJA_GripForget(int);
bool KJA_GripGesture();         // a GRIP hold is in the Holding phase (F held, effect applied, no boundary)
uint32_t KJA_GripWoundRow();    // keyed, currently held Wound for caster presentation, 0xfff when absent
bool KJA_GripKilled(gentity_t*);
void KJA_GripClose();
void KJA_GripNpcGesture(gentity_t*);
// GRIP02 additions for the cast gesture (kja_cast_gesture_GRIP02_v001.h).
bool KJA_GripJkaSlot(int); // FORCEJKA marked victim episode, including its gravity landing
bool KJA_GripJkaAirborne(int);
bool KJA_GripFHeld();           // valid GRIP02 link && K2 reports the F (cast) key held
bool KJA_GripLinkValid();       // fresh GRIP02 mapping for this player/area/epoch
uint32_t KJA_GripBoundary();    // current kja_grip::Reason boundary (None when free)
