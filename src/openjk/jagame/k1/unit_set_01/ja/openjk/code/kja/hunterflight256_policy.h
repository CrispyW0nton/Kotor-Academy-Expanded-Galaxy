// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "jetstate241_policy_v001.h"

namespace hunterflight256 {
using jetstate241::Point;
using jetstate241::Request;
using jetstate241::Station;
using jetstate241::distance;

constexpr int replanMs = 350;
constexpr int stationHoldMs = 900;
constexpr int sightRecoveryMs = 950;
constexpr float nearStationM = .22f;
constexpr float planarSpeedM = 4.8f;
constexpr float climbSpeedM = 3.4f;
constexpr float accelerationM = 11.f;
constexpr float minimumFlankM = 1.9f;

inline float xy(Point a, Point b) { return std::hypot(a.x-b.x,a.y-b.y); }

inline float launchHeight(float roof, bool retreat) {
    return std::min(roof,retreat ? 1.8f : 2.45f);
}

inline bool planDue(int now, int next, int holdUntil, bool hasRoute, bool reached, bool visible) {
    return now>=next && (!hasRoute || (now>=holdUntil && (reached || !visible)));
}

inline bool sightExpired(int now, int lastSeen) {
    return lastSeen<0 || now<lastSeen || now-lastSeen>sightRecoveryMs;
}

// Search two side lanes, two diagonal lanes, then one straight separation
// lane. Each candidate needs a supported column, a body sweep and a firing ray.
// Keep at most 15 sweeps and 15 rays per search, with five column probes.
template<class Query>
Station station(Request request, Query& query, int preferredSide) {
    if (!jetstate241::finite(request.origin) || !jetstate241::finite(request.target) ||
        !std::isfinite(request.rangeM) || request.rangeM<=0.f) return {};
    const auto& from=request.origin;
    const auto& target=request.target;
    const float planar=xy(from,target);
    const float dx=planar>.01f?(from.x-target.x)/planar:1.f;
    const float dy=planar>.01f?(from.y-target.y)/planar:0.f;
    const float side=preferredSide<0?-1.f:1.f;
    const float toward=std::clamp(request.rangeM-planar,-2.f,3.5f);
    const float radial=request.movingAway ? std::max(2.8f,toward) : toward;
    const float offsets[][2]={{radial,side*3.6f},{radial,-side*3.6f},
                               {radial+1.2f,side*2.2f},{radial+1.2f,-side*2.2f},
                               {request.movingAway?4.5f:radial,0.f}};
    const float preferred=request.breakSight?2.4f:3.6f;
    const float heights[]={preferred,preferred+1.65f,1.15f};
    Station best;
    for (const auto& offset:offsets) {
        const Point column{from.x+dx*offset[0]-dy*offset[1],from.y+dy*offset[0]+dx*offset[1],from.z};
        const float travel=xy(from,column);
        const float separation=xy(column,target);
        if (travel<minimumFlankM || (request.movingAway && separation<planar+.85f)) continue;
        float floor=0.f, cap=0.f;
        if (!query.column(column,floor,cap) || !std::isfinite(floor) ||
            !std::isfinite(cap) || cap<jetstate241::minimumRiseM) continue;
        float lastRise=-1.f;
        for (const float height:heights) {
            const float rise=std::min(height,cap);
            if (rise==lastRise) continue;
            lastRise=rise;
            const Point at{column.x,column.y,floor+rise};
            const float score=1.7f*std::abs(separation-request.rangeM)+.20f*distance(from,at)
                              +.60f*std::abs(rise-preferred);
            if (best.valid && score>=best.score) continue;
            if (!query.sweep(from,at) || !query.weaponLine(at)) continue;
            best={at,cap,score,true};
        }
    }
    return best;
}

inline Point steer(Point here, Point goal, Point velocity, float seconds) {
    Point desired{goal.x-here.x,goal.y-here.y,goal.z-here.z};
    const float remaining=xy(here,goal);
    if (distance(here,goal)<=nearStationM) return {};
    if (remaining>.01f) {
        const float scale=std::min(planarSpeedM,
            std::sqrt(2.f*accelerationM*remaining))/remaining;
        desired.x*=scale;
        desired.y*=scale;
    } else {
        desired.x=desired.y=0.f;
    }
    desired.z=std::clamp(desired.z/seconds,-2.8f,climbSpeedM);
    Point delta{desired.x-velocity.x,desired.y-velocity.y,desired.z-velocity.z};
    const float length=distance({},delta);
    const float scale=length>0.f?std::min(1.f,seconds*accelerationM/length):1.f;
    return {velocity.x+delta.x*scale,velocity.y+delta.y*scale,velocity.z+delta.z*scale};
}
}
