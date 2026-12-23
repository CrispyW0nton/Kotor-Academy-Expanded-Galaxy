#include "Common.h"
#include "GameAPI/GameVersion.h"
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cmath>


// Installer-assigned IDs; defaults retain existing development installations.
static int BasiliskInstalledId(const char* key, int fallback, int maximum) {
    char path[MAX_PATH] = {};
    DWORD length = GetModuleFileNameA(nullptr, path, MAX_PATH);
    if (!length || length >= MAX_PATH) return fallback;
    char* slash = std::strrchr(path, '\\');
    if (!slash) return fallback;
    if (static_cast<size_t>(slash - path) + sizeof("\\basilisk_install.ini") > MAX_PATH) return fallback;
    std::strcpy(slash, "\\basilisk_install.ini");
    int value = static_cast<int>(GetPrivateProfileIntA("Basilisk", key, fallback, path));
    return value >= 0 && value <= maximum ? value : fallback;
}

// Exact stock Steam build qualified against the development baseline.
// See release-audit/stock-runtime-qualification.json; hook byte guards remain.
static bool BasiliskSupportedBuild() {
    const auto sha = GameVersion::GetVersionSha();
    return sha == "306F3CF9C45B8D9A086AFE10964A3512FC202477D7F8398511B297550990AE51" ||
           sha == "6A522E71631DCEE93467BD2010F3B23D9145326E1E2E89305F13AB104DBBFFEF";
}

