#pragma once
#include "../../protocol/kja_loco_LOCO01_v001.h"
#include <windows.h>
#include <cstring>
// Caller is the exact-EXE gated game-thread runtime. All public native entry points
// enforce the thread and resolve current object/client/Gob again under SEH.
#ifndef KJA_LOCO01_ADDRESS
#define KJA_LOCO01_ADDRESS(a) (a)
#endif
namespace kja_loco_native {
template<class T> inline T& at(uintptr_t p,unsigned off=0){return *reinterpret_cast<T*>(p+off);}
struct Loco {
    kja_loco::Machine policy{};kja_loco::StateLease state{};kja_loco::Proof proof{};
    float vx=0,vy=0,walk_rate=1.7f,play_speed=0;uint32_t play_id=0,cur=0;
    uint64_t sampled_ms=0,log_ms=0;uint32_t sampled_frame=0xffffffffu;
    bool fault=false,holding=false;double held_at=0;char clip[33]{},model[33]{};
    // Numeric observation tokens only: never cast back or dereference saved identities.
    uint64_t observed_gob=0,observed_model=0,observed_aux=0,observed_run=0,observed_clip=0;
    uint32_t observed_actor=0;
    void forget_native(){state={};proof={};play_id=0;play_speed=0;clip[0]=model[0]=0;observed_gob=observed_model=observed_aux=observed_run=observed_clip=0;observed_actor=0;}
};
inline bool resolve(uint32_t id,uintptr_t& c,uintptr_t& cc,uintptr_t& gob){
#ifdef KJA_LOCO01_RESOLVE
    return KJA_LOCO01_RESOLVE(id,c,cc,gob);
#else
    c=kja_enemy_native::creature(id);cc=kja_enemy_native::client_creature(c);gob=kja_enemy_native::gob_of(cc);
    return c&&cc&&gob;
#endif
}
inline bool set_state(uint32_t id,DWORD thread,kja_loco::Band b,Loco& l){
    if(!thread||GetCurrentThreadId()!=thread||l.fault)return false;
    __try {
        uintptr_t c=0,cc=0,g=0;if(!resolve(id,c,cc,g))return false;
        l.cur=at<uint32_t>(c,0xd8);
        if(kja_loco::needs_state(l.state,b,l.cur)){
            const uint32_t request=b==kja_loco::WALK?0x2712:b==kja_loco::RUN?0x2714:
                reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(KJA_LOCO01_ADDRESS(0x56d6a0))(c);
            reinterpret_cast<void(__thiscall*)(uintptr_t,uint32_t)>(KJA_LOCO01_ADDRESS(0x56d350))(c,request);
            l.cur=at<uint32_t>(c,0xd8);kja_loco::accepted(l.state,b,request,l.cur);
            l.proof={};
        }
        const float walk=reinterpret_cast<float(__thiscall*)(uintptr_t)>(KJA_LOCO01_ADDRESS(0x575df0))(c)*.001f;
        if(std::isfinite(walk)&&walk>0)l.walk_rate=walk;
        return l.state.have;
    }__except(EXCEPTION_EXECUTE_HANDLER){l.fault=true;l.forget_native();return false;}
}
struct String {char* text;uint32_t length;};
inline bool clip_name(uintptr_t anim,uint16_t id,char (&out)[33]){
    String s{};bool ok=false;
    __try {
        using Name=String*(__thiscall*)(uintptr_t,String*,uint16_t);
        reinterpret_cast<Name>(at<uintptr_t>(at<uintptr_t>(anim),0x40))(anim,&s,id);
        if(s.text&&s.length&&s.length<=32){memcpy(out,s.text,s.length);out[s.length]=0;ok=true;}
    }__finally {reinterpret_cast<void(__thiscall*)(String*)>(KJA_LOCO01_ADDRESS(0x733780))(&s);}
    return ok;
}
inline bool cadence_and_proof(uint32_t id,DWORD thread,kja_loco::Band band,float velocity,
    uint64_t reposed,double t,const kja_loco::Config& cfg,Loco& l,bool submit=true){
    if(!thread||GetCurrentThreadId()!=thread||l.fault)return false;
    bool confirmed=false;
    __try {
        uintptr_t c=0,cc=0,g=0;if(!resolve(id,c,cc,g))return false;
        const auto anim=at<uintptr_t>(cc,0x68);if(!anim)return false;
        const auto vt=at<uintptr_t>(anim);if(!vt||at<uintptr_t>(anim,0xb8)!=g)return false;
        const auto current=at<uint16_t>(cc,0x48);
        using Classify=bool(__thiscall*)(uintptr_t,uint16_t);
        // 007759B0 chooses normal/combat/injured idle. The selected ID and server
        // receipt do not prove playback: exact resolved model clip/run is required below.
        const bool idle=band==kja_loco::IDLE;
        const uint32_t selected=idle?reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(KJA_LOCO01_ADDRESS(0x7759b0))(cc):0;
        if(idle?(!l.state.have||l.state.band!=band||at<uint32_t>(c,0xd8)!=l.state.accepted||
                     current!=selected||!reinterpret_cast<Classify>(KJA_LOCO01_ADDRESS(0x7ef500))(cc,current)):
                !reinterpret_cast<Classify>(KJA_LOCO01_ADDRESS(band==kja_loco::WALK?0x7ef3e0:0x7ef470))(cc,current)){
            l.proof={};return false;
        }
        const unsigned count=at<unsigned>(g,0xe0);const auto list=at<uintptr_t>(g,0xdc);
        if(count>512||(!list&&count)){l.proof={};return false;}
        // 004E3270 orders priority (08) / layered (20) runs above the base. A moving
        // base cursor plus reposed from that other owner cannot prove our body clip.
        for(unsigned n=0;n<count;++n){const auto run=at<uintptr_t>(list,n*4);
            if(run&&(at<unsigned>(run,8)&(0x8u|0x20u))){l.proof={};return false;}}
        char name[33]{};if(!clip_name(anim,current,name))return false;
        const auto model=at<uintptr_t>(g,0x84);if(!model)return false;
        if(strncmp(l.clip,name,32)||strncmp(l.model,reinterpret_cast<char*>(model+8),32)){
            l.proof={};l.play_id=0;l.play_speed=0;memcpy(l.clip,name,33);
            memcpy(l.model,reinterpret_cast<void*>(model+8),32);l.model[32]=0;
        }
        const auto rules=at<uintptr_t>(KJA_LOCO01_ADDRESS(0xa1b4d0)),arrays=rules?at<uintptr_t>(rules,0x130):0;
        const auto table=arrays?at<uintptr_t>(arrays,0x10):0,appearance=at<uintptr_t>(cc,0x224);
        float dist=0;
        using Cell=bool(__thiscall*)(uintptr_t,int,int,float*);
        if(!idle&&submit&&table&&appearance&&reinterpret_cast<Cell>(KJA_LOCO01_ADDRESS(0x71b3f0))(table,at<uint16_t>(appearance,0x18),
            at<int>(KJA_LOCO01_ADDRESS(band==kja_loco::WALK?0xa0fdfc:0xa0fdf0)),&dist)){
            const float len=reinterpret_cast<float(__thiscall*)(uintptr_t,uint16_t)>(KJA_LOCO01_ADDRESS(0x7ed910))(cc,current);
            const float speed=kja_loco::cadence(velocity,dist,len,cfg);
            if(speed>0&&kja_loco::cadence_changed(l.play_id,l.play_speed,current,speed)){
                using Play=void(__thiscall*)(uintptr_t,uint32_t,float,uint32_t,float);
                reinterpret_cast<Play>(at<uintptr_t>(vt,0x54))(anim,current,speed,0,0.f);
                l.play_id=current;l.play_speed=speed;
            }
        }
        // Dispatch may reorder or resize the run list. Re-read it after the virtual call.
        const unsigned live_count=at<unsigned>(g,0xe0);const auto live_list=at<uintptr_t>(g,0xdc);
        if(live_count>512||(!live_list&&live_count)){l.proof={};return false;}
        for(unsigned n=0;n<live_count;++n){const auto run=at<uintptr_t>(live_list,n*4);
            if(run&&(at<unsigned>(run,8)&(0x8u|0x20u))){l.proof={};return false;}}
        // Match the same lookup order as 004E3270, honoring the loaded Override/supermodel chain.
        uintptr_t expected_clip=0;const auto aux=at<uintptr_t>(g,0x90);
        using Find=uintptr_t(__cdecl*)(uintptr_t,const char*);
        if(aux)expected_clip=reinterpret_cast<Find>(KJA_LOCO01_ADDRESS(0x4dcf50))(aux,name);
        if(!expected_clip)expected_clip=reinterpret_cast<Find>(KJA_LOCO01_ADDRESS(0x4dcf50))(model,name);
        if(!expected_clip){l.proof={};return false;}
        bool found=false;
        for(unsigned n=0;n<live_count;++n){const auto run=at<uintptr_t>(live_list,n*4),clip=run?at<uintptr_t>(run):0;
            if(!clip||clip!=expected_clip||strncmp(reinterpret_cast<char*>(clip+8),name,32))continue;
            // Ordinary base channel only; an overlay/priority request must not prove locomotion.
            if(at<unsigned>(run,8)&(0x8u|0x20u))continue;
            const float length_s=at<float>(clip,0x50);
            if(!std::isfinite(length_s)||length_s<=0){l.proof={};return false;}
            if(l.observed_actor!=id||l.observed_gob!=g||l.observed_model!=model||l.observed_aux!=aux||
               l.observed_run!=run||l.observed_clip!=clip){
                l.proof={};l.observed_actor=id;l.observed_gob=g;l.observed_model=model;l.observed_aux=aux;
                l.observed_run=run;l.observed_clip=clip;
            }
            confirmed=kja_loco::observe(l.proof,current,at<float>(run,0x10),at<float>(run,0x14),reposed,t,length_s);found=true;break;
        }
        if(!found)l.proof={};
    }__except(EXCEPTION_EXECUTE_HANDLER){l.fault=true;l.forget_native();return false;}
    return confirmed;
}
inline void release(uint32_t id,DWORD thread,bool alive,Loco& l){
    if(!alive||!thread||GetCurrentThreadId()!=thread||l.fault)return;
    __try {uintptr_t c=0,cc=0,g=0;
        if(l.state.have&&l.state.band!=kja_loco::IDLE&&resolve(id,c,cc,g)&&at<uint32_t>(c,0xd8)==l.state.accepted){
            const auto current=at<uint16_t>(cc,0x48);
            using Classify=bool(__thiscall*)(uintptr_t,uint16_t);
            if(!reinterpret_cast<Classify>(KJA_LOCO01_ADDRESS(l.state.band==kja_loco::WALK?0x7ef3e0:0x7ef470))(cc,current))return;
            const auto count=at<unsigned>(g,0xe0);const auto list=at<uintptr_t>(g,0xdc);
            if(count>512||(!list&&count))return;
            for(unsigned n=0;n<count;++n){auto r=at<uintptr_t>(list,n*4);
                if(r&&(at<unsigned>(r,8)&(8u|32u)))return;}
            const uint32_t idle=reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(KJA_LOCO01_ADDRESS(0x56d6a0))(c);
            reinterpret_cast<void(__thiscall*)(uintptr_t,uint32_t)>(KJA_LOCO01_ADDRESS(0x56d350))(c,idle);
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){l.fault=true;}
    l.forget_native();
}
} // namespace kja_loco_native
