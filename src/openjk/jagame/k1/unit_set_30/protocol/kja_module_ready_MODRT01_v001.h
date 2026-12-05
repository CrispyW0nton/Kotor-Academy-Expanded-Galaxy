/* MODRT01 v001: additive READY detail channel for the MOD01b module stream. GPL-2.0-only.
 * MOD01b ABI v2 (Local\KotorJABridge.module.MOD01.v1, 65856 B) is unchanged. The only v2 field this part uses is
 * kja_mod_status::reserved, which the JA game fills with the big-endian first four bytes of the loaded BSP's SHA-256
 * (0 = not verified). Full details live in this separate, optional mapping:
 *   Local\KotorJABridge.module.MODRT01.v1[.<KJA_TEST_SHM_SUFFIX>]
 * Two single-writer seqlock records: `engine` (JA engine decision for the request epoch: queued map, verified hashes,
 * frame, or the failure reason and idle fallback) and `game` (JA game result: READY on the bound map). A host may
 * ignore this mapping entirely; READY semantics on the MOD01b status are the same as before.
 */
#pragma once
#include "kja_module_MOD01b_v001.h"
#include <cstdio>
#include <cmath>
#define KJA_MODRT_NAME "Local\\EGTEST01_v002.KotorJABridge.module.MODRT01.v1"
#define KJA_MODRT_MAGIC 0x31545244u /* 'DRT1' */
#define KJA_MODRT_VERSION 1u
enum {
    KJA_MODRT_REC_LEGACY=1,  /* exempt legacy map (plcaa / KIT01): no objects2, no MOD01b teleport. C007: renamed from
                                KJA_MODRT_LEGACY, which protocol/kja_module_MODRT01_v001.h uses for K2 settings_flags */
    KJA_MODRT_IDLE=2,        /* engine sent JA to the idle map (or kept it inert) because the module is not READY */
    KJA_MODRT_HASH_OK=4,     /* BSP (and objects2 unless legacy) SHA-256 equal to the launch-checked manifest row */
    KJA_MODRT_FRAME_OK=8,    /* module frame equals the global KJA frame (36 u/m, zero origin, zero yaw) */
    KJA_MODRT_RELOADED=16    /* map was (re)loaded for this epoch; 0 = legacy map already resident */
};
#pragma pack(push,8)
struct kja_modrt_record {
    volatile uint32_t seq; uint32_t epoch; uint64_t qpc;
    uint32_t state,flags,matched,unmatched;           /* state uses the KJA_MOD_* values of MOD01b v2 */
    char module[32]; char map[32]; char reason[32]; char profile[32];
    unsigned char map_sha256[32]; unsigned char objects2_sha256[32];
    float units_per_metre; float origin_m[3]; float yaw_deg;
    kja_vec3 spawn; uint32_t reserved[4];
};
struct kja_modrt_shared {
    uint32_t magic,version,total_size,reserved[5];
    kja_modrt_record engine,game;
};
#pragma pack(pop)
static_assert(sizeof(kja_modrt_record)==272,"MODRT01 record ABI");
static_assert(sizeof(kja_modrt_shared)==576,"MODRT01 mapping ABI");

#ifdef _WIN32
namespace kja_modrt {
// Same reader/writer discipline as kja_mod::read/put (single writer per record).
class Mapping {
    HANDLE handle=nullptr;
public:
    kja_modrt_shared* data=nullptr;
    ~Mapping(){close();}
    void close(){if(data)UnmapViewOfFile(data);if(handle)CloseHandle(handle);data=nullptr;handle=nullptr;}
    bool open(bool create){
        if(!handle){
            char name[128]=KJA_MODRT_NAME,suffix[48]{};DWORD n=GetEnvironmentVariableA("KJA_TEST_SHM_SUFFIX",suffix,sizeof(suffix));
            if(n&&n<sizeof(suffix)){bool ok=true;for(DWORD i=0;i<n;++i){char c=suffix[i];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))ok=false;}
                if(ok){strcat_s(name,".");strcat_s(name,suffix);}}
            handle=create?CreateFileMappingA(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(kja_modrt_shared),name):OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,name);
            if(!handle)return false;const bool made=create&&GetLastError()!=ERROR_ALREADY_EXISTS;
            data=(kja_modrt_shared*)MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(kja_modrt_shared));
            if(!data){close();return false;}
            if(made){data->version=KJA_MODRT_VERSION;data->total_size=sizeof(*data);InterlockedExchange((volatile LONG*)&data->magic,KJA_MODRT_MAGIC);}
        }
        MemoryBarrier();return data->magic==KJA_MODRT_MAGIC&&data->version==KJA_MODRT_VERSION&&data->total_size==sizeof(*data);
    }
};
// "36,0,0,0,0" = units_per_metre, origin x/y/z metres, yaw degrees. Only the global frame is executable today:
// every KJA coordinate path (pose, follow, NPCs, combat, VFX) uses ja = k2 * units_per_metre with no offset.
struct Frame {float upm=36.f,origin[3]{0,0,0},yaw=0.f;};
inline bool parse_frame(const char* text,Frame& f){
    if(!text||!*text)return false;float v[5];int used=0;
    if(sscanf_s(text,"%f,%f,%f,%f,%f%n",&v[0],&v[1],&v[2],&v[3],&v[4],&used)!=5||text[used])return false;
    for(float x:v)if(!std::isfinite(x))return false;
    f.upm=v[0];f.origin[0]=v[1];f.origin[1]=v[2];f.origin[2]=v[3];f.yaw=v[4];return f.upm>0;
}
inline bool global_frame(const Frame& f){return f.upm==36.f&&f.origin[0]==0.f&&f.origin[1]==0.f&&f.origin[2]==0.f&&f.yaw==0.f;}
}
#endif
