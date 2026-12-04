// Include after pm, pml and the normal slide mover are available.
#pragma once
#include "jettravel243_policy_v001.h"

extern qboolean PM_HasAnimation(gentity_t*,int);

namespace jettravel243 {
struct Takes { int lift, sustain, land; };
inline Takes takes(Direction direction) {
    switch (direction) {
        case Direction::backward: return {BOTH_FORCEJUMPBACK1,BOTH_FORCEINAIRBACK1,BOTH_FORCELANDBACK1};
        case Direction::left: return {BOTH_FORCEJUMPLEFT1,BOTH_FORCEINAIRLEFT1,BOTH_FORCELANDLEFT1};
        case Direction::right: return {BOTH_FORCEJUMPRIGHT1,BOTH_FORCEINAIRRIGHT1,BOTH_FORCELANDRIGHT1};
        case Direction::forward: return {BOTH_FORCEJUMP1,BOTH_FORCEINAIR1,BOTH_FORCELAND1};
        default: return {BOTH_JUMP1,BOTH_INAIR1,BOTH_LAND1};
    }
}
inline Takes takes(const playerState_t& ps, float units) {
    vec3_t forward,right,flat={0,ps.viewangles[YAW],0};
    AngleVectors(flat,forward,right,nullptr);
    return takes(direction(DotProduct(forward,ps.velocity),DotProduct(right,ps.velocity),units));
}
// Limit lower-body yaw relative to the independent camera and weapon aim.
inline void orientHips(playerState_t& ps,float dt) {
    const float planar=std::hypot(ps.velocity[0],ps.velocity[1]);
    const float aim=ps.viewangles[YAW];
    const float desired=planar>1.f ? hipTarget(AngleSubtract(vectoyaw(ps.velocity),aim)) : 0.f;
    const float current=hipTarget(AngleSubtract(ps.legsYaw,aim));
    ps.legsYaw=aim+hipStep(current,desired,dt);
}
// NPCFLIGHT50: keep the existing lift and touchdown take setup.
inline int boundaryLegs50(pmove_t* move,int preferred,int fallback) {
    if (!PM_HasAnimation(move->gent,preferred)) preferred=fallback;
    if (!PM_HasAnimation(move->gent,preferred)) return -1;
    if (move->ps->legsAnim!=preferred)
        PM_SetAnim(move,SETANIM_LEGS,preferred,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD);
    return move->ps->legsAnim==preferred ? preferred : -1;
}
}
