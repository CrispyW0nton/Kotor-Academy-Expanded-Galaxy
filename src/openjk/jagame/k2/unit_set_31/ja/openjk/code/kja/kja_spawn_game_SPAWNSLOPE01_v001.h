// SPAWNSLOPE01 v001 JA game side (Claude, 2026-10-07). GPL-2.0-only. Included by kja_module_game_DOOR08_v001.h (after
// g_local.h via kja_game.cpp). The policy is protocol/kja_spawn_SPAWNSLOPE01_v001.h; this file only binds it to gi.trace
// with the same box, mask and pass entity as the MOD01b clear() test, and keeps the per-epoch [spawnslope] settings.
#pragma once
#include "../../../../protocol/kja_spawn_SPAWNSLOPE01_v001.h"
namespace kja_spawnslope_game {
inline kja_spawnslope::Config& config(){static kja_spawnslope::Config c;return c;}
// Called where the MOD01b settings are bound for an epoch (same INI text). A bad [spawnslope] section turns the
// placement off for that epoch; it never changes the MOD01b result.
inline void bind(const std::string& text,const char* module,uint32_t epoch){
    kja_spawnslope::Config c;
    if(!kja_spawnslope::parse_ini(text,module,c)){c=kja_spawnslope::Config{};
        gi.Printf("SPAWNSLOPE01 CONFIG epoch=%u module=%s bad [spawnslope] section -> off\n",epoch,module);}
    config()=c;
}
struct World {
    gentity_t* e;
    bool solid(const kja_spawnslope::V3& p){vec3_t q={p.x,p.y,p.z};trace_t t;
        gi.trace(&t,q,e->mins,e->maxs,q,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);return t.startsolid||t.allsolid;}
    kja_spawnslope::Ground down(const kja_spawnslope::V3& p,float depth){vec3_t s={p.x,p.y,p.z},f={p.x,p.y,p.z-depth};trace_t t;
        gi.trace(&t,s,e->mins,e->maxs,f,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);kja_spawnslope::Ground g;
        g.hit=!t.startsolid&&!t.allsolid&&t.fraction<1.f;g.normal_z=t.plane.normal[2];g.end={t.endpos[0],t.endpos[1],t.endpos[2]};return g;}
    bool floor(const kja_spawnslope::V3& p,float toZ,float& z){vec3_t s={p.x,p.y,p.z},f={p.x,p.y,toZ};trace_t t;
        gi.trace(&t,s,NULL,NULL,f,0,MASK_PLAYERSOLID,G2_NOCOLLIDE,0);
        if(t.startsolid||t.allsolid||t.fraction>=1.f)return false;z=t.endpos[2];return true;}
};
// K2 feet (metres) -> placement in JA units (36 u/m, the module frame MOD01b already requires). One log line per epoch.
inline kja_spawnslope::Result place(gentity_t* e,const kja_vec3& feet,float feetOffset,uint32_t epoch){
    World w{e};const auto r=kja_spawnslope::place(w,{feet.x*36,feet.y*36,feet.z*36},feetOffset,36.f,config());
    static uint32_t logged=0;
    if(logged!=epoch){logged=epoch;
        gi.Printf("SPAWNSLOPE01 PLACE epoch=%u result=%s lift_m=%.4f centre_dz_m=%.4f feet=(%.4f,%.4f,%.4f) step_m=%.2f tol_m=%.3f traces=%d\n",
            epoch,kja_spawnslope::why_name(r.why),double(r.lift/36),double(r.centre_dz/36),double(feet.x),double(feet.y),double(feet.z),
            double(config().step_m),double(config().feet_tol_m),r.traces);}
    return r;
}
}
