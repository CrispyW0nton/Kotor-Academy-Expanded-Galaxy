//  GPL-2.0-only. DISM03a: conservative coarse-box proposals, no protocol changes.
#pragma once
#include "kja_dismember_DISM01_v001.h"
#include <cmath>

namespace kja_dism03a {
enum Reason { Ok, Ambiguous, Probability, Level, Normal, Mode, Thrown, Weapon, Ineligible };
inline const char* reason_name(Reason r) {
    switch(r) {
    case Ok:return "box_ok"; case Ambiguous:return "box_ambiguous";
    case Probability:return "box_prob"; case Level:return "box_level";
    case Normal:return "box_normal"; case Mode:return "box_mode";
    case Thrown:return "box_thrown"; case Weapon:return "box_weapon"; default:return "box_ineligible";
    }
}
struct Proposal {
    uint32_t limb=0; Reason why=Ambiguous; bool enabled=false;
    const char* reason(bool mapped)const {return mapped?"backpressure":reason_name(why);}
};
inline float length2(kja_vec3 v) {return v.x*v.x+v.y*v.y+v.z*v.z;}
inline bool usable_normal(kja_vec3 v) {
    const float n=length2(v);
    return kja_cb::finite(v)&&std::isfinite(n)&&n>=.0001f;
}
// local = (forward, right, up), using JA AngleVectors' right (yaw 0 => -Y).
// The right sign alone cannot establish dominance: retain the other components.
inline Proposal region(uint32_t location,kja_vec3 local,kja_vec3 normal,int level) {
    if(!usable_normal(normal))return {0,Normal};
    if(!kja_cb::finite(local))return {0,Ambiguous};
    uint32_t limb=0; int minimum=0;
    switch(location) {
    case KJA_CB_HEAD:limb=KJA_CUT_HEAD;minimum=3;break;
    case KJA_CB_LEG:
        if(local.y==0)return {0,Ambiguous};
        limb=local.y>0?KJA_CUT_RIGHT_LEG:KJA_CUT_LEFT_LEG;minimum=2;break;
    case KJA_CB_ARM:case KJA_CB_TORSO:
        if(!(std::fabs(local.y)>std::fabs(local.x)&&std::fabs(local.y)>std::fabs(local.z)))
            return {0,Ambiguous};
        limb=local.y>0?KJA_CUT_RIGHT_ARM:KJA_CUT_LEFT_ARM;minimum=1;break;
    default:return {0,Ambiguous};
    }
    return level>=minimum?Proposal{limb,Ok}:Proposal{0,Level};
}
inline bool candidate(uint32_t result,uint32_t weapon,uint32_t flags,bool shot,bool locationMode) {
    return result==KJA_CB_LANDED&&kja_blade_class(weapon)
        &&(flags&KJA_CB_DISMEMBER_CAPABLE)&&!shot&&locationMode;
}
// Caller supplies JKA's random sample once per landed eligible blow. Pure/offline.
inline Proposal evaluate(uint32_t location,kja_vec3 local,kja_vec3 normal,int level,
                         float probability,float roll,bool current) {
    if(!current||!usable_normal(normal))return {0,Normal};
    Proposal p=region(location,local,normal,level);
    if(!p.limb)return p;
    if(!std::isfinite(probability)||!std::isfinite(roll)||roll<0||roll>1)return {0,Probability};
    const float chance=probability<0?0:probability>1?1:probability;
    if(chance==0||(chance<1&&roll>=chance))return {0,Probability};
    return p;
}
// A synchronous scope, not a frame stamp: even another contact in this frame cannot reuse it.
struct Contact {
    const void *target=nullptr,*attacker=nullptr,*point=nullptr;
    int hand=0,blade=0; bool eligible=false,consumed=false; kja_vec3 normal{},swing{},axis{};
    bool matches(const void* t,const void* a,const void* p,int h,int b)const {
        return eligible&&!consumed&&t==target&&a==attacker&&p==point&&h==hand&&b==blade;
    }
};
inline Contact& contact() {static Contact c;return c;}
struct ContactScope {
    Contact saved;
    ContactScope(const void* target,const void* attacker,const void* point,int hand,int blade,
                 const float* direction,const float* axis,bool eligible):saved(contact()) {
        Contact c;c.target=target;c.attacker=attacker;c.point=point;c.hand=hand;c.blade=blade;
        c.eligible=eligible&&target&&attacker&&point&&direction&&axis;
        if(c.eligible) {
            const float ds=std::sqrt(direction[0]*direction[0]+direction[1]*direction[1]+direction[2]*direction[2]);
            const float bs=std::sqrt(axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2]);
            if(ds>.0001f&&bs>.0001f){c.swing={direction[0]/ds,direction[1]/ds,direction[2]/ds};c.axis={axis[0]/bs,axis[1]/bs,axis[2]/bs};}
            else c.eligible=false;
            c.normal={direction[1]*axis[2]-direction[2]*axis[1],
                      direction[2]*axis[0]-direction[0]*axis[2],
                      direction[0]*axis[1]-direction[1]*axis[0]};
            if(usable_normal(c.normal)) {
                const float scale=1.f/std::sqrt(length2(c.normal));
                c.normal={c.normal.x*scale,c.normal.y*scale,c.normal.z*scale};
            } else c.eligible=false;
        }
        contact()=c;
    }
    ~ContactScope(){contact()=saved;}
    ContactScope(const ContactScope&)=delete;
    ContactScope& operator=(const ContactScope&)=delete;
};
template<class Damage>
inline bool with_contact(const void* target,const void* attacker,const void* point,int hand,int blade,
                         const float* direction,const float* axis,bool eligible,Damage damage) {
    ContactScope scope(target,attacker,point,hand,blade,direction,axis,eligible);
    return damage();
}
}

