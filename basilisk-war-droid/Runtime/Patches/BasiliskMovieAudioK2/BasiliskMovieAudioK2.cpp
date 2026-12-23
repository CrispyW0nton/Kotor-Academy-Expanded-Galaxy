#include "Common.h"
#include "GameAPI/GameVersion.h"
#include <cstring>

// Exact stock Steam build qualified against the development baseline.
// See release-audit/stock-runtime-qualification.json; hook byte guards remain.
static bool BasiliskSupportedBuild() {
    const auto sha = GameVersion::GetVersionSha();
    return sha == "306F3CF9C45B8D9A086AFE10964A3512FC202477D7F8398511B297550990AE51" ||
           sha == "6A522E71631DCEE93467BD2010F3B23D9145326E1E2E89305F13AB104DBBFFEF";
}

// Scope the legacy Bink output fallback to the custom invasion movie.
// Executed after native DirectSound backend selection, before BinkOpen.
extern "C" void __cdecl SelectBasiliskMovieAudio(void* frame) {
    __try {
        auto bp=static_cast<unsigned char*>(frame);
        auto movie=*reinterpret_cast<unsigned char**>(bp-0xf0);
        if(!movie)return;
        auto path=*reinterpret_cast<const char**>(movie+0x68);
        auto length=*reinterpret_cast<unsigned*>(movie+0x6c);
        if(!path||length==0||length>1024)return;
        // CExoString lengths can include the terminator. Bound the scan.
        unsigned n=0;while(n<length&&path[n])++n;
        if(n==0||n>=1024)return;
        unsigned base=0;for(unsigned i=0;i<n;++i)if(path[i]=='/'||path[i]=='\\')base=i+1;
        if(n-base!=12||_strnicmp(path+base,"OndMov07.bik",12)!=0)return;
        auto dll=GetModuleHandleA("binkw32.dll");if(!dll)return;
        auto output=GetProcAddress(dll,"_BinkOpenWaveOut@4");
        using SetSoundSystem=int(__stdcall*)(FARPROC,unsigned);
        auto set=reinterpret_cast<SetSoundSystem>(GetProcAddress(dll,"_BinkSetSoundSystem@8"));
        if(!output||!set)return;
        int result=set(output,0);
        debugLog("[BasiliskMovieAudioK2] OndMov07 selected WaveOut before BinkOpen; result=%d\n",result);
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        debugLog("[BasiliskMovieAudioK2] Unavailable movie state; retained native backend\n");
    }
}
BOOL WINAPI DllMain(HINSTANCE,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        if(!GameVersion::Initialize()||!BasiliskSupportedBuild())return FALSE;
        debugLog("[BasiliskMovieAudioK2] Scoped movie audio fallback loaded\n");
    } else if(reason==DLL_PROCESS_DETACH)GameVersion::Reset();
    return TRUE;
}
