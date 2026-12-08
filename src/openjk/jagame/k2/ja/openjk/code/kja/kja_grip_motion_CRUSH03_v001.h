#pragma once
//  CRUSH03, GPL-2.0-only. JKA wp_saber.cpp carry response and release cap.
#include <algorithm>
#include <cmath>
namespace kja_grip_motion {
constexpr float MinDistance=128.f,MaxDistance=256.f,DeadZone=6.f,ReleaseMin=4.f,ReleaseCap=500.f;
inline float length(const float* v){return std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);}
inline float clamp(float v,float lo,float hi){return v<lo?lo:v>hi?hi:v;}
inline void follow(const float* delta,float h,float* velocity){
    const float d=length(delta),speed=d<DeadZone?0.f:(d/3.f)*(d/3.f);
    // JKA integrates via Pmove. Bound this adapter's explicit substep to the target.
    const float v=h>0?clamp(speed,0.f,d/h):0.f;
    for(int k=0;k<3;++k)velocity[k]=d>0?delta[k]*(v/d):0.f;
}
// Controlled Dominion uses a linear response close to its camera anchor.
// The capped fine speed joins the original JKA quadratic at 36 units.
// Integrate each region to its boundary so dividing elapsed time into
// different substeps gives the same result for a stationary, unobstructed aim.
inline void dominion_follow(const float* delta, float h, float* velocity) {
    const float distance = length(delta);
    if (!(distance > 0.f) || !std::isfinite(distance) || !(h > 0.f)) {
        for (int axis = 0; axis < 3; ++axis) velocity[axis] = 0.f;
        return;
    }
    constexpr float fineRate = 14.f; // per second
    constexpr float broadBoundary = 36.f; // world units
    constexpr float speedLimit = broadBoundary * broadBoundary / 9.f; // units per second
    constexpr float fineBoundary = speedLimit / fineRate;
    float remaining = distance;
    float time = h;
    if (remaining > broadBoundary) {
        const float toBoundary = 9.f / broadBoundary - 9.f / remaining;
        const float dt = std::min(time, toBoundary);
        remaining = remaining / (1.f + remaining * dt / 9.f);
        time -= dt;
    }
    if (time > 0.f && remaining > fineBoundary) {
        const float toBoundary = (remaining - fineBoundary) / speedLimit;
        const float dt = std::min(time, toBoundary);
        remaining -= speedLimit * dt;
        time -= dt;
    }
    if (time > 0.f) remaining *= std::exp(-fineRate * time);
    const float stepFraction = clamp((distance - remaining) / distance, 0.f, 1.f);
    for (int axis = 0; axis < 3; ++axis) velocity[axis] = delta[axis] * (stepFraction / h);
}

inline bool release(const float* actual,float* velocity,bool deliberate){
    const float speed=length(actual);const bool thrown=deliberate&&std::isfinite(speed)&&speed>=ReleaseMin;
    const float scale=thrown&&speed>ReleaseCap?ReleaseCap/speed:1.f;
    for(int k=0;k<3;++k)velocity[k]=thrown?actual[k]*scale:0.f;
    return thrown;
}
// A small damped pendulum presentation, independent of death bookkeeping or damage.
inline void swing(const float* velocity,float h,float* angle,float* rate){
    for(int k=0;k<2;++k){const float target=clamp(-velocity[k]*.0008f,-.30f,.30f);
        rate[k]+=(35.f*(target-angle[k])-9.f*rate[k])*h;
        angle[k]=clamp(angle[k]+rate[k]*h,-.30f,.30f);}
}
}
