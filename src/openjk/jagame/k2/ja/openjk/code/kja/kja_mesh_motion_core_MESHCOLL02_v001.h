#pragma once
//  GPL-2.0-only. Stage-A geometry is reused unchanged, with a conservative
//  convex hull of the old/new triangle for target-motion crossings.
#include "mesh_collision_core_MESHCOLL01_v001.h"
namespace kja_ms {
using namespace kja_mesh;
constexpr float Skin=.002f,MaxMotion=.35f,MaxRepair=.35f;
constexpr V anchor(V a,V b,V c,float u,float v){return a*(1-u-v)+b*u+c*v;}
constexpr bool axis_interval(V axis,const V* p,unsigned count,V from,V delta,V half,float& enter,float& leave,V& normal,bool& starts){
    if(dot(axis,axis)<1e-18f)return true;
    float lo=dot(p[0],axis),hi=lo;
    for(unsigned i=1;i<count;++i){lo=minf(lo,dot(p[i],axis));hi=maxf(hi,dot(p[i],axis));}
    const float radius=absf(axis.x)*half.x+absf(axis.y)*half.y+absf(axis.z)*half.z;
    lo-=radius;hi+=radius;const float at=dot(from,axis),speed=dot(delta,axis);
    if(at<lo||at>hi)starts=false;
    if(absf(speed)<1e-18f)return at>=lo&&at<=hi;
    float t0=(lo-at)/speed,t1=(hi-at)/speed;const V n=speed>0?axis*-1:axis;
    if(t0>t1){const float tmp=t0;t0=t1;t1=tmp;}
    if(t0>enter){enter=t0;normal=n;}leave=minf(leave,t1);return enter<=leave;
}
// SAT for a translating AABB against the convex hull of six points. Every
// hull face normal and every hull edge/box-axis cross is in this superset.
// It encloses linearly deforming triangles throughout the native sample gap.
// The result is conservative in time: it can stop early, never tunnel through
// an admitted old-to-new swept triangle. It does not assume rigid animation.
constexpr Hit motion_box(V from,V to,V half,V a,V b,V c,V oldA,V oldB,V oldC){
    const V p[6]={a,b,c,oldA,oldB,oldC},d=to-from,basis[3]={{1,0,0},{0,1,0},{0,0,1}};
    if(dot(cross(b-a,c-a),cross(b-a,c-a))<1e-18f)return {};
    float enter=0,leave=1;bool starts=true;V normal=cross(b-a,c-a);
    for(V axis:basis)if(!axis_interval(axis,p,6,from,d,half,enter,leave,normal,starts))return {};
    for(unsigned i=0;i<6;++i)for(unsigned j=i+1;j<6;++j){
        const V edge=p[j]-p[i];
        for(V axis:basis)if(!axis_interval(cross(edge,axis),p,6,from,d,half,enter,leave,normal,starts))return {};
        for(unsigned k=j+1;k<6;++k)if(!axis_interval(cross(edge,p[k]-p[i]),p,6,from,d,half,enter,leave,normal,starts))return {};
    }
    if(enter>1||leave<0)return {};
    return {true,starts,maxf(enter,0),0,0,from+d*maxf(enter,0),normal};
}
// Strict overlap, distinct from resting/tangent contact. Returns a bounded
// translation that places the whole box outside one separating SAT plane.
// Face winding is not trusted; choose the side facing the prior safe centre.
struct Repair {bool overlap=false;float depth=0;V delta{};};
constexpr Repair repair_box(V centre,V half,V safe,V a,V b,V c){
    const V edge[3]={b-a,c-b,a-c},basis[3]={{1,0,0},{0,1,0},{0,0,1}},face=cross(b-a,c-a);
    if(dot(face,face)<1e-18f)return {};
    float best=1e30f;V push{};
    for(unsigned i=0;i<13;++i){const V axis=i==0?face:i<4?basis[i-1]:cross(edge[(i-4)/3],basis[(i-4)%3]);
        const float len2=dot(axis,axis);if(len2<1e-18f)continue;
        const float pa=dot(a,axis),pb=dot(b,axis),pc=dot(c,axis);
        const float lo=minf(pa,minf(pb,pc)),hi=maxf(pa,maxf(pb,pc));
        const float r=absf(axis.x)*half.x+absf(axis.y)*half.y+absf(axis.z)*half.z,at=dot(centre,axis);
        if(at+r<=lo+1e-7f||at-r>=hi-1e-7f)return {};
        const float low=lo-r-at,high=hi+r-at;
        const float wanted=dot(safe,axis)>=(lo+hi)*.5f?high:low;
        const float score=wanted*wanted/len2;
        if(score<best){best=score;push=axis*(wanted/len2);}
    }
    return {true,best,push}; // depth is squared metres (no constexpr sqrt needed)
}
}
