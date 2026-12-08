// 2.0-only.
//  Engine-only inclusion after client.h. Supersedes KJA_ModuleEngineB (kja_module_engine_MOD01b_v001.h); never both.
//
//  Per MOD01b REQUEST epoch (K2 module m):
//    status row READY (kja_modules_status, written per launch by tools/check_modules_MODRT01_v001.py)
//    + kja_modules.ini enabled + map name kja_<m> + global frame + SHA-256 of maps/kja_<m>.bsp (and .objects2)
//    as resolved by THIS JA filesystem equal to the row  ->  devmap kja_<m> (legacy rows: only if not resident)
//    anything else -> the failure state, and JA goes to the idle map (kja_modrt_idle_map, default kja_idle), never
//    stays on kja_plcaa or a previous module map. If the idle map is not installed JA stays inert (the game-side gate
//    refuses live/follow because the loaded map is not the K2 module's map).
//  VERT05 peer restarts do not pass module cvars; when kja_modules_status is empty JA execs kja_modules_launch.cfg,
//  which the launch checker writes beside kja.cfg in fs_homepath/base.
#pragma once
#include "kja_module_MOD01b_v001.h"
#include "kja_module_ready_MODRT01_v001.h"
#include "kja_module_MODRT01_v001.h" // K2 request settings_flags (LEGACY/HELD) for the epoch-0 legacy path
#include "kja_sha256_MODRT01_v001.h"
#include "kja_modrt_status_TARISPEER40_v001.h"
#include <string>
namespace kja_modrt_engine {
struct Decision {
    uint32_t state=KJA_MOD_BAD_REQUEST,flags=0;bool legacy=false;
    char map[32]{},reason[32]{},profile[32]{},frame_text[64]{};
    unsigned char bsp[32]{},objects2[32]{};char bsp_hex[65]{},objects2_hex[65]{};
    kja_modrt::Frame frame;
};
static void fail(Decision& d,uint32_t state,const char* why){d.state=state;Q_strncpyz(d.reason,why,sizeof(d.reason));}
// Chunked read through the JA search path: the bytes hashed are the bytes devmap will load.
static bool hash_file(const char* qpath,unsigned char (&raw)[32]){
    fileHandle_t f=0;const long len=FS_FOpenFileRead(qpath,&f,qtrue);
    if(len<=0||!f){if(f)FS_FCloseFile(f);return false;}
    kja_sha256::Ctx ctx;static unsigned char buffer[1<<16];long left=len;
    while(left>0){const int want=left>long(sizeof(buffer))?int(sizeof(buffer)):int(left);const int got=FS_Read(buffer,want,f);
        if(got<=0)break;ctx.update(buffer,size_t(got));left-=got;}
    FS_FCloseFile(f);if(left)return false;ctx.final(raw);return true;
}
// Log a persistent wait once per stage while the coordinator enables diagnosis.
static void waiting(const char* stage, const kja_mod_request* request=nullptr){
    static std::set<const char*> logged;
    if(!stage||logged.count(stage))return;
    if(Cvar_Get("kja_modrt_diag","0",0)->integer){
        logged.insert(stage);
        Com_Printf("MODRT01 POLL stage=%s ca=%d epoch=%u flags=%u frame=%u module=%.16s campaign=%s\n",
            stage,int(cls.state),request?request->epoch:0,request?request->flags:0,
            request?request->frame:0,request?request->module:"-",Cvar_Get("kja_campaign","k2",0)->string);
    }
}
static Decision decide(const kja_mod_request& r){
    Decision d;
    const std::string expected_map=kja_modb::map_name(r.module);
    Q_strncpyz(d.map,expected_map.c_str(),sizeof(d.map));
    Q_strncpyz(d.reason,"queued",sizeof(d.reason));
    if(expected_map.empty()){fail(d,KJA_MOD_BAD_REQUEST,"map_name");return d;}
    const char* status=Cvar_Get("kja_modules_status","",0)->string;
    const char* ini=Cvar_Get("kja_modules_ini","",0)->string;
    if(!*status){fail(d,KJA_MOD_MISSING,"no_launch_status");return d;}
    kja_modrt_status::Row row;
    std::string status_text;
    if(!strcmp(status,"none")||!kja_table01::read_path(status,status_text)){
        fail(d,KJA_MOD_MISSING,"launch_status_io");return d;
    }
    const auto read=kja_modrt_status::select(status_text,r.module,row);
    if(read==kja_modrt_status::Result::malformed){fail(d,KJA_MOD_BAD_REQUEST,"launch_status_format");return d;}
    if(read==kja_modrt_status::Result::missing){fail(d,KJA_MOD_MISSING,"row_missing");return d;}
    Q_strncpyz(d.profile,row.profile.c_str(),sizeof(d.profile));
    const char* value=row.status.c_str();
    if(strcmp(value,"READY")){
        const uint32_t s=!strcmp(value,"stale")?KJA_MOD_STALE:!strcmp(value,"no_collision")?KJA_MOD_NO_COLLISION
            :!strcmp(value,"version")?KJA_MOD_VERSION_MISMATCH:!strcmp(value,"disabled")?KJA_MOD_DISABLED
            :!strcmp(value,"missing")?KJA_MOD_MISSING:KJA_MOD_UNQUALIFIED;
        char why[32];Com_sprintf(why,sizeof(why),"row_%s",value);fail(d,s,why);return d;
    }
    kja_modb::Settings cfg;std::string text;
    if(!kja_table01::read_path(ini,text)||!kja_modb::parse_ini(text,r.module,cfg)){fail(d,KJA_MOD_BAD_REQUEST,"modules_ini");return d;}
    if(!cfg.enabled||!cfg.force_fallback.empty()){fail(d,KJA_MOD_DISABLED,"ini_disabled");return d;}
    if(!kja_mod::pose_valid(r)||r.object_count>KJA_MOD_OBJECTS){fail(d,KJA_MOD_BAD_REQUEST,"request");return d;}
    if(!kja_modrt_status::map_matches(row,expected_map)){fail(d,KJA_MOD_BAD_REQUEST,"map_name");return d;}
    d.legacy=row.legacy=="1";
    if(row.frame.size()>=sizeof(d.frame_text)||!kja_modrt::parse_frame(row.frame.c_str(),d.frame)){
        fail(d,KJA_MOD_UNQUALIFIED,"frame_missing");return d;
    }
    Q_strncpyz(d.frame_text,row.frame.c_str(),sizeof(d.frame_text));
    if(!kja_modrt::global_frame(d.frame)){fail(d,KJA_MOD_UNQUALIFIED,"frame_unsupported");return d;}
    d.flags|=KJA_MODRT_FRAME_OK;
    unsigned char expected[32];char path[MAX_QPATH];
    if(!kja_sha256::parse(row.bsp.c_str(),expected)){fail(d,KJA_MOD_STALE,"hash_missing");return d;}
    Com_sprintf(path,sizeof(path),"maps/%s.bsp",d.map);
    if(!hash_file(path,d.bsp)){fail(d,KJA_MOD_MISSING,"bsp_missing");return d;}
    kja_sha256::hex(d.bsp,d.bsp_hex);
    if(memcmp(d.bsp,expected,32)){fail(d,KJA_MOD_STALE,"bsp_hash");return d;}
    if(!d.legacy){
        if(!kja_sha256::parse(row.objects2.c_str(),expected)){fail(d,KJA_MOD_STALE,"objects2_hash_missing");return d;}
        Com_sprintf(path,sizeof(path),"maps/%s.objects2",d.map);
        if(!hash_file(path,d.objects2)){fail(d,KJA_MOD_MISSING,"objects2_missing");return d;}
        kja_sha256::hex(d.objects2,d.objects2_hex);
        if(memcmp(d.objects2,expected,32)){fail(d,KJA_MOD_STALE,"objects2_hash");return d;}
    }
    d.flags|=KJA_MODRT_HASH_OK|(d.legacy?KJA_MODRT_REC_LEGACY:0u);d.state=KJA_MOD_QUEUED;return d;
}
}
// (M3 + L6): K2 publishes its legacy exemption (plcaa) as epoch 0 + settings LEGACY (HELD while JA is on
// another map). The engine verifies the module once per map instance (status row READY + legacy=1 + BSP sha256, the
// same decide as an epoch) and exports kja_modrt_legacy_ok=<module>:<sha256>; the game's epoch-0 READY needs it.
// When JA has left kja_<module> (101per epoch, idle, VERT05 restart), it devmaps back once per module (+kja_startup 1).
// the latch clears when the map is resident.
// C007 integration: the residency bookkeeping runs BEFORE the ENABLED early return, so a resident
// LEGACY request with Live off still clears the devmap latch (and leaving the map still drops the verification); the
// epoch path also clears both latches whenever it issues a devmap (KJA_ModuleEngineRT). A stale latch can no longer
// keep plcaa from being re-devmapped after a 101per epoch moved JA away.
static void KJA_ModuleLegacyRT(const kja_mod_request& r,char (&devmapLatch)[32],char (&verified)[32]){
    using namespace kja_modrt_engine;
    if(!kja_mod_name_valid(r.module))return;
    char want[40];Q_strncpyz(want,kja_modb::map_name(r.module).c_str(),sizeof(want));
    char current[64]{};Cvar_VariableStringBuffer("mapname",current,sizeof(current));
    const bool resident=!Q_stricmp(current,want);
    if(resident)devmapLatch[0]=0;else verified[0]=0; // D2: before the ENABLED early return
    if(!(r.flags&KJA_MOD_ENABLED))return;
    if(resident){if(!strcmp(verified,r.module))return;}
    else if(!strcmp(devmapLatch,r.module))return;
    Decision d=decide(r);const bool ok=d.state==KJA_MOD_QUEUED&&d.legacy;
    char value[112]="";if(ok)Com_sprintf(value,sizeof(value),"%s:%s",r.module,d.bsp_hex);
    Cvar_Set("kja_modrt_legacy_ok",value);
    const char* action=ok?"verified":"refused";
    if(resident)Q_strncpyz(verified,r.module,sizeof(verified));
    else{
        Q_strncpyz(devmapLatch,r.module,sizeof(devmapLatch));
        if(ok){char cmd[160];Com_sprintf(cmd,sizeof(cmd),"devmap %s\nset kja_startup 1\nset kja_mod01_loaded_epoch 0\n",d.map);
            Cbuf_AddText(cmd);action="devmap";Q_strncpyz(verified,r.module,sizeof(verified));}
    }
    Com_Printf("MODRT01 ENGINE LEGACY k2 module=%s map=%s from=%s held=%d action=%s state=%u reason=%s legacy=%d sha256=%s\n",
        r.module,want,current[0]?current:"-",(r.settings_flags&KJA_MODRT_HELD)?1:0,action,d.state,d.reason,d.legacy?1:0,ok?d.bsp_hex:"-");
}
#include "kja_ready13r_engine_v003.h"
static void KJA_ModuleEngineRT(bool enabled){
    using namespace kja_modrt_engine;
    static kja_mod::Mapping maps;static kja_modrt::Mapping ext;static uint32_t queuedEpoch=0;static char queuedModule[32]{};
    static bool launchCfg=false;
    static uint32_t lastK2Frame=0;static bool haveK2Frame=false;static char legacyDevmap[32]{},legacyVerified[32]{};
    if(!enabled){waiting(Cvar_Get("kja_enable","0",0)->integer?"main_bridge":"kja_disabled");maps.close();ext.close();queuedEpoch=0;queuedModule[0]=0;launchCfg=false;
        haveK2Frame=false;lastK2Frame=0;legacyDevmap[0]=legacyVerified[0]=0;return;}
    if(!launchCfg){launchCfg=true;
        if(!*Cvar_Get("kja_modules_status","",0)->string){
            Cbuf_AddText("exec kja_modules_launch.cfg\n");
            Com_Printf("MODRT01 ENGINE kja_modules_status unset: exec kja_modules_launch.cfg\n");
            return; // decide nothing until the queued exec has run (next frame)
        }
    }
    // Only an active client on a loaded map decides: the startup +devmap (or a devmap queued here) must finish first.
    // so a resident legacy map is recognised and no request is judged against a half-loaded world.
    if(cls.state!=CA_ACTIVE){waiting("client_inactive");return;}
    const char* campaign=Cvar_Get("kja_campaign","k2",0)->string;
    const bool k1_enabled=Cvar_Get("kja_k1_campaign_runtime","0",0)->integer!=0;
    if(!kja_modb::campaign_session.bind(campaign,k1_enabled)){
        waiting("campaign_invalid");
        Cvar_Set("kja_mod01_loaded_epoch","0");Cvar_Set("kja_modrt_legacy_ok","");return;
    }
    kja_ready13r_engine::poll(); // parallel map preparation; no GAME readiness grant
    if(!maps.open(false)){waiting(maps.incompatible?"module_abi":"module_closed");return;}
    kja_mod_request r{};
    if(!kja_mod::read(maps.data->request,r)){waiting("request_busy");return;}
    if(!kja_mod::fresh(r.qpc)){waiting("request_stale",&r);return;}
    // (H2): the K2 bridge frame counter restarts with K2.
    // relaunch: forget the epoch latch and the loaded-epoch token so the next epoch devmaps a fresh world (fresh
    // kja_startup grant, fresh object rebind) even if the new K2 session reuses an epoch number.
    if(haveK2Frame&&r.frame<lastK2Frame){
        Com_Printf("MODRT01 ENGINE K2 restart frame=%u<%u: reset epoch latch %u/%s, loaded token and legacy latches\n",
            r.frame,lastK2Frame,queuedEpoch,queuedModule[0]?queuedModule:"-");
        queuedEpoch=0;queuedModule[0]=0;legacyDevmap[0]=legacyVerified[0]=0;
        Cvar_Set("kja_mod01_loaded_epoch","0");Cvar_Set("kja_modrt_legacy_ok","");
    }
    lastK2Frame=r.frame;haveK2Frame=true;
    if(!r.epoch&&(r.settings_flags&KJA_MODRT_LEGACY)){KJA_ModuleLegacyRT(r,legacyDevmap,legacyVerified);return;}
    constexpr uint32_t required=KJA_MOD_ENABLED|KJA_MOD_LOAD_FINISHED|KJA_MOD_OBJECTS_VALID;
    if((r.flags&required)!=required||!r.epoch||!kja_mod_name_valid(r.module)){
        waiting("request_inactive",&r);return;
    }
    waiting(nullptr);
    if(r.epoch==queuedEpoch&&!strcmp(r.module,queuedModule))return;
    if(Cvar_Get("kja_modrt_diag","0",0)->integer){
        Com_Printf("MODRT01 ROUTE campaign=%s epoch=%u ini=\"%s\" status=\"%s\"\n",
            campaign,r.epoch,Cvar_Get("kja_modules_ini","",0)->string,Cvar_Get("kja_modules_status","",0)->string);
    }
    queuedEpoch=r.epoch;Q_strncpyz(queuedModule,r.module,sizeof(queuedModule));
    Decision d=decide(r);
    char current[64]{};Cvar_VariableStringBuffer("mapname",current,sizeof(current));
    const bool queued=d.state==KJA_MOD_QUEUED;
    const bool prepared=queued&&kja_ready13r_engine::consume(r,d,current);
    // Game-side READY detail, set before any devmap. The game accepts it only for this epoch and module.
    char epoch[16];Com_sprintf(epoch,sizeof(epoch),"%u",r.epoch);
    Cvar_Set("kja_modrt_epoch",epoch);Cvar_Set("kja_modrt_module",r.module);
    Cvar_Set("kja_modrt_state",queued?"queued":d.reason);Cvar_Set("kja_modrt_legacy",queued&&d.legacy?"1":"0");
    Cvar_Set("kja_modrt_map_sha256",queued?d.bsp_hex:"");Cvar_Set("kja_modrt_objects2_sha256",queued?d.objects2_hex:"");
    Cvar_Set("kja_modrt_frame",queued?d.frame_text:"");Cvar_Set("kja_modrt_profile",d.profile);
    Cvar_Set("kja_mod01_loaded_epoch","0");Cvar_Set("kja_mod01_probe_done","");
    const char* action="none";char cmd[256];
    if(queued){
        if(prepared||(d.legacy&&!Q_stricmp(current,d.map))){
            // Exempt legacy map already resident: keep its world (arena saves), only stamp the epoch.
            Com_sprintf(cmd,sizeof(cmd),"set kja_mod01_loaded_epoch %u\n",r.epoch);action="resident";
        }else{
            // Token executes after devmap, including same-name save loads. kja_startup re-runs the launch-time
            // Force/loadout grant on the fresh world, exactly as a cold start on that map would.
            Com_sprintf(cmd,sizeof(cmd),"devmap %s\nset kja_startup 1\nset kja_mod01_loaded_epoch %u\n",d.map,r.epoch);
            action="devmap";d.flags|=KJA_MODRT_RELOADED;
        }
        Cbuf_AddText(cmd);
        if(!strcmp(action,"devmap"))legacyDevmap[0]=legacyVerified[0]=0; // D2: JA leaves any legacy map instance
    }else{
        d.flags|=KJA_MODRT_IDLE;
        const char* idle=Cvar_Get("kja_modrt_idle_map","kja_idle",0)->string;char path[MAX_QPATH];
        bool valid=*idle&&strlen(idle)<32;for(const char* p=idle;valid&&*p;++p)if(!((*p>='a'&&*p<='z')||(*p>='0'&&*p<='9')||*p=='_'))valid=false;
        if(!valid)action="inert";
        else if(!Q_stricmp(current,idle))action="idle_resident";
        else{
            Com_sprintf(path,sizeof(path),"maps/%s.bsp",idle);
            if(FS_ReadFile(path,NULL)>0){Com_sprintf(cmd,sizeof(cmd),"devmap %s\n",idle);Cbuf_AddText(cmd);action="devmap_idle";
                legacyDevmap[0]=legacyVerified[0]=0;} // D2: the epoch path devmapped JA away
            else action="inert_idle_missing";
        }
    }
    kja_mod_status s{};s.epoch=r.epoch;s.qpc=kja_mod::now();s.host_frame=r.frame;s.state=d.state;
    Q_strncpyz(s.map,d.map,sizeof(s.map));s.reserved=queued?kja_sha256::prefix32(d.bsp):0u;
    kja_mod::put(maps.data->engine,s);
    if(ext.open(true)){
        kja_modrt_record e{};e.epoch=r.epoch;e.qpc=s.qpc;e.state=d.state;e.flags=d.flags;
        // map = the world JA is (about to be) on: the module map when queued, else idle or the inert current map.
        const char* target=queued?d.map:(!strcmp(action,"devmap_idle")||!strcmp(action,"idle_resident"))
            ?Cvar_Get("kja_modrt_idle_map","kja_idle",0)->string:current;
        Q_strncpyz(e.module,r.module,sizeof(e.module));Q_strncpyz(e.map,target,sizeof(e.map));
        Q_strncpyz(e.reason,queued?action:d.reason,sizeof(e.reason));Q_strncpyz(e.profile,d.profile,sizeof(e.profile));
        if(queued){memcpy(e.map_sha256,d.bsp,32);if(!d.legacy)memcpy(e.objects2_sha256,d.objects2,32);}
        e.units_per_metre=d.frame.upm;memcpy(e.origin_m,d.frame.origin,sizeof(e.origin_m));e.yaw_deg=d.frame.yaw;e.spawn=r.spawn;
        kja_mod::put(ext.data->engine,e);
    }
    Com_Printf("MOD01b ENGINE epoch=%u map=%s state=%u\n",s.epoch,s.map,s.state);
    Com_Printf("MODRT01 ENGINE epoch=%u module=%s map=%s state=%u reason=%s action=%s from=%s sha256=%s frame=%s legacy=%d profile=%s\n",
        r.epoch,r.module,d.map,d.state,d.reason,action,current[0]?current:"-",queued?d.bsp_hex:"-",
        d.frame_text[0]?d.frame_text:"-",d.legacy?1:0,d.profile[0]?d.profile:"-");
}
