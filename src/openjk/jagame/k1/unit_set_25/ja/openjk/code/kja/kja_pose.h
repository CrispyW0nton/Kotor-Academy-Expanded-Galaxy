// KJA pose publisher, GPL-2.0-only. Include after cg_local.h.
#pragma once
#include "kja_protocol.h"
void KJA_PoseOpen();
void KJA_PoseClose();
void KJA_PoseOwner(uint32_t owner);
void KJA_PoseBeginFrame();
void KJA_PosePlayerEntity(const centity_t* cent, const refEntity_t& entity);
void KJA_PublishPose(const kja_ja_block& view, float unitsPerMetre, bool owned);
void KJA_PublishNpcPoses(float unitsPerMetre, uint32_t frame, uint64_t qpc); // ENEMY01 v002: slots 1..7