// Exact-build bridge from an explicitly namespaced NWScript request to the
// ordinary server blaster-projectile message. Never starts an attack action.
// Native client projectile simulation owns motion and target attachment.
namespace {
struct V { float x,y,z; };
unsigned char ammoId() { static const int id = BasiliskInstalledId("NoseAmmo", 7, 254); return static_cast<unsigned char>(id); }
template<class T> T& at(void* p, unsigned n) { return *reinterpret_cast<T*>(static_cast<unsigned char*>(p)+n); }
bool finite(V v) { return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z); }
V add(V a,V b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
V sub(V a,V b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
float length(V v) { return std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z); }
V rotate(V p,const float* q,float s) {
    const float w=q[0],x=q[1],y=q[2],z=q[3];
    const float norm=w*w+x*x+y*y+z*z;
    if (!std::isfinite(norm)||std::fabs(norm-1)>0.03f||!std::isfinite(s)||s<=0||s>10) return {NAN,NAN,NAN};
    return {s*((1-2*y*y-2*z*z)*p.x+(2*x*y-2*z*w)*p.y+(2*x*z+2*y*w)*p.z),
            s*((2*x*y+2*z*w)*p.x+(1-2*x*x-2*z*z)*p.y+(2*y*z-2*x*w)*p.z),
            s*((2*x*z-2*y*w)*p.x+(2*y*z+2*x*w)*p.y+(1-2*x*x-2*y*y)*p.z)};
}
void* creature(uint32_t id) {
    auto app=*reinterpret_cast<void**>(0xa1b4a4);
    if(!app)return nullptr;
    auto server=at<void*>(app,8);
    return reinterpret_cast<void*(__thiscall*)(void*,uint32_t)>(0x51c100)(server,id&0x7fffffff);
}
bool basilisk(void* p) {
    if(!p||at<unsigned char>(p,8)!=5)return false;
    auto tag=at<const char*>(p,0x18);
    return tag&&_stricmp(tag,"BO_Iziz_Basilisk")==0;
}
void* findNode(void* n,void* gob,unsigned key,int& budget,int depth) {
    if(!n||--budget<0||depth>24||at<void*>(n,0x40)!=gob)return nullptr;
    if(at<unsigned>(n,0x28)==key)return n;
    auto count=at<unsigned>(n,0x34);
    if(count>256)return nullptr;
    auto children=at<void**>(n,0x30);
    for(unsigned i=0;i<count;++i) if(auto found=findNode(children[i],gob,key,budget,depth+1))return found;
    return nullptr;
}
bool muzzle(void* actor,V& out) {
    auto client=at<void*>(actor,0x264); if(!client)return false;
    if((at<unsigned>(client,4)^0x80000000)!=at<unsigned>(actor,4))return false;
    auto visual=at<void*>(client,0x68); if(!visual)return false;
    auto gob=at<void*>(visual,0xb8); if(!gob)return false;
    auto model=at<void*>(gob,0x84);
    if(!model||_strnicmp(static_cast<char*>(model)+8,"c_bslkenemy",12))return false;
    auto root=at<void*>(gob,0x98);int budget=512;
    auto node=findNode(root,gob,37,budget,0);if(!node)return false;
    auto parent=at<void*>(node,0x3c);
    if(!parent||at<unsigned>(parent,0x28)!=36)return false;
    // Model g000 front face is y=4.875724; muzzle just clears that face.
    V p{0,4.89f,2.989934444f};int depth=0;
    for(auto n=node;n;n=at<void*>(n,0x3c)) {
        if(++depth>24||at<void*>(n,0x40)!=gob)return false;
        p=add(rotate(p,&at<float>(n,0x14),at<float>(n,0x24)),at<V>(n,8));
    }
    out=add(rotate(p,&at<float>(gob,0xb0),at<float>(gob,0x1e0)),at<V>(gob,0xa4));
    return finite(out)&&length(sub(out,at<V>(actor,0x94)))<20;
}
void request(void* frame) {
    // 68F301: PrintString has popped its owned CExoString into EBP-18.
    auto bp=static_cast<unsigned char*>(frame);
    auto text=*reinterpret_cast<const char**>(bp-0x18);
    auto size=*reinterpret_cast<unsigned*>(bp-0x14);
    if(!text||size>128||std::strncmp(text,"BO_NOSE13 ",10))return;
    unsigned source,target,token,index;int end=0;
    if(std::sscanf(text,"BO_NOSE13 %x %x %u %u%n",&source,&target,&token,&index,&end)!=4||text[end]!=0||index>37||token>126)return;
    auto actor=creature(source);auto victim=creature(target);
    if(!basilisk(actor)||!victim||actor==victim||at<unsigned>(actor,0x90)!=at<unsigned>(victim,0x90))return;
    if(at<unsigned char>(actor,0x128+26)!=token||at<unsigned char>(actor,0x128+27)!=1||at<unsigned char>(actor,0x128+25)!=0)return;
    V start; if(!muzzle(actor,start))return;
    V aim=at<V>(victim,0x94);aim.z+=1.1f;
    float distance=length(sub(aim,start));if(!finite(aim)||distance<0.3f||distance>45)return;
    int milliseconds=static_cast<int>(distance*1000.0f/32.0f+0.5f);
    // Short-range bolts need several visible updates, not a one-frame arrival.
    if(milliseconds<400)milliseconds=400;
    using Emit=void(__thiscall*)(void*,uint32_t,uint32_t,const V*,const V*,int,unsigned char,int,unsigned char,unsigned char,int);
    // 547EC0 consumes 40 argument bytes and sends message 0x22/subtype 2
    // through 642210 (the matching decoder is 828B30). Do not use 548090:
    // that sends subtype 1, whose spell-projectile payload is different.
    // Hand 3 bypasses weapon-hook lookup;
    // variation 254 is a private marker, rewritten before ammo/model lookup.
    reinterpret_cast<Emit>(0x547ec0)(actor,source,target,&start,&aim,milliseconds,1,3,ammoId(),254,0);
    at<unsigned char>(actor,0x128+23)=static_cast<unsigned char>(index+1);
    static LONG count=0;
    if(InterlockedIncrement(&count)<=100)
        debugLog("[BasiliskNoseProjectilesK2] native request source=%08X target=%08X token=%u shot=%u start=(%.3f,%.3f,%.3f) end=(%.3f,%.3f,%.3f) ms=%d\n",source,target,token,index,start.x,start.y,start.z,aim.x,aim.y,aim.z,milliseconds);
}
void packet(void* frame) {
    auto bp=static_cast<unsigned char*>(frame);
    if(*reinterpret_cast<int*>(bp-0x30)!=3||bp[-0x19]!=254)return;
    bp[-0x11]=255;bp[-0x19]=0; // no projectile if the source disappeared
    auto source=*reinterpret_cast<unsigned*>(bp-0x24);
    auto actor=creature(source); if(!basilisk(actor))return;
    V start;if(!muzzle(actor,start))return;
    *reinterpret_cast<V*>(bp-0x3c)=start;
    bp[-0x11]=ammoId();bp[-0x19]=0;
    static LONG count=0;
    if(InterlockedIncrement(&count)<=100)
        debugLog("[BasiliskNoseProjectilesK2] native client projectile source=%08X start=(%.3f,%.3f,%.3f) ammo=%u\n",source,start.x,start.y,start.z,static_cast<unsigned>(ammoId()));
}
}
extern "C" void __cdecl DispatchBasiliskNose(void* frame) {
    __try { request(frame); } __except(EXCEPTION_EXECUTE_HANDLER) { debugLog("[BasiliskNoseProjectilesK2] rejected unavailable request state\n"); }
}
extern "C" void __cdecl ResolveBasiliskNosePacket(void* frame) {
    __try { packet(frame); } __except(EXCEPTION_EXECUTE_HANDLER) { debugLog("[BasiliskNoseProjectilesK2] rejected unavailable client state\n"); }
}
BOOL WINAPI DllMain(HINSTANCE,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        if(!GameVersion::Initialize()||!BasiliskSupportedBuild())return FALSE;
        debugLog("[BasiliskNoseProjectilesK2] native nose projectile bridge loaded\n");
    } else if(reason==DLL_PROCESS_DETACH)GameVersion::Reset();
    return TRUE;
}

