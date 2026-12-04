#pragma once
// ENEMYAI05 v003 (Claude 2026-10-08, behaviour-lens repair): line of sight for the ENEMYAI05 brains (ranged and melee).
// Shared pure header: the JA glue (kja_enemyai_AIDROID02_v002.inl, kja_enemyai05_ENEMYAI05_v003.inl) supplies the trace
// callback (gi.trace, G2_NOCOLLIDE, mask SOLID|TERRAIN|SHOTCLIP|BODY); k2/v004/tests_ENEMYAI05_v003.cpp supplies a box world.
// No engine, no Windows, no globals.
//
// Why (v002 behaviour lens, MEASURED in session 20261007T191250 V1): droid 0x25 sat at 8.1 m with los=0 for 50 s and every
// `leg why=los` search failed (found=0). That LOS was trooperHidden(): ONE MASK_SOLID ray from the shooter's origin + 12 u to
// the target's origin + ps.viewheight. With the T3-M4 body (PLAYDROID01 droid_utility: height 1.04 m, eye 0.85 m) that
// endpoint sits 0.85 m above the floor, and the start (origin + 12 u = 1.0 m) is below the shooter's own eye, so the whole
// ray runs ~0.9-1.0 m above the floor: any rail, console or crate of that height between the two (anywhere along 8 m)
// hides the target, from the droid AND from every candidate point of the leg search. v013 also counted a start inside
// solid as VISIBLE (LOS through a wall when the start point is embedded).
// v003 LOS:
//   * source: the shooter's muzzle height (JA renderInfo.muzzlePoint when fresh, else its view height), clamped 2 u inside
//     its own hull; if that start is inside solid, the second ray starts from the v013 chest point (origin + 12 u);
//   * targets: two points on the target's REAL hull axis (the linked mins/maxs, i.e. the PLAYDROID01 T3 hull or a human's
//     standing hull): UPPER = 85 % of the hull height (T3: 0.88 m, human: 1.51 m) and CENTRE = 50 % (the visible centre);
//   * visible when a ray reaches its point or stops on the target entity; any other hit (world, shot clip, another body)
//     blocks; a ray that starts in solid never sees (no LOS through walls). At most 2 traces per check.
// The visible point is also the AIM point of an ENEMYAI05 ranged brain (UPPER preferred: it is inside the T3 bbox, so the
// shot enters the hull the missile trace tests, and on a human it is chest/neck height).
#include <cmath>

namespace kja_blos {
struct Hull { float o[3]{},mn[3]{},mx[3]{}; };          // origin + mins/maxs as linked (JA units)
constexpr float UpperFrac=.85f,CentreFrac=.5f,SrcInset=2.f,AltSrcDz=12.f;
enum Sample:int { S_NONE=-1,S_UPPER=0,S_CENTRE=1 };
inline const char* sample_name(int s){return s==S_UPPER?"upper":s==S_CENTRE?"centre":"none";}
// Point on the hull axis (x/y centre of the box) at a fraction of the hull height.
inline void sample(const Hull& t,int which,float out[3]){
    const float f=which==S_UPPER?UpperFrac:CentreFrac;
    for(int k=0;k<2;++k)out[k]=t.o[k]+.5f*(t.mn[k]+t.mx[k]);
    out[2]=t.o[2]+t.mn[2]+f*(t.mx[2]-t.mn[2]);
}
// Source height above the shooter's origin: the wanted muzzle/eye height clamped SrcInset inside the shooter's hull.
inline float source_dz(const Hull& s,float want_dz){
    const float lo=s.mn[2]+SrcInset,hi=s.mx[2]-SrcInset;
    if(hi<lo)return .5f*(s.mn[2]+s.mx[2]);
    return want_dz<lo?lo:want_dz>hi?hi:want_dz;
}
// One trace result (the glue fills it from trace_t). entity: -1 nothing hit, -2 world, >= 0 the entity number hit.
struct Hit { float fraction=1.f;bool startsolid=false,allsolid=false;int entity=-1; };
struct Verdict {
    bool visible=false;int sample=S_NONE;int traces=0;
    bool start_blocked=false;            // the muzzle/eye start was inside solid (the chest start was tried next)
    int blocker=-1;float block_frac=1.f; // first blocking hit (-2 world, >= 0 entity) and its fraction
    float aim[3]{};                      // the visible sample point (aim point for a ranged brain)
    float src_dz=0.f;
};
// at = the origin the shooter stands (or would stand) on; target_num = the target entity number (a hit on it = visible).
template<class TraceFn> inline Verdict check(const float at[3],float src_dz,const Hull& target,int target_num,TraceFn&& trace){
    Verdict v;v.src_dz=src_dz;float src[3]={at[0],at[1],at[2]+src_dz};
    for(int k=0;k<2;++k){
        float to[3];sample(target,k,to);
        const Hit h=trace(src,to);++v.traces;
        if(h.startsolid||h.allsolid){
            if(!v.start_blocked){v.start_blocked=true;src[2]=at[2]+AltSrcDz;   // embedded muzzle: the next ray starts at the chest
                if(v.blocker==-1){v.blocker=-2;v.block_frac=0.f;}continue;}
            v.blocker=h.entity==-1?-2:h.entity;v.block_frac=0.f;continue;     // never visible from inside solid
        }
        if(h.fraction>=1.f||h.entity==target_num){v.visible=true;v.sample=k;for(int j=0;j<3;++j)v.aim[j]=to[j];return v;}
        if(v.blocker==-1||v.start_blocked){v.blocker=h.entity;v.block_frac=h.fraction;}
    }
    return v;
}
// The v013 rule (trooperHidden) on the same trace callback, kept for the regression tests and the kja_eai05_los 0 switch:
// one MASK_SOLID ray (the glue's v013 path never hits bodies) from origin + 12 u to the target origin + view height;
// hidden = the ray stopped early on something that is not the target; a start inside solid counts as visible.
template<class TraceFn> inline bool v013_hidden(const float at[3],const float target_origin[3],float target_viewheight,int target_num,TraceFn&& trace){
    const float chest[3]={at[0],at[1],at[2]+12.f};
    const float eye[3]={target_origin[0],target_origin[1],target_origin[2]+target_viewheight};
    const Hit h=trace(chest,eye);
    return !h.startsolid&&h.fraction<1.f&&h.entity!=target_num;
}
}
