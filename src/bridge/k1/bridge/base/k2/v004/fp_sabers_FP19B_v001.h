#pragma once
// FP19B: body-arm saber presentation only. No pose, weapon or gameplay edits.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "../../protocol/kja_equipment_v001.h"
namespace kja_fp19b {
enum class Wield { off, single, dual, staff };
inline bool one(uint32_t c){return c==KJA_W_SABER||c==KJA_W_SHORT;}
inline Wield wield(bool valid,uint32_t r,uint32_t l){
    if(!valid)return Wield::off;
    if((r==KJA_W_STAFF&&l==KJA_W_NONE)||(l==KJA_W_STAFF&&r==KJA_W_NONE))return Wield::staff;
    if(one(r)&&one(l))return Wield::dual;
    if((one(r)&&l==KJA_W_NONE)||(one(l)&&r==KJA_W_NONE))return Wield::single;
    return Wield::off;
}
inline const char* name(Wield w){return w==Wield::single?"single":w==Wield::dual?"dual":w==Wield::staff?"staff":"off";}
struct Profile {int hfov=90,forward_cm=10,up_cm=2; float pitch_deg=0,body_cut_cm=18;};
struct Config {
    bool enabled=true,mask=true;
    int near_cm=2,baseline_forward_cm=10,baseline_up_cm=2;
    Profile single{108,12,3,0,18},dual{115,12,3,0,18},staff{120,8,3,0,16};
};
inline Config config;
inline float bounded(float v,float lo,float hi,float fallback){return std::isfinite(v)?std::clamp(v,lo,hi):fallback;}
inline Profile sanitize(Profile p){p.hfov=std::clamp(p.hfov,80,120);p.forward_cm=std::clamp(p.forward_cm,0,12);p.up_cm=std::clamp(p.up_cm,0,3);p.pitch_deg=bounded(p.pitch_deg,-5,5,0);p.body_cut_cm=bounded(p.body_cut_cm,0,35,18);return p;}
inline Profile profile(const Config& c,Wield w){return sanitize(w==Wield::single?c.single:w==Wield::dual?c.dual:w==Wield::staff?c.staff:Profile{});}
// No delayed draw/holster state: equipment identity selects the SAME profile
// during native ignite/extinguish, idle, FLOURISH04 and attacks.
inline Wield select(const Config& c,bool first,bool valid,uint32_t r,uint32_t l,bool private_viewmodel){return c.enabled&&first&&!private_viewmodel?wield(valid,r,l):Wield::off;}
struct EyeSync {
    int forward=-1,up=-1;uint64_t last=0;
    bool due(int f,int u,uint64_t now){if(last&& (now<last||now-last>1000)){forward=up=-1;}last=now;return forward!=f||up!=u;}
    void queued(int f,int u){forward=f;up=u;}
};
// Scoped body-only eye-space clip; it removes proximal arm/pauldron surfaces
// close to the eye without changing shared MDL data or the world's near plane.
// Adapter owns context and exact GL state. Nested/foreign return frames cannot
// release this lease. Never acquire for shadow, NPC, unqualified body or blaster.
struct Mask {
    uintptr_t frame=0;unsigned begins=0,restores=0,refusals=0;
    bool active()const{return frame!=0;}
    template<class GL> bool begin(uintptr_t bp,bool qualified,bool shadow,float cut_m,GL& gl){
        if(active()||!bp||!qualified||shadow||!std::isfinite(cut_m)||cut_m<=0||cut_m>.35f)return false;
        if(!gl.acquire(cut_m)){++refusals;return false;}frame=bp;++begins;return true;
    }
    template<class GL> bool end(uintptr_t bp,GL& gl){if(!active()||bp!=frame)return false;release(gl);return true;}
    template<class GL> void release(GL& gl){if(!active())return;frame=0;if(gl.restore())++restores;else ++refusals;}
};
}
