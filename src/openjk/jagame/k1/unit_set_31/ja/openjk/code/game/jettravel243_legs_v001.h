// Include after pm, pml and the normal slide mover are available.
#pragma once
#include "jettravel243_policy_v001.h"

extern qboolean PM_HasAnimation(gentity_t*,int);

extern bool KJA_PlayerJetMoved(gentity_t*);

namespace jettravel243 {
// NPCFLIGHT50: scope the local animation writers to the actor in this Pmove.
static const pmove_t* npcPoseScope50=nullptr;
inline bool npcPose50(const pmove_t* move) { return move && npcPoseScope50==move; }
inline bool airLoop50(int anim);

struct NpcPoseScope50 {
    const pmove_t* previous;
    NpcPoseScope50(const pmove_t* move,bool active) : previous(npcPoseScope50) {
        npcPoseScope50=active?move:nullptr;
    }
    ~NpcPoseScope50() { npcPoseScope50=previous; }
};

inline void pmAnim50(pmove_t* move,int parts,int anim,int flags,int blend=SETANIM_BLEND_DEFAULT){
    const bool npcFlight=npcPose50(move);
    if(KJA_PlayerJetMoved(move->gent) || npcFlight)parts&=~SETANIM_LEGS;
    if(npcFlight && anim==move->ps->legsAnim && airLoop50(anim))parts&=~SETANIM_TORSO;
    if(parts)PM_SetAnim(move,parts,anim,flags,blend);
}

// Stock Boba uses the four directional FORCEJUMP takes. Use the qualified
// humanoid holds for hover and descent, with separate lift and boost poses.
inline int flightPose50(pmove_t* move,float units,bool boost){
    const auto& ps=*move->ps;
    if(boost)return BOTH_INAIR1;
    if(ps.velocity[2]>2.5f*units)return BOTH_JUMP1;
    if(ps.velocity[2]<-2.f*units)return BOTH_FORCEINAIRBACK1;
    const vec3_t flat={0,ps.viewangles[YAW],0};
    vec3_t forward,right;
    AngleVectors(flat,forward,right,nullptr);
    switch(direction(DotProduct(forward,ps.velocity),DotProduct(right,ps.velocity),units)){
        case Direction::forward: return BOTH_FORCEJUMP1;
        case Direction::backward: return BOTH_FORCEJUMPBACK1;
        case Direction::left: return BOTH_FORCEJUMPLEFT1;
        case Direction::right: return BOTH_FORCEJUMPRIGHT1;
        default: return BOTH_FORCEINAIR1;
    }
}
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
inline bool isLift(const playerState_t& ps) {
    switch (ps.legsAnim) {
        case BOTH_JUMP1: case BOTH_FORCEJUMP1: case BOTH_FORCEJUMPBACK1:
        case BOTH_FORCEJUMPLEFT1: case BOTH_FORCEJUMPRIGHT1: return true;
        default: return false;
    }
}
inline bool legs(pmove_t* move,int preferred,int fallback) {
    if(!PM_HasAnimation(move->gent,preferred))preferred=fallback;
    if(move->ps->legsAnim==preferred || !PM_HasAnimation(move->gent,preferred))return false;
    PM_SetAnim(move,SETANIM_LEGS,preferred,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD,160);
    return move->ps->legsAnim==preferred;
}
// JETPOSE50 (director Nov 30: "The tpose animation doesn't look good, we should keep our weapons at the ready when
// unholstered"): stock gives the upper body the legs' in-air loop (arms out) whenever the weapon is not firing; with a
// holstered weapon two rules restarted two different poses every frame. In jet flight the upper body keeps the ready pose of
// the weapon in hand. While torsoScope50 is set (around PM_TorsoAnimation) PM_JumpingAnim answers "no", so stock picks a
// weapon pose (and the lit saber its ready stance) instead of copying the legs.
static bool torsoScope50=false; // static: the JA units build without /std:c++17 (no inline variables); only bg_pmove.cpp uses it
inline bool airLoop50(int anim) {
    switch (anim) {
        case BOTH_JUMP1: case BOTH_INAIR1: case BOTH_LAND1: case BOTH_LAND2:
        case BOTH_JUMPBACK1: case BOTH_INAIRBACK1: case BOTH_LANDBACK1:
        case BOTH_JUMPLEFT1: case BOTH_INAIRLEFT1: case BOTH_LANDLEFT1:
        case BOTH_JUMPRIGHT1: case BOTH_INAIRRIGHT1: case BOTH_LANDRIGHT1:
        case BOTH_FORCEJUMP1: case BOTH_FORCEINAIR1: case BOTH_FORCELAND1:
        case BOTH_FORCEJUMPBACK1: case BOTH_FORCEINAIRBACK1: case BOTH_FORCELANDBACK1:
        case BOTH_FORCEJUMPLEFT1: case BOTH_FORCEINAIRLEFT1: case BOTH_FORCELANDLEFT1:
        case BOTH_FORCEJUMPRIGHT1: case BOTH_FORCEINAIRRIGHT1: case BOTH_FORCELANDRIGHT1:
            return true;
        default: return false;
    }
}
inline bool free50(int anim) { // poses the flight may replace: in-air loops, at-ease poses and its own ready poses
    switch (anim) {
        case BOTH_STAND1: case BOTH_STAND6: case TORSO_WEAPONIDLE2: case TORSO_WEAPONIDLE3: case TORSO_WEAPONIDLE4:
        case TORSO_WEAPONIDLE10: case TORSO_WEAPONREADY2: case TORSO_WEAPONREADY3:
            return true;
        default: return airLoop50(anim);
    }
}
inline int ready50(const playerState_t& ps) {
    switch (ps.weapon) {
        case WP_NONE: case WP_MELEE: case WP_SABER:
            return BOTH_FORCEJUMP1; // Boba's upper-body base while unarmed or blade-off
        case WP_BRYAR_PISTOL: case WP_BLASTER_PISTOL: case WP_JAWA: return TORSO_WEAPONREADY2;
        case WP_THERMAL: case WP_TRIP_MINE: case WP_DET_PACK: return TORSO_WEAPONIDLE10;
        default: return TORSO_WEAPONREADY3;
    }
}
inline void torso(pmove_t* move) {
    auto& ps=*move->ps;
    if (ps.clientNum!=0 || (ps.weapon==WP_SABER && ps.SaberLength()>0)) return;
    const int want=ready50(ps);
    if (!PM_HasAnimation(move->gent,want)) return;
    if (ps.torsoAnim!=want) {
        if (!free50(ps.torsoAnim) && (ps.torsoAnimTimer>0 || ps.weaponTime>0)) return;
        PM_SetAnim(move,SETANIM_TORSO,want,SETANIM_FLAG_OVERRIDE|SETANIM_FLAG_HOLD,200);
    }
    // Hold it between frames, so the at-ease rules cannot take it back; never while a shot or a draw is under way.
    const bool busy=ps.weaponTime>0 || (move->cmd.buttons&(BUTTON_ATTACK|BUTTON_ALT_ATTACK)) ||
        ps.weaponstate==WEAPON_FIRING || ps.weaponstate==WEAPON_CHARGING || ps.weaponstate==WEAPON_CHARGING_ALT ||
        ps.weaponstate==WEAPON_RAISING || ps.weaponstate==WEAPON_DROPPING;
    if (ps.torsoAnim==want && !busy && ps.torsoAnimTimer<150) ps.torsoAnimTimer=150;
}
}
