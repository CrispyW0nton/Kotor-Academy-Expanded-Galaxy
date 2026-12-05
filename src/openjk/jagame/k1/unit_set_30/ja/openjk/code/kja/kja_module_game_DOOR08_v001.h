// DOOR08 v001 game side: fork of kja_module_game_MODRT01_v001.h (MOD01b game adapter + MODRT01 per-module live gate).
// GPL-2.0-only. Supersedes kja_module_game_MODRT01_v001.h in kja_game.cpp; never include both in one build.
// DOOR08 changes from MODRT01 v001 (evidence: research/door08_v001/findings_v001.json):
//  - K2 frame of kja_mod_object::yaw [C]: the bridge snapshot (module_snapshot_MOD01b_v002.h) publishes
//    atan2(orientation +0xa0), and K2 derives that vector with QuaternionToYAxis (0x46ce40) from the GIT Bearing
//    quaternion (LoadDoors 0x5266f0 -> SetQuaternionFromAxisAngle 0x5195a0 -> CSWSDoor::SetOrientationQuaternion
//    0x61d860; LoadPlaceables -> CSWSPlaceable::SetOrientation 0x5f6990): (-sin b, cos b), so yaw_k2 = Bearing + pi/2.
//    COLL01 objects2 stores the raw Bearing, so kja_modb::moved() flagged every object (c007 v002: 70/70 "moved",
//    collision=none). Comparison now uses Bearing + pi/2 with explicit tolerances (2 cm horizontal, 10 cm vertical,
//    1 deg) and logs the residuals (DOOR08 BIND per epoch, residuals on every DYNAMIC moved line).
//  - cgame solidity [C]: SV_LinkEntity sets s.solid=SOLID_BMODEL for every brush model and cgame CG_Trace
//    (cg_predict.cpp CG_ClipMoveToEntities) clips against every SOLID_BMODEL inline model regardless of ent->contents,
//    so the 3P camera (CAM01 / stock MASK_CAMERACLIP) hit open and dynamic objects. Non-solid objects now also clear
//    s.solid (re-applied every tick; restored on solid).
//  - a door that turns solid (native close) while the JA player's hull overlaps it is deferred until the player
//    leaves (DOOR08 DEFER / SOLID lines); door state changes are logged (DOOR08 STATE).
//  - test-only probe (cvar kja_door08_probe=1 + maps/<map>.door08): per-door hull / world-only / camera traces across
//    the doorway after every state change (DOOR08 PROBE), proving closed=solid, open=passable, no static leaf.
// MODRT01 v001 changes from MOD01b v003 (kept):
//  - READY needs the engine's verified detail for this epoch (kja_modrt_* cvars: content hash, frame, legacy flag);
//    an old engine (no MODRT01) therefore never produces READY with this game DLL (fail closed);
//  - legacy rows (plcaa / KIT01 exemption) go READY on the resident map without objects2 and without a teleport;
//  - READY carries the BSP hash prefix in kja_mod_status::reserved and full detail in the MODRT01 mapping;
//  - gate(): JA may own (live) the player only on a READY map that is the K2 module's own map, and may follow K2
//    kinematically only on that module's map. Never on kja_plcaa (or kja_idle) for another module.
#pragma once
#include "kja_module_identity_MOD01b_v001.h"
#include "kja_module_ready_MODRT01_v001.h"
#include "kja_module_MODRT01_v001.h" // C007: K2 request settings_flags (MANIFEST/LEGACY/HELD/READY)
#include "kja_sha256_MODRT01_v001.h"
#include "kja_spawn_game_SPAWNSLOPE01_v001.h" // SPAWNSLOPE01 v001: slope-aware epoch placement ([spawnslope] in kja_modules.ini)
#include <cstdio>
#include <vector>
namespace kja_door08 {
// See the header comment: K2 publishes yaw = Bearing + pi/2 (Y axis of the Bearing quaternion).
constexpr float kYawOffset=1.57079632679489662f;
constexpr float kMaxXY=.02f,kMaxZ=.10f,kMaxYawDeg=1.f;
struct Residual {float dxy=0,dz=0,dyaw_deg=0;};
inline Residual residual(const kja_modb::Identity& a,const kja_mod_object& b){
    Residual r;const float x=a.p[0]-b.position.x,y=a.p[1]-b.position.y;r.dxy=std::sqrt(x*x+y*y);r.dz=std::fabs(a.p[2]-b.position.z);
    const float d=b.yaw-(a.yaw+kYawOffset);r.dyaw_deg=std::fabs(std::atan2(std::sin(d),std::cos(d)))*57.2957795f;return r;
}
// NaN anywhere -> moved (every comparison is false).
inline bool moved(const Residual& r){return !(r.dxy<=kMaxXY&&r.dz<=kMaxZ&&r.dyaw_deg<=kMaxYawDeg);}
// Test-only doorway line in metres: a -> b across the leaf at floor height z (maps/<map>.door08, "DOOR08 1" header).
struct Probe {unsigned index=0;float a[2]{},b[2]{},z=0;};
}
namespace kja_module_game_rt {
struct Object {char kind;unsigned index;float p[3];float yaw;uint32_t tag,resref,initial;
    uint32_t bound=0;int defaults=CONTENTS_SOLID;bool warned=false,dynamic=false;
    // DOOR08: last logged door state, solid deferral, probe schedule.
    uint32_t lastOpen=0xffffffffu,lastPending=0xffffffffu;int lastContents=-1;int deferredSince=-1;int probeDue=-1;};
static std::vector<kja_door08::Probe> doorProbes;static bool doorProbesLoaded=false;static uint32_t door08Summary=0;
static kja_mod::Mapping maps;static std::vector<Object> objects;
static char loaded[32]{};static uint32_t appliedEpoch=0,boundEpoch=0;
static int lastTime=-1;static bool metadataOK=false,probed=false,audited=false;
static kja_vec3 actualSpawn{};static kja_modb::Settings settings;
static std::vector<uint32_t> dynamicLogged;
static kja_modrt::Mapping ext;static uint32_t readyLogged=0;
struct Detail {bool legacy=false;uint32_t prefix=0;unsigned char sha[32]{},objects2[32]{};char sha_hex[65]{},frame[64]{},profile[32]{};kja_modrt::Frame f;};
// The engine verified this epoch's map (hash of the bytes devmap loads, global frame) before queuing it.
static bool detail(const kja_mod_request& r,Detail& d){
    char text[96]{};gi.Cvar_VariableStringBuffer("kja_modrt_epoch",text,sizeof(text));
    if(uint32_t(strtoul(text,nullptr,10))!=r.epoch)return false;
    gi.Cvar_VariableStringBuffer("kja_modrt_module",text,sizeof(text));if(strcmp(text,r.module))return false;
    gi.Cvar_VariableStringBuffer("kja_modrt_state",text,sizeof(text));if(strcmp(text,"queued"))return false;
    gi.Cvar_VariableStringBuffer("kja_modrt_map_sha256",text,sizeof(text));if(!kja_sha256::parse(text,d.sha))return false;
    kja_sha256::hex(d.sha,d.sha_hex);d.prefix=kja_sha256::prefix32(d.sha);
    gi.Cvar_VariableStringBuffer("kja_modrt_frame",d.frame,sizeof(d.frame));
    if(!kja_modrt::parse_frame(d.frame,d.f)||!kja_modrt::global_frame(d.f))return false;
    gi.Cvar_VariableStringBuffer("kja_modrt_legacy",text,sizeof(text));d.legacy=!strcmp(text,"1");
    gi.Cvar_VariableStringBuffer("kja_modrt_objects2_sha256",text,sizeof(text));if(!d.legacy&&!kja_sha256::parse(text,d.objects2))return false;
    gi.Cvar_VariableStringBuffer("kja_modrt_profile",d.profile,sizeof(d.profile));
    return true;
}
static void publish(const kja_mod_request& r,const kja_mod_status& s,const Detail& d,const char* name){
    if(!ext.open(true))return;
    kja_modrt_record e{};e.epoch=r.epoch;e.qpc=s.qpc;e.state=s.state;
    e.flags=KJA_MODRT_HASH_OK|KJA_MODRT_FRAME_OK|(d.legacy?KJA_MODRT_REC_LEGACY:0u);
    e.matched=s.matched_objects;e.unmatched=s.missing_objects;
    Q_strncpyz(e.module,r.module,sizeof(e.module));Q_strncpyz(e.map,name,sizeof(e.map));
    Q_strncpyz(e.reason,"ready",sizeof(e.reason));Q_strncpyz(e.profile,d.profile,sizeof(e.profile));
    memcpy(e.map_sha256,d.sha,32);memcpy(e.objects2_sha256,d.objects2,32);
    e.units_per_metre=d.f.upm;memcpy(e.origin_m,d.f.origin,sizeof(e.origin_m));e.yaw_deg=d.f.yaw;e.spawn=s.spawn;
    kja_mod::put(ext.data->game,e);
}
static gentity_t* entity(const Object& o){char target[40];Com_sprintf(target,sizeof(target),"kja_%c%u",o.kind,o.index);
    for(int i=1;i<ENTITYNUM_WORLD;++i)if(g_entities[i].inuse&&g_entities[i].targetname&&!strcmp(g_entities[i].targetname,target))return &g_entities[i];return nullptr;}
static void metadata(const char* name){
    objects.clear();dynamicLogged.clear();metadataOK=false;char path[MAX_QPATH];
    Com_sprintf(path,sizeof(path),"maps/%s.objects2",name);void* data=nullptr;long len=gi.FS_ReadFile(path,&data);
    if(len<0||!data)return;const char* p=(const char*)data;const char* end=p+len;
    // Text metadata may be LF or Windows CRLF; require an exact version line.
    if(len>=9&&!strncmp(p,"MOD01b 2",8)){
        const char* next=p+8;if(next<end&&*next=='\r')++next;
        if(next<end&&*next=='\n'){p=next+1;metadataOK=true;}
    }
    while(metadataOK&&p<end&&*p){Object o{};int used=0;
        if(sscanf(p," %c %u %f %f %f %f %u %u %u%n",&o.kind,&o.index,&o.p[0],&o.p[1],&o.p[2],&o.yaw,&o.tag,&o.resref,&o.initial,&used)!=9
            ||used<=0||(o.kind!='d'&&o.kind!='p')||objects.size()>=KJA_MOD_OBJECTS){metadataOK=false;break;}
        if(!std::isfinite(o.p[0])||!std::isfinite(o.p[1])||!std::isfinite(o.p[2])||!std::isfinite(o.yaw)){metadataOK=false;break;}
        o.defaults=(o.kind=='d'&&o.initial)?0:CONTENTS_SOLID;objects.push_back(o);p+=used;
        while(p<end&&(*p=='\r'||*p=='\n'))++p;
    }gi.FS_FreeFile(data);
}
static void checkMap(char (&name)[32]){
    gi.Cvar_VariableStringBuffer("mapname",name,sizeof(name));
    if(strcmp(name,loaded)||level.time<lastTime){Q_strncpyz(loaded,name,sizeof(loaded));appliedEpoch=boundEpoch=0;probed=false;audited=false;
        doorProbesLoaded=false;doorProbes.clear();door08Summary=0;metadata(name);}lastTime=level.time;
}
static void probe(const char* name){
    if(probed||!gi.cvar("kja_mod01_probe","0",0)->integer||strncmp(name,"kja_",4))return;
    probed=true;
    char path[MAX_QPATH];Com_sprintf(path,sizeof(path),"maps/%s.probe",name);
    void* data=nullptr;long len=gi.FS_ReadFile(path,&data);if(len<=0||!data){gi.Printf("MOD01 PROBE missing %s\n",path);return;}
    char logpath[MAX_QPATH];Com_sprintf(logpath,sizeof(logpath),"%s_MOD01_traces.csv",name);
    fileHandle_t f=0;gi.FS_FOpenFile(logpath,&f,FS_WRITE);
    const char* header="kind,index,startsolid,allsolid,fraction,end_x,end_y,end_z,error_m,passed\n";
    if(f)gi.FS_Write(header,(int)strlen(header),f);
    // WOK proof is against world geometry. Inline object geometry is separately
    // state-controlled; a closed door over a floor is not a floor-height failure.
    std::vector<gentity_t*> inlineEntities;
    for(const auto& o:objects)if(auto* e=entity(o)){gi.unlinkentity(e);inlineEntities.push_back(e);}
    const char* p=(const char*)data;const char* end=p+len;int total=0,fail=0;float maxError=0;
    while(p<end&&*p){int kind=0,used=0;vec3_t a,b;float z=0;
        if(sscanf(p," %d %f %f %f %f %f %f %f%n",&kind,&a[0],&a[1],&a[2],&b[0],&b[1],&b[2],&z,&used)!=8||used<=0){++fail;break;}
        trace_t t;gi.trace(&t,a,NULL,NULL,b,0,MASK_SOLID,G2_NOCOLLIDE,0);
        float error=kind==0?fabsf(t.endpos[2]-z)/36.f:0;
        bool pass=kind==2?(!t.startsolid&&!t.allsolid&&t.fraction==1.f):kind==1?(t.startsolid||t.allsolid||t.fraction<1.f):(!t.startsolid&&!t.allsolid&&t.fraction<1.f&&error<=.02f);
        if(!pass)++fail;if(error>maxError)maxError=error;
        char line[256];int n=snprintf(line,sizeof(line),"%s,%d,%d,%d,%.9g,%.9g,%.9g,%.9g,%.9g,%d\n",kind==2?"portal":kind==1?"edge":"floor",total,int(t.startsolid),int(t.allsolid),double(t.fraction),double(t.endpos[0]),double(t.endpos[1]),double(t.endpos[2]),double(error),pass?1:0);
        if(f)gi.FS_Write(line,n,f);++total;p+=used;while(p<end&&(*p=='\n'||*p=='\r'))++p;
    }
    for(auto* e:inlineEntities)gi.linkentity(e);
    gi.FS_FreeFile(data);
    auto* player=&g_entities[0];vec3_t a,b;VectorCopy(player->client->ps.origin,a);
    trace_t t;gi.trace(&t,a,player->mins,player->maxs,a,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    gi.Printf("MOD01 SPAWN %s %.6f %.6f %.6f solid=%d\n",name,a[0]/36,a[1]/36,(a[2]-24)/36,int(t.startsolid));
    for(int axis=0;axis<2;++axis)for(int sign=-1;sign<=1;sign+=2){VectorCopy(a,b);b[axis]+=sign*72.f;
        gi.trace(&t,a,player->mins,player->maxs,b,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
        char line[256];int n=snprintf(line,sizeof(line),"walk,%d,%d,%d,%.9g,%.9g,%.9g,%.9g,0,%d\n",axis*2+(sign>0),int(t.startsolid),int(t.allsolid),double(t.fraction),double(t.endpos[0]),double(t.endpos[1]),double(t.endpos[2]),!t.startsolid);
        if(f)gi.FS_Write(line,n,f);
    }
    if(f)gi.FS_FCloseFile(f);
    gi.Printf("MOD01 PROBE %s samples=%d failed=%d max_error_m=%.9g\n",name,total,fail,double(maxError));
    gi.cvar_set("kja_mod01_probe_done",name);
}


// MOD01b exhaustive diagnostics. Actual default standing player hull, separate
// world-only and object-state cases. Never promotes an epoch or modifies K2.
static void audit(const char* name){
    if(audited||!gi.cvar("kja_mod01b_audit","0",0)->integer||strncmp(name,"kja_",4))return;
    audited=true;char path[MAX_QPATH];Com_sprintf(path,sizeof(path),"maps/%s.audit",name);
    void* data=nullptr;long len=gi.FS_ReadFile(path,&data);
    if(len<=0||!data){gi.Printf("MOD01b AUDIT missing %s\n",path);return;}
    Com_sprintf(path,sizeof(path),"%s_MOD01b_audit.csv",name);fileHandle_t f=0;gi.FS_FOpenFile(path,&f,FS_WRITE);
    const char* header="kind,index,startsolid,allsolid,fraction,end_z,error_m,passed\n";
    if(f)gi.FS_Write(header,(int)strlen(header),f);
    struct Saved{gentity_t* ent;int contents;char kind;};std::vector<Saved> saved;
    for(const auto& o:objects)if(auto* e=entity(o))saved.push_back({e,e->contents,o.kind});
    int lastMode=-1,total=0,fail=0;const char* p=(const char*)data;const char* end=p+len;
    const vec3_t mins={-16,-16,-24},maxs={16,16,40};
    while(p<end&&*p){int kind=0,used=0;vec3_t a,b;float z=0;
        if(sscanf(p," %d %f %f %f %f %f %f %f%n",&kind,&a[0],&a[1],&a[2],&b[0],&b[1],&b[2],&z,&used)!=8||used<=0||kind<0||kind>6){++fail;break;}
        // 0 floor/1 edge/2 portal point; 3 hull world; 4 spawn all;
        // 5 portal hull world; 6 approach hull with all doors open.
        int mode=kind==4?1:kind==6?2:0;
        if(mode!=lastMode){for(const auto& v:saved){gi.unlinkentity(v.ent);
            v.ent->contents=mode==2&&v.kind=='d'?0:v.contents;if(mode)gi.linkentity(v.ent);}lastMode=mode;}
        trace_t t;gi.trace(&t,a,kind>=3?mins:NULL,kind>=3?maxs:NULL,b,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
        float error=kind==0?fabsf(t.endpos[2]-z)/36.f:0;
        bool pass=kind==0?(!t.startsolid&&!t.allsolid&&t.fraction<1.f&&error<=.02f):
            kind==1?(t.startsolid||t.allsolid||t.fraction<1.f):(!t.startsolid&&!t.allsolid&&t.fraction==1.f);
        if(!pass)++fail;char line[256];int n=snprintf(line,sizeof(line),"%d,%d,%d,%d,%.9g,%.9g,%.9g,%d\n",kind,total,int(t.startsolid),int(t.allsolid),double(t.fraction),double(t.endpos[2]),double(error),int(pass));
        if(f)gi.FS_Write(line,n,f);++total;p+=used;while(p<end&&(*p=='\n'||*p=='\r'))++p;
    }
    for(const auto& v:saved){gi.unlinkentity(v.ent);v.ent->contents=v.contents;gi.linkentity(v.ent);}
    const bool complete=(p>=end||!*p);if(f)gi.FS_FCloseFile(f);gi.FS_FreeFile(data);
    gi.Printf("MOD01b AUDIT %s samples=%d failed=%d hull=-16,-16,-24:16,16,40\n",name,total,fail);
    if(complete)gi.cvar_set("kja_mod01b_audit_done",name);
}

static void dynamic(uint32_t epoch,uint32_t id,const char* why,const char* detail=nullptr){
    if(std::find(dynamicLogged.begin(),dynamicLogged.end(),id)!=dynamicLogged.end())return;
    if(dynamicLogged.size()>=KJA_MOD_OBJECTS)return;dynamicLogged.push_back(id);
    gi.Printf("MOD01b DYNAMIC epoch=%u id=%u reason=%s collision=none%s%s\n",epoch,id,why,detail?" ":"",detail?detail:"");
}
// DOOR08: entity contents and the cgame view of it. SV_LinkEntity re-sets s.solid=SOLID_BMODEL on every link, and
// cgame CG_Trace treats every SOLID_BMODEL as solid (no contents test), so s.solid must follow contents.
static void apply_solid(gentity_t* e,int contents){
    if(e->contents!=contents){gi.unlinkentity(e);e->contents=contents;gi.linkentity(e);}
    const int want=contents?SOLID_BMODEL:0;if(e->s.solid!=want)e->s.solid=want;
}
static void load_door_probes(const char* name){
    if(doorProbesLoaded)return;doorProbesLoaded=true;doorProbes.clear();
    if(!gi.cvar("kja_door08_probe","0",0)->integer||strncmp(name,"kja_",4))return;
    char path[MAX_QPATH];Com_sprintf(path,sizeof(path),"maps/%s.door08",name);void* data=nullptr;long len=gi.FS_ReadFile(path,&data);
    if(len<=0||!data){gi.Printf("DOOR08 PROBE missing %s\n",path);return;}
    const char* p=(const char*)data;const char* end=p+len;bool ok=len>=8&&!strncmp(p,"DOOR08 1",8);if(ok)p+=8;
    while(ok&&p<end&&*p){while(p<end&&(*p=='\r'||*p=='\n'||*p==' '))++p;if(p>=end||!*p)break;
        kja_door08::Probe q;int used=0;
        if(sscanf(p,"%u %f %f %f %f %f%n",&q.index,&q.a[0],&q.a[1],&q.b[0],&q.b[1],&q.z,&used)!=6||used<=0){ok=false;break;}
        doorProbes.push_back(q);p+=used;}
    gi.FS_FreeFile(data);if(!ok)doorProbes.clear();
    gi.Printf("DOOR08 PROBE file=%s doors=%u valid=%d\n",path,unsigned(doorProbes.size()),int(ok));
}
// Test-only: hull (player box, MASK_PLAYERSOLID), world-only (every kja_ object unlinked) and camera (cgame CG_Trace,
// CAM01 mask, 1.5 m up) across the doorway; floor down-traces on both sides.
static void run_door_probe(uint32_t epoch,const Object& o,gentity_t* e,const kja_mod_object* m,const kja_door08::Probe& q){
    auto* player=&g_entities[0];if(!player->client)return;
    vec3_t a={q.a[0]*36,q.a[1]*36,q.z*36+25},b={q.b[0]*36,q.b[1]*36,q.z*36+25};
    trace_t hull;gi.trace(&hull,a,player->mins,player->maxs,b,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    struct Saved{gentity_t* ent;int contents;};std::vector<Saved> saved;
    for(const auto& x:objects)if(auto* y=entity(x)){saved.push_back({y,y->contents});gi.unlinkentity(y);}
    trace_t world;gi.trace(&world,a,player->mins,player->maxs,b,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
    int floors=0;for(int side=0;side<2;++side){const float* s=side?b:a;vec3_t top={s[0],s[1],q.z*36+18},down={s[0],s[1],q.z*36-18};
        trace_t f;gi.trace(&f,top,NULL,NULL,down,0,MASK_SOLID,G2_NOCOLLIDE,0);if(!f.startsolid&&f.fraction<1.f)floors|=1<<side;}
    for(const auto& v:saved){gi.linkentity(v.ent);v.ent->s.solid=v.contents?SOLID_BMODEL:0;}
    vec3_t ca={a[0],a[1],q.z*36+54},cb={b[0],b[1],q.z*36+54};const vec3_t cmins={-4,-4,-4},cmaxs={4,4,4};
    trace_t cam;CG_Trace(&cam,ca,cmins,cmaxs,cb,0,MASK_SOLID|CONTENTS_PLAYERCLIP); // CAM01 mask (stock MASK_CAMERACLIP == MASK_SOLID)
    gi.Printf("DOOR08 PROBE epoch=%u index=%u open=%u pending=%u contents=%d bsolid=%d hull=%.3f start=%d hit_door=%d world=%.3f wstart=%d cam=%.3f cam_door=%d floors=%d\n",
        epoch,o.index,m?m->open_state:9u,m?m->target_state:9u,e->contents,int(e->s.solid==SOLID_BMODEL),double(hull.fraction),int(hull.startsolid||hull.allsolid),
        int(hull.entityNum==e->s.number),double(world.fraction),int(world.startsolid||world.allsolid),double(cam.fraction),int(cam.entityNum==e->s.number),floors);
}
static bool tick(const kja_shared& movement){
    char name[32]{};checkMap(name);probe(name);audit(name);
    if(!maps.open(false))return false;
    // MODRT01: a torn seqlock read of the 65 KB request (rewritten every K2 frame) or one late K2 frame must not
    // drop READY for a frame (the selftest saw ready flap 1/0 under load). Reuse the last coherent fresh request for
    // up to 250 ms of the same map instance, as ReadInput does for the K2 block. A new map resets the grace.
    static kja_mod_request r{},last{};static int lastGood=-100000;
    static uint32_t lastK2Frame=0;static bool haveK2Frame=false;
    if(kja_mod::read(maps.data->request,r)&&kja_mod::fresh(r.qpc)){
        // C007 v002 (H2): K2 relaunch (its frame counter restarts): never reuse a binding, a teleport or the loaded-epoch
        // token of the old session (the game runs before the engine in a frame, so it drops the token itself; the engine
        // then devmaps a fresh world and sets a new token. A devmap reloads this DLL, so a later frame never re-detects).
        if(haveK2Frame&&r.frame<lastK2Frame){appliedEpoch=boundEpoch=0;readyLogged=0;gi.cvar_set("kja_mod01_loaded_epoch","0");
            gi.Printf("MODRT01 GAME K2 restart frame=%u<%u: loaded token, object binding and spawn reset\n",r.frame,lastK2Frame);}
        lastK2Frame=r.frame;haveK2Frame=true;last=r;lastGood=level.time;}
    else if(level.time>=lastGood&&level.time-lastGood<=250)r=last;
    else return false;
    // C007 integration (K2 MODRT01 contract, protocol/kja_module_MODRT01_v001.h): K2 publishes its legacy exemption
    // (plcaa) as epoch 0 + settings LEGACY; that is module-ready only while JA's resident map is the module's own map.
    // HELD = K2 keeps the module in native KOTOR control: never ready.
    // C007 v002 (L6): and only for a module the engine verified on this map (status row READY + legacy=1 + BSP sha256):
    // kja_modrt_legacy_ok=<module>:<sha256 hex> (KJA_ModuleLegacyRT). The engine also devmaps back to kja_<module> (M3).
    if(r.settings_flags&KJA_MODRT_HELD)return false;
    if(!r.epoch&&(r.settings_flags&KJA_MODRT_LEGACY)){
        char legacyMap[40]{};const bool valid=kja_mod_name_valid(r.module);if(valid)Q_strncpyz(legacyMap,kja_modb::map_name(r.module).c_str(),sizeof(legacyMap));
        char verified[112]{};gi.Cvar_VariableStringBuffer("kja_modrt_legacy_ok",verified,sizeof(verified));
        char* colon=strchr(verified,':');unsigned char sha[32]{};
        const bool row=valid&&colon&&size_t(colon-verified)==strlen(r.module)&&!strncmp(verified,r.module,strlen(r.module))
            &&kja_sha256::parse(colon+1,sha);
        const bool ok=row&&!Q_stricmp(name,legacyMap);static int legacyLogged=-1;
        if(int(ok)!=legacyLogged){legacyLogged=int(ok);
            gi.Printf("MODRT01 LEGACY k2 module=%s map=%s ready=%d verified=%d sha256=%08x (epoch 0)\n",valid?r.module:"-",name[0]?name:"-",
                int(ok),int(row),row?kja_sha256::prefix32(sha):0u);}
        return ok;
    }
    if((r.flags&7)!=7)return false;
    kja_mod_status s{};s.epoch=r.epoch;s.qpc=kja_mod::now();s.host_frame=r.frame;Q_strncpyz(s.map,name,sizeof(s.map));s.state=KJA_MOD_QUEUED;
    char wanted[32]="kja_";
    if(!kja_mod_name_valid(r.module)||!r.epoch||!kja_mod::pose_valid(r)||r.object_count>KJA_MOD_OBJECTS||movement.units_per_metre!=36.f)return false;
    Q_strncpyz(wanted,kja_modb::map_name(r.module).c_str(),sizeof(wanted));
    char token[32]{};gi.Cvar_VariableStringBuffer("kja_mod01_loaded_epoch",token,sizeof(token));
    if(strcmp(name,wanted)||uint32_t(strtoul(token,nullptr,10))!=r.epoch){kja_mod::put(maps.data->game,s);return false;}
    Detail det;
    if(!detail(r,det)){s.state=KJA_MOD_UNQUALIFIED;kja_mod::put(maps.data->game,s);return false;}
    if(det.legacy){
        // Exempt legacy map (plcaa / KIT01): no objects2 binding and no MOD01b teleport. VERT02 placement and
        // following own the pose exactly as before the module runtime; READY echoes the request's entry spawn.
        s.state=KJA_MOD_READY;s.spawn=r.spawn;s.reserved=det.prefix;
        if(readyLogged!=r.epoch){readyLogged=r.epoch;
            gi.Printf("MOD01b READY epoch=%u map=%s spawn_d=0.000000 matched=0 unmatched=0\n",r.epoch,name);
            gi.Printf("MODRT01 READY epoch=%u module=%s map=%s sha256=%s frame=%s legacy=1 matched=0 unmatched=0 profile=%s\n",
                r.epoch,r.module,name,det.sha_hex,det.frame,det.profile[0]?det.profile:"-");}
        kja_mod::put(maps.data->game,s);publish(r,s,det,name);return true;
    }
    if(!metadataOK){s.state=KJA_MOD_UNQUALIFIED;kja_mod::put(maps.data->game,s);return false;}
    if(boundEpoch!=r.epoch){
        boundEpoch=r.epoch;dynamicLogged.clear();bool used[KJA_MOD_OBJECTS]{};
        char ini[MAX_OSPATH];gi.Cvar_VariableStringBuffer("kja_modules_ini",ini,sizeof(ini));
        std::string text;
        if(!kja_table01::read_path(ini,text)||!kja_modb::parse_ini(text,r.module,settings)){s.state=KJA_MOD_BAD_REQUEST;kja_mod::put(maps.data->game,s);boundEpoch=0;return false;}
        kja_spawnslope_game::bind(text,r.module,r.epoch); // SPAWNSLOPE01 v001: [spawnslope] for this epoch (off when absent)
        for(auto& o:objects){
            kja_modb::Identity identity{uint32_t(o.kind=='d'?KJA_MOD_DOOR:KJA_MOD_PLACEABLE),o.index,o.tag,o.resref,{o.p[0],o.p[1],o.p[2]},o.yaw};
            int index=kja_modb::match(identity,r,used);o.bound=0;o.warned=o.dynamic=false;
            o.lastOpen=o.lastPending=0xffffffffu;o.lastContents=-1;o.deferredSince=-1;o.probeDue=-1;
            if(index>=0){used[index]=true;o.bound=r.objects[index].object_id;}
        }
    }
    bool used[KJA_MOD_OBJECTS]{};
    // DOOR08: per-epoch residual summary (first pass after the bind), probe file (test only).
    const bool summarize=door08Summary!=r.epoch;uint32_t sumMatched=0,sumMoved=0,sumReplaced=0,sumRemoved=0;kja_door08::Residual worst;
    load_door_probes(name);
    auto* self=&g_entities[0];const bool trapGuard=appliedEpoch==r.epoch&&self->client&&self->inuse;
    for(auto& o:objects){
        auto* e=entity(o);const kja_mod_object* match=nullptr;
        for(uint32_t j=0;j<r.object_count;++j)if(o.bound&&r.objects[j].object_id==o.bound){match=&r.objects[j];used[j]=true;break;}
        int contents=o.defaults;
        if(!e||!o.bound){++s.missing_objects;if(!o.warned){o.warned=true;gi.Printf("MOD01b UNMATCHED epoch=%u kind=%c index=%u static_default=%d\n",r.epoch,o.kind,o.index,o.defaults);}}
        else if(!match){contents=0;++sumRemoved;dynamic(r.epoch,o.bound,"removed");}
        else{
            ++s.matched_objects;++sumMatched;
            kja_modb::Identity identity{uint32_t(o.kind=='d'?KJA_MOD_DOOR:KJA_MOD_PLACEABLE),o.index,o.tag,o.resref,{o.p[0],o.p[1],o.p[2]},o.yaw};
            const kja_door08::Residual res=kja_door08::residual(identity,*match);
            if(summarize){worst.dxy=std::max(worst.dxy,res.dxy);worst.dz=std::max(worst.dz,res.dz);worst.dyaw_deg=std::max(worst.dyaw_deg,res.dyaw_deg);}
            const bool replaced=match->kind!=identity.kind||(o.tag&&match->tag_hash&&o.tag!=match->tag_hash)
                ||(o.resref&&match->resref_hash&&o.resref!=match->resref_hash);
            if(replaced){
                o.dynamic=true;dynamic(r.epoch,o.bound,"replaced-id");
            }else if(kja_door08::moved(res)){
                char detail[96];Com_sprintf(detail,sizeof(detail),"kind=%c index=%u dxy_m=%.3f dz_m=%.3f dyaw_deg=%.1f",o.kind,o.index,
                    double(res.dxy),double(res.dz),double(res.dyaw_deg));
                o.dynamic=true;dynamic(r.epoch,o.bound,"moved",detail);
            }
            if(o.dynamic){if(replaced)++sumReplaced;else ++sumMoved;}
            if(o.dynamic||settings.ignores(o.tag))contents=0;
            else if(o.kind=='d')contents=kja_modb::door_open(match->open_state,match->target_state,settings.door_open_at)?0:CONTENTS_SOLID;
            else contents=CONTENTS_SOLID;
        }
        if(settings.ignores(o.tag))contents=0;
        if(!e)continue;bool changed=e->contents!=contents;
        // DOOR08 trap guard: a door that turns solid around the JA player's hull stays open until the player leaves.
        if(changed&&contents&&!e->contents&&o.kind=='d'&&trapGuard){
            apply_solid(e,contents);trace_t inside;
            gi.trace(&inside,self->currentOrigin,self->mins,self->maxs,self->currentOrigin,self->s.number,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
            if((inside.startsolid||inside.allsolid)&&inside.entityNum==e->s.number){
                apply_solid(e,0);contents=0;changed=false;
                if(o.deferredSince<0){o.deferredSince=level.time;gi.Printf("DOOR08 DEFER epoch=%u index=%u id=%u reason=player_inside\n",r.epoch,o.index,o.bound);}
            }else if(o.deferredSince>=0){gi.Printf("DOOR08 SOLID epoch=%u index=%u id=%u after_defer_ms=%d\n",r.epoch,o.index,o.bound,level.time-o.deferredSince);o.deferredSince=-1;}
        }else if(o.deferredSince>=0&&(!contents||!match)){o.deferredSince=-1;}
        apply_solid(e,contents);
        if(o.kind=='d'&&match&&(match->open_state!=o.lastOpen||match->target_state!=o.lastPending||contents!=o.lastContents)){
            if(o.lastContents>=0||summarize)gi.Printf("DOOR08 STATE epoch=%u index=%u id=%u open=%u pending=%u contents=%d dynamic=%d\n",
                r.epoch,o.index,o.bound,match->open_state,match->target_state,contents,int(o.dynamic));
            o.lastOpen=match->open_state;o.lastPending=match->target_state;
            if(contents!=o.lastContents)o.probeDue=level.time+150; // cgame rebuilds its solid list on its next frame
            o.lastContents=contents;
        }
        if(o.kind=='d'&&o.probeDue>=0&&level.time>=o.probeDue&&!doorProbes.empty()){o.probeDue=-1;
            for(const auto& q:doorProbes)if(q.index==o.index){run_door_probe(r.epoch,o,e,match,q);break;}}
        if(o.kind=='d'&&match&&(changed||appliedEpoch!=r.epoch)&&gi.cvar("kja_mod01_object_probe","0",0)->integer){
            vec3_t a,b;for(int k=0;k<3;++k)a[k]=b[k]=(e->absmin[k]+e->absmax[k])*.5f;
            int axis=(e->absmax[0]-e->absmin[0])<(e->absmax[1]-e->absmin[1])?0:1;a[axis]=e->absmin[axis]-8;b[axis]=e->absmax[axis]+8;
            trace_t tr;gi.trace(&tr,a,NULL,NULL,b,0,MASK_SOLID,G2_NOCOLLIDE,0);
            gi.Printf("MOD01 DOOR epoch=%u index=%u open=%u contents=%d fraction=%.6f startsolid=%d\n",r.epoch,o.index,contents?0:match->open_state,contents,tr.fraction,int(tr.startsolid));
        }
    }
    if(summarize){door08Summary=r.epoch;
        gi.Printf("DOOR08 BIND epoch=%u matched=%u moved=%u replaced=%u removed=%u max_dxy_m=%.4f max_dz_m=%.4f max_dyaw_deg=%.3f yaw=k2_yaxis(bearing+90)\n",
            r.epoch,sumMatched,sumMoved,sumReplaced,sumRemoved,double(worst.dxy),double(worst.dz),double(worst.dyaw_deg));}
    for(uint32_t j=0;j<r.object_count;++j)if(!used[j])dynamic(r.epoch,r.objects[j].object_id,"unbound-or-spawned");
    auto* ent=&g_entities[0];if(!ent->client)return false;
    if(appliedEpoch!=r.epoch){
        vec3_t p={r.spawn.x*36,r.spawn.y*36,r.spawn.z*36+movement.feet_offset_units+1};
        auto clear=[&](const vec3_t point){trace_t t;gi.trace(&t,point,ent->mins,ent->maxs,point,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);return !t.startsolid&&!t.allsolid;};
        bool found=clear(p);float distance=0;
        float feetZ=p[2]-movement.feet_offset_units; // SPAWNSLOPE01 v001: feet reported to K2 (JA units), the MOD01b value unless placed
        if(!found&&kja_spawnslope_game::config().enabled){ // SPAWNSLOPE01 v001: box lifted <= step, dropped onto walkable ground, same XY
            const auto sl=kja_spawnslope_game::place(ent,r.spawn,movement.feet_offset_units,r.epoch);
            if(sl.ok){p[2]=sl.origin.z;feetZ=sl.feet_z;found=true;}
        }
        // Bounded concentric rings; native K2 placement remains a separate safe
        // handoff gate. No upward teleport through arbitrary ceilings.
        if(!found){float radius=std::min(settings.spawn_search_m,std::max(0.f,r.spawn_search_m));
            for(int ring=1;ring<=8&&!found;++ring)for(int angle=0;angle<16&&!found;++angle){
                float d=radius*float(ring)/8.f,a=float(angle)*float(M_PI)*2.f/16.f;
                vec3_t candidate={p[0]+std::cos(a)*d*36,p[1]+std::sin(a)*d*36,p[2]};
                if(clear(candidate)){vec3_t down={candidate[0],candidate[1],candidate[2]-7.2f};trace_t floor;
                    gi.trace(&floor,candidate,ent->mins,ent->maxs,down,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
                    if(!floor.startsolid&&!floor.allsolid&&floor.fraction<1.f&&floor.plane.normal[2]>.7f){VectorCopy(candidate,p);distance=d;found=true;}}
            }
        }
        if(!found){s.state=KJA_MOD_SPAWN_SOLID;kja_mod::put(maps.data->game,s);return false;}
        if(distance>0)gi.Printf("MOD01b SPAWN nudged d=%.6f\n",distance);
        vec3_t a={0,r.yaw*180.f/float(M_PI),0};TeleportPlayer(ent,p,a);VectorClear(ent->client->ps.velocity);
        ent->client->ps.pm_time=0;ent->client->ps.pm_flags&=~PMF_TIME_KNOCKBACK;ent->client->ps.groundEntityNum=ENTITYNUM_NONE;appliedEpoch=r.epoch;
        actualSpawn={p[0]/36,p[1]/36,(distance>0?p[2]-movement.feet_offset_units:feetZ)/36}; // SPAWNSLOPE01: centre floor when placed
        cg.predicted_player_state=ent->client->ps;VectorCopy(ent->client->ps.origin,cg_entities[0].lerpOrigin);VectorClear(cg.predictedError);
        gi.Printf("MOD01b READY epoch=%u map=%s spawn_d=%.6f matched=%u unmatched=%u\n",r.epoch,name,distance,s.matched_objects,s.missing_objects);
        gi.Printf("MODRT01 READY epoch=%u module=%s map=%s sha256=%s frame=%s legacy=0 matched=%u unmatched=%u spawn_d=%.6f profile=%s\n",
            r.epoch,r.module,name,det.sha_hex,det.frame,s.matched_objects,s.missing_objects,distance,det.profile[0]?det.profile:"-");
        readyLogged=r.epoch;
    }
    s.state=KJA_MOD_READY;s.spawn=actualSpawn;s.reserved=det.prefix;kja_mod::put(maps.data->game,s);publish(r,s,det,name);return true;
}
struct Gate {bool live=false,follow=false,ready=false,coherent=false,stream=false;};
// Called once per ReadInput. ready = READY for the K2 request epoch on kja_<request module>. coherent = the loaded
// JA map is kja_<K2 module_name> (the module K2 reports this frame). With the MOD01b stream present: live needs
// ready (and coherence whenever K2 names its module); follow needs coherence (or ready when K2 names no module).
// Without the stream (a bridge that predates the module runtime) kja_modrt_compat=1 (default) allows live/follow
// only on coherent maps, so a K2 module other than plcaa can never drive the kja_plcaa world; 0 refuses both.
static Gate gate(const kja_shared& movement,const kja_k2_block& in,bool have){
    // Campaign changes require process restart, as does the native profile mount.
    const char* campaign=gi.cvar("kja_campaign","k2",0)->string;
    const bool k1_enabled=gi.cvar("kja_k1_campaign_runtime","0",0)->integer!=0;
    if(!kja_modb::campaign_session.bind(campaign,k1_enabled))return Gate{};
    if(kja_modb::campaign_session.campaign==kja_modb::Campaign::k1&&
       (!have||!kja_modb::k1_runtime_module(in.module_name)||kja_modb::k1_off_reason(in.module_name)))return Gate{};
    Gate g;g.ready=tick(movement);g.stream=maps.data!=nullptr;
    char map[32]{};gi.Cvar_VariableStringBuffer("mapname",map,sizeof(map));
    char module[32]{};if(have)memcpy(module,in.module_name,sizeof(module)-1);
    for(auto& c:module)if(c>='A'&&c<='Z')c=char(c+32);
    const bool named=module[0]&&kja_mod_name_valid(module);
    char expected[40]{};if(named)Q_strncpyz(expected,kja_modb::map_name(module).c_str(),sizeof(expected));
    g.coherent=named&&!Q_stricmp(map,expected);
    const bool developer=kja_modb::campaign_session.campaign==kja_modb::Campaign::k1&&
        named&&kja_modb::k1_developer_foundry(module);
    if(developer){g.live=g.follow=g.stream&&g.ready&&g.coherent;}
    else if(g.stream){g.live=g.ready&&(!named||g.coherent);g.follow=g.coherent||(g.ready&&!named);}
    else if(gi.cvar("kja_modrt_compat","1",0)->integer){g.live=g.follow=g.coherent;}
    static int last=-1;const int code=int(g.live)|int(g.follow)<<1|int(g.ready)<<2|int(g.coherent)<<3|int(g.stream)<<4;
    if(code!=last){last=code;gi.Printf("MODRT01 GATE live=%d follow=%d ready=%d coherent=%d stream=%d map=%s k2=%s\n",
        int(g.live),int(g.follow),int(g.ready),int(g.coherent),int(g.stream),map[0]?map:"-",module[0]?module:"-");}
    return g;
}
}