// The mapper above needs only the wire types. These adapters compile only inside JA.
#ifdef KJA_DISM03A_GAME_ADAPTER
extern cvar_t* g_dismemberment;
extern cvar_t* g_dismemberProbabilities;
extern cvar_t* g_saberRealisticCombat;
extern qboolean WP_SaberBladeUseSecondBladeStyle(saberInfo_t*,int);
namespace kja_dism03a {
struct Cvars {cvar_t *enabled=nullptr,*probability=nullptr;};
inline Cvars& cvars(){static Cvars c;return c;}
inline void configure() {
    cvars().enabled=gi.cvar("kja_dism_box","0",0);
    cvars().probability=gi.cvar("kja_dism_box_prob","1.0",0);
}
inline Proposal propose(gentity_t* target,gentity_t* attacker,const float* point,int hand,int blade,
                        const kja_cb_event& hit,uint32_t flags,bool shot) {
    Proposal p;
    if(target->client||!cvars().enabled||!cvars().enabled->integer)return p;
    p.enabled=true;
    const bool mode=g_dismemberProbabilities->value>0||g_saberRealisticCombat->integer>1;
    if(!candidate(hit.result,hit.weapon_class,flags,shot,mode)) {
        p.why=shot?Thrown:!mode?Mode:Ineligible;return p;
    }
    auto& weapon=attacker->client->ps.saber[hand];
    const int noDismember=WP_SaberBladeUseSecondBladeStyle(&weapon,blade)?SFL2_NO_DISMEMBERMENT2:SFL2_NO_DISMEMBERMENT;
    if(weapon.saberFlags2&noDismember){p.why=Weapon;return p;}
    // One native RNG call, even if the region or normal subsequently fails closed.
    const float roll=Q_flrand(0.f,1.f);
    auto& c=contact();const bool current=c.matches(target,attacker,point,hand,blade);
    c.consumed=true;
    vec3_t center,d,forward,right,angles={0,target->s.angles[YAW],0};
    kja_vec3 local{};
    if(point) {
        VectorAdd(target->absmin,target->absmax,center);VectorScale(center,.5f,center);
        VectorSubtract(point,center,d);
        if(VectorNormalize(d)>0) {
            AngleVectors(angles,forward,right,nullptr);
            local={DotProduct(d,forward),DotProduct(d,right),d[2]};
        }
    }
    p=evaluate(hit.location,local,c.normal,g_dismemberment->integer,cvars().probability->value,roll,current);
    p.enabled=true;return p;
}
inline kja_vec3 velocity(const gentity_t* target,const float* dir,float impulse,float metres) {
    // Kinematic boxes have no client; a zero base velocity is intentional.
    const float zero[3]={0,0,0};const float* v=target->client?target->client->ps.velocity:zero;
    return {(v[0]+impulse*dir[0])/metres,(v[1]+impulse*dir[1])/metres,(v[2]+impulse*dir[2])/metres};
}
}
#endif
