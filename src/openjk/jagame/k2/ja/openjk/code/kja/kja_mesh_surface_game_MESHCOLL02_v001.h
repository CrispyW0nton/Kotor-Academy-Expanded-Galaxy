#pragma once
#include <cstdint>
#include "../game/g_local.h"
//  GPL-2.0-only. SP game and cgame live in the same DLL; implementation in NPC185.
void KJA_MeshTrace(trace_t*,const vec3_t,const vec3_t,const vec3_t,const vec3_t,const int,const int,const EG2_Collision,const int);
void KJA_MeshPreMove(pmove_t*);
void KJA_MeshPostMove(pmove_t*);
void KJA_MeshRelease(const char*);
bool KJA_MeshShakeReady(uint32_t,uint32_t);
bool KJA_MeshStand(uint32_t,uint32_t,uint32_t,int);
bool KJA_MeshManaged(uint32_t,uint32_t,uint32_t,int);
bool KJA_MeshCamera(uint32_t,const float*,const float*,float,float*,bool*);

void KJA_MeshFrame(bool);
void KJA_MeshClose();
bool KJA_MeshCameraEye(float*,float);
bool KJA_MeshCameraEscapeEnabled();
bool KJA_MeshCameraResolve(const float*,float*,float);

bool KJA_MeshBlade(uint32_t,uint32_t,uint32_t,const float*,const float*,const float*,const float*,float*);

bool KJA_MeshRecoveryEnabled();
