#pragma once
#include "../../protocol/kja_handoff_VERT02_v001.h"
#include <windows.h>
#include <intrin.h>
#include "engine13s_native_v001.h"
namespace kja_handoff_hooks {
#include "story_consumer_K1INTRO01_v001.inl"
inline bool (*boundary)(kja_handoff::Reason,bool)=nullptr;
inline bool (*observe352)(unsigned,const uint32_t*)=nullptr;
inline void (*classic_death)(uintptr_t)=nullptr;
inline void (*observe_boundary)(kja_handoff::Reason)=nullptr;
inline void (*sblive02_save_observer)(unsigned,const uint32_t*)=nullptr;
inline void (*aj322_boundary)()=nullptr;
inline void (*aj322_death)(uintptr_t)=nullptr;
inline bool busy=false;inline DWORD thread=0;inline uint32_t epoch=0;
inline void* original[13]{};inline bool hold_qualified=false;
inline void (*preload)(unsigned,uintptr_t,const uint32_t*)=nullptr;
inline bool preload_destination=false;
inline bool (*prologue_consumer)(unsigned,uintptr_t,const uint32_t*)=nullptr;
inline void (*prologue_verdict)(unsigned,bool)=nullptr;
inline void prologue_result(unsigned site,bool allowed) {
    if (site!=1 && site!=2 && site!=3 && site!=4) return;
    __try { if (prologue_verdict) prologue_verdict(site,allowed); }
    __except(EXCEPTION_EXECUTE_HANDLER) {}
}
inline bool prologue_story(unsigned site,uintptr_t self,const uint32_t* args) {
    __try { return prologue_consumer && prologue_consumer(site,self,args); }
    __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
inline void notify_preload(unsigned site,uintptr_t self,const uint32_t* args){
    __try{if(preload)preload(site,self,args);}__except(EXCEPTION_EXECUTE_HANDLER){}
}
inline bool event_pending=false;inline uint32_t event_id=0,event_epoch=0;
inline kja_handoff::Reason event_reason(uint32_t id){
    using R=kja_handoff::Reason;
    if(id==224||id==241)return R::pause;
    if(id==218)return R::save;
    if(id==263)return R::load;
    if(id==206||id==207||(id>=209&&id<=216))return R::menu;
    return R::none;
}
// Only pause has deferred native arguments: integer values and a freshly resolved
// client singleton, never a retained object/panel pointer.
inline bool pause_pending=false;inline uint32_t pause_args[3]{},pause_epoch=0;
#ifdef KJA_VERT02_ABI_TEST
inline int (*abi_probe)(unsigned,uintptr_t,const uint32_t*)=nullptr;
#endif
inline void pump(uint32_t world){
    epoch=world;
    if(event_pending){
        if(world!=event_epoch)event_pending=false;
        else if(boundary&&boundary(event_reason(event_id),false)){
            __try{
                auto app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);auto cl=app?*reinterpret_cast<uintptr_t*>(app+4):0;
                auto ci=cl?*reinterpret_cast<uintptr_t*>(cl+4):0;event_pending=false;
                if(ci)reinterpret_cast<uint32_t(__thiscall*)(uintptr_t,uint32_t,uint32_t)>(original[10])(ci,event_id,1);
            }__except(EXCEPTION_EXECUTE_HANDLER){event_pending=false;}
        }
    }
    if(!pause_pending)return;
    if(world!=pause_epoch){pause_pending=false;return;}
    if(!boundary||!boundary(kja_handoff::Reason::pause,false))return;
    __try {
        auto app=*reinterpret_cast<uintptr_t*>(0xa1b4a4);auto cl=app?*reinterpret_cast<uintptr_t*>(app+4):0;
        auto ci=cl?*reinterpret_cast<uintptr_t*>(cl+4):0;
        pause_pending=false;
        if(ci)reinterpret_cast<void(__thiscall*)(uintptr_t,uint32_t,uint32_t,uint32_t)>(original[8])(ci,pause_args[0],pause_args[1],pause_args[2]);
    }__except(EXCEPTION_EXECUTE_HANDLER){pause_pending=false;}
}
inline int __cdecl before_inner(unsigned site,uintptr_t self,const uint32_t* args){
#ifdef KJA_VERT02_ABI_TEST
    if(abi_probe)return abi_probe(site,self,args);
#endif
    if(GetCurrentThreadId()!=thread)return 1;
    // Invalidate even a nested save/load/area entry, before native work resumes.
    if ((site <= 3 || site == 11) && aj322_boundary) aj322_boundary();
    if (site == 9 && args[0] && aj322_death) aj322_death(args[0]);
    if(site==9 && classic_death && args[0])classic_death(args[0]);
    const bool departure=(site==1 || site==2 || site==3 || site==4 || site==11) && prologue_story(site,self,args);
    if (observe352 && observe352(site,args)) {
        if (sblive02_save_observer && (site==0 || site==2 || site==3))
            sblive02_save_observer(site,args);
        prologue_result(site,true);
        return 1;
    }
    if(busy){prologue_result(site,true);return 1;}
    if(site==12)return !kja_engine13s_native::enabled||!kja_engine13s_native::on_hide||kja_engine13s_native::on_hide(args);
    if(site==11){notify_preload(site,self,args);return 1;}
    if(observe_boundary){
        using R=kja_handoff::Reason;
        if(site==0||site==2)observe_boundary(R::save);
        else if(site==1)observe_boundary(R::area_exit);
        else if(site==3)observe_boundary(R::load);
        else if(site==4)observe_boundary(R::dialogue);
        else if(site==6&&args[0]==1)observe_boundary(R::cutscene);
        else if(site==7&&(args[1]&2))observe_boundary(R::menu);
        else if(site==8&&args[1]==1)observe_boundary(R::pause);
        else if(site==10&&args[1]&&event_reason(args[0])!=R::none)observe_boundary(event_reason(args[0]));
    }
    if(!boundary){prologue_result(site,true);if(site==3)notify_preload(site,self,args);return 1;}
    using R=kja_handoff::Reason;
    const R reasons[]={R::save,R::area_exit,R::save,R::load,R::dialogue,R::stunt,R::cutscene,R::menu,R::pause,R::death};
    if(site>10)return 1;
    if(site==10){
        const auto why=event_reason(args[0]);
        // 239 is INPUT01/native DefaultAction: force before the native approach
        // action is queued. Ordinary menu keys are replayed as value-only IDs.
        if(!args[1]||(why==R::none&&args[0]!=239))return 1;
        busy=true;const bool ok=boundary(args[0]==239?R::dialogue:why,args[0]==239);busy=false;
        if(!ok&&why!=R::none){if(!event_pending){event_pending=true;event_id=args[0];event_epoch=epoch;}}
        return ok;
    }
    if(site==6&&args[0]!=1)return 1;
    if(site==7&&!(args[1]&2))return 1; // nonmodal HUD pushes do not claim the player
    if(site==8&&args[1]!=1){pause_pending=false;return 1;}
    if(site==9){
        auto srv=kja_vert_native::server();auto id=srv?reinterpret_cast<uint32_t(__thiscall*)(uintptr_t)>(0x51c8f0)(srv):0;
        if(!args[0]||kja_vert_native::field<uint32_t>(args[0],4)!=id)return 1;
    }
    (void)self;busy=true;
    const bool story_panel=site==7&&k1intro_active_dialogue_panel(args[0]);
    k1intro_story_consumer=site==4||site==5||site==6||story_panel||departure;
    const bool allowed=boundary(story_panel?R::dialogue:reasons[site],site!=8);
    k1intro_story_consumer=false;
    busy=false;
    prologue_result(site,allowed);
    if(site==3&&allowed)notify_preload(site,self,args);
    if(allowed&&sblive02_save_observer&&(site==0||site==2||site==3))
        sblive02_save_observer(site,args);
    if(site==8&&!allowed){pause_pending=true;pause_epoch=epoch;memcpy(pause_args,args,sizeof(pause_args));}
    // Native death effects must never be suppressed/resurrected by a bridge.
    // A no-clear death is explicitly reported by the boundary, not hidden.
    return allowed||site==9;
}
inline int __cdecl before(unsigned site,uintptr_t self,const uint32_t* args){
    alignas(16) unsigned char fp[512];_fxsave(fp);int result=0;
    __try{result=before_inner(site,self,args);}__except(EXCEPTION_EXECUTE_HANDLER){busy=false;k1intro_story_consumer=false;result=1;
        if(site==12){kja_engine13s_native::held=false;kja_engine13s_native::enabled=false;}}
    _fxrstor(fp);return result;
}
#define VERT02_ENTRY(NAME,INDEX,CLEANUP) \
inline __declspec(naked) void NAME(){ \
    __asm pushfd \
    __asm pushad \
    __asm lea eax,[esp+40] \
    __asm mov ecx,[esp+24] \
    __asm push eax \
    __asm push ecx \
    __asm push INDEX \
    __asm call before \
    __asm add esp,12 \
    __asm test eax,eax \
    __asm jz denied \
    __asm popad \
    __asm popfd \
    __asm jmp dword ptr [original+INDEX*4] \
    __asm denied: \
    __asm popad \
    __asm popfd \
    __asm xor eax,eax \
    __asm ret CLEANUP \
}
VERT02_ENTRY(save_entry,0,16)
VERT02_ENTRY(exit_entry,1,4)
VERT02_ENTRY(transition_save_entry,2,0)
VERT02_ENTRY(load_entry,3,8)
VERT02_ENTRY(dialogue_entry,4,12)
VERT02_ENTRY(stunt_entry,5,8)
VERT02_ENTRY(cutscene_entry,6,4)
VERT02_ENTRY(menu_entry,7,12)
VERT02_ENTRY(pause_entry,8,12)
VERT02_ENTRY(death_entry,9,12)
VERT02_ENTRY(event_entry,10,8)
VERT02_ENTRY(destination_entry,11,4)
VERT02_ENTRY(loadscreen_hide_entry,12,12)
#undef VERT02_ENTRY
// CHARGENK1_01: recognize only this owner's installed six-byte AddPanel hook.
// Do not relax the generic five-byte transparent-detour predicate.
inline bool owns_menu_callee(uintptr_t address,const char* expected){
    if(address!=0x410530||!expected||!thread||GetCurrentThreadId()!=thread||!original[7])return false;
    __try{
        const auto* p=reinterpret_cast<const unsigned char*>(address);
        if(p[0]!=0xe9||p[5]!=0x90||std::memcmp(p+6,expected+6,2))return false;
        int32_t jump=0;std::memcpy(&jump,p+1,4);
        if(address+5+static_cast<uintptr_t>(static_cast<intptr_t>(jump))!=reinterpret_cast<uintptr_t>(&menu_entry))return false;
        const uintptr_t trampoline=reinterpret_cast<uintptr_t>(original[7]);
        MEMORY_BASIC_INFORMATION mbi{};
        if(!VirtualQuery(original[7],&mbi,sizeof mbi)||mbi.State!=MEM_COMMIT||
           (mbi.Protect&(PAGE_GUARD|PAGE_NOACCESS))||
           !(mbi.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)))return false;
        const uintptr_t base=reinterpret_cast<uintptr_t>(mbi.BaseAddress);
        if(trampoline<base||mbi.RegionSize<11||trampoline-base>mbi.RegionSize-11)return false;
        const auto* t=reinterpret_cast<const unsigned char*>(trampoline);
        if(std::memcmp(t,expected,6)||t[6]!=0xe9)return false;
        int32_t back=0;std::memcpy(&back,t+7,4);
        return trampoline+11+static_cast<uintptr_t>(static_cast<intptr_t>(back))==address+6;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline bool install(){
    struct Site {uintptr_t address;unsigned size;uint8_t bytes[9];void (*entry)();};
    const Site sites[]={
        {0x52f610,5,{0x55,0x8b,0xec,0x6a,0xff},save_entry},
        {0x530170,6,{0x55,0x8b,0xec,0x83,0xec,0x2c},exit_entry},
        {0x530660,5,{0x55,0x8b,0xec,0x6a,0xff},transition_save_entry},
        {0x531c50,5,{0x55,0x8b,0xec,0x6a,0xff},load_entry},
        {0x545760,5,{0x55,0x8b,0xec,0x6a,0xff},dialogue_entry},
        {0x6c53f0,5,{0x55,0x8b,0xec,0x6a,0xff},stunt_entry},
        {0x7d0af0,7,{0x55,0x8b,0xec,0x51,0x89,0x4d,0xfc},cutscene_entry},
        {0x410530,6,{0x55,0x8b,0xec,0x83,0xec,0x08},menu_entry},
        {0x784740,9,{0x55,0x8b,0xec,0x81,0xec,0x8c,0x01,0,0},pause_entry},
        {0x597d90,5,{0x55,0x8b,0xec,0x6a,0xff},death_entry},
        {0x7b12c0,5,{0x55,0x8b,0xec,0x6a,0xff},event_entry},
        {0x51bea0,6,{0x55,0x8b,0xec,0x83,0xec,0x08},destination_entry},
        {0x7983e0,6,{0x55,0x8b,0xec,0x83,0xec,0x38},loadscreen_hide_entry}};
    // All-or-none preflight; no site contains a relative instruction. No thread
    // suspends or remote process access. initialize() already passed exact SHA.
    // A mismatched new destination site disables only that observer. The
    // original eleven-site transaction and LoadGame observer remain exact.
    unsigned count=11;preload_destination=false;
    if(preload&&!memcmp(reinterpret_cast<void*>(sites[11].address),sites[11].bytes,sites[11].size)){count=12;preload_destination=true;}
    hold_qualified=false;
    if(count==12&&kja_engine13s_native::on_hide&&!memcmp(reinterpret_cast<void*>(sites[12].address),sites[12].bytes,sites[12].size)){count=13;hold_qualified=true;}
    for(unsigned i=0;i<count;++i){const auto& s=sites[i];if(memcmp(reinterpret_cast<void*>(s.address),s.bytes,s.size))return false;}
    auto code=(uint8_t*)VirtualAlloc(nullptr,count*32,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);if(!code)return false;
    for(unsigned i=0;i<count;++i){auto& s=sites[i];auto p=code+i*32;memcpy(p,s.bytes,s.size);p[s.size]=0xe9;
        const auto rel=uint32_t(s.address+s.size-reinterpret_cast<uintptr_t>(p+s.size+5));memcpy(p+s.size+1,&rel,4);}
    DWORD old=0;if(!VirtualProtect(code,count*32,PAGE_EXECUTE_READ,&old)){VirtualFree(code,0,MEM_RELEASE);return false;}
    DWORD protections[13]{};unsigned prepared=0;
    for(;prepared<count;++prepared)if(!VirtualProtect(reinterpret_cast<void*>(sites[prepared].address),sites[prepared].size,PAGE_EXECUTE_READWRITE,&protections[prepared]))break;
    if(prepared!=count){for(unsigned i=0;i<prepared;++i)VirtualProtect(reinterpret_cast<void*>(sites[i].address),sites[i].size,protections[i],&old);VirtualFree(code,0,MEM_RELEASE);return false;}
    for(unsigned i=0;i<count;++i){const auto& s=sites[i];original[i]=code+i*32;uint8_t jump[9];memset(jump,0x90,sizeof(jump));jump[0]=0xe9;
        const uint32_t rel=uint32_t(reinterpret_cast<uintptr_t>(s.entry)-s.address-5);memcpy(jump+1,&rel,4);memcpy(reinterpret_cast<void*>(s.address),jump,s.size);}
    for(unsigned i=0;i<count;++i)VirtualProtect(reinterpret_cast<void*>(sites[i].address),sites[i].size,protections[i],&old);
    FlushInstructionCache(GetCurrentProcess(),nullptr,0);thread=GetCurrentThreadId();return true;
}
}
